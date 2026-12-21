#include <dc/engine/sequencer/Metronome.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dc
{
    namespace
    {
        std::vector<float> makeBurst (double sampleRate, double frequency, float level)
        {
            const auto length = static_cast<std::size_t> (std::lround (Metronome::clickSeconds * sampleRate));
            const auto attack = 0.0005 * sampleRate; // half a millisecond, against a hard edge
            const auto decay = 0.008 * sampleRate; // time constant of the exponential decay
            std::vector<float> burst (length);

            for (std::size_t i = 0; i < length; ++i)
            {
                const auto t = static_cast<double> (i);
                const auto envelope = std::min (1.0, t / attack) * std::exp (-t / decay);
                const auto phase = 2.0 * std::numbers::pi * frequency * t / sampleRate;
                burst[i] = static_cast<float> (static_cast<double> (level) * envelope * std::sin (phase));
            }

            return burst;
        }
    } // namespace

    void Metronome::prepare (double sampleRate)
    {
        accentBurst = makeBurst (sampleRate, accentFrequency, accentLevel);
        clickBurst = makeBurst (sampleRate, clickFrequency, clickLevel);
        clicks = {};
        nextSlot = 0;
    }

    void Metronome::trigger (bool accented) noexcept
    {
        clicks[nextSlot] = { .burst = accented ? &accentBurst : &clickBurst, .position = 0 };
        nextSlot = (nextSlot + 1) % clicks.size();
    }

    void Metronome::render (juce::AudioBuffer<float>& output, int startSample, int numSamples, float gain) noexcept
    {
        for (auto& click : clicks)
        {
            if (click.burst == nullptr)
                continue;

            const auto& burst = *click.burst;

            for (int i = 0; i < numSamples && click.position < burst.size(); ++i, ++click.position)
            {
                const auto value = gain * burst[click.position];

                for (int channel = 0; channel < output.getNumChannels(); ++channel)
                    output.addSample (channel, startSample + i, value);
            }

            if (click.position >= burst.size())
                click.burst = nullptr;
        }
    }

    bool Metronome::isSounding() const noexcept
    {
        return std::ranges::any_of (clicks, [] (const Click& click)
                                    { return click.burst != nullptr; });
    }
} // namespace dc
