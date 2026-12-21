#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;
using Catch::Approx;

namespace
{
    constexpr std::int64_t bar = 4 * ticksPerQuarterNote;

    juce::var object (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
    {
        const juce::DynamicObject::Ptr result { new juce::DynamicObject() };
        for (const auto& [name, value] : properties)
            result->setProperty (name, value);
        return juce::var { result.get() };
    }

    juce::var hit (juce::var tick, juce::var note, juce::var velocity)
    {
        return object ({ { "tick", std::move (tick) }, { "note", std::move (note) }, { "velocity", std::move (velocity) } });
    }

    juce::var hits (std::initializer_list<juce::var> values)
    {
        juce::Array<juce::var> result;
        for (const auto& value : values)
            result.add (value);
        return result;
    }

    juce::var pattern (juce::var hitList, juce::var length = static_cast<juce::int64> (2 * bar), juce::var timeSignature = object ({ { "numerator", 4 }, { "denominator", 4 } }), juce::var name = "Untitled")
    {
        return object ({ { "name", std::move (name) }, { "hits", std::move (hitList) }, { "lengthInTicks", std::move (length) }, { "timeSignature", std::move (timeSignature) } });
    }

    PatternParseResult parse (const juce::var& argument)
    {
        juce::Array<juce::var> args;
        args.add (argument);
        return parseSetPatternArgs (args);
    }

    bool rejects (const juce::var& argument)
    {
        const auto result = parse (argument);
        return ! result.groove.has_value() && ! result.error.empty();
    }
} // namespace

TEST_CASE ("parseSetPatternArgs builds a groove sorted by tick", "[bridge][pattern]")
{
    const auto result = parse (pattern (hits ({ hit (960, 38, 110), hit (0, 36, 127), hit (0.0, 42, 80.0) })));

    REQUIRE (result.groove.has_value());
    const auto groove = result.groove.value_or (Groove {});
    CHECK (groove.name == "Untitled");
    CHECK (groove.lengthInTicks == 2 * bar);
    CHECK (groove.timeSignature.numerator == 4);
    REQUIRE (groove.hits.size() == 3);
    CHECK (groove.hits[0].note == 36); // stable: same tick keeps the order sent
    CHECK (groove.hits[1].note == 42);
    CHECK (groove.hits[2].tick == 960);
    CHECK (groove.hits[2].velocity == 110);
}

TEST_CASE ("parseSetPatternArgs accepts an empty pattern", "[bridge][pattern]")
{
    const auto result = parse (pattern (hits ({})));
    REQUIRE (result.groove.has_value());
    CHECK (result.groove.value_or (Groove {}).hits.empty());
}

TEST_CASE ("parseSetPatternArgs rejects invalid hits", "[bridge][pattern]")
{
    CHECK (rejects (pattern (hits ({ hit (-1, 36, 100) }))));
    CHECK (rejects (pattern (hits ({ hit (static_cast<juce::int64> (2 * bar), 36, 100) })))); // at the end
    CHECK (rejects (pattern (hits ({ hit (10.5, 36, 100) }))));
    CHECK (rejects (pattern (hits ({ hit (0, 128, 100) }))));
    CHECK (rejects (pattern (hits ({ hit (0, 36, 0) }))));
    CHECK (rejects (pattern (hits ({ hit (0, 36, 128) }))));
    CHECK (rejects (pattern (hits ({ hit (0, "36", 100) }))));
    CHECK (rejects (pattern (hits ({ juce::var (36) }))));
    CHECK (rejects (pattern (juce::var ("none"))));
}

TEST_CASE ("parseSetPatternArgs rejects invalid lengths, time signatures and names", "[bridge][pattern]")
{
    CHECK (rejects (pattern (hits ({}), 0)));
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> (bar + 1)))); // not whole bars
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> ((maxGrooveBars + 1) * bar))));
    CHECK_FALSE (rejects (pattern (hits ({}), static_cast<juce::int64> (maxGrooveBars * bar))));
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> (bar), object ({ { "numerator", 5 }, { "denominator", 3 } }))));
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> (bar), juce::var (4))));
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> (bar), object ({ { "numerator", 4 }, { "denominator", 4 } }), juce::var (3))));
    CHECK (rejects (pattern (hits ({}), static_cast<juce::int64> (bar), object ({ { "numerator", 4 }, { "denominator", 4 } }), juce::String::repeatedString ("x", 201))));
}

TEST_CASE ("parseSetPatternArgs rejects too many hits and malformed arguments", "[bridge][pattern]")
{
    juce::Array<juce::var> many;
    many.ensureStorageAllocated (static_cast<int> (maxGrooveHits) + 1);
    for (std::size_t i = 0; i <= maxGrooveHits; ++i)
        many.add (hit (0, 36, 100));

    CHECK (rejects (pattern (many)));
    CHECK (rejects (juce::var (1)));
    CHECK (rejects (object ({ { "hits", hits ({}) } })));
    CHECK_FALSE (parseSetPatternArgs ({}).groove.has_value());
}

TEST_CASE ("GrooveState sends the hits, length, time signature and edited flag", "[bridge][pattern]")
{
    GrooveState state;
    state.status = GrooveStatus::ready;
    state.hits = { { .tick = 0, .note = 36, .velocity = 127 }, { .tick = 480, .note = 42, .velocity = 70 } };
    state.lengthInTicks = bar;
    state.timeSignature = { .numerator = 7, .denominator = 8 };
    state.edited = true;

    const auto value = grooveStateToVar (state);

    REQUIRE (value["hits"].isArray());
    REQUIRE (value["hits"].size() == 2);
    CHECK (static_cast<int> (value["hits"][1]["tick"]) == 480);
    CHECK (static_cast<int> (value["hits"][1]["note"]) == 42);
    CHECK (static_cast<int> (value["hits"][1]["velocity"]) == 70);
    CHECK (static_cast<juce::int64> (value["lengthInTicks"]) == bar);
    CHECK (static_cast<int> (value["timeSignature"]["numerator"]) == 7);
    CHECK (static_cast<int> (value["timeSignature"]["denominator"]) == 8);
    CHECK (static_cast<bool> (value["edited"]));
}

TEST_CASE ("updateTransport accepts the humanize amounts", "[bridge][pattern]")
{
    juce::Array<juce::var> args;
    args.add (object ({ { "humanizeTiming", 0.5 }, { "humanizeVelocity", 1 } }));
    const auto result = parseUpdateTransportArgs (args);

    REQUIRE (result.update.has_value());
    const auto update = result.update.value_or (TransportUpdate {});
    CHECK (update.humanizeTiming.value_or (0.0f) == Approx (0.5f));
    CHECK (update.humanizeVelocity.value_or (0.0f) == Approx (1.0f));

    juce::Array<juce::var> invalid;
    invalid.add (object ({ { "humanizeTiming", 1.5 } }));
    CHECK_FALSE (parseUpdateTransportArgs (invalid).update.has_value());
}

TEST_CASE ("TransportState and the playhead carry the new fields", "[bridge][pattern]")
{
    TransportState state;
    state.humanizeTiming = 0.25f;
    state.humanizeVelocity = 0.75f;
    const auto transport = transportStateToVar (state);
    CHECK (static_cast<double> (transport["humanizeTiming"]) == Approx (0.25));
    CHECK (static_cast<double> (transport["humanizeVelocity"]) == Approx (0.75));

    PlayPosition position;
    position.playing = true;
    position.tick = 1234.5;
    CHECK (static_cast<double> (playheadToVar (position)["tick"]) == Approx (1234.5));
}
