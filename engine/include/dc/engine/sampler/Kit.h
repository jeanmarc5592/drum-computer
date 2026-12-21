#pragma once

#include <dc/engine/sampler/RegionSelector.h>
#include <dc/engine/sampler/SampleData.h>
#include <dc/engine/sfz/KitDescription.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace dc
{
    /** A loaded kit: regions with their decoded samples. regionSamples[i] belongs to regions[i];
        regions that share a sample file share the SampleData.

        Built off the audio thread and not changed afterwards, except for the round-robin state in
        `selector`, which only the audio thread uses. The selector refers to `regions`, so a Kit
        can be neither copied nor moved: create it with std::make_unique or std::make_shared. */
    struct Kit
    {
        Kit (std::string kitName,
             std::vector<sfz::RegionDescription> kitRegions,
             std::vector<std::shared_ptr<const SampleData>> kitRegionSamples,
             std::vector<sfz::Diagnostic> kitWarnings = {});

        Kit (const Kit&) = delete;
        Kit (Kit&&) = delete;
        Kit& operator= (const Kit&) = delete;
        Kit& operator= (Kit&&) = delete;
        ~Kit() = default;

        std::string name;
        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> regionSamples;
        std::vector<sfz::Diagnostic> warnings;
        RegionSelector selector;
        std::uint64_t generation = 0; // set by DrumEngine when the kit is handed to the audio thread
    };

    /** Returned by Sampler::oldestKitGenerationInUse when no kit is in use. */
    inline constexpr std::uint64_t noKitInUse = std::numeric_limits<std::uint64_t>::max();
} // namespace dc
