#pragma once

#include <dc/engine/sampler/SampleData.h>
#include <dc/engine/sampler/SoundMath.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <cstdint>

namespace dc
{
    /** Fade time for choked and stolen voices: short enough to sound like a cut, long enough to
        avoid a click. */
    inline constexpr double fastReleaseSeconds = 0.005;

    struct VoiceStart
    {
        const SampleData* sample = nullptr; // must stay alive while the voice plays
        double playbackRate = 1.0; // sample frames per output frame
        StereoGain gain; // all gain stages combined
        double releaseSeconds = 0.001; // used by release (ReleaseMode::normal)
    };

    enum class ReleaseMode : std::uint8_t
    {
        fast, // fade out over fastReleaseSeconds
        normal // fade out over the voice's own release time
    };

    /** Plays one sample once from start to end (drum one-shot). All methods are real-time safe. */
    class Voice
    {
    public:
        void prepare (double outputSampleRate) noexcept;

        void start (const VoiceStart& parameters) noexcept;

        /** Fades the voice out from its current level. A voice that is already fading keeps
            fading, at the faster of the two speeds. */
        void release (ReleaseMode mode) noexcept;

        /** Adds the voice's output to `output` (one or two channels) from startSample on. */
        void render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept;

        [[nodiscard]] bool isActive() const noexcept { return sample != nullptr; }
        [[nodiscard]] bool isReleasing() const noexcept { return releasing; }

    private:
        double outputSampleRate = 44100.0;
        const SampleData* sample = nullptr;
        double position = 0.0;
        double rate = 1.0;
        StereoGain gain;
        double releaseSeconds = 0.001;

        bool releasing = false;
        float level = 1.0f; // envelope level, 1 until released
        float levelStep = 0.0f; // subtracted per output sample while releasing
        int releaseSamplesRemaining = 0; // until the fade reaches zero

        void stop() noexcept;
        [[nodiscard]] int releaseSamplesFor (double seconds) const noexcept;
    };
} // namespace dc
