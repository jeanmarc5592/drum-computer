#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/RegionSelector.h>

#include <array>
#include <vector>

using namespace dc;
using dc::sfz::RegionDescription;

namespace
{
    RegionDescription region (int lokey, int hikey, int lovel = 1, int hivel = 127)
    {
        RegionDescription r;
        r.sample = "x.wav";
        r.lokey = lokey;
        r.hikey = hikey;
        r.lovel = lovel;
        r.hivel = hivel;
        return r;
    }

    RegionDescription roundRobin (int key, int length, int position)
    {
        auto r = region (key, key);
        r.seqLength = length;
        r.seqPosition = position;
        return r;
    }

    RegionDescription randomRange (int key, float lorand, float hirand)
    {
        auto r = region (key, key);
        r.lorand = lorand;
        r.hirand = hirand;
        return r;
    }

    std::vector<std::size_t> selectAll (RegionSelector& selector, int note, int velocity, float random = 0.0f)
    {
        std::array<std::size_t, 8> buffer {};
        const auto count = selector.select (note, velocity, random, buffer);
        return { buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t> (count) };
    }
} // namespace

TEST_CASE ("RegionSelector picks regions whose key range contains the note", "[sampler][selector]")
{
    const std::vector regions { region (36, 36), region (38, 40), region (0, 127) };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 36, 100) == std::vector<std::size_t> { 0, 2 });
    CHECK (selectAll (selector, 38, 100) == std::vector<std::size_t> { 1, 2 });
    CHECK (selectAll (selector, 40, 100) == std::vector<std::size_t> { 1, 2 });
    CHECK (selectAll (selector, 41, 100) == std::vector<std::size_t> { 2 });
}

TEST_CASE ("RegionSelector picks the velocity layer, bounds included", "[sampler][selector]")
{
    const std::vector regions { region (38, 38, 1, 63), region (38, 38, 64, 127) };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 38, 1) == std::vector<std::size_t> { 0 });
    CHECK (selectAll (selector, 38, 63) == std::vector<std::size_t> { 0 });
    CHECK (selectAll (selector, 38, 64) == std::vector<std::size_t> { 1 });
    CHECK (selectAll (selector, 38, 127) == std::vector<std::size_t> { 1 });
}

TEST_CASE ("RegionSelector returns nothing when no region matches", "[sampler][selector]")
{
    const std::vector regions { region (36, 36) };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 37, 100).empty());
}

TEST_CASE ("RegionSelector cycles through round-robin positions", "[sampler][selector]")
{
    const std::vector regions { roundRobin (38, 3, 1), roundRobin (38, 3, 2), roundRobin (38, 3, 3) };
    RegionSelector selector (regions);

    std::vector<std::size_t> played;
    for (int hit = 0; hit < 6; ++hit)
    {
        const auto selected = selectAll (selector, 38, 100);
        REQUIRE (selected.size() == 1);
        played.push_back (selected.front());
    }

    CHECK (played == std::vector<std::size_t> { 0, 1, 2, 0, 1, 2 });
}

TEST_CASE ("RegionSelector counts round-robin hits per region range", "[sampler][selector]")
{
    auto softA = roundRobin (38, 2, 1);
    auto softB = roundRobin (38, 2, 2);
    auto loudA = roundRobin (38, 2, 1);
    auto loudB = roundRobin (38, 2, 2);
    softA.hivel = softB.hivel = 63;
    loudA.lovel = loudB.lovel = 64;

    const std::vector regions { softA, softB, loudA, loudB };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 38, 30) == std::vector<std::size_t> { 0 });
    CHECK (selectAll (selector, 38, 100) == std::vector<std::size_t> { 2 });
    CHECK (selectAll (selector, 38, 100) == std::vector<std::size_t> { 3 });
    CHECK (selectAll (selector, 38, 30) == std::vector<std::size_t> { 1 });
    CHECK (selectAll (selector, 37, 30).empty()); // other notes do not advance the counters
    CHECK (selectAll (selector, 38, 30) == std::vector<std::size_t> { 0 });
}

TEST_CASE ("RegionSelector picks by random range, upper bound excluded", "[sampler][selector]")
{
    const std::vector regions { randomRange (42, 0.0f, 0.5f), randomRange (42, 0.5f, 1.0f) };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 42, 100, 0.0f) == std::vector<std::size_t> { 0 });
    CHECK (selectAll (selector, 42, 100, 0.49f) == std::vector<std::size_t> { 0 });
    CHECK (selectAll (selector, 42, 100, 0.5f) == std::vector<std::size_t> { 1 });
    CHECK (selectAll (selector, 42, 100, 0.999f) == std::vector<std::size_t> { 1 });
}

TEST_CASE ("RegionSelector writes no more regions than the output holds", "[sampler][selector]")
{
    const std::vector regions { region (36, 36), region (36, 36), region (36, 36) };
    RegionSelector selector (regions);

    std::array<std::size_t, 2> buffer {};
    CHECK (selector.select (36, 100, 0.0f, buffer) == 2);
    CHECK (buffer == std::array<std::size_t, 2> { 0, 1 });
}

TEST_CASE ("RegionSelector reset restarts round-robin", "[sampler][selector]")
{
    const std::vector regions { roundRobin (38, 2, 1), roundRobin (38, 2, 2) };
    RegionSelector selector (regions);

    CHECK (selectAll (selector, 38, 100) == std::vector<std::size_t> { 0 });
    selector.reset();
    CHECK (selectAll (selector, 38, 100) == std::vector<std::size_t> { 0 });
}
