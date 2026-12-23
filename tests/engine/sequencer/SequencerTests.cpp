#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/Sequencer.h>
#include <dc/engine/song/Arrangement.h>

#include <array>
#include <cmath>
#include <vector>

using namespace dc;
using Kind = SequencerEvent::Kind;

namespace
{
    constexpr std::int64_t quarter = ticksPerQuarterNote;
    constexpr std::int64_t bar = 4 * quarter; // 4/4

    struct TimedEvent
    {
        std::int64_t sample = 0; // absolute, from the start of playback
        Kind kind = Kind::hit;
        int note = 0;
        bool countIn = false;

        bool operator== (const TimedEvent&) const = default;
    };

    /** A groove of quarter-note hits: kick on 1 and 3, snare on 2 and 4. */
    Groove rockGroove (int bars = 1)
    {
        Groove groove;
        groove.name = "rock";
        groove.lengthInTicks = bars * bar;

        for (std::int64_t tick = 0; tick < groove.lengthInTicks; tick += quarter)
            groove.hits.push_back ({ .tick = tick, .note = (tick / quarter) % 2 == 0 ? 36 : 38, .velocity = 100 });

        return groove;
    }

    /** Runs the sequencer for numSamples in blocks of blockSize and returns all events. */
    std::vector<TimedEvent> run (Sequencer& sequencer, std::int64_t numSamples, int blockSize, const TransportSettings& settings, std::int64_t& samplePosition, bool* finished = nullptr)
    {
        std::vector<TimedEvent> events;
        std::array<SequencerEvent, 256> buffer {};
        const auto end = samplePosition + numSamples;

        while (samplePosition < end)
        {
            const auto block = static_cast<int> (std::min<std::int64_t> (blockSize, end - samplePosition));
            const auto result = sequencer.advance (block, settings, buffer);

            for (std::size_t i = 0; i < result.eventCount; ++i)
                events.push_back ({ .sample = samplePosition + buffer.at (i).offset, .kind = buffer.at (i).kind, .note = buffer.at (i).note, .countIn = buffer.at (i).countIn });

            samplePosition += result.samplesDone;

            if (result.finished && finished != nullptr)
                *finished = true;
        }

        return events;
    }

    std::vector<TimedEvent> run (Sequencer& sequencer, std::int64_t numSamples, int blockSize, const TransportSettings& settings)
    {
        std::int64_t position = 0;
        return run (sequencer, numSamples, blockSize, settings, position);
    }

    std::vector<TimedEvent> only (const std::vector<TimedEvent>& events, Kind kind)
    {
        std::vector<TimedEvent> result;
        for (const auto& event : events)
            if (event.kind == kind)
                result.push_back (event);
        return result;
    }

    std::vector<std::int64_t> samplesOf (const std::vector<TimedEvent>& events)
    {
        std::vector<std::int64_t> result;
        result.reserve (events.size());
        for (const auto& event : events)
            result.push_back (event.sample);
        return result;
    }

    Sequencer startedSequencer (const Groove* groove, const TransportSettings& settings, double sampleRate = 48000.0)
    {
        Sequencer sequencer;
        sequencer.prepare (sampleRate);
        sequencer.setGroove (groove);
        sequencer.start (settings);
        return sequencer;
    }
} // namespace

TEST_CASE ("Sequencer emits nothing while stopped", "[sequencer]")
{
    const auto groove = rockGroove();
    Sequencer sequencer;
    sequencer.prepare (48000.0);
    sequencer.setGroove (&groove);

    CHECK (run (sequencer, 48000, 512, {}).empty());
    CHECK_FALSE (sequencer.isPlaying());
}

TEST_CASE ("Sequencer places hits on the exact sample", "[sequencer]")
{
    // 120 BPM at 48 kHz: a quarter note is 24000 samples.
    const auto groove = rockGroove();
    auto sequencer = startedSequencer (&groove, {});

    const auto hits = only (run (sequencer, 96000, 512, {}), Kind::hit);

    CHECK (samplesOf (hits) == std::vector<std::int64_t> { 0, 24000, 48000, 72000 });
    CHECK (hits[0].note == 36);
    CHECK (hits[1].note == 38);
}

TEST_CASE ("Sequencer output does not depend on the block size", "[sequencer]")
{
    const auto groove = rockGroove (2);
    const TransportSettings settings { .bpm = 97.3, .timeSignature = {}, .loop = true, .countIn = true };

    auto reference = startedSequencer (&groove, settings, 44100.0);
    const auto expected = run (reference, 400000, 512, settings);
    REQUIRE (expected.size() > 20);

    for (const int blockSize : { 1, 64, 333, 4096 })
    {
        auto sequencer = startedSequencer (&groove, settings, 44100.0);
        INFO ("block size " << blockSize);
        CHECK (run (sequencer, 400000, blockSize, settings) == expected);
    }
}

TEST_CASE ("Sequencer loops the groove and plays a hit on the loop point exactly once", "[sequencer]")
{
    const auto groove = rockGroove();

    // The second block starts exactly at the loop point (96000 samples), and the third loop point falls inside a block.
    for (const int blockSize : { 96000, 1000, 777 })
    {
        auto sequencer = startedSequencer (&groove, {});
        const auto kicks = only (run (sequencer, 3 * 96000 + 1, blockSize, {}), Kind::hit);
        INFO ("block size " << blockSize);
        CHECK (samplesOf (kicks) == std::vector<std::int64_t> { 0, 24000, 48000, 72000, 96000, 120000, 144000, 168000, 192000, 216000, 240000, 264000, 288000 });
    }
}

TEST_CASE ("Sequencer plays the groove once and stops with loop off", "[sequencer]")
{
    const auto groove = rockGroove();
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };
    auto sequencer = startedSequencer (&groove, settings);

    std::int64_t position = 0;
    bool finished = false;
    const auto events = run (sequencer, std::int64_t { 3 } * 96000, 512, settings, position, &finished);

    CHECK (only (events, Kind::hit).size() == 4);
    CHECK (finished);
    CHECK_FALSE (sequencer.isPlaying());
    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0 });
}

TEST_CASE ("Sequencer keeps the musical position when the tempo changes", "[sequencer]")
{
    const auto groove = rockGroove();
    auto sequencer = startedSequencer (&groove, {});

    std::int64_t position = 0;
    // 120 BPM for 36000 samples = one and a half quarter notes (tick 1440), then 60 BPM.
    auto events = run (sequencer, 36000, 1000, {}, position);
    const TransportSettings slow { .bpm = 60.0, .timeSignature = {}, .loop = true, .countIn = false };
    const auto later = run (sequencer, 120001, 1000, slow, position);
    events.insert (events.end(), later.begin(), later.end());

    // At 60 BPM a quarter is 48000 samples: the hit at tick 1920 is half a quarter after sample 36000.
    CHECK (samplesOf (only (events, Kind::hit)) == std::vector<std::int64_t> { 0, 24000, 60000, 108000, 156000 });
}

TEST_CASE ("Sequencer does not drift over an hour", "[sequencer]")
{
    struct Case
    {
        double bpm;
        double sampleRate;
        int blockSize;
    };

    const auto groove = rockGroove (2);

    for (const auto& [bpm, sampleRate, blockSize] : { Case { .bpm = 60.0, .sampleRate = 44100.0, .blockSize = 64 }, Case { .bpm = 97.3, .sampleRate = 48000.0, .blockSize = 2048 }, Case { .bpm = 240.0, .sampleRate = 96000.0, .blockSize = 2048 }, Case { .bpm = 133.7, .sampleRate = 44100.0, .blockSize = 333 } })
    {
        const TransportSettings settings { .bpm = bpm, .timeSignature = {}, .loop = true, .countIn = false };
        auto sequencer = startedSequencer (&groove, settings, sampleRate);
        const auto hits = only (run (sequencer, static_cast<std::int64_t> (3600.0 * sampleRate), blockSize, settings), Kind::hit);

        const auto samplesPerTick = sampleRate * 60.0 / (bpm * static_cast<double> (quarter));
        INFO ("bpm " << bpm << ", sample rate " << sampleRate << ", block size " << blockSize);
        REQUIRE (hits.size() > 3000);

        std::size_t mismatches = 0;
        for (std::size_t i = 0; i < hits.size(); ++i)
        {
            const auto tick = static_cast<double> (static_cast<std::int64_t> (i) * quarter);
            if (hits[i].sample != std::llround (tick * samplesPerTick))
                ++mismatches;
        }

        CHECK (mismatches == 0);
    }
}

TEST_CASE ("Sequencer clicks on every beat and accents the first beat of a bar", "[sequencer]")
{
    const auto groove = rockGroove();

    auto fourFour = startedSequencer (&groove, {});
    const auto events = run (fourFour, std::int64_t { 2 } * 96000, 512, {});
    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, 96000 });
    CHECK (samplesOf (only (events, Kind::click)) == std::vector<std::int64_t> { 24000, 48000, 72000, 120000, 144000, 168000 });

    // 6/8: a click on every eighth note (12000 samples), accented every six.
    const TransportSettings sixEight { .bpm = 120.0, .timeSignature = { .numerator = 6, .denominator = 8 }, .loop = true, .countIn = false };
    auto compound = startedSequencer (nullptr, sixEight);
    const auto compoundEvents = run (compound, 72000, 512, sixEight);
    CHECK (samplesOf (only (compoundEvents, Kind::accentedClick)) == std::vector<std::int64_t> { 0 });
    CHECK (only (compoundEvents, Kind::click).size() == 5);
}

TEST_CASE ("Sequencer counts in one bar before the groove", "[sequencer]")
{
    const auto groove = rockGroove();
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };
    auto sequencer = startedSequencer (&groove, settings);

    CHECK (sequencer.position().countingIn);

    std::int64_t position = 0;
    const auto countIn = run (sequencer, 96000, 512, settings, position);
    CHECK (only (countIn, Kind::hit).empty());
    REQUIRE (countIn.size() == 4);
    CHECK (countIn[0].kind == Kind::accentedClick);
    CHECK (countIn[0].countIn);
    CHECK (countIn[3].countIn);
    CHECK (samplesOf (countIn) == std::vector<std::int64_t> { 0, 24000, 48000, 72000 });

    const auto groovePart = run (sequencer, 1, 512, settings, position);
    CHECK_FALSE (sequencer.position().countingIn);
    REQUIRE (groovePart.size() == 2); // the first hit and the accented click of bar 1
    CHECK (groovePart[0].sample == 96000);
    CHECK_FALSE (groovePart[1].countIn);
}

TEST_CASE ("Sequencer changes the time signature at the next bar line", "[sequencer]")
{
    auto sequencer = startedSequencer (nullptr, {});

    std::int64_t position = 0;
    auto events = run (sequencer, 30000, 512, {}, position);
    const TransportSettings threeFour { .bpm = 120.0, .timeSignature = { .numerator = 3, .denominator = 4 }, .loop = true, .countIn = false };
    const auto later = run (sequencer, 96000 + 3 * 24000 + 1, 512, threeFour, position);
    events.insert (events.end(), later.begin(), later.end());

    // The 4/4 bar finishes; from sample 96000 bars have three beats.
    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, 96000, 168000 });
}

TEST_CASE ("Sequencer continues where it stopped when the output is full", "[sequencer]")
{
    const auto groove = rockGroove();
    auto reference = startedSequencer (&groove, {});
    const auto expected = run (reference, 96000, 96000, {});

    auto sequencer = startedSequencer (&groove, {});
    std::vector<TimedEvent> events;
    std::array<SequencerEvent, 1> tiny {};
    std::int64_t position = 0;

    while (position < 96000)
    {
        const auto result = sequencer.advance (static_cast<int> (96000 - position), {}, tiny);
        for (std::size_t i = 0; i < result.eventCount; ++i)
            events.push_back ({ .sample = position + tiny.at (i).offset, .kind = tiny.at (i).kind, .note = tiny.at (i).note, .countIn = tiny.at (i).countIn });
        position += result.samplesDone;
    }

    CHECK (events == expected);
}

TEST_CASE ("Sequencer reports the bar and beat", "[sequencer]")
{
    const auto groove = rockGroove (2);
    auto sequencer = startedSequencer (&groove, {});

    std::int64_t position = 0;
    static_cast<void> (run (sequencer, 96000 + 2 * 24000 + 5, 512, {}, position));
    auto now = sequencer.position();
    CHECK (now.playing);
    CHECK (now.bar == 1);
    CHECK (now.beat == 2);

    static_cast<void> (run (sequencer, std::int64_t { 2 } * 24000, 512, {}, position)); // past the loop end
    now = sequencer.position();
    CHECK (now.bar == 0);
    CHECK (now.beat == 0);

    sequencer.stop();
    CHECK_FALSE (sequencer.position().playing);
}

TEST_CASE ("Sequencer continues at the same position in a new groove", "[sequencer]")
{
    const auto first = rockGroove();
    Groove second = rockGroove();
    for (auto& hit : second.hits)
        hit.note = 42;

    auto sequencer = startedSequencer (&first, {});
    std::int64_t position = 0;
    static_cast<void> (run (sequencer, 30000, 512, {}, position));

    sequencer.setGroove (&second);
    const auto hits = only (run (sequencer, 66001, 512, {}, position), Kind::hit);

    REQUIRE (hits.size() == 3);
    CHECK (hits[0].sample == 48000);
    CHECK (hits[0].note == 42);
}

//==============================================================================
// Songs: the sequencer plays an arrangement with its time signature map (docs/PLAN_M5.md).

namespace
{
    constexpr TimeSignature sevenEight { .numerator = 7, .denominator = 8 };
    constexpr std::int64_t eighth = quarter / 2;

    /** A groove with a hit of the given note on every beat. */
    Groove beatGroove (TimeSignature timeSignature, int note, int bars = 1)
    {
        Groove groove;
        groove.name = "beats";
        groove.timeSignature = timeSignature;
        groove.lengthInTicks = bars * ticksPerBar (timeSignature);

        for (std::int64_t tick = 0; tick < groove.lengthInTicks; tick += ticksPerBeat (timeSignature))
            groove.hits.push_back ({ .tick = tick, .note = note, .velocity = 100 });

        return groove;
    }

    /** A song of clips laid out one after another, starting at bar 0; a groove with no hits makes a gap. */
    Arrangement songOf (const std::vector<Groove>& grooves)
    {
        SongDescription song;
        std::int64_t nextBar = 0;

        for (const auto& groove : grooves)
        {
            const auto bars = groove.lengthInTicks / ticksPerBar (groove.timeSignature);
            if (! groove.hits.empty())
                song.clips.push_back ({ .startBar = nextBar, .lengthBars = bars, .groove = groove, .fill = std::nullopt, .crashOnDownbeat = false });
            nextBar += bars;
        }

        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        auto arrangement = std::move (result.arrangement).value_or (Arrangement {});
        // A trailing gap still counts towards the song's length.
        arrangement.lengthInBars = nextBar;
        arrangement.lengthInTicks = tickAtBar (arrangement, nextBar);
        return arrangement;
    }

    Sequencer startedSequencer (const Arrangement* arrangement, const TransportSettings& settings, double sampleRate = 48000.0)
    {
        Sequencer sequencer;
        sequencer.prepare (sampleRate);
        sequencer.setArrangement (arrangement);
        sequencer.start (settings);
        return sequencer;
    }

    // At 120 BPM and 48 kHz a quarter note is 24000 samples, an eighth 12000.
    constexpr std::int64_t quarterSamples = 24000;
    constexpr std::int64_t eighthSamples = 12000;
    constexpr std::int64_t fourFourBar = 4 * quarterSamples; // 96000
    constexpr std::int64_t sevenEightBar = 7 * eighthSamples; // 84000
} // namespace

TEST_CASE ("Sequencer plays an arrangement across a time signature change", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove ({}, 36), beatGroove (sevenEight, 38) });
    auto sequencer = startedSequencer (&song, {});

    const auto hits = only (run (sequencer, fourFourBar + sevenEightBar, 512, {}), Kind::hit);

    std::vector<std::int64_t> expected { 0, 24000, 48000, 72000 };
    for (std::int64_t i = 0; i < 7; ++i)
        expected.push_back (fourFourBar + i * eighthSamples);
    CHECK (samplesOf (hits) == expected);
    REQUIRE (hits.size() == 11);
    CHECK (hits[3].note == 36);
    CHECK (hits[4].note == 38);
}

TEST_CASE ("Sequencer clicks in the time signature of the arrangement, not the transport's", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove ({}, 36), beatGroove (sevenEight, 38) });
    // The transport's 3/4 must not matter while a song plays.
    const TransportSettings threeFour { .bpm = 120.0, .timeSignature = { .numerator = 3, .denominator = 4 }, .loop = true, .countIn = false };
    auto sequencer = startedSequencer (&song, threeFour);

    const auto events = run (sequencer, 2 * (fourFourBar + sevenEightBar), 512, threeFour);

    const auto loop = fourFourBar + sevenEightBar;
    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, fourFourBar, loop, loop + fourFourBar });

    std::vector<std::int64_t> clicks;
    for (const auto start : { std::int64_t { 0 }, loop })
    {
        for (std::int64_t beat = 1; beat < 4; ++beat)
            clicks.push_back (start + beat * quarterSamples);
        for (std::int64_t beat = 1; beat < 7; ++beat)
            clicks.push_back (start + fourFourBar + beat * eighthSamples);
    }
    CHECK (samplesOf (only (events, Kind::click)) == clicks);
}

TEST_CASE ("Sequencer keeps the time signature of the clip before a gap", "[sequencer][song]")
{
    Groove gap = beatGroove (sevenEight, 0);
    gap.hits.clear();
    const auto song = songOf ({ beatGroove (sevenEight, 38), gap, beatGroove ({}, 36) });
    auto sequencer = startedSequencer (&song, {});

    const auto events = run (sequencer, 2 * sevenEightBar + fourFourBar, 512, {});

    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, sevenEightBar, 2 * sevenEightBar });
    CHECK (only (events, Kind::click).size() == 6 + 6 + 3);
    CHECK (only (events, Kind::hit).size() == 7 + 4);
}

TEST_CASE ("Sequencer reports the bar and beat of an arrangement", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove ({}, 36), beatGroove (sevenEight, 38, 2) });
    auto sequencer = startedSequencer (&song, {});

    std::int64_t position = 0;
    static_cast<void> (run (sequencer, fourFourBar + sevenEightBar + 3 * eighthSamples + 5, 512, {}, position));
    auto now = sequencer.position();
    CHECK (now.bar == 2);
    CHECK (now.beat == 3);
    CHECK (now.tick == Catch::Approx (static_cast<double> (4 * quarter + 7 * eighth + 3 * eighth) + 5.0 * static_cast<double> (quarter) / static_cast<double> (quarterSamples)));

    static_cast<void> (run (sequencer, 4 * eighthSamples, 512, {}, position)); // past the song's end: the loop starts again
    now = sequencer.position();
    CHECK (now.bar == 0);
    CHECK (now.beat == 0);
}

TEST_CASE ("Sequencer plays an arrangement once and stops with loop off", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove ({}, 36), beatGroove (sevenEight, 38) });
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };
    auto sequencer = startedSequencer (&song, settings);

    std::int64_t position = 0;
    bool finished = false;
    const auto events = run (sequencer, 3 * fourFourBar, 512, settings, position, &finished);

    CHECK (only (events, Kind::hit).size() == 11);
    CHECK (finished);
    CHECK_FALSE (sequencer.isPlaying());
}

TEST_CASE ("Sequencer counts in with the time signature of the song's first bar", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove (sevenEight, 38) });
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };
    auto sequencer = startedSequencer (&song, settings);

    std::int64_t position = 0;
    const auto countIn = run (sequencer, sevenEightBar, 512, settings, position);

    CHECK (only (countIn, Kind::hit).empty());
    REQUIRE (countIn.size() == 7);
    CHECK (countIn[0].kind == Kind::accentedClick);
    CHECK (countIn[6].countIn);

    const auto first = run (sequencer, 1, 512, settings, position);
    REQUIRE (first.size() == 2);
    CHECK (first[0].sample == sevenEightBar);
    CHECK (first[0].kind == Kind::hit);
}

TEST_CASE ("Sequencer plays the metronome in 4/4 for an empty song", "[sequencer][song]")
{
    const auto song = songOf ({});
    auto sequencer = startedSequencer (&song, {});

    const auto events = run (sequencer, 2 * fourFourBar, 512, {});

    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, fourFourBar });
    CHECK (only (events, Kind::click).size() == 6);
    CHECK (only (events, Kind::hit).empty());
}

TEST_CASE ("Sequencer output for an arrangement does not depend on the block size", "[sequencer][song]")
{
    const auto song = songOf ({ beatGroove ({}, 36, 2), beatGroove (sevenEight, 38), beatGroove ({ .numerator = 5, .denominator = 16 }, 42, 3) });
    const TransportSettings settings { .bpm = 97.3, .timeSignature = {}, .loop = true, .countIn = true };

    auto reference = startedSequencer (&song, settings, 44100.0);
    const auto expected = run (reference, 600000, 512, settings);
    REQUIRE (expected.size() > 40);

    for (const int blockSize : { 1, 64, 333, 4096 })
    {
        auto sequencer = startedSequencer (&song, settings, 44100.0);
        INFO ("block size " << blockSize);
        CHECK (run (sequencer, 600000, blockSize, settings) == expected);
    }
}

TEST_CASE ("Sequencer continues at the same position when the arrangement changes", "[sequencer][song]")
{
    const auto first = songOf ({ beatGroove ({}, 36, 2) });
    const auto second = songOf ({ beatGroove ({}, 36), beatGroove (sevenEight, 38) });
    auto sequencer = startedSequencer (&first, {});

    // Halfway through the second bar, the song changes to one whose second bar is in 7/8.
    std::int64_t position = 0;
    static_cast<void> (run (sequencer, fourFourBar + 30000, 512, {}, position));
    sequencer.setArrangement (&second);
    const auto events = run (sequencer, sevenEightBar - 30000 + 1, 512, {}, position);

    // The 7/8 bar started at 96000: its eighths at 132000, 144000, … and the loop at 180000.
    CHECK (samplesOf (only (events, Kind::hit)) == std::vector<std::int64_t> { 132000, 144000, 156000, 168000, 180000 });
    CHECK (samplesOf (only (events, Kind::click)) == std::vector<std::int64_t> { 132000, 144000, 156000, 168000 });
    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 180000 });
    CHECK (sequencer.position().bar == 0);
}

TEST_CASE ("Sequencer switches between a groove and an arrangement", "[sequencer][song]")
{
    const auto groove = rockGroove();
    const auto song = songOf ({ beatGroove (sevenEight, 38) });
    auto sequencer = startedSequencer (&song, {});

    std::int64_t position = 0;
    static_cast<void> (run (sequencer, 1000, 512, {}, position));
    sequencer.setGroove (&groove);
    // The groove plays in the transport's 4/4 from its own loop: its hits are at quarter notes.
    const auto hits = only (run (sequencer, quarterSamples, 512, {}, position), Kind::hit);
    CHECK (samplesOf (hits) == std::vector<std::int64_t> { quarterSamples });
    CHECK (hits[0].note == 38);
}

//==============================================================================
// Songs: the tempo map (docs/PLAN_M5.md).

namespace
{
    /** A song of 4/4 bars with a quarter-note hit on every beat and the given tempo changes. */
    Arrangement songWithTempos (std::int64_t bars, std::vector<TempoChange> tempoChanges)
    {
        SongDescription song;
        for (std::int64_t start = 0; start < bars; start += maxClipBars)
            song.clips.push_back ({ .startBar = start, .lengthBars = std::min (maxClipBars, bars - start), .groove = beatGroove ({}, 36), .fill = std::nullopt, .crashOnDownbeat = false });
        song.tempoChanges = std::move (tempoChanges);
        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        return std::move (result.arrangement).value_or (Arrangement {});
    }

    /** The exact sample of a tick under a tempo map, rounded once: no error builds up over changes. */
    std::int64_t exactSample (const Arrangement& song, std::int64_t tick, double sampleRate)
    {
        double sample = 0.0;
        for (std::size_t i = 0; i < song.tempoChanges.size(); ++i)
        {
            const auto& change = song.tempoChanges[i];
            const auto end = i + 1 < song.tempoChanges.size() ? std::min (song.tempoChanges[i + 1].tick, tick) : tick;
            if (end <= change.tick)
                break;
            const auto samplesPerTick = sampleRate * 60.0 / (change.bpm * static_cast<double> (quarter));
            sample += static_cast<double> (end - change.tick) * samplesPerTick;
        }
        return std::llround (sample);
    }
} // namespace

TEST_CASE ("Sequencer changes the song's tempo on the exact tick", "[sequencer][song]")
{
    const auto song = songWithTempos (2, { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 60.0 } });
    auto sequencer = startedSequencer (&song, {});

    // One bar at 120 BPM (96000 samples), one at 60 BPM (192000 samples), then the loop at 120 again.
    const auto hits = only (run (sequencer, 288000 + 48001, 777, {}), Kind::hit);

    CHECK (samplesOf (hits) == std::vector<std::int64_t> { 0, 24000, 48000, 72000, 96000, 144000, 192000, 240000, 288000, 312000, 336000 });
}

TEST_CASE ("Sequencer ignores the transport's tempo while a song plays", "[sequencer][song]")
{
    const auto song = songWithTempos (2, { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 60.0 } });
    const TransportSettings fast { .bpm = 200.0, .timeSignature = {}, .loop = true, .countIn = false };
    auto sequencer = startedSequencer (&song, fast);

    const auto hits = only (run (sequencer, 288000, 512, fast), Kind::hit);

    CHECK (samplesOf (hits) == std::vector<std::int64_t> { 0, 24000, 48000, 72000, 96000, 144000, 192000, 240000 });
}

TEST_CASE ("Sequencer counts in at the song's first tempo", "[sequencer][song]")
{
    const auto song = songWithTempos (1, { { .bar = 0, .bpm = 60.0 } });
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };
    auto sequencer = startedSequencer (&song, settings);

    const auto events = run (sequencer, 4 * 48000 + 1, 512, settings);

    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, 192000 });
    CHECK (samplesOf (only (events, Kind::hit)) == std::vector<std::int64_t> { 192000 });
}

TEST_CASE ("Sequencer takes the tempo at the position when the song changes while playing", "[sequencer][song]")
{
    const auto first = songWithTempos (2, { { .bar = 0, .bpm = 120.0 } });
    const auto second = songWithTempos (2, { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 60.0 } });
    auto sequencer = startedSequencer (&first, {});

    // At sample 108000 (bar 2, half a beat in) the second bar becomes 60 BPM.
    std::int64_t position = 0;
    static_cast<void> (run (sequencer, 108000, 512, {}, position));
    sequencer.setArrangement (&second);
    const auto hits = only (run (sequencer, 120001, 512, {}, position), Kind::hit);

    // Half a beat left until tick 4800: 24000 samples at 60 BPM.
    CHECK (samplesOf (hits) == std::vector<std::int64_t> { 132000, 180000, 228000 });
}

TEST_CASE ("Sequencer output for a song with tempo changes does not depend on the block size", "[sequencer][song]")
{
    const auto song = songWithTempos (6, { { .bar = 0, .bpm = 97.3 }, { .bar = 1, .bpm = 180.0 }, { .bar = 3, .bpm = 61.5 }, { .bar = 5, .bpm = 240.0 } });
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };

    for (const double humanize : { 0.0, 1.0 })
    {
        auto reference = startedSequencer (&song, settings, 44100.0);
        reference.setHumanize (humanize, humanize);
        const auto expected = run (reference, 1'500'000, 512, settings);
        REQUIRE (expected.size() > 60);

        for (const int blockSize : { 1, 64, 333, 4096 })
        {
            auto sequencer = startedSequencer (&song, settings, 44100.0);
            sequencer.setHumanize (humanize, humanize);
            INFO ("humanize " << humanize << ", block size " << blockSize);
            CHECK (run (sequencer, 1'500'000, blockSize, settings) == expected);
        }
    }
}

TEST_CASE ("Sequencer does not drift over a long song with many tempo changes", "[sequencer][song]")
{
    // 400 bars with a new tempo every 4 bars, played once through.
    std::vector<TempoChange> tempos;
    tempos.reserve (100);
    for (std::int64_t start = 0; start < 400; start += 4)
        tempos.push_back ({ .bar = start, .bpm = 60.0 + static_cast<double> ((start * 37) % 181) + 0.37 });
    const auto song = songWithTempos (400, tempos);

    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };
    auto sequencer = startedSequencer (&song, settings, 44100.0);
    std::int64_t position = 0;
    bool finished = false;
    const auto hits = only (run (sequencer, exactSample (song, song.lengthInTicks, 44100.0) + 1, 333, settings, position, &finished), Kind::hit);

    REQUIRE (hits.size() == 1600);
    CHECK (finished);
    std::size_t mismatches = 0;
    for (std::size_t i = 0; i < hits.size(); ++i)
        if (hits[i].sample != exactSample (song, static_cast<std::int64_t> (i) * quarter, 44100.0))
            ++mismatches;
    CHECK (mismatches == 0);
}

TEST_CASE ("Humanize keeps every hit across the song's tempo changes", "[sequencer][song][humanize]")
{
    // Tempo jumps from 60 to 300 BPM and back: hits after a jump to a faster tempo come much earlier.
    const auto song = songWithTempos (4, { { .bar = 0, .bpm = 60.0 }, { .bar = 1, .bpm = 300.0 }, { .bar = 2, .bpm = 60.0 }, { .bar = 3, .bpm = 300.0 } });
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };

    auto sequencer = startedSequencer (&song, settings);
    sequencer.setHumanize (1.0, 0.0);
    std::int64_t position = 0;
    const auto hits = only (run (sequencer, exactSample (song, song.lengthInTicks, 48000.0) + 4800, 4096, settings, position), Kind::hit);

    REQUIRE (hits.size() == 16);
    const auto maxShift = static_cast<std::int64_t> (std::ceil (maxHumanizeSeconds * 48000.0));
    for (std::size_t i = 0; i < hits.size(); ++i)
    {
        INFO ("hit " << i);
        CHECK (std::abs (hits[i].sample - exactSample (song, static_cast<std::int64_t> (i) * quarter, 48000.0)) <= maxShift);
    }
}

//==============================================================================
// Songs: start bar, loop range and end (docs/PLAN_M5.md).

namespace
{
    /** Four 4/4 bars; bar k has a hit of note 36 + k on every beat. */
    SongDescription fourBarSong()
    {
        SongDescription song;
        for (std::int64_t index = 0; index < 4; ++index)
            song.clips.push_back ({ .startBar = index, .lengthBars = 1, .groove = beatGroove ({}, 36 + static_cast<int> (index)), .fill = std::nullopt, .crashOnDownbeat = false });
        return song;
    }

    Arrangement arranged (const SongDescription& song)
    {
        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        return std::move (result.arrangement).value_or (Arrangement {});
    }

    Sequencer startedAt (const Arrangement* arrangement, std::int64_t startBar, const TransportSettings& settings, double sampleRate = 48000.0)
    {
        Sequencer sequencer;
        sequencer.prepare (sampleRate);
        sequencer.setArrangement (arrangement);
        sequencer.setSongStart (startBar);
        sequencer.start (settings);
        return sequencer;
    }

    /** The note of the first hit in each bar of 96000 samples. */
    std::vector<int> barNotes (const std::vector<TimedEvent>& hits)
    {
        std::vector<int> notes;
        for (const auto& hit : hits)
            if (hit.sample % fourFourBar == 0)
                notes.push_back (hit.note);
        return notes;
    }

    constexpr TransportSettings loopOff { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };
} // namespace

TEST_CASE ("Sequencer starts a song at the start bar", "[sequencer][song]")
{
    const auto song = arranged (fourBarSong());
    auto sequencer = startedAt (&song, 2, loopOff);

    CHECK (sequencer.position().bar == 2);
    std::int64_t position = 0;
    bool finished = false;
    const auto hits = only (run (sequencer, 3 * fourFourBar, 512, loopOff, position, &finished), Kind::hit);

    CHECK (barNotes (hits) == std::vector<int> { 38, 39 });
    CHECK (hits.size() == 8);
    CHECK (finished);
}

TEST_CASE ("Sequencer counts in with the time signature and tempo of the start bar", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.clips[1].groove = beatGroove (sevenEight, 37);
    description.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 60.0 } };
    const auto song = arranged (description);
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };
    auto sequencer = startedAt (&song, 1, settings);

    CHECK (sequencer.position().countingIn);
    std::int64_t position = 0;
    const auto countIn = run (sequencer, std::int64_t { 7 } * 24000, 512, settings, position);

    // An eighth note at 60 BPM is 24000 samples.
    CHECK (samplesOf (countIn) == std::vector<std::int64_t> { 0, 24000, 48000, 72000, 96000, 120000, 144000 });
    CHECK (countIn[0].kind == Kind::accentedClick);
    CHECK (countIn[6].countIn);

    const auto first = run (sequencer, 1, 512, settings, position);
    REQUIRE (first.size() == 2);
    CHECK (first[0].kind == Kind::hit);
    CHECK (first[0].note == 37);
    CHECK_FALSE (first[1].countIn);
    CHECK (sequencer.position().bar == 1);
}

TEST_CASE ("Sequencer repeats the loop range", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.loopRange = BarRange { .startBar = 1, .endBar = 3 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 0, {});

    const auto hits = only (run (sequencer, 7 * fourFourBar, 777, {}), Kind::hit);

    CHECK (barNotes (hits) == std::vector<int> { 36, 37, 38, 37, 38, 37, 38 });
}

TEST_CASE ("Sequencer plays to the song's end before looping when it starts after the loop range", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.loopRange = BarRange { .startBar = 1, .endBar = 2 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 3, {});

    CHECK (sequencer.position().bar == 3);
    const auto hits = only (run (sequencer, 3 * fourFourBar, 512, {}), Kind::hit);
    CHECK (barNotes (hits) == std::vector<int> { 39, 37, 37 });
}

TEST_CASE ("Sequencer starts at bar 1 when the start bar is past the song's end", "[sequencer][song]")
{
    const auto song = arranged (fourBarSong());
    auto sequencer = startedAt (&song, 4, loopOff);

    CHECK (sequencer.position().bar == 0);
    const auto hits = only (run (sequencer, fourFourBar, 512, loopOff), Kind::hit);
    CHECK (barNotes (hits) == std::vector<int> { 36 });
}

TEST_CASE ("Sequencer plays to the song's end with loop off, whatever the loop range", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.loopRange = BarRange { .startBar = 1, .endBar = 2 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 0, loopOff);

    std::int64_t position = 0;
    bool finished = false;
    const auto hits = only (run (sequencer, 5 * fourFourBar, 512, loopOff, position, &finished), Kind::hit);

    CHECK (barNotes (hits) == std::vector<int> { 36, 37, 38, 39 });
    CHECK (finished);
}

TEST_CASE ("Sequencer returns to the tempo and time signature of the loop start", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.clips[1].groove = beatGroove (sevenEight, 37);
    description.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 1, .bpm = 60.0 }, { .bar = 2, .bpm = 120.0 } };
    description.loopRange = BarRange { .startBar = 1, .endBar = 3 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 1, {});

    // Bar 2 (7/8 at 60 BPM) lasts 168000 samples, bar 3 (4/4 at 120 BPM) 96000.
    const auto events = run (sequencer, 264000 + 24000 + 1, 512, {});

    CHECK (samplesOf (only (events, Kind::accentedClick)) == std::vector<std::int64_t> { 0, 168000, 264000 });
    const auto clicks = samplesOf (only (events, Kind::click));
    REQUIRE_FALSE (clicks.empty());
    CHECK (clicks.back() == 288000);
    CHECK (only (events, Kind::hit).back().note == 37);
}

TEST_CASE ("Sequencer plays on to the song's end when loop is turned off", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.loopRange = BarRange { .startBar = 0, .endBar = 2 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 0, {});

    std::int64_t position = 0;
    auto hits = only (run (sequencer, 50000, 512, {}, position), Kind::hit);
    bool finished = false;
    const auto rest = only (run (sequencer, 5 * fourFourBar, 512, loopOff, position, &finished), Kind::hit);
    hits.insert (hits.end(), rest.begin(), rest.end());

    CHECK (barNotes (hits) == std::vector<int> { 36, 37, 38, 39 });
    CHECK (finished);
}

TEST_CASE ("Sequencer finishes the song before looping when loop is turned on past the loop range", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.loopRange = BarRange { .startBar = 0, .endBar = 2 };
    const auto song = arranged (description);
    auto sequencer = startedAt (&song, 0, loopOff);

    std::int64_t position = 0;
    auto hits = only (run (sequencer, 2 * fourFourBar + 50000, 512, loopOff, position), Kind::hit);
    const auto rest = only (run (sequencer, 3 * fourFourBar, 512, {}, position), Kind::hit);
    hits.insert (hits.end(), rest.begin(), rest.end());

    CHECK (barNotes (hits) == std::vector<int> { 36, 37, 38, 39, 36, 37 });
}

TEST_CASE ("Sequencer output with a start bar and a loop range does not depend on the block size", "[sequencer][song]")
{
    auto description = fourBarSong();
    description.clips[2].groove = beatGroove (sevenEight, 38);
    description.tempoChanges = { { .bar = 0, .bpm = 97.3 }, { .bar = 2, .bpm = 181.0 }, { .bar = 3, .bpm = 75.0 } };
    description.loopRange = BarRange { .startBar = 1, .endBar = 4 };
    const auto song = arranged (description);
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };

    auto reference = startedAt (&song, 2, settings, 44100.0);
    reference.setHumanize (1.0, 1.0);
    const auto expected = run (reference, 1'000'000, 512, settings);
    REQUIRE (expected.size() > 60);

    for (const int blockSize : { 1, 64, 333, 4096 })
    {
        auto sequencer = startedAt (&song, 2, settings, 44100.0);
        sequencer.setHumanize (1.0, 1.0);
        INFO ("block size " << blockSize);
        CHECK (run (sequencer, 1'000'000, blockSize, settings) == expected);
    }
}
