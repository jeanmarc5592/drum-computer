#include <dc/engine/mixer/Limiter.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    Limiter::Limiter()
    {
        prepare (44100.0);
    }

    float Limiter::ceilingGain() noexcept
    {
        return std::pow (10.0f, ceilingDecibels / 20.0f);
    }

    void Limiter::prepare (double sampleRate) noexcept
    {
        lookahead = std::clamp (static_cast<int> (std::lround (lookaheadSeconds * sampleRate)), 0, maxLatency);
        releaseCoefficient = static_cast<float> (1.0 - std::exp (-1.0 / (releaseSeconds * sampleRate)));
        reset();
    }

    void Limiter::reset() noexcept
    {
        for (auto& delay : delays)
            delay.fill (0.0f);

        writeIndex = 0;
        windowFront = 0;
        windowSize = 0;
        sampleIndex = 0;
        released = 1.0f;
        average.fill (1.0f);
        averageSum = static_cast<double> (lookahead + 1);
        averageIndex = 0;
        belowUnity = 0;
        minGain = 1.0f;
        outputPeak = 0.0f;
    }

    void Limiter::process (juce::AudioBuffer<float>& music, int musicStart, const juce::AudioBuffer<float>& unlimited, int unlimitedStart, int numSamples) noexcept
    {
        const auto channels = std::min (music.getNumChannels(), 2);

        if (channels == 0)
            return;

        const auto ceiling = ceilingGain();
        const auto delay = static_cast<std::size_t> (lookahead);
        auto* const left = music.getWritePointer (0, musicStart);
        auto* const right = channels > 1 ? music.getWritePointer (1, musicStart) : nullptr;
        const auto* const clickLeft = unlimited.getNumChannels() > 0 ? unlimited.getReadPointer (0, unlimitedStart) : nullptr;
        const auto* const clickRight = unlimited.getNumChannels() > 1 ? unlimited.getReadPointer (1, unlimitedStart) : clickLeft;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto inLeft = left[i];
            const auto inRight = right != nullptr ? right[i] : inLeft;
            const auto peak = std::max (std::abs (inLeft), std::abs (inRight));
            const auto gain = nextGain (peak > ceiling ? ceiling / peak : 1.0f);

            const auto readIndex = (writeIndex + ringSize - delay) % ringSize;
            delays[0][writeIndex] = inLeft;
            delays[1][writeIndex] = inRight;
            delays[2][writeIndex] = clickLeft != nullptr ? clickLeft[i] : 0.0f;
            delays[3][writeIndex] = clickRight != nullptr ? clickRight[i] : 0.0f;

            // With no look-ahead the read index is the sample just written.
            const auto outLeft = delays[0][readIndex] * gain;
            const auto outRight = delays[1][readIndex] * gain;
            left[i] = outLeft + delays[2][readIndex];

            if (right != nullptr)
                right[i] = outRight + delays[3][readIndex];

            outputPeak = std::max ({ outputPeak, std::abs (outLeft), std::abs (outRight) });

            writeIndex = (writeIndex + 1) % ringSize;
            minGain = std::min (minGain, gain);
        }
    }

    float Limiter::nextGain (float requiredGain) noexcept
    {
        const auto length = static_cast<std::size_t> (lookahead) + 1;

        // Sliding minimum over the last `length` required gains.
        while (windowSize > 0 && window[(windowFront + windowSize - 1) % ringSize].gain >= requiredGain)
            --windowSize;

        window[(windowFront + windowSize) % ringSize] = { .gain = requiredGain, .index = sampleIndex };
        ++windowSize;

        while (sampleIndex - window[windowFront].index >= static_cast<int> (length))
        {
            windowFront = (windowFront + 1) % ringSize;
            --windowSize;
        }

        ++sampleIndex;

        if (constexpr int indexLimit = 1'000'000'000; sampleIndex >= indexLimit) // keep the indices small; only their differences matter
        {
            for (std::size_t i = 0; i < windowSize; ++i)
                window[(windowFront + i) % ringSize].index -= sampleIndex;

            sampleIndex = 0;
        }

        // Drop at once, recover with the release time; never above the held minimum.
        const auto held = window[windowFront].gain;
        released = held < released ? held : released + ((held - released) * releaseCoefficient);
        released = std::min (released, held);

        // Average over the look-ahead, so the gain glides down before the peak leaves the delay.
        // Count the gains below 1, so an idle limiter returns exactly 1 despite rounding in the sum.
        averageSum += static_cast<double> (released) - static_cast<double> (average[averageIndex]);
        belowUnity += (released < 1.0f ? 1 : 0) - (average[averageIndex] < 1.0f ? 1 : 0);
        average[averageIndex] = released;
        averageIndex = (averageIndex + 1) % length;

        if (belowUnity == 0)
        {
            averageSum = static_cast<double> (length);
            return 1.0f;
        }

        return std::min (1.0f, static_cast<float> (averageSum / static_cast<double> (length)));
    }

    float Limiter::takeOutputPeak() noexcept
    {
        const auto result = outputPeak;
        outputPeak = 0.0f;
        return result;
    }

    float Limiter::takeMinGain() noexcept
    {
        const auto result = minGain;
        minGain = 1.0f;
        return result;
    }
} // namespace dc
