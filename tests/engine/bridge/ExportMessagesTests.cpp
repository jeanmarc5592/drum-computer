#include <catch2/catch_test_macros.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;

namespace
{
    juce::var range (double start, double end)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("startBar", start);
        object->setProperty ("endBar", end);
        return juce::var { object.get() };
    }

    juce::var audioRequest (const juce::String& source, const juce::var& bars, double repeats, double rate, double bits)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("source", source);
        object->setProperty ("range", bars);
        object->setProperty ("repeats", repeats);
        object->setProperty ("sampleRate", rate);
        object->setProperty ("bitDepth", bits);
        return juce::var { object.get() };
    }

    juce::var midiRequest (const juce::String& source, const juce::var& bars, double repeats, const juce::var& humanize)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("source", source);
        object->setProperty ("range", bars);
        object->setProperty ("repeats", repeats);
        object->setProperty ("humanize", humanize);
        return juce::var { object.get() };
    }
} // namespace

TEST_CASE ("parseExportAudioArgs reads the source, the range and the WAV format", "[bridge][export]")
{
    const auto song = parseExportAudioArgs ({ audioRequest ("song", range (2, 10), 4, 48000, 24) });
    REQUIRE (song.has_value());
    const auto& request = song.value_or (ExportAudioRequest {});
    CHECK (request.source.song);
    REQUIRE (request.source.range.has_value());
    CHECK (request.source.range.value_or (BarRange {}).startBar == 2);
    CHECK (request.source.range.value_or (BarRange {}).endBar == 10);
    CHECK (request.wav.sampleRate == 48000.0);
    CHECK (request.wav.bitDepth == WavBitDepth::int24);

    const auto pattern = parseExportAudioArgs ({ audioRequest ("pattern", juce::var(), 64, 96000, 16) });
    REQUIRE (pattern.has_value());
    CHECK (! pattern.value_or (ExportAudioRequest {}).source.song);
    CHECK (pattern.value_or (ExportAudioRequest {}).source.repeats == 64);
    CHECK (pattern.value_or (ExportAudioRequest {}).wav.bitDepth == WavBitDepth::int16);
    CHECK (parseExportAudioArgs ({ audioRequest ("song", juce::var(), 1, 44100, 32) }).value_or (ExportAudioRequest {}).wav.bitDepth == WavBitDepth::float32);
}

TEST_CASE ("parseExportAudioArgs refuses anything else", "[bridge][export]")
{
    CHECK (! parseExportAudioArgs ({}).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("clip", juce::var(), 4, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", range (5, 5), 4, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", range (-1, 5), 4, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", range (0, 1001), 4, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", range (0.5, 5), 4, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("pattern", juce::var(), 0, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("pattern", juce::var(), 65, 48000, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", juce::var(), 4, 22050, 24) }).has_value());
    CHECK (! parseExportAudioArgs ({ audioRequest ("song", juce::var(), 4, 48000, 8) }).has_value());
    CHECK (! parseExportAudioArgs ({ midiRequest ("song", juce::var(), 4, true) }).has_value());
}

TEST_CASE ("parseExportMidiArgs reads the source and the humanize switch", "[bridge][export]")
{
    const auto request = parseExportMidiArgs ({ midiRequest ("song", range (0, 4), 1, true) });
    REQUIRE (request.has_value());
    CHECK (request.value_or (ExportMidiRequest {}).humanize);
    CHECK (request.value_or (ExportMidiRequest {}).source.range.has_value());

    CHECK (! parseExportMidiArgs ({ midiRequest ("song", juce::var(), 1, "yes") }).has_value());
    CHECK (! parseExportMidiArgs ({ audioRequest ("song", juce::var(), 4, 48000, 24) }).has_value());
}

TEST_CASE ("The export events carry the progress and the result", "[bridge][export]")
{
    CHECK (static_cast<double> (exportProgressToVar (0.5)["fraction"]) == 0.5);
    CHECK (static_cast<double> (exportProgressToVar (1.5)["fraction"]) == 1.0);

    const auto done = exportResultToVar ({ .ok = true, .cancelled = false, .error = {}, .path = "/tmp/song.wav" });
    CHECK (static_cast<bool> (done["ok"]));
    CHECK (! static_cast<bool> (done["cancelled"]));
    CHECK (done["path"] == juce::var ("/tmp/song.wav"));

    const auto failed = exportResultToVar ({ .ok = false, .cancelled = false, .error = "disk full", .path = {} });
    CHECK (! static_cast<bool> (failed["ok"]));
    CHECK (failed["error"] == juce::var ("disk full"));
}
