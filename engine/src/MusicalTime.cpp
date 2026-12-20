#include <dc/engine/MusicalTime.h>

#include <cmath>

namespace dc
{
    std::int64_t ticksPerBeat (TimeSignature timeSignature) noexcept
    {
        return ticksPerQuarterNote * 4 / timeSignature.denominator;
    }

    std::int64_t barBeatToTicks (BarBeat position, TimeSignature timeSignature) noexcept
    {
        const auto beatTicks = ticksPerBeat (timeSignature);
        return (position.bar * timeSignature.numerator + position.beat) * beatTicks;
    }

    std::int64_t ticksToSamples (std::int64_t ticks, double bpm, double sampleRate) noexcept
    {
        const auto samplesPerTick = sampleRate * 60.0 / (bpm * static_cast<double> (ticksPerQuarterNote));
        return std::llround (static_cast<double> (ticks) * samplesPerTick);
    }
} // namespace dc
