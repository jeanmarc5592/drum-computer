#include <dc/engine/library/MagentaClip.h>

#include <algorithm>
#include <map>
#include <utility>

namespace dc
{
    namespace
    {
        /** How far before a bar line a hit still counts as the next bar's downbeat. */
        constexpr std::int64_t earlyWindow = ticksPerQuarterNote / 8;
    } // namespace

    std::optional<int> mapMagentaNote (int note) noexcept
    {
        switch (note)
        {
            case 36:
                return 36; // kick
            case 37: // cross-stick
            case 38: // snare head
            case 40: // snare rim
                return 38;
            case 48: // tom 1
            case 50: // tom 1 rim
                return 48;
            case 45: // tom 2
            case 47: // tom 2 rim
                return 45;
            case 43: // tom 3
            case 58: // tom 3 rim
                return 43;
            case 22: // hi-hat closed edge
            case 42: // hi-hat closed bow
                return 42;
            case 44:
                return 44; // hi-hat pedal
            case 26: // hi-hat open edge
            case 46: // hi-hat open bow
                return 46;
            case 49: // crash 1 bow
            case 55: // crash 1 edge
                return 49;
            case 52: // crash 2 edge
            case 57: // crash 2 bow
                return 57;
            case 51: // ride bow
            case 53: // ride bell
            case 59: // ride edge
                return 51;
            default:
                return std::nullopt;
        }
    }

    MagentaClipResult cutMagentaClip (const Groove& performance, const MagentaClipRange& range)
    {
        MagentaClipResult result;
        const auto barTicks = ticksPerBar (performance.timeSignature);

        if (range.firstBar < 0 || range.bars < 1 || (range.firstBar + range.bars) * barTicks > performance.lengthInTicks)
        {
            result.error = "the bars are outside the performance";
            return result;
        }

        const auto start = range.firstBar * barTicks;
        const auto length = range.bars * barTicks;

        Groove clip;
        clip.name = range.name;
        clip.bpm = performance.bpm;
        clip.timeSignature = performance.timeSignature;
        clip.lengthInTicks = length;

        std::map<int, int> dropped; // note → hits

        for (const auto& hit : performance.hits)
        {
            const auto offset = hit.tick - start;

            if (offset < -earlyWindow || offset >= length - earlyWindow)
                continue;

            const auto note = mapMagentaNote (hit.note);

            if (! note.has_value())
            {
                ++dropped[hit.note];
                continue;
            }

            clip.hits.push_back ({ .tick = std::max<std::int64_t> (offset, 0), .note = *note, .velocity = hit.velocity });
        }

        for (const auto& [note, count] : dropped)
            result.warnings.push_back ("dropped " + std::to_string (count) + " hits of note " + std::to_string (note) + ", which has no pad");

        if (clip.hits.empty())
        {
            result.error = "the clip has no hits";
            return result;
        }

        std::ranges::stable_sort (clip.hits, [] (const GrooveHit& a, const GrooveHit& b)
                                  { return std::pair (a.tick, a.note) < std::pair (b.tick, b.note); });

        result.groove = std::move (clip);
        return result;
    }
} // namespace dc
