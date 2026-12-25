#include "BackgroundSampleLoader.h"

#include <memory>
#include <utility>

namespace dc::app
{
    namespace
    {
        constexpr int stopTimeoutMs = 10000;
    } // namespace

    BackgroundSampleLoader::BackgroundSampleLoader (FinishedCallback onFinished)
        : finishedCallback (std::move (onFinished))
    {
    }

    BackgroundSampleLoader::~BackgroundSampleLoader()
    {
        pool.removeAllJobs (true, stopTimeoutMs); // waits for the file being read
    }

    void BackgroundSampleLoader::load (std::uint64_t job, const juce::File& file)
    {
        pool.addJob ([target = juce::WeakReference<BackgroundSampleLoader> (this), job, file]
                     {
            // std::function needs a copyable callable, so the result travels in a shared_ptr.
            auto result = std::make_shared<SampleFileResult> (loadSampleFile (file));
            juce::MessageManager::callAsync ([target, job, result]
                                             {
                if (auto* const owner = target.get())
                    owner->reportFinished (job, std::move (*result)); }); });
    }

    void BackgroundSampleLoader::reportFinished (std::uint64_t job, SampleFileResult result)
    {
        if (finishedCallback)
            finishedCallback (job, std::move (result));
    }
} // namespace dc::app
