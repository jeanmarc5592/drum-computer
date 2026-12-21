#include <dc/engine/sfz/SfzParser.h>

#include <cctype>

namespace dc::sfz
{
    namespace
    {
        bool isSpace (char c) noexcept
        {
            return std::isspace (static_cast<unsigned char> (c)) != 0;
        }

        bool isNameChar (char c) noexcept
        {
            return std::isalnum (static_cast<unsigned char> (c)) != 0 || c == '_' || c == '$';
        }

        bool startsWith (std::string_view text, std::size_t pos, std::string_view prefix) noexcept
        {
            return pos <= text.size() && text.size() - pos >= prefix.size()
                   && std::string_view (text.data() + pos, prefix.size()) == prefix;
        }

        std::string_view trim (std::string_view text) noexcept
        {
            while (! text.empty() && isSpace (text.front()))
                text.remove_prefix (1);

            while (! text.empty() && isSpace (text.back()))
                text.remove_suffix (1);

            return text;
        }

        HeaderType headerTypeFromName (std::string_view name) noexcept
        {
            if (name == "control")
                return HeaderType::control;
            if (name == "global")
                return HeaderType::global;
            if (name == "master")
                return HeaderType::master;
            if (name == "group")
                return HeaderType::group;
            if (name == "region")
                return HeaderType::region;
            return HeaderType::unsupported;
        }

        /** True if the text at pos is optional whitespace followed by `name=`. */
        bool opcodeStartsAt (std::string_view text, std::size_t pos) noexcept
        {
            while (pos < text.size() && isSpace (text[pos]))
                ++pos;

            const auto nameStart = pos;

            while (pos < text.size() && isNameChar (text[pos]))
                ++pos;

            return pos > nameStart && pos < text.size() && text[pos] == '=';
        }

        /** A value runs until the end of the line, a header, a comment or the next opcode. */
        std::size_t findValueEnd (std::string_view text, std::size_t pos) noexcept
        {
            for (; pos < text.size(); ++pos)
            {
                if (text[pos] == '<' || startsWith (text, pos, "//") || startsWith (text, pos, "/*"))
                    return pos;

                if (isSpace (text[pos]) && opcodeStartsAt (text, pos))
                    return pos;
            }

            return pos;
        }

        class Parser
        {
        public:
            ParseResult run (const std::vector<SourceLine>& lines)
            {
                for (const auto& line : lines)
                {
                    parseLine (line);

                    if (result.error.has_value())
                        return std::move (result);
                }

                if (inBlockComment)
                    result.error = Diagnostic { .location = blockCommentStart, .message = "unterminated block comment" };

                return std::move (result);
            }

        private:
            ParseResult result;
            bool inBlockComment = false;
            SourceLocation blockCommentStart;

            void parseLine (const SourceLine& line)
            {
                const std::string_view text = line.text;
                std::size_t pos = 0;

                while (pos < text.size())
                {
                    if (inBlockComment)
                    {
                        const auto end = text.find ("*/", pos);

                        if (end == std::string_view::npos)
                            return;

                        inBlockComment = false;
                        pos = end + 2;
                        continue;
                    }

                    if (isSpace (text[pos]))
                    {
                        ++pos;
                        continue;
                    }

                    if (startsWith (text, pos, "//"))
                        return;

                    if (startsWith (text, pos, "/*"))
                    {
                        inBlockComment = true;
                        blockCommentStart = line.location;
                        pos += 2;
                        continue;
                    }

                    pos = text[pos] == '<' ? parseHeader (text, pos, line.location)
                                           : parseOpcode (text, pos, line.location);

                    if (result.error.has_value())
                        return;
                }
            }

            std::size_t parseHeader (std::string_view text, std::size_t pos, const SourceLocation& location)
            {
                const auto end = text.find ('>', pos);

                if (end == std::string_view::npos)
                {
                    result.error = Diagnostic { .location = location, .message = "unterminated header" };
                    return text.size();
                }

                Section section;
                section.name = std::string (text.substr (pos + 1, end - pos - 1));
                section.type = headerTypeFromName (section.name);
                section.location = location;

                if (section.type == HeaderType::unsupported)
                    result.warnings.push_back ({ .location = location, .message = "unsupported header <" + section.name + ">, its opcodes are ignored" });

                result.sections.push_back (std::move (section));
                return end + 1;
            }

            std::size_t parseOpcode (std::string_view text, std::size_t pos, const SourceLocation& location)
            {
                const auto nameStart = pos;

                while (pos < text.size() && isNameChar (text[pos]))
                    ++pos;

                if (pos == nameStart || pos >= text.size() || text[pos] != '=')
                {
                    while (pos < text.size() && ! isSpace (text[pos]) && text[pos] != '<')
                        ++pos;

                    result.warnings.push_back ({ .location = location, .message = "unexpected text '" + std::string (text.substr (nameStart, pos - nameStart)) + "'" });
                    return pos;
                }

                const auto name = text.substr (nameStart, pos - nameStart);
                const auto valueStart = pos + 1;
                const auto valueEnd = findValueEnd (text, valueStart);

                if (result.sections.empty())
                {
                    result.warnings.push_back ({ .location = location, .message = "opcode '" + std::string (name) + "' before the first header is ignored" });
                    return valueEnd;
                }

                result.sections.back().opcodes.push_back ({ .name = std::string (name),
                                                            .value = std::string (trim (text.substr (valueStart, valueEnd - valueStart))),
                                                            .location = location });
                return valueEnd;
            }
        };
    } // namespace

    std::vector<SourceLine> splitLines (std::string_view text, const std::string& file)
    {
        std::vector<SourceLine> lines;
        int lineNumber = 0;

        while (! text.empty())
        {
            const auto end = text.find ('\n');
            auto line = text.substr (0, end);

            if (! line.empty() && line.back() == '\r')
                line.remove_suffix (1);

            lines.push_back ({ .text = std::string (line), .location = { .file = file, .line = ++lineNumber } });

            if (end == std::string_view::npos)
                break;

            text.remove_prefix (end + 1);
        }

        return lines;
    }

    ParseResult parse (const std::vector<SourceLine>& lines)
    {
        return Parser().run (lines);
    }

    ParseResult parse (std::string_view text)
    {
        return parse (splitLines (text, {}));
    }
} // namespace dc::sfz
