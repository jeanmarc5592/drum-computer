#include <dc/engine/library/GrooveIndex.h>

#include <dc/engine/sequencer/Groove.h>

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

namespace dc
{
    namespace
    {
        constexpr int indexVersion = 1;
        constexpr std::size_t maxTextLength = 200;
        constexpr std::array<std::string_view, 3> sources { "own", "magenta", "user" };

        juce::var toVar (const LibraryEntry& entry)
        {
            const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
            const juce::DynamicObject::Ptr timeSignature { new juce::DynamicObject() };
            timeSignature->setProperty ("numerator", entry.timeSignature.numerator);
            timeSignature->setProperty ("denominator", entry.timeSignature.denominator);

            object->setProperty ("id", juce::String (entry.id));
            object->setProperty ("name", juce::String (entry.name));
            object->setProperty ("style", juce::String (entry.style));
            object->setProperty ("part", juce::String (entry.part));
            object->setProperty ("bpm", entry.bpm);
            object->setProperty ("timeSignature", juce::var { timeSignature.get() });
            object->setProperty ("bars", static_cast<juce::int64> (entry.bars));
            object->setProperty ("source", juce::String (entry.source));
            object->setProperty ("file", juce::String (entry.file));

            if (! entry.origin.empty())
                object->setProperty ("origin", juce::String (entry.origin));

            return juce::var { object.get() };
        }

        std::optional<std::string> textOf (const juce::DynamicObject& object, const char* key, bool required = true)
        {
            const auto& value = object.getProperty (key);

            if (! value.isString())
                return required ? std::nullopt : std::optional<std::string> { std::string {} };

            auto text = value.toString().toStdString();

            if ((required && text.empty()) || text.size() > maxTextLength)
                return std::nullopt;

            return text;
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

        std::optional<LibraryEntry> entryOf (const juce::var& value)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr)
                return std::nullopt;

            const auto id = textOf (*object, "id");
            const auto name = textOf (*object, "name");
            const auto style = textOf (*object, "style");
            const auto part = textOf (*object, "part");
            const auto source = textOf (*object, "source");
            const auto file = textOf (*object, "file");
            const auto origin = textOf (*object, "origin", false);
            const auto& bpm = object->getProperty ("bpm");
            const auto bars = wholeNumber (object->getProperty ("bars"), 1, maxGrooveBars);
            const auto* const timeSignature = object->getProperty ("timeSignature").getDynamicObject();

            if (! id || ! name || ! style || ! part || ! source || ! file || ! origin || ! bars || timeSignature == nullptr)
                return std::nullopt;

            if (! isValidGrooveId (*id) || ! isSafeLibraryFile (*file) || std::ranges::find (sources, *source) == sources.end())
                return std::nullopt;

            if (! (bpm.isInt() || bpm.isInt64() || bpm.isDouble()))
                return std::nullopt;

            const auto tempo = static_cast<double> (bpm);

            if (! std::isfinite (tempo) || tempo < minBpm || tempo > maxBpm)
                return std::nullopt;

            const auto numerator = wholeNumber (timeSignature->getProperty ("numerator"), 1, 16);
            const auto denominator = wholeNumber (timeSignature->getProperty ("denominator"), 1, 16);

            if (! numerator || ! denominator)
                return std::nullopt;

            const TimeSignature signature { .numerator = static_cast<int> (*numerator), .denominator = static_cast<int> (*denominator) };

            if (! isSupportedTimeSignature (signature))
                return std::nullopt;

            return LibraryEntry { .id = *id,
                                  .name = *name,
                                  .style = *style,
                                  .part = *part,
                                  .bpm = tempo,
                                  .timeSignature = signature,
                                  .bars = *bars,
                                  .source = *source,
                                  .file = *file,
                                  .origin = *origin };
        }
    } // namespace

    bool isValidGrooveId (std::string_view id)
    {
        constexpr std::size_t maxIdLength = 64;

        if (id.empty() || id.size() > maxIdLength)
            return false;

        return std::ranges::all_of (id, [] (char c)
                                    { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'; });
    }

    bool isSafeLibraryFile (std::string_view file)
    {
        if (file.empty() || file.size() > maxTextLength || file.front() == '/' || ! file.ends_with (".mid"))
            return false;

        if (file.find ('\\') != std::string_view::npos || file.find (':') != std::string_view::npos)
            return false;

        // No part of the path may be empty, "." or "..".
        std::size_t start = 0;

        while (start <= file.size())
        {
            const auto end = std::min (file.find ('/', start), file.size());
            const auto part = file.substr (start, end - start);

            if (part.empty() || part == "." || part == "..")
                return false;

            start = end + 1;
        }

        return true;
    }

    std::string writeGrooveIndex (std::vector<LibraryEntry> entries)
    {
        std::ranges::sort (entries, [] (const LibraryEntry& a, const LibraryEntry& b)
                           { return std::tie (a.style, a.part, a.name, a.id) < std::tie (b.style, b.part, b.name, b.id); });

        juce::Array<juce::var> grooves;

        for (const auto& entry : entries)
            grooves.add (toVar (entry));

        const juce::DynamicObject::Ptr root { new juce::DynamicObject() };
        root->setProperty ("version", indexVersion);
        root->setProperty ("grooves", grooves);

        const auto options = juce::JSON::FormatOptions {}.withSpacing (juce::JSON::Spacing::multiLine);
        return (juce::JSON::toString (juce::var { root.get() }, options) + "\n").toStdString();
    }

    GrooveIndexResult readGrooveIndex (std::string_view json)
    {
        GrooveIndexResult result;
        juce::var root;

        if (const auto parsed = juce::JSON::parse (juce::String::fromUTF8 (json.data(), static_cast<int> (json.size())), root); parsed.failed())
        {
            result.error = "the index is not valid JSON";
            return result;
        }

        const auto* const object = root.getDynamicObject();

        if (object == nullptr || wholeNumber (object->getProperty ("version"), indexVersion, indexVersion) != indexVersion)
        {
            result.error = "the index has an unknown version";
            return result;
        }

        const auto* const grooves = object->getProperty ("grooves").getArray();

        if (grooves == nullptr)
        {
            result.error = "the index has no groove list";
            return result;
        }

        std::set<std::string> ids;

        for (int i = 0; i < grooves->size(); ++i)
        {
            const auto entry = entryOf (grooves->getReference (i));

            if (! entry.has_value())
            {
                result.entries.clear();
                result.error = "groove " + std::to_string (i + 1) + " of the index is invalid";
                return result;
            }

            if (! ids.insert (entry->id).second)
            {
                result.entries.clear();
                result.error = "the id \"" + entry->id + "\" is in the index twice";
                return result;
            }

            result.entries.push_back (*entry);
        }

        return result;
    }
} // namespace dc
