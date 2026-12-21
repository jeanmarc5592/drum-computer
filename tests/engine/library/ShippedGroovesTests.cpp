#include <catch2/catch_test_macros.hpp>
#include <dc/engine/library/ShippedGrooves.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

using namespace dc;
using Catch::Matchers::ContainsSubstring;

namespace
{
    constexpr std::string_view ownText = "name: Gallop\n"
                                         "style: Metal\n"
                                         "part: Verse\n"
                                         "bpm: 180\n"
                                         "time: 4/4\n"
                                         "grid: 1/16\n"
                                         "kick x.xxx.xxx.xxx.xx|x.xxx.xxx.xxx.xx\n";

    constexpr std::string_view curationText = R"({
  "dataset": "groove-v1.0.0-midionly.zip",
  "sha256": "651cbc524ffb891be1a3e46d89dc82a1cecb09a57c748c7b45b844c4841dcc1e",
  "clips": [
    { "id": "rock-verse-1", "file": "groove/drummer1/session1/1_rock_120_beat_4-4.mid",
      "firstBar": 1, "bars": 2, "name": "Steady verse", "style": "Rock", "part": "Verse" }
  ]
})";
} // namespace

TEST_CASE ("readMagentaCuration reads the dataset and the clips", "[library][shipped]")
{
    const auto result = readMagentaCuration (curationText);

    REQUIRE (result.curation.has_value());
    const auto curation = result.curation.value_or (MagentaCuration {});
    CHECK (curation.dataset == "groove-v1.0.0-midionly.zip");
    CHECK (curation.sha256.size() == 64);
    REQUIRE (curation.clips.size() == 1);
    CHECK (curation.clips[0].id == "rock-verse-1");
    CHECK (curation.clips[0].file == "groove/drummer1/session1/1_rock_120_beat_4-4.mid");
    CHECK (curation.clips[0].range.firstBar == 1);
    CHECK (curation.clips[0].range.bars == 2);
    CHECK (curation.clips[0].range.name == "Steady verse");
    CHECK (curation.clips[0].style == "Rock");
    CHECK (curation.clips[0].part == "Verse");
}

TEST_CASE ("readMagentaCuration rejects invalid lists", "[library][shipped]")
{
    CHECK (readMagentaCuration ("[]").error.has_value());
    CHECK (readMagentaCuration (R"({"dataset": "d", "sha256": "s"})").error.has_value());
    CHECK (readMagentaCuration (R"({"dataset": "d", "sha256": "s", "clips": [{"id": "Bad id"}]})").error.has_value());

    const auto twice = R"({"dataset": "d", "sha256": "s", "clips": [
        {"id": "a", "file": "f.mid", "firstBar": 0, "bars": 1, "name": "n", "style": "s", "part": "p"},
        {"id": "a", "file": "f.mid", "firstBar": 4, "bars": 1, "name": "n", "style": "s", "part": "p"}]})";
    CHECK_THAT (readMagentaCuration (twice).error.value_or (""), ContainsSubstring ("twice"));
}

TEST_CASE ("generateOwnGroove writes MIDI and an index entry", "[library][shipped]")
{
    const auto result = generateOwnGroove ("gallop", ownText);

    REQUIRE (result.groove.has_value());
    const auto& generated = result.groove.value_or (GeneratedGroove {});
    CHECK (generated.entry.id == "gallop");
    CHECK (generated.entry.name == "Gallop");
    CHECK (generated.entry.style == "Metal");
    CHECK (generated.entry.part == "Verse");
    CHECK (generated.entry.bpm == 180.0);
    CHECK (generated.entry.bars == 2);
    CHECK (generated.entry.source == "own");
    CHECK (generated.entry.file == "midi/gallop.mid");
    CHECK (generated.entry.origin.empty());

    const auto read = readMidiGroove (generated.midi, "gallop");
    REQUIRE (read.groove.has_value());
    CHECK (read.groove.value_or (Groove {}).hits.size() == 24);
}

TEST_CASE ("generateOwnGroove names the file in errors", "[library][shipped]")
{
    CHECK_THAT (generateOwnGroove ("broken", "name: x\n").error.value_or (""), ContainsSubstring ("broken: "));
    CHECK_THAT (generateOwnGroove ("Bad Name", ownText).error.value_or (""), ContainsSubstring ("file name"));
}

TEST_CASE ("generateMagentaClip cuts and maps a performance", "[library][shipped]")
{
    Groove performance;
    performance.name = "performance";
    performance.bpm = 120.0;
    performance.lengthInTicks = 4 * ticksPerBar (performance.timeSignature);
    performance.hits = { { .tick = 0, .note = 36, .velocity = 100 },
                         { .tick = ticksPerBar (performance.timeSignature), .note = 22, .velocity = 80 },
                         { .tick = ticksPerBar (performance.timeSignature) + 10, .note = 60, .velocity = 80 } };

    const auto curation = readMagentaCuration (curationText).curation.value_or (MagentaCuration {});
    REQUIRE (curation.clips.size() == 1);

    const auto result = generateMagentaClip (curation.clips[0], writeMidiGroove (performance, 120.0));

    REQUIRE (result.groove.has_value());
    const auto& generated = result.groove.value_or (GeneratedGroove {});
    CHECK (generated.entry.id == "rock-verse-1");
    CHECK (generated.entry.name == "Steady verse");
    CHECK (generated.entry.source == "magenta");
    CHECK (generated.entry.origin == "groove/drummer1/session1/1_rock_120_beat_4-4.mid");
    CHECK (generated.entry.bars == 2);
    REQUIRE (result.warnings.size() == 1);
    CHECK_THAT (result.warnings[0], ContainsSubstring ("rock-verse-1: dropped 1 hits of note 60"));

    const auto clip = readMidiGroove (generated.midi, "clip").groove.value_or (Groove {});
    REQUIRE (clip.hits.size() == 1);
    CHECK (clip.hits[0].tick == 0);
    CHECK (clip.hits[0].note == 42);
}

TEST_CASE ("generateMagentaClip reports unreadable performances", "[library][shipped]")
{
    const auto curation = readMagentaCuration (curationText).curation.value_or (MagentaCuration {});
    REQUIRE (curation.clips.size() == 1);

    const std::vector<std::byte> garbage (16, std::byte { 7 });
    CHECK_THAT (generateMagentaClip (curation.clips[0], garbage).error.value_or (""), ContainsSubstring ("rock-verse-1: "));
}
