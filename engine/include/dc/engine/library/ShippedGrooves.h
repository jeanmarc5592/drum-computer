#pragma once

#include <dc/engine/library/GrooveIndex.h>
#include <dc/engine/library/MagentaClip.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dc
{
    /** One clip of grooves/magenta/curation.json. */
    struct CuratedClip
    {
        std::string id;
        std::string file; // the performance, as a path inside the dataset zip
        MagentaClipRange range;
        std::string style;
        std::string part;
    };

    struct MagentaCuration
    {
        std::string dataset; // file name of the zip
        std::string sha256; // of the zip, lowercase hex
        std::vector<CuratedClip> clips;
    };

    struct CurationResult
    {
        std::optional<MagentaCuration> curation;
        std::optional<std::string> error;
    };

    [[nodiscard]] CurationResult readMagentaCuration (std::string_view json);

    /** A generated MIDI file and its index entry. */
    struct GeneratedGroove
    {
        LibraryEntry entry;
        std::vector<std::byte> midi;
    };

    struct GenerateResult
    {
        std::optional<GeneratedGroove> groove;
        std::vector<std::string> warnings;
        std::optional<std::string> error;
    };

    /** The folder of the generated MIDI files inside grooves/. */
    inline constexpr std::string_view generatedMidiFolder = "midi";

    /** Compiles one .groove file (its file name without extension is the id) into MIDI. */
    [[nodiscard]] GenerateResult generateOwnGroove (std::string_view id, std::string_view text);

    /** Cuts one curated clip out of the performance file read from the dataset. */
    [[nodiscard]] GenerateResult generateMagentaClip (const CuratedClip& clip, std::span<const std::byte> performanceFile);
} // namespace dc
