#pragma once

#include <dc/engine/Realtime.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <cstddef>

namespace dc
{
    /** A look-ahead peak limiter for the master (docs/PLAN_M6.md). The signal is delayed by
        latency() samples, so the gain can come down before a peak arrives: the output never
        exceeds the ceiling. A second signal (the metronome) is delayed the same way but never
        limited, so it stays in time with the music.

        prepare() runs while audio is stopped; the rest is real-time safe. */
    class Limiter
    {
    public:
        static constexpr float ceilingDecibels = -0.3f;
        static constexpr double lookaheadSeconds = 0.0015;
        static constexpr double releaseSeconds = 0.08;
        static constexpr int maxLatency = 511; // enough for 1.5 ms at 192 kHz

        Limiter();

        void prepare (double sampleRate) noexcept;

        [[nodiscard]] int latency() const noexcept { return lookahead; }
        [[nodiscard]] static float ceilingGain() noexcept;

        /** Limits `music` in place from startSample on and adds the delayed `unlimited` signal
            (same range, same channel count or fewer). */
        void process (juce::AudioBuffer<float>& music, const juce::AudioBuffer<float>& unlimited, int startSample, int numSamples) noexcept DC_NONBLOCKING;

        /** The smallest gain applied since the last call (1 when nothing was limited). */
        [[nodiscard]] float takeMinGain() noexcept DC_NONBLOCKING;

    private:
        static constexpr std::size_t ringSize = 512;

        struct Held
        {
            float gain = 1.0f;
            int index = 0;
        };

        int lookahead = 0;
        float releaseCoefficient = 0.0f;

        // Delay lines for the music and the unlimited signal, left and right.
        std::array<std::array<float, ringSize>, 4> delays {};
        std::size_t writeIndex = 0;

        // The smallest required gain over the last lookahead + 1 samples (a monotonic queue).
        std::array<Held, ringSize> window {};
        std::size_t windowFront = 0;
        std::size_t windowSize = 0;
        int sampleIndex = 0;

        // The held gain with release, then averaged over lookahead + 1 samples.
        float released = 1.0f;
        std::array<float, ringSize> average {};
        double averageSum = 0.0;
        std::size_t averageIndex = 0;
        int belowUnity = 0;

        float minGain = 1.0f;

        [[nodiscard]] float nextGain (float requiredGain) noexcept;
    };
} // namespace dc
