#include <dc/engine/sampler/Sampler.h>

#include <algorithm>
#include <cmath>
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

    void Sampler::setChannelGains (const ChannelGains& gains, bool glide) noexcept
    {
        if (! glide)
        {
            for (std::size_t i = 0; i < mixerChannelCount; ++i)
            {
                channels[i].left.jumpTo (gains[i].left);
                channels[i].right.jumpTo (gains[i].right);
            }

            return;
        }

        const auto rampLength = std::max (1, static_cast<int> (std::lround (outputSampleRate * gainRampMilliseconds / 1000.0)));

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
        {
            channels[i].left.moveTo (gains[i].left, rampLength);
            channels[i].right.moveTo (gains[i].right, rampLength);
        }
    }

    std::array<float, mixerChannelCount> Sampler::takeChannelPeaks() noexcept
    {
        std::array<float, mixerChannelCount> peaks {};

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
        {
            peaks[i] = channels[i].peak;
            channels[i].peak = 0.0f;
        }

        return peaks;
    }

    void Sampler::render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        for (int offset = 0; offset < numSamples; offset += channelBufferFrames)
            renderChunk (output, startSample + offset, std::min (channelBufferFrames, numSamples - offset));
    }

    void Sampler::renderChunk (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        std::array<bool, mixerChannelCount> sounding {};

        for (auto& slot : slots)
        {
            if (! slot.voice.isActive())
                continue;

            auto& channel = channels[slot.channel];

            if (! sounding[slot.channel])
            {
                channel.buffer.clear (0, numSamples);
                sounding[slot.channel] = true;
            }

            slot.voice.render (channel.buffer, 0, numSamples);
        }

        if (output.getNumChannels() == 0)
            return;

        auto* const outLeft = output.getWritePointer (0);
        auto* const outRight = output.getNumChannels() > 1 ? output.getWritePointer (1) : nullptr;

        for (std::size_t c = 0; c < mixerChannelCount; ++c)
        {
            auto& channel = channels[c];

            if (! sounding[c])
            {
                channel.left.skip (numSamples);
                channel.right.skip (numSamples);
                continue;
            }

            const auto* const left = channel.buffer.getReadPointer (0);
            const auto* const right = channel.buffer.getReadPointer (1);
            auto peak = channel.peak;

            for (int i = 0; i < numSamples; ++i)
            {
                const auto leftSample = left[i] * channel.left.next();
                const auto rightSample = right[i] * channel.right.next();
                outLeft[startSample + i] += leftSample;

                if (outRight != nullptr)
                    outRight[startSample + i] += rightSample;

                peak = std::max ({ peak, std::abs (leftSample), std::abs (rightSample) });
            }

            channel.peak = peak;
        }
    }

    void Sampler::GainRamp::moveTo (float newTarget, int rampLength) noexcept
    {
        if (newTarget == target)
            return;

        from = value;
        target = newTarget;
        length = rampLength;
        remaining = rampLength;
    }

    void Sampler::GainRamp::jumpTo (float newTarget) noexcept
    {
        value = newTarget;
        from = newTarget;
        target = newTarget;
        remaining = 0;
    }

    float Sampler::GainRamp::next() noexcept
    {
        if (remaining > 0)
        {
            --remaining;
            value = valueAtRemaining();
        }

        return value;
    }

    float Sampler::GainRamp::valueAtRemaining() const noexcept
    {
        return remaining == 0 ? target : target + ((from - target) * (static_cast<float> (remaining) / static_cast<float> (length)));
    }

    void Sampler::GainRamp::skip (int samples) noexcept
    {
        if (remaining <= 0)
            return;

        remaining = std::max (0, remaining - samples);
        value = valueAtRemaining();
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
        slot.channel = static_cast<std::size_t> (mixerChannelForNote (note));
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
