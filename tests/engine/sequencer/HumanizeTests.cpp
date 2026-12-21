#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/Sequencer.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>

using namespace dc;
using Kind = SequencerEvent::Kind;

namespace
{
    constexpr double rate = 48000.0;
    constexpr std::int64_t quarter = ticksPerQuarterNote;
    constexpr std::int64_t quarterSamples = 24000; // at 120 BPM
    constexpr std::int64_t barSamples = 4 * quarterSamples;
    constexpr auto maxShift = static_cast<std::int64_t> (maxHumanizeSeconds * rate);

    struct Event
    {
        std::int64_t sample = 0;
        Kind kind = Kind::hit;
        int note = 0;
        int velocity = 0;

        bool operator== (const Event&) const = default;
    };

    /** Eighth notes on the hi-hat plus kick and snare, velocity 100 (127 on the downbeat). */
    Groove eighthGroove()
    {
        Groove groove;
        groove.lengthInTicks = 4 * quarter;
        for (std::int64_t step = 0; step < 8; ++step)
        {
            groove.hits.push_back ({ .tick = step * quarter / 2, .note = 42, .velocity = step == 0 ? 127 : 100 });
            if (step % 4 == 0)
                groove.hits.push_back ({ .tick = step * quarter / 2, .note = step == 0 ? 36 : 38, .velocity = 100 });
        }
        return groove;
    }

    /** The nominal (unhumanized) sample of every groove hit in pass `pass`. */
    std::int64_t nominalSample (const GrooveHit& hit, std::int64_t pass)
    {
        return pass * barSamples + hit.tick * quarterSamples / quarter;
    }

    struct Run
    {
        std::vector<Event> events;
        bool ordered = true; // offsets never go backwards within a block
    };

    Run run (const Groove& groove, std::int64_t numSamples, int blockSize, double timing, double velocity, const TransportSettings& settings = {})
    {
        Sequencer sequencer;
        sequencer.prepare (rate);
        sequencer.setGroove (&groove);
        sequencer.setHumanize (timing, velocity);
        sequencer.start (settings);

        Run result;
        std::array<SequencerEvent, 64> buffer {};
        std::int64_t position = 0;

        while (position < numSamples && sequencer.isPlaying())
        {
            const auto block = sequencer.advance (static_cast<int> (std::min<std::int64_t> (blockSize, numSamples - position)), settings, buffer);
            int last = 0;

            for (std::size_t i = 0; i < block.eventCount; ++i)
            {
                const auto& event = buffer.at (i);
                result.ordered = result.ordered && event.offset >= last;
                last = event.offset;
                result.events.push_back ({ .sample = position + event.offset, .kind = event.kind, .note = event.note, .velocity = event.velocity });
            }

            position += block.samplesDone;
        }

        return result;
    }

    std::vector<Event> hitsOf (const std::vector<Event>& events)
    {
        std::vector<Event> hits;
        for (const auto& event : events)
            if (event.kind == Kind::hit)
                hits.push_back (event);
        return hits;
    }

    /** Matches the played hits to the groove hits of each pass (by note, in order) and returns
        each one's deviation from its nominal sample, pass by pass. */
    std::vector<std::vector<std::int64_t>> deviations (const Groove& groove, const std::vector<Event>& hits, std::int64_t passes)
    {
        std::vector<std::vector<std::int64_t>> result;
        std::map<int, std::vector<Event>> byNote;
        for (const auto& hit : hits)
            byNote[hit.note].push_back (hit);

        std::map<int, std::size_t> used;
        for (std::int64_t pass = 0; pass < passes; ++pass)
        {
            std::vector<std::int64_t> passDeviations;
            for (const auto& hit : groove.hits)
            {
                auto& index = used[hit.note];
                REQUIRE (index < byNote[hit.note].size());
                passDeviations.push_back (byNote[hit.note][index++].sample - nominalSample (hit, pass));
            }
            result.push_back (passDeviations);
        }
        return result;
    }
} // namespace

TEST_CASE ("Humanize moves hits by at most the maximum shift, without losing or doubling any", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    constexpr std::int64_t passes = 20;
    const auto result = run (groove, passes * barSamples, 512, 1.0, 0.0);
    const auto hits = hitsOf (result.events);

    // The last hits of the last pass may be late enough to fall past the end of the run.
    CHECK (hits.size() >= static_cast<std::size_t> (passes) * groove.hits.size() - 2);
    CHECK (result.ordered);

    const auto shifts = deviations (groove, hits, passes - 1);
    std::set<std::int64_t> distinct;

    for (const auto& pass : shifts)
        for (const auto shift : pass)
        {
            CHECK (std::abs (shift) <= maxShift);
            distinct.insert (shift);
        }

    CHECK (distinct.size() > 20); // they really vary
}

TEST_CASE ("Humanize varies from one loop pass to the next", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const auto shifts = deviations (groove, hitsOf (run (groove, 3 * barSamples, 512, 1.0, 0.0).events), 2);

    CHECK (shifts[0] != shifts[1]);
}

TEST_CASE ("Humanize prefers small deviations", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    constexpr std::int64_t passes = 100;
    const auto shifts = deviations (groove, hitsOf (run (groove, passes * barSamples, 1024, 1.0, 0.0).events), passes - 1);

    std::size_t small = 0;
    std::size_t total = 0;
    for (const auto& pass : shifts)
        for (const auto shift : pass)
        {
            ++total;
            if (std::abs (shift) <= maxShift / 2)
                ++small;
        }

    // A triangular distribution puts 75 % within half the maximum; a uniform one 50 %.
    CHECK (static_cast<double> (small) / static_cast<double> (total) > 0.68);
}

TEST_CASE ("Humanize scales with the amount", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const auto shifts = deviations (groove, hitsOf (run (groove, 10 * barSamples, 512, 0.25, 0.0).events), 9);

    for (const auto& pass : shifts)
        for (const auto shift : pass)
            CHECK (std::abs (shift) <= maxShift / 4 + 1);
}

TEST_CASE ("Humanize output does not depend on the block size", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const auto expected = run (groove, 6 * barSamples, 512, 0.8, 0.6).events;

    for (const int blockSize : { 1, 64, 333, 4096 })
    {
        INFO ("block size " << blockSize);
        CHECK (run (groove, 6 * barSamples, blockSize, 0.8, 0.6).events == expected);
    }
}

TEST_CASE ("Humanize at zero changes nothing", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const auto hits = hitsOf (run (groove, 4 * barSamples, 512, 0.0, 0.0).events);

    REQUIRE (hits.size() == 4 * groove.hits.size());
    for (std::size_t i = 0; i < hits.size(); ++i)
    {
        const auto& hit = groove.hits.at (i % groove.hits.size());
        CHECK (hits[i].sample == nominalSample (hit, static_cast<std::int64_t> (i / groove.hits.size())));
        CHECK (hits[i].velocity == hit.velocity);
    }
}

TEST_CASE ("Humanize leaves the metronome exact", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = true, .countIn = true };
    const auto events = run (groove, 5 * barSamples, 256, 1.0, 1.0, settings).events;

    std::vector<std::int64_t> clicks;
    for (const auto& event : events)
        if (event.kind != Kind::hit)
            clicks.push_back (event.sample);

    REQUIRE (clicks.size() == 20);
    for (std::size_t i = 0; i < clicks.size(); ++i)
        CHECK (clicks[i] == static_cast<std::int64_t> (i) * quarterSamples);
}

TEST_CASE ("Humanize varies velocities within the maximum and keeps them in range", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const auto hits = hitsOf (run (groove, 20 * barSamples, 512, 0.0, 1.0).events);

    std::set<int> velocities;
    for (std::size_t i = 0; i < hits.size(); ++i)
    {
        const auto& hit = groove.hits.at (i % groove.hits.size());
        CHECK (hits[i].sample == nominalSample (hit, static_cast<std::int64_t> (i / groove.hits.size()))); // timing untouched
        CHECK (hits[i].velocity >= 1);
        CHECK (hits[i].velocity <= 127);
        CHECK (std::abs (hits[i].velocity - hit.velocity) <= static_cast<int> (std::ceil (hit.velocity * maxHumanizeVelocity)));
        velocities.insert (hits[i].velocity);
    }

    CHECK (velocities.size() > 10);
}

TEST_CASE ("Humanize keeps every hit across tempo changes", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();

    // Alternates between 120 and 180 BPM every block and counts the hits per note.
    const auto hitsPerNote = [&groove] (double timing)
    {
        Sequencer sequencer;
        sequencer.prepare (rate);
        sequencer.setGroove (&groove);
        sequencer.setHumanize (timing, 0.0);
        sequencer.start ({});

        std::array<SequencerEvent, 64> buffer {};
        std::map<int, int> counts;

        for (int block = 0; block < 3000; ++block)
        {
            const TransportSettings settings { .bpm = block % 2 == 0 ? 120.0 : 180.0, .timeSignature = {}, .loop = true, .countIn = false };
            const auto result = sequencer.advance (480, settings, buffer);
            for (std::size_t i = 0; i < result.eventCount; ++i)
                if (buffer.at (i).kind == Kind::hit)
                    ++counts[buffer.at (i).note];
        }

        return counts;
    };

    const auto exact = hitsPerNote (0.0);
    const auto humanized = hitsPerNote (1.0);

    REQUIRE (exact.at (42) > 100); // 30 s at 120 and 180 BPM: about 150 eighth notes
    for (const auto& [note, count] : exact)
    {
        INFO ("note " << note);
        // Only hits within the maximum shift of the end may differ.
        CHECK (std::abs (humanized.at (note) - count) <= 1);
    }
}

TEST_CASE ("Humanize plays the groove once with loop off", "[sequencer][humanize]")
{
    const auto groove = eighthGroove();
    const TransportSettings settings { .bpm = 120.0, .timeSignature = {}, .loop = false, .countIn = false };
    const auto hits = hitsOf (run (groove, 3 * barSamples, 512, 1.0, 0.0, settings).events);

    CHECK (hits.size() == groove.hits.size());
}
