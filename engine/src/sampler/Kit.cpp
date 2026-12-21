#include <dc/engine/sampler/Kit.h>

#include <utility>

namespace dc
{
    Kit::Kit (std::string kitName,
              std::vector<sfz::RegionDescription> kitRegions,
              std::vector<std::shared_ptr<const SampleData>> kitRegionSamples,
              std::vector<sfz::Diagnostic> kitWarnings)
        : name (std::move (kitName)),
          regions (std::move (kitRegions)),
          regionSamples (std::move (kitRegionSamples)),
          warnings (std::move (kitWarnings)),
          selector (regions)
    {
        jassert (regions.size() == regionSamples.size());
    }
} // namespace dc
