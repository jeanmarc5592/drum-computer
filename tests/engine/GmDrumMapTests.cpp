#include <catch2/catch_test_macros.hpp>
#include <dc/engine/GmDrumMap.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

// The table in docs/PLAN_M1.md; ui/src/features/kit/gmPads.test.ts checks the same table.
TEST_CASE ("gmPads matches the GM pad table of the plan", "[gm]")
{
    const std::vector<std::pair<std::string, int>> expected {
        { "Kick", 36 },
        { "Snare", 38 },
        { "Hi-hat closed", 42 },
        { "Hi-hat pedal", 44 },
        { "Hi-hat open", 46 },
        { "Tom 1", 48 },
        { "Tom 2", 45 },
        { "Floor tom", 43 },
        { "Crash 1", 49 },
        { "Crash 2", 57 },
        { "Ride", 51 },
        { "China", 52 },
    };

    std::vector<std::pair<std::string, int>> actual;
    actual.reserve (dc::gmPads.size());
    for (const auto& pad : dc::gmPads)
        actual.emplace_back (std::string (pad.name), pad.note);

    CHECK (actual == expected);
}

TEST_CASE ("gmPads uses every note once", "[gm]")
{
    std::set<int> notes;
    for (const auto& pad : dc::gmPads)
        notes.insert (pad.note);

    CHECK (notes.size() == dc::gmPads.size());
}
