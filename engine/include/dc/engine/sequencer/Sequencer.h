#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/song/Arrangement.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace dc
{
    /** Humanize at full amount (docs/PLAN_M3.md): hits move by up to ±20 ms and their velocity by
        up to ±20 %. */
    inline constexpr double maxHumanizeSeconds = 0.020;
    inline constexpr double maxHumanizeVelocity = 0.20;

    /** The deviation humanize gives one hit, before scaling by the amounts: both values lie in
        (-1, 1), small values being the most likely. The timing moves the hit by
        timing × amount × maxHumanizeSeconds, the velocity is multiplied by
        1 + velocity × amount × maxHumanizeVelocity. It is a pure function of the loop pass and the
        hit's index, so playback, the offline render and the MIDI export agree. */
    struct HumanizeDeviation
    {
        double timing = 0.0;
        double velocity = 0.0;
    };

    [[nodiscard]] HumanizeDeviation humanizeDeviation (std::int64_t pass, std::size_t hitIndex) noexcept;

    /** Settings the transport reads at the start of every block. */
    struct TransportSettings
    {
        double bpm = 120.0; // minBpm … maxBpm
        TimeSignature timeSignature;
        bool loop = true;
        bool countIn = false; // read when playback starts
    };

    struct SequencerEvent
    {
        enum class Kind : std::uint8_t
        {
            hit, // a groove hit: note and velocity are set
            click, // a metronome beat
            accentedClick // the first beat of a bar
        };

        int offset = 0; // sample offset in the block
        Kind kind = Kind::hit;
        int note = 0;
        int velocity = 0;
        bool countIn = false; // a click of the count-in, which plays even with the metronome off
    };

    struct SequencerBlock
    {
        std::size_t eventCount = 0; // events written to the output span
        int samplesDone = 0; // less than asked when the output span was full; call again for the rest
        bool finished = false; // the groove reached its end with loop off; the transport stopped
    };

    struct PlayPosition
    {
        bool playing = false;
        bool countingIn = false;
        std::int64_t bar = 0; // zero-based, within the groove (during the count-in: 0)
        int beat = 0; // zero-based
        double tick = 0.0; // within the groove's loop pass; negative during the count-in
    };

    /** Turns a groove and the transport settings into sample-accurate hits and metronome clicks
        (see docs/PLAN_M2.md, "Timing"). The sample counter is the master clock: a tick T falls on
        sample round(T * samplesPerTick) of the current tempo segment, and a cursor remembers which
        events have played, so nothing is lost or doubled at tempo changes and loop ends.
        Not thread-safe: the audio thread owns it. */
    class Sequencer
    {
    public:
        void prepare (double newSampleRate) noexcept;

        /** The groove is not owned and must outlive its use. nullptr plays the metronome alone,
            looping one bar. While playing, the new groove continues at the same musical position. */
        void setGroove (const Groove* newGroove) noexcept DC_NONBLOCKING;

        /** Plays a song in place of a groove (docs/PLAN_M5.md). The arrangement is not owned and
            must outlive its use; one without a time signature map counts as nullptr. Its time
            signature map replaces the transport's time signature; the whole song loops. While
            playing, the new arrangement continues at the same musical position. */
        void setArrangement (const Arrangement* newArrangement) noexcept DC_NONBLOCKING;

        /** The bar a song starts at on the next start() (docs/PLAN_M5.md); a bar past the song's
            end starts at bar 0. With loop on, playback from before the loop range runs into it, and
            playback from after it plays to the song's end before it goes back to the loop start. */
        void setSongStart (std::int64_t bar) noexcept DC_NONBLOCKING;

        void start (const TransportSettings& settings) noexcept DC_NONBLOCKING;
        void stop() noexcept DC_NONBLOCKING;
        [[nodiscard]] bool isPlaying() const noexcept { return playing; }

        /** Humanize amounts, 0–1 each (values outside are clamped). 0 plays the groove exactly.
            Each hit's deviation is a pure function of the seed, the loop pass and the hit, so the
            output does not depend on the block size and differs from pass to pass. */
        void setHumanize (double timingAmount, double velocityAmount) noexcept DC_NONBLOCKING;

        /** Advances by up to numSamples and writes the events that fall inside into out. */
        SequencerBlock advance (int numSamples, const TransportSettings& settings, std::span<SequencerEvent> out) noexcept DC_NONBLOCKING;

        [[nodiscard]] PlayPosition position() const noexcept DC_NONBLOCKING;

    private:
        double sampleRate = 44100.0;
        const Groove* groove = nullptr;
        const Arrangement* arrangement = nullptr; // set instead of groove while a song plays
        bool playing = false;

        // Tempo segment: tick(sample) = segmentTick + (sample - segmentSample) * ticksPerSample
        std::int64_t sampleCounter = 0;
        double segmentSample = 0.0; // exact, so tempo changes on a tick add up no rounding error
        double segmentTick = 0.0;
        double bpm = 120.0;
        double ticksPerSample = 0.0;
        double samplesPerTick = 0.0;

        // The current loop pass: an absolute tick T is the song or groove tick T - passOffset,
        // and the pass ends (with a loop or the end of playback) at the local tick passEnd.
        static constexpr std::int64_t noEnd = std::numeric_limits<std::int64_t>::max();
        std::int64_t pass = 0;
        std::int64_t passOffset = 0;
        std::int64_t passEnd = noEnd;
        bool loopOn = true;
        std::int64_t countInEnd = 0; // absolute tick at which the count-in ends
        std::int64_t songStartBar = 0;

        // Hit cursor: the next hit to schedule is hits[hitCursor] in the loop pass that starts at
        // hitOffset (number hitPass, ending at the local tick hitPassEnd). With humanize it runs
        // ahead of the grid by the largest possible shift, because a hit may sound before its
        // grid position.
        std::int64_t hitPass = 0;
        std::int64_t hitOffset = 0;
        std::int64_t hitPassEnd = noEnd;
        std::size_t hitCursor = 0;

        // Scheduled hits that have not played yet, kept until their shifted sample is reached.
        struct PendingHit
        {
            double tick = 0.0; // absolute grid position
            std::int64_t shift = 0; // in samples
            std::uint64_t order = 0; // ties keep the scheduling order
            int note = 0;
            int velocity = 0;
        };

        static constexpr std::size_t maxPendingHits = 256;
        std::array<PendingHit, maxPendingHits> pending {};
        std::size_t pendingCount = 0;
        std::uint64_t nextOrder = 0;

        double humanizeTiming = 0.0;
        double humanizeVelocity = 0.0;

        // Metronome grid: bar lines at gridOrigin + n * ticksPerBar (timeSignature).
        TimeSignature timeSignature;
        TimeSignature pendingTimeSignature;
        std::int64_t gridOrigin = 0;
        std::int64_t originBar = 0;
        std::int64_t nextClick = 0;

        std::size_t tempoIndex = 0; // the song's next tempo change, within the loop pass

        void setTempo (double newBpm) noexcept;
        void setTempoAt (double tick, double newBpm) noexcept;
        void setRates (double newBpm) noexcept;
        [[nodiscard]] double tickAt (std::int64_t sample) const noexcept;
        [[nodiscard]] std::int64_t sampleAt (double tick) const noexcept;

        [[nodiscard]] std::span<const GrooveHit> hits() const noexcept;
        [[nodiscard]] std::int64_t songEnd() const noexcept;
        [[nodiscard]] std::int64_t regionStart() const noexcept;
        [[nodiscard]] std::int64_t regionEnd() const noexcept;
        [[nodiscard]] std::int64_t passEndFor (bool loop, std::int64_t localTick) const noexcept;
        [[nodiscard]] std::size_t firstHitFrom (std::int64_t offset) const noexcept;

        [[nodiscard]] const TempoSegment* nextTempoChange() const noexcept;
        void placeSongTempo (std::int64_t localTick) noexcept;
        void placeSongGrid (std::int64_t tick) noexcept;
        void wrapPass() noexcept;
        void placeCursor (double tick) noexcept;
        void scheduleHits (std::int64_t blockEnd, bool loop) noexcept;
        [[nodiscard]] std::int64_t pendingSample (const PendingHit& hit, std::int64_t blockStart) const noexcept;
        [[nodiscard]] std::size_t earliestPending (std::int64_t blockStart) const noexcept;
    };
} // namespace dc
