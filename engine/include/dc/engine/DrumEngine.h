#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sampler/Sampler.h>

#include <farbot/fifo.hpp>
#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace dc
{
    /** Connects the message thread with the audio thread: pad hits go through a lock-free queue,
        kits are handed over through an atomic pointer, and replaced kits are freed on the message
        thread once no voice uses them any more.

        Threads: prepare() and process() run on the audio thread (prepare() while audio is
        stopped). setKit(), triggerNote(), releaseUnusedKits() and the queries run on the message
        thread only. */
    class DrumEngine
    {
    public:
        static constexpr int eventQueueCapacity = 256;

        DrumEngine();
        ~DrumEngine();

        DrumEngine (const DrumEngine&) = delete;
        DrumEngine& operator= (const DrumEngine&) = delete;
        DrumEngine (DrumEngine&&) = delete;
        DrumEngine& operator= (DrumEngine&&) = delete;

        //==============================================================================
        // Audio thread

        void prepare (double sampleRate) noexcept;

        /** Clears the given range of the output, applies queued pad hits and kit changes, and
            renders the sampler into it. */
        void process (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept DC_NONBLOCKING;

        //==============================================================================
        // Message thread

        /** Hands a newly loaded kit to the audio thread (nullptr unloads). The previous kit fades
            out and is freed by a later releaseUnusedKits(). */
        void setKit (std::unique_ptr<Kit> kit);

        /** Queues a note-on for the audio thread. Returns false if the note (0–127) or velocity
            (1–127) is out of range or the queue is full. */
        [[nodiscard]] bool triggerNote (int note, int velocity);

        /** Frees replaced kits that the audio thread no longer uses. Call it regularly. */
        void releaseUnusedKits();

        [[nodiscard]] const Kit* currentKit() const noexcept { return wantedKit.load (std::memory_order_relaxed); }
        [[nodiscard]] bool hasKit() const noexcept { return currentKit() != nullptr; }

        /** Kits still in memory, the current one included. */
        [[nodiscard]] std::size_t kitsInMemory() const noexcept { return kits.size(); }

    private:
        struct NoteEvent
        {
            int note = 0;
            int velocity = 0;
        };

        using EventQueue = farbot::fifo<NoteEvent,
                                        farbot::fifo_options::concurrency::single,
                                        farbot::fifo_options::concurrency::single,
                                        farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty,
                                        farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty>;

        Sampler sampler;
        EventQueue events { eventQueueCapacity };

        static constexpr std::uint64_t notReplaced = std::numeric_limits<std::uint64_t>::max();

        struct KitEntry
        {
            std::unique_ptr<Kit> kit;
            std::uint64_t replacedAfterBlock = notReplaced; // completed blocks when it was replaced
        };

        // Message thread: every kit still in memory, oldest first.
        std::vector<KitEntry> kits;
        std::uint64_t nextGeneration = 1;

        // A replaced kit is freed when (1) at least one audio block has completed since it was
        // replaced, so no block that might have picked it up is still running, and (2) the
        // generation published after that block is newer than the kit's.
        std::atomic<Kit*> wantedKit { nullptr }; // written by the message thread
        std::atomic<std::uint64_t> oldestGenerationInUse { noKitInUse }; // written by the audio thread
        std::atomic<std::uint64_t> completedBlocks { 0 }; // written by the audio thread

        static_assert (std::atomic<Kit*>::is_always_lock_free);
        static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
    };
} // namespace dc
