#pragma once

#include <dc/engine/MusicalTime.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dc
{
    /** One groove of a library index (docs/PLAN_M4.md, "Library"). */
    struct LibraryEntry
    {
        std::string id; // unique in the library: lowercase letters, digits and dashes
        std::string name;
        std::string style;
        std::string part;
        double bpm = 120.0; // the groove's own tempo
        TimeSignature timeSignature;
        std::int64_t bars = 1;
        std::string source; // "own", "magenta" or "user"
        std::string file; // relative to the library folder, with forward slashes
        std::string origin; // for Magenta clips: the performance in the dataset; empty otherwise

        bool operator== (const LibraryEntry&) const = default;
    };

    /** True for 1–64 characters of a–z, 0–9 and dashes. */
    [[nodiscard]] bool isValidGrooveId (std::string_view id);

    /** True for a relative path inside the library folder: no "..", no leading slash or drive,
        forward slashes only, ending in .mid. */
    [[nodiscard]] bool isSafeLibraryFile (std::string_view file);

    /** The index as JSON text, sorted by style, part, name and id, so the output is stable. */
    [[nodiscard]] std::string writeGrooveIndex (std::vector<LibraryEntry> entries);

    struct GrooveIndexResult
    {
        std::vector<LibraryEntry> entries;
        std::optional<std::string> error; // set when the index is rejected as a whole
    };

    /** Reads an index written by writeGrooveIndex. Every field is checked; an invalid entry or a
        duplicate id rejects the whole index. */
    [[nodiscard]] GrooveIndexResult readGrooveIndex (std::string_view json);
} // namespace dc
