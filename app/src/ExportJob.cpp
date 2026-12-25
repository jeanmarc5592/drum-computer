#include "ExportJob.h"

#include <utility>

namespace dc::app
{
    ExportJob::ExportJob (OfflineRenderer exportRenderer, std::variant<Song, Pattern> exportSource, std::unique_ptr<WavFileWriter> wavWriter, juce::File target)
        : juce::Thread ("Export"), renderer (std::move (exportRenderer)), source (std::move (exportSource)), writer (std::move (wavWriter)), file (std::move (target))
    {
    }

    ExportJob::~ExportJob()
    {
        cancel();
        stopThread (-1); // the renderer checks the cancel flag every block
    }

    void ExportJob::start()
    {
        startThread (juce::Thread::Priority::normal);
    }

    void ExportJob::run()
    {
        const RenderSink sink = [this] (const juce::AudioBuffer<float>& block, int numSamples)
        { return writer->write (block, numSamples); };
        const RenderProgress progress = [this] (double value)
        { fraction.store (value, std::memory_order_relaxed); };

        const auto rendered = std::visit (
            [&] (const auto& music)
            {
                using Music = std::decay_t<decltype (music)>;

                if constexpr (std::is_same_v<Music, Song>)
                    return renderer.renderSong (music.arrangement, music.range, sink, progress, cancelled);
                else
                    return renderer.renderPattern (music.groove, music.repeats, music.bpm, sink, progress, cancelled);
            },
            source);

        std::string error;

        if (rendered == RenderOutcome::cancelled)
            outcome = { .ok = true, .cancelled = true, .error = {}, .path = {} };
        else if (rendered == RenderOutcome::failed)
            outcome = { .ok = false, .cancelled = false, .error = "could not write " + file.getFullPathName().toStdString(), .path = {} };
        else if (! writer->finish (error))
            outcome = { .ok = false, .cancelled = false, .error = error, .path = {} };
        else
            outcome = { .ok = true, .cancelled = false, .error = {}, .path = file.getFullPathName().toStdString() };

        writer.reset(); // removes the partial file unless it was finished
        done.store (true, std::memory_order_release);
    }
} // namespace dc::app
