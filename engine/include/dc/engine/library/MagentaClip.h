#pragma once

#include <dc/engine/sequencer/Groove.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    /** Maps a note of the Magenta Groove MIDI Dataset (recorded on a Roland TD-11) to one of the
        twelve GM pads (docs/PLAN_M4.md). Notes without a pad give nothing. */
    [[nodiscard]] std::optional<int> mapMagentaNote (int note) noexcept;

    /** Which bars of a performance become a clip. */
    struct MagentaClipRange
    {
        std::int64_t firstBar = 0; // zero-based
        std::int64_t bars = 1;
        std::string name;
    };

    struct MagentaClipResult
    {
        std::optional<Groove> groove;
        std::vector<std::string> warnings;
        std::optional<std::string> error; // set when groove is empty
    };

    /** Cuts whole bars out of a performance and maps its notes to the pads. Nothing is quantized.
        A hit up to a 32nd note before a bar line counts as an early hit of the following bar: it
        belongs to the clip that starts there and sounds on its downbeat. */
    [[nodiscard]] MagentaClipResult cutMagentaClip (const Groove& performance, const MagentaClipRange& range);
} // namespace dc
