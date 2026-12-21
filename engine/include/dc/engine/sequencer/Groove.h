#pragma once

#include <dc/engine/MusicalTime.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dc
{
    struct GrooveHit
    {
        std::int64_t tick = 0; // at ticksPerQuarterNote, from the start of the groove
        int note = 0; // 0–127
        int velocity = 0; // 1–127
    };

    /** A drum groove that loops: hits sorted by tick, all before lengthInTicks. Immutable once built. */
    struct Groove
    {
        std::string name;
        std::vector<GrooveHit> hits;
        std::int64_t lengthInTicks = 0; // whole bars of timeSignature
        double bpm = 120.0; // the file's tempo; the user may change the playback tempo
        TimeSignature timeSignature;
    };

    inline constexpr double minBpm = 20.0;
    inline constexpr double maxBpm = 300.0;

    /** Limits for one groove (docs/PLAN_M3.md): the editor and the MIDI reader enforce them. */
    inline constexpr std::size_t maxGrooveHits = 20000;
    inline constexpr std::int64_t maxGrooveBars = 64;

    /** True for numerators 1–16 and denominators 2, 4, 8 or 16. */
    [[nodiscard]] bool isSupportedTimeSignature (TimeSignature timeSignature) noexcept;

    /** Ticks in one bar of the time signature. */
    [[nodiscard]] std::int64_t ticksPerBar (TimeSignature timeSignature) noexcept;
} // namespace dc
