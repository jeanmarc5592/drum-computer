#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>

#include "Golden.h"
#include "SyntheticKit.h"

#include <algorithm>
#include <cmath>

using namespace dc;

namespace
{
    constexpr double goldenRate = 22050.0;
    constexpr int barSamples = 22050; // one 4/4 bar at 240 BPM
    constexpr int lengthInSamples = barSamples * 5 / 2; // count-in, the groove, half of its repeat

    /** One bar of rock beat in eighth notes on the synthetic kit, with an open hi-hat, a tom and
        a crash on the last eighth so the crash rings over the loop point. */
    std::unique_ptr<Groove> rockGroove()
    {
        constexpr std::int64_t eighth = ticksPerQuarterNote / 2;
        auto groove = std::make_unique<Groove>();
        groove->name = "golden";
        groove->bpm = 240.0;
        groove->lengthInTicks = 8 * eighth;

        for (std::int64_t step = 0; step < 8; ++step)
            groove->hits.push_back ({ .tick = step * eighth, .note = step == 5 ? 46 : 42, .velocity = step % 2 == 0 ? 100 : 70 });

        groove->hits.push_back ({ .tick = 0, .note = 36, .velocity = 127 });
        groove->hits.push_back ({ .tick = 2 * eighth, .note = 38, .velocity = 110 });
        groove->hits.push_back ({ .tick = 4 * eighth, .note = 36, .velocity = 80 });
        groove->hits.push_back ({ .tick = 6 * eighth, .note = 38, .velocity = 110 });
        groove->hits.push_back ({ .tick = 6 * eighth + eighth / 2, .note = 48, .velocity = 90 });
        groove->hits.push_back ({ .tick = 7 * eighth, .note = 49, .velocity = 120 });

        std::ranges::stable_sort (groove->hits, {}, &GrooveHit::tick);
        return groove;
    }

    juce::AudioBuffer<float> renderGroove (int blockSize)
    {
        DrumEngine engine;
        REQUIRE (engine.setTempo (240.0));
        REQUIRE (engine.setGrooveVolume (0.8f));
        REQUIRE (engine.setMetronomeVolume (0.5f));
        engine.setCountIn (true);
        engine.setMetronome (true);
        engine.prepare (goldenRate);
        engine.setKit (testing::makeSyntheticKit());
        engine.setGroove (rockGroove());
        REQUIRE (engine.play());

        juce::AudioBuffer<float> output (2, lengthInSamples);

        for (int start = 0; start < lengthInSamples; start += blockSize)
            engine.process (output, start, std::min (blockSize, lengthInSamples - start));

        return output;
    }

    float maxDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float result = 0.0f;

        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = 0; i < a.getNumSamples(); ++i)
                result = std::max (result, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));

        return result;
    }
} // namespace

TEST_CASE ("DrumEngine groove output does not depend on the block size", "[engine][golden]")
{
    const auto reference = renderGroove (512);
    REQUIRE (reference.getMagnitude (0, lengthInSamples) > 0.1f);

    for (const auto blockSize : { 1, 64, 333, 4096 })
    {
        INFO ("block size " << blockSize);
        CHECK (maxDifference (renderGroove (blockSize), reference) == 0.0f);
    }
}

TEST_CASE ("DrumEngine renders a groove with count-in and metronome like the golden reference", "[engine][golden]")
{
    const auto rendered = renderGroove (256);

    const auto result = testing::compareWithGolden ("engine_groove_metronome", rendered, goldenRate, 1.0e-4f, 1.0e-5f);

    INFO (result.message);
    CHECK (result.matches);
}
