#pragma once

#include <dc/engine/sampler/KitLoader.h>
#include <juce_events/juce_events.h>

#include <functional>
#include <memory>

namespace dc::app
{
    /** Loads kits on a background thread and reports back on the message thread. Starting a new
        load cancels the one in progress; results of a cancelled load are dropped. */
    class BackgroundKitLoader
    {
    public:
        using ProgressCallback = std::function<void (float progress)>;
        using FinishedCallback = std::function<void (const juce::File& file, KitLoadResult result)>;

        BackgroundKitLoader (ProgressCallback onProgress, FinishedCallback onFinished);
        ~BackgroundKitLoader();

        void load (const juce::File& sfzFile);

    private:
        class Worker;

        ProgressCallback progressCallback;
        FinishedCallback finishedCallback;
        std::unique_ptr<Worker> worker;
        int currentJob = 0;

        void cancelRunningLoad();
        void reportProgress (int job, float progress);
        void reportFinished (int job, const juce::File& file, KitLoadResult result);

        JUCE_DECLARE_WEAK_REFERENCEABLE (BackgroundKitLoader)
        JUCE_DECLARE_NON_COPYABLE (BackgroundKitLoader)
    };
} // namespace dc::app
