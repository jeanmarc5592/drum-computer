#include <dc/engine/sampler/RegionSelector.h>

#include <algorithm>

namespace dc
{
    RegionSelector::RegionSelector (std::span<const sfz::RegionDescription> regionsToSelectFrom)
        : regions (regionsToSelectFrom),
          hitCounts (regionsToSelectFrom.size(), 0)
    {
    }

    std::size_t RegionSelector::select (int note, int velocity, float randomValue, std::span<std::size_t> out) noexcept
    {
        std::size_t written = 0;

        for (std::size_t index = 0; index < regions.size(); ++index)
        {
            const auto& region = regions[index];

            if (note < region.lokey || note > region.hikey || velocity < region.lovel || velocity > region.hivel)
                continue;

            auto& hits = hitCounts[index];
            const bool roundRobinMatches = hits % region.seqLength + 1 == region.seqPosition;
            hits = (hits + 1) % region.seqLength; // stays bounded however long the app runs

            const bool randomMatches = randomValue >= region.lorand && randomValue < region.hirand;

            if (roundRobinMatches && randomMatches && written < out.size())
                out[written++] = index;
        }

        return written;
    }

    void RegionSelector::reset() noexcept
    {
        std::ranges::fill (hitCounts, 0);
    }
} // namespace dc
