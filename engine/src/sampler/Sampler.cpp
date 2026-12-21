#include <dc/engine/sampler/Sampler.h>

#include <algorithm>
#include <limits>

namespace dc
{
    Sampler::Sampler() : random (std::random_device {}())
    {
        prepare (outputSampleRate);
    }

    void Sampler::prepare (double sampleRate) noexcept
    {
        outputSampleRate = sampleRate;

        for (auto& slot : slots)
        {
            slot.voice.prepare (sampleRate);
            slot.kit = nullptr;
        }
    }

    void Sampler::setRandomSeed (std::uint32_t seed) noexcept
    {
        random.seed (seed);
    }

    void Sampler::setKit (Kit* newKit) noexcept
    {
        if (newKit == currentKit)
            return;

        for (auto& slot : slots)
            if (slot.voice.isActive())
                slot.voice.release (ReleaseMode::fast);

        currentKit = newKit;

        if (currentKit != nullptr)
            currentKit->selector.reset();
    }

    void Sampler::noteOn (int note, int velocity) noexcept
    {
        if (currentKit == nullptr)
            return;

        std::array<std::size_t, maxLayersPerNote> selected {};
        const auto count = currentKit->selector.select (note, velocity, nextRandom(), selected);

        for (std::size_t i = 0; i < count; ++i)
            chokeGroup (currentKit->regions[selected[i]].group);

        for (std::size_t i = 0; i < count; ++i)
            startRegion (selected[i], note, velocity);
    }

    void Sampler::render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        for (auto& slot : slots)
            slot.voice.render (output, startSample, numSamples);
    }

    bool Sampler::usesKit (const Kit* candidate) const noexcept
    {
        return std::ranges::any_of (slots, [candidate] (const Slot& slot)
                                    { return slot.voice.isActive() && slot.kit == candidate; });
    }

    int Sampler::activeVoiceCount() const noexcept
    {
        return static_cast<int> (std::ranges::count_if (slots, [] (const Slot& slot)
                                                        { return slot.voice.isActive(); }));
    }

    void Sampler::chokeGroup (std::int64_t group) noexcept
    {
        for (auto& slot : slots)
            if (slot.voice.isActive() && slot.kit == currentKit && slot.offBy == group)
                slot.voice.release (slot.offMode == sfz::OffMode::fast ? ReleaseMode::fast : ReleaseMode::normal);
    }

    void Sampler::startRegion (std::size_t regionIndex, int note, int velocity) noexcept
    {
        const auto& region = currentKit->regions[regionIndex];
        const auto* const sample = currentKit->regionSamples[regionIndex].get();

        if (sample == nullptr)
            return;

        const auto isStereo = sample->audio.getNumChannels() > 1;
        const auto placement = isStereo ? balanceGains (region.pan) : panGains (region.pan);
        const auto level = decibelsToGain (region.volume) * (region.amplitude / 100.0f) * velocityGain (region, velocity);

        auto& slot = acquireSlot();
        slot.voice.start ({ .sample = sample,
                            .playbackRate = playbackRate (region, note, sample->sampleRate, outputSampleRate),
                            .gain = { .left = placement.left * level, .right = placement.right * level },
                            .releaseSeconds = static_cast<double> (region.ampegRelease) });
        slot.startOrder = nextStartOrder++;
        slot.offBy = region.offBy;
        slot.offMode = region.offMode;
        slot.kit = currentKit;
    }

    Sampler::Slot& Sampler::acquireSlot() noexcept
    {
        const auto olderThan = [] (const Slot& a, const Slot& b)
        { return a.startOrder < b.startOrder; };

        // Keep at most maxPolyphony voices at full level: fade out the oldest one.
        const auto sounding = std::ranges::count_if (slots, [] (const Slot& s)
                                                     { return s.voice.isActive() && ! s.voice.isReleasing(); });

        if (sounding >= maxPolyphony)
        {
            Slot* oldest = nullptr;

            for (auto& slot : slots)
                if (slot.voice.isActive() && ! slot.voice.isReleasing() && (oldest == nullptr || olderThan (slot, *oldest)))
                    oldest = &slot;

            if (oldest != nullptr)
                oldest->voice.release (ReleaseMode::fast);
        }

        if (const auto free = std::ranges::find_if (slots, [] (const Slot& s)
                                                    { return ! s.voice.isActive(); });
            free != slots.end())
            return *free;

        // All slots are busy, mostly with fading voices: reuse the oldest fading one.
        Slot* oldestFading = nullptr;

        for (auto& slot : slots)
            if (slot.voice.isReleasing() && (oldestFading == nullptr || olderThan (slot, *oldestFading)))
                oldestFading = &slot;

        return oldestFading != nullptr ? *oldestFading : *std::ranges::min_element (slots, olderThan);
    }

    float Sampler::nextRandom() noexcept
    {
        constexpr auto range = static_cast<double> (std::minstd_rand::max() - std::minstd_rand::min()) + 1.0;
        constexpr auto largestBelowOne = 1.0f - std::numeric_limits<float>::epsilon() / 2.0f;
        const auto value = static_cast<float> (static_cast<double> (random() - std::minstd_rand::min()) / range);
        return std::min (value, largestBelowOne); // rounding to float must not reach 1
    }

    std::uint64_t Sampler::oldestKitGenerationInUse() const noexcept
    {
        auto oldest = currentKit != nullptr ? currentKit->generation : noKitInUse;

        for (const auto& slot : slots)
            if (slot.voice.isActive() && slot.kit != nullptr)
                oldest = std::min (oldest, slot.kit->generation);

        return oldest;
    }
} // namespace dc
