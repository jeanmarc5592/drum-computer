#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>

#include <atomic>
#include <thread>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double sampleRate = 1000.0; // 1 kHz keeps the 5 ms fade at 5 samples

    std::shared_ptr<const SampleData> constant (int length, float value = 1.0f)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = sampleRate;
        data->audio.setSize (1, length);

        for (int i = 0; i < length; ++i)
            data->audio.setSample (0, i, value);

        return data;
    }

    std::unique_ptr<Kit> kitWith (std::shared_ptr<const SampleData> sample, int key = 36)
    {
        sfz::RegionDescription region;
        region.sample = "x.wav";
        region.lokey = region.hikey = region.pitchKeycenter = key;
        return std::make_unique<Kit> ("test", std::vector { region }, std::vector { std::move (sample) });
    }

    juce::AudioBuffer<float> process (DrumEngine& engine, int numSamples)
    {
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();
        engine.process (buffer, 0, numSamples);
        return buffer;
    }

    DrumEngine& prepared (DrumEngine& engine)
    {
        engine.prepare (sampleRate);
        return engine;
    }
} // namespace

TEST_CASE ("DrumEngine plays a triggered note once the kit is handed over", "[engine]")
{
    DrumEngine engine;
    prepared (engine);
    engine.setKit (kitWith (constant (4, 0.5f)));

    REQUIRE (engine.triggerNote (36, 127));
    const auto block = process (engine, 2);

    CHECK (block.getSample (0, 0) == Approx (0.5f));
    CHECK (block.getSample (1, 1) == Approx (0.5f));
}

TEST_CASE ("DrumEngine rejects notes and velocities out of range", "[engine]")
{
    DrumEngine engine;

    CHECK_FALSE (engine.triggerNote (-1, 100));
    CHECK_FALSE (engine.triggerNote (128, 100));
    CHECK_FALSE (engine.triggerNote (36, 0));
    CHECK_FALSE (engine.triggerNote (36, 128));
    CHECK (engine.triggerNote (0, 1));
    CHECK (engine.triggerNote (127, 127));
}

TEST_CASE ("DrumEngine reports a full event queue", "[engine]")
{
    DrumEngine engine;
    int accepted = 0;

    for (int i = 0; i < DrumEngine::eventQueueCapacity + 10; ++i)
        accepted += engine.triggerNote (36, 100) ? 1 : 0;

    CHECK (accepted == DrumEngine::eventQueueCapacity);
}

TEST_CASE ("DrumEngine clears the output range before rendering", "[engine]")
{
    DrumEngine engine;
    prepared (engine);

    juce::AudioBuffer<float> buffer (2, 4);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 4; ++i)
            buffer.setSample (ch, i, 9.0f);

    engine.process (buffer, 1, 2);

    CHECK (buffer.getSample (0, 0) == Approx (9.0f));
    CHECK (buffer.getSample (0, 1) == Approx (0.0f));
    CHECK (buffer.getSample (1, 2) == Approx (0.0f));
    CHECK (buffer.getSample (1, 3) == Approx (9.0f));
}

TEST_CASE ("DrumEngine drops notes while no kit is loaded", "[engine]")
{
    DrumEngine engine;
    prepared (engine);

    REQUIRE (engine.triggerNote (36, 127));
    static_cast<void> (process (engine, 2));

    engine.setKit (kitWith (constant (4)));
    const auto block = process (engine, 2);

    CHECK (block.getSample (0, 0) == Approx (0.0f));
}

TEST_CASE ("DrumEngine frees a replaced kit after its voices faded out", "[engine]")
{
    DrumEngine engine;
    prepared (engine);

    const auto oldSample = constant (100);
    const std::weak_ptr<const SampleData> oldSampleAlive = oldSample;
    engine.setKit (kitWith (oldSample));
    REQUIRE (engine.triggerNote (36, 127));
    static_cast<void> (process (engine, 2));

    engine.setKit (kitWith (constant (100, 0.5f)));
    CHECK (engine.kitsInMemory() == 2);

    engine.releaseUnusedKits();
    CHECK (engine.kitsInMemory() == 2); // the audio thread has not switched yet

    static_cast<void> (process (engine, 2));
    engine.releaseUnusedKits();
    CHECK (engine.kitsInMemory() == 2); // the old voice is still fading

    static_cast<void> (process (engine, 10));
    engine.releaseUnusedKits();
    CHECK (engine.kitsInMemory() == 1);

    // the test's own reference keeps the sample; the kit has let go of it
    CHECK (oldSampleAlive.use_count() == 1);
    CHECK (engine.currentKit() != nullptr);
}

TEST_CASE ("DrumEngine unloads the kit when given none", "[engine]")
{
    DrumEngine engine;
    prepared (engine);
    engine.setKit (kitWith (constant (100)));
    static_cast<void> (process (engine, 1));

    engine.setKit (nullptr);
    CHECK_FALSE (engine.hasKit());
    CHECK (engine.currentKit() == nullptr);

    static_cast<void> (process (engine, 1));
    engine.releaseUnusedKits();
    CHECK (engine.kitsInMemory() == 0);
}

TEST_CASE ("DrumEngine never frees the current kit", "[engine]")
{
    DrumEngine engine;
    prepared (engine);
    engine.setKit (kitWith (constant (100)));

    engine.releaseUnusedKits();
    static_cast<void> (process (engine, 50));
    engine.releaseUnusedKits();

    CHECK (engine.kitsInMemory() == 1);
    CHECK (engine.hasKit());
}

TEST_CASE ("DrumEngine survives kit changes while the audio thread runs", "[engine][threads]")
{
    DrumEngine engine;
    prepared (engine);
    engine.setKit (kitWith (constant (50)));

    std::atomic<bool> running { true };
    std::thread audioThread ([&engine, &running]
                             {
        juce::AudioBuffer<float> buffer (2, 16);

        while (running.load())
            engine.process (buffer, 0, 16); });

    for (int i = 0; i < 200; ++i)
    {
        engine.setKit (i % 10 == 9 ? nullptr : kitWith (constant (50, 0.1f * static_cast<float> (i % 7))));
        static_cast<void> (engine.triggerNote (36, 100));
        engine.releaseUnusedKits();
        std::this_thread::yield();
    }

    running.store (false);
    audioThread.join();

    engine.releaseUnusedKits();
    CHECK (engine.kitsInMemory() <= 200);
}
