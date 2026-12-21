#pragma once

// A small drum kit generated in code, so tests and benchmarks need no sample files.

#include <dc/engine/sampler/Kit.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <random>
#include <vector>

namespace dc::testing
{
    /** A sine that decays exponentially, like a very simple kick or tom. */
    inline std::shared_ptr<const SampleData> decayingSine (double sampleRate, double frequency, double seconds, double decayPerSecond, float amplitude = 1.0f)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = sampleRate;
        const auto frames = static_cast<int> (seconds * sampleRate);
        data->audio.setSize (1, frames);

        for (int i = 0; i < frames; ++i)
        {
            const auto t = static_cast<double> (i) / sampleRate;
            const auto value = std::sin (2.0 * std::numbers::pi * frequency * t) * std::exp (-decayPerSecond * t);
            data->audio.setSample (0, i, amplitude * static_cast<float> (value));
        }

        return data;
    }

    /** Decaying white noise from a fixed seed (std::minstd_rand is the same on every platform). */
    inline std::shared_ptr<const SampleData> noiseBurst (double sampleRate, double seconds, double decayPerSecond, std::uint32_t seed, int channels = 1)
    {
        auto data = std::make_shared<SampleData>();
        data->sampleRate = sampleRate;
        const auto frames = static_cast<int> (seconds * sampleRate);
        data->audio.setSize (channels, frames);

        std::minstd_rand random (seed);
        const auto range = static_cast<double> (std::minstd_rand::max() - std::minstd_rand::min());

        for (int ch = 0; ch < channels; ++ch)
        {
            for (int i = 0; i < frames; ++i)
            {
                const auto t = static_cast<double> (i) / sampleRate;
                const auto white = 2.0 * static_cast<double> (random() - std::minstd_rand::min()) / range - 1.0;
                data->audio.setSample (ch, i, static_cast<float> (0.5 * white * std::exp (-decayPerSecond * t)));
            }
        }

        return data;
    }

    inline sfz::RegionDescription regionOnKey (int key)
    {
        sfz::RegionDescription region;
        region.sample = "synthetic";
        region.lokey = key;
        region.hikey = key;
        region.pitchKeycenter = key;
        return region;
    }

    /** Kick with two velocity layers, snare with two round-robins, choking hi-hats, a tuned tom
        played from a sample at twice the rate, and a stereo crash. */
    inline std::unique_ptr<Kit> makeSyntheticKit()
    {
        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;
        const auto add = [&] (sfz::RegionDescription region, std::shared_ptr<const SampleData> sample)
        {
            regions.push_back (std::move (region));
            samples.push_back (std::move (sample));
        };

        auto kickSoft = regionOnKey (36);
        kickSoft.hivel = 80;
        add (kickSoft, decayingSine (22050.0, 55.0, 0.4, 8.0, 0.6f));

        auto kickHard = regionOnKey (36);
        kickHard.lovel = 81;
        add (kickHard, decayingSine (22050.0, 60.0, 0.4, 6.0));

        for (int position = 1; position <= 2; ++position)
        {
            auto snare = regionOnKey (38);
            snare.seqLength = 2;
            snare.seqPosition = position;
            snare.volume = -3.0f;
            add (snare, noiseBurst (22050.0, 0.25, 14.0, static_cast<std::uint32_t> (position)));
        }

        auto closedHat = regionOnKey (42);
        closedHat.group = 1;
        closedHat.pan = -30.0f;
        add (closedHat, noiseBurst (44100.0, 0.08, 40.0, 11));

        auto openHat = regionOnKey (46);
        openHat.group = 2;
        openHat.offBy = 1;
        openHat.pan = -30.0f;
        add (openHat, noiseBurst (44100.0, 0.6, 4.0, 12));

        auto tom = regionOnKey (48);
        tom.tune = 200.0f;
        tom.ampVeltrack = 50.0f;
        add (tom, decayingSine (44100.0, 110.0, 0.5, 5.0));

        auto crash = regionOnKey (49);
        crash.pan = 40.0f;
        add (crash, noiseBurst (22050.0, 1.5, 2.0, 21, 2));

        return std::make_unique<Kit> ("synthetic", std::move (regions), std::move (samples));
    }
} // namespace dc::testing
