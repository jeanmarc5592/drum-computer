#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/DrumEngine.h>
#include <dc/engine/export/OfflineRenderer.h>

#include "Golden.h"
#include "SyntheticKit.h"

#include <atomic>
#include <vector>

using namespace dc;
using Catch::Approx;

namespace
{
    constexpr double rate = 22050.0;
    constexpr std::int64_t eighth = ticksPerQuarterNote / 2;
    constexpr int barSamples = 22050; // one 4/4 bar at 240 BPM

    Groove rockBar()
    {
        Groove groove;
        groove.name = "rock";
        groove.bpm = 240.0;
        groove.lengthInTicks = 8 * eighth;

        for (std::int64_t step = 0; step < 8; ++step)
            groove.hits.push_back ({ .tick = step * eighth, .note = 42, .velocity = step % 2 == 0 ? 100 : 70 });

        groove.hits.push_back ({ .tick = 0, .note = 36, .velocity = 127 });
        groove.hits.push_back ({ .tick = 2 * eighth, .note = 38, .velocity = 110 });
        groove.hits.push_back ({ .tick = 6 * eighth, .note = 38, .velocity = 110 });
        groove.hits.push_back ({ .tick = 7 * eighth, .note = 49, .velocity = 120 });
        std::ranges::stable_sort (groove.hits, {}, &GrooveHit::tick);
        return groove;
    }

    RenderSettings settingsWith (bool limiter)
    {
        RenderSettings settings;
        settings.sampleRate = rate;
        settings.mixer.limiter = limiter;
        settings.mixer.channels[static_cast<std::size_t> (MixerChannel::snare)].gainDecibels = 4.0f;
        settings.mixer.channels[static_cast<std::size_t> (MixerChannel::hiHat)].pan = -50.0f;
        settings.mixer.masterGainDecibels = 3.0f;
        settings.grooveVolume = 0.9f;
        return settings;
    }

    Arrangement arranged (const SongDescription& song)
    {
        auto result = arrangeSong (song);
        REQUIRE (result.arrangement.has_value());
        return result.arrangement.value_or (Arrangement {});
    }

    struct Collected
    {
        std::vector<float> left;
        std::vector<float> right;
        double lastProgress = -1.0;
    };

    RenderSink collectInto (Collected& collected)
    {
        return [&collected] (const juce::AudioBuffer<float>& block, int numSamples)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                collected.left.push_back (block.getSample (0, i));
                collected.right.push_back (block.getSample (1, i));
            }

            return true;
        };
    }

    RenderProgress progressInto (Collected& collected)
    {
        return [&collected] (double fraction)
        {
            CHECK (fraction >= collected.lastProgress);
            collected.lastProgress = fraction;
        };
    }

    /** The same pattern played live: a DrumEngine with the same settings, at another block size. */
    std::vector<float> playLive (const Groove& groove, int repeats, const RenderSettings& settings, int numSamples, int blockSize)
    {
        DrumEngine engine;
        engine.setKit (testing::makeSyntheticKit());
        engine.setMixer (settings.mixer);
        engine.setGroove (std::make_unique<Groove> (repeatGroove (groove, repeats)));
        engine.setMetronome (false);
        engine.setLoop (false);
        REQUIRE (engine.setTempo (240.0));
        REQUIRE (engine.setGrooveVolume (settings.grooveVolume));
        engine.prepare (settings.sampleRate);
        REQUIRE (engine.play());

        const auto latency = engine.outputLatency();
        juce::AudioBuffer<float> output (2, numSamples + latency);
        output.clear();

        for (int start = 0; start < output.getNumSamples(); start += blockSize)
            engine.process (output, start, std::min (blockSize, output.getNumSamples() - start));

        std::vector<float> left;

        for (int i = latency; i < output.getNumSamples(); ++i)
            left.push_back (output.getSample (0, i));

        return left;
    }
} // namespace

TEST_CASE ("OfflineRenderer renders a pattern exactly as the live engine plays it", "[export]")
{
    const auto kit = testing::makeSyntheticKit();
    const auto groove = rockBar();

    for (const auto limiter : { false, true })
    {
        INFO ("limiter " << limiter);
        const auto settings = settingsWith (limiter);
        Collected collected;
        const std::atomic<bool> cancel { false };

        OfflineRenderer renderer (*kit, settings);
        REQUIRE (renderer.renderPattern (groove, 2, 240.0, collectInto (collected), progressInto (collected), cancel) == RenderOutcome::done);

        // Two bars, then the crash and the other samples ring out until silence.
        REQUIRE (collected.left.size() > static_cast<std::size_t> (2 * barSamples));
        CHECK (collected.lastProgress == 1.0);
        CHECK (std::abs (collected.left.back()) < OfflineRenderer::silenceLevel);

        const auto live = playLive (groove, 2, settings, 2 * barSamples, 333);

        for (std::size_t i = 0; i < live.size(); ++i)
        {
            INFO ("sample " << i);
            REQUIRE (collected.left[i] == live[i]);
        }

        // The music starts on the first sample, also with the limiter's delay.
        CHECK (std::abs (collected.left[1]) > 0.0f);
    }
}

TEST_CASE ("OfflineRenderer renders the synthetic pattern like the golden reference", "[export][golden]")
{
    const auto kit = testing::makeSyntheticKit();
    Collected collected;
    const std::atomic<bool> cancel { false };
    OfflineRenderer renderer (*kit, settingsWith (true));
    REQUIRE (renderer.renderPattern (rockBar(), 2, 240.0, collectInto (collected), progressInto (collected), cancel) == RenderOutcome::done);

    juce::AudioBuffer<float> rendered (2, static_cast<int> (collected.left.size()));

    for (int i = 0; i < rendered.getNumSamples(); ++i)
    {
        rendered.setSample (0, i, collected.left[static_cast<std::size_t> (i)]);
        rendered.setSample (1, i, collected.right[static_cast<std::size_t> (i)]);
    }

    const auto result = testing::compareWithGolden ("export_pattern_limited", rendered, rate, 1.0e-4f, 1.0e-5f);

    INFO (result.message);
    CHECK (result.matches);
}

TEST_CASE ("OfflineRenderer renders a range of a song", "[export]")
{
    const auto kit = testing::makeSyntheticKit();
    SongDescription song;
    song.tempoChanges = { { .bar = 0, .bpm = 240.0 } };
    song.clips.push_back ({ .startBar = 0, .lengthBars = 4, .groove = rockBar(), .fill = std::nullopt, .crashOnDownbeat = false });
    const auto arrangement = arranged (song);

    Collected whole;
    Collected range;
    const std::atomic<bool> cancel { false };
    OfflineRenderer renderer (*kit, settingsWith (false));

    REQUIRE (renderer.renderSong (arrangement, std::nullopt, collectInto (whole), progressInto (whole), cancel) == RenderOutcome::done);
    REQUIRE (renderer.renderSong (arrangement, BarRange { .startBar = 1, .endBar = 2 }, collectInto (range), progressInto (range), cancel) == RenderOutcome::done);

    CHECK (whole.left.size() > static_cast<std::size_t> (4 * barSamples));
    CHECK (range.left.size() > static_cast<std::size_t> (barSamples));
    CHECK (range.left.size() < whole.left.size() - static_cast<std::size_t> (2 * barSamples));
    CHECK (range.lastProgress == 1.0);

    // The range starts with bar 2 of the song, which sounds like bar 1 here (the crash of
    // bar 1 rings into bar 2 only in the whole song).
    CHECK (std::abs (range.left[0]) > 0.0f);
}

TEST_CASE ("OfflineRenderer stops when cancelled or when the sink fails", "[export]")
{
    const auto kit = testing::makeSyntheticKit();
    OfflineRenderer renderer (*kit, settingsWith (true));
    const auto groove = rockBar();

    const std::atomic<bool> cancelled { true };
    Collected collected;
    CHECK (renderer.renderPattern (groove, 1, 240.0, collectInto (collected), progressInto (collected), cancelled) == RenderOutcome::cancelled);

    const std::atomic<bool> running { false };
    const RenderSink failing = [] (const juce::AudioBuffer<float>&, int)
    { return false; };
    CHECK (renderer.renderPattern (groove, 1, 240.0, failing, [] (double) {}, running) == RenderOutcome::failed);
}

TEST_CASE ("cutArrangement keeps the hits and changes before the end of a range", "[export]")
{
    SongDescription song;
    song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 2, .bpm = 150.0 } };
    song.clips.push_back ({ .startBar = 0, .lengthBars = 4, .groove = rockBar(), .fill = std::nullopt, .crashOnDownbeat = false });
    const auto cut = cutArrangement (arranged (song), { .startBar = 1, .endBar = 2 });

    CHECK (cut.lengthInBars == 2);
    CHECK (cut.lengthInTicks == 2 * rockBar().lengthInTicks);
    CHECK (std::ranges::all_of (cut.hits, [&cut] (const GrooveHit& hit)
                                { return hit.tick < cut.lengthInTicks; }));
    CHECK (cut.hits.size() == 2 * rockBar().hits.size());
    CHECK (cut.tempoChanges.size() == 1);
    CHECK (cut.loopStartTick == rockBar().lengthInTicks);
}

TEST_CASE ("repeatGroove puts copies of a groove in a row", "[export]")
{
    const auto groove = rockBar();
    const auto repeated = repeatGroove (groove, 3);

    CHECK (repeated.lengthInTicks == 3 * groove.lengthInTicks);
    REQUIRE (repeated.hits.size() == 3 * groove.hits.size());
    CHECK (repeated.hits[groove.hits.size()].tick == groove.hits.front().tick + groove.lengthInTicks);
    CHECK (repeatGroove (groove, 0).lengthInTicks == groove.lengthInTicks);
}

TEST_CASE ("OfflineRenderer keeps playing the kit after the kit itself is gone", "[export]")
{
    auto kit = testing::makeSyntheticKit();
    OfflineRenderer renderer (*kit, settingsWith (false));
    kit.reset();

    Collected collected;
    const std::atomic<bool> cancel { false };
    REQUIRE (renderer.renderPattern (rockBar(), 1, 240.0, collectInto (collected), progressInto (collected), cancel) == RenderOutcome::done);
    CHECK (std::abs (collected.left[0]) > 0.0f);
}
