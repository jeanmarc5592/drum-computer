#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/GmDrumMap.h>
#include <dc/engine/sampler/MixerChannels.h>

#include <array>
#include <utility>

using namespace dc;
using Catch::Approx;

TEST_CASE ("mixerChannelForNote puts every GM pad on its kit piece", "[mixer]")
{
    const std::array<std::pair<int, MixerChannel>, 12> expected { {
        { 36, MixerChannel::kick },
        { 38, MixerChannel::snare },
        { 42, MixerChannel::hiHat },
        { 44, MixerChannel::hiHat },
        { 46, MixerChannel::hiHat },
        { 48, MixerChannel::tom1 },
        { 45, MixerChannel::tom2 },
        { 43, MixerChannel::floorTom },
        { 49, MixerChannel::crash1 },
        { 57, MixerChannel::crash2 },
        { 51, MixerChannel::ride },
        { 52, MixerChannel::china },
    } };

    for (const auto& [note, channel] : expected)
    {
        INFO ("note " << note);
        CHECK (mixerChannelForNote (note) == channel);
    }

    for (const auto& pad : gmPads)
        CHECK (! mixerChannelNames[static_cast<std::size_t> (mixerChannelForNote (pad.note))].empty());
}

TEST_CASE ("mixerChannelForNote puts other GM notes on the nearest kit piece", "[mixer]")
{
    CHECK (mixerChannelForNote (35) == MixerChannel::kick);
    CHECK (mixerChannelForNote (37) == MixerChannel::snare);
    CHECK (mixerChannelForNote (40) == MixerChannel::snare);
    CHECK (mixerChannelForNote (41) == MixerChannel::floorTom);
    CHECK (mixerChannelForNote (47) == MixerChannel::tom2);
    CHECK (mixerChannelForNote (50) == MixerChannel::tom1);
    CHECK (mixerChannelForNote (53) == MixerChannel::ride);
    CHECK (mixerChannelForNote (55) == MixerChannel::crash2);
    CHECK (mixerChannelForNote (59) == MixerChannel::ride);
    CHECK (mixerChannelForNote (0) == MixerChannel::kick);
    CHECK (mixerChannelForNote (127) == MixerChannel::crash2);
    CHECK (mixerChannelForNote (60) == MixerChannel::crash2);
}

TEST_CASE ("faderGain covers silence to +6 dB and is exact at 0 dB", "[mixer]")
{
    CHECK (faderGain (0.0f) == 1.0f);
    CHECK (faderGain (minFaderDecibels) == 0.0f);
    CHECK (faderGain (-200.0f) == 0.0f);
    CHECK (faderGain (-6.0206f) == Approx (0.5f));
    CHECK (faderGain (12.0f) == Approx (faderGain (maxFaderDecibels)));
}

TEST_CASE ("resolveChannelGains applies fader, pan, mute and solo", "[mixer]")
{
    MixerSettings settings;

    SECTION ("a neutral mixer is exactly unity")
    {
        for (const auto& gain : resolveChannelGains (settings))
        {
            CHECK (gain.left == 1.0f);
            CHECK (gain.right == 1.0f);
        }
    }

    SECTION ("fader and pan")
    {
        settings.channels[0].gainDecibels = -6.0206f;
        settings.channels[1].pan = 100.0f;
        const auto gains = resolveChannelGains (settings);
        CHECK (gains[0].left == Approx (0.5f));
        CHECK (gains[0].right == Approx (0.5f));
        CHECK (gains[1].left == Approx (0.0f).margin (1e-6));
        CHECK (gains[1].right == 1.0f);
    }

    SECTION ("mute silences a channel")
    {
        settings.channels[2].mute = true;
        const auto gains = resolveChannelGains (settings);
        CHECK (gains[2].left == 0.0f);
        CHECK (gains[3].left == 1.0f);
    }

    SECTION ("solo silences the channels without solo, and mute wins over solo")
    {
        settings.channels[0].solo = true;
        settings.channels[1].solo = true;
        settings.channels[1].mute = true;
        const auto gains = resolveChannelGains (settings);
        CHECK (gains[0].left == 1.0f);
        CHECK (gains[1].left == 0.0f);
        CHECK (gains[5].right == 0.0f);
    }
}
