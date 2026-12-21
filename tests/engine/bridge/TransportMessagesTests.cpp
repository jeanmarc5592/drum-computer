#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;
using Catch::Approx;

namespace
{
    juce::var object (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
    {
        const juce::DynamicObject::Ptr result { new juce::DynamicObject() };
        for (const auto& [name, value] : properties)
            result->setProperty (name, value);
        return juce::var { result.get() };
    }

    TransportUpdateResult parse (const juce::var& argument)
    {
        juce::Array<juce::var> args;
        args.add (argument);
        return parseUpdateTransportArgs (args);
    }

    bool rejects (const juce::var& argument)
    {
        const auto result = parse (argument);
        return ! result.update.has_value() && ! result.error.empty();
    }
} // namespace

TEST_CASE ("parseUpdateTransportArgs reads every field", "[bridge][transport]")
{
    const auto result = parse (object ({ { "playing", true },
                                         { "bpm", 97.5 },
                                         { "timeSignature", object ({ { "numerator", 7 }, { "denominator", 8.0 } }) },
                                         { "loop", false },
                                         { "metronome", true },
                                         { "countIn", true },
                                         { "grooveVolume", 0.25 },
                                         { "metronomeVolume", 1 } }));

    REQUIRE (result.update.has_value());
    const auto update = result.update.value_or (TransportUpdate {});
    CHECK (update.playing == std::optional { true });
    CHECK (update.bpm.value_or (0.0) == Approx (97.5));
    REQUIRE (update.timeSignature.has_value());
    CHECK (update.timeSignature.value_or (TimeSignature {}).numerator == 7);
    CHECK (update.timeSignature.value_or (TimeSignature {}).denominator == 8);
    CHECK (update.loop == std::optional { false });
    CHECK (update.metronome == std::optional { true });
    CHECK (update.countIn == std::optional { true });
    CHECK (update.grooveVolume.value_or (0.0f) == Approx (0.25f));
    CHECK (update.metronomeVolume.value_or (0.0f) == Approx (1.0f));
}

TEST_CASE ("parseUpdateTransportArgs leaves missing fields empty", "[bridge][transport]")
{
    const auto result = parse (object ({ { "bpm", 120 } }));

    REQUIRE (result.update.has_value());
    const auto update = result.update.value_or (TransportUpdate {});
    CHECK (update.bpm.has_value());
    CHECK_FALSE (update.playing.has_value());
    CHECK_FALSE (update.timeSignature.has_value());
    CHECK_FALSE (update.grooveVolume.has_value());

    CHECK (parse (object ({})).update.has_value());
}

TEST_CASE ("parseUpdateTransportArgs rejects values out of range", "[bridge][transport]")
{
    CHECK (rejects (object ({ { "bpm", 19.99 } })));
    CHECK (rejects (object ({ { "bpm", 300.5 } })));
    CHECK (rejects (object ({ { "timeSignature", object ({ { "numerator", 0 }, { "denominator", 4 } }) } })));
    CHECK (rejects (object ({ { "timeSignature", object ({ { "numerator", 17 }, { "denominator", 4 } }) } })));
    CHECK (rejects (object ({ { "timeSignature", object ({ { "numerator", 4 }, { "denominator", 3 } }) } })));
    CHECK (rejects (object ({ { "timeSignature", object ({ { "numerator", 4.5 }, { "denominator", 4 } }) } })));
    CHECK (rejects (object ({ { "grooveVolume", -0.01 } })));
    CHECK (rejects (object ({ { "metronomeVolume", 1.01 } })));
}

TEST_CASE ("parseUpdateTransportArgs rejects wrong types and unknown fields", "[bridge][transport]")
{
    CHECK (rejects (object ({ { "playing", 1 } })));
    CHECK (rejects (object ({ { "bpm", "120" } })));
    CHECK (rejects (object ({ { "loop", "yes" } })));
    CHECK (rejects (object ({ { "timeSignature", 4 } })));
    CHECK (rejects (object ({ { "timeSignature", object ({ { "numerator", 4 } }) } })));
    CHECK (rejects (object ({ { "tempo", 120 } })));
    CHECK (rejects (juce::var { 120 }));
    CHECK (rejects (juce::var()));

    juce::Array<juce::var> twoArgs;
    twoArgs.add (object ({}));
    twoArgs.add (object ({}));
    CHECK_FALSE (parseUpdateTransportArgs (twoArgs).update.has_value());
    CHECK_FALSE (parseUpdateTransportArgs ({}).update.has_value());
}

TEST_CASE ("parseUpdateTransportArgs names the field it rejects", "[bridge][transport]")
{
    CHECK (parse (object ({ { "bpm", 400 } })).error.find ("bpm") != std::string::npos);
    CHECK (parse (object ({ { "tempo", 120 } })).error.find ("tempo") != std::string::npos);
}

TEST_CASE ("grooveNotes lists each note once, ascending", "[bridge][groove]")
{
    Groove groove;
    groove.hits = { { .tick = 0, .note = 42, .velocity = 100 }, { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 480, .note = 42, .velocity = 60 } };

    CHECK (grooveNotes (groove) == std::vector { 36, 42 });
}

TEST_CASE ("GrooveState becomes an object with every field", "[bridge][groove]")
{
    GrooveState state;
    state.status = GrooveStatus::ready;
    state.name = "rock";
    state.bars = 2;
    state.notes = { 36, 38 };
    state.warnings = { "tempo changes are ignored" };

    const auto value = grooveStateToVar (state);

    CHECK (value["status"].toString() == "ready");
    CHECK (value["name"].toString() == "rock");
    CHECK (static_cast<int> (value["bars"]) == 2);
    REQUIRE (value["notes"].isArray());
    CHECK (value["notes"].size() == 2);
    CHECK (value["warnings"].size() == 1);
    CHECK (value["error"].toString().isEmpty());

    CHECK (grooveStateToVar (GrooveState {})["status"].toString() == "idle");

    GrooveState failed;
    failed.status = GrooveStatus::error;
    failed.error = "not a valid MIDI file";
    CHECK (grooveStateToVar (failed)["status"].toString() == "error");
    CHECK (grooveStateToVar (failed)["error"].toString() == "not a valid MIDI file");
}

TEST_CASE ("TransportState becomes an object with every field", "[bridge][transport]")
{
    TransportState state;
    state.playing = true;
    state.countingIn = true;
    state.settings = { .bpm = 132.0, .timeSignature = { .numerator = 6, .denominator = 8 }, .loop = false, .countIn = true };
    state.metronome = false;
    state.grooveVolume = 0.5f;
    state.metronomeVolume = 0.75f;

    const auto value = transportStateToVar (state);

    CHECK (static_cast<bool> (value["playing"]));
    CHECK (static_cast<bool> (value["countingIn"]));
    CHECK (static_cast<double> (value["bpm"]) == Approx (132.0));
    CHECK (static_cast<int> (value["timeSignature"]["numerator"]) == 6);
    CHECK (static_cast<int> (value["timeSignature"]["denominator"]) == 8);
    CHECK_FALSE (static_cast<bool> (value["loop"]));
    CHECK_FALSE (static_cast<bool> (value["metronome"]));
    CHECK (static_cast<bool> (value["countIn"]));
    CHECK (static_cast<double> (value["grooveVolume"]) == Approx (0.5));
    CHECK (static_cast<double> (value["metronomeVolume"]) == Approx (0.75));
}

TEST_CASE ("PlayPosition becomes a playhead object", "[bridge][transport]")
{
    const auto value = playheadToVar (PlayPosition { .playing = true, .countingIn = false, .bar = 3, .beat = 2 });

    CHECK (static_cast<bool> (value["playing"]));
    CHECK_FALSE (static_cast<bool> (value["countingIn"]));
    CHECK (static_cast<int> (value["bar"]) == 3);
    CHECK (static_cast<int> (value["beat"]) == 2);
}
