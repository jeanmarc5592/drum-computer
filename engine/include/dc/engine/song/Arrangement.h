#pragma once

#include <dc/engine/MusicalTime.h>
#include <dc/engine/sequencer/Groove.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    /** Limits for one song (docs/PLAN_M5.md). */
    inline constexpr std::int64_t maxSongBars = 1000;
    inline constexpr std::int64_t maxClipBars = 256;
    inline constexpr std::size_t maxSongHits = 400000;
    inline constexpr std::size_t maxTempoChanges = 500;

    /** The crash that "crash on the downbeat" adds: crash 1 at this velocity. */
    inline constexpr int downbeatCrashNote = 49;
    inline constexpr int downbeatCrashVelocity = 115;

    /** A clip on the song's timeline: its own copy of a groove, looped until lengthBars is full. */
    struct SongClip
    {
        std::int64_t startBar = 0; // zero-based
        std::int64_t lengthBars = 1;
        Groove groove;
        std::optional<Groove> fill; // replaces the clip's last bars; shorter than the clip, same time signature
        bool crashOnDownbeat = false; // adds a crash on the first tick unless the clip has one there
    };

    /** The song's tempo from a bar on, until the next change. Changes are sudden, without ramps. */
    struct TempoChange
    {
        std::int64_t bar = 0; // zero-based
        double bpm = 120.0; // minBpm … maxBpm
    };

    /** A range of bars: startBar up to, not including, endBar. */
    struct BarRange
    {
        std::int64_t startBar = 0;
        std::int64_t endBar = 1;
    };

    /** What the arranger sends to the engine. Clips are sorted by startBar and never overlap;
        tempo changes are sorted by bar, one per bar at most, and the first is at bar 0. */
    struct SongDescription
    {
        std::vector<SongClip> clips;
        std::vector<TempoChange> tempoChanges { TempoChange {} };
        std::optional<BarRange> loopRange; // the whole song when empty
    };

    /** A time signature that starts at a bar and lasts until the next change. */
    struct MeterChange
    {
        std::int64_t bar = 0;
        std::int64_t tick = 0;
        TimeSignature timeSignature;
    };

    /** A tempo that starts at a tick and lasts until the next one. */
    struct TempoSegment
    {
        std::int64_t tick = 0;
        double bpm = 120.0;
    };

    /** A song expanded into one timeline: every hit in ticks from the song's start, the time
        signature map and the tempo map. Immutable once built. */
    struct Arrangement
    {
        std::vector<GrooveHit> hits; // sorted by tick
        std::vector<MeterChange> meterChanges; // sorted by bar; the first is at bar 0
        std::vector<TempoSegment> tempoChanges; // sorted by tick; the first is at tick 0
        std::int64_t lengthInBars = 0;
        std::int64_t lengthInTicks = 0;
        std::int64_t loopStartTick = 0; // what loop on repeats: the loop range, or the whole song
        std::int64_t loopEndTick = 0;
    };

    struct ArrangeResult
    {
        std::optional<Arrangement> arrangement;
        std::optional<std::string> error; // set when arrangement is empty
    };

    /** Expands a song (see docs/PLAN_M5.md, "Playback"): clips loop their groove and are cut at
        their end, gaps stay empty and keep the time signature of the clip before them (4/4 at
        the song's start), and tempo changes move from bars to ticks. Songs over the limits are
        refused. */
    [[nodiscard]] ArrangeResult arrangeSong (const SongDescription& song);

    /** The tick at which a bar starts. Bars past the song's end continue in its last time signature. */
    [[nodiscard]] std::int64_t tickAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept;

    /** The bar that contains a tick (ticks from 0). */
    [[nodiscard]] std::int64_t barAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept;

    /** The time signature change in force at a tick; ticks before 0 get the first one. */
    [[nodiscard]] const MeterChange& meterChangeAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept;

    /** The tempo in force at a tick (ticks from 0). */
    [[nodiscard]] double tempoAtTick (const Arrangement& arrangement, std::int64_t tick) noexcept;

    [[nodiscard]] TimeSignature timeSignatureAtBar (const Arrangement& arrangement, std::int64_t bar) noexcept;
} // namespace dc
