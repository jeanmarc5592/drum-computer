#include <dc/engine/DrumEngine.h>
#include <dc/engine/export/OfflineRenderer.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace dc
{
    namespace
    {
        std::unique_ptr<Kit> copyOf (const Kit& kit)
        {
            return std::make_unique<Kit> (kit.name, kit.regions, kit.regionSamples);
        }

        bool configure (DrumEngine& engine, const Kit& kit, const RenderSettings& settings)
        {
            // Settings first: prepare() takes over the mixer and the volume without gliding.
            engine.setKit (copyOf (kit));
            engine.setMixer (settings.mixer);
            engine.setMetronome (false);
            engine.setCountIn (false);
            engine.setLoop (false);
            const auto valid = engine.setGrooveVolume (settings.grooveVolume) && engine.setHumanizeTiming (settings.humanizeTiming)
                               && engine.setHumanizeVelocity (settings.humanizeVelocity);
            engine.prepare (settings.sampleRate);
            return valid && engine.play();
        }

        /** Runs the engine until the transport stops and the sound has rung out. */
        RenderOutcome run (DrumEngine& engine,
                           double sampleRate,
                           double startTick,
                           double endTick,
                           const RenderSink& sink,
                           const RenderProgress& progress,
                           const std::atomic<bool>& cancel)
        {
            juce::AudioBuffer<float> block (2, OfflineRenderer::blockSize);
            auto skip = engine.outputLatency(); // the limiter's delay is not part of the music
            const auto maxRingOut = static_cast<std::int64_t> (OfflineRenderer::maxRingOutSeconds * sampleRate);
            const auto silenceNeeded = static_cast<std::int64_t> (OfflineRenderer::silenceSeconds * sampleRate);
            std::int64_t ringOut = 0;
            std::int64_t silentFor = 0;
            auto started = false;

            while (true)
            {
                if (cancel.load (std::memory_order_relaxed))
                    return RenderOutcome::cancelled;

                block.clear();
                engine.process (block, 0, OfflineRenderer::blockSize);
                const auto position = engine.playPosition();
                started = started || position.playing;
                const auto playing = position.playing || ! started;

                const auto from = std::min (skip, OfflineRenderer::blockSize);
                skip -= from;
                const auto count = OfflineRenderer::blockSize - from;

                if (count > 0)
                {
                    if (from > 0) // the ranges overlap, so move instead of copyFrom
                        for (int channel = 0; channel < 2; ++channel)
                            std::memmove (block.getWritePointer (channel), block.getReadPointer (channel, from), static_cast<std::size_t> (count) * sizeof (float));

                    if (! sink (block, count))
                        return RenderOutcome::failed;
                }

                if (playing)
                {
                    if (endTick > startTick)
                        progress (std::clamp ((position.tick - startTick) / (endTick - startTick), 0.0, 0.99));

                    continue;
                }

                // Ring out after the end: until it stays silent for a while, or at most maxRingOut.
                const auto peak = std::max (block.getMagnitude (0, 0, OfflineRenderer::blockSize), block.getMagnitude (1, 0, OfflineRenderer::blockSize));
                silentFor = peak < OfflineRenderer::silenceLevel ? silentFor + OfflineRenderer::blockSize : 0;
                ringOut += OfflineRenderer::blockSize;

                if (silentFor >= silenceNeeded || ringOut >= maxRingOut)
                {
                    progress (1.0);
                    return RenderOutcome::done;
                }
            }
        }
    } // namespace

    OfflineRenderer::OfflineRenderer (const Kit& kitToPlay, RenderSettings renderSettings) : kit (&kitToPlay), settings (renderSettings)
    {
    }

    RenderOutcome OfflineRenderer::renderSong (const Arrangement& arrangement,
                                               std::optional<BarRange> range,
                                               const RenderSink& sink,
                                               const RenderProgress& progress,
                                               const std::atomic<bool>& cancel)
    {
        auto song = std::make_unique<Arrangement> (range.has_value() ? cutArrangement (arrangement, *range) : arrangement);
        const auto startBar = range.has_value() ? range->startBar : 0;
        const auto startTick = static_cast<double> (tickAtBar (*song, startBar));
        const auto endTick = static_cast<double> (song->lengthInTicks);

        DrumEngine engine;
        engine.setArrangement (std::move (song));
        engine.setPlaySource (PlaySource::song);
        engine.setSongStart (startBar);

        if (! configure (engine, *kit, settings))
            return RenderOutcome::failed;

        return run (engine, settings.sampleRate, startTick, endTick, sink, progress, cancel);
    }

    RenderOutcome OfflineRenderer::renderPattern (const Groove& groove,
                                                  int repeats,
                                                  double bpm,
                                                  const RenderSink& sink,
                                                  const RenderProgress& progress,
                                                  const std::atomic<bool>& cancel)
    {
        auto pattern = std::make_unique<Groove> (repeatGroove (groove, repeats));
        const auto lengthInTicks = static_cast<double> (pattern->lengthInTicks);
        const auto timeSignature = pattern->timeSignature;

        DrumEngine engine;
        engine.setGroove (std::move (pattern));
        engine.setPlaySource (PlaySource::pattern);

        if (! engine.setTempo (bpm) || ! engine.setTimeSignature (timeSignature) || ! configure (engine, *kit, settings))
            return RenderOutcome::failed;

        return run (engine, settings.sampleRate, 0.0, lengthInTicks, sink, progress, cancel);
    }

    Arrangement cutArrangement (const Arrangement& arrangement, BarRange range)
    {
        auto result = arrangement;
        const auto endTick = tickAtBar (arrangement, range.endBar);
        std::erase_if (result.hits, [endTick] (const GrooveHit& hit)
                       { return hit.tick >= endTick; });
        std::erase_if (result.meterChanges, [&range] (const MeterChange& change)
                       { return change.bar > 0 && change.bar >= range.endBar; });
        std::erase_if (result.tempoChanges, [endTick] (const TempoSegment& change)
                       { return change.tick > 0 && change.tick >= endTick; });
        result.lengthInBars = range.endBar;
        result.lengthInTicks = endTick;
        result.loopStartTick = tickAtBar (arrangement, range.startBar);
        result.loopEndTick = endTick;
        return result;
    }

    Groove repeatGroove (const Groove& groove, int repeats)
    {
        auto result = groove;
        const auto count = std::max (1, repeats);
        result.hits.clear();
        result.hits.reserve (groove.hits.size() * static_cast<std::size_t> (count));

        for (int pass = 0; pass < count; ++pass)
            for (auto hit : groove.hits)
            {
                hit.tick += groove.lengthInTicks * pass;
                result.hits.push_back (hit);
            }

        result.lengthInTicks = groove.lengthInTicks * count;
        return result;
    }
} // namespace dc
