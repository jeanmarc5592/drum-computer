#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/export/WavFileWriter.h>

#include <cmath>
#include <memory>
#include <string>

using namespace dc;
using Catch::Approx;

namespace
{
    struct TempFolder
    {
        juce::File folder = juce::File::createTempFile ("dc-wav-tests");

        TempFolder() { folder.createDirectory(); }
        TempFolder (const TempFolder&) = delete;
        TempFolder& operator= (const TempFolder&) = delete;
        TempFolder (TempFolder&&) = delete;
        TempFolder& operator= (TempFolder&&) = delete;
        ~TempFolder() { folder.deleteRecursively(); }
    };

    juce::AudioBuffer<float> ramp (int numSamples)
    {
        juce::AudioBuffer<float> block (2, numSamples);

        for (int i = 0; i < numSamples; ++i)
        {
            block.setSample (0, i, -0.5f + (static_cast<float> (i) / static_cast<float> (numSamples)));
            block.setSample (1, i, 0.25f);
        }

        return block;
    }

    std::unique_ptr<juce::AudioFormatReader> readerFor (const juce::File& file)
    {
        juce::WavAudioFormat wav;
        return std::unique_ptr<juce::AudioFormatReader> (wav.createReaderFor (file.createInputStream().release(), true));
    }
} // namespace

TEST_CASE ("WavFileWriter writes stereo files in the three formats", "[export][wav]")
{
    const TempFolder temp;
    const auto block = ramp (1000);

    for (const auto depth : { WavBitDepth::int16, WavBitDepth::int24, WavBitDepth::float32 })
    {
        const auto bits = depth == WavBitDepth::int16 ? 16 : (depth == WavBitDepth::int24 ? 24 : 32);
        INFO ("bits " << bits);
        const auto file = temp.folder.getChildFile ("out" + juce::String (bits) + ".wav");
        std::string error;

        auto writer = WavFileWriter::create (file, { .sampleRate = 44100.0, .bitDepth = depth }, error);
        REQUIRE (writer != nullptr);
        REQUIRE (writer->write (block, 600));
        REQUIRE (writer->write (block, 400));
        CHECK (! file.existsAsFile()); // only the partial file exists until finish()
        REQUIRE (writer->finish (error));

        const auto reader = readerFor (file);
        REQUIRE (reader != nullptr);
        CHECK (reader->sampleRate == 44100.0);
        CHECK (reader->numChannels == 2);
        CHECK (reader->bitsPerSample == static_cast<unsigned int> (bits));
        CHECK (reader->usesFloatingPointData == (depth == WavBitDepth::float32));
        REQUIRE (reader->lengthInSamples == 1000);

        juce::AudioBuffer<float> read (2, 1000);
        reader->read (&read, 0, 1000, 0, true, true);
        const auto tolerance = depth == WavBitDepth::int16 ? 2.0f / 32768.0f : (depth == WavBitDepth::int24 ? 1.0e-6f : 0.0f);

        CHECK (std::abs (read.getSample (0, 0) - block.getSample (0, 0)) <= tolerance);
        CHECK (std::abs (read.getSample (0, 999) - block.getSample (0, 399)) <= tolerance);
        CHECK (std::abs (read.getSample (1, 500) - 0.25f) <= tolerance);
        CHECK (! file.getSiblingFile (file.getFileName() + ".part").existsAsFile());
    }
}

TEST_CASE ("WavFileWriter dithers 16-bit files", "[export][wav]")
{
    const TempFolder temp;
    const auto file = temp.folder.getChildFile ("silence.wav");
    juce::AudioBuffer<float> silence (2, 4000);
    silence.clear();
    std::string error;

    auto writer = WavFileWriter::create (file, { .sampleRate = 48000.0, .bitDepth = WavBitDepth::int16 }, error);
    REQUIRE (writer != nullptr);
    REQUIRE (writer->write (silence, 4000));
    REQUIRE (writer->finish (error));

    const auto reader = readerFor (file);
    REQUIRE (reader != nullptr);
    juce::AudioBuffer<float> read (2, 4000);
    reader->read (&read, 0, 4000, 0, true, true);

    // Silence becomes a noise of at most one step either way, and not all zero.
    CHECK (read.getMagnitude (0, 0, 4000) <= 1.0f / 32768.0f + 1.0e-7f);
    CHECK (read.getMagnitude (0, 0, 4000) > 0.0f);
}

TEST_CASE ("WavFileWriter leaves nothing behind when it is not finished", "[export][wav]")
{
    const TempFolder temp;
    const auto file = temp.folder.getChildFile ("cancelled.wav");
    std::string error;

    {
        auto writer = WavFileWriter::create (file, {}, error);
        REQUIRE (writer != nullptr);
        REQUIRE (writer->write (ramp (100), 100));
    }

    CHECK (! file.existsAsFile());
    CHECK (! file.getSiblingFile ("cancelled.wav.part").existsAsFile());

    const auto missingFolder = temp.folder.getChildFile ("missing").getChildFile ("x.wav");
    CHECK (WavFileWriter::create (missingFolder, {}, error) == nullptr);
    CHECK (! error.empty());
}
