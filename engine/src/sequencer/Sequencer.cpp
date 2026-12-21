#include <dc/engine/sequencer/Sequencer.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    namespace
    {
        TimeSignature supportedOr44 (TimeSignature timeSignature) noexcept
        {
            return isSupportedTimeSignature (timeSignature) ? timeSignature : TimeSignature {};
        }

        bool operator!= (TimeSignature a, TimeSignature b) noexcept
        {
            return a.numerator != b.numerator || a.denominator != b.denominator;
        }

        std::int64_t floorDiv (std::int64_t value, std::int64_t divisor) noexcept
        {
            const auto quotient = value / divisor;
            return (value % divisor != 0 && (value < 0) != (divisor < 0)) ? quotient - 1 : quotient;
        }
    } // namespace

    void Sequencer::prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        playing = false;
        setTempo (bpm);
    }

    void Sequencer::setTempo (double newBpm) noexcept
    {
        segmentTick = tickAt (sampleCounter);
        segmentSample = sampleCounter;
        bpm = std::isfinite (newBpm) ? std::clamp (newBpm, minBpm, maxBpm) : 120.0;
        ticksPerSample = bpm * static_cast<double> (ticksPerQuarterNote) / (60.0 * sampleRate);
        samplesPerTick = sampleRate * 60.0 / (bpm * static_cast<double> (ticksPerQuarterNote));
    }

    double Sequencer::tickAt (std::int64_t sample) const noexcept
    {
        return segmentTick + static_cast<double> (sample - segmentSample) * ticksPerSample;
    }

    std::int64_t Sequencer::sampleAt (double tick) const noexcept
    {
        return segmentSample + static_cast<std::int64_t> (std::llround ((tick - segmentTick) * samplesPerTick));
    }

    std::int64_t Sequencer::loopLength() const noexcept
    {
        return groove != nullptr ? groove->lengthInTicks : 0; // without a groove the metronome runs on
    }

    void Sequencer::setGroove (const Groove* newGroove) noexcept
    {
        groove = (newGroove != nullptr && newGroove->lengthInTicks > 0) ? newGroove : nullptr;

        if (playing)
            placeCursor (tickAt (sampleCounter));
    }

    void Sequencer::placeCursor (double tick) noexcept
    {
        pass = 0;
        cursor = 0;

        if (tick < 0.0)
            return; // counting in: the groove starts at its beginning

        const auto length = loopLength();

        if (length > 0)
        {
            pass = static_cast<std::int64_t> (std::floor (tick / static_cast<double> (length)));
            const auto start = static_cast<double> (loopStart());

            // The first hit that has not reached its sample yet.
            while (cursor < groove->hits.size() && sampleAt (start + static_cast<double> (groove->hits[cursor].tick)) < sampleCounter)
                ++cursor;
        }

        // Restart the metronome grid at the loop start and find the next beat.
        gridOrigin = loopStart();
        originBar = 0;
        const auto beat = ticksPerBeat (timeSignature);
        nextClick = gridOrigin + floorDiv (static_cast<std::int64_t> (std::floor (tick)) - gridOrigin, beat) * beat;

        while (sampleAt (static_cast<double> (nextClick)) < sampleCounter)
            nextClick += beat;
    }

    void Sequencer::start (const TransportSettings& settings) noexcept
    {
        timeSignature = supportedOr44 (settings.timeSignature);
        pendingTimeSignature = timeSignature;

        const auto startTick = settings.countIn ? -ticksPerBar (timeSignature) : std::int64_t { 0 };
        sampleCounter = 0;
        segmentSample = 0;
        segmentTick = static_cast<double> (startTick);
        setTempo (settings.bpm);

        pass = 0;
        cursor = 0;
        gridOrigin = startTick;
        originBar = settings.countIn ? -1 : 0;
        nextClick = startTick;
        playing = true;
    }

    void Sequencer::stop() noexcept
    {
        playing = false;
    }

    SequencerBlock Sequencer::advance (int numSamples, const TransportSettings& settings, std::span<SequencerEvent> out) noexcept
    {
        SequencerBlock result;
        result.samplesDone = numSamples;

        if (! playing || numSamples <= 0)
            return result;

        if (settings.bpm != bpm)
            setTempo (settings.bpm);

        pendingTimeSignature = supportedOr44 (settings.timeSignature);

        const auto blockStart = sampleCounter;
        const auto blockEnd = blockStart + numSamples;

        enum class Next : std::uint8_t
        {
            loopEnd,
            hit,
            click
        };

        for (;;)
        {
            // The earliest pending event; at equal ticks the loop end comes first, then hits, then clicks.
            const auto length = loopLength();
            auto next = Next::click;
            auto tick = static_cast<double> (nextClick);

            if (groove != nullptr && cursor < groove->hits.size())
            {
                const auto hitTick = static_cast<double> (loopStart() + groove->hits[cursor].tick);

                if (hitTick <= tick)
                {
                    next = Next::hit;
                    tick = hitTick;
                }
            }

            if (length > 0)
            {
                const auto loopEndTick = static_cast<double> (loopStart() + length);

                if (loopEndTick <= tick)
                {
                    next = Next::loopEnd;
                    tick = loopEndTick;
                }
            }

            const auto sample = std::max (sampleAt (tick), blockStart);

            if (sample >= blockEnd)
                break;

            if (next == Next::loopEnd)
            {
                if (! settings.loop)
                {
                    playing = false;
                    result.finished = true;
                    break;
                }

                ++pass;
                cursor = 0;
                gridOrigin = loopStart();
                originBar = 0;
                timeSignature = pendingTimeSignature; // the loop start is a bar line
                nextClick = gridOrigin;
                continue;
            }

            if (result.eventCount == out.size())
            {
                // Out of space: stop just before this event, so the next call starts with it.
                sampleCounter = sample;
                result.samplesDone = static_cast<int> (sample - blockStart);
                return result;
            }

            auto& event = out[result.eventCount++];
            event.offset = static_cast<int> (sample - blockStart);

            if (next == Next::hit)
            {
                const auto& hit = groove->hits[cursor++];
                event.kind = SequencerEvent::Kind::hit;
                event.note = hit.note;
                event.velocity = hit.velocity;
                event.countIn = false;
                continue;
            }

            // A metronome click; a new time signature starts at a bar line.
            const auto barTicks = ticksPerBar (timeSignature);
            const bool onBarLine = (nextClick - gridOrigin) % barTicks == 0;

            if (onBarLine && pendingTimeSignature != timeSignature)
            {
                originBar += (nextClick - gridOrigin) / barTicks;
                gridOrigin = nextClick;
                timeSignature = pendingTimeSignature;
            }

            event.kind = onBarLine ? SequencerEvent::Kind::accentedClick : SequencerEvent::Kind::click;
            event.note = 0;
            event.velocity = 0;
            event.countIn = nextClick < 0;
            nextClick += ticksPerBeat (timeSignature);
        }

        sampleCounter = blockEnd;
        return result;
    }

    PlayPosition Sequencer::position() const noexcept
    {
        PlayPosition now;
        now.playing = playing;

        if (! playing)
            return now;

        const auto tick = tickAt (sampleCounter);
        now.countingIn = tick < 0.0;

        const auto length = loopLength();

        // Right on the loop end, before the next block wraps it, show the loop start.
        if (length > 0 && tick >= static_cast<double> (loopStart() + length))
            return now;

        const auto barTicks = static_cast<double> (ticksPerBar (timeSignature));
        const auto sinceOrigin = tick - static_cast<double> (gridOrigin);
        const auto barsSinceOrigin = std::floor (sinceOrigin / barTicks);
        const auto inBar = sinceOrigin - barsSinceOrigin * barTicks;

        now.bar = now.countingIn ? 0 : originBar + static_cast<std::int64_t> (barsSinceOrigin);
        now.beat = static_cast<int> (std::floor (inBar / static_cast<double> (ticksPerBeat (timeSignature))));
        return now;
    }
} // namespace dc
