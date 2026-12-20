#include <catch2/catch_test_macros.hpp>
#include <dc/engine/MusicalTime.h>

using namespace dc;

TEST_CASE ("ticksPerBeat depends on the time signature denominator", "[musical-time]")
{
    CHECK (ticksPerBeat ({ 4, 4 }) == ticksPerQuarterNote);
    CHECK (ticksPerBeat ({ 6, 8 }) == ticksPerQuarterNote / 2);
    CHECK (ticksPerBeat ({ 2, 2 }) == ticksPerQuarterNote * 2);
}

TEST_CASE ("barBeatToTicks converts zero-based bar and beat to ticks", "[musical-time]")
{
    SECTION ("4/4")
    {
        const TimeSignature fourFour { .numerator = 4, .denominator = 4 };
        CHECK (barBeatToTicks ({ 0, 0 }, fourFour) == 0);
        CHECK (barBeatToTicks ({ 0, 1 }, fourFour) == 960);
        CHECK (barBeatToTicks ({ 1, 0 }, fourFour) == 3840);
        CHECK (barBeatToTicks ({ 2, 3 }, fourFour) == 2 * 3840 + 3 * 960);
    }

    SECTION ("6/8")
    {
        const TimeSignature sixEight { .numerator = 6, .denominator = 8 };
        CHECK (barBeatToTicks ({ 0, 1 }, sixEight) == 480);
        CHECK (barBeatToTicks ({ 1, 0 }, sixEight) == 2880);
    }

    SECTION ("7/8")
    {
        CHECK (barBeatToTicks ({ 1, 0 }, { 7, 8 }) == 3360);
    }
}

TEST_CASE ("ticksToSamples converts ticks to the nearest sample position", "[musical-time]")
{
    SECTION ("tick zero is sample zero")
    {
        CHECK (ticksToSamples (0, 120.0, 48000.0) == 0);
    }

    SECTION ("one quarter note at 120 BPM and 48 kHz is half a second")
    {
        CHECK (ticksToSamples (ticksPerQuarterNote, 120.0, 48000.0) == 24000);
    }

    SECTION ("bar 2 in 4/4 at 120 BPM and 44.1 kHz starts after two seconds")
    {
        CHECK (ticksToSamples (barBeatToTicks ({ 1, 0 }, { 4, 4 }), 120.0, 44100.0) == 88200);
    }

    SECTION ("fractional positions round to the nearest sample")
    {
        // 1 tick at 100 BPM and 44.1 kHz = 44100 * 60 / (100 * 960) = 27.5625 samples
        CHECK (ticksToSamples (1, 100.0, 44100.0) == 28);
        // 7 ticks = 192.9375 samples
        CHECK (ticksToSamples (7, 100.0, 44100.0) == 193);
    }

    SECTION ("long positions do not drift")
    {
        // 1000 bars of 4/4 at 137 BPM and 48 kHz: 4000 beats * 60 / 137 * 48000
        const auto ticks = barBeatToTicks ({ .bar = 1000, .beat = 0 }, { .numerator = 4, .denominator = 4 });
        CHECK (ticksToSamples (ticks, 137.0, 48000.0) == 84087591);
    }
}
