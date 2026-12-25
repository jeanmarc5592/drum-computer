#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <dc/engine/bridge/BridgeMessages.h>

using namespace dc;
using namespace dc::bridge;
using Catch::Matchers::ContainsSubstring;

TEST_CASE ("parseSetMixerArgs accepts a mixer object and names what is wrong", "[bridge][mixer]")
{
    MixerSettings settings;
    settings.channels[4].gainDecibels = -12.0f;
    settings.channels[4].solo = true;
    settings.limiter = false;

    const auto parsed = parseSetMixerArgs ({ mixerToVar (settings) });
    REQUIRE (parsed.mixer.has_value());
    CHECK (parsed.mixer.value_or (MixerSettings {}).channels[4].gainDecibels == -12.0f);
    CHECK (parsed.mixer.value_or (MixerSettings {}).channels[4].solo);
    CHECK (! parsed.mixer.value_or (MixerSettings {}).limiter);

    CHECK (! parseSetMixerArgs ({}).mixer.has_value());
    CHECK (! parseSetMixerArgs ({ juce::var (3) }).mixer.has_value());

    auto* const bad = new juce::DynamicObject();
    bad->setProperty ("masterGainDb", 40.0);
    const auto refused = parseSetMixerArgs ({ juce::var (bad) });
    CHECK (! refused.mixer.has_value());
    CHECK_THAT (refused.error, ContainsSubstring ("setMixer: mixer.masterGainDb"));
}

TEST_CASE ("metersToVar sends every channel, the master and the limiter gain", "[bridge][mixer]")
{
    MixerMeters meters;
    meters.channels[2] = 0.5f;
    meters.master = 0.75f;
    meters.limiterGain = 0.25f;

    const auto event = metersToVar (meters);
    REQUIRE (event["channels"].isArray());
    CHECK (event["channels"].size() == static_cast<int> (mixerChannelCount));
    CHECK (static_cast<float> (event["channels"][2]) == 0.5f);
    CHECK (static_cast<float> (event["master"]) == 0.75f);
    CHECK (static_cast<float> (event["limiterGain"]) == 0.25f);
}
