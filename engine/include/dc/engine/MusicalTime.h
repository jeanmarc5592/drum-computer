#pragma once

#include <cstdint>

namespace dc
{
    /** Resolution of musical positions: ticks per quarter note (PPQ). */
    inline constexpr std::int64_t ticksPerQuarterNote = 960;

    struct TimeSignature
    {
        int numerator = 4;
        int denominator = 4;

        bool operator== (const TimeSignature&) const = default;
    };

    /** A musical position. Both fields are zero-based: { 0, 0 } is the first beat of the first bar. */
    struct BarBeat
    {
        std::int64_t bar = 0;
        std::int64_t beat = 0;
    };

    /** Number of ticks in one beat; the beat unit is given by the denominator. */
    [[nodiscard]] std::int64_t ticksPerBeat (TimeSignature timeSignature) noexcept;

    /** Converts a bar/beat position to ticks from the start of the song. */
    [[nodiscard]] std::int64_t barBeatToTicks (BarBeat position, TimeSignature timeSignature) noexcept;

    /** Converts ticks to a sample position at a constant tempo, rounded to the nearest sample. */
    [[nodiscard]] std::int64_t ticksToSamples (std::int64_t ticks, double bpm, double sampleRate) noexcept;
} // namespace dc
