#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>

#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;
    constexpr int quarterSamples = 24000; // at 120 BPM
    constexpr int blockSize = 480;

    /** A kit whose note 36 plays a single sample of `level`, so every hit shows as one spike. */
    std::unique_ptr<Kit> spikeKit (float level = 1.0f)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = rate;
        data->audio.setSize (1, 1);
        data->audio.setSample (0, 0, level);

        sfz::RegionDescription region;
        region.sample = "spike.wav";
        region.lokey = region.hikey = region.pitchKeycenter = 36;
        return std::make_unique<Kit> ("spikes", std::vector { region }, std::vector<std::shared_ptr<const SampleData>> { std::move (data) });
    }

    /** One bar of kicks on every quarter note. */
    std::unique_ptr<Groove> kickGroove()
    {
        auto groove = std::make_unique<Groove>();
        groove->name = "kicks";
        groove->lengthInTicks = 4 * ticksPerQuarterNote;

        for (int beat = 0; beat < 4; ++beat)
            groove->hits.push_back ({ .tick = beat * ticksPerQuarterNote, .note = 36, .velocity = 127 });

        return groove;
    }

    /** Renders numSamples in blocks and returns the left channel. */
    std::vector<float> render (DrumEngine& engine, int numSamples)
    {
        std::vector<float> left;
        left.reserve (static_cast<std::size_t> (numSamples));
        juce::AudioBuffer<float> buffer (2, blockSize);

        for (int done = 0; done < numSamples; done += blockSize)
        {
            const auto block = std::min (blockSize, numSamples - done);
            engine.process (buffer, 0, block);

            for (int i = 0; i < block; ++i)
                left.push_back (buffer.getSample (0, i));
        }

        return left;
    }

    /** Sample indices whose absolute value exceeds the threshold. */
    std::vector<int> spikes (const std::vector<float>& signal, float threshold = 0.5f)
    {
        std::vector<int> result;
        for (std::size_t i = 0; i < signal.size(); ++i)
            if (std::abs (signal[i]) > threshold)
                result.push_back (static_cast<int> (i));
        return result;
    }

    float peak (const std::vector<float>& signal, int from, int to)
    {
        float result = 0.0f;
        const auto end = std::min (static_cast<std::size_t> (to), signal.size());
        for (auto i = static_cast<std::size_t> (from); i < end; ++i)
            result = std::max (result, std::abs (signal[i]));
        return result;
    }

    float sampleAt (const std::vector<float>& signal, int index)
    {
        return signal.at (static_cast<std::size_t> (index));
    }

    void prepareWithGroove (DrumEngine& engine)
    {
        engine.prepare (rate);
        engine.setKit (spikeKit());
        engine.setGroove (kickGroove());
        engine.setMetronome (false);
    }
} // namespace

TEST_CASE ("DrumEngine plays the groove on the exact samples after play", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);

    CHECK (spikes (render (engine, 2 * blockSize)).empty()); // stopped

    REQUIRE (engine.play());
    const auto signal = render (engine, 4 * quarterSamples + 10);

    CHECK (spikes (signal) == std::vector<int> { 0, quarterSamples, 2 * quarterSamples, 3 * quarterSamples, 4 * quarterSamples });
}

TEST_CASE ("DrumEngine stops the groove", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.play());
    static_cast<void> (render (engine, quarterSamples + blockSize));

    REQUIRE (engine.stop());
    CHECK (spikes (render (engine, 4 * quarterSamples)).empty());
    CHECK_FALSE (engine.playPosition().playing);
}

TEST_CASE ("DrumEngine plays metronome clicks only when switched on", "[engine][transport]")
{
    DrumEngine engine;
    engine.prepare (rate);
    engine.setMetronome (false);
    REQUIRE (engine.play());
    CHECK (peak (render (engine, quarterSamples), 0, quarterSamples) == 0.0f);

    REQUIRE (engine.stop());
    engine.setMetronome (true);
    REQUIRE (engine.play());
    const auto signal = render (engine, quarterSamples + 2000);
    CHECK (peak (signal, 0, 2000) > 0.3f); // accented first beat
    CHECK (peak (signal, quarterSamples, quarterSamples + 2000) > 0.1f);
    CHECK (peak (signal, 3000, quarterSamples) == 0.0f);
}

TEST_CASE ("DrumEngine counts in with clicks even with the metronome off", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    engine.setCountIn (true);
    REQUIRE (engine.play());

    const auto signal = render (engine, 4 * quarterSamples + 10);

    CHECK (peak (signal, 0, 2000) > 0.3f);
    CHECK (peak (signal, 3 * quarterSamples, 3 * quarterSamples + 2000) > 0.1f);
    CHECK (std::abs (sampleAt (signal, 4 * quarterSamples)) > 0.9f); // the first kick after one bar
}

TEST_CASE ("DrumEngine applies the groove volume with a ramp", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.setGrooveVolume (0.5f));
    REQUIRE (engine.play());

    // The first block ramps from 1 to 0.5; the kick at sample 0 is still at full level.
    const auto signal = render (engine, quarterSamples + 10);
    CHECK (sampleAt (signal, 0) == Approx (1.0f));
    CHECK (sampleAt (signal, quarterSamples) == Approx (0.5f));
}

TEST_CASE ("DrumEngine applies the metronome volume", "[engine][transport]")
{
    DrumEngine loud;
    loud.prepare (rate);
    loud.setMetronome (true);
    REQUIRE (loud.play());
    const auto full = render (loud, 2000);

    DrumEngine quiet;
    quiet.prepare (rate);
    quiet.setMetronome (true);
    REQUIRE (quiet.setMetronomeVolume (0.25f));
    REQUIRE (quiet.play());
    const auto reduced = render (quiet, 2000);

    CHECK (sampleAt (reduced, 100) == Approx (0.25f * sampleAt (full, 100)));
}

TEST_CASE ("DrumEngine follows tempo changes", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.play());
    static_cast<void> (render (engine, 12000)); // half a quarter note at 120 BPM

    REQUIRE (engine.setTempo (60.0));
    const auto signal = render (engine, 50000);

    // Half a quarter note remains, which takes 24000 samples at 60 BPM.
    CHECK (spikes (signal) == std::vector<int> { 24000 });
}

TEST_CASE ("DrumEngine publishes the play position", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    CHECK_FALSE (engine.playPosition().playing);

    REQUIRE (engine.play());
    static_cast<void> (render (engine, 2 * quarterSamples + blockSize));

    const auto position = engine.playPosition();
    CHECK (position.playing);
    CHECK_FALSE (position.countingIn);
    CHECK (position.bar == 0);
    CHECK (position.beat == 2);
}

TEST_CASE ("DrumEngine stops by itself at the end with loop off", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    engine.setLoop (false);
    REQUIRE (engine.play());

    const auto signal = render (engine, 8 * quarterSamples);

    CHECK (spikes (signal).size() == 4);
    CHECK_FALSE (engine.playPosition().playing);
}

TEST_CASE ("DrumEngine frees a replaced groove after a block", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.play());
    static_cast<void> (render (engine, blockSize));

    engine.setGroove (kickGroove());
    engine.releaseUnused();
    CHECK (engine.groovesInMemory() == 2); // no block has completed since the change

    static_cast<void> (render (engine, blockSize));
    engine.releaseUnused();
    CHECK (engine.groovesInMemory() == 1);
    CHECK (engine.currentGroove() != nullptr);

    engine.setGroove (nullptr);
    static_cast<void> (render (engine, blockSize));
    engine.releaseUnused();
    CHECK (engine.groovesInMemory() == 0);
    CHECK (engine.currentGroove() == nullptr);
}

TEST_CASE ("DrumEngine rejects transport values out of range", "[engine][transport]")
{
    DrumEngine engine;

    CHECK_FALSE (engine.setTempo (19.9));
    CHECK_FALSE (engine.setTempo (300.1));
    CHECK_FALSE (engine.setTempo (std::numeric_limits<double>::quiet_NaN()));
    CHECK (engine.setTempo (20.0));
    CHECK (engine.setTempo (300.0));

    CHECK_FALSE (engine.setTimeSignature ({ .numerator = 0, .denominator = 4 }));
    CHECK_FALSE (engine.setTimeSignature ({ .numerator = 17, .denominator = 4 }));
    CHECK_FALSE (engine.setTimeSignature ({ .numerator = 4, .denominator = 3 }));
    CHECK (engine.setTimeSignature ({ .numerator = 7, .denominator = 8 }));

    CHECK_FALSE (engine.setGrooveVolume (-0.1f));
    CHECK_FALSE (engine.setGrooveVolume (1.1f));
    CHECK_FALSE (engine.setMetronomeVolume (std::numeric_limits<float>::quiet_NaN()));
    CHECK (engine.setGrooveVolume (0.0f));
    CHECK (engine.setMetronomeVolume (1.0f));
}

TEST_CASE ("DrumEngine reports its transport settings", "[engine][transport]")
{
    DrumEngine engine;
    REQUIRE (engine.setTempo (90.0));
    REQUIRE (engine.setTimeSignature ({ .numerator = 6, .denominator = 8 }));
    engine.setLoop (false);
    engine.setCountIn (true);

    const auto settings = engine.transportSettings();
    CHECK (settings.bpm == Approx (90.0));
    CHECK (settings.timeSignature.numerator == 6);
    CHECK (settings.timeSignature.denominator == 8);
    CHECK_FALSE (settings.loop);
    CHECK (settings.countIn);
}

TEST_CASE ("DrumEngine humanizes the groove when asked", "[engine][transport][humanize]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.setHumanizeTiming (1.0f));
    REQUIRE (engine.play());

    const auto hits = spikes (render (engine, 8 * quarterSamples - 2000));
    REQUIRE (hits.size() == 8);

    const auto maxShift = static_cast<int> (maxHumanizeSeconds * rate);
    int moved = 0;

    for (std::size_t i = 0; i < hits.size(); ++i)
    {
        const auto nominal = static_cast<int> (i) * quarterSamples;
        CHECK (std::abs (hits[i] - nominal) <= maxShift);
        if (hits[i] != nominal)
            ++moved;
    }

    CHECK (moved >= 4);
}

TEST_CASE ("DrumEngine reports and range-checks the humanize amounts", "[engine][transport][humanize]")
{
    DrumEngine engine;
    CHECK (engine.humanizeTiming() == 0.0f);
    CHECK (engine.humanizeVelocity() == 0.0f);

    CHECK (engine.setHumanizeTiming (0.3f));
    CHECK (engine.setHumanizeVelocity (1.0f));
    CHECK (engine.humanizeTiming() == Approx (0.3f));
    CHECK (engine.humanizeVelocity() == Approx (1.0f));

    CHECK_FALSE (engine.setHumanizeTiming (-0.1f));
    CHECK_FALSE (engine.setHumanizeVelocity (1.5f));
    CHECK_FALSE (engine.setHumanizeTiming (std::numeric_limits<float>::quiet_NaN()));
    CHECK (engine.humanizeTiming() == Approx (0.3f));
}

TEST_CASE ("DrumEngine publishes the position in ticks within the groove", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    REQUIRE (engine.play());

    static_cast<void> (render (engine, quarterSamples + quarterSamples / 2)); // one and a half beats
    CHECK (engine.playPosition().tick == Approx (1.5 * ticksPerQuarterNote).margin (1.0));

    static_cast<void> (render (engine, 3 * quarterSamples)); // past the loop end: half a beat into pass 2
    CHECK (engine.playPosition().tick == Approx (0.5 * ticksPerQuarterNote).margin (1.0));
}

TEST_CASE ("DrumEngine reports negative ticks during the count-in", "[engine][transport]")
{
    DrumEngine engine;
    prepareWithGroove (engine);
    engine.setCountIn (true);
    REQUIRE (engine.play());

    static_cast<void> (render (engine, quarterSamples));
    const auto position = engine.playPosition();
    CHECK (position.countingIn);
    CHECK (position.tick == Approx (-3.0 * ticksPerQuarterNote).margin (1.0));
}
