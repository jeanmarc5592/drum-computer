#pragma once

#include <dc/engine/Realtime.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <vector>

namespace dc
{
    /** A synthesized metronome click: a short decaying sine burst, higher and louder on the first
        beat of a bar. The bursts are rendered in prepare(); playing them does not allocate. */
    class Metronome
    {
    public:
        static constexpr double clickSeconds = 0.04;
        static constexpr double accentFrequency = 1760.0;
        static constexpr double clickFrequency = 1320.0;
        static constexpr float accentLevel = 1.0f;
        static constexpr float clickLevel = 0.6f;
        static constexpr std::size_t maxClicks = 4; // overlapping clicks; more replace the oldest

        void prepare (double sampleRate);

        /** Starts a click at the beginning of the next render() call. */
        void trigger (bool accented) noexcept DC_NONBLOCKING;

        /** Adds the sounding clicks, scaled by gain, to every channel of the given range. */
        void render (juce::AudioBuffer<float>& output, int startSample, int numSamples, float gain) noexcept DC_NONBLOCKING;

        [[nodiscard]] bool isSounding() const noexcept;

    private:
        struct Click
        {
            const std::vector<float>* burst = nullptr; // nullptr = free
            std::size_t position = 0;
        };

        std::vector<float> accentBurst;
        std::vector<float> clickBurst;
        std::array<Click, maxClicks> clicks {};
        std::size_t nextSlot = 0;
    };
} // namespace dc
