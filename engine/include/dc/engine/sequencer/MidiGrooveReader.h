#pragma once

#include <dc/engine/sequencer/Groove.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace dc
{
    /** Larger files are rejected: drum grooves are a few kilobytes. */
    inline constexpr std::size_t maxMidiFileBytes = std::size_t { 1024 } * 1024;

    struct GrooveReadResult
    {
        std::optional<Groove> groove;
        std::vector<std::string> warnings;
        std::optional<std::string> error; // set when groove is empty
    };

    /** Reads a standard MIDI file into a groove (see docs/PLAN_M2.md, "MIDI import"):
        note-ons only, channel 10 if it has notes (otherwise all channels), all tracks merged,
        ticks converted to ticksPerQuarterNote, length rounded up to whole bars, the first tempo and
        time signature as the groove's own. */
    [[nodiscard]] GrooveReadResult readMidiGroove (std::span<const std::byte> fileContent, const std::string& name);
} // namespace dc
