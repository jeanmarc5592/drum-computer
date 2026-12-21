#pragma once

// C++ mirror of the bridge message types in ui/src/bridge/messages.ts. Keep both in sync.

#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/sequencer/Sequencer.h>

#include <juce_core/juce_core.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dc::bridge
{
    /** Native function names (JS → C++). */
    namespace nativeFunctions
    {
        inline constexpr const char* chooseKit = "chooseKit";
        inline constexpr const char* triggerPad = "triggerPad";
        inline constexpr const char* openAudioSettings = "openAudioSettings";
        inline constexpr const char* chooseGroove = "chooseGroove";
        inline constexpr const char* updateTransport = "updateTransport";
    } // namespace nativeFunctions

    /** Event names (C++ → JS). */
    namespace events
    {
        inline constexpr const char* kitState = "kitState";
        inline constexpr const char* grooveState = "grooveState";
        inline constexpr const char* transportState = "transportState";
        inline constexpr const char* playhead = "playhead";
    } // namespace events

    struct PadHit
    {
        int note = 0;
        int velocity = 0;
    };

    /** Validates the arguments of triggerPad: exactly two whole numbers, note 0–127, velocity 1–127. */
    [[nodiscard]] std::optional<PadHit> parseTriggerPadArgs (const juce::Array<juce::var>& args);

    enum class KitStatus : std::uint8_t
    {
        idle, // no kit loaded yet
        loading, // a kit is being loaded; the previous kit (if any) still plays
        ready, // the kit loaded and plays
        error // the last load failed; the previous kit (if any) still plays
    };

    struct KitState
    {
        KitStatus status = KitStatus::idle;
        std::string kitName; // the kit loaded, being loaded or that failed to load
        float progress = 0.0f; // 0–1 while loading
        std::vector<int> availableNotes; // notes the playing kit has regions for, ascending
        std::vector<std::string> warnings;
        std::string error;
    };

    inline constexpr std::size_t maxWarningsSent = 50;

    /** The event payload: every field is always present. At most maxWarningsSent warnings are sent;
        a last entry says how many were left out. */
    [[nodiscard]] juce::var toVar (const KitState& state);

    /** The notes (0–127) that at least one region of the kit covers, ascending. */
    [[nodiscard]] std::vector<int> availableNotes (const Kit& kit);

    //==============================================================================
    // Groove and transport (M2)

    /** The argument of updateTransport: every field is optional and changes only that setting. */
    struct TransportUpdate
    {
        std::optional<bool> playing; // true starts from the beginning, false stops
        std::optional<double> bpm;
        std::optional<TimeSignature> timeSignature;
        std::optional<bool> loop;
        std::optional<bool> metronome;
        std::optional<bool> countIn;
        std::optional<float> grooveVolume;
        std::optional<float> metronomeVolume;
    };

    struct TransportUpdateResult
    {
        std::optional<TransportUpdate> update;
        std::string error; // names the field that was rejected
    };

    /** Validates the arguments of updateTransport: exactly one object whose fields are all known,
        of the right type and in range (see docs/PLAN_M2.md). */
    [[nodiscard]] TransportUpdateResult parseUpdateTransportArgs (const juce::Array<juce::var>& args);

    enum class GrooveStatus : std::uint8_t
    {
        idle, // no groove loaded yet
        ready, // the groove loaded
        error // the last load failed; the previous groove (if any) stays
    };

    struct GrooveState
    {
        GrooveStatus status = GrooveStatus::idle;
        std::string name; // the groove loaded or that failed to load
        std::int64_t bars = 0; // in the file's time signature
        std::vector<int> notes; // every note the groove plays, ascending
        std::vector<std::string> warnings;
        std::string error;
    };

    struct TransportState
    {
        bool playing = false;
        bool countingIn = false;
        TransportSettings settings;
        bool metronome = true;
        float grooveVolume = 1.0f;
        float metronomeVolume = 1.0f;
    };

    [[nodiscard]] juce::var grooveStateToVar (const GrooveState& state);
    [[nodiscard]] juce::var transportStateToVar (const TransportState& state);
    [[nodiscard]] juce::var playheadToVar (const PlayPosition& position); // the playhead event

    /** Every note the groove plays, once each, ascending. */
    [[nodiscard]] std::vector<int> grooveNotes (const Groove& groove);
} // namespace dc::bridge
