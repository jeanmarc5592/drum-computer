#include <dc/engine/sfz/SfzPreprocessor.h>

#include <algorithm>
#include <cctype>
#include <utility>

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
            return std::isalnum (static_cast<unsigned char> (c)) != 0 || c == '_';
        }

        std::string_view trimLeft (std::string_view text) noexcept
        {
            while (! text.empty() && isSpace (text.front()))
                text.remove_prefix (1);

            return text;
        }

        std::string_view trim (std::string_view text) noexcept
        {
            text = trimLeft (text);

            while (! text.empty() && isSpace (text.back()))
                text.remove_suffix (1);

            return text;
        }

        std::string normalisePath (std::string_view path)
        {
            std::string result (path);
            std::ranges::replace (result, '\\', '/');
            return result;
        }

        struct Define
        {
            std::string name; // including the leading '$'
            std::string value;
        };

        class Preprocessor
        {
        public:
            explicit Preprocessor (FileReader reader) : readFile (std::move (reader)) {}

            PreprocessResult run (std::string_view text, const std::string& file)
            {
                processFile (text, file, 0);
                return std::move (result);
            }

        private:
            FileReader readFile;
            PreprocessResult result;
            std::vector<Define> defines; // longest name first, so "$AB" wins over "$A"

            void processFile (std::string_view text, const std::string& file, int depth)
            {
                for (const auto& line : splitLines (text, file))
                {
                    if (result.error.has_value())
                        return;

                    processLine (line.text, line.location, depth);
                }
            }

            /** Directives may follow other text and each other on one line, as in
                `<group> #include "a.sfz" #include "b.sfz"`. The text before a directive is emitted
                as a line of its own, so headers keep their place before the included content. */
            void processLine (std::string_view text, const SourceLocation& location, int depth)
            {
                bool first = true;

                while (! result.error.has_value())
                {
                    const auto directive = findDirective (text, first);

                    if (directive == std::string_view::npos)
                    {
                        if (first || ! trim (text).empty())
                            result.lines.push_back ({ .text = substitute (text), .location = location });
                        return;
                    }

                    const auto before = text.substr (0, directive);

                    if (first || ! trim (before).empty())
                        result.lines.push_back ({ .text = trim (before).empty() ? std::string() : substitute (before), .location = location });

                    text = handleDirective (text.substr (directive), location, depth);
                    first = false;
                }
            }

            /** Position of the next directive. At the start of a line any '#' starts one; after
                other text only "#include" or "#define" after a space does, so a '#' in a sample name
                stays text. Nothing after a "//" comment counts. */
            static std::size_t findDirective (std::string_view text, bool atLineStart)
            {
                const auto comment = text.find ("//");
                const auto searchable = text.substr (0, comment);

                if (atLineStart)
                {
                    const auto content = trimLeft (searchable);

                    if (! content.empty() && content.front() == '#')
                        return searchable.size() - content.size();
                }

                for (auto pos = searchable.find ('#'); pos != std::string_view::npos; pos = searchable.find ('#', pos + 1))
                {
                    const auto rest = searchable.substr (pos);
                    const bool afterSpace = pos == 0 || isSpace (searchable[pos - 1]);

                    if (afterSpace && (rest.starts_with ("#include") || rest.starts_with ("#define")))
                        return pos;
                }

                return std::string_view::npos;
            }

            /** Handles the directive at the start of `text` and returns the text after it. */
            std::string_view handleDirective (std::string_view text, const SourceLocation& location, int depth)
            {
                if (text.starts_with ("#define"))
                    return handleDefine (trimLeft (text.substr (7)), location);

                if (text.starts_with ("#include"))
                    return handleInclude (trimLeft (text.substr (8)), location, depth);

                warn (location, "unknown directive '" + std::string (trim (text)) + "' is ignored");
                return {};
            }

            /** As in ARIA and sfizz, the name and the value are single words, so several defines
                can share a line. Returns the text after the value. */
            std::string_view handleDefine (std::string_view rest, const SourceLocation& location)
            {
                std::size_t nameEnd = 1;

                while (nameEnd < rest.size() && isNameChar (rest[nameEnd]))
                    ++nameEnd;

                const bool validName = rest.size() > 1 && rest.front() == '$' && nameEnd > 1
                                       && (nameEnd == rest.size() || isSpace (rest[nameEnd]));

                if (! validName)
                {
                    warn (location, "malformed #define is ignored (expected: #define $NAME value)");
                    return {};
                }

                const auto afterName = trimLeft (rest.substr (nameEnd));
                std::size_t valueEnd = 0;

                while (valueEnd < afterName.size() && ! isSpace (afterName[valueEnd]))
                    ++valueEnd;

                Define define { .name = std::string (rest.substr (0, nameEnd)), .value = std::string (afterName.substr (0, valueEnd)) };

                std::erase_if (defines, [&define] (const Define& d)
                               { return d.name == define.name; });

                const auto position = std::ranges::find_if (defines, [&define] (const Define& d)
                                                            { return d.name.size() < define.name.size(); });
                defines.insert (position, std::move (define));
                return afterName.substr (valueEnd);
            }

            /** Returns the text after the closing quote; a malformed include takes the rest of the line. */
            std::string_view handleInclude (std::string_view rest, const SourceLocation& location, int depth)
            {
                const auto closingQuote = rest.size() > 1 ? rest.find ('"', 1) : std::string_view::npos;

                if (rest.empty() || rest.front() != '"' || closingQuote == std::string_view::npos)
                {
                    warn (location, "malformed #include is ignored (expected: #include \"file.sfz\")");
                    return {};
                }

                const auto after = rest.substr (closingQuote + 1);

                if (depth + 1 > maxIncludeDepth)
                {
                    result.error = Diagnostic { .location = location, .message = "#include nested too deeply (include cycle?)" };
                    return {};
                }

                const auto path = normalisePath (rest.substr (1, closingQuote - 1));
                const auto content = readFile (path);

                if (! content.has_value())
                {
                    warn (location, "cannot read included file \"" + path + "\"");
                    return after;
                }

                processFile (*content, path, depth + 1);
                return after;
            }

            std::string substitute (std::string_view text) const
            {
                if (defines.empty() || text.find ('$') == std::string_view::npos)
                    return std::string (text);

                std::string out;
                out.reserve (text.size());

                for (std::size_t pos = 0; pos < text.size();)
                {
                    const auto match = std::ranges::find_if (defines, [text, pos] (const Define& d)
                                                             { return text.substr (pos).starts_with (d.name); });

                    if (text[pos] == '$' && match != defines.end())
                    {
                        out += match->value;
                        pos += match->name.size();
                    }
                    else
                    {
                        out += text[pos];
                        ++pos;
                    }
                }

                return out;
            }

            void warn (const SourceLocation& location, std::string message)
            {
                result.warnings.push_back ({ .location = location, .message = std::move (message) });
            }
        };
    } // namespace

    PreprocessResult preprocess (std::string_view text, const std::string& file, const FileReader& readFile)
    {
        return Preprocessor (readFile).run (text, file);
    }
} // namespace dc::sfz
