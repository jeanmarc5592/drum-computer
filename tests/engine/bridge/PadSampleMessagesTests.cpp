#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;

namespace
{
    juce::Array<juce::var> args (std::initializer_list<juce::var> values)
    {
        juce::Array<juce::var> result;
        for (const auto& value : values)
            result.add (value);
        return result;
    }
} // namespace

TEST_CASE ("parsePadNoteArgs accepts one note from 0 to 127", "[bridge][padsamples]")
{
    CHECK (parsePadNoteArgs (args ({ 36 })) == 36);
    CHECK (parsePadNoteArgs (args ({ 0 })) == 0);
    CHECK (parsePadNoteArgs (args ({ 127 })) == 127);
}

TEST_CASE ("parsePadNoteArgs rejects everything else", "[bridge][padsamples]")
{
    CHECK_FALSE (parsePadNoteArgs (args ({})).has_value());
    CHECK_FALSE (parsePadNoteArgs (args ({ 36, 38 })).has_value());
    CHECK_FALSE (parsePadNoteArgs (args ({ 128 })).has_value());
    CHECK_FALSE (parsePadNoteArgs (args ({ -1 })).has_value());
    CHECK_FALSE (parsePadNoteArgs (args ({ 36.5 })).has_value());
    CHECK_FALSE (parsePadNoteArgs (args ({ "36" })).has_value());
}

TEST_CASE ("The kit state carries the pad samples with their status", "[bridge][padsamples]")
{
    KitState state;
    state.padSamples = { { .note = 36, .name = "kick", .status = PadSampleStatus::ready, .path = "/samples/kick.wav", .error = "" },
                         { .note = 38, .name = "snare", .status = PadSampleStatus::loading, .path = "/samples/snare.wav", .error = "" },
                         { .note = 42, .name = "hat", .status = PadSampleStatus::missing, .path = "/gone/hat.wav", .error = "" },
                         { .note = 46, .name = "open", .status = PadSampleStatus::error, .path = "/samples/open.wav", .error = "open.wav is longer than 30 seconds" } };

    const auto value = toVar (state)["padSamples"];

    REQUIRE (value.isArray());
    REQUIRE (value.size() == 4);
    CHECK (static_cast<int> (value[0]["note"]) == 36);
    CHECK (value[0]["name"].toString() == "kick");
    CHECK (value[0]["status"].toString() == "ready");
    CHECK (value[0]["path"].toString() == "/samples/kick.wav");
    CHECK (value[0]["error"].toString().isEmpty());
    CHECK (value[1]["status"].toString() == "loading");
    CHECK (value[2]["status"].toString() == "missing");
    CHECK (value[3]["status"].toString() == "error");
    CHECK (value[3]["error"].toString().contains ("30 seconds"));
}

TEST_CASE ("The kit state without pad samples sends an empty list", "[bridge][padsamples]")
{
    const auto value = toVar (KitState {})["padSamples"];

    CHECK (value.isArray());
    CHECK (value.size() == 0);
}
