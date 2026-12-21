#include <dc/engine/sfz/KitDescription.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace dc::sfz
{
    namespace
    {
        std::optional<long long> parseInteger (std::string_view text)
        {
            if (! text.empty() && text.front() == '+')
                text.remove_prefix (1);

            long long value = 0;
            const std::string digits (text); // from_chars needs a plain character range
            const auto* const begin = digits.c_str();
            const auto* const end = begin + digits.size();
            const auto [ptr, ec] = std::from_chars (begin, end, value);

            if (text.empty() || ec != std::errc() || ptr != end)
                return std::nullopt;

            return value;
        }

        std::optional<float> parseFloat (std::string_view text)
        {
            if (text.empty())
                return std::nullopt;

            // A stream with the classic locale parses '.' as decimal point regardless of the user's locale.
            std::istringstream stream { std::string (text) };
            stream.imbue (std::locale::classic());

            float value = 0.0f;
            stream >> value;

            if (stream.fail() || stream.peek() != std::char_traits<char>::eof())
                return std::nullopt;

            return value;
        }

        std::string normalisePath (std::string_view path)
        {
            std::string result (path);
            std::ranges::replace (result, '\\', '/');
            return result;
        }

        //==============================================================================
        enum class Outcome : std::uint8_t
        {
            ok,
            unknown,
            invalid,
            clamped
        };

        template <typename T>
        Outcome assignClamped (T& target, T value, T minimum, T maximum)
        {
            target = std::clamp (value, minimum, maximum);
            return target == value ? Outcome::ok : Outcome::clamped;
        }

        Outcome setInt (int& target, std::string_view value, int minimum, int maximum)
        {
            const auto parsed = parseInteger (value);

            if (! parsed.has_value())
                return Outcome::invalid;

            const auto clamped = std::clamp (*parsed, static_cast<long long> (minimum), static_cast<long long> (maximum));
            target = static_cast<int> (clamped);
            return clamped == *parsed ? Outcome::ok : Outcome::clamped;
        }

        Outcome setInt64 (std::int64_t& target, std::string_view value)
        {
            const auto parsed = parseInteger (value);

            if (! parsed.has_value())
                return Outcome::invalid;

            target = *parsed;
            return Outcome::ok;
        }

        Outcome setFloat (float& target, std::string_view value, float minimum, float maximum)
        {
            const auto parsed = parseFloat (value);
            return parsed.has_value() ? assignClamped (target, *parsed, minimum, maximum) : Outcome::invalid;
        }

        Outcome setKey (int& target, std::string_view value)
        {
            const auto note = parseNoteNumber (value);

            if (! note.has_value())
                return Outcome::invalid;

            target = *note;
            return Outcome::ok;
        }

        Outcome setVelocityCurvePoint (RegionDescription& region, std::string_view name, std::string_view value)
        {
            const auto velocity = parseInteger (name.substr (std::string_view ("amp_velcurve_").size()));

            if (! velocity.has_value() || *velocity < 0 || *velocity > 127)
                return Outcome::unknown;

            VelocityCurvePoint point { .velocity = static_cast<int> (*velocity), .gain = 0.0f };
            const auto outcome = setFloat (point.gain, value, 0.0f, 1.0f);

            if (outcome == Outcome::invalid)
                return outcome;

            auto& curve = region.ampVelcurve;
            std::erase_if (curve, [&point] (const VelocityCurvePoint& p)
                           { return p.velocity == point.velocity; });
            curve.insert (std::ranges::upper_bound (curve, point.velocity, {}, &VelocityCurvePoint::velocity), point);
            return outcome;
        }

        /** Conditions that decide whether a region can play at all in M1. They do not become part of
            the region description: regions that cannot play are dropped by the resolver. */
        struct RegionConditions
        {
            bool triggeredByNoteOn = true;
            std::map<int, std::pair<int, int>> controllerRanges; // controller number → (locc, hicc)
        };

        Outcome applyTrigger (RegionConditions& conditions, std::string_view value)
        {
            if (value == "attack")
                conditions.triggeredByNoteOn = true;
            else if (value == "release" || value == "release_key" || value == "first" || value == "legato")
                conditions.triggeredByNoteOn = false;
            else
                return Outcome::invalid;

            return Outcome::ok;
        }

        Outcome applyControllerRange (RegionConditions& conditions, std::string_view name, std::string_view value)
        {
            const auto controller = parseInteger (name.substr (4));

            if (! controller.has_value() || *controller < 0 || *controller > 127)
                return Outcome::unknown;

            auto [range, inserted] = conditions.controllerRanges.try_emplace (static_cast<int> (*controller), 0, 127);
            auto& bound = name.starts_with ("locc") ? range->second.first : range->second.second;
            return setInt (bound, value, 0, 127);
        }

        /** Applies one region-level opcode. The sample path is stored as written; default_path is applied later. */
        Outcome applyOpcode (RegionDescription& region, RegionConditions& conditions, const Opcode& opcode)
        {
            const std::string_view name = opcode.name;
            const std::string_view value = opcode.value;

            if (name == "trigger")
                return applyTrigger (conditions, value);

            if (name.starts_with ("locc") || name.starts_with ("hicc"))
                return applyControllerRange (conditions, name, value);

            if (name == "sample")
            {
                region.sample = normalisePath (value);
                return Outcome::ok;
            }

            if (name == "key")
            {
                const auto outcome = setKey (region.lokey, value);
                region.hikey = region.lokey;
                region.pitchKeycenter = region.lokey;
                return outcome;
            }

            if (name == "lokey")
                return setKey (region.lokey, value);
            if (name == "hikey")
                return setKey (region.hikey, value);
            if (name == "pitch_keycenter")
                return setKey (region.pitchKeycenter, value);
            if (name == "pitch_keytrack")
                return setFloat (region.pitchKeytrack, value, -1200.0f, 1200.0f);
            if (name == "lovel")
                return setInt (region.lovel, value, 0, 127);
            if (name == "hivel")
                return setInt (region.hivel, value, 0, 127);
            if (name == "amp_veltrack")
                return setFloat (region.ampVeltrack, value, -100.0f, 100.0f);
            if (name.starts_with ("amp_velcurve_"))
                return setVelocityCurvePoint (region, name, value);
            if (name == "seq_length")
                return setInt (region.seqLength, value, 1, 100);
            if (name == "seq_position")
                return setInt (region.seqPosition, value, 1, 100);
            if (name == "lorand")
                return setFloat (region.lorand, value, 0.0f, 1.0f);
            if (name == "hirand")
                return setFloat (region.hirand, value, 0.0f, 1.0f);
            if (name == "group")
                return setInt64 (region.group, value);

            if (name == "off_by")
            {
                std::int64_t offBy = 0;
                const auto outcome = setInt64 (offBy, value);

                if (outcome == Outcome::ok)
                    region.offBy = offBy;

                return outcome;
            }

            if (name == "off_mode")
            {
                if (value == "fast")
                    region.offMode = OffMode::fast;
                else if (value == "normal")
                    region.offMode = OffMode::normal;
                else
                    return Outcome::invalid;

                return Outcome::ok;
            }

            if (name == "volume")
                return setFloat (region.volume, value, -144.0f, 6.0f);
            if (name == "pan")
                return setFloat (region.pan, value, -100.0f, 100.0f);
            if (name == "tune")
                return setFloat (region.tune, value, -9600.0f, 9600.0f);
            if (name == "transpose")
                return setInt (region.transpose, value, -127, 127);
            if (name == "ampeg_release")
                return setFloat (region.ampegRelease, value, 0.0f, 100.0f);

            return Outcome::unknown;
        }

        //==============================================================================
        class Resolver
        {
        public:
            KitDescription run (const ParseResult& parsed)
            {
                for (const auto& section : parsed.sections)
                    handleSection (section);

                finishRegion();

                if (kit.regions.empty())
                    kit.error = Diagnostic { .location = {}, .message = "the kit has no playable regions" };

                return std::move (kit);
            }

        private:
            KitDescription kit;
            std::set<std::string, std::less<>> reportedUnknownOpcodes;
            bool skippedTriggerReported = false;
            bool controllersReported = false;
            std::string defaultPath;
            std::vector<Opcode> globalOpcodes;
            std::vector<Opcode> masterOpcodes;
            std::vector<Opcode> groupOpcodes;
            std::optional<Section> pendingRegion;

            void handleSection (const Section& section)
            {
                finishRegion();

                switch (section.type)
                {
                    case HeaderType::control:
                        handleControl (section);
                        break;

                    case HeaderType::global:
                        globalOpcodes = checked (section.opcodes);
                        masterOpcodes.clear();
                        groupOpcodes.clear();
                        break;

                    case HeaderType::master:
                        masterOpcodes = checked (section.opcodes);
                        groupOpcodes.clear();
                        break;

                    case HeaderType::group:
                        groupOpcodes = checked (section.opcodes);
                        break;

                    case HeaderType::region:
                    {
                        Section region = section;
                        region.opcodes = checked (section.opcodes);
                        pendingRegion = std::move (region);
                        break;
                    }

                    case HeaderType::unsupported:
                        break; // the parser already warned about the header
                }
            }

            void handleControl (const Section& section)
            {
                for (const auto& opcode : section.opcodes)
                {
                    if (opcode.name == "default_path")
                        defaultPath = normalisePath (opcode.value);
                    else
                        reportUnknown (opcode);
                }
            }

            /** Warns about the opcodes of one section (once per occurrence for bad values, once per
                name for unknown opcodes) and returns the ones that can be applied. */
            std::vector<Opcode> checked (const std::vector<Opcode>& opcodes)
            {
                std::vector<Opcode> valid;
                valid.reserve (opcodes.size());

                for (const auto& opcode : opcodes)
                {
                    RegionDescription scratch;
                    RegionConditions scratchConditions;

                    switch (applyOpcode (scratch, scratchConditions, opcode))
                    {
                        case Outcome::ok:
                            valid.push_back (opcode);
                            break;

                        case Outcome::clamped:
                            warn (opcode.location, "value '" + opcode.value + "' of '" + opcode.name + "' is out of range and was clamped");
                            valid.push_back (opcode);
                            break;

                        case Outcome::invalid:
                            warn (opcode.location, "invalid value '" + opcode.value + "' for '" + opcode.name + "' is ignored");
                            break;

                        case Outcome::unknown:
                            reportUnknown (opcode);
                            break;
                    }
                }

                return valid;
            }

            void reportUnknown (const Opcode& opcode)
            {
                if (reportedUnknownOpcodes.insert (opcode.name).second)
                    warn (opcode.location, "unsupported opcode '" + opcode.name + "' is ignored");
            }

            void finishRegion()
            {
                if (! pendingRegion.has_value())
                    return;

                RegionDescription region;
                RegionConditions conditions;
                region.location = pendingRegion->location;

                for (const auto* level : { &globalOpcodes, &masterOpcodes, &groupOpcodes, &pendingRegion->opcodes })
                    for (const auto& opcode : *level)
                        static_cast<void> (applyOpcode (region, conditions, opcode));

                pendingRegion.reset();

                if (! conditions.triggeredByNoteOn)
                {
                    warnOnce (skippedTriggerReported, region.location, "regions with a trigger other than 'attack' are skipped");
                    return;
                }

                if (! conditions.controllerRanges.empty())
                {
                    warnOnce (controllersReported, region.location, "regions that depend on MIDI controllers are played as if all controllers were at 0");

                    const auto playsAtZero = std::ranges::all_of (conditions.controllerRanges, [] (const auto& entry)
                                                                  { return entry.second.first == 0; });

                    if (! playsAtZero)
                        return;
                }

                if (region.sample.empty())
                {
                    warn (region.location, "region without a sample is skipped");
                    return;
                }

                region.sample = defaultPath + region.sample;
                kit.regions.push_back (std::move (region));
            }

            void warnOnce (bool& reported, const SourceLocation& location, std::string message)
            {
                if (! std::exchange (reported, true))
                    warn (location, std::move (message));
            }

            void warn (const SourceLocation& location, std::string message)
            {
                kit.warnings.push_back ({ .location = location, .message = std::move (message) });
            }
        };
    } // namespace

    std::optional<int> parseNoteNumber (std::string_view text)
    {
        if (const auto number = parseInteger (text); number.has_value())
            return *number >= 0 && *number <= 127 ? std::optional<int> (static_cast<int> (*number)) : std::nullopt;

        if (text.size() < 2)
            return std::nullopt;

        static constexpr std::array<int, 7> semitonesFromC { 9, 11, 0, 2, 4, 5, 7 }; // a b c d e f g
        const auto letter = static_cast<char> (std::tolower (static_cast<unsigned char> (text.front())));

        if (letter < 'a' || letter > 'g')
            return std::nullopt;

        auto semitone = semitonesFromC.at (static_cast<std::size_t> (letter - 'a'));
        text.remove_prefix (1);

        if (text.front() == '#')
        {
            ++semitone;
            text.remove_prefix (1);
        }
        else if (text.front() == 'b')
        {
            --semitone;
            text.remove_prefix (1);
        }

        const auto octave = parseInteger (text);

        if (! octave.has_value() || text.front() == '+')
            return std::nullopt;

        const auto note = (*octave + 1) * 12 + semitone;
        return note >= 0 && note <= 127 ? std::optional<int> (static_cast<int> (note)) : std::nullopt;
    }

    KitDescription resolveKit (const ParseResult& parsed)
    {
        return Resolver().run (parsed);
    }

    KitDescription readKitDescription (std::string_view text, const std::string& file, const FileReader& readFile)
    {
        auto preprocessed = preprocess (text, file, readFile);
        KitDescription failed;
        failed.warnings = std::move (preprocessed.warnings);

        if (preprocessed.error.has_value())
        {
            failed.error = std::move (preprocessed.error);
            return failed;
        }

        auto parsed = parse (preprocessed.lines);
        failed.warnings.insert (failed.warnings.end(), parsed.warnings.begin(), parsed.warnings.end());

        if (parsed.error.has_value())
        {
            failed.error = std::move (parsed.error);
            return failed;
        }

        auto kit = resolveKit (parsed);
        kit.warnings.insert (kit.warnings.begin(), failed.warnings.begin(), failed.warnings.end());
        return kit;
    }
} // namespace dc::sfz
