#include <dc/engine/DrumEngine.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    DrumEngine::DrumEngine()
    {
        for (auto& gain : channelGainTargets)
            gain.store (1.0f, std::memory_order_relaxed);

        for (auto& peak : channelPeaks)
            peak.store (0.0f, std::memory_order_relaxed);
    }

    // The audio thread must have stopped calling process() before the engine is destroyed.
    DrumEngine::~DrumEngine() = default;

    void DrumEngine::prepare (double sampleRate)
    {
        sampler.prepare (sampleRate);
        sequencer.prepare (sampleRate);
        metronome.prepare (sampleRate);
        limiter.prepare (sampleRate);
        limiterLatency.store (limiter.latency(), std::memory_order_relaxed);
        applyMixer (false); // start at the mixer's settings, without gliding
        grooveGain = grooveGainTarget.load (std::memory_order_relaxed) * masterGainTarget.load (std::memory_order_relaxed);
    }

    void DrumEngine::process (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        for (int channel = 0; channel < output.getNumChannels(); ++channel)
            output.clear (channel, startSample, numSamples);

        sampler.setKit (wantedKit.load (std::memory_order_acquire));
        applyMixer (true);

        // Hand the source that plays to the sequencer when it or its groove or song changed.
        const auto source = wantedSource.load (std::memory_order_relaxed);
        const auto* const groove = wantedGroove.load (std::memory_order_acquire);
        const auto* const arrangement = wantedArrangement.load (std::memory_order_acquire);

        if (source == PlaySource::song && (arrangement != activeArrangement || activeSource != source))
            sequencer.setArrangement (arrangement);
        else if (source == PlaySource::pattern && (groove != activeGroove || activeSource != source))
            sequencer.setGroove (groove);

        activeSource = source;
        activeGroove = groove;
        activeArrangement = arrangement;
        sequencer.setSongStart (songStart.load (std::memory_order_relaxed));

        NoteEvent event;

        while (events.pop (event))
            sampler.noteOn (event.note, event.velocity);

        const auto settings = loadSettings();
        sequencer.setHumanize (humanizeTimingAmount.load (std::memory_order_relaxed), humanizeVelocityAmount.load (std::memory_order_relaxed));
        TransportCommand command {};

        while (commands.pop (command))
        {
            if (command == TransportCommand::play)
                sequencer.start (settings);
            else
                sequencer.stop();
        }

        // Split the block at every sequencer event, so each one starts on its exact sample.
        const auto clicksEnabled = metronomeOn.load (std::memory_order_relaxed);
        const auto startGain = grooveGain;
        const auto endGain = grooveGainTarget.load (std::memory_order_relaxed) * masterGainTarget.load (std::memory_order_relaxed);
        const auto gainAt = [startGain, endGain, numSamples] (int offset)
        { return startGain + (endGain - startGain) * static_cast<float> (offset) / static_cast<float> (numSamples); };

        int done = 0;

        while (done < numSamples)
        {
            const auto block = sequencer.advance (std::min (numSamples - done, chunkFrames), settings, sequencerEvents);
            clickBuffer.clear (0, block.samplesDone);
            int rendered = 0;

            for (std::size_t i = 0; i < block.eventCount; ++i)
            {
                const auto& sequencerEvent = sequencerEvents[i];
                const auto from = done + rendered;
                const auto to = done + sequencerEvent.offset;
                renderRange (output, startSample + from, to - from, rendered, gainAt (from), gainAt (to));
                rendered = sequencerEvent.offset;
                applyEvent (sequencerEvent, clicksEnabled);
            }

            const auto from = done + rendered;
            const auto to = done + block.samplesDone;
            renderRange (output, startSample + from, to - from, rendered, gainAt (from), gainAt (to));
            finishChunk (output, startSample + done, block.samplesDone);
            done = to;
        }

        grooveGain = endGain;
        const auto now = sequencer.position();
        position.store (packPosition (now), std::memory_order_relaxed);
        positionTick.store (now.tick, std::memory_order_relaxed);

        publishMeters();
        oldestGenerationInUse.store (sampler.oldestKitGenerationInUse(), std::memory_order_relaxed);
        completedBlocks.fetch_add (1, std::memory_order_release);
    }

    void DrumEngine::renderRange (juce::AudioBuffer<float>& output, int startSample, int numSamples, int clickStart, float startGain, float endGain) noexcept
    {
        if (numSamples <= 0)
            return;

        // The range holds only the sampler, so the groove and master gain scale the kit alone.
        sampler.render (output, startSample, numSamples);

        for (int channel = 0; channel < output.getNumChannels(); ++channel)
            output.applyGainRamp (channel, startSample, numSamples, startGain, endGain);

        metronome.render (clickBuffer, clickStart, numSamples, metronomeGain.load (std::memory_order_relaxed));
    }

    void DrumEngine::finishChunk (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        if (limiterActive)
        {
            limiter.process (output, startSample, clickBuffer, 0, numSamples);
            pendingMasterPeak = std::max (pendingMasterPeak, limiter.takeOutputPeak());
            return;
        }

        for (int channel = 0; channel < std::min (output.getNumChannels(), 2); ++channel)
        {
            pendingMasterPeak = std::max (pendingMasterPeak, output.getMagnitude (channel, startSample, numSamples));
            output.addFrom (channel, startSample, clickBuffer, channel, 0, numSamples);
        }
    }

    void DrumEngine::applyMixer (bool glide) noexcept
    {
        ChannelGains gains {};
        auto changed = false;

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
        {
            gains[i] = { .left = channelGainTargets[2 * i].load (std::memory_order_relaxed),
                         .right = channelGainTargets[(2 * i) + 1].load (std::memory_order_relaxed) };
            changed = changed || gains[i].left != appliedChannelGains[i].left || gains[i].right != appliedChannelGains[i].right;
        }

        if (changed || ! glide)
        {
            sampler.setChannelGains (gains, glide);
            appliedChannelGains = gains;
        }

        // Switching the limiter starts its delay afresh; the output jumps by its latency once.
        if (const auto on = limiterOn.load (std::memory_order_relaxed); on != limiterActive)
        {
            limiterActive = on;
            limiter.reset();
        }
    }

    void DrumEngine::publishMeters() noexcept
    {
        const auto peaks = sampler.takeChannelPeaks();

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
            if (peaks[i] > channelPeaks[i].load (std::memory_order_relaxed))
                channelPeaks[i].store (peaks[i], std::memory_order_relaxed);

        if (pendingMasterPeak > masterPeak.load (std::memory_order_relaxed))
            masterPeak.store (pendingMasterPeak, std::memory_order_relaxed);

        pendingMasterPeak = 0.0f;

        if (const auto gain = limiter.takeMinGain(); gain < limiterMinGain.load (std::memory_order_relaxed))
            limiterMinGain.store (gain, std::memory_order_relaxed);
    }

    void DrumEngine::setMixer (const MixerSettings& settings)
    {
        const auto gains = resolveChannelGains (settings);

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
        {
            channelGainTargets[2 * i].store (gains[i].left, std::memory_order_relaxed);
            channelGainTargets[(2 * i) + 1].store (gains[i].right, std::memory_order_relaxed);
        }

        masterGainTarget.store (faderGain (settings.masterGainDecibels), std::memory_order_relaxed);
        limiterOn.store (settings.limiter, std::memory_order_relaxed);
    }

    MixerMeters DrumEngine::takeMeters()
    {
        MixerMeters meters;

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
            meters.channels[i] = channelPeaks[i].exchange (0.0f, std::memory_order_relaxed);

        meters.master = masterPeak.exchange (0.0f, std::memory_order_relaxed);
        meters.limiterGain = limiterMinGain.exchange (1.0f, std::memory_order_relaxed);
        return meters;
    }

    int DrumEngine::outputLatency() const noexcept
    {
        return limiterOn.load (std::memory_order_relaxed) ? limiterLatency.load (std::memory_order_relaxed) : 0;
    }

    void DrumEngine::applyEvent (const SequencerEvent& event, bool metronomeEnabled) noexcept
    {
        switch (event.kind)
        {
            case SequencerEvent::Kind::hit:
                sampler.noteOn (event.note, event.velocity);
                static_cast<void> (playedHits.push ({ .note = event.note, .velocity = event.velocity })); // dropped when full
                break;

            case SequencerEvent::Kind::click:
            case SequencerEvent::Kind::accentedClick:
                if (metronomeEnabled || event.countIn)
                    metronome.trigger (event.kind == SequencerEvent::Kind::accentedClick);
                break;
        }
    }

    TransportSettings DrumEngine::loadSettings() const noexcept
    {
        return { .bpm = bpm.load (std::memory_order_relaxed),
                 .timeSignature = unpackTimeSignature (timeSignature.load (std::memory_order_relaxed)),
                 .loop = loop.load (std::memory_order_relaxed),
                 .countIn = countIn.load (std::memory_order_relaxed) };
    }

    std::uint64_t DrumEngine::packPosition (const PlayPosition& value) noexcept
    {
        // bits 0–31: bar (two's complement), 32–39: beat, 40: playing, 41: counting in
        const auto bar = static_cast<std::uint64_t> (static_cast<std::uint32_t> (static_cast<std::int32_t> (value.bar)));
        const auto beat = static_cast<std::uint64_t> (static_cast<std::uint8_t> (value.beat)) << 32U;
        const auto playing = static_cast<std::uint64_t> (value.playing ? 1U : 0U) << 40U;
        const auto countingIn = static_cast<std::uint64_t> (value.countingIn ? 1U : 0U) << 41U;
        return bar | beat | playing | countingIn;
    }

    PlayPosition DrumEngine::unpackPosition (std::uint64_t value) noexcept
    {
        return { .playing = ((value >> 40U) & 1U) != 0,
                 .countingIn = ((value >> 41U) & 1U) != 0,
                 .bar = static_cast<std::int32_t> (static_cast<std::uint32_t> (value & 0xFFFFFFFFU)),
                 .beat = static_cast<int> ((value >> 32U) & 0xFFU),
                 .tick = 0.0 };
    }

    void DrumEngine::setKit (std::unique_ptr<Kit> kit)
    {
        const auto blocks = completedBlocks.load (std::memory_order_acquire);

        for (auto& entry : kits)
            if (entry.replacedAfterBlock == notReplaced)
                entry.replacedAfterBlock = blocks;

        auto* const newKit = kit.get();

        if (kit != nullptr)
        {
            kit->generation = nextGeneration++;
            kits.push_back ({ .kit = std::move (kit), .replacedAfterBlock = notReplaced });
        }

        wantedKit.store (newKit, std::memory_order_release);
    }

    bool DrumEngine::triggerNote (int note, int velocity)
    {
        if (note < 0 || note > 127 || velocity < 1 || velocity > 127)
            return false;

        return events.push ({ .note = note, .velocity = velocity });
    }

    void DrumEngine::setGroove (std::unique_ptr<Groove> groove)
    {
        const auto blocks = completedBlocks.load (std::memory_order_acquire);

        for (auto& entry : grooves)
            if (entry.replacedAfterBlock == notReplaced)
                entry.replacedAfterBlock = blocks;

        const auto* const newGroove = groove.get();

        if (groove != nullptr)
            grooves.push_back ({ .groove = std::move (groove), .replacedAfterBlock = notReplaced });

        wantedGroove.store (newGroove, std::memory_order_release);
    }

    void DrumEngine::setArrangement (std::unique_ptr<Arrangement> arrangement)
    {
        const auto blocks = completedBlocks.load (std::memory_order_acquire);

        for (auto& entry : arrangements)
            if (entry.replacedAfterBlock == notReplaced)
                entry.replacedAfterBlock = blocks;

        const auto* const newArrangement = arrangement.get();

        if (arrangement != nullptr)
            arrangements.push_back ({ .arrangement = std::move (arrangement), .replacedAfterBlock = notReplaced });

        wantedArrangement.store (newArrangement, std::memory_order_release);
    }

    void DrumEngine::setPlaySource (PlaySource source)
    {
        wantedSource.store (source, std::memory_order_relaxed);
    }

    void DrumEngine::setSongStart (std::int64_t bar)
    {
        songStart.store (std::max (std::int64_t { 0 }, bar), std::memory_order_relaxed);
    }

    bool DrumEngine::popPlayedHit (PlayedHit& hit)
    {
        NoteEvent event;
        if (! playedHits.pop (event))
            return false;

        hit = { .note = event.note, .velocity = event.velocity };
        return true;
    }

    bool DrumEngine::play()
    {
        return commands.push (TransportCommand::play);
    }

    bool DrumEngine::stop()
    {
        return commands.push (TransportCommand::stop);
    }

    bool DrumEngine::setTempo (double newBpm)
    {
        if (! std::isfinite (newBpm) || newBpm < minBpm || newBpm > maxBpm)
            return false;

        bpm.store (newBpm, std::memory_order_relaxed);
        return true;
    }

    bool DrumEngine::setTimeSignature (TimeSignature newTimeSignature)
    {
        if (! isSupportedTimeSignature (newTimeSignature))
            return false;

        timeSignature.store (packTimeSignature (newTimeSignature), std::memory_order_relaxed);
        return true;
    }

    void DrumEngine::setLoop (bool shouldLoop)
    {
        loop.store (shouldLoop, std::memory_order_relaxed);
    }

    void DrumEngine::setCountIn (bool shouldCountIn)
    {
        countIn.store (shouldCountIn, std::memory_order_relaxed);
    }

    void DrumEngine::setMetronome (bool enabled)
    {
        metronomeOn.store (enabled, std::memory_order_relaxed);
    }

    namespace
    {
        bool isVolume (float volume) noexcept // also the range of the humanize amounts
        {
            return std::isfinite (volume) && volume >= 0.0f && volume <= 1.0f;
        }
    } // namespace

    bool DrumEngine::setGrooveVolume (float volume)
    {
        if (! isVolume (volume))
            return false;

        grooveGainTarget.store (volume, std::memory_order_relaxed);
        return true;
    }

    bool DrumEngine::setMetronomeVolume (float volume)
    {
        if (! isVolume (volume))
            return false;

        metronomeGain.store (volume, std::memory_order_relaxed);
        return true;
    }

    bool DrumEngine::setHumanizeTiming (float amount)
    {
        if (! isVolume (amount))
            return false;

        humanizeTimingAmount.store (amount, std::memory_order_relaxed);
        return true;
    }

    bool DrumEngine::setHumanizeVelocity (float amount)
    {
        if (! isVolume (amount))
            return false;

        humanizeVelocityAmount.store (amount, std::memory_order_relaxed);
        return true;
    }

    TransportSettings DrumEngine::transportSettings() const noexcept
    {
        return loadSettings();
    }

    PlayPosition DrumEngine::playPosition() const noexcept
    {
        auto now = unpackPosition (position.load (std::memory_order_relaxed));
        now.tick = positionTick.load (std::memory_order_relaxed);
        return now;
    }

    void DrumEngine::releaseUnused()
    {
        const auto blocks = completedBlocks.load (std::memory_order_acquire);
        const auto inUseFrom = oldestGenerationInUse.load (std::memory_order_relaxed);

        std::erase_if (kits, [blocks, inUseFrom] (const KitEntry& entry)
                       { return entry.replacedAfterBlock != notReplaced && blocks > entry.replacedAfterBlock && entry.kit->generation < inUseFrom; });

        std::erase_if (grooves, [blocks] (const GrooveEntry& entry)
                       { return entry.replacedAfterBlock != notReplaced && blocks > entry.replacedAfterBlock; });

        std::erase_if (arrangements, [blocks] (const ArrangementEntry& entry)
                       { return entry.replacedAfterBlock != notReplaced && blocks > entry.replacedAfterBlock; });
    }
} // namespace dc
