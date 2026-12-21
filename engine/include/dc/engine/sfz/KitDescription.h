#pragma once

#include <dc/engine/sfz/SfzParser.h>
#include <dc/engine/sfz/SfzPreprocessor.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dc::sfz
{
    enum class OffMode : std::uint8_t
    {
        fast, // choked voices fade out within a few milliseconds
        normal // choked voices use their ampeg_release
    };

    /** The built-in sample that plays nothing. Kits use it for regions that only choke others. */
    inline constexpr std::string_view silentSample = "*silence";

    /** Controller numbers go up to 511: 128 and above are the extended controllers of ARIA and sfizz. */
    inline constexpr int controllerCount = 512;

    struct VelocityCurvePoint
    {
        int velocity = 0;
        float gain = 0.0f;
    };

    /** One region with all inherited opcodes applied. Defaults follow the SFZ specification. */
    struct RegionDescription
    {
        std::string sample; // relative to the kit folder, '/' separators, default_path applied; or silentSample

        int lokey = 0;
        int hikey = 127;
        int pitchKeycenter = 60;
        float pitchKeytrack = 100.0f; // cents per key

        int lovel = 1;
        int hivel = 127;
        float ampVeltrack = 100.0f; // percent
        std::vector<VelocityCurvePoint> ampVelcurve; // sorted by velocity; empty = default curve

        int seqLength = 1;
        int seqPosition = 1;
        float lorand = 0.0f;
        float hirand = 1.0f;

        std::int64_t group = 0;
        std::optional<std::int64_t> offBy;
        OffMode offMode = OffMode::fast;

        float volume = 0.0f; // dB
        float amplitude = 100.0f; // percent; amplitude_onccN at the controller defaults is applied
        float pan = 0.0f; // -100 (left) … 100 (right); pan_onccN at the controller defaults is applied
        float tune = 0.0f; // cents
        int transpose = 0; // semitones
        float ampegRelease = 0.001f; // seconds

        SourceLocation location; // of the <region> header
    };

    struct KitDescription
    {
        std::vector<RegionDescription> regions;
        std::vector<Diagnostic> warnings;
        std::optional<Diagnostic> error;
    };

    /** Parses a MIDI note given as a number (0–127) or a note name such as c4, f#2 or eb-1 (c4 = 60). */
    [[nodiscard]] std::optional<int> parseNoteNumber (std::string_view text);

    /** Applies header inheritance (control → global → master → group → region) to parsed sections. */
    [[nodiscard]] KitDescription resolveKit (const ParseResult& parsed);

    /** Preprocesses, parses and resolves an SFZ file. Warnings of all stages are collected in order. */
    [[nodiscard]] KitDescription readKitDescription (std::string_view text, const std::string& file, const FileReader& readFile);
} // namespace dc::sfz
