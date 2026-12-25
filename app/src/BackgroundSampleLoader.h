#pragma once

#include <dc/engine/sampler/SampleFile.h>
#include <juce_events/juce_events.h>

#include <cstdint>
#include <functional>

namespace dc::app
{
    /** Reads pad samples (docs/PLAN_M7.md) one after another on a background thread and reports each
        back on the message thread with the job number it was started with, so the caller can drop
        results it no longer wants. */
    class BackgroundSampleLoader
    {
    public:
        using FinishedCallback = std::function<void (std::uint64_t job, SampleFileResult result)>;

        explicit BackgroundSampleLoader (FinishedCallback onFinished);
        ~BackgroundSampleLoader();

        void load (std::uint64_t job, const juce::File& file);

    private:
        FinishedCallback finishedCallback;
        juce::ThreadPool pool { juce::ThreadPoolOptions {}.withThreadName ("Sample loader").withNumberOfThreads (1) };

        void reportFinished (std::uint64_t job, SampleFileResult result);

        JUCE_DECLARE_WEAK_REFERENCEABLE (BackgroundSampleLoader)
        JUCE_DECLARE_NON_COPYABLE (BackgroundSampleLoader)
    };
} // namespace dc::app
