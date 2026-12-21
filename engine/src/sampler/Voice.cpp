#include <dc/engine/sampler/Voice.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    void Voice::prepare (double sampleRate) noexcept
    {
        outputSampleRate = sampleRate;
        stop();
    }

    void Voice::start (const VoiceStart& parameters) noexcept
    {
        sample = parameters.sample;
        position = 0.0;
        rate = parameters.playbackRate;
        gain = parameters.gain;
        releaseSeconds = parameters.releaseSeconds;
        releasing = false;
        level = 1.0f;
        levelStep = 0.0f;
        releaseSamplesRemaining = 0;

        if (sample != nullptr && (sample->audio.getNumSamples() == 0 || sample->audio.getNumChannels() == 0 || rate <= 0.0))
            stop();
    }

    void Voice::release (ReleaseMode mode) noexcept
    {
        if (! isActive())
            return;

        const auto fadeSamples = releaseSamplesFor (mode == ReleaseMode::fast ? fastReleaseSeconds : releaseSeconds);

        if (fadeSamples <= 0)
        {
            stop();
            return;
        }

        // Keep the fade that ends first, so a choke never slows down a fade already running.
        releaseSamplesRemaining = releasing ? std::min (releaseSamplesRemaining, fadeSamples) : fadeSamples;
        levelStep = level / static_cast<float> (releaseSamplesRemaining);
        releasing = true;
    }

    void Voice::render (juce::AudioBuffer<float>& output, int startSample, int numSamples) noexcept
    {
        if (! isActive() || output.getNumChannels() == 0)
            return;

        const auto frames = sample->audio.getNumSamples();
        const auto* const sourceLeft = sample->audio.getReadPointer (0);
        const auto* const sourceRight = sample->audio.getReadPointer (sample->audio.getNumChannels() > 1 ? 1 : 0);
        auto* const outLeft = output.getWritePointer (0);
        auto* const outRight = output.getNumChannels() > 1 ? output.getWritePointer (1) : nullptr;

        for (int i = startSample; i < startSample + numSamples; ++i)
        {
            const auto index = static_cast<int> (position);

            if (index >= frames)
            {
                stop();
                return;
            }

            const auto fraction = static_cast<float> (position - static_cast<double> (index));
            const auto next = index + 1;
            const auto nextLeft = next < frames ? sourceLeft[next] : 0.0f;
            const auto nextRight = next < frames ? sourceRight[next] : 0.0f;
            const auto left = sourceLeft[index] + fraction * (nextLeft - sourceLeft[index]);
            const auto right = sourceRight[index] + fraction * (nextRight - sourceRight[index]);

            if (releasing)
            {
                --releaseSamplesRemaining;
                level = releaseSamplesRemaining > 0 ? std::max (0.0f, level - levelStep) : 0.0f;
            }

            outLeft[i] += left * gain.left * level;

            if (outRight != nullptr)
                outRight[i] += right * gain.right * level;

            position += rate;

            // Free the voice as soon as it is done, so the pool sees it as available at once.
            if ((releasing && releaseSamplesRemaining <= 0) || static_cast<int> (position) >= frames)
            {
                stop();
                return;
            }
        }
    }

    void Voice::stop() noexcept
    {
        sample = nullptr;
        releasing = false;
        releaseSamplesRemaining = 0;
    }

    int Voice::releaseSamplesFor (double seconds) const noexcept
    {
        return static_cast<int> (std::lround (std::max (0.0, seconds) * outputSampleRate));
    }
} // namespace dc
