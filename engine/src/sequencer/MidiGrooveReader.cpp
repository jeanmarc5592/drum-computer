#include <dc/engine/sequencer/MidiGrooveReader.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    namespace
    {
        constexpr int drumChannel = 10;

        struct FileHit
        {
            double tick = 0.0; // in file ticks
            int channel = 0;
            int note = 0;
            int velocity = 0;
        };

        /** What the meta events of all tracks say: the first value counts, later different values are ignored. */
        struct FileSettings
        {
            std::optional<double> secondsPerQuarter;
            bool tempoChanges = false;
            std::optional<TimeSignature> timeSignature;
            bool timeSignatureChanges = false;
            double endTick = 0.0;
        };

        void readMetaEvent (const juce::MidiMessage& message, FileSettings& settings)
        {
            if (message.isTempoMetaEvent())
            {
                const auto seconds = message.getTempoSecondsPerQuarterNote();

                if (! settings.secondsPerQuarter.has_value())
                    settings.secondsPerQuarter = seconds;
                else if (std::abs (*settings.secondsPerQuarter - seconds) > 1e-9)
                    settings.tempoChanges = true;
            }
            else if (message.isTimeSignatureMetaEvent())
            {
                TimeSignature timeSignature;
                message.getTimeSignatureInfo (timeSignature.numerator, timeSignature.denominator);

                if (! settings.timeSignature.has_value())
                    settings.timeSignature = timeSignature;
                else if (settings.timeSignature->numerator != timeSignature.numerator || settings.timeSignature->denominator != timeSignature.denominator)
                    settings.timeSignatureChanges = true;
            }
            else if (message.isEndOfTrackMetaEvent())
            {
                settings.endTick = std::max (settings.endTick, message.getTimeStamp());
            }
        }

        double grooveBpm (const FileSettings& settings, std::vector<std::string>& warnings)
        {
            if (! settings.secondsPerQuarter.has_value() || *settings.secondsPerQuarter <= 0.0)
                return 120.0;

            const auto fileBpm = 60.0 / *settings.secondsPerQuarter;
            const auto bpm = std::clamp (fileBpm, minBpm, maxBpm);

            if (bpm != fileBpm)
                warnings.push_back ("the file's tempo of " + juce::String (fileBpm, 1).toStdString() + " BPM is out of range; the groove uses " + juce::String (bpm, 0).toStdString() + " BPM");

            if (settings.tempoChanges)
                warnings.emplace_back ("tempo changes in the file are ignored; the groove uses its first tempo");

            return bpm;
        }

        TimeSignature grooveTimeSignature (const FileSettings& settings, std::vector<std::string>& warnings)
        {
            if (! settings.timeSignature.has_value())
                return {};

            const auto timeSignature = *settings.timeSignature;

            if (! isSupportedTimeSignature (timeSignature))
            {
                warnings.push_back ("the file's time signature " + std::to_string (timeSignature.numerator) + "/" + std::to_string (timeSignature.denominator) + " is not supported; the groove uses 4/4");
                return {};
            }

            if (settings.timeSignatureChanges)
                warnings.emplace_back ("time signature changes in the file are ignored; the groove uses its first time signature");

            return timeSignature;
        }
    } // namespace

    GrooveReadResult readMidiGroove (std::span<const std::byte> fileContent, const std::string& name, const MidiReadLimits& limits)
    {
        GrooveReadResult result;

        if (fileContent.size() > limits.maxFileBytes)
        {
            result.error = "the MIDI file is too large (more than " + std::to_string (limits.maxFileBytes / 1024) + " kB)";
            return result;
        }

        juce::MemoryInputStream stream (fileContent.data(), fileContent.size(), false);
        juce::MidiFile file;

        if (! file.readFrom (stream, true))
        {
            result.error = "the file is not a valid MIDI file";
            return result;
        }

        const auto timeFormat = file.getTimeFormat();

        if (timeFormat <= 0)
        {
            result.error = "MIDI files with SMPTE time code are not supported";
            return result;
        }

        std::vector<FileHit> fileHits;
        FileSettings settings;

        for (int track = 0; track < file.getNumTracks(); ++track)
        {
            const auto* const sequence = file.getTrack (track);

            for (const auto* event : *sequence)
            {
                const auto& message = event->message;

                if (message.isNoteOn())
                    fileHits.push_back ({ .tick = message.getTimeStamp(), .channel = message.getChannel(), .note = message.getNoteNumber(), .velocity = message.getVelocity() });
                else
                    readMetaEvent (message, settings);
            }
        }

        // The GM drum channel wins if it has notes; DAW exports often put drums on channel 1.
        if (std::ranges::any_of (fileHits, [] (const FileHit& hit)
                                 { return hit.channel == drumChannel; }))
            std::erase_if (fileHits, [] (const FileHit& hit)
                           { return hit.channel != drumChannel; });

        if (fileHits.empty())
        {
            result.error = "the MIDI file contains no notes";
            return result;
        }

        if (fileHits.size() > limits.maxHits)
        {
            result.error = "the MIDI file has more than " + std::to_string (limits.maxHits) + " notes";
            return result;
        }

        const auto toGrooveTicks = [timeFormat] (double fileTicks)
        { return static_cast<std::int64_t> (std::llround (fileTicks * static_cast<double> (ticksPerQuarterNote) / timeFormat)); };

        Groove groove;
        groove.name = name;
        groove.bpm = grooveBpm (settings, result.warnings);
        groove.timeSignature = grooveTimeSignature (settings, result.warnings);
        groove.hits.reserve (fileHits.size());

        for (const auto& hit : fileHits)
            groove.hits.push_back ({ .tick = toGrooveTicks (hit.tick), .note = hit.note, .velocity = std::clamp (hit.velocity, 1, 127) });

        std::ranges::stable_sort (groove.hits, [] (const GrooveHit& a, const GrooveHit& b)
                                  { return a.tick < b.tick; });

        // Whole bars that contain every hit (a hit on a bar line starts that bar) and reach the end of the track.
        const auto bar = ticksPerBar (groove.timeSignature);
        const auto barsForHits = groove.hits.back().tick / bar + 1;
        const auto endTicks = toGrooveTicks (settings.endTick);
        const auto barsForEnd = (endTicks + bar - 1) / bar;
        const auto bars = std::max (barsForHits, barsForEnd);

        if (bars > limits.maxBars)
        {
            result.error = "the groove is longer than " + std::to_string (limits.maxBars) + " bars";
            return result;
        }

        groove.lengthInTicks = bars * bar;

        result.groove = std::move (groove);
        return result;
    }
} // namespace dc
