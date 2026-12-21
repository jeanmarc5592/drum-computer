#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sampler/SoundMath.h>

#include <cmath>
#include <numbers>

using namespace dc;
using Catch::Approx;
using dc::sfz::RegionDescription;

namespace
{
    RegionDescription withVeltrack (float veltrack)
    {
        RegionDescription region;
        region.ampVeltrack = veltrack;
        return region;
    }

    RegionDescription withCurve (std::vector<sfz::VelocityCurvePoint> points)
    {
        RegionDescription region;
        region.ampVelcurve = std::move (points);
        return region;
    }

    float square (float x)
    {
        return x * x;
    }
} // namespace

TEST_CASE ("velocityGain follows the SFZ default curve", "[sampler][math]")
{
    const RegionDescription region;

    CHECK (velocityGain (region, 127) == Approx (1.0f));
    CHECK (velocityGain (region, 64) == Approx (square (64.0f / 127.0f)));
    CHECK (velocityGain (region, 1) == Approx (square (1.0f / 127.0f)));
}

TEST_CASE ("velocityGain scales with amp_veltrack", "[sampler][math]")
{
    CHECK (velocityGain (withVeltrack (0.0f), 1) == Approx (1.0f));
    CHECK (velocityGain (withVeltrack (0.0f), 127) == Approx (1.0f));

    const auto curve = square (64.0f / 127.0f);
    CHECK (velocityGain (withVeltrack (50.0f), 64) == Approx (1.0f - 0.5f * (1.0f - curve)));

    // negative tracking inverts the response: loud hits get quieter
    CHECK (velocityGain (withVeltrack (-100.0f), 127) == Approx (0.0f).margin (1e-6));
    CHECK (velocityGain (withVeltrack (-100.0f), 64) == Approx (1.0f - curve));
}

TEST_CASE ("velocityGain interpolates amp_velcurve points with implicit end points", "[sampler][math]")
{
    const auto region = withCurve ({ { .velocity = 64, .gain = 0.4f }, { .velocity = 127, .gain = 1.0f } });

    CHECK (velocityGain (region, 64) == Approx (0.4f));
    CHECK (velocityGain (region, 32) == Approx (0.2f));
    CHECK (velocityGain (region, 96) == Approx (0.4f + 0.6f * 32.0f / 63.0f));
    CHECK (velocityGain (region, 127) == Approx (1.0f));

    const auto onlyTop = withCurve ({ { .velocity = 127, .gain = 0.5f } });
    CHECK (velocityGain (onlyTop, 127) == Approx (0.5f));
    CHECK (velocityGain (onlyTop, 0) == Approx (0.0f));

    const auto flat = withCurve ({ { .velocity = 0, .gain = 1.0f } });
    CHECK (velocityGain (flat, 1) == Approx (1.0f));
    CHECK (velocityGain (flat, 127) == Approx (1.0f));
}

TEST_CASE ("playbackRate combines sample rates, tuning and key tracking", "[sampler][math]")
{
    RegionDescription region;
    region.pitchKeycenter = 38;

    CHECK (playbackRate (region, 38, 48000.0, 48000.0) == Approx (1.0));
    CHECK (playbackRate (region, 38, 44100.0, 48000.0) == Approx (44100.0 / 48000.0));

    region.transpose = 12;
    CHECK (playbackRate (region, 38, 48000.0, 48000.0) == Approx (2.0));

    region.transpose = 0;
    region.tune = 100.0f;
    CHECK (playbackRate (region, 38, 48000.0, 48000.0) == Approx (std::pow (2.0, 1.0 / 12.0)));

    region.tune = 0.0f;
    CHECK (playbackRate (region, 50, 48000.0, 48000.0) == Approx (2.0));

    region.pitchKeytrack = 0.0f;
    CHECK (playbackRate (region, 50, 48000.0, 48000.0) == Approx (1.0));
}

TEST_CASE ("decibelsToGain converts dB to a linear factor", "[sampler][math]")
{
    CHECK (decibelsToGain (0.0f) == Approx (1.0f));
    CHECK (decibelsToGain (-6.0206f) == Approx (0.5f));
    CHECK (decibelsToGain (6.0206f) == Approx (2.0f));
}

TEST_CASE ("panGains keeps a centred mono sample at unity and the power constant", "[sampler][math]")
{
    const auto centre = panGains (0.0f);
    CHECK (centre.left == Approx (1.0f));
    CHECK (centre.right == Approx (1.0f));

    const auto left = panGains (-100.0f);
    CHECK (left.left == Approx (std::numbers::sqrt2_v<float>));
    CHECK (left.right == Approx (0.0f).margin (1e-6));

    const auto right = panGains (100.0f);
    CHECK (right.left == Approx (0.0f).margin (1e-6));
    CHECK (right.right == Approx (std::numbers::sqrt2_v<float>));

    for (const auto pan : { -70.0f, -20.0f, 35.0f, 90.0f })
    {
        const auto gains = panGains (pan);
        CHECK (square (gains.left) + square (gains.right) == Approx (2.0f));
    }
}

TEST_CASE ("balanceGains only attenuates the opposite side of a stereo sample", "[sampler][math]")
{
    const auto centre = balanceGains (0.0f);
    CHECK (centre.left == Approx (1.0f));
    CHECK (centre.right == Approx (1.0f));

    const auto right = balanceGains (100.0f);
    CHECK (right.left == Approx (0.0f).margin (1e-6));
    CHECK (right.right == Approx (1.0f));

    const auto halfLeft = balanceGains (-50.0f);
    CHECK (halfLeft.left == Approx (1.0f));
    CHECK (halfLeft.right == Approx (std::cos (std::numbers::pi_v<float> / 4.0f)));
}
