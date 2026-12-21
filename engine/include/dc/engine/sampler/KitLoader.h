#pragma once

#include <dc/engine/sampler/Kit.h>

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    struct KitLoadResult
    {
        std::unique_ptr<Kit> kit; // null if loading failed or was cancelled
        std::vector<sfz::Diagnostic> warnings; // also stored in the kit when it loaded
        std::optional<std::string> error;
    };

    /** Called after each decoded sample with the progress in [0, 1]. Return false to cancel. */
    using KitLoadProgress = std::function<bool (float progress)>;

    /** Formats a diagnostic as "file:line: message" (without file and line when they are unknown). */
    [[nodiscard]] std::string describe (const sfz::Diagnostic& diagnostic);

    /** Reads an .sfz file and decodes all its samples (WAV, AIFF, FLAC) into memory. Blocks: run it
        on a background thread. A missing or unreadable sample drops its regions with a warning; a
        kit without any playable region is an error. */
    [[nodiscard]] KitLoadResult loadKit (const juce::File& sfzFile, const KitLoadProgress& progress = {});
} // namespace dc
