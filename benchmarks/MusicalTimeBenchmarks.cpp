#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/MusicalTime.h>

TEST_CASE ("MusicalTime benchmarks", "[!benchmark]")
{
    BENCHMARK ("ticksToSamples")
    {
        return dc::ticksToSamples (dc::barBeatToTicks ({ .bar = 123, .beat = 2 }, { .numerator = 4, .denominator = 4 }), 137.0, 48000.0);
    };
}
