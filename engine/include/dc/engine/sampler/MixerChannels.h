#pragma once

#include <dc/engine/sampler/SoundMath.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace dc
{
    /** The mixer's kit pieces. Every played note belongs to one of them (mixerChannelForNote). */
    enum class MixerChannel : std::uint8_t
    {
        kick,
        snare,
        hiHat,
        tom1,
        tom2,
        floorTom,
        crash1,
        crash2,
        ride,
        china
    };

    inline constexpr std::size_t mixerChannelCount = 10;

    inline constexpr std::array<std::string_view, mixerChannelCount> mixerChannelNames {
        "Kick",
        "Snare",
        "Hi-hat",
        "Tom 1",
        "Tom 2",
        "Floor tom",
        "Crash 1",
        "Crash 2",
        "Ride",
        "China",
    };

    /** Faders reach from silence (at or below minFaderDecibels) to maxFaderDecibels. */
    inline constexpr float minFaderDecibels = -100.0f;
    inline constexpr float maxFaderDecibels = 6.0f;

    struct ChannelSettings
    {
        float gainDecibels = 0.0f;
        float pan = 0.0f; // -100 (left) … 100 (right), a balance for the stereo channel
        bool mute = false;
        bool solo = false;
    };

    struct MixerSettings
    {
        std::array<ChannelSettings, mixerChannelCount> channels {};
        float masterGainDecibels = 0.0f;
        bool limiter = true;
    };

    using ChannelGains = std::array<StereoGain, mixerChannelCount>;

    /** The channel of a MIDI note: the GM drum notes go to their kit piece, other notes to the
        piece of the nearest GM pad note. */
    [[nodiscard]] MixerChannel mixerChannelForNote (int note) noexcept;

    /** Linear gain of a fader; silence at or below minFaderDecibels. */
    [[nodiscard]] float faderGain (float decibels) noexcept;

    /** Left and right gain per channel from fader, pan, mute and solo: any solo silences the
        channels without solo, and mute wins over solo. The master is not included. A neutral
        channel gets exactly unity. */
    [[nodiscard]] ChannelGains resolveChannelGains (const MixerSettings& settings) noexcept;
} // namespace dc
