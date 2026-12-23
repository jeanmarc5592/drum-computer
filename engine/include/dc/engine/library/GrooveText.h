#pragma once

#include <dc/engine/sequencer/Groove.h>

#include <optional>
#include <string>
#include <string_view>

namespace dc
{
    /** A groove written in the text format of docs/PLAN_M4.md, with its library metadata. */
    struct GrooveText
    {
        Groove groove;
        std::string style;
        std::string part;
    };

    struct GrooveTextResult
    {
        std::optional<GrooveText> groove;
        std::optional<std::string> error; // set when groove is empty, with the line number
    };

    /** Parses a groove definition: a header of "key: value" lines (name, style, part, bpm, time,
        grid, each exactly once), then one row per pad: a pad name (kick, snare, hihat, pedal, open,
        tom1, tom2, floor, crash1, crash2, ride, china) or a MIDI note number, followed by one
        character per grid step: x (100), X (120), o (70), g (40) or . (rest). Spaces and | are
        ignored, so bars can be separated. Lines starting with # are comments. All rows must have
        the same number of steps, and the steps must fill whole bars. */
    [[nodiscard]] GrooveTextResult parseGrooveText (std::string_view text);
} // namespace dc
