#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>

#include <vector>

using namespace dc;

namespace
{
    constexpr double rate = 48000.0;
    constexpr int quarterSamples = 24000; // at 120 BPM
    constexpr int barSamples = 4 * quarterSamples;
    constexpr int blockSize = 480;

    /** A kit whose note 36 plays a single sample, so every hit shows as one spike. */
    std::unique_ptr<Kit> spikeKit()
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = rate;
        data->audio.setSize (1, 1);
        data->audio.setSample (0, 0, 1.0f);

        sfz::RegionDescription region;
        region.sample = "spike.wav";
        region.lokey = region.hikey = region.pitchKeycenter = 36;
        return std::make_unique<Kit> ("spikes", std::vector { region }, std::vector<std::shared_ptr<const SampleData>> { std::move (data) });
    }

    /** One bar with kicks on the given beats. */
    Groove kicksOn (const std::vector<int>& beats)
    {
        Groove groove;
        groove.name = "kicks";
        groove.lengthInTicks = 4 * ticksPerQuarterNote;
        for (const auto beat : beats)
            groove.hits.push_back ({ .tick = beat * ticksPerQuarterNote, .note = 36, .velocity = 100 + beat });
        return groove;
    }

    /** A song of one-bar clips, one per entry. */
    std::unique_ptr<Arrangement> songOf (const std::vector<std::vector<int>>& bars)
    {
        SongDescription song;
        for (std::size_t bar = 0; bar < bars.size(); ++bar)
            song.clips.push_back ({ .startBar = static_cast<std::int64_t> (bar), .lengthBars = 1, .groove = kicksOn (bars[bar]), .fill = std::nullopt, .crashOnDownbeat = false });

        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        return std::make_unique<Arrangement> (std::move (result.arrangement).value_or (Arrangement {}));
    }

    std::vector<int> renderSpikes (DrumEngine& engine, int numSamples)
    {
        std::vector<int> result;
        juce::AudioBuffer<float> buffer (2, blockSize);

        for (int done = 0; done < numSamples; done += blockSize)
        {
            const auto block = std::min (blockSize, numSamples - done);
            engine.process (buffer, 0, block);

            for (int i = 0; i < block; ++i)
                if (buffer.getSample (0, i) > 0.5f)
                    result.push_back (done + i);
        }

        return result;
    }

    void prepare (DrumEngine& engine)
    {
        engine.prepare (rate);
        engine.setKit (spikeKit());
        engine.setMetronome (false);
        engine.setGroove (std::make_unique<Groove> (kicksOn ({ 0, 1, 2, 3 })));
        engine.setArrangement (songOf ({ { 0 }, { 0, 1 } }));
    }
} // namespace

TEST_CASE ("DrumEngine plays the pattern until the source is the song", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    CHECK (engine.playSource() == PlaySource::pattern);

    REQUIRE (engine.play());
    CHECK (renderSpikes (engine, barSamples) == std::vector<int> { 0, quarterSamples, 2 * quarterSamples, 3 * quarterSamples });
    REQUIRE (engine.stop());
    static_cast<void> (renderSpikes (engine, blockSize));

    engine.setPlaySource (PlaySource::song);
    CHECK (engine.playSource() == PlaySource::song);
    REQUIRE (engine.play());
    CHECK (renderSpikes (engine, 2 * barSamples + 1) == std::vector<int> { 0, barSamples, barSamples + quarterSamples, 2 * barSamples });
}

TEST_CASE ("DrumEngine starts the song at the song start", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    engine.setPlaySource (PlaySource::song);
    engine.setSongStart (1);

    REQUIRE (engine.play());
    CHECK (renderSpikes (engine, 2 * barSamples) == std::vector<int> { 0, quarterSamples, barSamples });
    CHECK (engine.playPosition().bar == 1);
}

TEST_CASE ("DrumEngine continues at the same position when the song changes", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    engine.setPlaySource (PlaySource::song);
    REQUIRE (engine.play());
    static_cast<void> (renderSpikes (engine, barSamples + blockSize));

    engine.setArrangement (songOf ({ { 0 }, { 0, 2, 3 } }));
    const auto spikes = renderSpikes (engine, barSamples);

    // The rest of bar 2 of the new song: beats 3 and 4, then bar 1 again.
    CHECK (spikes == std::vector<int> { 2 * quarterSamples - blockSize, 3 * quarterSamples - blockSize, barSamples - blockSize });
}

TEST_CASE ("DrumEngine reports the hits it played", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    REQUIRE (engine.play());
    static_cast<void> (renderSpikes (engine, 2 * quarterSamples + 1));

    std::vector<PlayedHit> played;
    PlayedHit hit;
    while (engine.popPlayedHit (hit))
        played.push_back (hit);

    REQUIRE (played.size() == 3);
    CHECK (played[0].note == 36);
    CHECK (played[0].velocity == 100);
    CHECK (played[2].velocity == 102);
    CHECK (! engine.popPlayedHit (hit));
}

TEST_CASE ("DrumEngine drops played hits nobody collects instead of blocking", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    REQUIRE (engine.play());
    // Four hits a bar: enough bars to overflow the queue.
    static_cast<void> (renderSpikes (engine, (DrumEngine::playedHitCapacity / 4 + 4) * barSamples));

    int count = 0;
    PlayedHit hit;
    while (engine.popPlayedHit (hit))
        ++count;
    CHECK (count <= DrumEngine::playedHitCapacity);
    CHECK (count >= DrumEngine::playedHitCapacity - 1);
}

TEST_CASE ("DrumEngine frees a replaced song after a block", "[engine][song]")
{
    DrumEngine engine;
    prepare (engine);
    engine.setPlaySource (PlaySource::song);
    REQUIRE (engine.play());
    static_cast<void> (renderSpikes (engine, blockSize));

    engine.setArrangement (songOf ({ { 1 } }));
    engine.releaseUnused();
    CHECK (engine.arrangementsInMemory() == 2); // no block has completed since the change

    static_cast<void> (renderSpikes (engine, blockSize));
    engine.releaseUnused();
    CHECK (engine.arrangementsInMemory() == 1);
    CHECK (engine.currentArrangement() != nullptr);

    engine.setArrangement (nullptr);
    static_cast<void> (renderSpikes (engine, blockSize));
    engine.releaseUnused();
    CHECK (engine.arrangementsInMemory() == 0);
    CHECK (engine.currentArrangement() == nullptr);
}
