#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/mixer/Limiter.h>

#include <cmath>
#include <numbers>
#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double rate = 48000.0;

    /** A 1 kHz sine at `amplitude` for `burst` samples, then silence, then the burst again. */
    juce::AudioBuffer<float> bursts (float amplitude, int burst, int silence, int count)
    {
        juce::AudioBuffer<float> buffer (2, (burst + silence) * count);
        buffer.clear();

        for (int n = 0; n < count; ++n)
            for (int i = 0; i < burst; ++i)
            {
                const auto value = amplitude * static_cast<float> (std::sin (2.0 * std::numbers::pi * 1000.0 * i / rate));
                buffer.setSample (0, (n * (burst + silence)) + i, value);
                buffer.setSample (1, (n * (burst + silence)) + i, -value);
            }

        return buffer;
    }

    juce::AudioBuffer<float> limited (const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& unlimited, int blockSize)
    {
        Limiter limiter;
        limiter.prepare (rate);
        juce::AudioBuffer<float> output (input);

        for (int start = 0; start < output.getNumSamples(); start += blockSize)
            limiter.process (output, start, unlimited, start, std::min (blockSize, output.getNumSamples() - start));

        return output;
    }

    float peakOf (const juce::AudioBuffer<float>& buffer)
    {
        return std::max (buffer.getMagnitude (0, 0, buffer.getNumSamples()), buffer.getMagnitude (1, 0, buffer.getNumSamples()));
    }
} // namespace

TEST_CASE ("Limiter delays a quiet signal by its latency and leaves it unchanged", "[mixer][limiter]")
{
    Limiter limiter;
    limiter.prepare (rate);
    CHECK (limiter.latency() == 72); // 1.5 ms at 48 kHz

    const auto input = bursts (0.5f, 480, 480, 2);
    juce::AudioBuffer<float> silence (2, input.getNumSamples());
    silence.clear();
    const auto output = limited (input, silence, 128);

    for (int i = 0; i < input.getNumSamples() - 72; ++i)
    {
        INFO ("sample " << i);
        REQUIRE (output.getSample (0, i + 72) == input.getSample (0, i));
        REQUIRE (output.getSample (1, i + 72) == input.getSample (1, i));
    }
}

TEST_CASE ("Limiter keeps loud bursts under the ceiling and recovers afterwards", "[mixer][limiter]")
{
    const auto input = bursts (2.0f, 2400, 24000, 3);
    juce::AudioBuffer<float> silence (2, input.getNumSamples());
    silence.clear();
    const auto output = limited (input, silence, 256);

    CHECK (peakOf (output) <= Limiter::ceilingGain() * 1.0001f);
    CHECK (peakOf (output) > Limiter::ceilingGain() * 0.98f);

    // Late in the silence after a burst the limiter is back at (almost) unity gain.
    Limiter limiter;
    limiter.prepare (rate);
    juce::AudioBuffer<float> again (input);
    limiter.process (again, 0, silence, 0, 20000);
    CHECK (limiter.takeMinGain() < 0.5f);
    limiter.process (again, 20000, silence, 20000, 6000);
    CHECK (limiter.takeMinGain() > 0.99f);
}

TEST_CASE ("Limiter does not depend on the block size", "[mixer][limiter]")
{
    const auto input = bursts (3.0f, 1000, 3000, 4);
    juce::AudioBuffer<float> silence (2, input.getNumSamples());
    silence.clear();
    const auto reference = limited (input, silence, 512);

    for (const auto blockSize : { 1, 37, 4096 })
    {
        INFO ("block size " << blockSize);
        const auto output = limited (input, silence, blockSize);

        for (int i = 0; i < input.getNumSamples(); ++i)
            REQUIRE (output.getSample (0, i) == reference.getSample (0, i));
    }
}

TEST_CASE ("Limiter delays the unlimited signal without limiting it and reports its gain", "[mixer][limiter]")
{
    const auto music = bursts (4.0f, 4800, 0, 1);
    juce::AudioBuffer<float> click (2, music.getNumSamples());
    click.clear();
    click.setSample (0, 2400, 0.9f);
    click.setSample (1, 2400, 0.9f);

    Limiter limiter;
    limiter.prepare (rate);
    juce::AudioBuffer<float> silentMusic (2, music.getNumSamples());
    silentMusic.clear();
    limiter.process (silentMusic, 0, click, 0, music.getNumSamples());
    CHECK (silentMusic.getSample (0, 2400 + 72) == 0.9f);
    CHECK (limiter.takeMinGain() == 1.0f);

    juce::AudioBuffer<float> output (music);
    limiter.process (output, 0, click, 0, music.getNumSamples());
    CHECK (limiter.takeMinGain() < 0.25f);
    CHECK (limiter.takeMinGain() == 1.0f);
}
