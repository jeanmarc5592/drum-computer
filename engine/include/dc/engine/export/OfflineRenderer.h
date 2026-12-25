#pragma once

#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sampler/MixerChannels.h>
#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/song/Arrangement.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    class DrumEngine;

    /** Everything besides the kit and the music that shapes the sound of an export. */
    struct RenderSettings
    {
        double sampleRate = 48000.0;
        MixerSettings mixer;
        float grooveVolume = 1.0f;
        float humanizeTiming = 0.0f;
        float humanizeVelocity = 0.0f;
    };

    enum class RenderOutcome : std::uint8_t
    {
        done,
        cancelled,
        failed // the sink refused a block
    };

    /** Receives the rendered audio block by block (stereo); returns false to stop with an error. */
    using RenderSink = std::function<bool (const juce::AudioBuffer<float>& block, int numSamples)>;

    /** Receives the progress from 0 to 1, about every block. */
    using RenderProgress = std::function<void (double fraction)>;

    /** Renders songs and patterns offline, faster than real time (docs/PLAN_M6.md, "Export"). It
        runs a DrumEngine of its own, so the export goes through exactly the code that plays: the
        mixer, the limiter and humanize are included, the metronome and the count-in are not.
        The output starts at the first sample of the music (the limiter's delay is removed) and
        ends when the sound has rung out: below -90 dBFS for 100 ms, at most 10 s after the end.

        The constructor copies what it needs of the kit (its regions and references to its
        samples), so the kit may be replaced afterwards: create the renderer where the kit is
        owned, then render on a background thread. `cancel` may be set from any thread. */
    class OfflineRenderer
    {
    public:
        static constexpr int blockSize = 512;
        static constexpr double maxRingOutSeconds = 10.0;
        static constexpr double silenceSeconds = 0.1;
        static constexpr float silenceLevel = 3.1623e-5f; // -90 dBFS

        OfflineRenderer (const Kit& kit, RenderSettings settings);

        /** The song from the start of `range` to its end, or the whole song. */
        [[nodiscard]] RenderOutcome renderSong (const Arrangement& arrangement,
                                                std::optional<BarRange> range,
                                                const RenderSink& sink,
                                                const RenderProgress& progress,
                                                const std::atomic<bool>& cancel);

        /** The pattern `repeats` times in a row at `bpm`. */
        [[nodiscard]] RenderOutcome renderPattern (const Groove& groove,
                                                   int repeats,
                                                   double bpm,
                                                   const RenderSink& sink,
                                                   const RenderProgress& progress,
                                                   const std::atomic<bool>& cancel);

    private:
        std::string kitName;
        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> samples;
        RenderSettings settings;

        [[nodiscard]] bool configure (DrumEngine& engine) const;
    };

    /** The part of an arrangement that a range of bars covers: hits before its end, and the song
        ending at its end. Bars and ticks keep counting from the song's start. */
    [[nodiscard]] Arrangement cutArrangement (const Arrangement& arrangement, BarRange range);

    /** The groove `repeats` times in a row, as one groove. */
    [[nodiscard]] Groove repeatGroove (const Groove& groove, int repeats);
} // namespace dc
