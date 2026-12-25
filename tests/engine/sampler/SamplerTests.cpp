#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/Sampler.h>

#include <memory>
#include <tuple>
#include <vector>

using namespace dc;
using Catch::Approx;
using dc::sfz::RegionDescription;

namespace
{
    constexpr double outputRate = 1000.0; // 1 kHz keeps the 5 ms fade at 5 samples

    std::shared_ptr<const SampleData> sampleOf (std::vector<float> frames, double sampleRate = outputRate)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = sampleRate;
        data->audio.setSize (1, static_cast<int> (frames.size()));

        for (std::size_t i = 0; i < frames.size(); ++i)
            data->audio.setSample (0, static_cast<int> (i), frames[i]);

        return data;
    }

    std::shared_ptr<const SampleData> constant (int length, float value = 1.0f)
    {
        return sampleOf (std::vector<float> (static_cast<std::size_t> (length), value));
    }

    RegionDescription regionFor (int key)
    {
        RegionDescription region;
        region.sample = "x.wav";
        region.lokey = region.hikey = region.pitchKeycenter = key;
        return region;
    }

    struct KitBuilder
    {
        std::vector<RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;

        KitBuilder& add (RegionDescription region, std::shared_ptr<const SampleData> sample)
        {
            regions.push_back (std::move (region));
            samples.push_back (std::move (sample));
            return *this;
        }

        [[nodiscard]] std::unique_ptr<Kit> build() const
        {
            return std::make_unique<Kit> ("test", regions, samples);
        }
    };

    juce::AudioBuffer<float> renderBlock (Sampler& sampler, int numSamples)
    {
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();
        sampler.render (buffer, 0, numSamples);
        return buffer;
    }

    std::vector<float> channel (const juce::AudioBuffer<float>& buffer, int ch)
    {
        std::vector<float> out;
        out.reserve (static_cast<std::size_t> (buffer.getNumSamples()));

        for (int i = 0; i < buffer.getNumSamples(); ++i)
            out.push_back (buffer.getSample (ch, i));

        return out;
    }

    void checkApprox (const std::vector<float>& actual, const std::vector<float>& expected)
    {
        REQUIRE (actual.size() == expected.size());

        for (std::size_t i = 0; i < actual.size(); ++i)
        {
            INFO ("sample " << i);
            CHECK (actual[i] == Approx (expected[i]).margin (1e-5));
        }
    }

    Sampler preparedSampler()
    {
        Sampler sampler;
        sampler.prepare (outputRate);
        sampler.setRandomSeed (1);
        return sampler;
    }
} // namespace

TEST_CASE ("Sampler without a kit stays silent", "[sampler][sampler-core]")
{
    auto sampler = preparedSampler();

    sampler.noteOn (36, 127);

    CHECK (sampler.activeVoiceCount() == 0);
    checkApprox (channel (renderBlock (sampler, 2), 0), { 0, 0 });
}

TEST_CASE ("Sampler plays the region of a note at full velocity unchanged", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), sampleOf ({ 0.1f, 0.2f, 0.3f })).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 127);
    const auto block = renderBlock (sampler, 4);

    checkApprox (channel (block, 0), { 0.1f, 0.2f, 0.3f, 0 });
    checkApprox (channel (block, 1), { 0.1f, 0.2f, 0.3f, 0 });
}

TEST_CASE ("Sampler applies velocity, volume and pan", "[sampler][sampler-core]")
{
    auto quiet = regionFor (38);
    quiet.volume = -6.0206f;
    auto panned = regionFor (40);
    panned.pan = 100.0f;

    const auto kit = KitBuilder().add (regionFor (36), constant (1)).add (quiet, constant (1)).add (panned, constant (1)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 64);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx ((64.0f / 127.0f) * (64.0f / 127.0f)));

    sampler.noteOn (38, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.5f));

    sampler.noteOn (40, 127);
    const auto block = renderBlock (sampler, 1);
    CHECK (block.getSample (0, 0) == Approx (0.0f).margin (1e-6));
    CHECK (block.getSample (1, 0) == Approx (std::sqrt (2.0f)));
}

TEST_CASE ("Sampler applies the amplitude of a region", "[sampler][sampler-core]")
{
    auto quarter = regionFor (36);
    quarter.amplitude = 25.0f;
    auto silent = regionFor (38);
    silent.amplitude = 0.0f;

    const auto kit = KitBuilder().add (quarter, constant (1)).add (silent, constant (1)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.25f));

    sampler.noteOn (38, 127);
    const auto block = renderBlock (sampler, 1);
    CHECK (block.getSample (0, 0) == 0.0f);
    CHECK (block.getSample (1, 0) == 0.0f);
}

TEST_CASE ("Sampler ignores notes without a region", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (4)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (37, 127);

    CHECK (sampler.activeVoiceCount() == 0);
}

TEST_CASE ("Sampler plays all layers of a note together", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (38), constant (2, 0.25f)).add (regionFor (38), constant (2, 0.5f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (38, 127);

    CHECK (sampler.activeVoiceCount() == 2);
    checkApprox (channel (renderBlock (sampler, 2), 0), { 0.75f, 0.75f });
}

TEST_CASE ("Sampler converts the sample rate of a sample", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), sampleOf ({ 0, 1, 2, 3 }, 2 * outputRate)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 127);

    checkApprox (channel (renderBlock (sampler, 3), 0), { 0, 2, 0 });
}

TEST_CASE ("Sampler cycles round-robin regions", "[sampler][sampler-core]")
{
    auto first = regionFor (38);
    first.seqLength = 2;
    auto second = first;
    second.seqPosition = 2;

    const auto kit = KitBuilder().add (first, constant (1, 0.25f)).add (second, constant (1, 0.5f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (38, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.25f));
    sampler.noteOn (38, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.5f));
    sampler.noteOn (38, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.25f));
}

TEST_CASE ("Sampler chokes voices whose off_by matches the new note's group", "[sampler][sampler-core]")
{
    auto closedHat = regionFor (42);
    closedHat.group = 1;
    auto openHat = regionFor (46);
    openHat.group = 2;
    openHat.offBy = 1;

    const auto kit = KitBuilder().add (closedHat, constant (100, 0.5f)).add (openHat, constant (100, 1.0f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (46, 127);
    checkApprox (channel (renderBlock (sampler, 2), 0), { 1, 1 });

    sampler.noteOn (42, 127);
    // open hat fades over 5 samples, closed hat plays at 0.5
    checkApprox (channel (renderBlock (sampler, 6), 0), { 1.3f, 1.1f, 0.9f, 0.7f, 0.5f, 0.5f });
    CHECK (sampler.activeVoiceCount() == 1);
}

TEST_CASE ("Sampler chokes with a region whose sample is empty", "[sampler][sampler-core]")
{
    auto pedal = regionFor (44);
    pedal.group = 1;
    auto openHat = regionFor (46);
    openHat.group = 2;
    openHat.offBy = 1;

    const auto kit = KitBuilder().add (pedal, std::make_shared<const SampleData>()).add (openHat, constant (100, 1.0f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (46, 127);
    static_cast<void> (renderBlock (sampler, 2));

    sampler.noteOn (44, 127);
    checkApprox (channel (renderBlock (sampler, 6), 0), { 0.8f, 0.6f, 0.4f, 0.2f, 0.0f, 0.0f });
    CHECK (sampler.activeVoiceCount() == 0);
}

TEST_CASE ("Sampler uses the region release for off_mode=normal", "[sampler][sampler-core]")
{
    auto closedHat = regionFor (42);
    closedHat.group = 1;
    auto openHat = regionFor (46);
    openHat.offBy = 1;
    openHat.offMode = sfz::OffMode::normal;
    openHat.ampegRelease = 0.010f;

    const auto kit = KitBuilder().add (closedHat, constant (100, 0.0f)).add (openHat, constant (100, 1.0f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (46, 127);
    sampler.noteOn (42, 127);

    checkApprox (channel (renderBlock (sampler, 3), 0), { 0.9f, 0.8f, 0.7f });
}

TEST_CASE ("Sampler does not choke without off_by", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (100)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 127);
    sampler.noteOn (36, 127);

    CHECK (sampler.activeVoiceCount() == 2);
}

TEST_CASE ("Sampler steals the oldest voice beyond the polyphony limit", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (1000)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    for (int i = 0; i < Sampler::maxPolyphony; ++i)
        sampler.noteOn (36, 127);

    CHECK (sampler.activeVoiceCount() == Sampler::maxPolyphony);

    sampler.noteOn (36, 127);
    CHECK (sampler.activeVoiceCount() == Sampler::maxPolyphony + 1); // the stolen voice is fading

    static_cast<void> (renderBlock (sampler, 10));
    CHECK (sampler.activeVoiceCount() == Sampler::maxPolyphony);
}

TEST_CASE ("Sampler never uses more voices than its pool", "[sampler][sampler-core]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (1000)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    for (int i = 0; i < 500; ++i)
        sampler.noteOn (36, 127);

    CHECK (sampler.activeVoiceCount() <= Sampler::maxPolyphony + Sampler::fadeHeadroom);
    static_cast<void> (renderBlock (sampler, 10));
    CHECK (sampler.activeVoiceCount() == Sampler::maxPolyphony);
}

TEST_CASE ("Sampler fades out the previous kit on a kit change", "[sampler][sampler-core]")
{
    const auto oldKit = KitBuilder().add (regionFor (36), constant (100)).build();
    const auto newKit = KitBuilder().add (regionFor (36), constant (100, 0.5f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (oldKit.get());
    sampler.noteOn (36, 127);

    sampler.setKit (newKit.get());
    CHECK (sampler.usesKit (oldKit.get()));

    sampler.noteOn (36, 127);
    checkApprox (channel (renderBlock (sampler, 6), 0), { 1.3f, 1.1f, 0.9f, 0.7f, 0.5f, 0.5f });

    CHECK_FALSE (sampler.usesKit (oldKit.get()));
    CHECK (sampler.usesKit (newKit.get()));

    sampler.setKit (nullptr);
    static_cast<void> (renderBlock (sampler, 6));
    CHECK_FALSE (sampler.usesKit (newKit.get()));
}

TEST_CASE ("Sampler restarts round-robin when a kit becomes active", "[sampler][sampler-core]")
{
    auto first = regionFor (38);
    first.seqLength = 2;
    auto second = first;
    second.seqPosition = 2;

    const auto kit = KitBuilder().add (first, constant (1, 0.25f)).add (second, constant (1, 0.5f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());
    sampler.noteOn (38, 127);
    static_cast<void> (renderBlock (sampler, 1));

    sampler.setKit (nullptr);
    sampler.setKit (kit.get());
    sampler.noteOn (38, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.25f));
}

TEST_CASE ("Sampler picks random regions over the whole range", "[sampler][sampler-core]")
{
    auto low = regionFor (42);
    low.hirand = 0.5f;
    auto high = regionFor (42);
    high.lorand = 0.5f;

    const auto kit = KitBuilder().add (low, constant (1, 1.0f)).add (high, constant (1, 2.0f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    int lowCount = 0;
    int highCount = 0;

    for (int i = 0; i < 200; ++i)
    {
        sampler.noteOn (42, 127);
        const auto value = renderBlock (sampler, 1).getSample (0, 0);
        REQUIRE (sampler.activeVoiceCount() == 0);
        lowCount += value == Approx (1.0f) ? 1 : 0;
        highCount += value == Approx (2.0f) ? 1 : 0;
    }

    CHECK (lowCount + highCount == 200);
    CHECK (lowCount > 50);
    CHECK (highCount > 50);
}

TEST_CASE ("Sampler reports the oldest kit generation still in use", "[sampler][sampler-core]")
{
    auto oldKit = KitBuilder().add (regionFor (36), constant (100)).build();
    auto newKit = KitBuilder().add (regionFor (36), constant (100)).build();
    oldKit->generation = 1;
    newKit->generation = 2;

    auto sampler = preparedSampler();
    CHECK (sampler.oldestKitGenerationInUse() == noKitInUse);

    sampler.setKit (oldKit.get());
    CHECK (sampler.oldestKitGenerationInUse() == 1);

    sampler.noteOn (36, 127);
    sampler.setKit (newKit.get());
    CHECK (sampler.oldestKitGenerationInUse() == 1); // the old kit's voice is still fading

    static_cast<void> (renderBlock (sampler, 6));
    CHECK (sampler.oldestKitGenerationInUse() == 2);

    sampler.setKit (nullptr);
    CHECK (sampler.oldestKitGenerationInUse() == noKitInUse);
}

TEST_CASE ("Sampler applies the gains of each note's mixer channel after a short ramp", "[sampler][sampler-core][mixer]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (100)).add (regionFor (38), constant (100)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    ChannelGains gains {};
    gains[static_cast<std::size_t> (MixerChannel::kick)] = { .left = 0.5f, .right = 0.25f };
    sampler.setChannelGains (gains);

    sampler.noteOn (36, 127);
    sampler.noteOn (38, 127);
    const auto ramp = renderBlock (sampler, Sampler::gainRampMilliseconds); // 1 sample per ms at 1 kHz
    const auto settled = renderBlock (sampler, 2);

    // Kick and snare play 1.0 each: the snare keeps unity, the kick moves to its new gains.
    CHECK (ramp.getSample (0, 0) < 2.0f);
    CHECK (ramp.getSample (0, 0) > 1.5f);
    CHECK (settled.getSample (0, 0) == Approx (1.5f));
    CHECK (settled.getSample (1, 1) == Approx (1.25f));
}

TEST_CASE ("Sampler reports the peak of each mixer channel after its gain", "[sampler][sampler-core][mixer]")
{
    const auto kit = KitBuilder().add (regionFor (42), sampleOf ({ 0.2f, -0.8f, 0.4f })).add (regionFor (49), constant (3, 0.1f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    ChannelGains gains {};
    gains[static_cast<std::size_t> (MixerChannel::crash1)] = { .left = 0.0f, .right = 0.0f };
    sampler.setChannelGains (gains);
    std::ignore = renderBlock (sampler, Sampler::gainRampMilliseconds);

    sampler.noteOn (42, 127);
    sampler.noteOn (49, 127);
    std::ignore = renderBlock (sampler, 4);

    const auto peaks = sampler.takeChannelPeaks();
    CHECK (peaks[static_cast<std::size_t> (MixerChannel::hiHat)] == Approx (0.8f));
    CHECK (peaks[static_cast<std::size_t> (MixerChannel::crash1)] == 0.0f);
    CHECK (peaks[static_cast<std::size_t> (MixerChannel::kick)] == 0.0f);
    CHECK (sampler.takeChannelPeaks()[static_cast<std::size_t> (MixerChannel::hiHat)] == 0.0f);
}

TEST_CASE ("Sampler renders blocks longer than its channel buffers", "[sampler][sampler-core][mixer]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (2000, 0.5f)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    sampler.noteOn (36, 127);
    const auto block = renderBlock (sampler, 1500);

    CHECK (block.getSample (0, 0) == Approx (0.5f));
    CHECK (block.getSample (1, 1499) == Approx (0.5f));
}

TEST_CASE ("Sampler can set the channel gains without a ramp", "[sampler][sampler-core][mixer]")
{
    const auto kit = KitBuilder().add (regionFor (36), constant (10)).build();
    auto sampler = preparedSampler();
    sampler.setKit (kit.get());

    ChannelGains gains {};
    gains[static_cast<std::size_t> (MixerChannel::kick)] = { .left = 0.5f, .right = 0.5f };
    sampler.setChannelGains (gains, false);

    sampler.noteOn (36, 127);
    CHECK (renderBlock (sampler, 1).getSample (0, 0) == Approx (0.5f));
}
