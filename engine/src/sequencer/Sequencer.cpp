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

        /** splitmix64: a well-mixed 64-bit hash, the same on every platform. */
        std::uint64_t mix (std::uint64_t value) noexcept
        {
            value += 0x9E37'79B9'7F4A'7C15ULL;
            value = (value ^ (value >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
            value = (value ^ (value >> 27U)) * 0x94D0'49BB'1331'11EBULL;
            return value ^ (value >> 31U);
        }

        /** A value in (-1, 1) from a triangular distribution: small values are the most likely. */
        double triangular (std::uint64_t hash) noexcept
        {
            constexpr auto scale = 1.0 / 4294967296.0; // 2^-32
            const auto first = static_cast<double> (hash & 0xFFFF'FFFFULL) * scale;
            const auto second = static_cast<double> (hash >> 32U) * scale;
            return first + second - 1.0;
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
        if (groove != nullptr)
            return groove->lengthInTicks;

        return arrangement != nullptr ? arrangement->lengthInTicks : 0; // without either the metronome runs on
    }

    std::span<const GrooveHit> Sequencer::hits() const noexcept
    {
        if (groove != nullptr)
            return groove->hits;

        return arrangement != nullptr ? std::span<const GrooveHit> { arrangement->hits } : std::span<const GrooveHit> {};
    }

    TimeSignature Sequencer::songTimeSignatureAt (std::int64_t tick) const noexcept
    {
        return meterChangeAtTick (*arrangement, tick - loopStart()).timeSignature;
    }

    void Sequencer::placeSongGrid (std::int64_t tick) noexcept
    {
        // The metronome grid starts at the time signature change in force.
        const auto& change = meterChangeAtTick (*arrangement, tick - loopStart());
        timeSignature = change.timeSignature;
        pendingTimeSignature = timeSignature;
        gridOrigin = loopStart() + change.tick;
        originBar = change.bar;
    }

    void Sequencer::setHumanize (double timingAmount, double velocityAmount) noexcept
    {
        const auto amount = [] (double value)
        { return std::isfinite (value) ? std::clamp (value, 0.0, 1.0) : 0.0; };

        humanizeTiming = amount (timingAmount);
        humanizeVelocity = amount (velocityAmount);
    }

    void Sequencer::setGroove (const Groove* newGroove) noexcept
    {
        groove = (newGroove != nullptr && newGroove->lengthInTicks > 0) ? newGroove : nullptr;
        arrangement = nullptr;

        if (playing)
            placeCursor (tickAt (sampleCounter));
    }

    void Sequencer::setArrangement (const Arrangement* newArrangement) noexcept
    {
        groove = nullptr;
        arrangement = (newArrangement != nullptr && ! newArrangement->meterChanges.empty()) ? newArrangement : nullptr;

        if (playing)
            placeCursor (tickAt (sampleCounter));
    }

    void Sequencer::placeCursor (double tick) noexcept
    {
        pass = 0;
        hitPass = 0;
        hitCursor = 0;
        pendingCount = 0; // hits of the previous groove

        if (tick < 0.0)
            return; // counting in: the groove starts at its beginning

        const auto length = loopLength();

        if (length > 0)
        {
            pass = static_cast<std::int64_t> (std::floor (tick / static_cast<double> (length)));
            hitPass = pass;
            const auto start = static_cast<double> (loopStart());
            const auto all = hits();

            // The first hit that has not reached its sample yet.
            while (hitCursor < all.size() && sampleAt (start + static_cast<double> (all[hitCursor].tick)) < sampleCounter)
                ++hitCursor;
        }

        // Restart the metronome grid (at the loop start for a groove) and find the next beat.
        if (arrangement != nullptr)
        {
            placeSongGrid (static_cast<std::int64_t> (std::floor (tick)));
        }
        else
        {
            gridOrigin = loopStart();
            originBar = 0;
        }

        const auto beat = ticksPerBeat (timeSignature);
        nextClick = gridOrigin + floorDiv (static_cast<std::int64_t> (std::floor (tick)) - gridOrigin, beat) * beat;

        while (sampleAt (static_cast<double> (nextClick)) < sampleCounter)
            nextClick += beat;
    }

    void Sequencer::start (const TransportSettings& settings) noexcept
    {
        timeSignature = arrangement != nullptr ? arrangement->meterChanges.front().timeSignature : supportedOr44 (settings.timeSignature);
        pendingTimeSignature = timeSignature;

        const auto startTick = settings.countIn ? -ticksPerBar (timeSignature) : std::int64_t { 0 };
        sampleCounter = 0;
        segmentSample = 0;
        segmentTick = static_cast<double> (startTick);
        setTempo (settings.bpm);

        pass = 0;
        hitPass = 0;
        hitCursor = 0;
        pendingCount = 0;
        gridOrigin = startTick;
        originBar = settings.countIn ? -1 : 0;
        nextClick = startTick;
        playing = true;
    }

    void Sequencer::stop() noexcept
    {
        playing = false;
    }

    void Sequencer::scheduleHits (std::int64_t blockEnd, bool loop) noexcept
    {
        const auto all = hits();
        if (all.empty())
            return;

        const auto length = static_cast<double> (loopLength());
        const auto maxShift = humanizeTiming * maxHumanizeSeconds * sampleRate;
        const auto lookAhead = static_cast<std::int64_t> (std::ceil (maxShift));

        while (pendingCount < pending.size())
        {
            if (hitCursor == all.size())
            {
                if (! loop)
                    return; // the transport ends at the loop end

                ++hitPass;
                hitCursor = 0;
            }

            const auto& hit = all[hitCursor];
            const auto tick = static_cast<double> (hitPass) * length + static_cast<double> (hit.tick);

            if (sampleAt (tick) - lookAhead >= blockEnd)
                return;

            const auto hash = mix (humanizeSeed ^ mix ((static_cast<std::uint64_t> (hitPass) << 20U) ^ static_cast<std::uint64_t> (hitCursor)));
            const auto velocityFactor = 1.0 + triangular (mix (hash)) * humanizeVelocity * maxHumanizeVelocity;

            pending[pendingCount++] = { .tick = tick,
                                        .shift = static_cast<std::int64_t> (std::llround (triangular (hash) * maxShift)),
                                        .order = nextOrder++,
                                        .note = hit.note,
                                        .velocity = std::clamp (static_cast<int> (std::lround (hit.velocity * velocityFactor)), 1, 127) };
            ++hitCursor;
        }
    }

    std::int64_t Sequencer::pendingSample (const PendingHit& hit, std::int64_t blockStart) const noexcept
    {
        // Computed when needed, so a tempo change still applies to hits scheduled ahead.
        return std::max (sampleAt (hit.tick) + hit.shift, blockStart);
    }

    std::size_t Sequencer::earliestPending (std::int64_t blockStart) const noexcept
    {
        std::size_t earliest = 0;

        for (std::size_t i = 1; i < pendingCount; ++i)
        {
            const auto sample = pendingSample (pending[i], blockStart);
            const auto best = pendingSample (pending[earliest], blockStart);

            if (sample < best || (sample == best && pending[i].order < pending[earliest].order))
                earliest = i;
        }

        return earliest;
    }

    SequencerBlock Sequencer::advance (int numSamples, const TransportSettings& settings, std::span<SequencerEvent> out) noexcept
    {
        SequencerBlock result;
        result.samplesDone = numSamples;

        if (! playing || numSamples <= 0)
            return result;

        if (settings.bpm != bpm)
            setTempo (settings.bpm);

        if (arrangement == nullptr)
            pendingTimeSignature = supportedOr44 (settings.timeSignature);

        const auto blockStart = sampleCounter;
        const auto blockEnd = blockStart + numSamples;

        enum class Next : std::uint8_t
        {
            loopEnd,
            hit,
            click
        };

        scheduleHits (blockEnd, settings.loop);

        for (;;)
        {
            // The earliest event; at equal samples the loop end comes first, then hits, then clicks.
            const auto length = loopLength();
            auto next = Next::click;
            auto sample = std::max (sampleAt (static_cast<double> (nextClick)), blockStart);
            std::size_t hitIndex = 0;

            if (pendingCount > 0)
            {
                hitIndex = earliestPending (blockStart);
                const auto hitSample = pendingSample (pending[hitIndex], blockStart);

                if (hitSample <= sample)
                {
                    next = Next::hit;
                    sample = hitSample;
                }
            }

            if (length > 0)
            {
                const auto loopEndSample = std::max (sampleAt (static_cast<double> (loopStart() + length)), blockStart);

                if (loopEndSample <= sample)
                {
                    next = Next::loopEnd;
                    sample = loopEndSample;
                }
            }

            if (sample >= blockEnd)
                break;

            if (next == Next::loopEnd)
            {
                if (! settings.loop)
                {
                    // Hits humanized past the end are dropped with the transport.
                    playing = false;
                    pendingCount = 0;
                    result.finished = true;
                    break;
                }

                ++pass;
                gridOrigin = loopStart();
                originBar = 0;
                timeSignature = arrangement != nullptr ? arrangement->meterChanges.front().timeSignature : pendingTimeSignature; // the loop start is a bar line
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
                const auto hit = pending[hitIndex];
                pending[hitIndex] = pending[--pendingCount];
                event.kind = SequencerEvent::Kind::hit;
                event.note = hit.note;
                event.velocity = hit.velocity;
                event.countIn = false;
                continue;
            }

            // A metronome click; a new time signature starts at a bar line.
            const auto barTicks = ticksPerBar (timeSignature);
            const bool onBarLine = (nextClick - gridOrigin) % barTicks == 0;

            if (onBarLine && arrangement != nullptr)
                pendingTimeSignature = songTimeSignatureAt (nextClick);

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

        now.tick = now.countingIn ? tick : tick - static_cast<double> (loopStart());
        now.bar = now.countingIn ? 0 : originBar + static_cast<std::int64_t> (barsSinceOrigin);
        now.beat = static_cast<int> (std::floor (inBar / static_cast<double> (ticksPerBeat (timeSignature))));
        return now;
    }
} // namespace dc
