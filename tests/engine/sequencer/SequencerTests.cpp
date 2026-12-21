#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/Sequencer.h>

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
