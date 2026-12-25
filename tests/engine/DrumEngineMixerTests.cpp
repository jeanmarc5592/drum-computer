#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>
#include <dc/engine/mixer/Limiter.h>

#include <memory>
#include <tuple>
#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double engineRate = 1000.0; // 1 ms per sample: the 20 ms gain ramp is 20 samples
    constexpr int rampSamples = Sampler::gainRampMilliseconds;

    std::shared_ptr<const SampleData> constant (int length, float value)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = engineRate;
        data->audio.setSize (1, length);

        for (int i = 0; i < length; ++i)
            data->audio.setSample (0, i, value);

        return data;
    }

    /** Kick (36) and snare (38), each a constant `value`. */
    std::unique_ptr<Kit> kickAndSnare (float value)
    {
        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;

        for (const auto key : { 36, 38 })
        {
            sfz::RegionDescription region;
            region.sample = "x.wav";
            region.lokey = region.hikey = region.pitchKeycenter = key;
            regions.push_back (region);
            samples.push_back (constant (1000, value));
        }

        return std::make_unique<Kit> ("test", regions, samples);
    }

    juce::AudioBuffer<float> process (DrumEngine& engine, int numSamples)
    {
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();
        engine.process (buffer, 0, numSamples);
        return buffer;
    }

    MixerSettings neutralWithoutLimiter()
    {
        MixerSettings settings;
        settings.limiter = false;
        return settings;
    }
} // namespace

TEST_CASE ("DrumEngine starts with a neutral mixer and no limiter", "[engine][mixer]")
{
    DrumEngine engine;
    engine.prepare (engineRate);
    engine.setKit (kickAndSnare (0.25f));

    CHECK (engine.outputLatency() == 0);
    REQUIRE (engine.triggerNote (36, 127));
    CHECK (process (engine, 1).getSample (0, 0) == Approx (0.25f));
}

TEST_CASE ("DrumEngine applies the channel gains of the mixer", "[engine][mixer]")
{
    DrumEngine engine;
    engine.prepare (engineRate);
    engine.setKit (kickAndSnare (0.25f));

    auto settings = neutralWithoutLimiter();
    settings.channels[static_cast<std::size_t> (MixerChannel::kick)].mute = true;
    settings.channels[static_cast<std::size_t> (MixerChannel::snare)].pan = 100.0f;
    engine.setMixer (settings);
    std::ignore = process (engine, rampSamples);

    REQUIRE (engine.triggerNote (36, 127));
    REQUIRE (engine.triggerNote (38, 127));
    const auto block = process (engine, 2);

    CHECK (block.getSample (0, 1) == Approx (0.0f).margin (1e-6));
    CHECK (block.getSample (1, 1) == Approx (0.25f));
}

TEST_CASE ("DrumEngine applies the master gain after the channels", "[engine][mixer]")
{
    DrumEngine engine;
    engine.prepare (engineRate);
    engine.setKit (kickAndSnare (0.25f));

    auto settings = neutralWithoutLimiter();
    settings.masterGainDecibels = -6.0206f;
    engine.setMixer (settings);
    std::ignore = process (engine, 4); // the master glides over one block

    REQUIRE (engine.triggerNote (36, 127));
    CHECK (process (engine, 2).getSample (0, 1) == Approx (0.125f));
}

TEST_CASE ("DrumEngine limits the master and delays the output while the limiter is on", "[engine][mixer]")
{
    DrumEngine engine;
    engine.prepare (engineRate);
    engine.setKit (kickAndSnare (1.5f));

    MixerSettings settings;
    settings.limiter = true;
    engine.setMixer (settings);
    std::ignore = process (engine, 4);
    const auto latency = engine.outputLatency();
    CHECK (latency == 2); // 1.5 ms at 1 kHz, rounded

    REQUIRE (engine.triggerNote (36, 127));
    const auto block = process (engine, 200);

    CHECK (block.getSample (0, 0) == 0.0f);
    CHECK (block.getMagnitude (0, 0, 200) <= Limiter::ceilingGain() * 1.0001f);
    CHECK (block.getSample (0, 150) == Approx (Limiter::ceilingGain()).margin (1e-3));

    const auto meters = engine.takeMeters();
    CHECK (meters.limiterGain < 0.7f);
    CHECK (meters.master == Approx (Limiter::ceilingGain()).margin (1e-3));
    CHECK (meters.channels[static_cast<std::size_t> (MixerChannel::kick)] == Approx (1.5f));
    CHECK (meters.channels[static_cast<std::size_t> (MixerChannel::snare)] == 0.0f);
    CHECK (engine.takeMeters().master == 0.0f);
}

TEST_CASE ("DrumEngine keeps the metronome out of the mixer", "[engine][mixer]")
{
    DrumEngine engine;
    engine.prepare (engineRate);
    engine.setKit (kickAndSnare (0.25f));

    auto settings = neutralWithoutLimiter();
    settings.masterGainDecibels = minFaderDecibels;
    engine.setMixer (settings);
    engine.setMetronome (true);
    REQUIRE (engine.play());

    const auto block = process (engine, 100);

    CHECK (block.getMagnitude (0, 0, 100) > 0.01f);
    CHECK (engine.takeMeters().master == 0.0f);
}
