#pragma once

#include <dc/engine/sfz/SfzParser.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dc::sfz
{
    /** Reads a file given by a path relative to the kit folder (the folder of the root .sfz file),
        with '/' as separator. Returns nullopt if the file cannot be read. */
    using FileReader = std::function<std::optional<std::string> (const std::string& path)>;

    struct PreprocessResult
    {
        std::vector<SourceLine> lines;
        std::vector<Diagnostic> warnings;
        std::optional<Diagnostic> error; // set when preprocessing stopped
    };

    inline constexpr int maxIncludeDepth = 16;

    /** Resolves #define and #include. Directive lines become empty lines so that line numbers stay
        stable; included lines keep the location of the file they come from. Include paths are
        relative to the kit folder, as in sfizz. */
    [[nodiscard]] PreprocessResult preprocess (std::string_view text, const std::string& file, const FileReader& readFile);
} // namespace dc::sfz
