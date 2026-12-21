#include <dc/engine/sfz/KitDescription.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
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
            clamped,
            unsupportedValue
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

        /** How one MIDI controller modulates a region (amplitude_onccN, pan_onccN and their curves). */
        struct ControllerModulation
        {
            std::optional<float> amplitudeDepth; // percent
            int amplitudeCurve = 0;
            std::optional<float> panDepth; // percent of full pan
            int panCurve = 0;
        };

        /** Controller-related parts of a region. They do not become part of the region description:
            the resolver evaluates them at the controller defaults and drops regions that cannot play. */
        struct RegionConditions
        {
            bool triggeredByNoteOn = true;
            std::map<int, std::pair<int, int>> controllerRanges; // controller number → (locc, hicc)
            std::map<int, ControllerModulation> modulations; // controller number → modulation
        };

        constexpr int lastBuiltInCurve = 6;

        /** The built-in SFZ curves 0–6 (as in ARIA and sfizz) for a controller value from 0 to 1. */
        float builtInCurve (int curve, float x) noexcept
        {
            switch (curve)
            {
                case 1:
                    return 2.0f * x - 1.0f; // bipolar
                case 2:
                    return 1.0f - x; // inverted
                case 3:
                    return 1.0f - 2.0f * x; // bipolar inverted
                case 4:
                    return x * x; // concave
                case 5:
                    return std::sqrt (x); // crossfade in (power)
                case 6:
                    return std::sqrt (1.0f - x); // crossfade out (power)
                default:
                    return x; // linear
            }
        }

        /** The controller number at the end of an opcode name such as "amplitude_oncc20". */
        std::optional<int> controllerNumber (std::string_view name, std::string_view prefix)
        {
            if (! name.starts_with (prefix))
                return std::nullopt;

            const auto number = parseInteger (name.substr (prefix.size()));

            if (! number.has_value() || *number < 0 || *number >= controllerCount || name.substr (prefix.size()).starts_with ('+'))
                return std::nullopt;

            return static_cast<int> (*number);
        }

        Outcome setCurve (int& target, std::string_view value)
        {
            const auto parsed = parseInteger (value);

            // Curves above 6 refer to <curve> headers, which are not supported.
            if (! parsed.has_value() || *parsed < 0 || *parsed > lastBuiltInCurve)
                return Outcome::invalid;

            target = static_cast<int> (*parsed);
            return Outcome::ok;
        }

        /** Applies amplitude_onccN, amplitude_curveccN, pan_onccN and pan_curveccN. ARIA and sfizz accept
            depths beyond ±100 % (kits use them to mix microphones), so they are not clamped to that. */
        std::optional<Outcome> applyModulation (RegionConditions& conditions, std::string_view name, std::string_view value)
        {
            constexpr float maxDepth = 10000.0f;

            if (const auto cc = controllerNumber (name, "amplitude_oncc"))
            {
                float depth = 0.0f;
                const auto outcome = setFloat (depth, value, -maxDepth, maxDepth);
                if (outcome != Outcome::invalid)
                    conditions.modulations[*cc].amplitudeDepth = depth;
                return outcome;
            }

            if (const auto cc = controllerNumber (name, "amplitude_curvecc"))
                return setCurve (conditions.modulations[*cc].amplitudeCurve, value);

            if (const auto cc = controllerNumber (name, "pan_oncc"))
            {
                float depth = 0.0f;
                const auto outcome = setFloat (depth, value, -maxDepth, maxDepth);
                if (outcome != Outcome::invalid)
                    conditions.modulations[*cc].panDepth = depth;
                return outcome;
            }

            if (const auto cc = controllerNumber (name, "pan_curvecc"))
                return setCurve (conditions.modulations[*cc].panCurve, value);

            return std::nullopt;
        }

        Outcome applyLoopMode (std::string_view value)
        {
            // Every region plays its sample once to the end, which is what one_shot and no_loop ask for.
            if (value == "one_shot" || value == "no_loop")
                return Outcome::ok;
            if (value == "loop_continuous" || value == "loop_sustain")
                return Outcome::unsupportedValue;
            return Outcome::invalid;
        }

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
            const auto controller = controllerNumber (name, name.substr (0, 4));

            if (! controller.has_value())
                return Outcome::unknown;

            auto [range, inserted] = conditions.controllerRanges.try_emplace (*controller, 0, 127);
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

            if (const auto outcome = applyModulation (conditions, name, value))
                return *outcome;

            if (name == "loop_mode")
                return applyLoopMode (value);

            if (name.starts_with ("label_cc"))
                return Outcome::ok; // a controller name for player UIs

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
            if (name == "amplitude")
                return setFloat (region.amplitude, value, 0.0f, 100.0f);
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
            std::array<float, controllerCount> controllerDefaults = defaultControllerValues();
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

            /** Controller values before any MIDI arrives, from 0 to 1. As in sfizz, volume (CC 7)
                starts at 100, pan (CC 10) in the centre and expression (CC 11) at 127. Everything else,
                including the extended controllers, starts at 0. */
            static std::array<float, controllerCount> defaultControllerValues()
            {
                std::array<float, controllerCount> values {};
                values.at (7) = 100.0f / 127.0f;
                values.at (10) = 0.5f;
                values.at (11) = 1.0f;
                return values;
            }

            void handleControl (const Section& section)
            {
                for (const auto& opcode : section.opcodes)
                    report (applyControlOpcode (opcode), opcode);
            }

            Outcome applyControlOpcode (const Opcode& opcode)
            {
                const std::string_view name = opcode.name;

                if (name == "default_path")
                {
                    defaultPath = normalisePath (opcode.value);
                    return Outcome::ok;
                }

                if (const auto cc = controllerNumber (name, "set_cc"))
                {
                    int value = 0;
                    const auto outcome = setInt (value, opcode.value, 0, 127);
                    if (outcome != Outcome::invalid)
                        controllerDefaults.at (static_cast<std::size_t> (*cc)) = static_cast<float> (value) / 127.0f;
                    return outcome;
                }

                if (const auto cc = controllerNumber (name, "set_hdcc"))
                    return setFloat (controllerDefaults.at (static_cast<std::size_t> (*cc)), opcode.value, 0.0f, 1.0f);

                if (name.starts_with ("label_cc"))
                    return Outcome::ok;

                return Outcome::unknown;
            }

            float controllerDefault (int controller) const
            {
                return controllerDefaults.at (static_cast<std::size_t> (controller));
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
                    const auto outcome = applyOpcode (scratch, scratchConditions, opcode);

                    if (outcome == Outcome::ok || outcome == Outcome::clamped)
                        valid.push_back (opcode);

                    report (outcome, opcode);
                }

                return valid;
            }

            void report (Outcome outcome, const Opcode& opcode)
            {
                switch (outcome)
                {
                    case Outcome::ok:
                        break;

                    case Outcome::clamped:
                        warn (opcode.location, "value '" + opcode.value + "' of '" + opcode.name + "' is out of range and was clamped");
                        break;

                    case Outcome::invalid:
                        warn (opcode.location, "invalid value '" + opcode.value + "' for '" + opcode.name + "' is ignored");
                        break;

                    case Outcome::unsupportedValue:
                        warn (opcode.location, "value '" + opcode.value + "' of '" + opcode.name + "' is not supported and is ignored");
                        break;

                    case Outcome::unknown:
                        reportUnknown (opcode);
                        break;
                }
            }

            /** Warns once per opcode family: amplitude_smoothcc20 and amplitude_smoothcc21 count as one. */
            void reportUnknown (const Opcode& opcode)
            {
                std::string_view family = opcode.name;

                while (! family.empty() && std::isdigit (static_cast<unsigned char> (family.back())) != 0)
                    family.remove_suffix (1);

                if (reportedUnknownOpcodes.emplace (family).second)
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
                    warnOnce (controllersReported, region.location, "regions that depend on MIDI controllers are played with each controller at its default value (set_cc/set_hdcc, otherwise 0)");

                    const auto playsAtDefaults = std::ranges::all_of (conditions.controllerRanges, [this] (const auto& entry)
                                                                      {
                        const auto value = static_cast<int> (std::lround (controllerDefault (entry.first) * 127.0f));
                        return value >= entry.second.first && value <= entry.second.second; });

                    if (! playsAtDefaults)
                        return;
                }

                applyModulations (region, conditions);

                if (region.sample.empty())
                {
                    warn (region.location, "region without a sample is skipped");
                    return;
                }

                if (region.sample.starts_with ('*'))
                {
                    // Generated samples: only silence, which choke regions use, can be played.
                    if (region.sample != silentSample)
                    {
                        warn (region.location, "generated sample '" + region.sample + "' is not supported, its region is skipped");
                        return;
                    }
                }
                else
                {
                    region.sample = defaultPath + region.sample;
                }

                kit.regions.push_back (std::move (region));
            }

            /** Evaluates amplitude_onccN (multiplied, as in sfizz) and pan_onccN (added) at the controller defaults. */
            void applyModulations (RegionDescription& region, const RegionConditions& conditions) const
            {
                for (const auto& [controller, modulation] : conditions.modulations)
                {
                    const auto value = controllerDefault (controller);

                    if (modulation.amplitudeDepth.has_value())
                        region.amplitude *= *modulation.amplitudeDepth / 100.0f * builtInCurve (modulation.amplitudeCurve, value);

                    if (modulation.panDepth.has_value())
                        region.pan += *modulation.panDepth * builtInCurve (modulation.panCurve, value);
                }

                region.pan = std::clamp (region.pan, -100.0f, 100.0f);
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
