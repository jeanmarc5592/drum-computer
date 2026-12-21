#pragma once

// Golden-file comparison: audio is compared with a reference WAV in tests/golden/ within a
// tolerance, never byte for byte. Set the environment variable DC_REGENERATE_GOLDEN=1 to write new
// references; do that only for an intended and explained change in sound.

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace dc::testing
{
    struct GoldenResult
    {
        bool matches = false;
        std::string message;
    };

    inline bool regeneratingGoldenFiles()
    {
        return juce::SystemStats::getEnvironmentVariable ("DC_REGENERATE_GOLDEN", {}) == "1";
    }

    inline juce::File goldenFile (const juce::String& name)
    {
        return juce::File (DC_GOLDEN_DIR).getChildFile (name + ".wav");
    }

    inline GoldenResult writeGolden (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
    {
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
        const auto options = juce::AudioFormatWriterOptions {}
                                 .withSampleRate (sampleRate)
                                 .withNumChannels (audio.getNumChannels())
                                 .withBitsPerSample (32)
                                 .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
        auto writer = wav.createWriterFor (stream, options);

        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
            return { .matches = false, .message = "could not write " + file.getFullPathName().toStdString() };

        return { .matches = true, .message = "regenerated " + file.getFullPathName().toStdString() };
    }

    /** Compares audio with the golden file `name`: the largest sample difference must not exceed
        maxAbsTolerance and the RMS of the difference must not exceed rmsTolerance. */
    inline GoldenResult compareWithGolden (const juce::String& name, const juce::AudioBuffer<float>& audio, double sampleRate, float maxAbsTolerance, float rmsTolerance)
    {
        const auto file = goldenFile (name);

        if (regeneratingGoldenFiles())
            return writeGolden (file, audio, sampleRate);

        juce::WavAudioFormat wav;
        const std::unique_ptr<juce::AudioFormatReader> reader (file.existsAsFile() ? wav.createReaderFor (file.createInputStream().release(), true)
                                                                                   : nullptr);

        if (reader == nullptr)
            return { .matches = false, .message = "missing golden file " + file.getFullPathName().toStdString() + " (create it with DC_REGENERATE_GOLDEN=1)" };

        if (static_cast<int> (reader->numChannels) != audio.getNumChannels() || reader->lengthInSamples != audio.getNumSamples())
            return { .matches = false, .message = "golden file has a different channel count or length" };

        juce::AudioBuffer<float> reference (audio.getNumChannels(), audio.getNumSamples());
        reader->read (&reference, 0, audio.getNumSamples(), 0, true, true);

        double sumOfSquares = 0.0;
        float maxAbs = 0.0f;

        for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        {
            for (int i = 0; i < audio.getNumSamples(); ++i)
            {
                const auto difference = std::abs (audio.getSample (ch, i) - reference.getSample (ch, i));
                maxAbs = std::max (maxAbs, difference);
                sumOfSquares += static_cast<double> (difference) * static_cast<double> (difference);
            }
        }

        const auto count = static_cast<double> (audio.getNumChannels()) * static_cast<double> (audio.getNumSamples());
        const auto rms = static_cast<float> (std::sqrt (sumOfSquares / count));
        const auto matches = maxAbs <= maxAbsTolerance && rms <= rmsTolerance;

        return { .matches = matches, .message = "max abs difference " + std::to_string (maxAbs) + ", RMS difference " + std::to_string (rms) };
    }
} // namespace dc::testing
