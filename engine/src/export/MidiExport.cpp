#include <dc/engine/export/MidiExport.h>
#include <dc/engine/export/OfflineRenderer.h>
#include <dc/engine/sequencer/Sequencer.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    namespace
    {
        constexpr int drumChannel = 10;
        constexpr std::int64_t noteLength = ticksPerQuarterNote / 8; // a 32nd note, as writeMidiGroove

        juce::MidiMessage tempoEvent (double bpm, std::int64_t tick)
        {
            const auto microsecondsPerQuarter = static_cast<int> (std::lround (60'000'000.0 / std::clamp (bpm, minBpm, maxBpm)));
            return juce::MidiMessage::tempoMetaEvent (microsecondsPerQuarter).withTimeStamp (static_cast<double> (tick));
        }

        juce::MidiMessage meterEvent (TimeSignature timeSignature, std::int64_t tick)
        {
            return juce::MidiMessage::timeSignatureMetaEvent (timeSignature.numerator, timeSignature.denominator).withTimeStamp (static_cast<double> (tick));
        }
    } // namespace

    std::vector<std::byte> writeMidiSong (const Arrangement& arrangement, std::optional<BarRange> range, MidiHumanize humanize, const std::string& name)
    {
        const auto song = range.has_value() ? cutArrangement (arrangement, *range) : arrangement;
        const auto startBar = range.has_value() ? range->startBar : 0;
        const auto startTick = tickAtBar (song, startBar);
        const auto endTick = song.lengthInTicks;
        const auto length = std::max<std::int64_t> (0, endTick - startTick);

        juce::MidiMessageSequence tempoTrack;

        if (! name.empty())
            tempoTrack.addEvent (juce::MidiMessage::textMetaEvent (3, name).withTimeStamp (0.0));

        tempoTrack.addEvent (tempoEvent (tempoAtTick (song, startTick), 0));
        tempoTrack.addEvent (meterEvent (timeSignatureAtBar (song, startBar), 0));

        for (const auto& change : song.tempoChanges)
            if (change.tick > startTick && change.tick < endTick)
                tempoTrack.addEvent (tempoEvent (change.bpm, change.tick - startTick));

        for (const auto& change : song.meterChanges)
            if (change.tick > startTick && change.tick < endTick)
                tempoTrack.addEvent (meterEvent (change.timeSignature, change.tick - startTick));

        tempoTrack.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (static_cast<double> (length)));
        tempoTrack.sort();

        juce::MidiMessageSequence drumTrack;
        drumTrack.addEvent (juce::MidiMessage::textMetaEvent (3, "Drums").withTimeStamp (0.0));
        const auto first = static_cast<std::size_t> (std::ranges::lower_bound (song.hits, startTick, {}, &GrooveHit::tick) - song.hits.begin());

        for (auto index = first; index < song.hits.size(); ++index)
        {
            const auto& hit = song.hits[index];
            auto tick = hit.tick;
            auto velocity = hit.velocity;

            if (humanize.timing > 0.0 || humanize.velocity > 0.0)
            {
                // The index in the whole song, in the first pass: as the sequencer counts.
                const auto deviation = humanizeDeviation (0, index);
                const auto seconds = deviation.timing * std::clamp (humanize.timing, 0.0, 1.0) * maxHumanizeSeconds;
                const auto ticksPerSecond = tempoAtTick (song, hit.tick) / 60.0 * static_cast<double> (ticksPerQuarterNote);
                tick += static_cast<std::int64_t> (std::llround (seconds * ticksPerSecond));
                const auto factor = 1.0 + (deviation.velocity * std::clamp (humanize.velocity, 0.0, 1.0) * maxHumanizeVelocity);
                velocity = std::clamp (static_cast<int> (std::lround (hit.velocity * factor)), 1, 127);
            }

            if (tick >= endTick)
                continue;

            const auto on = std::max (tick, startTick) - startTick;
            const auto off = std::min (on + noteLength, length);
            drumTrack.addEvent (juce::MidiMessage::noteOn (drumChannel, hit.note, static_cast<juce::uint8> (std::clamp (velocity, 1, 127)))
                                    .withTimeStamp (static_cast<double> (on)));
            drumTrack.addEvent (juce::MidiMessage::noteOff (drumChannel, hit.note).withTimeStamp (static_cast<double> (off)));
        }

        drumTrack.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (static_cast<double> (length)));
        drumTrack.sort();
        drumTrack.updateMatchedPairs();

        juce::MidiFile file;
        file.setTicksPerQuarterNote (static_cast<int> (ticksPerQuarterNote));
        file.addTrack (tempoTrack);
        file.addTrack (drumTrack);

        juce::MemoryOutputStream stream;
        file.writeTo (stream, 1);

        const auto* const data = static_cast<const std::byte*> (stream.getData());
        return { data, data + stream.getDataSize() };
    }

    Arrangement patternArrangement (const Groove& groove, int repeats, double bpm)
    {
        const auto repeated = repeatGroove (groove, repeats);
        const auto bars = groove.lengthInTicks > 0 ? repeated.lengthInTicks / ticksPerBar (groove.timeSignature) : 0;

        Arrangement result;
        result.hits = repeated.hits;
        result.meterChanges = { { .bar = 0, .tick = 0, .timeSignature = groove.timeSignature } };
        result.tempoChanges = { { .tick = 0, .bpm = bpm } };
        result.lengthInBars = bars;
        result.lengthInTicks = repeated.lengthInTicks;
        result.loopStartTick = 0;
        result.loopEndTick = repeated.lengthInTicks;
        return result;
    }
} // namespace dc
