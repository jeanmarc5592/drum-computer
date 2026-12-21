#include "BackgroundKitLoader.h"

namespace dc::app
{
    namespace
    {
        constexpr float progressStep = 0.01f; // report at most every 1 %
        constexpr int stopTimeoutMs = 10000;
    } // namespace

    class BackgroundKitLoader::Worker : public juce::Thread
    {
    public:
        Worker (BackgroundKitLoader& owner, int jobId, juce::File sfzFile)
            : Thread ("Kit loader"),
              loader (&owner),
              job (jobId),
              file (std::move (sfzFile))
        {
        }

        ~Worker() override { stopThread (stopTimeoutMs); }

        void run() override
        {
            float lastReported = -1.0f;

            auto result = loadKit (file, [this, &lastReported] (float progress)
                                   {
                if (progress >= 1.0f || progress - lastReported >= progressStep)
                {
                    lastReported = progress;
                    post ([job = job, progress] (BackgroundKitLoader& owner) { owner.reportProgress (job, progress); });
                }

                return ! threadShouldExit(); });

            if (threadShouldExit())
                return;

            // std::function needs a copyable callable, so the result travels in a shared_ptr.
            auto shared = std::make_shared<KitLoadResult> (std::move (result));
            post ([job = job, file = file, shared] (BackgroundKitLoader& owner)
                  { owner.reportFinished (job, file, std::move (*shared)); });
        }

    private:
        juce::WeakReference<BackgroundKitLoader> loader;
        int job;
        juce::File file;

        void post (std::function<void (BackgroundKitLoader&)> call)
        {
            juce::MessageManager::callAsync ([target = loader, call = std::move (call)]
                                             {
                if (auto* const owner = target.get())
                    call (*owner); });
        }

        JUCE_DECLARE_NON_COPYABLE (Worker)
    };

    BackgroundKitLoader::BackgroundKitLoader (ProgressCallback onProgress, FinishedCallback onFinished)
        : progressCallback (std::move (onProgress)),
          finishedCallback (std::move (onFinished))
    {
    }

    BackgroundKitLoader::~BackgroundKitLoader()
    {
        cancelRunningLoad();
    }

    void BackgroundKitLoader::load (const juce::File& sfzFile)
    {
        cancelRunningLoad();
        worker = std::make_unique<Worker> (*this, ++currentJob, sfzFile);
        worker->startThread();
    }

    void BackgroundKitLoader::cancelRunningLoad()
    {
        if (worker != nullptr)
        {
            worker->signalThreadShouldExit();
            worker.reset(); // waits until the current sample has been decoded
        }
    }

    void BackgroundKitLoader::reportProgress (int job, float progress)
    {
        if (job == currentJob && progressCallback)
            progressCallback (progress);
    }

    void BackgroundKitLoader::reportFinished (int job, const juce::File& file, KitLoadResult result)
    {
        if (job != currentJob)
            return;

        worker.reset();

        if (finishedCallback)
            finishedCallback (file, std::move (result));
    }
} // namespace dc::app
