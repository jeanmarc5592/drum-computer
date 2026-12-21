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
                for (auto& line : splitLines (text, file))
                {
                    if (result.error.has_value())
                        return;

                    const auto content = trimLeft (line.text);

                    if (! content.empty() && content.front() == '#')
                    {
                        result.lines.push_back ({ .text = {}, .location = line.location });
                        handleDirective (std::string (content), line.location, depth);
                        continue;
                    }

                    line.text = substitute (line.text);
                    result.lines.push_back (std::move (line));
                }
            }

            void handleDirective (const std::string& directive, const SourceLocation& location, int depth)
            {
                const std::string_view text = directive;

                if (text.starts_with ("#define"))
                    handleDefine (trim (text.substr (7)), location);
                else if (text.starts_with ("#include"))
                    handleInclude (trim (text.substr (8)), location, depth);
                else
                    warn (location, "unknown directive '" + directive + "' is ignored");
            }

            void handleDefine (std::string_view rest, const SourceLocation& location)
            {
                std::size_t nameEnd = 1;

                while (nameEnd < rest.size() && isNameChar (rest[nameEnd]))
                    ++nameEnd;

                const bool validName = rest.size() > 1 && rest.front() == '$' && nameEnd > 1
                                       && (nameEnd == rest.size() || isSpace (rest[nameEnd]));

                if (! validName)
                {
                    warn (location, "malformed #define is ignored (expected: #define $NAME value)");
                    return;
                }

                Define define { .name = std::string (rest.substr (0, nameEnd)), .value = std::string (trim (rest.substr (nameEnd))) };

                std::erase_if (defines, [&define] (const Define& d)
                               { return d.name == define.name; });

                const auto position = std::ranges::find_if (defines, [&define] (const Define& d)
                                                            { return d.name.size() < define.name.size(); });
                defines.insert (position, std::move (define));
            }

            void handleInclude (std::string_view rest, const SourceLocation& location, int depth)
            {
                const auto closingQuote = rest.size() > 1 ? rest.find ('"', 1) : std::string_view::npos;

                if (rest.empty() || rest.front() != '"' || closingQuote == std::string_view::npos)
                {
                    warn (location, "malformed #include is ignored (expected: #include \"file.sfz\")");
                    return;
                }

                if (depth + 1 > maxIncludeDepth)
                {
                    result.error = Diagnostic { .location = location, .message = "#include nested too deeply (include cycle?)" };
                    return;
                }

                const auto path = normalisePath (rest.substr (1, closingQuote - 1));
                const auto content = readFile (path);

                if (! content.has_value())
                {
                    warn (location, "cannot read included file \"" + path + "\"");
                    return;
                }

                processFile (*content, path, depth + 1);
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
