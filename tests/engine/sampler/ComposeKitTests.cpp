#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/ComposeKit.h>
#include <dc/engine/sampler/Sampler.h>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

using namespace dc;
using dc::sfz::RegionDescription;

namespace
{
    std::shared_ptr<const SampleData> constant (int length, float value)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = 1000.0;
        data->audio.setSize (1, length);

        for (int i = 0; i < length; ++i)
            data->audio.setSample (0, i, value);

        return data;
    }

    RegionDescription regionFor (int lokey, int hikey)
    {
        RegionDescription region;
        region.sample = "kit.wav";
        region.lokey = lokey;
        region.hikey = hikey;
        region.pitchKeycenter = lokey;
        return region;
    }

    RegionDescription regionFor (int key)
    {
        return regionFor (key, key);
    }

    struct KitBuilder
    {
        std::vector<RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;

        KitBuilder& add (RegionDescription region, std::shared_ptr<const SampleData> sample = constant (10, 0.5f))
        {
            regions.push_back (std::move (region));
            samples.push_back (std::move (sample));
            return *this;
        }

        [[nodiscard]] std::unique_ptr<Kit> build() const
        {
            return std::make_unique<Kit> ("rock kit", regions, samples, std::vector<sfz::Diagnostic> { { .location = {}, .message = "a warning" } });
        }
    };

    PadSample padSample (int note, std::shared_ptr<const SampleData> sample = constant (10, 1.0f))
    {
        return { .note = note, .name = "my sample " + std::to_string (note), .sample = std::move (sample) };
    }

    /** The indices of the regions that play the note. */
    std::vector<std::size_t> regionsOn (const Kit& kit, int note)
    {
        std::vector<std::size_t> found;

        for (std::size_t i = 0; i < kit.regions.size(); ++i)
            if (kit.regions[i].lokey <= note && note <= kit.regions[i].hikey)
                found.push_back (i);

        return found;
    }

    std::vector<std::pair<int, int>> keyRanges (const Kit& kit)
    {
        std::vector<std::pair<int, int>> ranges;
        ranges.reserve (kit.regions.size());

        for (const auto& region : kit.regions)
            ranges.emplace_back (region.lokey, region.hikey);

        std::ranges::sort (ranges);
        return ranges;
    }

    const RegionDescription& onlyRegionOn (const Kit& kit, int note)
    {
        const auto found = regionsOn (kit, note);
        REQUIRE (found.size() == 1);
        return kit.regions[found.front()];
    }
} // namespace

TEST_CASE ("composeKit gives no kit without a kit and without pad samples", "[sampler][compose]")
{
    CHECK (composeKit (nullptr, {}) == nullptr);
}

TEST_CASE ("composeKit without pad samples copies the kit and shares its samples", "[sampler][compose]")
{
    auto closed = regionFor (42);
    closed.group = 1;
    const auto kit = KitBuilder().add (regionFor (36)).add (closed).build();

    const auto composed = composeKit (kit.get(), {});

    REQUIRE (composed != nullptr);
    CHECK (composed->name == "rock kit");
    REQUIRE (composed->regions.size() == 2);
    CHECK (composed->regions[1].group == 1);
    CHECK (composed->regionSamples[0] == kit->regionSamples[0]);
    REQUIRE (composed->warnings.size() == 1);
}

TEST_CASE ("composeKit replaces all regions of a pad's note with the pad sample", "[sampler][compose]")
{
    auto soft = regionFor (36);
    soft.hivel = 80;
    auto hard = regionFor (36);
    hard.lovel = 81;
    const auto kit = KitBuilder().add (soft).add (hard).add (regionFor (38)).build();
    const std::vector pads { padSample (36) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    const auto& kick = onlyRegionOn (*composed, 36);
    CHECK (kick.sample == "my sample 36");
    CHECK (kick.lokey == 36);
    CHECK (kick.hikey == 36);
    CHECK (kick.pitchKeycenter == 36);
    CHECK (kick.lovel == 1);
    CHECK (kick.hivel == 127);
    CHECK (kick.ampVeltrack == 100.0f);
    CHECK (kick.volume == 0.0f);
    CHECK_FALSE (kick.offBy.has_value());
    CHECK (composed->regionSamples[regionsOn (*composed, 36).front()] == pads.front().sample);
    CHECK (onlyRegionOn (*composed, 38).sample == "kit.wav");
}

TEST_CASE ("composeKit cuts a region that covers several notes around a pad's note", "[sampler][compose]")
{
    const auto kit = KitBuilder().add (regionFor (60, 70)).build();
    const std::vector pads { padSample (65) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    CHECK (keyRanges (*composed) == std::vector<std::pair<int, int>> { { 60, 64 }, { 65, 65 }, { 66, 70 } });
    CHECK (onlyRegionOn (*composed, 64).pitchKeycenter == 60);
    CHECK (onlyRegionOn (*composed, 66).pitchKeycenter == 60);
}

TEST_CASE ("composeKit builds a kit from pad samples alone", "[sampler][compose]")
{
    const std::vector pads { padSample (36), padSample (38) };

    const auto composed = composeKit (nullptr, pads);

    REQUIRE (composed != nullptr);
    CHECK (composed->name == "Pad samples");
    CHECK (keyRanges (*composed) == std::vector<std::pair<int, int>> { { 36, 36 }, { 38, 38 } });
    CHECK (composed->warnings.empty());
}

TEST_CASE ("composeKit puts a closed hi-hat sample into the kit's hi-hat group", "[sampler][compose]")
{
    auto closed = regionFor (42);
    closed.group = 1;
    auto pedal = regionFor (44);
    pedal.group = 1;
    auto open = regionFor (46);
    open.group = 2;
    open.offBy = 1;
    const auto kit = KitBuilder().add (closed).add (pedal).add (open).build();
    const std::vector pads { padSample (42) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    CHECK (onlyRegionOn (*composed, 42).sample == "my sample 42");
    CHECK (onlyRegionOn (*composed, 42).group == 1);
    CHECK (onlyRegionOn (*composed, 44).group == 1);
    CHECK (onlyRegionOn (*composed, 46).group == 2);
    CHECK (onlyRegionOn (*composed, 46).offBy == 1);
}

TEST_CASE ("composeKit lets closed and pedal hi-hat samples cut off an open hi-hat sample", "[sampler][compose]")
{
    const std::vector pads { padSample (42, constant (100, 0.5f)), padSample (44), padSample (46, constant (100, 1.0f)) };

    const auto composed = composeKit (nullptr, pads);

    REQUIRE (composed != nullptr);
    const auto group = onlyRegionOn (*composed, 42).group;
    CHECK (group != 0);
    CHECK (onlyRegionOn (*composed, 44).group == group);
    CHECK (onlyRegionOn (*composed, 46).offBy == group);
    CHECK (onlyRegionOn (*composed, 46).group != group);

    Sampler sampler;
    sampler.prepare (1000.0);
    sampler.setKit (composed.get());
    juce::AudioBuffer<float> buffer (2, 20);
    sampler.noteOn (46, 127);
    sampler.render (buffer, 0, 2);
    sampler.noteOn (42, 127);
    sampler.render (buffer, 0, 20); // the open hi-hat fades out within 5 ms
    CHECK (sampler.activeVoiceCount() == 1);
}

TEST_CASE ("composeKit gives the hi-hat a group of its own when the kit has none", "[sampler][compose]")
{
    auto crash = regionFor (49);
    crash.group = 3;
    auto crashChoke = regionFor (50);
    crashChoke.offBy = 3;
    const auto kit = KitBuilder().add (regionFor (42)).add (regionFor (46)).add (crash).add (crashChoke).build();
    const std::vector pads { padSample (44) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    const auto group = onlyRegionOn (*composed, 44).group;
    CHECK (group != 0);
    CHECK (group != 3);
    CHECK (onlyRegionOn (*composed, 42).group == group);
    CHECK (onlyRegionOn (*composed, 46).offBy == group);
    CHECK (onlyRegionOn (*composed, 49).group == 3);
    CHECK (onlyRegionOn (*composed, 50).offBy == 3);
}

TEST_CASE ("composeKit splits the hi-hat notes out of a wide region when a hi-hat note has a pad sample", "[sampler][compose]")
{
    auto wide = regionFor (40, 50);
    wide.group = 7;
    const auto kit = KitBuilder().add (wide).build();
    const std::vector pads { padSample (44) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    CHECK (keyRanges (*composed) == std::vector<std::pair<int, int>> { { 40, 41 }, { 42, 42 }, { 43, 43 }, { 44, 44 }, { 45, 45 }, { 46, 46 }, { 47, 50 } });
    const auto group = onlyRegionOn (*composed, 44).group;
    CHECK (onlyRegionOn (*composed, 42).group == group);
    CHECK (onlyRegionOn (*composed, 46).offBy == group);
    CHECK (onlyRegionOn (*composed, 40).group == 7);
    CHECK (onlyRegionOn (*composed, 43).group == 7);
    CHECK_FALSE (onlyRegionOn (*composed, 47).offBy.has_value());
}

TEST_CASE ("composeKit leaves the hi-hat groups alone when no hi-hat note has a pad sample", "[sampler][compose]")
{
    auto wide = regionFor (40, 50);
    wide.group = 7;
    const auto kit = KitBuilder().add (wide).build();
    const std::vector pads { padSample (36) };

    const auto composed = composeKit (kit.get(), pads);

    REQUIRE (composed != nullptr);
    CHECK (keyRanges (*composed) == std::vector<std::pair<int, int>> { { 36, 36 }, { 40, 50 } });
    CHECK (onlyRegionOn (*composed, 46).group == 7);
}
