#include <dc/engine/song/Arrangement.h>

#include <algorithm>
#include <iterator>
#include <string>

namespace dc
{
    namespace
    {
        constexpr TimeSignature songStartTimeSignature { .numerator = 4, .denominator = 4 };

        std::string clipName (const SongClip& clip)
        {
            return "the clip at bar " + std::to_string (clip.startBar + 1);
        }

        std::string capitalised (std::string text)
        {
            if (! text.empty() && text.front() >= 'a' && text.front() <= 'z')
                text.front() = static_cast<char> (text.front() - 'a' + 'A');
            return text;
        }

        std::optional<std::string> checkGroove (const Groove& groove, const std::string& owner)
        {
            if (! isSupportedTimeSignature (groove.timeSignature))
                return "The groove of " + owner + " has an unsupported time signature.";

            const auto barTicks = ticksPerBar (groove.timeSignature);
            if (groove.lengthInTicks <= 0 || groove.lengthInTicks % barTicks != 0)
                return "The groove of " + owner + " must be whole bars long.";

            const auto outside = [&groove] (const GrooveHit& hit)
            { return hit.tick < 0 || hit.tick >= groove.lengthInTicks; };
            if (std::ranges::any_of (groove.hits, outside))
                return "The groove of " + owner + " has a hit outside its length.";

            return std::nullopt;
        }

        std::optional<std::string> checkClip (const SongClip& clip, std::int64_t previousEndBar)
        {
            if (clip.startBar < 0)
                return "A clip starts before the song.";

            const auto name = clipName (clip);
            if (clip.startBar < previousEndBar)
                return capitalised (name) + " overlaps the clip before it.";

            if (clip.lengthBars < 1 || clip.lengthBars > maxClipBars)
                return capitalised (name) + " must be 1 to " + std::to_string (maxClipBars) + " bars long.";

            if (clip.startBar + clip.lengthBars > maxSongBars)
                return "The song is longer than " + std::to_string (maxSongBars) + " bars.";

            return checkGroove (clip.groove, name);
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
            for (std::int64_t passStart = 0; passStart < clipTicks; passStart += groove.lengthInTicks)
            {
                for (const auto& hit : groove.hits)
                {
                    const auto offset = passStart + hit.tick;
                    if (offset >= clipTicks)
                        break; // hits are sorted, so the rest of this pass is past the clip's end too

                    if (arrangement.hits.size() >= maxSongHits)
                        return { .arrangement = std::nullopt, .error = "The song has more than " + std::to_string (maxSongHits) + " hits." };

                    arrangement.hits.push_back ({ .tick = tick + offset, .note = hit.note, .velocity = hit.velocity });
                }
            }

            tick += clipTicks;
            bar += clip.lengthBars;
        }

        arrangement.lengthInBars = bar;
        arrangement.lengthInTicks = tick;
        return { .arrangement = std::move (arrangement), .error = std::nullopt };
    }

    std::int64_t tickAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept
    {
        const auto& change = changeAt (arrangement, bar, &MeterChange::bar);
        return change.tick + (bar - change.bar) * ticksPerBar (change.timeSignature);
    }

    std::int64_t barAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept
    {
        const auto& change = changeAt (arrangement, tick, &MeterChange::tick);
        return change.bar + (tick - change.tick) / ticksPerBar (change.timeSignature);
    }

    TimeSignature timeSignatureAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept
    {
        return changeAt (arrangement, bar, &MeterChange::bar).timeSignature;
    }
} // namespace dc
