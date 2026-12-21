#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/Sampler.h>

#include "Golden.h"
#include "SyntheticKit.h"

#include <array>
#include <vector>

using namespace dc;

namespace
{
    constexpr double sampleRate = 22050.0;
    constexpr int lengthInSamples = 22050; // one second

    struct Hit
    {
        int samplePosition;
        int note;
        int velocity;
    };

    // A bar of rock beat on the synthetic kit: kick layers, snare round-robin, hi-hat choke,
    // a tuned tom and a stereo crash.
    constexpr std::array<Hit, 12> pattern { {
        { .samplePosition = 0, .note = 36, .velocity = 127 },
        { .samplePosition = 0, .note = 42, .velocity = 100 },
        { .samplePosition = 2756, .note = 42, .velocity = 60 },
        { .samplePosition = 5512, .note = 38, .velocity = 110 },
        { .samplePosition = 5512, .note = 42, .velocity = 100 },
        { .samplePosition = 8268, .note = 46, .velocity = 90 },
        { .samplePosition = 11025, .note = 36, .velocity = 70 },
        { .samplePosition = 11025, .note = 42, .velocity = 100 },
        { .samplePosition = 13781, .note = 48, .velocity = 100 },
        { .samplePosition = 16537, .note = 38, .velocity = 110 },
        { .samplePosition = 16537, .note = 49, .velocity = 120 },
        { .samplePosition = 19293, .note = 42, .velocity = 80 },
    } };

    /** Renders the pattern block by block; hits start exactly at their sample position. */
    juce::AudioBuffer<float> renderPattern (int blockSize)
    {
        const auto kit = testing::makeSyntheticKit();
        Sampler sampler;
        sampler.prepare (sampleRate);
        sampler.setRandomSeed (1);
        sampler.setKit (kit.get());

        juce::AudioBuffer<float> output (2, lengthInSamples);
        output.clear();

        auto nextHit = pattern.begin();

        for (int blockStart = 0; blockStart < lengthInSamples; blockStart += blockSize)
        {
            const auto blockEnd = std::min (blockStart + blockSize, lengthInSamples);
            auto position = blockStart;

            while (position < blockEnd)
            {
                while (nextHit != pattern.end() && nextHit->samplePosition == position)
                {
                    sampler.noteOn (nextHit->note, nextHit->velocity);
                    ++nextHit;
                }

                const auto segmentEnd = nextHit != pattern.end() ? std::min (blockEnd, nextHit->samplePosition) : blockEnd;
                sampler.render (output, position, segmentEnd - position);
                position = segmentEnd;
            }
        }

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

TEST_CASE ("Sampler output does not depend on the block size", "[sampler][golden]")
{
    const auto reference = renderPattern (512);

    for (const auto blockSize : { 1, 64, 333, 4096 })
    {
        INFO ("block size " << blockSize);
        CHECK (maxDifference (renderPattern (blockSize), reference) == 0.0f);
    }
}

TEST_CASE ("Sampler renders the synthetic kit pattern like the golden reference", "[sampler][golden]")
{
    const auto rendered = renderPattern (256);

    const auto result = testing::compareWithGolden ("sampler_synthetic_kit", rendered, sampleRate, 1.0e-4f, 1.0e-5f);

    INFO (result.message);
    CHECK (result.matches);
}
