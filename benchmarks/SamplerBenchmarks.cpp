#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/Sampler.h>

#include "SyntheticKit.h"

TEST_CASE ("Sampler benchmarks", "[!benchmark]")
{
    const auto kit = dc::testing::makeSyntheticKit();
    dc::Sampler sampler;
    sampler.prepare (48000.0);
    sampler.setKit (kit.get());

    for (const auto blockSize : { 64, 256, 1024 })
    {
        juce::AudioBuffer<float> output (2, blockSize);

        BENCHMARK_ADVANCED ("render 64 voices, block size " + std::to_string (blockSize)) (Catch::Benchmark::Chronometer meter)
        {
            while (sampler.activeVoiceCount() < dc::Sampler::maxPolyphony)
                sampler.noteOn (49, 100); // the 1.5 s stereo crash keeps voices busy

            output.clear();
            meter.measure ([&]
                           { sampler.render (output, 0, blockSize); });
        };
    }
}
