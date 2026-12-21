#include <dc/engine/DrumEngine.h>

#include <algorithm>

namespace dc
{
    DrumEngine::DrumEngine() = default;

    // The audio thread must have stopped calling process() before the engine is destroyed.
    DrumEngine::~DrumEngine() = default;

    void DrumEngine::prepare (double sampleRate) noexcept
    {
        sampler.prepare (sampleRate);
    }

    void DrumEngine::process (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        for (int channel = 0; channel < output.getNumChannels(); ++channel)
            output.clear (channel, startSample, numSamples);

        sampler.setKit (wantedKit.load (std::memory_order_acquire));

        NoteEvent event;

        while (events.pop (event))
            sampler.noteOn (event.note, event.velocity);

        sampler.render (output, startSample, numSamples);

        oldestGenerationInUse.store (sampler.oldestKitGenerationInUse(), std::memory_order_relaxed);
        completedBlocks.fetch_add (1, std::memory_order_release);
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

    void DrumEngine::releaseUnusedKits()
    {
        const auto blocks = completedBlocks.load (std::memory_order_acquire);
        const auto inUseFrom = oldestGenerationInUse.load (std::memory_order_relaxed);

        std::erase_if (kits, [blocks, inUseFrom] (const KitEntry& entry)
                       { return entry.replacedAfterBlock != notReplaced && blocks > entry.replacedAfterBlock && entry.kit->generation < inUseFrom; });
    }
} // namespace dc
