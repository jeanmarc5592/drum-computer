#include <dc/engine/bridge/BridgeMessages.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <utility>

namespace dc::bridge
{
    namespace
    {
        /** A whole number within [minimum, maximum], as JS sends it (int or double). */
        std::optional<int> wholeNumberInRange (const juce::var& value, int minimum, int maximum)
        {
            if (! (value.isInt() || value.isInt64() || value.isDouble()))
                return std::nullopt;

            const auto number = static_cast<double> (value);

            if (! std::isfinite (number) || std::floor (number) != number || number < minimum || number > maximum)
                return std::nullopt;

            return static_cast<int> (number);
        }

        bool isNumber (const juce::var& value)
        {
            return (value.isInt() || value.isInt64() || value.isDouble()) && std::isfinite (static_cast<double> (value));
        }

        std::optional<double> numberInRange (const juce::var& value, double minimum, double maximum)
        {
            if (! isNumber (value))
                return std::nullopt;

            const auto number = static_cast<double> (value);
            return number >= minimum && number <= maximum ? std::optional { number } : std::nullopt;
        }

        std::optional<TimeSignature> parseTimeSignature (const juce::var& value)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr || object->getProperties().size() != 2)
                return std::nullopt;

            const auto numerator = wholeNumberInRange (object->getProperty ("numerator"), 1, 16);
            const auto denominator = wholeNumberInRange (object->getProperty ("denominator"), 1, 16);

            if (! numerator.has_value() || ! denominator.has_value())
                return std::nullopt;

            const TimeSignature result { .numerator = *numerator, .denominator = *denominator };
            return isSupportedTimeSignature (result) ? std::optional { result } : std::nullopt;
        }

        /** Applies one field of updateTransport; returns false if the name or value is invalid. */
        bool parseTransportField (const juce::Identifier& name, const juce::var& value, TransportUpdate& update)
        {
            const auto flag = [&value] (std::optional<bool>& target)
            {
                if (! value.isBool())
                    return false;

                target = static_cast<bool> (value);
                return true;
            };

            const auto volume = [&value] (std::optional<float>& target)
            {
                const auto number = numberInRange (value, 0.0, 1.0);
                if (number.has_value())
                    target = static_cast<float> (*number);
                return number.has_value();
            };

            if (name == juce::Identifier ("playing"))
                return flag (update.playing);
            if (name == juce::Identifier ("loop"))
                return flag (update.loop);
            if (name == juce::Identifier ("metronome"))
                return flag (update.metronome);
            if (name == juce::Identifier ("countIn"))
                return flag (update.countIn);
            if (name == juce::Identifier ("grooveVolume"))
                return volume (update.grooveVolume);
            if (name == juce::Identifier ("metronomeVolume"))
                return volume (update.metronomeVolume);
            if (name == juce::Identifier ("humanizeTiming"))
                return volume (update.humanizeTiming);
            if (name == juce::Identifier ("humanizeVelocity"))
                return volume (update.humanizeVelocity);

            if (name == juce::Identifier ("bpm"))
            {
                update.bpm = numberInRange (value, minBpm, maxBpm);
                return update.bpm.has_value();
            }

            if (name == juce::Identifier ("timeSignature"))
            {
                update.timeSignature = parseTimeSignature (value);
                return update.timeSignature.has_value();
            }

            return false;
        }

        juce::Array<juce::var> toArray (const std::vector<int>& values)
        {
            juce::Array<juce::var> result;
            for (const auto value : values)
                result.add (value);
            return result;
        }

        juce::Array<juce::var> warningsToArray (const std::vector<std::string>& warnings)
        {
            juce::Array<juce::var> result;
            const auto sent = std::min (warnings.size(), maxWarningsSent);

            for (std::size_t i = 0; i < sent; ++i)
                result.add (juce::String (warnings[i]));

            if (warnings.size() > sent)
                result.add ("... and " + juce::String (warnings.size() - sent) + " more warnings");

            return result;
        }

        /** A whole number within [minimum, maximum] as a 64-bit value (ticks can exceed int). */
        std::optional<std::int64_t> wholeTickInRange (const juce::var& value, std::int64_t minimum, std::int64_t maximum)
        {
            if (! isNumber (value))
                return std::nullopt;

            const auto number = static_cast<double> (value);

            if (std::floor (number) != number || number < static_cast<double> (minimum) || number > static_cast<double> (maximum))
                return std::nullopt;

            return static_cast<std::int64_t> (number);
        }

        juce::var timeSignatureToVar (TimeSignature value)
        {
            const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
            object->setProperty ("numerator", value.numerator);
            object->setProperty ("denominator", value.denominator);
            return juce::var { object.get() };
        }

        juce::var hitsToVar (const std::vector<GrooveHit>& hits)
        {
            juce::Array<juce::var> result;
            result.ensureStorageAllocated (static_cast<int> (hits.size()));

            for (const auto& hit : hits)
            {
                const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
                object->setProperty ("tick", static_cast<juce::int64> (hit.tick));
                object->setProperty ("note", hit.note);
                object->setProperty ("velocity", hit.velocity);
                result.add (juce::var { object.get() });
            }

            return result;
        }

        juce::String grooveStatusName (GrooveStatus status)
        {
            switch (status)
            {
                case GrooveStatus::idle:
                    return "idle";
                case GrooveStatus::ready:
                    return "ready";
                case GrooveStatus::error:
                    return "error";
            }

            return "idle";
        }

        juce::String statusName (KitStatus status)
        {
            switch (status)
            {
                case KitStatus::idle:
                    return "idle";
                case KitStatus::loading:
                    return "loading";
                case KitStatus::ready:
                    return "ready";
                case KitStatus::error:
                    return "error";
            }

            return "idle";
        }
    } // namespace

    std::optional<PadHit> parseTriggerPadArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 2)
            return std::nullopt;

        const auto note = wholeNumberInRange (args[0], 0, 127);
        const auto velocity = wholeNumberInRange (args[1], 1, 127);

        if (! note.has_value() || ! velocity.has_value())
            return std::nullopt;

        return PadHit { .note = *note, .velocity = *velocity };
    }

    juce::var toVar (const KitState& state)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("status", statusName (state.status));
        object->setProperty ("kitName", juce::String (state.kitName));
        object->setProperty ("progress", static_cast<double> (state.progress));
        object->setProperty ("availableNotes", toArray (state.availableNotes));
        object->setProperty ("warnings", warningsToArray (state.warnings));
        object->setProperty ("error", juce::String (state.error));
        return juce::var { object.get() };
    }

    std::vector<int> availableNotes (const Kit& kit)
    {
        std::array<bool, 128> covered {};

        for (const auto& region : kit.regions)
            for (auto note = std::max (region.lokey, 0); note <= std::min (region.hikey, 127); ++note)
                covered.at (static_cast<std::size_t> (note)) = true;

        std::vector<int> notes;

        for (std::size_t note = 0; note < covered.size(); ++note)
            if (covered.at (note))
                notes.push_back (static_cast<int> (note));

        return notes;
    }

    TransportUpdateResult parseUpdateTransportArgs (const juce::Array<juce::var>& args)
    {
        const auto* const object = args.size() == 1 ? args[0].getDynamicObject() : nullptr;

        if (object == nullptr)
            return { .update = std::nullopt, .error = "updateTransport expects one object" };

        TransportUpdate update;

        for (const auto& property : object->getProperties())
            if (! parseTransportField (property.name, property.value, update))
                return { .update = std::nullopt, .error = "updateTransport: invalid or unknown field '" + property.name.toString().toStdString() + "'" };

        return { .update = update, .error = {} };
    }

    juce::var grooveStateToVar (const GrooveState& state)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("status", grooveStatusName (state.status));
        object->setProperty ("name", juce::String (state.name));
        object->setProperty ("bars", static_cast<juce::int64> (state.bars));
        object->setProperty ("notes", toArray (state.notes));
        object->setProperty ("warnings", warningsToArray (state.warnings));
        object->setProperty ("error", juce::String (state.error));
        object->setProperty ("hits", hitsToVar (state.hits));
        object->setProperty ("lengthInTicks", static_cast<juce::int64> (state.lengthInTicks));
        object->setProperty ("timeSignature", timeSignatureToVar (state.timeSignature));
        object->setProperty ("edited", state.edited);
        return juce::var { object.get() };
    }

    juce::var transportStateToVar (const TransportState& state)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("playing", state.playing);
        object->setProperty ("countingIn", state.countingIn);
        object->setProperty ("bpm", state.settings.bpm);
        object->setProperty ("timeSignature", timeSignatureToVar (state.settings.timeSignature));
        object->setProperty ("loop", state.settings.loop);
        object->setProperty ("metronome", state.metronome);
        object->setProperty ("countIn", state.settings.countIn);
        object->setProperty ("grooveVolume", static_cast<double> (state.grooveVolume));
        object->setProperty ("metronomeVolume", static_cast<double> (state.metronomeVolume));
        object->setProperty ("humanizeTiming", static_cast<double> (state.humanizeTiming));
        object->setProperty ("humanizeVelocity", static_cast<double> (state.humanizeVelocity));
        return juce::var { object.get() };
    }

    juce::var playheadToVar (const PlayPosition& position)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("playing", position.playing);
        object->setProperty ("countingIn", position.countingIn);
        object->setProperty ("bar", static_cast<juce::int64> (position.bar));
        object->setProperty ("beat", position.beat);
        object->setProperty ("tick", position.tick);
        return juce::var { object.get() };
    }

    PatternParseResult parseSetPatternArgs (const juce::Array<juce::var>& args)
    {
        const auto fail = [] (const std::string& message)
        { return PatternParseResult { .groove = std::nullopt, .error = "setPattern: " + message }; };

        const auto* const object = args.size() == 1 ? args[0].getDynamicObject() : nullptr;

        if (object == nullptr)
            return fail ("expects one object");

        const auto& name = object->getProperty ("name");

        if (! name.isString() || name.toString().length() > maxPatternNameLength)
            return fail ("the name must be a string of at most 200 characters");

        const auto timeSignature = parseTimeSignature (object->getProperty ("timeSignature"));

        if (! timeSignature.has_value())
            return fail ("invalid time signature");

        const auto bar = ticksPerBar (*timeSignature);
        const auto length = wholeTickInRange (object->getProperty ("lengthInTicks"), bar, maxGrooveBars * bar);

        if (! length.has_value() || *length % bar != 0)
            return fail ("the length must be 1 to 64 whole bars");

        const auto* const hitList = object->getProperty ("hits").getArray();

        if (hitList == nullptr)
            return fail ("hits must be an array");

        if (std::cmp_greater (hitList->size(), maxGrooveHits))
            return fail ("more than " + std::to_string (maxGrooveHits) + " hits");

        Groove groove;
        groove.name = name.toString().toStdString();
        groove.lengthInTicks = *length;
        groove.timeSignature = *timeSignature;
        groove.hits.reserve (static_cast<std::size_t> (hitList->size()));

        for (const auto& item : *hitList)
        {
            const auto tick = wholeTickInRange (item["tick"], 0, *length - 1);
            const auto note = wholeNumberInRange (item["note"], 0, 127);
            const auto velocity = wholeNumberInRange (item["velocity"], 1, 127);

            if (! item.isObject() || ! tick.has_value() || ! note.has_value() || ! velocity.has_value())
                return fail ("each hit needs a tick within the pattern, a note (0-127) and a velocity (1-127)");

            groove.hits.push_back ({ .tick = *tick, .note = *note, .velocity = *velocity });
        }

        std::ranges::stable_sort (groove.hits, {}, &GrooveHit::tick);
        return { .groove = std::move (groove), .error = {} };
    }

    std::vector<int> grooveNotes (const Groove& groove)
    {
        std::set<int> notes;
        for (const auto& hit : groove.hits)
            notes.insert (hit.note);
        return { notes.begin(), notes.end() };
    }
    namespace
    {
        constexpr int maxRequestTextLength = 200;

        /** The properties of the single object argument, if it has exactly the given names. */
        const juce::DynamicObject* objectWithExactly (const juce::Array<juce::var>& args, std::initializer_list<const char*> names)
        {
            const auto* const object = args.size() == 1 ? args[0].getDynamicObject() : nullptr;

            if (object == nullptr || object->getProperties().size() != static_cast<int> (names.size()))
                return nullptr;

            for (const auto* const name : names)
                if (! object->hasProperty (name))
                    return nullptr;

            return object;
        }

        std::optional<std::string> shortString (const juce::var& value)
        {
            if (! value.isString() || value.toString().length() > maxRequestTextLength)
                return std::nullopt;

            return value.toString().toStdString();
        }
    } // namespace

    std::optional<std::string> parseGrooveIdArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1)
            return std::nullopt;

        const auto id = shortString (args[0]);
        return id.has_value() && isValidGrooveId (*id) ? id : std::nullopt;
    }

    std::optional<ImportRequest> parseImportGroovesArgs (const juce::Array<juce::var>& args)
    {
        const auto* const object = objectWithExactly (args, { "style", "part" });

        if (object == nullptr)
            return std::nullopt;

        auto style = shortString (object->getProperty ("style"));
        auto part = shortString (object->getProperty ("part"));

        if (! style.has_value() || ! part.has_value())
            return std::nullopt;

        return ImportRequest { .style = std::move (*style), .part = std::move (*part) };
    }

    std::optional<RenameRequest> parseRenameGrooveArgs (const juce::Array<juce::var>& args)
    {
        const auto* const object = objectWithExactly (args, { "id", "name" });

        if (object == nullptr)
            return std::nullopt;

        auto id = shortString (object->getProperty ("id"));
        auto name = shortString (object->getProperty ("name"));

        if (! id.has_value() || ! isValidGrooveId (*id) || ! name.has_value())
            return std::nullopt;

        return RenameRequest { .id = std::move (*id), .name = std::move (*name) };
    }

    juce::var grooveLibraryToVar (const std::vector<LibraryEntry>& entries, const std::vector<std::string>& problems)
    {
        juce::Array<juce::var> grooves;

        for (const auto& entry : entries)
        {
            const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
            object->setProperty ("id", juce::String (entry.id));
            object->setProperty ("name", juce::String (entry.name));
            object->setProperty ("style", juce::String (entry.style));
            object->setProperty ("part", juce::String (entry.part));
            object->setProperty ("bpm", entry.bpm);
            object->setProperty ("timeSignature", timeSignatureToVar (entry.timeSignature));
            object->setProperty ("bars", static_cast<juce::int64> (entry.bars));
            object->setProperty ("source", juce::String (entry.source));
            grooves.add (juce::var { object.get() });
        }

        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("grooves", grooves);
        object->setProperty ("problems", warningsToArray (problems));
        return juce::var { object.get() };
    }

    juce::var libraryPreviewToVar (const std::string& previewId)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("id", juce::String (previewId));
        return juce::var { object.get() };
    }
} // namespace dc::bridge
