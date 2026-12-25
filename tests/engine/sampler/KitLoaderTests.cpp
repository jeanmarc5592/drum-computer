#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/KitLoader.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    /** A temporary kit folder that is deleted at the end of the test. */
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

    constexpr float quantisation = 1.0f / 32768.0f; // 16-bit
} // namespace

TEST_CASE ("describe formats diagnostics with and without a location", "[sampler][loader]")
{
    CHECK (describe ({ .location = { .file = "kit.sfz", .line = 3 }, .message = "oops" }) == "kit.sfz:3: oops");
    CHECK (describe ({ .location = {}, .message = "oops" }) == "oops");
}

TEST_CASE ("loadKit decodes the samples of all regions", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("kick.wav", { { 0.5f, -0.25f, 0.0f } }, 44100.0);
    kit.writeAudio ("snare.wav", { { 0.1f, 0.2f }, { -0.1f, -0.2f } });
    const auto sfz = kit.writeText ("My Kit.sfz", "<region> sample=kick.wav key=36\n<region> sample=snare.wav key=38\n");

    const auto result = loadKit (sfz);

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.kit != nullptr);
    CHECK (result.kit->name == "My Kit");
    REQUIRE (result.kit->regions.size() == 2);
    REQUIRE (result.kit->regionSamples.size() == 2);

    const auto& kick = *result.kit->regionSamples[0];
    CHECK (kick.sampleRate == Approx (44100.0));
    REQUIRE (kick.audio.getNumChannels() == 1);
    REQUIRE (kick.audio.getNumSamples() == 3);
    CHECK (kick.audio.getSample (0, 0) == Approx (0.5f).margin (quantisation));
    CHECK (kick.audio.getSample (0, 1) == Approx (-0.25f).margin (quantisation));

    const auto& snare = *result.kit->regionSamples[1];
    CHECK (snare.sampleRate == Approx (48000.0));
    REQUIRE (snare.audio.getNumChannels() == 2);
    CHECK (snare.audio.getSample (1, 1) == Approx (-0.2f).margin (quantisation));
}

TEST_CASE ("loadKit decodes FLAC and AIFF samples", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("a.flac", { { 0.25f, 0.5f } });
    kit.writeAudio ("b.aiff", { { -0.5f, 0.75f } });
    const auto sfz = kit.writeText ("kit.sfz", "<region> sample=a.flac key=36\n<region> sample=b.aiff key=38\n");

    const auto result = loadKit (sfz);

    REQUIRE (result.kit != nullptr);
    CHECK (result.kit->regionSamples[0]->audio.getSample (0, 1) == Approx (0.5f).margin (quantisation));
    CHECK (result.kit->regionSamples[1]->audio.getSample (0, 1) == Approx (0.75f).margin (quantisation));
}

TEST_CASE ("loadKit decodes a sample shared by several regions once", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("hat.wav", { { 0.5f } });
    const auto sfz = kit.writeText ("kit.sfz", "<region> sample=hat.wav key=42\n<region> sample=hat.wav key=44\n");

    const auto result = loadKit (sfz);

    REQUIRE (result.kit != nullptr);
    CHECK (result.kit->regionSamples[0] == result.kit->regionSamples[1]);
}

TEST_CASE ("loadKit resolves includes, default_path and sub folders", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("samples/kick/Kick Hard.wav", { { 0.5f } });
    kit.writeText ("programs/kick.sfz", "<region> sample=kick\\Kick Hard.wav key=36\n");
    const auto sfz = kit.writeText ("kit.sfz", "<control> default_path=samples/\n#include \"programs/kick.sfz\"\n");

    const auto result = loadKit (sfz);

    REQUIRE_FALSE (result.error.has_value());
    REQUIRE (result.kit != nullptr);
    CHECK (result.kit->regions.size() == 1);
    CHECK (result.warnings.empty());
}

TEST_CASE ("loadKit drops regions whose sample is missing and warns", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("kick.wav", { { 0.5f } });
    kit.writeText ("broken.wav", "not audio");
    const auto sfz = kit.writeText ("kit.sfz",
                                    "<region> sample=kick.wav key=36\n"
                                    "<region> sample=missing.wav key=38\n"
                                    "<region> sample=missing.wav key=39\n"
                                    "<region> sample=broken.wav key=40\n");

    const auto result = loadKit (sfz);

    REQUIRE (result.kit != nullptr);
    REQUIRE (result.kit->regions.size() == 1);
    CHECK (result.kit->regions[0].lokey == 36);
    REQUIRE (result.warnings.size() == 2); // one per sample file, not per region
    CHECK (result.warnings[0].message.find ("missing.wav") != std::string::npos);
    CHECK (result.warnings[0].location.line == 2);
    CHECK (result.warnings[1].message.find ("broken.wav") != std::string::npos);
    CHECK (result.kit->warnings.size() == 2);
}

TEST_CASE ("loadKit gives silent regions an empty sample", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("hat.wav", { { 0.5f } });
    const auto sfz = kit.writeText ("kit.sfz",
                                    "<region> sample=hat.wav key=46 group=2 off_by=1\n"
                                    "<region> sample=*silence key=44 group=1\n");

    const auto result = loadKit (sfz);

    REQUIRE (result.kit != nullptr);
    CHECK (result.warnings.empty());
    REQUIRE (result.kit->regionSamples.size() == 2);
    REQUIRE (result.kit->regionSamples[1] != nullptr);
    CHECK (result.kit->regionSamples[1]->audio.getNumSamples() == 0);
}

TEST_CASE ("loadKit keeps the warnings of the SFZ file", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("kick.wav", { { 0.5f } });
    const auto sfz = kit.writeText ("kit.sfz", "<region> sample=kick.wav key=36 cutoff=500\n");

    const auto result = loadKit (sfz);

    REQUIRE (result.kit != nullptr);
    REQUIRE (result.warnings.size() == 1);
    CHECK (result.warnings[0].message.find ("cutoff") != std::string::npos);
}

TEST_CASE ("loadKit fails when no sample can be loaded", "[sampler][loader]")
{
    const TempKitFolder kit;
    const auto sfz = kit.writeText ("kit.sfz", "<region> sample=missing.wav key=36\n");

    const auto result = loadKit (sfz);

    CHECK (result.kit == nullptr);
    CHECK (result.error.has_value());
    CHECK (result.warnings.size() == 1);
}

TEST_CASE ("loadKit fails for a missing file and for parse errors", "[sampler][loader]")
{
    const TempKitFolder kit;

    const auto missing = loadKit (kit.file ("nope.sfz"));
    CHECK (missing.kit == nullptr);
    CHECK (missing.error.value_or ("").find ("nope.sfz") != std::string::npos);

    const auto broken = loadKit (kit.writeText ("kit.sfz", "<region> key=36\n<region sample=a.wav\n"));
    CHECK (broken.kit == nullptr);
    CHECK (broken.error.value_or ("").find ("kit.sfz:2") != std::string::npos);
}

TEST_CASE ("loadKit reports progress and can be cancelled", "[sampler][loader]")
{
    const TempKitFolder kit;
    kit.writeAudio ("a.wav", { { 0.1f } });
    kit.writeAudio ("b.wav", { { 0.2f } });
    kit.writeAudio ("c.wav", { { 0.3f } });
    kit.writeAudio ("d.wav", { { 0.4f } });
    const auto sfz = kit.writeText ("kit.sfz", "<region> sample=a.wav\n<region> sample=b.wav\n<region> sample=c.wav\n<region> sample=d.wav\n");

    std::vector<float> reported;
    const auto loaded = loadKit (sfz, [&reported] (float progress)
                                 {
        reported.push_back (progress);
        return true; });

    REQUIRE (loaded.kit != nullptr);
    REQUIRE (reported.size() == 4);
    CHECK (reported[0] == Approx (0.25f));
    CHECK (reported[3] == Approx (1.0f));

    int calls = 0;
    const auto cancelled = loadKit (sfz, [&calls] (float)
                                    { return ++calls < 2; });

    CHECK (cancelled.kit == nullptr);
    CHECK (cancelled.error.has_value());
    CHECK (calls == 2);
}
