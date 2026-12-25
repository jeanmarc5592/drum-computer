#include <dc/engine/GmDrumMap.h>
#include <dc/engine/sampler/MixerChannels.h>

#include <algorithm>
#include <cstdlib>

namespace dc
{
    MixerChannel mixerChannelForNote (int note) noexcept
    {
        switch (note)
        {
            case 35:
            case 36:
                return MixerChannel::kick;
            case 37: // side stick
            case 38:
            case 39: // hand clap
            case 40: // electric snare
                return MixerChannel::snare;
            case 42:
            case 44:
            case 46:
                return MixerChannel::hiHat;
            case 48:
            case 50: // high tom
                return MixerChannel::tom1;
            case 45:
            case 47: // low-mid tom
                return MixerChannel::tom2;
            case 41: // low floor tom
            case 43:
                return MixerChannel::floorTom;
            case 49:
                return MixerChannel::crash1;
            case 55: // splash
            case 57:
                return MixerChannel::crash2;
            case 51:
            case 53: // ride bell
            case 59: // ride 2
                return MixerChannel::ride;
            case 52:
            case 54: // tambourine
            case 56: // cowbell
                return MixerChannel::china;
            default:
                break;
        }

        const auto nearest = std::ranges::min_element (gmPads, [note] (const GmPad& a, const GmPad& b)
                                                       { return std::abs (a.note - note) < std::abs (b.note - note)
                                                                || (std::abs (a.note - note) == std::abs (b.note - note) && a.note < b.note); });
        return mixerChannelForNote (nearest->note);
    }

    float faderGain (float decibels) noexcept
    {
        if (decibels <= minFaderDecibels)
            return 0.0f;

        return decibels == 0.0f ? 1.0f : decibelsToGain (std::min (decibels, maxFaderDecibels));
    }

    ChannelGains resolveChannelGains (const MixerSettings& settings) noexcept
    {
        const auto anySolo = std::ranges::any_of (settings.channels, [] (const ChannelSettings& channel)
                                                  { return channel.solo; });
        ChannelGains gains {};

        for (std::size_t i = 0; i < mixerChannelCount; ++i)
        {
            const auto& channel = settings.channels[i];
            const auto audible = ! channel.mute && (! anySolo || channel.solo);
            const auto level = audible ? faderGain (channel.gainDecibels) : 0.0f;
            const auto balance = balanceGains (channel.pan);
            gains[i] = { .left = level * balance.left, .right = level * balance.right };
        }

        return gains;
    }
} // namespace dc
