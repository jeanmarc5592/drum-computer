#pragma once

#include <dc/engine/sampler/Kit.h>

#include <memory>
#include <span>
#include <string>

namespace dc
{
    /** A single sample file the user put on a pad. */
    struct PadSample
    {
        int note = 0;
        std::string name; // shown as the region's sample
        std::shared_ptr<const SampleData> sample;
    };

    inline constexpr int hiHatClosedNote = 42;
    inline constexpr int hiHatPedalNote = 44;
    inline constexpr int hiHatOpenNote = 46;

    /** Builds the kit that plays from a loaded kit (or none) and the pad samples. Each pad sample
        replaces the kit's regions for its note; a region that covers several notes is cut around it,
        so its other notes keep sounding. When a hi-hat note has a pad sample, closed and pedal
        hi-hat cut off the open hi-hat whichever sound each plays: they share the kit's hi-hat group
        (or a new one) and the open hi-hat is turned off by it. Samples are shared, not copied.

        Returns null when there is neither a kit nor a pad sample. Allocates: call it off the audio
        thread. */
    [[nodiscard]] std::unique_ptr<Kit> composeKit (const Kit* base, std::span<const PadSample> padSamples);
} // namespace dc
