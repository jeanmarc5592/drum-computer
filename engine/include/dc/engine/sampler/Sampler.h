#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/sampler/Kit.h>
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

        Sampler();

        void prepare (double outputSampleRate) noexcept;
        void setRandomSeed (std::uint32_t seed) noexcept;

        /** Switches to another kit (or none). Voices of the previous kit fade out quickly; the
            previous kit must stay alive until usesKit() returns false for it. The new kit's
            round-robin state starts fresh. */
        void setKit (Kit* newKit) noexcept DC_NONBLOCKING;

        void noteOn (int note, int velocity) noexcept DC_NONBLOCKING;

        /** Adds all voices to the output from startSample on. Does not clear the buffer. */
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
        };

        std::array<Slot, maxPolyphony + fadeHeadroom> slots;
        Kit* currentKit = nullptr;
        std::uint64_t nextStartOrder = 1;
        double outputSampleRate = 44100.0;
        std::minstd_rand random;

        void chokeGroup (std::int64_t group) noexcept;
        void startRegion (std::size_t regionIndex, int note, int velocity) noexcept;
        [[nodiscard]] Slot& acquireSlot() noexcept;
        [[nodiscard]] float nextRandom() noexcept;
    };
} // namespace dc
