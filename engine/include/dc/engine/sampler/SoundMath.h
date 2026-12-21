#pragma once

#include <dc/engine/sfz/KitDescription.h>

namespace dc
{
    struct StereoGain
    {
        float left = 1.0f;
        float right = 1.0f;
    };

    /** Linear gain for a note-on velocity (0–127): the SFZ default curve (velocity / 127)² or the
        region's amp_velcurve points, blended by amp_veltrack as sfizz does. */
    [[nodiscard]] float velocityGain (const sfz::RegionDescription& region, int velocity) noexcept;

    /** Ratio of sample frames to output frames: sample rate conversion, transpose, tune and
        key tracking relative to pitch_keycenter. */
    [[nodiscard]] double playbackRate (const sfz::RegionDescription& region, int note, double sampleRate, double outputSampleRate) noexcept;

    [[nodiscard]] float decibelsToGain (float decibels) noexcept;

    /** Constant-power pan for a mono sample (pan -100 … 100). A centred sample plays at unity gain
        on both channels, as if copied to both. */
    [[nodiscard]] StereoGain panGains (float pan) noexcept;

    /** Balance for a stereo sample (pan -100 … 100): the side panned away from is attenuated with a
        constant-power curve, the other side stays at unity. */
    [[nodiscard]] StereoGain balanceGains (float pan) noexcept;
} // namespace dc
