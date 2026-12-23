#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

#include <utility>

using namespace dc;
using namespace dc::bridge;

namespace
{
    constexpr juce::int64 barTicks = 4 * ticksPerQuarterNote;

    juce::var object (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
    {
        const juce::DynamicObject::Ptr result { new juce::DynamicObject() };
        for (const auto& [name, value] : properties)
            result->setProperty (name, value);
        return juce::var { result.get() };
    }

    juce::var varList (std::initializer_list<juce::var> values)
    {
        juce::Array<juce::var> result;
        for (const auto& value : values)
            result.add (value);
        return result;
    }

    juce::var pattern (juce::int64 bars = 1)
    {
        return object ({ { "name", "Gallop" },
                         { "hits", varList ({ object ({ { "tick", 0 }, { "note", 36 }, { "velocity", 100 } }) }) },
                         { "lengthInTicks", bars * barTicks },
                         { "timeSignature", object ({ { "numerator", 4 }, { "denominator", 4 } }) } });
    }

    juce::var clip (juce::var startBar, juce::var lengthBars, juce::var fill = juce::var(), juce::var crash = false)
    {
        return object ({ { "startBar", std::move (startBar) }, { "lengthBars", std::move (lengthBars) }, { "groove", pattern() }, { "fill", std::move (fill) }, { "crashOnDownbeat", std::move (crash) } });
    }

    juce::var song (juce::var clips, juce::var tempoChanges = varList ({ object ({ { "bar", 0 }, { "bpm", 120.0 } }) }), juce::var loopRange = juce::var())
    {
        return object ({ { "clips", std::move (clips) }, { "tempoChanges", std::move (tempoChanges) }, { "loopRange", std::move (loopRange) } });
    }

    SongParseResult parse (const juce::var& argument)
    {
        juce::Array<juce::var> args;
        args.add (argument);
        return parseSetSongArgs (args);
    }

    bool rejects (const juce::var& argument)
    {
        const auto result = parse (argument);
        return ! result.song.has_value() && ! result.error.empty();
    }

    juce::Array<juce::var> one (juce::var value)
    {
        juce::Array<juce::var> args;
        args.add (std::move (value));
        return args;
    }
} // namespace

TEST_CASE ("parseSetSongArgs reads clips, tempo changes and the loop range", "[bridge][song]")
{
    const auto result = parse (song (varList ({ clip (0, 4), clip (6, 2, pattern(), true) }),
                                     varList ({ object ({ { "bar", 0 }, { "bpm", 168 } }), object ({ { "bar", 4 }, { "bpm", 140.5 } }) }),
                                     object ({ { "startBar", 2 }, { "endBar", 8 } })));

    INFO (result.error);
    REQUIRE (result.song.has_value());
    const auto value = result.song.value_or (SongDescription {});
    REQUIRE (value.clips.size() == 2);
    CHECK (value.clips[0].startBar == 0);
    CHECK (value.clips[0].lengthBars == 4);
    CHECK (value.clips[0].groove.name == "Gallop");
    CHECK (value.clips[0].groove.hits.size() == 1);
    CHECK_FALSE (value.clips[0].fill.has_value());
    CHECK_FALSE (value.clips[0].crashOnDownbeat);
    CHECK (value.clips[1].startBar == 6);
    CHECK (value.clips[1].fill.has_value());
    CHECK (value.clips[1].crashOnDownbeat);
    REQUIRE (value.tempoChanges.size() == 2);
    CHECK (value.tempoChanges[1].bar == 4);
    CHECK (value.tempoChanges[1].bpm == 140.5);
    REQUIRE (value.loopRange.has_value());
    CHECK (value.loopRange.value_or (BarRange {}).startBar == 2);
    CHECK (value.loopRange.value_or (BarRange {}).endBar == 8);
}

TEST_CASE ("parseSetSongArgs accepts an empty song", "[bridge][song]")
{
    const auto result = parse (song (varList ({})));

    REQUIRE (result.song.has_value());
    CHECK (result.song.value_or (SongDescription {}).clips.empty());
    CHECK_FALSE (result.song.value_or (SongDescription {}).loopRange.has_value());
}

TEST_CASE ("parseSetSongArgs rejects malformed songs", "[bridge][song]")
{
    CHECK (rejects ("not an object"));
    CHECK (rejects (object ({ { "clips", varList ({}) } }))); // fields missing
    CHECK (rejects (song ("not a list")));
    CHECK (rejects (song (varList ({ "not a clip" }))));
    CHECK (rejects (song (varList ({ clip (-1, 1) }))));
    CHECK (rejects (song (varList ({ clip (0.5, 1) }))));
    CHECK (rejects (song (varList ({ clip (0, 0) }))));
    CHECK (rejects (song (varList ({ clip (0, static_cast<juce::int64> (maxClipBars + 1)) }))));
    CHECK (rejects (song (varList ({ clip (static_cast<juce::int64> (maxSongBars), 1) }))));
    CHECK (rejects (song (varList ({ clip (0, 1, "not a pattern") }))));
    CHECK (rejects (song (varList ({ clip (0, 1, juce::var(), 1) }))));
    CHECK (rejects (song (varList ({ clip (0, 1) }), "not a list")));
    CHECK (rejects (song (varList ({ clip (0, 1) }), varList ({ object ({ { "bar", 0 } }) }))));
    CHECK (rejects (song (varList ({ clip (0, 1) }), varList ({ object ({ { "bar", 0 }, { "bpm", "fast" } }) }))));
    CHECK (rejects (song (varList ({ clip (0, 1) }), varList ({ object ({ { "bar", 0 }, { "bpm", 120 } }) }), "not a range")));
    CHECK (rejects (song (varList ({ clip (0, 1) }), varList ({ object ({ { "bar", 0 }, { "bpm", 120 } }) }), object ({ { "startBar", 0 } }))));

    auto withBadPattern = clip (0, 1);
    withBadPattern.getDynamicObject()->setProperty ("groove", object ({ { "name", "x" } }));
    CHECK (rejects (song (varList ({ withBadPattern }))));
}

TEST_CASE ("parseSetSongArgs names the clip whose pattern is invalid", "[bridge][song]")
{
    auto bad = clip (3, 1);
    bad.getDynamicObject()->setProperty ("groove", object ({ { "name", "x" }, { "hits", varList ({}) }, { "lengthInTicks", 1 }, { "timeSignature", object ({ { "numerator", 4 }, { "denominator", 4 } }) } }));

    const auto result = parse (song (varList ({ bad })));
    CHECK (result.error == "setSong: the clip at bar 4: the length must be 1 to 64 whole bars");
}

TEST_CASE ("parseSetSongArgs limits the hits sent for all clips", "[bridge][song]")
{
    // Each pattern may hold up to 20 000 hits; the clips together at most 400 000.
    juce::Array<juce::var> manyHits;
    for (int i = 0; std::cmp_less (i, maxGrooveHits); ++i)
        manyHits.add (object ({ { "tick", i % static_cast<int> (barTicks) }, { "note", 36 }, { "velocity", 100 } }));
    const auto full = object ({ { "name", "dense" }, { "hits", manyHits }, { "lengthInTicks", barTicks }, { "timeSignature", object ({ { "numerator", 4 }, { "denominator", 4 } }) } });

    juce::Array<juce::var> clips;
    for (int bar = 0; std::cmp_less_equal (bar, maxSongHits / maxGrooveHits); ++bar)
        clips.add (object ({ { "startBar", bar }, { "lengthBars", 1 }, { "groove", full }, { "fill", juce::var() }, { "crashOnDownbeat", false } }));

    const auto result = parse (song (clips));
    CHECK (result.error == "setSong: the clips hold more than 400000 hits");
}

TEST_CASE ("parsePlaySourceArgs accepts pattern and song", "[bridge][song]")
{
    CHECK (parsePlaySourceArgs (one ("pattern")) == std::optional { PlaySource::pattern });
    CHECK (parsePlaySourceArgs (one ("song")) == std::optional { PlaySource::song });
    CHECK_FALSE (parsePlaySourceArgs (one ("mixer")).has_value());
    CHECK_FALSE (parsePlaySourceArgs (one (1)).has_value());
    CHECK_FALSE (parsePlaySourceArgs ({}).has_value());
}

TEST_CASE ("parseSongPositionArgs accepts a bar of the song", "[bridge][song]")
{
    CHECK (parseSongPositionArgs (one (0)) == std::optional<std::int64_t> { 0 });
    CHECK (parseSongPositionArgs (one (999.0)) == std::optional<std::int64_t> { 999 });
    CHECK_FALSE (parseSongPositionArgs (one (-1)).has_value());
    CHECK_FALSE (parseSongPositionArgs (one (static_cast<juce::int64> (maxSongBars))).has_value());
    CHECK_FALSE (parseSongPositionArgs (one (1.5)).has_value());
    CHECK_FALSE (parseSongPositionArgs (one ("1")).has_value());
}

TEST_CASE ("playheadToVar sends the hits played since the last event", "[bridge][song]")
{
    const auto value = playheadToVar (PlayPosition { .playing = true, .countingIn = false, .bar = 12, .beat = 1, .tick = 50000.0 },
                                      { { .note = 36, .velocity = 100 }, { .note = 42, .velocity = 70 } });

    CHECK (static_cast<int> (value["bar"]) == 12);
    const auto* const sent = value["hits"].getArray();
    REQUIRE (sent != nullptr);
    REQUIRE (sent->size() == 2);
    CHECK (static_cast<int> ((*sent)[1]["note"]) == 42);
    CHECK (static_cast<int> ((*sent)[1]["velocity"]) == 70);

    const auto stopped = playheadToVar (PlayPosition {});
    const auto* const none = stopped["hits"].getArray();
    REQUIRE (none != nullptr);
    CHECK (none->isEmpty());
}

TEST_CASE ("patternToVar sends a groove as setPattern takes it", "[bridge][song]")
{
    Groove groove;
    groove.name = "Gallop verse";
    groove.lengthInTicks = 3360;
    groove.timeSignature = { .numerator = 7, .denominator = 8 };
    groove.hits = { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 480, .note = 38, .velocity = 90 } };

    const auto value = patternToVar (groove);

    CHECK (value["name"].toString() == "Gallop verse");
    CHECK (static_cast<juce::int64> (value["lengthInTicks"]) == 3360);
    CHECK (static_cast<int> (value["timeSignature"]["numerator"]) == 7);
    REQUIRE (value["hits"].getArray() != nullptr);
    CHECK (value["hits"].getArray()->size() == 2);

    // What patternToVar sends, setPattern accepts unchanged.
    const auto parsed = parseSetPatternArgs (juce::Array<juce::var> { value });
    REQUIRE (parsed.groove.has_value());
    const auto copy = parsed.groove.value_or (Groove {});
    REQUIRE (copy.hits.size() == 2);
    CHECK (copy.hits[1].note == 38);
}
