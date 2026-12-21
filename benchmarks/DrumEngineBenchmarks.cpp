#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>

#include "SyntheticKit.h"

#include <array>

namespace
{
    /** A dense groove: a hit on every 32nd note on all twelve synthetic kit notes. */
    std::unique_ptr<dc::Groove> denseGroove()
    {
        constexpr std::int64_t thirtySecond = dc::ticksPerQuarterNote / 8;
        constexpr std::array notes { 36, 38, 42, 46, 48, 49 };
        auto groove = std::make_unique<dc::Groove>();
        groove->lengthInTicks = 4 * dc::ticksPerQuarterNote;

        for (std::int64_t tick = 0; tick < groove->lengthInTicks; tick += thirtySecond)
            for (const auto note : notes)
                groove->hits.push_back ({ .tick = tick, .note = note, .velocity = 100 });

        return groove;
    }
} // namespace

TEST_CASE ("DrumEngine benchmarks", "[!benchmark]")
{
    for (const auto blockSize : { 64, 256, 1024 })
    {
        dc::DrumEngine engine;
        static_cast<void> (engine.setTempo (200.0));
        engine.prepare (48000.0);
        engine.setKit (dc::testing::makeSyntheticKit());
        engine.setGroove (denseGroove());
        static_cast<void> (engine.play());

        juce::AudioBuffer<float> output (2, blockSize);

        // Warm up until the voice pool is full.
        for (int i = 0; i < 200; ++i)
            engine.process (output, 0, blockSize);

        BENCHMARK ("dense groove with metronome, 64 voices, block size " + std::to_string (blockSize))
        {
            engine.process (output, 0, blockSize);
            return output.getSample (0, 0);
        };
    }
}
