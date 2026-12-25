#include <dc/engine/sampler/ComposeKit.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace dc
{
    namespace
    {
        constexpr std::array hiHatNotes { hiHatClosedNote, hiHatPedalNote, hiHatOpenNote };

        bool isClosingHiHat (int note)
        {
            return note == hiHatClosedNote || note == hiHatPedalNote;
        }

        /** A region covering exactly one hi-hat note, or none. */
        std::optional<int> hiHatNoteOf (const sfz::RegionDescription& region)
        {
            if (region.lokey != region.hikey || std::ranges::find (hiHatNotes, region.lokey) == hiHatNotes.end())
                return std::nullopt;

            return region.lokey;
        }

        struct Builder
        {
            std::vector<sfz::RegionDescription> regions;
            std::vector<std::shared_ptr<const SampleData>> samples;

            void add (sfz::RegionDescription region, std::shared_ptr<const SampleData> sample)
            {
                regions.push_back (std::move (region));
                samples.push_back (std::move (sample));
            }

            /** Adds the parts of `region` that lie outside the `removed` notes, and a region of its own
                for each `split` note it covers. */
            void addCut (const sfz::RegionDescription& region,
                         const std::shared_ptr<const SampleData>& sample,
                         const std::set<int>& removed,
                         const std::set<int>& split)
            {
                auto start = region.lokey;

                const auto addPiece = [&] (int lokey, int hikey)
                {
                    if (lokey > hikey)
                        return;

                    auto piece = region;
                    piece.lokey = lokey;
                    piece.hikey = hikey;
                    add (std::move (piece), sample);
                };

                for (auto note = region.lokey; note <= region.hikey; ++note)
                {
                    if (removed.contains (note))
                    {
                        addPiece (start, note - 1);
                        start = note + 1;
                    }
                    else if (split.contains (note))
                    {
                        addPiece (start, note - 1);
                        addPiece (note, note);
                        start = note + 1;
                    }
                }

                addPiece (start, region.hikey);
            }
        };

        sfz::RegionDescription regionForPad (const PadSample& pad)
        {
            sfz::RegionDescription region;
            region.sample = pad.name;
            region.lokey = pad.note;
            region.hikey = pad.note;
            region.pitchKeycenter = pad.note;
            return region;
        }

        /** The kit's own hi-hat group if its remaining hi-hat regions have one, else a new group. */
        std::int64_t hiHatGroup (const std::vector<sfz::RegionDescription>& regions, const std::set<int>& padNotes)
        {
            for (const auto& region : regions)
            {
                const auto note = hiHatNoteOf (region);

                if (! note.has_value() || padNotes.contains (*note))
                    continue;

                if (isClosingHiHat (*note) && region.group != 0)
                    return region.group;

                if (*note == hiHatOpenNote && region.offBy.has_value() && *region.offBy != 0)
                    return *region.offBy;
            }

            std::int64_t highest = 0;

            for (const auto& region : regions)
                highest = std::max ({ highest, region.group, region.offBy.value_or (0) });

            return highest + 1;
        }
    } // namespace

    std::unique_ptr<Kit> composeKit (const Kit* base, std::span<const PadSample> padSamples)
    {
        if (base == nullptr && padSamples.empty())
            return nullptr;

        std::set<int> padNotes;

        for (const auto& pad : padSamples)
            padNotes.insert (pad.note);

        const auto groupHiHat = std::ranges::any_of (hiHatNotes, [&padNotes] (int note)
                                                     { return padNotes.contains (note); });
        const std::set<int> split = groupHiHat ? std::set<int> (hiHatNotes.begin(), hiHatNotes.end()) : std::set<int> {};

        Builder builder;

        if (base != nullptr)
            for (std::size_t i = 0; i < base->regions.size(); ++i)
                builder.addCut (base->regions[i], base->regionSamples[i], padNotes, split);

        const auto kitPieces = builder.regions.size();

        for (const auto& pad : padSamples)
            builder.add (regionForPad (pad), pad.sample);

        if (groupHiHat)
        {
            const std::vector kitRegions (builder.regions.begin(), builder.regions.begin() + static_cast<std::ptrdiff_t> (kitPieces));
            const auto group = hiHatGroup (kitRegions, padNotes);

            for (auto& region : builder.regions)
            {
                const auto note = hiHatNoteOf (region);

                if (! note.has_value())
                    continue;

                if (isClosingHiHat (*note))
                    region.group = group;
                else
                    region.offBy = group;
            }
        }

        auto name = base != nullptr ? base->name : std::string ("Pad samples");
        auto warnings = base != nullptr ? base->warnings : std::vector<sfz::Diagnostic> {};

        return std::make_unique<Kit> (std::move (name), std::move (builder.regions), std::move (builder.samples), std::move (warnings));
    }
} // namespace dc
