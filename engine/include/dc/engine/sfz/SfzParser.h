#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dc::sfz
{
    struct SourceLocation
    {
        std::string file;
        int line = 0; // one-based
    };

    struct Diagnostic
    {
        SourceLocation location;
        std::string message;
    };

    struct SourceLine
    {
        std::string text;
        SourceLocation location;
    };

    enum class HeaderType : std::uint8_t
    {
        control,
        global,
        master,
        group,
        region,
        unsupported
    };

    struct Opcode
    {
        std::string name;
        std::string value;
        SourceLocation location;
    };

    struct Section
    {
        HeaderType type = HeaderType::unsupported;
        std::string name;
        SourceLocation location;
        std::vector<Opcode> opcodes;
    };

    struct ParseResult
    {
        std::vector<Section> sections;
        std::vector<Diagnostic> warnings;
        std::optional<Diagnostic> error; // set when parsing stopped
    };

    /** Splits text into lines (LF or CRLF) and tags each with its file and one-based line number. */
    [[nodiscard]] std::vector<SourceLine> splitLines (std::string_view text, const std::string& file);

    /** Parses SFZ lines (after preprocessing) into header sections with their opcodes. */
    [[nodiscard]] ParseResult parse (const std::vector<SourceLine>& lines);

    /** Convenience overload for text without a file name. */
    [[nodiscard]] ParseResult parse (std::string_view text);
} // namespace dc::sfz
