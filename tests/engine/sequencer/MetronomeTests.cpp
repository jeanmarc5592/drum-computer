#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/Metronome.h>

#include <cmath>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double metronomeRate = 48000.0;
    constexpr int clickLength = static_cast<int> (Metronome::clickSeconds * 48000.0);

    juce::AudioBuffer<float> render (Metronome& metronome, int numSamples, float gain = 1.0f, int blockSize = 512)
    {
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        for (int start = 0; start < numSamples; start += blockSize)
            metronome.render (buffer, start, std::min (blockSize, numSamples - start), gain);

        return buffer;
    }

    int zeroCrossings (const juce::AudioBuffer<float>& buffer, int numSamples)
    {
        int crossings = 0;
        for (int i = 1; i < numSamples; ++i)
            if ((buffer.getSample (0, i - 1) < 0.0f) != (buffer.getSample (0, i) < 0.0f))
                ++crossings;
        return crossings;
    }
} // namespace

TEST_CASE ("Metronome is silent until triggered", "[sequencer][metronome]")
{
    Metronome metronome;
    metronome.prepare (metronomeRate);

    CHECK (render (metronome, 4800).getMagnitude (0, 4800) == 0.0f);
    CHECK_FALSE (metronome.isSounding());
}

TEST_CASE ("Metronome plays a short click on both channels", "[sequencer][metronome]")
{
    Metronome metronome;
    metronome.prepare (metronomeRate);
    metronome.trigger (false);

    const auto buffer = render (metronome, 2 * clickLength);

    CHECK (buffer.getMagnitude (0, 0, clickLength) > 0.3f);
    CHECK (buffer.getMagnitude (0, 0, clickLength) <= Metronome::clickLevel);
    CHECK (buffer.getMagnitude (0, clickLength, clickLength) == 0.0f);
    CHECK (buffer.getSample (0, 100) == buffer.getSample (1, 100));
    CHECK_FALSE (metronome.isSounding());
}

TEST_CASE ("Metronome accents are higher and louder", "[sequencer][metronome]")
{
    Metronome normal;
    normal.prepare (metronomeRate);
    normal.trigger (false);
    const auto normalClick = render (normal, clickLength);

    Metronome accented;
    accented.prepare (metronomeRate);
    accented.trigger (true);
    const auto accentClick = render (accented, clickLength);

    CHECK (accentClick.getMagnitude (0, 0, clickLength) > normalClick.getMagnitude (0, 0, clickLength));
    CHECK (zeroCrossings (accentClick, clickLength) > zeroCrossings (normalClick, clickLength));
}

TEST_CASE ("Metronome scales the click with the gain", "[sequencer][metronome]")
{
    Metronome full;
    full.prepare (metronomeRate);
    full.trigger (true);
    const auto loud = render (full, clickLength, 1.0f);

    Metronome half;
    half.prepare (metronomeRate);
    half.trigger (true);
    const auto quiet = render (half, clickLength, 0.5f);

    CHECK (quiet.getSample (0, 50) == Approx (0.5f * loud.getSample (0, 50)));
}

TEST_CASE ("Metronome output does not depend on the block size", "[sequencer][metronome]")
{
    Metronome reference;
    reference.prepare (metronomeRate);
    reference.trigger (true);
    const auto expected = render (reference, clickLength + 10, 1.0f, clickLength + 10);

    Metronome metronome;
    metronome.prepare (metronomeRate);
    metronome.trigger (true);
    const auto actual = render (metronome, clickLength + 10, 1.0f, 7);

    for (int i = 0; i < clickLength + 10; ++i)
        REQUIRE (actual.getSample (0, i) == expected.getSample (0, i));
}

TEST_CASE ("Metronome lets clicks overlap", "[sequencer][metronome]")
{
    Metronome single;
    single.prepare (metronomeRate);
    single.trigger (false);
    const auto one = render (single, 100);

    Metronome both;
    both.prepare (metronomeRate);
    both.trigger (false);
    both.trigger (false);
    const auto two = render (both, 100);

    CHECK (two.getSample (0, 40) == Approx (2.0f * one.getSample (0, 40)));
}
