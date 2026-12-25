#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <dc/engine/project/ProjectFile.h>

#include <string>

using namespace dc;
using Catch::Matchers::ContainsSubstring;

namespace
{
    Project sampleProject()
    {
        Project project;
        project.kit = ProjectKit { .path = "/kits/muldjord/kit.sfz", .relativePath = "../kits/muldjord/kit.sfz" };
        project.transport = { .bpm = 172.5,
                              .timeSignature = { .numerator = 7, .denominator = 8 },
                              .loop = false,
                              .metronome = false,
                              .countIn = true,
                              .humanizeTiming = 0.25f,
                              .humanizeVelocity = 0.5f };
        project.mixer.channels[1] = { .gainDecibels = -3.5f, .pan = 20.0f, .mute = true, .solo = false };
        project.mixer.channels[9].solo = true;
        project.mixer.masterGainDecibels = minFaderDecibels;
        project.mixer.limiter = false;
        project.padSamples = { { .note = 36, .file = { .path = "/samples/kick.wav", .relativePath = "../samples/kick.wav" } },
                               { .note = 46, .file = { .path = "/samples/open hat.flac", .relativePath = "" } } };

        auto* const song = new juce::DynamicObject();
        song->setProperty ("name", "Untitled song");
        auto* const ui = new juce::DynamicObject();
        ui->setProperty ("song", juce::var (song));
        project.ui = juce::var (ui);
        return project;
    }

    std::string errorOf (const juce::String& json)
    {
        const auto result = parseProject (json);
        CHECK (! result.project.has_value());
        return result.error.value_or ("");
    }

    juce::String withBody (const juce::String& body)
    {
        return R"({ "format": "drum-computer-project", "version": 1)" + (body.isEmpty() ? juce::String() : ", " + body) + " }";
    }

    struct TempFolder
    {
        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dc-project-test-" + juce::Uuid().toString());

        TempFolder() { folder.createDirectory(); }
        TempFolder (const TempFolder&) = delete;
        TempFolder& operator= (const TempFolder&) = delete;
        TempFolder (TempFolder&&) = delete;
        TempFolder& operator= (TempFolder&&) = delete;
        ~TempFolder() { folder.deleteRecursively(); }
    };
} // namespace

TEST_CASE ("A project survives writing and reading", "[project]")
{
    const auto original = sampleProject();
    const auto result = parseProject (writeProject (original));

    REQUIRE (result.project.has_value());
    const auto& read = result.project.value_or (Project {});
    REQUIRE (read.kit.has_value());
    CHECK (read.kit.value_or (ProjectKit {}).path == "/kits/muldjord/kit.sfz");
    CHECK (read.kit.value_or (ProjectKit {}).relativePath == "../kits/muldjord/kit.sfz");
    CHECK (read.transport.bpm == 172.5);
    CHECK (read.transport.timeSignature.numerator == 7);
    CHECK (read.transport.timeSignature.denominator == 8);
    CHECK (! read.transport.loop);
    CHECK (! read.transport.metronome);
    CHECK (read.transport.countIn);
    CHECK (read.transport.humanizeTiming == 0.25f);
    CHECK (read.transport.humanizeVelocity == 0.5f);
    CHECK (read.mixer.channels[1].gainDecibels == -3.5f);
    CHECK (read.mixer.channels[1].pan == 20.0f);
    CHECK (read.mixer.channels[1].mute);
    CHECK (read.mixer.channels[9].solo);
    CHECK (read.mixer.masterGainDecibels == minFaderDecibels);
    CHECK (! read.mixer.limiter);
    CHECK (read.ui["song"]["name"] == juce::var ("Untitled song"));
    REQUIRE (read.padSamples.size() == 2);
    CHECK (read.padSamples[0].note == 36);
    CHECK (read.padSamples[0].file.path == "/samples/kick.wav");
    CHECK (read.padSamples[0].file.relativePath == "../samples/kick.wav");
    CHECK (read.padSamples[1].note == 46);
    CHECK (read.padSamples[1].file.path == "/samples/open hat.flac");
}

TEST_CASE ("A project without optional fields takes the defaults", "[project]")
{
    const auto result = parseProject (withBody (R"("unknown": 3, "kit": null)"));

    REQUIRE (result.project.has_value());
    const auto& read = result.project.value_or (Project {});
    CHECK (! read.kit.has_value());
    CHECK (read.transport.bpm == 120.0);
    CHECK (read.transport.loop);
    CHECK (read.mixer.limiter);
    CHECK (read.mixer.channels[0].gainDecibels == 0.0f);
    CHECK (read.ui.getDynamicObject() != nullptr);
    CHECK (read.padSamples.empty());
}

TEST_CASE ("A project with invalid content is refused with the field named", "[project]")
{
    CHECK_THAT (errorOf ("not json"), ContainsSubstring ("not a Drum Computer project"));
    CHECK_THAT (errorOf (R"({ "format": "something else", "version": 1 })"), ContainsSubstring ("not a Drum Computer project"));
    CHECK_THAT (errorOf (R"({ "format": "drum-computer-project", "version": 2 })"), ContainsSubstring ("newer version"));
    CHECK_THAT (errorOf (R"({ "format": "drum-computer-project" })"), ContainsSubstring ("version"));
    CHECK_THAT (errorOf (withBody (R"("transport": { "bpm": 900 })")), ContainsSubstring ("transport.bpm"));
    CHECK_THAT (errorOf (withBody (R"("transport": { "loop": "yes" })")), ContainsSubstring ("transport.loop"));
    CHECK_THAT (errorOf (withBody (R"("transport": { "timeSignature": { "numerator": 4, "denominator": 3 } })")), ContainsSubstring ("transport.timeSignature"));
    CHECK_THAT (errorOf (withBody (R"("mixer": { "channels": [] })")), ContainsSubstring ("mixer.channels"));
    CHECK_THAT (errorOf (withBody (R"("mixer": { "masterGainDb": 12 })")), ContainsSubstring ("mixer.masterGainDb"));
    CHECK_THAT (errorOf (withBody (R"("kit": { "relativePath": "x" })")), ContainsSubstring ("kit"));
    CHECK_THAT (errorOf (withBody (R"("ui": [1, 2])")), ContainsSubstring ("ui"));
}

TEST_CASE ("A project with invalid pad samples is refused with the entry named", "[project]")
{
    CHECK_THAT (errorOf (withBody (R"("padSamples": { "note": 36 })")), ContainsSubstring ("padSamples"));
    CHECK_THAT (errorOf (withBody (R"("padSamples": [ { "note": 36 } ])")), ContainsSubstring ("padSamples[0].path"));
    CHECK_THAT (errorOf (withBody (R"("padSamples": [ { "note": 36, "path": "/a.wav" }, { "note": 128, "path": "/b.wav" } ])")), ContainsSubstring ("padSamples[1].note"));
    CHECK_THAT (errorOf (withBody (R"("padSamples": [ { "note": "kick", "path": "/a.wav" } ])")), ContainsSubstring ("padSamples[0].note"));
    CHECK_THAT (errorOf (withBody (R"("padSamples": [ { "note": 36, "path": "/a.wav" }, { "note": 36, "path": "/b.wav" } ])")), ContainsSubstring ("padSamples[1].note"));
}

TEST_CASE ("parseMixer names the channel with an invalid value", "[project][mixer]")
{
    juce::Array<juce::var> channels;

    for (std::size_t i = 0; i < mixerChannelCount; ++i)
    {
        auto* const channel = new juce::DynamicObject();
        channel->setProperty ("pan", i == 3 ? 300.0 : 0.0);
        channels.add (juce::var (channel));
    }

    auto* const mixer = new juce::DynamicObject();
    mixer->setProperty ("channels", channels);
    std::string error;

    CHECK (! parseMixer (juce::var (mixer), error).has_value());
    CHECK_THAT (error, ContainsSubstring ("mixer.channels[3].pan"));
}

TEST_CASE ("A kit reference prefers the path relative to the project", "[project]")
{
    const TempFolder temp;
    const auto projectFile = temp.folder.getChildFile ("songs").getChildFile ("song.drumproj");
    const auto kitFile = temp.folder.getChildFile ("kits").getChildFile ("kit.sfz");
    REQUIRE (kitFile.create().wasOk());
    REQUIRE (projectFile.create().wasOk());

    const auto reference = kitReference (kitFile, projectFile);
    CHECK (reference.relativePath == "../kits/kit.sfz");
    CHECK (resolveKit (reference, projectFile) == kitFile);

    // The folder moved: the relative path still finds the kit; the absolute one is stale.
    const auto moved = temp.folder.getSiblingFile (temp.folder.getFileName() + "-moved");
    REQUIRE (temp.folder.moveFileTo (moved));
    const auto movedProject = moved.getChildFile ("songs").getChildFile ("song.drumproj");
    CHECK (resolveKit (reference, movedProject) == moved.getChildFile ("kits").getChildFile ("kit.sfz"));

    // Only the absolute path exists.
    CHECK (resolveKit ({ .path = moved.getChildFile ("kits/kit.sfz").getFullPathName().toStdString(), .relativePath = "nowhere/kit.sfz" }, movedProject).has_value());
    CHECK (! resolveKit ({ .path = "/no/such/kit.sfz", .relativePath = "nowhere/kit.sfz" }, movedProject).has_value());
    REQUIRE (moved.moveFileTo (temp.folder));
}
