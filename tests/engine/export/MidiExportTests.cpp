#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/export/MidiExport.h>
#include <dc/engine/export/OfflineRenderer.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/Sequencer.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <utility>
#include <vector>

using namespace dc;

namespace
{
    constexpr std::int64_t sixteenth = ticksPerQuarterNote / 4;

    Groove beat (TimeSignature timeSignature = {})
    {
        Groove groove;
        groove.name = "beat";
        groove.timeSignature = timeSignature;
        groove.lengthInTicks = ticksPerBar (timeSignature);

        for (std::int64_t tick = 0; tick < groove.lengthInTicks; tick += 2 * sixteenth)
            groove.hits.push_back ({ .tick = tick, .note = 42, .velocity = 90 });

        groove.hits.push_back ({ .tick = 0, .note = 36, .velocity = 120 });
        std::ranges::stable_sort (groove.hits, {}, &GrooveHit::tick);
        return groove;
    }

    Arrangement arranged (const SongDescription& song)
    {
        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        return result.arrangement.value_or (Arrangement {});
    }

    /** A 4/4 clip of 2 bars, then a 7/8 clip of 2 bars, with a tempo change at bar 2 (zero-based 1). */
    Arrangement songWithChanges()
    {
        SongDescription song;
        song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 150.0 } };
        song.clips.push_back ({ .startBar = 0, .lengthBars = 2, .groove = beat(), .fill = std::nullopt, .crashOnDownbeat = false });
        song.clips.push_back ({ .startBar = 2, .lengthBars = 2, .groove = beat ({ .numerator = 7, .denominator = 8 }), .fill = std::nullopt, .crashOnDownbeat = false });
        return arranged (song);
    }

    juce::MidiFile parse (const std::vector<std::byte>& bytes)
    {
        juce::MemoryInputStream stream (bytes.data(), bytes.size(), false);
        juce::MidiFile file;
        int format = 0;
        REQUIRE (file.readFrom (stream, true, &format));
        CHECK (format == 1);
        return file;
    }

    struct Note
    {
        double tick = 0.0;
        int note = 0;
        int velocity = 0;
    };

    std::vector<Note> notesOf (const juce::MidiFile& file)
    {
        std::vector<Note> notes;
        const auto* const track = file.getTrack (1);
        REQUIRE (track != nullptr);

        for (const auto* event : *track)
            if (event->message.isNoteOn())
                notes.push_back ({ .tick = event->message.getTimeStamp(), .note = event->message.getNoteNumber(), .velocity = event->message.getVelocity() });

        return notes;
    }
} // namespace

TEST_CASE ("writeMidiSong writes a pattern that reads back as the repeated pattern", "[export][midi]")
{
    const auto groove = beat();
    const auto bytes = writeMidiSong (patternArrangement (groove, 3, 140.0), std::nullopt, {}, "Beat");
    const auto read = readMidiGroove (bytes, "Beat");

    REQUIRE (read.groove.has_value());
    const auto& readBack = read.groove.value_or (Groove {});
    const auto expected = repeatGroove (groove, 3);
    CHECK (readBack.lengthInTicks == expected.lengthInTicks);
    CHECK (readBack.bpm == Catch::Approx (140.0).margin (0.001)); // the file keeps whole microseconds per quarter
    REQUIRE (readBack.hits.size() == expected.hits.size());

    for (std::size_t i = 0; i < expected.hits.size(); ++i)
    {
        INFO ("hit " << i);
        CHECK (readBack.hits[i].tick == expected.hits[i].tick);
        CHECK (readBack.hits[i].note == expected.hits[i].note);
        CHECK (readBack.hits[i].velocity == expected.hits[i].velocity);
    }
}

TEST_CASE ("writeMidiSong writes the tempo and time signature changes on a tempo track", "[export][midi]")
{
    const auto song = songWithChanges();
    const auto file = parse (writeMidiSong (song, std::nullopt, {}, "Song"));

    REQUIRE (file.getNumTracks() == 2);
    juce::MidiMessageSequence tempos;
    juce::MidiMessageSequence meters;
    file.findAllTempoEvents (tempos);
    file.findAllTimeSigEvents (meters);

    REQUIRE (tempos.getNumEvents() == 2);
    CHECK (tempos.getEventPointer (1)->message.getTimeStamp() == static_cast<double> (tickAtBar (song, 1)));
    CHECK (tempos.getEventPointer (1)->message.getTempoSecondsPerQuarterNote() == 0.4);

    REQUIRE (meters.getNumEvents() == 2);
    CHECK (meters.getEventPointer (1)->message.getTimeStamp() == static_cast<double> (tickAtBar (song, 2)));
    int numerator = 0;
    int denominator = 0;
    meters.getEventPointer (1)->message.getTimeSignatureInfo (numerator, denominator);
    CHECK (numerator == 7);
    CHECK (denominator == 8);

    CHECK (notesOf (file).size() == song.hits.size());
}

TEST_CASE ("writeMidiSong writes a range from its start", "[export][midi]")
{
    const auto song = songWithChanges();
    const BarRange range { .startBar = 1, .endBar = 3 };
    const auto file = parse (writeMidiSong (song, range, {}, ""));

    juce::MidiMessageSequence tempos;
    juce::MidiMessageSequence meters;
    file.findAllTempoEvents (tempos);
    file.findAllTimeSigEvents (meters);

    // The range starts in the second tempo, and the 7/8 bar follows one 4/4 bar later.
    REQUIRE (tempos.getNumEvents() == 1);
    CHECK (tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote() == 0.4);
    REQUIRE (meters.getNumEvents() == 2);
    CHECK (meters.getEventPointer (1)->message.getTimeStamp() == static_cast<double> (ticksPerBar ({})));

    const auto notes = notesOf (file);
    const auto inRange = std::ranges::count_if (song.hits, [&song, &range] (const GrooveHit& hit)
                                                { return hit.tick >= tickAtBar (song, range.startBar) && hit.tick < tickAtBar (song, range.endBar); });
    CHECK (std::cmp_equal (notes.size(), inRange));
    CHECK (notes.front().tick == 0.0);
    CHECK (notes.back().tick < static_cast<double> (tickAtBar (song, 3) - tickAtBar (song, 1)));
}

TEST_CASE ("writeMidiSong humanizes the hits exactly as they play", "[export][midi]")
{
    const auto song = patternArrangement (beat(), 2, 120.0);
    const auto plain = notesOf (parse (writeMidiSong (song, std::nullopt, {}, "")));
    const auto humanized = notesOf (parse (writeMidiSong (song, std::nullopt, { .timing = 1.0, .velocity = 0.5 }, "")));

    REQUIRE (plain.size() == song.hits.size());
    REQUIRE (humanized.size() <= song.hits.size());
    auto moved = 0;

    for (std::size_t i = 0; i < song.hits.size(); ++i)
    {
        INFO ("hit " << i);
        const auto& hit = song.hits[i];
        const auto deviation = humanizeDeviation (0, i);
        const auto ticksPerSecond = 120.0 / 60.0 * static_cast<double> (ticksPerQuarterNote);
        const auto tick = std::max<std::int64_t> (0, hit.tick + std::llround (deviation.timing * maxHumanizeSeconds * ticksPerSecond));
        const auto velocity = std::clamp (static_cast<int> (std::lround (hit.velocity * (1.0 + (deviation.velocity * 0.5 * maxHumanizeVelocity)))), 1, 127);

        CHECK (plain[i].tick == static_cast<double> (hit.tick));
        CHECK (plain[i].velocity == hit.velocity);

        const auto found = std::ranges::any_of (humanized, [&] (const Note& note)
                                                { return note.tick == static_cast<double> (tick) && note.note == hit.note && note.velocity == velocity; });
        CHECK (found);
        moved += tick != hit.tick ? 1 : 0;
    }

    CHECK (moved > 0);
}
