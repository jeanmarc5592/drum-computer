#include <dc/engine/sampler/SoundMath.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace dc
{
    namespace
    {
        constexpr float maxVelocity = 127.0f;

        float interpolate (float fromX, float fromY, float toX, float toY, float x) noexcept
        {
            return toX == fromX ? toY : fromY + (toY - fromY) * (x - fromX) / (toX - fromX);
        }

        /** Piecewise linear curve through the points, with (0, 0) and (127, 1) as end points unless
            the region defines them. */
        float curveGain (const std::vector<sfz::VelocityCurvePoint>& points, float velocity) noexcept
        {
            float previousVelocity = 0.0f;
            float previousGain = 0.0f;

            for (const auto& point : points)
            {
                const auto pointVelocity = static_cast<float> (point.velocity);

                if (velocity <= pointVelocity)
                    return interpolate (previousVelocity, previousGain, pointVelocity, point.gain, velocity);

                previousVelocity = pointVelocity;
                previousGain = point.gain;
            }

            return interpolate (previousVelocity, previousGain, maxVelocity, 1.0f, velocity);
        }
    } // namespace

    float velocityGain (const sfz::RegionDescription& region, int velocity) noexcept
    {
        const auto clampedVelocity = std::clamp (static_cast<float> (velocity), 0.0f, maxVelocity);
        const auto normalised = clampedVelocity / maxVelocity;

        const auto curve = region.ampVelcurve.empty() ? normalised * normalised
                                                      : curveGain (region.ampVelcurve, clampedVelocity);
        const auto tracking = region.ampVeltrack / 100.0f;

        if (tracking < 0.0f)
            return 1.0f + tracking * curve;

        return (1.0f - tracking) + tracking * curve; // exact for full tracking, also at low velocities
    }

    double playbackRate (const sfz::RegionDescription& region, int note, double sampleRate, double outputSampleRate) noexcept
    {
        if (outputSampleRate <= 0.0)
            return 0.0;

        const auto semitones = static_cast<double> (region.transpose)
                               + static_cast<double> (region.tune) / 100.0
                               + static_cast<double> (note - region.pitchKeycenter) * static_cast<double> (region.pitchKeytrack) / 100.0;

        return sampleRate / outputSampleRate * std::exp2 (semitones / 12.0);
    }

    float decibelsToGain (float decibels) noexcept
    {
        return std::pow (10.0f, decibels / 20.0f);
    }

    StereoGain panGains (float pan) noexcept
    {
        const auto angle = (std::clamp (pan, -100.0f, 100.0f) + 100.0f) / 200.0f * std::numbers::pi_v<float> / 2.0f;
        return { .left = std::numbers::sqrt2_v<float> * std::cos (angle),
                 .right = std::numbers::sqrt2_v<float> * std::sin (angle) };
    }

    StereoGain balanceGains (float pan) noexcept
    {
        const auto amount = std::clamp (pan, -100.0f, 100.0f) / 100.0f;
        const auto attenuated = std::cos (std::abs (amount) * std::numbers::pi_v<float> / 2.0f);

        return { .left = amount > 0.0f ? attenuated : 1.0f,
                 .right = amount < 0.0f ? attenuated : 1.0f };
    }
} // namespace dc
