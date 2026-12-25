#pragma once

#include <dc/engine/sampler/SampleData.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace dc
{
    /** The largest sample file a pad takes. */
    struct SampleFileLimits
    {
        std::int64_t maxBytes = std::int64_t { 50 } * 1024 * 1024;
        double maxSeconds = 30.0;
    };

    struct SampleFileResult
    {
        std::shared_ptr<const SampleData> sample; // null when the file could not be used
        std::optional<std::string> error; // names the file
    };

    /** Decodes a WAV, AIFF or FLAC file into memory (at most two channels). Returns null when the file
        is missing, empty or cannot be decoded. Blocks: run it on a background thread. */
    [[nodiscard]] std::shared_ptr<const SampleData> decodeSampleFile (juce::AudioFormatManager& formats, const juce::File& file);

    /** Reads one sample file for a pad: WAV, AIFF or FLAC within the limits. Blocks: run it on a
        background thread. */
    [[nodiscard]] SampleFileResult loadSampleFile (const juce::File& file, const SampleFileLimits& limits = {});
} // namespace dc
