#include <catch2/catch_test_macros.hpp>
#include <dc/engine/library/MagentaClip.h>

#include <map>
#include <utility>

using namespace dc;

namespace
{
    constexpr std::int64_t bar = ticksPerQuarterNote * 4;

    Groove performance (std::vector<GrooveHit> hits, std::int64_t bars)
    {
        Groove groove;
        groove.name = "1_rock_120_beat_4-4";
        groove.bpm = 120.0;
        groove.lengthInTicks = bars * bar;
        groove.hits = std::move (hits);
        return groove;
    }
} // namespace

TEST_CASE ("mapMagentaNote maps the Roland TD-11 notes to the twelve pads", "[library][magenta]")
{
    const std::map<int, int> expected {
        { 36, 36 }, // kick
        { 38, 38 }, // snare head
        { 40, 38 }, // snare rim
        { 37, 38 }, // cross-stick
        { 48, 48 }, // tom 1
        { 50, 48 }, // tom 1 rim
        { 45, 45 }, // tom 2
        { 47, 45 }, // tom 2 rim
        { 43, 43 }, // tom 3
        { 58, 43 }, // tom 3 rim
        { 42, 42 }, // hi-hat closed bow
        { 22, 42 }, // hi-hat closed edge
        { 44, 44 }, // hi-hat pedal
        { 46, 46 }, // hi-hat open bow
        { 26, 46 }, // hi-hat open edge
        { 49, 49 }, // crash 1 bow
        { 55, 49 }, // crash 1 edge
        { 57, 57 }, // crash 2 bow
        { 52, 57 }, // crash 2 edge
        { 51, 51 }, // ride bow
        { 59, 51 }, // ride edge
        { 53, 51 }, // ride bell
    };

    for (const auto& [roland, pad] : expected)
    {
        INFO ("note " << roland);
        CHECK (mapMagentaNote (roland) == pad);
    }

    CHECK_FALSE (mapMagentaNote (60).has_value());
    CHECK_FALSE (mapMagentaNote (0).has_value());
}

TEST_CASE ("cutMagentaClip maps the notes and keeps the exact timing", "[library][magenta]")
{
    const auto source = performance ({ { .tick = bar * 2 + 7, .note = 22, .velocity = 33 },
                                       { .tick = bar * 3 + 487, .note = 40, .velocity = 101 } },
                                     8);

    const auto clip = cutMagentaClip (source, { .firstBar = 2, .bars = 2, .name = "Driving verse" });

    REQUIRE (clip.groove.has_value());
    const auto groove = clip.groove.value_or (Groove {});
    CHECK (groove.name == "Driving verse");
    CHECK (groove.bpm == 120.0);
    CHECK (groove.lengthInTicks == bar * 2);
    REQUIRE (groove.hits.size() == 2);
    CHECK (groove.hits[0].tick == 7);
    CHECK (groove.hits[0].note == 42);
    CHECK (groove.hits[0].velocity == 33);
    CHECK (groove.hits[1].tick == bar + 487);
    CHECK (groove.hits[1].note == 38);
}

TEST_CASE ("cutMagentaClip moves hits just before a bar line into the following clip", "[library][magenta]")
{
    constexpr std::int64_t thirtySecond = ticksPerQuarterNote / 8;
    const auto source = performance ({ { .tick = bar - thirtySecond - 1, .note = 38, .velocity = 90 }, // stays in bar 0
                                       { .tick = bar - thirtySecond, .note = 36, .velocity = 100 }, // early downbeat of bar 1
                                       { .tick = bar * 2 - 5, .note = 49, .velocity = 110 } }, // early downbeat of bar 2
                                     4);

    const auto clip = cutMagentaClip (source, { .firstBar = 1, .bars = 1, .name = "One bar" });

    REQUIRE (clip.groove.has_value());
    const auto groove = clip.groove.value_or (Groove {});
    REQUIRE (groove.hits.size() == 1);
    // The early downbeat lands on the downbeat of the clip, so the clip starts with it.
    CHECK (groove.hits[0].tick == 0);
    CHECK (groove.hits[0].note == 36);
}

TEST_CASE ("cutMagentaClip drops notes without a pad and reports them", "[library][magenta]")
{
    const auto source = performance ({ { .tick = 0, .note = 36, .velocity = 100 },
                                       { .tick = 10, .note = 60, .velocity = 100 },
                                       { .tick = 20, .note = 60, .velocity = 100 } },
                                     1);

    const auto clip = cutMagentaClip (source, { .firstBar = 0, .bars = 1, .name = "c" });

    REQUIRE (clip.groove.has_value());
    CHECK (clip.groove.value_or (Groove {}).hits.size() == 1);
    REQUIRE (clip.warnings.size() == 1);
    CHECK (clip.warnings[0] == "dropped 2 hits of note 60, which has no pad");
}

TEST_CASE ("cutMagentaClip rejects ranges outside the performance and empty clips", "[library][magenta]")
{
    const auto source = performance ({ { .tick = 0, .note = 36, .velocity = 100 } }, 4);

    CHECK_FALSE (cutMagentaClip (source, { .firstBar = 3, .bars = 2, .name = "c" }).groove.has_value());
    CHECK_FALSE (cutMagentaClip (source, { .firstBar = -1, .bars = 1, .name = "c" }).groove.has_value());
    CHECK_FALSE (cutMagentaClip (source, { .firstBar = 0, .bars = 0, .name = "c" }).groove.has_value());

    const auto empty = cutMagentaClip (source, { .firstBar = 2, .bars = 1, .name = "c" });
    CHECK_FALSE (empty.groove.has_value());
    CHECK (empty.error.value_or ("") == "the clip has no hits");
}

TEST_CASE ("cutMagentaClip uses the time signature of the performance", "[library][magenta]")
{
    auto source = performance ({ { .tick = 0, .note = 36, .velocity = 100 } }, 0);
    source.timeSignature = { .numerator = 6, .denominator = 8 };
    source.lengthInTicks = 4 * ticksPerBar (source.timeSignature);
    source.hits.push_back ({ .tick = ticksPerBar (source.timeSignature) + 1, .note = 38, .velocity = 100 });

    const auto clip = cutMagentaClip (source, { .firstBar = 1, .bars = 1, .name = "c" });

    REQUIRE (clip.groove.has_value());
    const auto groove = clip.groove.value_or (Groove {});
    CHECK (groove.timeSignature.numerator == 6);
    CHECK (groove.lengthInTicks == ticksPerBar (source.timeSignature));
    REQUIRE (groove.hits.size() == 1);
    CHECK (groove.hits[0].tick == 1);
}
