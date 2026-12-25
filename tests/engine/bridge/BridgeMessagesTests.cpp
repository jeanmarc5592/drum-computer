#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;
using Catch::Approx;

namespace
{
    juce::Array<juce::var> args (std::initializer_list<juce::var> values)
    {
        juce::Array<juce::var> result;
        for (const auto& value : values)
            result.add (value);
        return result;
    }

    KitState stateWith (KitStatus status)
    {
        KitState state;
        state.status = status;
        return state;
    }

    std::unique_ptr<Kit> kitWithRanges (std::initializer_list<std::pair<int, int>> ranges)
    {
        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;

        for (const auto& [lokey, hikey] : ranges)
        {
            sfz::RegionDescription region;
            region.sample = "x.wav";
            region.lokey = lokey;
            region.hikey = hikey;
            regions.push_back (region);
            samples.push_back (std::make_shared<SampleData>());
        }

        return std::make_unique<Kit> ("test", std::move (regions), std::move (samples));
    }
} // namespace

TEST_CASE ("parseTriggerPadArgs accepts a note and a velocity in range", "[bridge]")
{
    const auto hit = parseTriggerPadArgs (args ({ 36, 100 }));
    REQUIRE (hit.has_value());
    CHECK (hit.value_or (PadHit {}).note == 36);
    CHECK (hit.value_or (PadHit {}).velocity == 100);

    // JS numbers arrive as doubles
    const auto fromDoubles = parseTriggerPadArgs (args ({ 42.0, 1.0 }));
    REQUIRE (fromDoubles.has_value());
    CHECK (fromDoubles.value_or (PadHit {}).note == 42);

    CHECK (parseTriggerPadArgs (args ({ 0, 1 })).has_value());
    CHECK (parseTriggerPadArgs (args ({ 127, 127 })).has_value());
}

TEST_CASE ("parseTriggerPadArgs rejects everything else", "[bridge]")
{
    CHECK_FALSE (parseTriggerPadArgs (args ({})).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36, 100, 1 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ "36", 100 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36, juce::var() })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36.5, 100 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ -1, 100 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 128, 100 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36, 0 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 36, 128 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ 1.0e12, 100 })).has_value());
    CHECK_FALSE (parseTriggerPadArgs (args ({ std::numeric_limits<double>::quiet_NaN(), 100 })).has_value());
}

TEST_CASE ("toVar writes every field of the kit state", "[bridge]")
{
    const KitState state { .status = KitStatus::ready,
                           .kitName = "Rock Kit",
                           .progress = 1.0f,
                           .availableNotes = { 36, 38 },
                           .warnings = { "kit.sfz:3: unsupported opcode 'cutoff' is ignored" },
                           .error = "",
                           .padSamples = {} };

    const auto value = toVar (state);

    CHECK (value["status"].toString() == "ready");
    CHECK (value["kitName"].toString() == "Rock Kit");
    CHECK (static_cast<double> (value["progress"]) == Approx (1.0));
    REQUIRE (value["availableNotes"].isArray());
    CHECK (value["availableNotes"].size() == 2);
    CHECK (static_cast<int> (value["availableNotes"][1]) == 38);
    REQUIRE (value["warnings"].isArray());
    CHECK (value["warnings"][0].toString().contains ("cutoff"));
    CHECK (value["error"].toString().isEmpty());
}

TEST_CASE ("toVar names each status", "[bridge]")
{
    CHECK (toVar (stateWith (KitStatus::idle))["status"].toString() == "idle");
    CHECK (toVar (stateWith (KitStatus::loading))["status"].toString() == "loading");
    CHECK (toVar (stateWith (KitStatus::error))["status"].toString() == "error");

    const auto idle = toVar ({});
    CHECK (idle["availableNotes"].isArray());
    CHECK (idle["warnings"].isArray());
}

TEST_CASE ("toVar caps the number of warnings sent", "[bridge]")
{
    KitState state;
    for (int i = 0; i < 120; ++i)
        state.warnings.push_back ("warning " + std::to_string (i));

    const auto warnings = toVar (state)["warnings"];

    REQUIRE (warnings.size() == static_cast<int> (maxWarningsSent) + 1);
    CHECK (warnings[0].toString() == "warning 0");
    CHECK (warnings[static_cast<int> (maxWarningsSent)].toString().contains ("70 more"));
}

TEST_CASE ("availableNotes lists every note any region covers", "[bridge]")
{
    const auto kit = kitWithRanges ({ { 38, 38 }, { 36, 36 }, { 42, 44 }, { 36, 37 } });

    CHECK (availableNotes (*kit) == std::vector<int> { 36, 37, 38, 42, 43, 44 });
}
