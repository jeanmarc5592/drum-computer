#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/MidiGrooveReader.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    struct Note
    {
        double tick = 0; // in file ticks
        int note = 36;
        int velocity = 100;
        int channel = 10; // 1–16
    };

    struct Meta
    {
        double tick = 0;
        juce::MidiMessage message;
    };

    std::vector<std::byte> midiFile (const std::vector<std::vector<Note>>& tracks, const std::vector<Meta>& meta = {}, int ticksPerQuarter = 480)
    {
        juce::MidiFile file;
        file.setTicksPerQuarterNote (ticksPerQuarter);

        juce::MidiMessageSequence metaTrack;
        for (const auto& event : meta)
        {
            auto message = event.message;
            message.setTimeStamp (event.tick);
            metaTrack.addEvent (message);
        }
        file.addTrack (metaTrack);

        for (const auto& notes : tracks)
        {
            juce::MidiMessageSequence track;
            for (const auto& note : notes)
            {
                track.addEvent (juce::MidiMessage::noteOn (note.channel, note.note, static_cast<juce::uint8> (note.velocity)).withTimeStamp (note.tick));
                track.addEvent (juce::MidiMessage::noteOff (note.channel, note.note).withTimeStamp (note.tick + 10));
            }
            file.addTrack (track);
        }

        juce::MemoryOutputStream stream;
        REQUIRE (file.writeTo (stream));
        const auto* const data = static_cast<const std::byte*> (stream.getData());
        return { data, data + stream.getDataSize() };
    }

    Groove grooveOf (const GrooveReadResult& result)
    {
        REQUIRE (result.groove.has_value());
        return result.groove.value_or (Groove {});
    }
} // namespace

TEST_CASE ("readMidiGroove converts hits to 960 ticks per quarter note", "[sequencer][midi]")
{
    const auto file = midiFile ({ { { .tick = 0, .note = 36, .velocity = 110 }, { .tick = 240, .note = 42, .velocity = 70 }, { .tick = 480, .note = 38 } } });

    const auto groove = grooveOf (readMidiGroove (file, "rock"));

    REQUIRE (groove.hits.size() == 3);
    CHECK (groove.name == "rock");
    CHECK (groove.hits[0].tick == 0);
    CHECK (groove.hits[0].note == 36);
    CHECK (groove.hits[0].velocity == 110);
    CHECK (groove.hits[1].tick == 480);
    CHECK (groove.hits[1].note == 42);
    CHECK (groove.hits[1].velocity == 70);
    CHECK (groove.hits[2].tick == 960);
}

TEST_CASE ("readMidiGroove rounds to the nearest tick", "[sequencer][midi]")
{
    // 7 ticks at 96 PPQ = 70 ticks at 960 PPQ; 1 tick at 1000 PPQ = 0.96 → 1
    CHECK (grooveOf (readMidiGroove (midiFile ({ { { .tick = 7 } } }, {}, 96), "a")).hits[0].tick == 70);
    CHECK (grooveOf (readMidiGroove (midiFile ({ { { .tick = 1 } } }, {}, 1000), "a")).hits[0].tick == 1);
}

TEST_CASE ("readMidiGroove merges all tracks in time order", "[sequencer][midi]")
{
    const auto file = midiFile ({ { { .tick = 480, .note = 38 } }, { { .tick = 0, .note = 36 }, { .tick = 960, .note = 36 } } });

    const auto groove = grooveOf (readMidiGroove (file, "a"));

    REQUIRE (groove.hits.size() == 3);
    CHECK (groove.hits[0].note == 36);
    CHECK (groove.hits[1].note == 38);
    CHECK (groove.hits[2].tick == 1920);
}

TEST_CASE ("readMidiGroove uses only channel 10 when it has notes", "[sequencer][midi]")
{
    const auto drumsAndBass = midiFile ({ { { .tick = 0, .note = 36, .channel = 10 }, { .tick = 0, .note = 40, .channel = 2 } } });
    const auto drums = grooveOf (readMidiGroove (drumsAndBass, "a"));
    REQUIRE (drums.hits.size() == 1);
    CHECK (drums.hits[0].note == 36);

    const auto channelOne = midiFile ({ { { .tick = 0, .note = 36, .channel = 1 }, { .tick = 480, .note = 38, .channel = 1 } } });
    CHECK (grooveOf (readMidiGroove (channelOne, "a")).hits.size() == 2);
}

TEST_CASE ("readMidiGroove takes tempo and time signature from the file", "[sequencer][midi]")
{
    const auto file = midiFile ({ { { .tick = 0 } } }, { { .tick = 0, .message = juce::MidiMessage::tempoMetaEvent (500000 * 120 / 90) }, { .tick = 0, .message = juce::MidiMessage::timeSignatureMetaEvent (6, 8) } });

    const auto result = readMidiGroove (file, "a");
    const auto groove = grooveOf (result);

    CHECK (groove.bpm == Approx (90.0).epsilon (1e-4));
    CHECK (groove.timeSignature.numerator == 6);
    CHECK (groove.timeSignature.denominator == 8);
    CHECK (result.warnings.empty());
}

TEST_CASE ("readMidiGroove defaults to 120 BPM and 4/4", "[sequencer][midi]")
{
    const auto groove = grooveOf (readMidiGroove (midiFile ({ { { .tick = 0 } } }), "a"));

    CHECK (groove.bpm == Approx (120.0));
    CHECK (groove.timeSignature.numerator == 4);
    CHECK (groove.timeSignature.denominator == 4);
}

TEST_CASE ("readMidiGroove warns about tempo and time signature changes", "[sequencer][midi]")
{
    const auto file = midiFile ({ { { .tick = 0 } } },
                                { { .tick = 0, .message = juce::MidiMessage::tempoMetaEvent (500000) },
                                  { .tick = 1920, .message = juce::MidiMessage::tempoMetaEvent (400000) },
                                  { .tick = 0, .message = juce::MidiMessage::timeSignatureMetaEvent (4, 4) },
                                  { .tick = 1920, .message = juce::MidiMessage::timeSignatureMetaEvent (3, 4) } });

    const auto result = readMidiGroove (file, "a");

    CHECK (grooveOf (result).bpm == Approx (120.0));
    CHECK (grooveOf (result).timeSignature.numerator == 4);
    REQUIRE (result.warnings.size() == 2);
    CHECK (result.warnings[0].find ("tempo") != std::string::npos);
    CHECK (result.warnings[1].find ("time signature") != std::string::npos);
}

TEST_CASE ("readMidiGroove clamps the tempo and rejects unusual time signatures", "[sequencer][midi]")
{
    const auto fast = readMidiGroove (midiFile ({ { { .tick = 0 } } }, { { .tick = 0, .message = juce::MidiMessage::tempoMetaEvent (100000) } }), "a");
    CHECK (grooveOf (fast).bpm == Approx (maxBpm));
    CHECK (fast.warnings.size() == 1);

    const auto odd = readMidiGroove (midiFile ({ { { .tick = 0 } } }, { { .tick = 0, .message = juce::MidiMessage::timeSignatureMetaEvent (5, 32) } }), "a");
    CHECK (grooveOf (odd).timeSignature.numerator == 4);
    CHECK (grooveOf (odd).timeSignature.denominator == 4);
    CHECK (odd.warnings.size() == 1);
}

TEST_CASE ("readMidiGroove rounds the length up to whole bars", "[sequencer][midi]")
{
    const auto bar = 4 * 960;

    // a hit in bar 1 → one bar
    CHECK (grooveOf (readMidiGroove (midiFile ({ { { .tick = 0 }, { .tick = 1800 } } }), "a")).lengthInTicks == bar);

    // a hit right on the second bar line belongs to bar 2
    CHECK (grooveOf (readMidiGroove (midiFile ({ { { .tick = 0 }, { .tick = 1920 } } }), "a")).lengthInTicks == 2 * bar);

    // 3/4 bars
    const auto waltz = midiFile ({ { { .tick = 0 }, { .tick = 1500 } } }, { { .tick = 0, .message = juce::MidiMessage::timeSignatureMetaEvent (3, 4) } });
    CHECK (grooveOf (readMidiGroove (waltz, "a")).lengthInTicks == 2 * 3 * 960);
}

TEST_CASE ("readMidiGroove extends the length to the end of the track", "[sequencer][midi]")
{
    // A groove with a rest at the end: the end-of-track event marks two bars.
    const auto file = midiFile ({ { { .tick = 0 } } }, { { .tick = 3840, .message = juce::MidiMessage::endOfTrack() } });

    CHECK (grooveOf (readMidiGroove (file, "a")).lengthInTicks == 2 * 4 * 960);
}

TEST_CASE ("readMidiGroove rejects files without notes, broken files and SMPTE timing", "[sequencer][midi]")
{
    const auto empty = readMidiGroove (midiFile ({ {} }), "a");
    CHECK_FALSE (empty.groove.has_value());
    CHECK (empty.error.value_or ("").find ("no notes") != std::string::npos);

    const std::vector<std::byte> garbage (64, std::byte { 0x42 });
    const auto broken = readMidiGroove (garbage, "a");
    CHECK_FALSE (broken.groove.has_value());
    CHECK (broken.error.has_value());

    auto smpte = midiFile ({ { { .tick = 0 } } });
    smpte[12] = std::byte { 0xE7 }; // division field: -25 fps, 40 ticks per frame
    smpte[13] = std::byte { 0x28 };
    const auto timecode = readMidiGroove (smpte, "a");
    CHECK_FALSE (timecode.groove.has_value());
    CHECK (timecode.error.value_or ("").find ("SMPTE") != std::string::npos);
}

TEST_CASE ("readMidiGroove rejects files over the size limit", "[sequencer][midi]")
{
    auto file = midiFile ({ { { .tick = 0 } } });
    file.resize (maxMidiFileBytes + 1);

    const auto result = readMidiGroove (file, "a");

    CHECK_FALSE (result.groove.has_value());
    CHECK (result.error.value_or ("").find ("large") != std::string::npos);
}

TEST_CASE ("readMidiGroove rejects grooves over the hit and bar limits", "[sequencer][midi]")
{
    std::vector<Note> tooMany;
    tooMany.reserve (maxGrooveHits + 1);
    for (std::size_t i = 0; i <= maxGrooveHits; ++i)
        tooMany.push_back ({ .tick = static_cast<double> (i % 16) * 120.0 });

    const auto dense = readMidiGroove (midiFile ({ tooMany }), "a");
    CHECK_FALSE (dense.groove.has_value());
    CHECK (dense.error.value_or ("").find ("20000") != std::string::npos);

    // 480 ticks per quarter in the file: bar 65 starts at 64 * 1920.
    const auto longest = readMidiGroove (midiFile ({ { { .tick = 63.0 * 1920.0 } } }), "a");
    CHECK (longest.groove.has_value());

    const auto tooLong = readMidiGroove (midiFile ({ { { .tick = 64.0 * 1920.0 } } }), "a");
    CHECK_FALSE (tooLong.groove.has_value());
    CHECK (tooLong.error.value_or ("").find ("64 bars") != std::string::npos);
}

TEST_CASE ("readMidiGroove accepts larger limits for long performances", "[sequencer][midi]")
{
    const auto file = midiFile ({ { { .tick = 64.0 * 1920.0 }, { .tick = 0.0 }, { .tick = 120.0 } } });

    const auto wide = readMidiGroove (file, "a", { .maxFileBytes = maxMidiFileBytes, .maxHits = maxGrooveHits, .maxBars = 100 });
    REQUIRE (wide.groove.has_value());
    CHECK (wide.groove.value_or (Groove {}).lengthInTicks == 65 * ticksPerBar ({}));

    const auto fewHits = readMidiGroove (file, "a", { .maxFileBytes = maxMidiFileBytes, .maxHits = 2, .maxBars = 100 });
    CHECK (! fewHits.groove.has_value());
    CHECK (fewHits.error.value_or ("").find ("more than 2 notes") != std::string::npos);

    const auto small = readMidiGroove (file, "a", { .maxFileBytes = 10, .maxHits = maxGrooveHits, .maxBars = 100 });
    CHECK (! small.groove.has_value());
    CHECK (small.error.value_or ("").find ("too large") != std::string::npos);
}
