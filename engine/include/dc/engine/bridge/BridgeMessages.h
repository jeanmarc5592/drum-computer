#pragma once

// C++ mirror of the bridge message types in ui/src/bridge/messages.ts. Keep both in sync.

#include <dc/engine/sampler/Kit.h>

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
    } // namespace nativeFunctions

    /** Event names (C++ → JS). */
    namespace events
    {
        inline constexpr const char* kitState = "kitState";
    }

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
} // namespace dc::bridge
