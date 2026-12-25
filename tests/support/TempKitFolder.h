#pragma once

// A temporary folder for tests that write sample and kit files; it is deleted at the end of the test.

#include <catch2/catch_test_macros.hpp>

#include <juce_audio_formats/juce_audio_formats.h>

#include <memory>
#include <vector>

namespace dc::testing
{
    /** A temporary folder that is deleted at the end of the test. */
    class TempKitFolder
    {
    public:
        TempKitFolder()
            : folder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dc-kit-test-" + juce::Uuid().toString()))
        {
            REQUIRE (folder.createDirectory().wasOk());
        }

        ~TempKitFolder() { folder.deleteRecursively(); }

        TempKitFolder (const TempKitFolder&) = delete;
        TempKitFolder& operator= (const TempKitFolder&) = delete;
        TempKitFolder (TempKitFolder&&) = delete;
        TempKitFolder& operator= (TempKitFolder&&) = delete;

        [[nodiscard]] juce::File file (const juce::String& relativePath) const
        {
            return folder.getChildFile (relativePath);
        }

        juce::File writeText (const juce::String& relativePath, const juce::String& text) const
        {
            auto target = file (relativePath);
            REQUIRE (target.getParentDirectory().createDirectory().wasOk());
            REQUIRE (target.replaceWithText (text));
            return target;
        }

        /** Writes a 16-bit audio file; the format follows the file extension. */
        void writeAudio (const juce::String& relativePath, const std::vector<std::vector<float>>& channels, double sampleRate = 48000.0) const
        {
            auto target = file (relativePath);
            REQUIRE (target.getParentDirectory().createDirectory().wasOk());

            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            auto* const format = formats.findFormatForFileExtension (target.getFileExtension());
            REQUIRE (format != nullptr);

            const auto numChannels = static_cast<int> (channels.size());
            const auto numFrames = static_cast<int> (channels.front().size());
            juce::AudioBuffer<float> buffer (numChannels, numFrames);

            for (int ch = 0; ch < numChannels; ++ch)
                for (int i = 0; i < numFrames; ++i)
                    buffer.setSample (ch, i, channels[static_cast<std::size_t> (ch)][static_cast<std::size_t> (i)]);

            std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (target);
            const auto options = juce::AudioFormatWriterOptions {}
                                     .withSampleRate (sampleRate)
                                     .withNumChannels (numChannels)
                                     .withBitsPerSample (16);
            auto writer = format->createWriterFor (stream, options);
            REQUIRE (writer != nullptr);
            REQUIRE (writer->writeFromAudioSampleBuffer (buffer, 0, numFrames));
        }

    private:
        juce::File folder;
    };
} // namespace dc::testing
