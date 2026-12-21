#pragma once

#include <dc/engine/Realtime.h>
#include <dc/engine/sequencer/Groove.h>

#include <cstddef>
#include <cstdint>
#include <span>

namespace dc
{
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

        void start (const TransportSettings& settings) noexcept DC_NONBLOCKING;
        void stop() noexcept DC_NONBLOCKING;
        [[nodiscard]] bool isPlaying() const noexcept { return playing; }

        /** Advances by up to numSamples and writes the events that fall inside into out. */
        SequencerBlock advance (int numSamples, const TransportSettings& settings, std::span<SequencerEvent> out) noexcept DC_NONBLOCKING;

        [[nodiscard]] PlayPosition position() const noexcept DC_NONBLOCKING;

    private:
        double sampleRate = 44100.0;
        const Groove* groove = nullptr;
        bool playing = false;

        // Tempo segment: tick(sample) = segmentTick + (sample - segmentSample) * ticksPerSample
        std::int64_t sampleCounter = 0;
        std::int64_t segmentSample = 0;
        double segmentTick = 0.0;
        double bpm = 120.0;
        double ticksPerSample = 0.0;
        double samplesPerTick = 0.0;

        // Groove cursor: the next hit is hits[cursor] in loop pass `pass`.
        std::int64_t pass = 0;
        std::size_t cursor = 0;

        // Metronome grid: bar lines at gridOrigin + n * ticksPerBar (timeSignature).
        TimeSignature timeSignature;
        TimeSignature pendingTimeSignature;
        std::int64_t gridOrigin = 0;
        std::int64_t originBar = 0;
        std::int64_t nextClick = 0;

        void setTempo (double newBpm) noexcept;
        [[nodiscard]] double tickAt (std::int64_t sample) const noexcept;
        [[nodiscard]] std::int64_t sampleAt (double tick) const noexcept;
        [[nodiscard]] std::int64_t loopLength() const noexcept;
        [[nodiscard]] std::int64_t loopStart() const noexcept { return pass * loopLength(); }
        void placeCursor (double tick) noexcept;
    };
} // namespace dc
