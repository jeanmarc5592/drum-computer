#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <juce_audio_basics/juce_audio_basics.h>

using namespace dc;
using Catch::Approx;

namespace
{
    Groove sampleGroove()
    {
        Groove groove;
        groove.name = "mine";
        groove.timeSignature = { .numerator = 7, .denominator = 8 };
        groove.lengthInTicks = 2 * ticksPerBar (groove.timeSignature);
        groove.hits = { { .tick = 0, .note = 36, .velocity = 127 },
                        { .tick = 0, .note = 42, .velocity = 90 },
                        { .tick = 333, .note = 38, .velocity = 1 }, // off the grid
                        { .tick = groove.lengthInTicks - 10, .note = 49, .velocity = 64 } }; // note-off would pass the end
        return groove;
    }

    juce::MidiFile parse (const std::vector<std::byte>& bytes)
    {
        juce::MemoryInputStream stream (bytes.data(), bytes.size(), false);
        juce::MidiFile file;
        REQUIRE (file.readFrom (stream, true));
        return file;
    }
} // namespace

TEST_CASE ("writeMidiGroove round-trips through readMidiGroove", "[sequencer][midi]")
{
    const auto original = sampleGroove();
    const auto bytes = writeMidiGroove (original, 97.0);

    const auto read = readMidiGroove (bytes, "mine");
    REQUIRE (read.groove.has_value());
    const auto groove = read.groove.value_or (Groove {});

    CHECK (read.warnings.empty());
    CHECK (groove.bpm == Approx (97.0).margin (0.01));
    CHECK (groove.timeSignature.numerator == 7);
    CHECK (groove.timeSignature.denominator == 8);
    CHECK (groove.lengthInTicks == original.lengthInTicks);
    REQUIRE (groove.hits.size() == original.hits.size());

    for (std::size_t i = 0; i < groove.hits.size(); ++i)
    {
        INFO ("hit " << i);
        CHECK (groove.hits[i].tick == original.hits[i].tick);
        CHECK (groove.hits[i].note == original.hits[i].note);
        CHECK (groove.hits[i].velocity == original.hits[i].velocity);
    }
}

TEST_CASE ("writeMidiGroove writes channel 10 at 960 ticks per quarter note", "[sequencer][midi]")
{
    const auto file = parse (writeMidiGroove (sampleGroove(), 120.0));

    CHECK (file.getTimeFormat() == ticksPerQuarterNote);

    int noteOns = 0;
    int noteOffs = 0;
    double lastEvent = 0.0;

    for (int track = 0; track < file.getNumTracks(); ++track)
        for (const auto* event : *file.getTrack (track))
        {
            const auto& message = event->message;
            lastEvent = std::max (lastEvent, message.getTimeStamp());

            if (message.isNoteOn())
            {
                ++noteOns;
                CHECK (message.getChannel() == 10);
            }
            else if (message.isNoteOff())
            {
                ++noteOffs;
                CHECK (message.getChannel() == 10);
            }
        }

    CHECK (noteOns == 4);
    CHECK (noteOffs == 4);
    CHECK (lastEvent <= static_cast<double> (sampleGroove().lengthInTicks)); // nothing after the end
}

TEST_CASE ("writeMidiGroove ends a note a 32nd note after the hit", "[sequencer][midi]")
{
    Groove groove;
    groove.lengthInTicks = ticksPerBar ({});
    groove.hits = { { .tick = 480, .note = 38, .velocity = 100 } };

    const auto file = parse (writeMidiGroove (groove, 120.0));
    std::optional<double> noteOff;

    for (int track = 0; track < file.getNumTracks(); ++track)
        for (const auto* event : *file.getTrack (track))
            if (event->message.isNoteOff())
                noteOff = event->message.getTimeStamp();

    CHECK (noteOff == std::optional { 480.0 + static_cast<double> (ticksPerQuarterNote) / 8.0 });
}
