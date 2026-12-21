#pragma once

// The fixed General MIDI pads of M1. The UI mirror is ui/src/features/kit/gmPads.ts; both sides
// test their list against the table in docs/PLAN_M1.md.

#include <array>
#include <string_view>

namespace dc
{
    struct GmPad
    {
        std::string_view name;
        int note = 0;
    };

    inline constexpr std::array<GmPad, 12> gmPads { {
        { .name = "Kick", .note = 36 },
        { .name = "Snare", .note = 38 },
        { .name = "Hi-hat closed", .note = 42 },
        { .name = "Hi-hat pedal", .note = 44 },
        { .name = "Hi-hat open", .note = 46 },
        { .name = "Tom 1", .note = 48 },
        { .name = "Tom 2", .note = 45 },
        { .name = "Floor tom", .note = 43 },
        { .name = "Crash 1", .note = 49 },
        { .name = "Crash 2", .note = 57 },
        { .name = "Ride", .note = 51 },
        { .name = "China", .note = 52 },
    } };
} // namespace dc
