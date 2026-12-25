#include <dc/engine/sampler/SampleFile.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace dc
{
    namespace
    {
        bool hasSupportedExtension (const juce::File& file)
        {
            constexpr std::array extensions { ".wav", ".wave", ".aif", ".aiff", ".flac" };
            const auto extension = file.getFileExtension().toLowerCase();

            return std::ranges::any_of (extensions, [&extension] (const char* supported)
                                        { return extension == supported; });
        }

        std::string megabytes (std::int64_t bytes)
        {
            return std::to_string (bytes / (std::int64_t { 1024 } * 1024)) + " MB";
        }

        std::string seconds (double value)
        {
            return juce::String (value, value == std::floor (value) ? 0 : 2).toStdString() + " seconds";
        }
    } // namespace

    std::shared_ptr<const SampleData> decodeSampleFile (juce::AudioFormatManager& formats, const juce::File& file)
    {
        if (! file.existsAsFile())
            return nullptr;

        const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->lengthInSamples > std::numeric_limits<int>::max())
            return nullptr;

        const auto numFrames = static_cast<int> (reader->lengthInSamples);
        const auto numChannels = std::min (static_cast<int> (reader->numChannels), 2);

        auto data = std::make_shared<SampleData>();
        data->sampleRate = reader->sampleRate;
        data->audio.setSize (numChannels, numFrames);

        if (! reader->read (&data->audio, 0, numFrames, 0, true, numChannels > 1))
            return nullptr;

        return data;
    }

    SampleFileResult loadSampleFile (const juce::File& file, const SampleFileLimits& limits)
    {
        const auto name = file.getFileName().toStdString();

        if (! file.existsAsFile())
            return { .sample = nullptr, .error = "cannot find the sample file " + name };

        if (! hasSupportedExtension (file))
            return { .sample = nullptr, .error = name + " is not a WAV, AIFF or FLAC file" };

        if (file.getSize() > limits.maxBytes)
            return { .sample = nullptr, .error = name + " is larger than " + megabytes (limits.maxBytes) };

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        {
            const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

            if (reader == nullptr || reader->sampleRate <= 0.0)
                return { .sample = nullptr, .error = "cannot read the sample file " + name };

            if (static_cast<double> (reader->lengthInSamples) / reader->sampleRate > limits.maxSeconds)
                return { .sample = nullptr, .error = name + " is longer than " + seconds (limits.maxSeconds) };
        }

        auto sample = decodeSampleFile (formats, file);

        if (sample == nullptr)
            return { .sample = nullptr, .error = "cannot read the sample file " + name };

        return { .sample = std::move (sample), .error = std::nullopt };
    }
} // namespace dc
