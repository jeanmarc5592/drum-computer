#include <dc/engine/sequencer/Groove.h>

namespace dc
{
    bool isSupportedTimeSignature (TimeSignature timeSignature) noexcept
    {
        const auto denominator = timeSignature.denominator;
        const bool validDenominator = denominator == 2 || denominator == 4 || denominator == 8 || denominator == 16;
        return validDenominator && timeSignature.numerator >= 1 && timeSignature.numerator <= 16;
    }

    std::int64_t ticksPerBar (TimeSignature timeSignature) noexcept
    {
        return barBeatToTicks ({ .bar = 1, .beat = 0 }, timeSignature);
    }
} // namespace dc
