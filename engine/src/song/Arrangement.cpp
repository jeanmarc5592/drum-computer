#include <dc/engine/song/Arrangement.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace dc
{
    namespace
    {
        constexpr TimeSignature songStartTimeSignature { .numerator = 4, .denominator = 4 };

        std::string barNumber (const SongClip& clip)
        {
            return std::to_string (clip.startBar + 1);
        }

        std::optional<std::string> checkGroove (const Groove& groove, const std::string& subject)
        {
            if (! isSupportedTimeSignature (groove.timeSignature))
                return subject + " has an unsupported time signature.";

            const auto barTicks = ticksPerBar (groove.timeSignature);
            if (groove.lengthInTicks <= 0 || groove.lengthInTicks % barTicks != 0)
                return subject + " must be whole bars long.";

            const auto outside = [&groove] (const GrooveHit& hit)
            { return hit.tick < 0 || hit.tick >= groove.lengthInTicks; };
            if (std::ranges::any_of (groove.hits, outside))
                return subject + " has a hit outside its length.";

            return std::nullopt;
        }

        std::optional<std::string> checkFill (const SongClip& clip)
        {
            if (! clip.fill.has_value())
                return std::nullopt;

            const auto& fill = *clip.fill;
            const auto subject = "The fill of the clip at bar " + barNumber (clip);
            if (auto error = checkGroove (fill, subject))
                return error;

            if (fill.timeSignature != clip.groove.timeSignature)
                return subject + " must have the time signature of its groove.";

            if (fill.lengthInTicks >= clip.lengthBars * ticksPerBar (clip.groove.timeSignature))
                return subject + " must be shorter than the clip.";

            return std::nullopt;
        }

        std::optional<std::string> checkClip (const SongClip& clip, std::int64_t previousEndBar)
        {
            if (clip.startBar < 0)
                return "A clip starts before the song.";

            const auto name = "The clip at bar " + barNumber (clip);
            if (clip.startBar < previousEndBar)
                return name + " overlaps the clip before it.";

            if (clip.lengthBars < 1 || clip.lengthBars > maxClipBars)
                return name + " must be 1 to " + std::to_string (maxClipBars) + " bars long.";

            if (clip.startBar + clip.lengthBars > maxSongBars)
                return "The song is longer than " + std::to_string (maxSongBars) + " bars.";

            if (auto error = checkGroove (clip.groove, "The groove of the clip at bar " + barNumber (clip)))
                return error;

            return checkFill (clip);
        }

        bool isCrash (int note) noexcept
        {
            return note == downbeatCrashNote || note == 57; // crash 1 and crash 2
        }

        bool needsDownbeatCrash (const SongClip& clip) noexcept
        {
            const auto crashOnFirstTick = [] (const GrooveHit& hit)
            { return hit.tick == 0 && isCrash (hit.note); };
            return clip.crashOnDownbeat && std::ranges::none_of (clip.groove.hits, crashOnFirstTick);
        }

        /** Collects the expanded hits and stops at the song's hit limit. */
        class HitWriter
        {
        public:
            explicit HitWriter (std::vector<GrooveHit>& target) : hits (&target) {}

            /** Adds the hits of one pass of a groove that starts at passStart, up to (not including) end. */
            bool addPass (const Groove& groove, std::int64_t passStart, std::int64_t end)
            {
                for (const auto& hit : groove.hits)
                {
                    const auto tick = passStart + hit.tick;
                    if (tick >= end)
                        break; // hits are sorted, so the rest of the pass is past the end too

                    if (! add ({ .tick = tick, .note = hit.note, .velocity = hit.velocity }))
                        return false;
                }
                return true;
            }

            bool add (const GrooveHit& hit)
            {
                if (hits->size() >= maxSongHits)
                    return false;

                hits->push_back (hit);
                return true;
            }

        private:
            std::vector<GrooveHit>* hits; // never nullptr
        };

        /** Adds a clip's hits: the crash on the downbeat, the looped groove and the fill. */
        bool addClip (HitWriter& writer, const SongClip& clip, std::int64_t clipStart, std::int64_t clipTicks)
        {
            if (needsDownbeatCrash (clip) && ! writer.add ({ .tick = clipStart, .note = downbeatCrashNote, .velocity = downbeatCrashVelocity }))
                return false;

            const auto fillStart = clipStart + clipTicks - (clip.fill.has_value() ? clip.fill->lengthInTicks : 0);
            for (auto passStart = clipStart; passStart < fillStart; passStart += clip.groove.lengthInTicks)
                if (! writer.addPass (clip.groove, passStart, fillStart))
                    return false;

            return ! clip.fill.has_value() || writer.addPass (*clip.fill, fillStart, clipStart + clipTicks);
        }

        std::string bpmLimits()
        {
            return std::to_string (static_cast<int> (minBpm)) + " to " + std::to_string (static_cast<int> (maxBpm)) + " BPM";
        }

        std::optional<std::string> checkTempoChanges (const std::vector<TempoChange>& changes)
        {
            if (changes.empty() || changes.front().bar != 0)
                return "The song needs a tempo at bar 1.";

            if (changes.size() > maxTempoChanges)
                return "The song has more than " + std::to_string (maxTempoChanges) + " tempo changes.";

            std::int64_t previousBar = -1;
            for (const auto& change : changes)
            {
                const auto bar = std::to_string (change.bar + 1);
                if (change.bar <= previousBar)
                    return "The tempo changes must be sorted, at most one per bar.";

                if (change.bar >= maxSongBars)
                    return "The tempo change at bar " + bar + " is past the song's limit.";

                if (! std::isfinite (change.bpm) || change.bpm < minBpm || change.bpm > maxBpm)
                    return "The tempo at bar " + bar + " must be " + bpmLimits() + ".";

                previousBar = change.bar;
            }
            return std::nullopt;
        }

        /** The meter change in force at a position: the last one whose key is not after it. */
        template <typename Key>
        const MeterChange& changeAt (const Arrangement& arrangement, std::int64_t position, Key key) noexcept
        {
            const auto& changes = arrangement.meterChanges;
            const auto next = std::ranges::upper_bound (changes, position, {}, key);
            return next == changes.begin() ? changes.front() : *std::prev (next);
        }
    } // namespace

    ArrangeResult arrangeSong (const SongDescription& song)
    {
        Arrangement arrangement;
        arrangement.meterChanges.push_back ({ .bar = 0, .tick = 0, .timeSignature = songStartTimeSignature });

        HitWriter writer (arrangement.hits);
        auto timeSignature = songStartTimeSignature;
        std::int64_t bar = 0;
        std::int64_t tick = 0;

        for (const auto& clip : song.clips)
        {
            if (auto error = checkClip (clip, bar))
                return { .arrangement = std::nullopt, .error = std::move (error) };

            // A gap before the clip keeps the time signature of what came before.
            tick += (clip.startBar - bar) * ticksPerBar (timeSignature);
            bar = clip.startBar;

            const auto& groove = clip.groove;
            if (groove.timeSignature != timeSignature)
            {
                timeSignature = groove.timeSignature;
                if (arrangement.meterChanges.back().bar == bar)
                    arrangement.meterChanges.back().timeSignature = timeSignature;
                else
                    arrangement.meterChanges.push_back ({ .bar = bar, .tick = tick, .timeSignature = timeSignature });
            }

            const auto clipTicks = clip.lengthBars * ticksPerBar (timeSignature);
            if (! addClip (writer, clip, tick, clipTicks))
                return { .arrangement = std::nullopt, .error = "The song has more than " + std::to_string (maxSongHits) + " hits." };

            tick += clipTicks;
            bar += clip.lengthBars;
        }

        arrangement.lengthInBars = bar;
        arrangement.lengthInTicks = tick;

        if (auto error = checkTempoChanges (song.tempoChanges))
            return { .arrangement = std::nullopt, .error = std::move (error) };

        arrangement.loopEndTick = arrangement.lengthInTicks;
        if (song.loopRange.has_value())
        {
            const auto range = *song.loopRange;
            if (range.startBar < 0 || range.startBar >= range.endBar || range.endBar > maxSongBars)
                return { .arrangement = std::nullopt, .error = "The loop range must start before it ends, within " + std::to_string (maxSongBars) + " bars." };

            arrangement.loopStartTick = tickAtBar (arrangement, range.startBar);
            arrangement.loopEndTick = tickAtBar (arrangement, range.endBar);
        }

        arrangement.tempoChanges.reserve (song.tempoChanges.size());
        for (const auto& change : song.tempoChanges)
            arrangement.tempoChanges.push_back ({ .tick = tickAtBar (arrangement, change.bar), .bpm = change.bpm });

        return { .arrangement = std::move (arrangement), .error = std::nullopt };
    }

    std::int64_t tickAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept
    {
        const auto& change = changeAt (arrangement, bar, &MeterChange::bar);
        return change.tick + (bar - change.bar) * ticksPerBar (change.timeSignature);
    }

    std::int64_t barAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept
    {
        const auto& change = meterChangeAtTick (arrangement, tick);
        return change.bar + (tick - change.tick) / ticksPerBar (change.timeSignature);
    }

    const MeterChange& meterChangeAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept
    {
        return changeAt (arrangement, tick, &MeterChange::tick);
    }

    double tempoAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept
    {
        const auto& changes = arrangement.tempoChanges;
        if (changes.empty())
            return TempoChange {}.bpm;

        const auto next = std::ranges::upper_bound (changes, tick, {}, &TempoSegment::tick);
        return next == changes.begin() ? changes.front().bpm : std::prev (next)->bpm;
    }

    TimeSignature timeSignatureAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept
    {
        return changeAt (arrangement, bar, &MeterChange::bar).timeSignature;
    }
} // namespace dc
