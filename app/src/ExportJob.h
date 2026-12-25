#pragma once

#include <dc/engine/bridge/BridgeMessages.h>
#include <dc/engine/export/OfflineRenderer.h>
#include <dc/engine/export/WavFileWriter.h>
#include <juce_core/juce_core.h>

#include <atomic>
#include <memory>
#include <optional>
#include <variant>

namespace dc::app
{
    /** One WAV export on a background thread (docs/PLAN_M6.md, "Export"). The message thread
        starts it, polls progress() and finished(), and reads result() once it has finished.
        Destroying the job cancels it and waits for the thread; the partial file is removed. */
    class ExportJob : private juce::Thread
    {
    public:
        struct Song
        {
            Arrangement arrangement;
            std::optional<BarRange> range;
        };

        struct Pattern
        {
            Groove groove;
            int repeats = 1;
            double bpm = 120.0;
        };

        ExportJob (OfflineRenderer exportRenderer, std::variant<Song, Pattern> exportSource, std::unique_ptr<WavFileWriter> wavWriter, juce::File target);
        ~ExportJob() override;

        ExportJob (const ExportJob&) = delete;
        ExportJob& operator= (const ExportJob&) = delete;
        ExportJob (ExportJob&&) = delete;
        ExportJob& operator= (ExportJob&&) = delete;

        void start();
        void cancel() noexcept { cancelled.store (true, std::memory_order_relaxed); }

        [[nodiscard]] double progress() const noexcept { return fraction.load (std::memory_order_relaxed); }
        [[nodiscard]] bool finished() const noexcept { return done.load (std::memory_order_acquire); }

        /** The outcome; call it only once finished() is true. */
        [[nodiscard]] const bridge::ExportResult& result() const noexcept { return outcome; }

    private:
        OfflineRenderer renderer;
        std::variant<Song, Pattern> source;
        std::unique_ptr<WavFileWriter> writer;
        juce::File file;
        std::atomic<bool> cancelled { false };
        std::atomic<double> fraction { 0.0 };
        std::atomic<bool> done { false };
        bridge::ExportResult outcome;

        void run() override;
    };
} // namespace dc::app
