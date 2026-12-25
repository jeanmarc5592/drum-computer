#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sampler/MixerChannels.h>
#include <dc/engine/sampler/Voice.h>

#include <array>
#include <cstdint>
#include <optional>
#include <random>

namespace dc
{
    /** Plays a kit with a fixed pool of voices. prepare() and setRandomSeed() run while audio is
        stopped; everything else runs on the audio thread and is real-time safe. */
    class Sampler
    {
    public:
        static constexpr int maxPolyphony = 64; // voices that may sound at full level
        static constexpr int fadeHeadroom = 16; // extra voices so stolen voices can fade out
        static constexpr int maxLayersPerNote = 16;
        static constexpr int gainRampMilliseconds = 20; // channel gain changes glide over this time
        static constexpr int channelBufferFrames = 256; // render() works in chunks of this size

        Sampler();

        void prepare (double outputSampleRate) noexcept;
        void setRandomSeed (std::uint32_t seed) noexcept;

        /** Switches to another kit (or none). Voices of the previous kit fade out quickly; the
            previous kit must stay alive until usesKit() returns false for it. The new kit's
            round-robin state starts fresh. */
        void setKit (Kit* newKit) noexcept DC_NONBLOCKING;

        void noteOn (int note, int velocity) noexcept DC_NONBLOCKING;

        /** Sets the left and right gain of every mixer channel. Each gain glides to its new value
            over gainRampMilliseconds, so changes do not click, unless `glide` is false. */
        void setChannelGains (const ChannelGains& gains, bool glide = true) noexcept DC_NONBLOCKING;

        /** The largest absolute sample of each channel (after its gain) since the last call. */
        [[nodiscard]] std::array<float, mixerChannelCount> takeChannelPeaks() noexcept DC_NONBLOCKING;

        /** Adds all voices to the output from startSample on, each through the gains of its
            note's mixer channel. Does not clear the buffer. */
        void render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept DC_NONBLOCKING;

        [[nodiscard]] bool usesKit (const Kit* candidate) const noexcept;
        [[nodiscard]] int activeVoiceCount() const noexcept;

        /** The smallest Kit::generation among the current kit and the kits of playing voices, or
            noKitInUse. Kits with a smaller generation are no longer used. */
        [[nodiscard]] std::uint64_t oldestKitGenerationInUse() const noexcept DC_NONBLOCKING;

    private:
        struct Slot
        {
            Voice voice;
            std::uint64_t startOrder = 0;
            std::optional<std::int64_t> offBy;
            sfz::OffMode offMode = sfz::OffMode::fast;
            const Kit* kit = nullptr;
            std::size_t channel = 0;
        };

        /** A gain that glides linearly to its target. Its value depends only on how many ramp
            samples remain, so the result does not depend on how blocks are split. */
        struct GainRamp
        {
            float value = 1.0f;
            float from = 1.0f;
            float target = 1.0f;
            int remaining = 0;
            int length = 1;

            void moveTo (float newTarget, int rampLength) noexcept;
            void jumpTo (float newTarget) noexcept;
            float next() noexcept;
            void skip (int samples) noexcept;
            [[nodiscard]] float valueAtRemaining() const noexcept;
        };

        struct Channel
        {
            juce::AudioBuffer<float> buffer { 2, channelBufferFrames };
            GainRamp left;
            GainRamp right;
            float peak = 0.0f;
        };

        std::array<Slot, maxPolyphony + fadeHeadroom> slots;
        std::array<Channel, mixerChannelCount> channels;
        Kit* currentKit = nullptr;
        std::uint64_t nextStartOrder = 1;
        double outputSampleRate = 44100.0;
        std::minstd_rand random;

        void renderChunk (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept;
        void chokeGroup (std::int64_t group) noexcept;
        void startRegion (std::size_t regionIndex, int note, int velocity) noexcept;
        [[nodiscard]] Slot& acquireSlot() noexcept;
        [[nodiscard]] float nextRandom() noexcept;
    };
} // namespace dc
