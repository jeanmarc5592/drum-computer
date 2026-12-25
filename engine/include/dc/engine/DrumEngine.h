#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/mixer/Limiter.h>
#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sampler/Sampler.h>
#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/sequencer/Metronome.h>
#include <dc/engine/sequencer/Sequencer.h>
#include <dc/engine/song/Arrangement.h>

#include <farbot/fifo.hpp>
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace dc
{
    /** What Play plays (docs/PLAN_M5.md): the pattern of the editor or the song of the arranger. */
    enum class PlaySource : std::uint8_t
    {
        pattern,
        song
    };

    /** A groove or song hit the engine played, for the pads to light up. */
    struct PlayedHit
    {
        int note = 0;
        int velocity = 0;
    };

    /** Peaks since the last read, for the mixer's meters (docs/PLAN_M6.md). */
    struct MixerMeters
    {
        std::array<float, mixerChannelCount> channels {}; // after each channel's gain
        float master = 0.0f; // the music at the output, without the metronome
        float limiterGain = 1.0f; // the smallest gain the limiter applied
    };

    /** Connects the message thread with the audio thread: pad hits and transport commands go
        through lock-free queues, transport settings through atomics, and kits and grooves are
        handed over through atomic pointers. Replaced kits and grooves are freed on the message
        thread once the audio thread no longer uses them.

        Threads: prepare() and process() run on the audio thread (prepare() while audio is
        stopped). Everything else runs on the message thread only. */
    class DrumEngine
    {
    public:
        static constexpr int eventQueueCapacity = 256;
        static constexpr int playedHitCapacity = 1024;

        DrumEngine();
        ~DrumEngine();

        DrumEngine (const DrumEngine&) = delete;
        DrumEngine& operator= (const DrumEngine&) = delete;
        DrumEngine (DrumEngine&&) = delete;
        DrumEngine& operator= (DrumEngine&&) = delete;

        //==============================================================================
        // Audio thread

        void prepare (double sampleRate);

        /** Clears the given range of the output, applies queued pad hits, transport commands and
            kit and groove changes, and renders the groove, the metronome and the sampler into it. */
        void process (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept DC_NONBLOCKING;

        //==============================================================================
        // Message thread

        /** Hands a newly loaded kit to the audio thread (nullptr unloads). The previous kit fades
            out and is freed by a later releaseUnusedKits(). */
        void setKit (std::unique_ptr<Kit> kit);

        /** Queues a note-on for the audio thread. Returns false if the note (0–127) or velocity
            (1–127) is out of range or the queue is full. */
        [[nodiscard]] bool triggerNote (int note, int velocity);

        /** Hands a groove to the audio thread (nullptr removes it; the metronome keeps running).
            While playing, the new groove continues at the same musical position. */
        void setGroove (std::unique_ptr<Groove> groove);

        /** Hands a song to the audio thread (nullptr removes it), like setGroove. It plays while the
            play source is the song. */
        void setArrangement (std::unique_ptr<Arrangement> arrangement);

        /** Switches between the pattern and the song. Switching while playing continues the new
            source at the same position; the app stops the transport first (docs/PLAN_M5.md). */
        void setPlaySource (PlaySource source);
        [[nodiscard]] PlaySource playSource() const noexcept { return wantedSource.load (std::memory_order_relaxed); }

        /** The bar the song starts at on the next play (values below 0 count as 0). */
        void setSongStart (std::int64_t bar);

        /** Takes the oldest hit the audio thread played. Hits nobody takes are dropped when the
            queue is full; call it regularly. */
        [[nodiscard]] bool popPlayedHit (PlayedHit& hit);

        /** Sets the mixer: channel gains, pan, mute and solo, the master gain and the limiter. The
            engine starts neutral with the limiter off, so its output equals the plain kit until the
            app sets a mixer. */
        void setMixer (const MixerSettings& settings);

        /** Takes the peaks since the last call. Call it regularly (the app does at 30 Hz). */
        [[nodiscard]] MixerMeters takeMeters();

        /** Samples the output is delayed by: the limiter's look-ahead while it is on, else 0. */
        [[nodiscard]] int outputLatency() const noexcept;

        /** Transport commands for the audio thread. They return false if the command queue is full. */
        [[nodiscard]] bool play();
        [[nodiscard]] bool stop();

        /** Transport settings. The setters return false for values out of range (see
            docs/PLAN_M2.md) and leave the setting unchanged. */
        [[nodiscard]] bool setTempo (double newBpm);
        [[nodiscard]] bool setTimeSignature (TimeSignature newTimeSignature);
        void setLoop (bool shouldLoop);
        void setCountIn (bool shouldCountIn);
        void setMetronome (bool enabled);
        [[nodiscard]] bool setGrooveVolume (float volume); // linear gain 0–1, applies to every kit hit
        [[nodiscard]] bool setMetronomeVolume (float volume); // linear gain 0–1
        [[nodiscard]] bool setHumanizeTiming (float amount); // 0–1 (docs/PLAN_M3.md)
        [[nodiscard]] bool setHumanizeVelocity (float amount); // 0–1

        [[nodiscard]] TransportSettings transportSettings() const noexcept;
        [[nodiscard]] bool metronomeEnabled() const noexcept { return metronomeOn.load (std::memory_order_relaxed); }
        [[nodiscard]] float grooveVolume() const noexcept { return grooveGainTarget.load (std::memory_order_relaxed); }
        [[nodiscard]] float metronomeVolume() const noexcept { return metronomeGain.load (std::memory_order_relaxed); }
        [[nodiscard]] float humanizeTiming() const noexcept { return humanizeTimingAmount.load (std::memory_order_relaxed); }
        [[nodiscard]] float humanizeVelocity() const noexcept { return humanizeVelocityAmount.load (std::memory_order_relaxed); }

        /** Where the transport was at the end of the last audio block. The tick is published
            separately from bar and beat, so the two may be one block apart. */
        [[nodiscard]] PlayPosition playPosition() const noexcept;

        /** Frees replaced kits and grooves that the audio thread no longer uses. Call it regularly. */
        void releaseUnused();

        [[nodiscard]] const Kit* currentKit() const noexcept { return wantedKit.load (std::memory_order_relaxed); }
        [[nodiscard]] bool hasKit() const noexcept { return currentKit() != nullptr; }

        /** Kits still in memory, the current one included. */
        [[nodiscard]] std::size_t kitsInMemory() const noexcept { return kits.size(); }

        [[nodiscard]] const Groove* currentGroove() const noexcept { return wantedGroove.load (std::memory_order_relaxed); }

        /** Grooves still in memory, the current one included. */
        [[nodiscard]] std::size_t groovesInMemory() const noexcept { return grooves.size(); }

        [[nodiscard]] const Arrangement* currentArrangement() const noexcept { return wantedArrangement.load (std::memory_order_relaxed); }
        /** Songs still in memory, the current one included. */
        [[nodiscard]] std::size_t arrangementsInMemory() const noexcept { return arrangements.size(); }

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

        enum class TransportCommand : std::uint8_t
        {
            play,
            stop
        };

        using CommandQueue = farbot::fifo<TransportCommand,
                                          farbot::fifo_options::concurrency::single,
                                          farbot::fifo_options::concurrency::single,
                                          farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty,
                                          farbot::fifo_options::full_empty_failure_mode::return_false_on_full_or_empty>;

        static constexpr int chunkFrames = 512; // the metronome is rendered aside in chunks of this size

        // Audio thread
        Sampler sampler;
        Limiter limiter;
        juce::AudioBuffer<float> clickBuffer { 2, chunkFrames };
        ChannelGains appliedChannelGains {};
        bool limiterActive = false;
        Sequencer sequencer;
        Metronome metronome;
        std::array<SequencerEvent, 64> sequencerEvents {};
        const Groove* activeGroove = nullptr;
        const Arrangement* activeArrangement = nullptr;
        PlaySource activeSource = PlaySource::pattern;
        float grooveGain = 1.0f; // the gain reached at the end of the last block

        EventQueue events { eventQueueCapacity };
        CommandQueue commands { 16 };
        EventQueue playedHits { playedHitCapacity }; // audio thread → message thread

        void renderRange (juce::AudioBuffer<float>& output, int startSample, int numSamples, int clickStart, float startGain, float endGain) noexcept DC_NONBLOCKING;
        void finishChunk (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept DC_NONBLOCKING;
        void applyMixer (bool glide) noexcept DC_NONBLOCKING;
        void publishMeters() noexcept DC_NONBLOCKING;
        void applyEvent (const SequencerEvent& event, bool metronomeEnabled) noexcept DC_NONBLOCKING;
        [[nodiscard]] TransportSettings loadSettings() const noexcept DC_NONBLOCKING;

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

        struct GrooveEntry
        {
            std::unique_ptr<Groove> groove;
            std::uint64_t replacedAfterBlock = notReplaced;
        };

        // Message thread: every groove still in memory, oldest first. A replaced groove is freed
        // once a block has completed since the change: later blocks pick up the new pointer
        // before the sequencer reads any hit.
        std::vector<GrooveEntry> grooves;
        std::atomic<const Groove*> wantedGroove { nullptr };

        struct ArrangementEntry
        {
            std::unique_ptr<Arrangement> arrangement;
            std::uint64_t replacedAfterBlock = notReplaced;
        };

        // Message thread: every song still in memory, freed like grooves.
        std::vector<ArrangementEntry> arrangements;
        std::atomic<const Arrangement*> wantedArrangement { nullptr };
        std::atomic<PlaySource> wantedSource { PlaySource::pattern };
        std::atomic<std::int64_t> songStart { 0 };

        // Transport settings, written by the message thread.
        std::atomic<double> bpm { 120.0 };
        std::atomic<std::uint32_t> timeSignature { packTimeSignature ({}) };
        std::atomic<bool> loop { true };
        std::atomic<bool> countIn { false };
        std::atomic<bool> metronomeOn { true };
        std::atomic<float> grooveGainTarget { 1.0f };
        std::atomic<float> metronomeGain { 1.0f };
        std::atomic<float> humanizeTimingAmount { 0.0f };
        std::atomic<float> humanizeVelocityAmount { 0.0f };

        // Mixer, written by the message thread: left and right gain per channel, resolved from
        // fader, pan, mute and solo.
        std::array<std::atomic<float>, 2 * mixerChannelCount> channelGainTargets;
        std::atomic<float> masterGainTarget { 1.0f };
        std::atomic<bool> limiterOn { false };
        std::atomic<int> limiterLatency { 0 }; // written by prepare()

        // Meters, written by the audio thread and reset by takeMeters().
        std::array<std::atomic<float>, mixerChannelCount> channelPeaks;
        std::atomic<float> masterPeak { 0.0f };
        std::atomic<float> limiterMinGain { 1.0f };
        float pendingMasterPeak = 0.0f; // audio thread, collected over a block

        // Written by the audio thread after every block (see packPosition).
        std::atomic<std::uint64_t> position { 0 };
        std::atomic<double> positionTick { 0.0 };

        static constexpr std::uint32_t packTimeSignature (TimeSignature value) noexcept
        {
            return (static_cast<std::uint32_t> (value.numerator) << 8U) | static_cast<std::uint32_t> (value.denominator);
        }

        static constexpr TimeSignature unpackTimeSignature (std::uint32_t value) noexcept
        {
            return { .numerator = static_cast<int> (value >> 8U), .denominator = static_cast<int> (value & 0xFFU) };
        }

        static std::uint64_t packPosition (const PlayPosition& value) noexcept;
        static PlayPosition unpackPosition (std::uint64_t value) noexcept;

        static_assert (std::atomic<Kit*>::is_always_lock_free);
        static_assert (std::atomic<double>::is_always_lock_free);
        static_assert (std::atomic<float>::is_always_lock_free);
        static_assert (std::atomic<bool>::is_always_lock_free);
        static_assert (std::atomic<std::uint64_t>::is_always_lock_free);
        static_assert (std::atomic<std::int64_t>::is_always_lock_free);
        static_assert (std::atomic<PlaySource>::is_always_lock_free);
    };
} // namespace dc
