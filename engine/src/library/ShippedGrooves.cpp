#include <dc/engine/library/ShippedGrooves.h>

#include <dc/engine/library/GrooveText.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <juce_core/juce_core.h>

#include <cmath>
#include <set>
#include <utility>

namespace dc
{
    namespace
    {
        std::optional<std::string> textOf (const juce::DynamicObject& object, const char* key)
        {
            const auto& value = object.getProperty (key);

            if (! value.isString() || value.toString().isEmpty())
                return std::nullopt;

            return value.toString().toStdString();
        }

        std::optional<std::int64_t> wholeNumber (const juce::var& value, std::int64_t minimum, std::int64_t maximum)
        {
            if (! (value.isInt() || value.isInt64() || value.isDouble()))
                return std::nullopt;

            const auto number = static_cast<double> (value);

            if (! std::isfinite (number) || std::floor (number) != number || number < static_cast<double> (minimum)
                || number > static_cast<double> (maximum))
                return std::nullopt;

            return static_cast<std::int64_t> (number);
        }

        std::optional<CuratedClip> clipOf (const juce::var& value)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr)
                return std::nullopt;

            constexpr std::int64_t maxFirstBar = 10000;
            const auto id = textOf (*object, "id");
            const auto file = textOf (*object, "file");
            const auto name = textOf (*object, "name");
            const auto style = textOf (*object, "style");
            const auto part = textOf (*object, "part");
            const auto firstBar = wholeNumber (object->getProperty ("firstBar"), 0, maxFirstBar);
            const auto bars = wholeNumber (object->getProperty ("bars"), 1, maxGrooveBars);

            if (! id || ! file || ! name || ! style || ! part || ! firstBar || ! bars || ! isValidGrooveId (*id))
                return std::nullopt;

            return CuratedClip { .id = *id,
                                 .file = *file,
                                 .range = { .firstBar = *firstBar, .bars = *bars, .name = *name },
                                 .style = *style,
                                 .part = *part };
        }

        LibraryEntry entryFor (const Groove& groove, std::string id, std::string style, std::string part, std::string source)
        {
            const auto file = std::string (generatedMidiFolder) + "/" + id + ".mid";
            return LibraryEntry { .id = std::move (id),
                                  .name = groove.name,
                                  .style = std::move (style),
                                  .part = std::move (part),
                                  .bpm = groove.bpm,
                                  .timeSignature = groove.timeSignature,
                                  .bars = groove.lengthInTicks / ticksPerBar (groove.timeSignature),
                                  .source = std::move (source),
                                  .file = file,
                                  .origin = {} };
        }
    } // namespace

    CurationResult readMagentaCuration (std::string_view json)
    {
        CurationResult result;
        juce::var root;

        if (juce::JSON::parse (juce::String::fromUTF8 (json.data(), static_cast<int> (json.size())), root).failed())
        {
            result.error = "the curation list is not valid JSON";
            return result;
        }

        const auto* const object = root.getDynamicObject();
        const auto dataset = object != nullptr ? textOf (*object, "dataset") : std::nullopt;
        const auto sha256 = object != nullptr ? textOf (*object, "sha256") : std::nullopt;
        const auto* const clips = object != nullptr ? object->getProperty ("clips").getArray() : nullptr;

        if (! dataset || ! sha256 || clips == nullptr)
        {
            result.error = "the curation list needs dataset, sha256 and clips";
            return result;
        }

        MagentaCuration curation { .dataset = *dataset, .sha256 = *sha256, .clips = {} };
        std::set<std::string> ids;

        for (int i = 0; i < clips->size(); ++i)
        {
            const auto clip = clipOf (clips->getReference (i));

            if (! clip.has_value())
            {
                result.error = "clip " + std::to_string (i + 1) + " of the curation list is invalid";
                return result;
            }

            if (! ids.insert (clip->id).second)
            {
                result.error = "the id \"" + clip->id + "\" is in the curation list twice";
                return result;
            }

            curation.clips.push_back (*clip);
        }

        result.curation = std::move (curation);
        return result;
    }

    GenerateResult generateOwnGroove (std::string_view id, std::string_view text)
    {
        GenerateResult result;
        const auto prefix = std::string (id) + ": ";

        if (! isValidGrooveId (id))
        {
            result.error = prefix + "the file name must be lowercase letters, digits and dashes";
            return result;
        }

        auto parsed = parseGrooveText (text);

        if (! parsed.groove.has_value())
        {
            result.error = prefix + parsed.error.value_or ("invalid groove");
            return result;
        }

        auto& [groove, style, part] = *parsed.groove;
        auto entry = entryFor (groove, std::string (id), style, part, "own");
        result.groove = GeneratedGroove { .entry = std::move (entry), .midi = writeMidiGroove (groove, groove.bpm) };
        return result;
    }

    GenerateResult generateMagentaClip (const CuratedClip& clip, std::span<const std::byte> performanceFile)
    {
        GenerateResult result;
        const auto prefix = clip.id + ": ";
        // Performances run for minutes, far beyond the limits of a groove in the app.
        constexpr MidiReadLimits performanceLimits { .maxFileBytes = std::size_t { 8 } * 1024 * 1024, .maxHits = 1'000'000, .maxBars = 100'000 };
        auto performance = readMidiGroove (performanceFile, clip.file, performanceLimits);

        for (const auto& warning : performance.warnings)
            result.warnings.push_back (prefix + warning);

        if (! performance.groove.has_value())
        {
            result.error = prefix + performance.error.value_or ("the performance cannot be read");
            return result;
        }

        auto cut = cutMagentaClip (*performance.groove, clip.range);

        for (const auto& warning : cut.warnings)
            result.warnings.push_back (prefix + warning);

        if (! cut.groove.has_value())
        {
            result.error = prefix + cut.error.value_or ("the clip cannot be cut");
            return result;
        }

        const auto& groove = *cut.groove;
        auto entry = entryFor (groove, clip.id, clip.style, clip.part, "magenta");
        entry.origin = clip.file;
        result.groove = GeneratedGroove { .entry = std::move (entry), .midi = writeMidiGroove (groove, groove.bpm) };
        return result;
    }
} // namespace dc
