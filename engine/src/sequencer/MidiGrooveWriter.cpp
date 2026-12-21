#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    namespace
    {
        constexpr int drumChannel = 10;
        constexpr std::int64_t noteLength = ticksPerQuarterNote / 8; // a 32nd note
    } // namespace

    std::vector<std::byte> writeMidiGroove (const Groove& groove, double bpm)
    {
        const auto ticks = [] (std::int64_t value)
        { return static_cast<double> (value); };

        juce::MidiMessageSequence track;

        if (! groove.name.empty())
            track.addEvent (juce::MidiMessage::textMetaEvent (3, groove.name).withTimeStamp (0.0)); // track name

        const auto microsecondsPerQuarter = static_cast<int> (std::lround (60'000'000.0 / std::clamp (bpm, minBpm, maxBpm)));
        track.addEvent (juce::MidiMessage::tempoMetaEvent (microsecondsPerQuarter).withTimeStamp (0.0));
        track.addEvent (juce::MidiMessage::timeSignatureMetaEvent (groove.timeSignature.numerator, groove.timeSignature.denominator).withTimeStamp (0.0));

        for (const auto& hit : groove.hits)
        {
            const auto velocity = static_cast<juce::uint8> (std::clamp (hit.velocity, 1, 127));
            const auto end = std::min (hit.tick + noteLength, groove.lengthInTicks);
            track.addEvent (juce::MidiMessage::noteOn (drumChannel, hit.note, velocity).withTimeStamp (ticks (hit.tick)));
            track.addEvent (juce::MidiMessage::noteOff (drumChannel, hit.note).withTimeStamp (ticks (end)));
        }

        track.addEvent (juce::MidiMessage::endOfTrack().withTimeStamp (ticks (groove.lengthInTicks)));
        track.sort();

        juce::MidiFile file;
        file.setTicksPerQuarterNote (static_cast<int> (ticksPerQuarterNote));
        file.addTrack (track);

        juce::MemoryOutputStream stream;
        file.writeTo (stream);

        const auto* const data = static_cast<const std::byte*> (stream.getData());
        return { data, data + stream.getDataSize() };
    }
} // namespace dc
