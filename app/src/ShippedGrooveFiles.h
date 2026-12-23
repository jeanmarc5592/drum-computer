#pragma once

#include <span>
#include <string_view>

namespace dc::app
{
    /** A file embedded in the app, under its path relative to the folder it came from. */
    struct EmbeddedFile
    {
        std::string_view path;
        std::span<const unsigned char> bytes;
    };

    /** The files of grooves/: library.json and the MIDI files in midi/. CMake writes the definition at
        configure time (cmake/EmbedFiles.cmake). */
    [[nodiscard]] std::span<const EmbeddedFile> shippedGrooveFiles();
} // namespace dc::app
