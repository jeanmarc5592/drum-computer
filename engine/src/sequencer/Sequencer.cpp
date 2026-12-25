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

        std::int64_t floorTick (double tick) noexcept
        {
            return static_cast<std::int64_t> (std::floor (tick));
        }
    } // namespace

    HumanizeDeviation humanizeDeviation (std::int64_t pass, std::size_t hitIndex) noexcept
    {
        constexpr std::uint64_t seed = 0x5EED'D2C3'0F1E'A5B7ULL;
        const auto hash = mix (seed ^ mix ((static_cast<std::uint64_t> (pass) << 20U) ^ static_cast<std::uint64_t> (hitIndex)));
        return { .timing = triangular (hash), .velocity = triangular (mix (hash)) };
    }

    //==============================================================================
    // Tempo

    void Sequencer::prepare (double newSampleRate) noexcept
    {
        sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        playing = false;
        setTempo (bpm);
    }

    void Sequencer::setTempo (double newBpm) noexcept
    {
        segmentTick = tickAt (sampleCounter);
        segmentSample = static_cast<double> (sampleCounter);
        setRates (newBpm);
    }

    void Sequencer::setTempoAt (double tick, double newBpm) noexcept
    {
        segmentSample += (tick - segmentTick) * samplesPerTick;
        segmentTick = tick;
        setRates (newBpm);
    }

    void Sequencer::setRates (double newBpm) noexcept
    {
        bpm = std::isfinite (newBpm) ? std::clamp (newBpm, minBpm, maxBpm) : 120.0;
        ticksPerSample = bpm * static_cast<double> (ticksPerQuarterNote) / (60.0 * sampleRate);
        samplesPerTick = sampleRate * 60.0 / (bpm * static_cast<double> (ticksPerQuarterNote));
    }

    double Sequencer::tickAt (std::int64_t sample) const noexcept
    {
        return segmentTick + (static_cast<double> (sample) - segmentSample) * ticksPerSample;
    }

    std::int64_t Sequencer::sampleAt (double tick) const noexcept
    {
        return static_cast<std::int64_t> (std::llround (segmentSample + (tick - segmentTick) * samplesPerTick));
    }

    //==============================================================================
    // What plays: a groove, a song or neither (the metronome alone)

    std::span<const GrooveHit> Sequencer::hits() const noexcept
    {
        if (groove != nullptr)
            return groove->hits;

        return arrangement != nullptr ? std::span<const GrooveHit> { arrangement->hits } : std::span<const GrooveHit> {};
    }

    std::int64_t Sequencer::songEnd() const noexcept
    {
        if (groove != nullptr)
            return groove->lengthInTicks;

        return arrangement != nullptr ? arrangement->lengthInTicks : 0;
    }

    std::int64_t Sequencer::regionStart() const noexcept
    {
        return arrangement != nullptr ? arrangement->loopStartTick : 0;
    }

    std::int64_t Sequencer::regionEnd() const noexcept
    {
        return arrangement != nullptr ? arrangement->loopEndTick : songEnd();
    }

    std::int64_t Sequencer::passEndFor (bool loop, std::int64_t localTick) const noexcept
    {
        // With loop on, a pass ends at the end of the loop range, unless playback is already past
        // it (loop was turned on late): then it plays to the song's end first.
        if (loop && regionEnd() > regionStart() && localTick < regionEnd())
            return regionEnd();

        return songEnd() > 0 ? songEnd() : noEnd; // without anything to play the metronome runs on
    }

    std::size_t Sequencer::firstHitFrom (std::int64_t offset) const noexcept
    {
        // The first hit that has not reached its sample yet, for hits placed at offset + tick.
        const auto all = hits();
        const auto tick = floorTick (tickAt (sampleCounter)) - offset;
        auto index = static_cast<std::size_t> (std::ranges::lower_bound (all, tick, {}, &GrooveHit::tick) - all.begin());

        while (index > 0 && sampleAt (static_cast<double> (offset + all[index - 1].tick)) >= sampleCounter)
            --index;

        while (index < all.size() && sampleAt (static_cast<double> (offset + all[index].tick)) < sampleCounter)
            ++index;

        return index;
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

    void Sequencer::setSongStart (std::int64_t bar) noexcept
    {
        songStartBar = std::max (std::int64_t { 0 }, bar);
    }

    //==============================================================================
    // Songs: tempo map, time signature map and loop passes

    const TempoSegment* Sequencer::nextTempoChange() const noexcept
    {
        if (arrangement == nullptr || tempoIndex >= arrangement->tempoChanges.size())
            return nullptr;

        // Changes at or past the end of the pass never play: the loop or the end of playback comes first.
        const auto& change = arrangement->tempoChanges[tempoIndex];
        return change.tick < passEnd ? &change : nullptr;
    }

    void Sequencer::placeSongTempo (std::int64_t localTick) noexcept
    {
        // Live, like a tempo change from the transport: the new tempo starts at the current sample.
        const auto tick = std::max (std::int64_t { 0 }, localTick);
        setTempo (tempoAtTick (*arrangement, tick));
        const auto& changes = arrangement->tempoChanges;
        tempoIndex = static_cast<std::size_t> (std::ranges::upper_bound (changes, tick, {}, &TempoSegment::tick) - changes.begin());
    }

    void Sequencer::placeSongGrid (std::int64_t tick) noexcept
    {
        // The metronome grid starts at the time signature change in force.
        const auto& change = meterChangeAtTick (*arrangement, tick - passOffset);
        timeSignature = change.timeSignature;
        pendingTimeSignature = timeSignature;
        gridOrigin = passOffset + change.tick;
        originBar = change.bar;
    }

    void Sequencer::wrapPass() noexcept
    {
        // The pass ends at passEnd and the next one starts at the loop range's start.
        passOffset += passEnd - regionStart();
        passEnd = passEndFor (true, regionStart());
        ++pass;
    }

    void Sequencer::placeCursor (double tick) noexcept
    {
        hitCursor = 0;
        pendingCount = 0; // hits of the previous groove or song

        if (groove != nullptr)
        {
            // A groove keeps the position within its own loop.
            const auto length = groove->lengthInTicks;
            pass = tick >= 0.0 ? static_cast<std::int64_t> (std::floor (tick / static_cast<double> (length))) : 0;
            passOffset = pass * length;
            passEnd = length;
        }
        else if (arrangement != nullptr && tick >= static_cast<double> (countInEnd))
        {
            // A song keeps its position; if it is now past the end of the pass, the pass ends at once.
            passEnd = passEndFor (loopOn, floorTick (tick) - passOffset);
        }
        else if (arrangement == nullptr)
        {
            pass = 0;
            passOffset = 0;
            passEnd = noEnd;
        }

        hitPass = pass;
        hitOffset = passOffset;
        hitPassEnd = passEnd;

        if (arrangement != nullptr)
            placeSongTempo ((tick < static_cast<double> (countInEnd) ? countInEnd : floorTick (tick)) - passOffset);

        if (tick < static_cast<double> (countInEnd))
        {
            // Counting in: playback starts where the count-in ends.
            if (arrangement != nullptr)
                hitCursor = static_cast<std::size_t> (std::ranges::lower_bound (arrangement->hits, countInEnd - passOffset, {}, &GrooveHit::tick) - arrangement->hits.begin());
            return;
        }

        hitCursor = firstHitFrom (hitOffset);

        // Restart the metronome grid (at the loop start for a groove) and find the next beat.
        if (arrangement != nullptr)
        {
            placeSongGrid (floorTick (tick));
        }
        else
        {
            gridOrigin = passOffset;
            originBar = 0;
        }

        const auto beat = ticksPerBeat (timeSignature);
        nextClick = gridOrigin + floorDiv (floorTick (tick) - gridOrigin, beat) * beat;

        while (sampleAt (static_cast<double> (nextClick)) < sampleCounter)
            nextClick += beat;
    }

    //==============================================================================
    // Transport

    void Sequencer::start (const TransportSettings& settings) noexcept
    {
        loopOn = settings.loop;
        pass = 0;
        passOffset = 0;
        hitPass = 0;
        hitOffset = 0;
        pendingCount = 0;
        sampleCounter = 0;
        segmentSample = 0.0;

        std::int64_t startTick = 0; // where playback starts after the count-in
        std::int64_t startBar = 0;
        auto startBpm = settings.bpm;

        if (arrangement != nullptr)
        {
            startBar = songStartBar < arrangement->lengthInBars ? songStartBar : 0;
            startTick = tickAtBar (*arrangement, startBar);

            // A song counts in with the time signature and tempo of its start bar.
            timeSignature = timeSignatureAtBar (*arrangement, startBar);
            startBpm = tempoAtTick (*arrangement, startTick);
            const auto& changes = arrangement->tempoChanges;
            tempoIndex = static_cast<std::size_t> (std::ranges::upper_bound (changes, startTick, {}, &TempoSegment::tick) - changes.begin());
            hitCursor = static_cast<std::size_t> (std::ranges::lower_bound (arrangement->hits, startTick, {}, &GrooveHit::tick) - arrangement->hits.begin());
        }
        else
        {
            timeSignature = supportedOr44 (settings.timeSignature);
            hitCursor = 0;
        }

        pendingTimeSignature = timeSignature;
        passEnd = passEndFor (loopOn, startTick);
        hitPassEnd = passEnd;
        countInEnd = startTick;

        const auto firstTick = settings.countIn ? startTick - ticksPerBar (timeSignature) : startTick;
        segmentTick = static_cast<double> (firstTick);
        setRates (startBpm);

        gridOrigin = firstTick;
        originBar = settings.countIn ? startBar - 1 : startBar;
        nextClick = firstTick;
        playing = true;
    }

    void Sequencer::stop() noexcept
    {
        playing = false;
    }

    //==============================================================================
    // Playback

    void Sequencer::scheduleHits (std::int64_t blockEnd, bool loop) noexcept
    {
        const auto all = hits();
        if (all.empty())
            return;

        const auto maxShift = humanizeTiming * maxHumanizeSeconds * sampleRate;
        const auto lookAhead = static_cast<std::int64_t> (std::ceil (maxShift));

        while (pendingCount < pending.size())
        {
            if (hitCursor == all.size() || all[hitCursor].tick >= hitPassEnd)
            {
                if (! loop || hitPassEnd == noEnd)
                    return; // the transport ends with the pass

                // The next pass starts at the loop range's start.
                hitOffset += hitPassEnd - regionStart();
                hitPassEnd = passEndFor (true, regionStart());
                ++hitPass;
                hitCursor = static_cast<std::size_t> (std::ranges::lower_bound (all, regionStart(), {}, &GrooveHit::tick) - all.begin());

                if (hitCursor == all.size() || all[hitCursor].tick >= hitPassEnd)
                    return; // the loop range has no hits
            }

            const auto& hit = all[hitCursor];
            const auto tick = static_cast<double> (hitOffset + hit.tick);

            if (sampleAt (tick) - lookAhead >= blockEnd)
                return;

            const auto deviation = humanizeDeviation (hitPass, hitCursor);
            const auto velocityFactor = 1.0 + deviation.velocity * humanizeVelocity * maxHumanizeVelocity;

            pending[pendingCount++] = { .tick = tick,
                                        .shift = static_cast<std::int64_t> (std::llround (deviation.timing * maxShift)),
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

        if (arrangement == nullptr)
        {
            if (settings.bpm != bpm)
                setTempo (settings.bpm);

            pendingTimeSignature = supportedOr44 (settings.timeSignature);
            loopOn = settings.loop;
        }
        else if (settings.loop != loopOn)
        {
            // Turning loop on or off moves the end of the pass in a song.
            loopOn = settings.loop;
            const auto now = tickAt (sampleCounter);
            if (now >= static_cast<double> (countInEnd) && passEndFor (loopOn, floorTick (now) - passOffset) != passEnd)
                placeCursor (now);
        }

        const auto blockStart = sampleCounter;
        const auto blockEnd = blockStart + numSamples;

        enum class Next : std::uint8_t
        {
            passEnd,
            tempoChange,
            hit,
            click
        };

        scheduleHits (blockEnd, settings.loop);

        for (;;)
        {
            // The earliest event; at equal samples the end of the pass comes first, then tempo changes, hits and clicks.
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

            const auto* tempoChange = nextTempoChange();
            if (tempoChange != nullptr)
            {
                const auto changeSample = std::max (sampleAt (static_cast<double> (passOffset + tempoChange->tick)), blockStart);

                if (changeSample <= sample)
                {
                    next = Next::tempoChange;
                    sample = changeSample;
                }
            }

            if (passEnd != noEnd)
            {
                const auto endSample = std::max (sampleAt (static_cast<double> (passOffset + passEnd)), blockStart);

                if (endSample <= sample)
                {
                    next = Next::passEnd;
                    sample = endSample;
                }
            }

            if (sample >= blockEnd)
                break;

            if (next == Next::passEnd)
            {
                if (! settings.loop)
                {
                    // Hits humanized past the end are dropped with the transport.
                    playing = false;
                    pendingCount = 0;
                    result.finished = true;
                    break;
                }

                wrapPass();
                nextClick = passOffset + regionStart(); // the loop start is a bar line

                if (arrangement != nullptr)
                {
                    // The song goes on at the loop start, with its tempo and time signature there;
                    // hits planned ahead move with the tempo.
                    placeSongGrid (nextClick);
                    const auto& changes = arrangement->tempoChanges;
                    setTempoAt (static_cast<double> (nextClick), tempoAtTick (*arrangement, regionStart()));
                    tempoIndex = static_cast<std::size_t> (std::ranges::upper_bound (changes, regionStart(), {}, &TempoSegment::tick) - changes.begin());
                    scheduleHits (blockEnd, settings.loop);
                }
                else
                {
                    gridOrigin = passOffset;
                    originBar = 0;
                    timeSignature = pendingTimeSignature;
                }
                continue;
            }

            if (next == Next::tempoChange && tempoChange != nullptr)
            {
                setTempoAt (static_cast<double> (passOffset + tempoChange->tick), tempoChange->bpm);
                ++tempoIndex;
                // A faster tempo brings later hits into this block.
                scheduleHits (blockEnd, settings.loop);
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

            if (onBarLine && arrangement != nullptr && nextClick >= countInEnd)
                pendingTimeSignature = meterChangeAtTick (*arrangement, nextClick - passOffset).timeSignature;

            if (onBarLine && pendingTimeSignature != timeSignature)
            {
                originBar += (nextClick - gridOrigin) / barTicks;
                gridOrigin = nextClick;
                timeSignature = pendingTimeSignature;
            }

            event.kind = onBarLine ? SequencerEvent::Kind::accentedClick : SequencerEvent::Kind::click;
            event.note = 0;
            event.velocity = 0;
            event.countIn = nextClick < countInEnd;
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
        now.countingIn = tick < static_cast<double> (countInEnd);

        if (now.countingIn)
        {
            now.tick = tick - static_cast<double> (countInEnd);
            now.bar = 0;
        }
        else if (passEnd != noEnd && tick >= static_cast<double> (passOffset + passEnd))
        {
            // Right on the end of the pass, before the next block wraps it, show the loop start.
            now.tick = static_cast<double> (regionStart());
            now.bar = arrangement != nullptr ? barAtTick (*arrangement, regionStart()) : 0;
            return now;
        }
        else
        {
            now.tick = tick - static_cast<double> (passOffset);
        }

        const auto barTicks = static_cast<double> (ticksPerBar (timeSignature));
        const auto sinceOrigin = tick - static_cast<double> (gridOrigin);
        const auto barsSinceOrigin = std::floor (sinceOrigin / barTicks);
        const auto inBar = sinceOrigin - barsSinceOrigin * barTicks;

        if (! now.countingIn)
            now.bar = originBar + static_cast<std::int64_t> (barsSinceOrigin);

        now.beat = static_cast<int> (std::floor (inBar / static_cast<double> (ticksPerBeat (timeSignature))));
        return now;
    }
} // namespace dc
