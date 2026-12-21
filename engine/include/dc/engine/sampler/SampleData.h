#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace dc
{
    /** A decoded sample held in memory: one (mono) or two (stereo) channels. */
    struct SampleData
    {
        juce::AudioBuffer<float> audio;
        double sampleRate = 44100.0;
    };
} // namespace dc
