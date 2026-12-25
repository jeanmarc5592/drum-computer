#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/SampleFile.h>

#include "TempKitFolder.h"

#include <string>

using namespace dc;
using Catch::Approx;
using dc::testing::TempKitFolder;

namespace
{
    constexpr float quantisation = 1.0f / 32768.0f; // 16-bit

    bool contains (const std::optional<std::string>& text, const std::string& part)
    {
        return text.has_value() && text->find (part) != std::string::npos;
    }
} // namespace

TEST_CASE ("loadSampleFile decodes a mono WAV file with its sample rate", "[sampler][samplefile]")
{
    const TempKitFolder folder;
    folder.writeAudio ("kick.wav", { { 0.5f, -0.25f, 0.0f } }, 44100.0);

    const auto result = loadSampleFile (folder.file ("kick.wav"));

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.sample != nullptr);
    CHECK (result.sample->sampleRate == 44100.0);
    CHECK (result.sample->audio.getNumChannels() == 1);
    REQUIRE (result.sample->audio.getNumSamples() == 3);
    CHECK (result.sample->audio.getSample (0, 0) == Approx (0.5f).margin (quantisation));
    CHECK (result.sample->audio.getSample (0, 1) == Approx (-0.25f).margin (quantisation));
}

TEST_CASE ("loadSampleFile decodes stereo AIFF and FLAC files", "[sampler][samplefile]")
{
    const TempKitFolder folder;
    folder.writeAudio ("snare.aiff", { { 0.1f, 0.2f }, { -0.1f, -0.2f } });
    folder.writeAudio ("tom.flac", { { 0.3f, 0.0f }, { 0.0f, -0.3f } }, 96000.0);

    const auto aiff = loadSampleFile (folder.file ("snare.aiff"));
    const auto flac = loadSampleFile (folder.file ("tom.flac"));

    REQUIRE (aiff.sample != nullptr);
    CHECK (aiff.sample->audio.getNumChannels() == 2);
    CHECK (aiff.sample->audio.getSample (1, 1) == Approx (-0.2f).margin (quantisation));
    REQUIRE (flac.sample != nullptr);
    CHECK (flac.sample->sampleRate == 96000.0);
    CHECK (flac.sample->audio.getSample (1, 1) == Approx (-0.3f).margin (quantisation));
}

TEST_CASE ("loadSampleFile names a missing file", "[sampler][samplefile]")
{
    const TempKitFolder folder;

    const auto result = loadSampleFile (folder.file ("gone.wav"));

    CHECK (result.sample == nullptr);
    CHECK (contains (result.error, "cannot find"));
    CHECK (contains (result.error, "gone.wav"));
}

TEST_CASE ("loadSampleFile refuses files that are not WAV, AIFF or FLAC", "[sampler][samplefile]")
{
    const TempKitFolder folder;
    folder.writeAudio ("real.wav", { { 0.5f } });
    REQUIRE (folder.file ("real.wav").copyFileTo (folder.file ("song.ogg")));

    const auto result = loadSampleFile (folder.file ("song.ogg"));

    CHECK (result.sample == nullptr);
    CHECK (contains (result.error, "WAV, AIFF or FLAC"));
}

TEST_CASE ("loadSampleFile reports a file it cannot decode", "[sampler][samplefile]")
{
    const TempKitFolder folder;
    folder.writeText ("broken.wav", "this is not audio");

    const auto result = loadSampleFile (folder.file ("broken.wav"));

    CHECK (result.sample == nullptr);
    CHECK (contains (result.error, "cannot read"));
    CHECK (contains (result.error, "broken.wav"));
}

TEST_CASE ("loadSampleFile refuses files that are too large or too long", "[sampler][samplefile]")
{
    const TempKitFolder folder;
    folder.writeAudio ("long.wav", { std::vector<float> (4800, 0.1f) }, 48000.0); // 0.1 s, about 9.6 kB

    const auto tooLarge = loadSampleFile (folder.file ("long.wav"), { .maxBytes = 1000, .maxSeconds = 30.0 });
    const auto tooLong = loadSampleFile (folder.file ("long.wav"), { .maxBytes = 1'000'000, .maxSeconds = 0.05 });
    const auto fits = loadSampleFile (folder.file ("long.wav"), { .maxBytes = 1'000'000, .maxSeconds = 0.2 });

    CHECK (tooLarge.sample == nullptr);
    CHECK (contains (tooLarge.error, "larger than"));
    CHECK (tooLong.sample == nullptr);
    CHECK (contains (tooLong.error, "longer than"));
    CHECK (fits.sample != nullptr);
}

TEST_CASE ("the default sample file limits are 50 MB and 30 seconds", "[sampler][samplefile]")
{
    constexpr SampleFileLimits limits;

    CHECK (limits.maxBytes == 50 * 1024 * 1024);
    CHECK (limits.maxSeconds == 30.0);
}
