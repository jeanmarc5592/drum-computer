#pragma once

#include <dc/engine/sfz/KitDescription.h>

#include <cstddef>
#include <span>
#include <vector>

namespace dc
{
    /** Decides which regions of a kit play for a note-on. select() is real-time safe: it does not
        allocate, lock or throw. */
    class RegionSelector
    {
    public:
        /** Keeps a view of the regions; they must outlive the selector. */
        explicit RegionSelector (std::span<const sfz::RegionDescription> regions);

        /** Writes the indices of the regions to play into `out` (at most out.size()) and returns how
            many were written. `randomValue` is in [0, 1). Advances the round-robin counters of all
            regions whose key and velocity range contain the note. */
        [[nodiscard]] std::size_t select (int note, int velocity, float randomValue, std::span<std::size_t> out) noexcept;

        /** Restarts all round-robin counters. */
        void reset() noexcept;

    private:
        std::span<const sfz::RegionDescription> regions;
        std::vector<int> hitCounts; // one per region
    };
} // namespace dc
