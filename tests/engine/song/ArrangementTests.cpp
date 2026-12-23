#include <catch2/catch_test_macros.hpp>
#include <dc/engine/song/Arrangement.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace dc;

namespace
{
    constexpr TimeSignature fourFour { .numerator = 4, .denominator = 4 };
    constexpr TimeSignature sevenEight { .numerator = 7, .denominator = 8 };
    constexpr std::int64_t barOfFourFour = 4 * ticksPerQuarterNote; // 3840
    constexpr std::int64_t barOfSevenEight = 7 * ticksPerQuarterNote / 2; // 3360

    Groove makeGroove (TimeSignature timeSignature, std::int64_t bars, std::vector<GrooveHit> hits)
    {
        Groove groove;
        groove.name = "groove";
        groove.timeSignature = timeSignature;
        groove.lengthInTicks = bars * ticksPerBar (timeSignature);
        groove.hits = std::move (hits);
        return groove;
    }

    SongClip makeClip (std::int64_t startBar, std::int64_t lengthBars, Groove groove)
    {
        return { .startBar = startBar, .lengthBars = lengthBars, .groove = std::move (groove), .fill = std::nullopt, .crashOnDownbeat = false };
    }

    Arrangement arrange (const SongDescription& song)
    {
        const auto result = arrangeSong (song);
        INFO (result.error.value_or (""));
        REQUIRE (result.arrangement.has_value());
        return result.arrangement.value_or (Arrangement {});
    }

    std::string errorOf (const SongDescription& song)
    {
        const auto result = arrangeSong (song);
        CHECK_FALSE (result.arrangement.has_value());
        return result.error.value_or ("");
    }

    std::vector<std::int64_t> ticksOf (const Arrangement& arrangement)
    {
        std::vector<std::int64_t> ticks;
        ticks.reserve (arrangement.hits.size());
        for (const auto& hit : arrangement.hits)
            ticks.push_back (hit.tick);
        return ticks;
    }
} // namespace

TEST_CASE ("arrangeSong turns an empty song into an empty arrangement in 4/4", "[song]")
{
    const auto arrangement = arrange ({});

    CHECK (arrangement.hits.empty());
    CHECK (arrangement.lengthInBars == 0);
    CHECK (arrangement.lengthInTicks == 0);
    REQUIRE (arrangement.meterChanges.size() == 1);
    CHECK (arrangement.meterChanges[0].bar == 0);
    CHECK (arrangement.meterChanges[0].tick == 0);
    CHECK (arrangement.meterChanges[0].timeSignature == fourFour);
}

TEST_CASE ("arrangeSong places a clip's hits at the clip's start", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (2, 1, makeGroove (fourFour, 1, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 960, .note = 38, .velocity = 90 } })));

    const auto arrangement = arrange (song);

    REQUIRE (arrangement.hits.size() == 2);
    CHECK (arrangement.hits[0].tick == 2 * barOfFourFour);
    CHECK (arrangement.hits[0].note == 36);
    CHECK (arrangement.hits[0].velocity == 100);
    CHECK (arrangement.hits[1].tick == 2 * barOfFourFour + 960);
    CHECK (arrangement.hits[1].note == 38);
    CHECK (arrangement.hits[1].velocity == 90);
    CHECK (arrangement.lengthInBars == 3);
    CHECK (arrangement.lengthInTicks == 3 * barOfFourFour);
}

TEST_CASE ("arrangeSong loops a groove until the clip is full", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 3, makeGroove (fourFour, 1, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 1920, .note = 38, .velocity = 100 } })));

    const auto arrangement = arrange (song);

    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { 0, 1920, 3840, 5760, 7680, 9600 });
}

TEST_CASE ("arrangeSong cuts the last pass at the clip's end", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 3, makeGroove (fourFour, 2, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = barOfFourFour, .note = 38, .velocity = 100 } })));

    const auto arrangement = arrange (song);

    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { 0, barOfFourFour, 2 * barOfFourFour });
    CHECK (arrangement.lengthInBars == 3);
}

TEST_CASE ("arrangeSong keeps the hits sorted by tick across clips", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 1, makeGroove (fourFour, 1, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 0, .note = 42, .velocity = 80 }, { .tick = 3000, .note = 38, .velocity = 100 } })));
    song.clips.push_back (makeClip (1, 2, makeGroove (fourFour, 1, { { .tick = 10, .note = 46, .velocity = 70 } })));

    const auto arrangement = arrange (song);

    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { 0, 0, 3000, barOfFourFour + 10, 2 * barOfFourFour + 10 });
    REQUIRE (arrangement.hits.size() == 5);
    CHECK (arrangement.hits[1].note == 42);
}

TEST_CASE ("arrangeSong builds the time signature map from the clips", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 2, makeGroove (fourFour, 1, {})));
    song.clips.push_back (makeClip (2, 2, makeGroove (sevenEight, 1, {})));
    // Bar 4 is a gap: it keeps 7/8, so the next 7/8 clip starts no new entry.
    song.clips.push_back (makeClip (5, 1, makeGroove (sevenEight, 1, { { .tick = 480, .note = 38, .velocity = 100 } })));

    const auto arrangement = arrange (song);

    REQUIRE (arrangement.meterChanges.size() == 2);
    CHECK (arrangement.meterChanges[0].bar == 0);
    CHECK (arrangement.meterChanges[0].timeSignature == fourFour);
    CHECK (arrangement.meterChanges[1].bar == 2);
    CHECK (arrangement.meterChanges[1].tick == 2 * barOfFourFour);
    CHECK (arrangement.meterChanges[1].timeSignature == sevenEight);

    const auto clipStart = 2 * barOfFourFour + 3 * barOfSevenEight;
    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { clipStart + 480 });
    CHECK (arrangement.lengthInBars == 6);
    CHECK (arrangement.lengthInTicks == clipStart + barOfSevenEight);
}

TEST_CASE ("arrangeSong fills a gap at the song's start with 4/4", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (1, 1, makeGroove (sevenEight, 1, { { .tick = 0, .note = 36, .velocity = 100 } })));

    const auto arrangement = arrange (song);

    REQUIRE (arrangement.meterChanges.size() == 2);
    CHECK (arrangement.meterChanges[0].timeSignature == fourFour);
    CHECK (arrangement.meterChanges[1].bar == 1);
    CHECK (arrangement.meterChanges[1].tick == barOfFourFour);
    CHECK (arrangement.meterChanges[1].timeSignature == sevenEight);
    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { barOfFourFour });
}

TEST_CASE ("tickAtBar and barAtTick convert across time signature changes", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 2, makeGroove (fourFour, 1, {})));
    song.clips.push_back (makeClip (2, 2, makeGroove (sevenEight, 1, {})));
    const auto arrangement = arrange (song);

    CHECK (tickAtBar (arrangement, 0) == 0);
    CHECK (tickAtBar (arrangement, 2) == 2 * barOfFourFour);
    CHECK (tickAtBar (arrangement, 3) == 2 * barOfFourFour + barOfSevenEight);
    // Past the end the last time signature goes on.
    CHECK (tickAtBar (arrangement, 6) == 2 * barOfFourFour + 4 * barOfSevenEight);

    CHECK (barAtTick (arrangement, 0) == 0);
    CHECK (barAtTick (arrangement, barOfFourFour - 1) == 0);
    CHECK (barAtTick (arrangement, barOfFourFour) == 1);
    CHECK (barAtTick (arrangement, 2 * barOfFourFour + barOfSevenEight - 1) == 2);
    CHECK (barAtTick (arrangement, 2 * barOfFourFour + barOfSevenEight) == 3);
    CHECK (barAtTick (arrangement, 2 * barOfFourFour + 4 * barOfSevenEight) == 6);

    CHECK (meterChangeAtTick (arrangement, -5).bar == 0);
    CHECK (meterChangeAtTick (arrangement, 2 * barOfFourFour - 1).timeSignature == fourFour);
    CHECK (meterChangeAtTick (arrangement, 2 * barOfFourFour).bar == 2);
    CHECK (meterChangeAtTick (arrangement, 1'000'000).timeSignature == sevenEight);

    CHECK (timeSignatureAtBar (arrangement, 1) == fourFour);
    CHECK (timeSignatureAtBar (arrangement, 2) == sevenEight);
    CHECK (timeSignatureAtBar (arrangement, 9) == sevenEight);
}

TEST_CASE ("arrangeSong refuses clips that overlap or are out of order", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 2, makeGroove (fourFour, 1, {})));
    song.clips.push_back (makeClip (1, 1, makeGroove (fourFour, 1, {})));
    CHECK (errorOf (song) == "The clip at bar 2 overlaps the clip before it.");

    song.clips[1].startBar = 4;
    std::swap (song.clips[0], song.clips[1]);
    CHECK (errorOf (song) == "The clip at bar 1 overlaps the clip before it.");
}

TEST_CASE ("arrangeSong refuses clips with an invalid position or length", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (-1, 1, makeGroove (fourFour, 1, {})));
    CHECK (errorOf (song) == "A clip starts before the song.");

    song.clips[0] = makeClip (0, 0, makeGroove (fourFour, 1, {}));
    CHECK (errorOf (song) == "The clip at bar 1 must be 1 to 256 bars long.");

    song.clips[0] = makeClip (0, maxClipBars + 1, makeGroove (fourFour, 1, {}));
    CHECK (errorOf (song) == "The clip at bar 1 must be 1 to 256 bars long.");

    song.clips[0] = makeClip (maxSongBars - 1, 2, makeGroove (fourFour, 1, {}));
    CHECK (errorOf (song) == "The song is longer than 1000 bars.");

    song.clips[0] = makeClip (maxSongBars - 1, 1, makeGroove (fourFour, 1, {}));
    CHECK (arrangeSong (song).arrangement.has_value());
}

TEST_CASE ("arrangeSong refuses invalid grooves", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 1, makeGroove ({ .numerator = 5, .denominator = 3 }, 1, {})));
    CHECK (errorOf (song) == "The groove of the clip at bar 1 has an unsupported time signature.");

    auto empty = makeGroove (fourFour, 1, {});
    empty.lengthInTicks = 0;
    song.clips[0] = makeClip (0, 1, empty);
    CHECK (errorOf (song) == "The groove of the clip at bar 1 must be whole bars long.");

    auto partial = makeGroove (fourFour, 1, {});
    partial.lengthInTicks = barOfFourFour + 1;
    song.clips[0] = makeClip (0, 1, partial);
    CHECK (errorOf (song) == "The groove of the clip at bar 1 must be whole bars long.");

    song.clips[0] = makeClip (0, 1, makeGroove (fourFour, 1, { { .tick = barOfFourFour, .note = 36, .velocity = 100 } }));
    CHECK (errorOf (song) == "The groove of the clip at bar 1 has a hit outside its length.");
}

TEST_CASE ("arrangeSong refuses songs with too many hits", "[song]")
{
    // 448 hits per bar (64 positions × 7 pads): 768 bars stay under the limit, 968 bars pass it.
    std::vector<GrooveHit> hits;
    hits.reserve (std::size_t { 64 } * 7);
    for (std::int64_t i = 0; i < 64; ++i)
        for (int note = 0; note < 7; ++note)
            hits.push_back ({ .tick = i * 60, .note = 36 + note, .velocity = 100 });

    SongDescription song;
    song.clips.push_back (makeClip (0, maxClipBars, makeGroove (fourFour, 1, hits)));
    song.clips.push_back (makeClip (maxClipBars, maxClipBars, makeGroove (fourFour, 1, hits)));
    song.clips.push_back (makeClip (2 * maxClipBars, maxClipBars, makeGroove (fourFour, 1, hits)));
    CHECK (arrangeSong (song).arrangement.has_value()); // 768 bars × 448 hits = 344 064

    song.clips.push_back (makeClip (3 * maxClipBars, 200, makeGroove (fourFour, 1, hits)));
    CHECK (errorOf (song) == "The song has more than 400000 hits.");
}

TEST_CASE ("arrangeSong puts a fill in place of the clip's last bars", "[song]")
{
    auto clip = makeClip (0, 4, makeGroove (fourFour, 1, { { .tick = 0, .note = 36, .velocity = 100 } }));
    clip.fill = makeGroove (fourFour, 1, { { .tick = 0, .note = 45, .velocity = 110 }, { .tick = 1920, .note = 43, .velocity = 120 } });
    SongDescription song;
    song.clips.push_back (clip);

    const auto arrangement = arrange (song);

    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { 0, barOfFourFour, 2 * barOfFourFour, 3 * barOfFourFour, 3 * barOfFourFour + 1920 });
    REQUIRE (arrangement.hits.size() == 5);
    CHECK (arrangement.hits[3].note == 45);
    CHECK (arrangement.hits[3].velocity == 110);
    CHECK (arrangement.hits[4].note == 43);
    CHECK (arrangement.lengthInBars == 4);
}

TEST_CASE ("arrangeSong cuts the groove where a longer fill starts", "[song]")
{
    auto clip = makeClip (1, 3, makeGroove (fourFour, 2, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = barOfFourFour, .note = 38, .velocity = 100 } }));
    clip.fill = makeGroove (fourFour, 2, { { .tick = barOfFourFour, .note = 45, .velocity = 100 } });
    SongDescription song;
    song.clips.push_back (clip);

    const auto arrangement = arrange (song);

    // One bar of the groove, then the two-bar fill.
    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { barOfFourFour, 3 * barOfFourFour });
    REQUIRE (arrangement.hits.size() == 2);
    CHECK (arrangement.hits[1].note == 45);
}

TEST_CASE ("arrangeSong refuses fills that do not fit the clip", "[song]")
{
    auto clip = makeClip (0, 2, makeGroove (fourFour, 1, {}));
    clip.fill = makeGroove (fourFour, 2, {});
    SongDescription song;
    song.clips.push_back (clip);
    CHECK (errorOf (song) == "The fill of the clip at bar 1 must be shorter than the clip.");

    song.clips[0].fill = makeGroove (sevenEight, 1, {});
    CHECK (errorOf (song) == "The fill of the clip at bar 1 must have the time signature of its groove.");

    song.clips[0].fill = makeGroove (fourFour, 1, { { .tick = -1, .note = 45, .velocity = 100 } });
    CHECK (errorOf (song) == "The fill of the clip at bar 1 has a hit outside its length.");
}

TEST_CASE ("arrangeSong adds a crash on the clip's downbeat", "[song]")
{
    auto clip = makeClip (2, 2, makeGroove (fourFour, 1, { { .tick = 0, .note = 36, .velocity = 100 }, { .tick = 0, .note = 42, .velocity = 80 } }));
    clip.crashOnDownbeat = true;
    SongDescription song;
    song.clips.push_back (clip);

    const auto arrangement = arrange (song);

    // Only on the clip's first beat, not on every pass.
    CHECK (ticksOf (arrangement) == std::vector<std::int64_t> { 2 * barOfFourFour, 2 * barOfFourFour, 2 * barOfFourFour, 3 * barOfFourFour, 3 * barOfFourFour });
    REQUIRE (arrangement.hits.size() == 5);
    CHECK (arrangement.hits[0].note == 49);
    CHECK (arrangement.hits[0].velocity == downbeatCrashVelocity);
    CHECK (arrangement.hits[1].note == 36);
    CHECK (arrangement.hits[2].note == 42);
}

TEST_CASE ("arrangeSong adds no crash where the clip already has one", "[song]")
{
    for (const int crashNote : { 49, 57 })
    {
        INFO ("crash note " << crashNote);
        auto clip = makeClip (0, 1, makeGroove (fourFour, 1, { { .tick = 0, .note = crashNote, .velocity = 90 } }));
        clip.crashOnDownbeat = true;
        SongDescription song;
        song.clips.push_back (clip);

        const auto arrangement = arrange (song);

        REQUIRE (arrangement.hits.size() == 1);
        CHECK (arrangement.hits[0].velocity == 90);
    }
}

TEST_CASE ("a new song has 120 BPM from bar 1", "[song]")
{
    const auto arrangement = arrange ({});

    REQUIRE (arrangement.tempoChanges.size() == 1);
    CHECK (arrangement.tempoChanges[0].tick == 0);
    CHECK (arrangement.tempoChanges[0].bpm == 120.0);
}

TEST_CASE ("arrangeSong builds the tempo map in ticks across time signature changes", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 2, makeGroove (fourFour, 1, {})));
    song.clips.push_back (makeClip (2, 2, makeGroove (sevenEight, 1, {})));
    song.tempoChanges = { { .bar = 0, .bpm = 168.0 }, { .bar = 3, .bpm = 140.0 }, { .bar = 6, .bpm = 90.5 } };

    const auto arrangement = arrange (song);

    REQUIRE (arrangement.tempoChanges.size() == 3);
    CHECK (arrangement.tempoChanges[0].tick == 0);
    CHECK (arrangement.tempoChanges[0].bpm == 168.0);
    CHECK (arrangement.tempoChanges[1].tick == 2 * barOfFourFour + barOfSevenEight);
    CHECK (arrangement.tempoChanges[1].bpm == 140.0);
    // Past the song's end, as the time signature map goes on.
    CHECK (arrangement.tempoChanges[2].tick == 2 * barOfFourFour + 4 * barOfSevenEight);

    CHECK (tempoAtTick (arrangement, 0) == 168.0);
    CHECK (tempoAtTick (arrangement, arrangement.tempoChanges[1].tick - 1) == 168.0);
    CHECK (tempoAtTick (arrangement, arrangement.tempoChanges[1].tick) == 140.0);
    CHECK (tempoAtTick (arrangement, 1'000'000) == 90.5);
}

TEST_CASE ("arrangeSong refuses invalid tempo changes", "[song]")
{
    SongDescription song;

    song.tempoChanges.clear();
    CHECK (errorOf (song) == "The song needs a tempo at bar 1.");

    song.tempoChanges = { { .bar = 1, .bpm = 120.0 } };
    CHECK (errorOf (song) == "The song needs a tempo at bar 1.");

    song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 4, .bpm = 130.0 }, { .bar = 4, .bpm = 140.0 } };
    CHECK (errorOf (song) == "The tempo changes must be sorted, at most one per bar.");

    song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 4, .bpm = 130.0 }, { .bar = 2, .bpm = 140.0 } };
    CHECK (errorOf (song) == "The tempo changes must be sorted, at most one per bar.");

    song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = 3, .bpm = maxBpm + 1.0 } };
    CHECK (errorOf (song) == "The tempo at bar 4 must be 20 to 300 BPM.");

    song.tempoChanges = { { .bar = 0, .bpm = minBpm - 0.5 } };
    CHECK (errorOf (song) == "The tempo at bar 1 must be 20 to 300 BPM.");

    song.tempoChanges = { { .bar = 0, .bpm = 120.0 }, { .bar = maxSongBars, .bpm = 130.0 } };
    CHECK (errorOf (song) == "The tempo change at bar 1001 is past the song's limit.");
}

TEST_CASE ("arrangeSong refuses more than 500 tempo changes", "[song]")
{
    SongDescription song;
    song.tempoChanges.clear();
    song.tempoChanges.reserve (maxTempoChanges + 1);
    for (std::int64_t bar = 0; std::cmp_less (bar, maxTempoChanges); ++bar)
        song.tempoChanges.push_back ({ .bar = bar, .bpm = 100.0 + static_cast<double> (bar % 50) });
    CHECK (arrangeSong (song).arrangement.has_value());

    song.tempoChanges.push_back ({ .bar = static_cast<std::int64_t> (maxTempoChanges), .bpm = 120.0 });
    CHECK (errorOf (song) == "The song has more than 500 tempo changes.");
}

TEST_CASE ("arrangeSong loops the whole song unless a loop range is set", "[song]")
{
    SongDescription song;
    song.clips.push_back (makeClip (0, 2, makeGroove (fourFour, 1, {})));
    song.clips.push_back (makeClip (2, 2, makeGroove (sevenEight, 1, {})));

    auto arrangement = arrange (song);
    CHECK (arrangement.loopStartTick == 0);
    CHECK (arrangement.loopEndTick == arrangement.lengthInTicks);

    song.loopRange = BarRange { .startBar = 1, .endBar = 3 };
    arrangement = arrange (song);
    CHECK (arrangement.loopStartTick == barOfFourFour);
    CHECK (arrangement.loopEndTick == 2 * barOfFourFour + barOfSevenEight);

    // A loop range may reach past the song's end: the bars there are silent.
    song.loopRange = BarRange { .startBar = 3, .endBar = 6 };
    arrangement = arrange (song);
    CHECK (arrangement.loopEndTick == 2 * barOfFourFour + 4 * barOfSevenEight);
}

TEST_CASE ("arrangeSong refuses invalid loop ranges", "[song]")
{
    SongDescription song;
    song.loopRange = BarRange { .startBar = 2, .endBar = 2 };
    CHECK (errorOf (song) == "The loop range must start before it ends, within 1000 bars.");

    song.loopRange = BarRange { .startBar = -1, .endBar = 2 };
    CHECK (errorOf (song) == "The loop range must start before it ends, within 1000 bars.");

    song.loopRange = BarRange { .startBar = 0, .endBar = maxSongBars + 1 };
    CHECK (errorOf (song) == "The loop range must start before it ends, within 1000 bars.");

    song.loopRange = BarRange { .startBar = 0, .endBar = maxSongBars };
    CHECK (arrangeSong (song).arrangement.has_value());
}
