#pragma once

#include <dc/engine/sequencer/Groove.h>

#include <cstddef>
#include <vector>

namespace dc
{
    /** Writes a groove as a standard MIDI file (see docs/PLAN_M3.md, "Saving"): one track on
        channel 10 at ticksPerQuarterNote, the given tempo and the groove's time signature,
        note-offs a 32nd note after each hit (never past the end), and the end of the track at
        the groove's length, so reading the file back gives the same groove. */
    [[nodiscard]] std::vector<std::byte> writeMidiGroove (const Groove& groove, double bpm);
} // namespace dc
