#include <dc/engine/library/GrooveText.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace dc
{
    namespace
    {
        struct PadName
        {
            std::string_view name;
            int note = 0;
        };

        constexpr std::array<PadName, 12> padNames { {
            { .name = "kick", .note = 36 },
            { .name = "snare", .note = 38 },
            { .name = "hihat", .note = 42 },
            { .name = "pedal", .note = 44 },
            { .name = "open", .note = 46 },
            { .name = "tom1", .note = 48 },
            { .name = "tom2", .note = 45 },
            { .name = "floor", .note = 43 },
            { .name = "crash1", .note = 49 },
            { .name = "crash2", .note = 57 },
            { .name = "ride", .note = 51 },
            { .name = "china", .note = 52 },
        } };

        struct GridName
        {
            std::string_view name;
            std::int64_t stepTicks = 0;
        };

        constexpr std::array<GridName, 5> gridNames { {
            { .name = "1/8", .stepTicks = ticksPerQuarterNote / 2 },
            { .name = "1/16", .stepTicks = ticksPerQuarterNote / 4 },
            { .name = "1/32", .stepTicks = ticksPerQuarterNote / 8 },
            { .name = "1/8T", .stepTicks = ticksPerQuarterNote / 3 },
            { .name = "1/16T", .stepTicks = ticksPerQuarterNote / 6 },
        } };

        constexpr std::array<std::string_view, 6> headerKeys { "name", "style", "part", "bpm", "time", "grid" };

        std::string_view trim (std::string_view text)
        {
            const auto isSpace = [] (char c)
            { return c == ' ' || c == '\t' || c == '\r'; };

            while (! text.empty() && isSpace (text.front()))
                text.remove_prefix (1);

            while (! text.empty() && isSpace (text.back()))
                text.remove_suffix (1);

            return text;
        }

        template <typename Number>
        std::optional<Number> parseNumber (std::string_view text)
        {
            Number value {};
            const auto* const begin = text.data();
            const auto* const end = begin + text.size();
            const auto [ptr, ec] = std::from_chars (begin, end, value);

            if (ec != std::errc {} || ptr != end || text.empty())
                return std::nullopt;

            return value;
        }

        /** Reads "digits" or "digits.digits". std::from_chars for floating point is missing from the
            libc++ of older macOS deployment targets, so the decimal is built from two integers. */
        std::optional<double> parseDecimal (std::string_view text)
        {
            const auto dot = text.find ('.');
            const auto whole = parseNumber<int> (text.substr (0, dot));

            if (! whole.has_value() || text.front() == '+' || text.front() == '-')
                return std::nullopt;

            if (dot == std::string_view::npos)
                return static_cast<double> (*whole);

            const auto fractionText = text.substr (dot + 1);
            constexpr std::size_t maxFractionDigits = 6;

            if (fractionText.empty() || fractionText.size() > maxFractionDigits || fractionText.front() == '+'
                || fractionText.front() == '-')
                return std::nullopt;

            const auto fraction = parseNumber<int> (fractionText);

            if (! fraction.has_value())
                return std::nullopt;

            return static_cast<double> (*whole) + (*fraction / std::pow (10.0, static_cast<double> (fractionText.size())));
        }

        std::optional<int> velocityOf (char step)
        {
            switch (step)
            {
                case 'x':
                    return 100;
                case 'X':
                    return 120;
                case 'o':
                    return 70;
                case 'g':
                    return 40;
                default:
                    return std::nullopt;
            }
        }

        std::optional<int> noteOf (std::string_view pad)
        {
            for (const auto& entry : padNames)
                if (entry.name == pad)
                    return entry.note;

            if (const auto number = parseNumber<int> (pad); number.has_value() && *number >= 0 && *number <= 127)
                return number;

            return std::nullopt;
        }

        std::optional<TimeSignature> timeSignatureOf (std::string_view text)
        {
            const auto slash = text.find ('/');

            if (slash == std::string_view::npos)
                return std::nullopt;

            const auto numerator = parseNumber<int> (trim (text.substr (0, slash)));
            const auto denominator = parseNumber<int> (trim (text.substr (slash + 1)));

            if (! numerator.has_value() || ! denominator.has_value())
                return std::nullopt;

            const TimeSignature result { .numerator = *numerator, .denominator = *denominator };

            if (! isSupportedTimeSignature (result))
                return std::nullopt;

            return result;
        }

        std::optional<std::int64_t> stepTicksOf (std::string_view grid)
        {
            for (const auto& entry : gridNames)
                if (entry.name == grid)
                    return entry.stepTicks;

            return std::nullopt;
        }

        struct Row
        {
            int note = 0;
            std::vector<int> velocities; // 0 for a rest
            int line = 0;
        };

        class Parser
        {
        public:
            GrooveTextResult run (std::string_view text)
            {
                int line = 0;

                while (! text.empty())
                {
                    ++line;
                    const auto newline = text.find ('\n');
                    const auto current = trim (text.substr (0, newline));
                    text.remove_prefix (newline == std::string_view::npos ? text.size() : newline + 1);

                    if (current.empty() || current.front() == '#')
                        continue;

                    if (! readLine (current, line))
                        return { .groove = std::nullopt, .error = error };
                }

                return finish();
            }

        private:
            std::map<std::string, std::string, std::less<>> header;
            std::vector<Row> rows;
            std::set<int> notes;
            std::string error;

            bool fail (int line, const std::string& message)
            {
                error = "line " + std::to_string (line) + ": " + message;
                return false;
            }

            bool readLine (std::string_view current, int line)
            {
                if (const auto colon = current.find (':'); colon != std::string_view::npos)
                    return readHeader (trim (current.substr (0, colon)), trim (current.substr (colon + 1)), line);

                return readRow (current, line);
            }

            bool readHeader (std::string_view key, std::string_view value, int line)
            {
                if (! rows.empty())
                    return fail (line, "header fields must come before the rows");

                if (std::ranges::find (headerKeys, key) == headerKeys.end())
                    return fail (line, "unknown field \"" + std::string (key) + "\"");

                if (header.contains (key))
                    return fail (line, "\"" + std::string (key) + "\" is given twice");

                if (value.empty())
                    return fail (line, "\"" + std::string (key) + "\" has no value");

                if (key == "bpm")
                {
                    const auto bpm = parseDecimal (value);

                    if (! bpm.has_value() || *bpm < minBpm || *bpm > maxBpm)
                        return fail (line, "bpm must be a number from 20 to 300");
                }
                else if (key == "time" && ! timeSignatureOf (value).has_value())
                {
                    return fail (line, "time must be a time signature such as 4/4 or 7/8");
                }
                else if (key == "grid" && ! stepTicksOf (value).has_value())
                {
                    return fail (line, "grid must be 1/8, 1/16, 1/32, 1/8T or 1/16T");
                }

                header.emplace (std::string (key), std::string (value));
                return true;
            }

            bool readRow (std::string_view current, int line)
            {
                const auto space = current.find_first_of (" \t");
                const auto pad = current.substr (0, space);
                const auto steps = space == std::string_view::npos ? std::string_view {} : current.substr (space + 1);

                const auto note = noteOf (pad);

                if (! note.has_value())
                    return fail (line, "unknown pad \"" + std::string (pad) + "\"");

                if (notes.contains (*note))
                    return fail (line, "pad \"" + std::string (pad) + "\" has a row already");

                Row row { .note = *note, .velocities = {}, .line = line };

                for (const char step : steps)
                {
                    if (step == ' ' || step == '\t' || step == '|')
                        continue;

                    if (step == '.')
                        row.velocities.push_back (0);
                    else if (const auto velocity = velocityOf (step); velocity.has_value())
                        row.velocities.push_back (*velocity);
                    else
                        return fail (line, std::string ("unknown step \"") + step + "\"");
                }

                if (row.velocities.empty())
                    return fail (line, "the row has no steps");

                if (! rows.empty() && row.velocities.size() != rows.front().velocities.size())
                    return fail (line, "the row has " + std::to_string (row.velocities.size()) + " steps, the first row has " + std::to_string (rows.front().velocities.size()));

                notes.insert (*note);
                rows.push_back (std::move (row));
                return true;
            }

            GrooveTextResult finish()
            {
                for (const auto key : headerKeys)
                    if (! header.contains (key))
                        return failed ("the field \"" + std::string (key) + "\" is missing");

                if (rows.empty())
                    return failed ("the groove has no rows");

                const auto timeSignature = timeSignatureOf (header.find ("time")->second).value_or (TimeSignature {});
                const auto stepTicks = stepTicksOf (header.find ("grid")->second).value_or (ticksPerQuarterNote);
                const auto barTicks = ticksPerBar (timeSignature);
                const auto length = static_cast<std::int64_t> (rows.front().velocities.size()) * stepTicks;

                if (length % barTicks != 0)
                    return failed ("the steps must fill whole bars of " + header.find ("time")->second);

                if (length / barTicks > maxGrooveBars)
                    return failed ("a groove can have at most 64 bars");

                GrooveText result;
                result.groove.name = header.find ("name")->second;
                result.groove.bpm = parseDecimal (header.find ("bpm")->second).value_or (120.0);
                result.groove.timeSignature = timeSignature;
                result.groove.lengthInTicks = length;
                result.style = header.find ("style")->second;
                result.part = header.find ("part")->second;

                for (const auto& row : rows)
                    for (std::size_t step = 0; step < row.velocities.size(); ++step)
                        if (row.velocities[step] > 0)
                            result.groove.hits.push_back ({ .tick = static_cast<std::int64_t> (step) * stepTicks,
                                                            .note = row.note,
                                                            .velocity = row.velocities[step] });

                if (result.groove.hits.size() > maxGrooveHits)
                    return failed ("a groove can have at most 20000 hits");

                std::ranges::sort (result.groove.hits, [] (const GrooveHit& a, const GrooveHit& b)
                                   { return std::pair (a.tick, a.note) < std::pair (b.tick, b.note); });

                return { .groove = std::move (result), .error = std::nullopt };
            }

            static GrooveTextResult failed (std::string message)
            {
                return { .groove = std::nullopt, .error = std::move (message) };
            }
        };
    } // namespace

    GrooveTextResult parseGrooveText (std::string_view text)
    {
        return Parser {}.run (text);
    }
} // namespace dc
