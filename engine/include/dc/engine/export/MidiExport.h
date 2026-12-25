#pragma once

#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/song/Arrangement.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    /** Humanize for the MIDI export: 0 writes the hits as programmed. */
    struct MidiHumanize
    {
        double timing = 0.0; // 0–1, as the transport's humanize
        double velocity = 0.0;
    };

    /** Writes a song, or the part of it a range covers, as a standard MIDI file of type 1
        (docs/PLAN_M6.md, "Export"): a tempo track with every tempo and time signature change, and
        a drum track on channel 10 with the hits, all at ticksPerQuarterNote and starting at the
        range's start. With humanize the hits move and change their velocity exactly as they play
        (see humanizeDeviation); hits moved before the start are written at the start, hits moved
        past the end are left out, as playback drops them. */
    [[nodiscard]] std::vector<std::byte> writeMidiSong (const Arrangement& arrangement,
                                                        std::optional<BarRange> range,
                                                        MidiHumanize humanize,
                                                        const std::string& name);

    /** A pattern repeated `repeats` times at `bpm`, as a song of one time signature and tempo, so
        it can be exported like a song. */
    [[nodiscard]] Arrangement patternArrangement (const Groove& groove, int repeats, double bpm);
} // namespace dc
