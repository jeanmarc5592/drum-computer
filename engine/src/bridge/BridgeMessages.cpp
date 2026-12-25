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

        const char* padSampleStatusName (PadSampleStatus status)
        {
            switch (status)
            {
                case PadSampleStatus::loading:
                    return "loading";
                case PadSampleStatus::ready:
                    return "ready";
                case PadSampleStatus::missing:
                    return "missing";
                case PadSampleStatus::error:
                    return "error";
            }

            return "error";
        }

        juce::var padSamplesToArray (const std::vector<PadSampleState>& padSamples)
        {
            juce::Array<juce::var> entries;

            for (const auto& padSample : padSamples)
            {
                const juce::DynamicObject::Ptr entry { new juce::DynamicObject() };
                entry->setProperty ("note", padSample.note);
                entry->setProperty ("name", juce::String (padSample.name));
                entry->setProperty ("status", padSampleStatusName (padSample.status));
                entry->setProperty ("path", juce::String (padSample.path));
                entry->setProperty ("error", juce::String (padSample.error));
                entries.add (juce::var { entry.get() });
            }

            return entries;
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
        object->setProperty ("padSamples", padSamplesToArray (state.padSamples));
        return juce::var { object.get() };
    }

    std::optional<int> parsePadNoteArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1)
            return std::nullopt;

        return wholeNumberInRange (args[0], 0, 127);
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

    juce::var playheadToVar (const PlayPosition& position, const std::vector<PlayedHit>& hits)
    {
        juce::Array<juce::var> hitList;
        hitList.ensureStorageAllocated (static_cast<int> (hits.size()));

        for (const auto& hit : hits)
        {
            const juce::DynamicObject::Ptr entry { new juce::DynamicObject() };
            entry->setProperty ("note", hit.note);
            entry->setProperty ("velocity", hit.velocity);
            hitList.add (juce::var { entry.get() });
        }

        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("playing", position.playing);
        object->setProperty ("countingIn", position.countingIn);
        object->setProperty ("bar", static_cast<juce::int64> (position.bar));
        object->setProperty ("beat", position.beat);
        object->setProperty ("tick", position.tick);
        object->setProperty ("hits", hitList);
        return juce::var { object.get() };
    }

    namespace
    {
        /** A pattern object as setPattern and setSong send it; error says what is wrong. */
        std::optional<Groove> parsePattern (const juce::var& value, std::string& error)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr)
            {
                error = "the pattern must be an object";
                return std::nullopt;
            }

            const auto& name = object->getProperty ("name");

            if (! name.isString() || name.toString().length() > maxPatternNameLength)
            {
                error = "the name must be a string of at most 200 characters";
                return std::nullopt;
            }

            const auto timeSignature = parseTimeSignature (object->getProperty ("timeSignature"));

            if (! timeSignature.has_value())
            {
                error = "invalid time signature";
                return std::nullopt;
            }

            const auto bar = ticksPerBar (*timeSignature);
            const auto length = wholeTickInRange (object->getProperty ("lengthInTicks"), bar, maxGrooveBars * bar);

            if (! length.has_value() || *length % bar != 0)
            {
                error = "the length must be 1 to 64 whole bars";
                return std::nullopt;
            }

            const auto* const hitList = object->getProperty ("hits").getArray();

            if (hitList == nullptr)
            {
                error = "hits must be an array";
                return std::nullopt;
            }

            if (std::cmp_greater (hitList->size(), maxGrooveHits))
            {
                error = "more than " + std::to_string (maxGrooveHits) + " hits";
                return std::nullopt;
            }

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
                {
                    error = "each hit needs a tick within the pattern, a note (0-127) and a velocity (1-127)";
                    return std::nullopt;
                }

                groove.hits.push_back ({ .tick = *tick, .note = *note, .velocity = *velocity });
            }

            std::ranges::stable_sort (groove.hits, {}, &GrooveHit::tick);
            return groove;
        }

        /** True if value is an object with exactly the given property names. */
        bool hasExactly (const juce::var& value, std::initializer_list<const char*> names)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr || object->getProperties().size() != static_cast<int> (names.size()))
                return false;

            return std::ranges::all_of (names, [object] (const char* name)
                                        { return object->hasProperty (name); });
        }
    } // namespace

    PatternParseResult parseSetPatternArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! args[0].isObject())
            return { .groove = std::nullopt, .error = "setPattern: expects one object" };

        std::string error;
        auto groove = parsePattern (args[0], error);

        if (! groove.has_value())
            return { .groove = std::nullopt, .error = "setPattern: " + error };

        return { .groove = std::move (groove), .error = {} };
    }

    namespace
    {
        constexpr const char* clipFieldsMessage = "each clip needs startBar (0-999), lengthBars (1-256), groove, fill (a pattern or null) and crashOnDownbeat";

        /** One clip of setSong; adds its hits to hitCount and fails beyond the song's limit. */
        std::optional<SongClip> parseClip (const juce::var& value, std::size_t& hitCount, std::string& error)
        {
            if (! hasExactly (value, { "startBar", "lengthBars", "groove", "fill", "crashOnDownbeat" }))
            {
                error = clipFieldsMessage;
                return std::nullopt;
            }

            const auto startBar = wholeTickInRange (value["startBar"], 0, maxSongBars - 1);
            const auto lengthBars = wholeTickInRange (value["lengthBars"], 1, maxClipBars);
            const auto& fill = value["fill"];

            if (! startBar.has_value() || ! lengthBars.has_value() || ! value["crashOnDownbeat"].isBool() || ! (fill.isVoid() || fill.isUndefined() || fill.isObject()))
            {
                error = clipFieldsMessage;
                return std::nullopt;
            }

            const auto where = "the clip at bar " + std::to_string (*startBar + 1);
            SongClip clip { .startBar = *startBar, .lengthBars = *lengthBars, .groove = {}, .fill = std::nullopt, .crashOnDownbeat = static_cast<bool> (value["crashOnDownbeat"]) };

            std::string patternError;
            auto groove = parsePattern (value["groove"], patternError);

            if (! groove.has_value())
            {
                error = where + ": " + patternError;
                return std::nullopt;
            }

            clip.groove = std::move (*groove);
            hitCount += clip.groove.hits.size();

            if (fill.isObject())
            {
                clip.fill = parsePattern (fill, patternError);

                if (! clip.fill.has_value())
                {
                    error = "the fill of " + where + ": " + patternError;
                    return std::nullopt;
                }

                hitCount += clip.fill->hits.size();
            }

            if (hitCount > maxSongHits)
            {
                error = "the clips hold more than " + std::to_string (maxSongHits) + " hits";
                return std::nullopt;
            }

            return clip;
        }

        std::optional<std::vector<TempoChange>> parseTempoChanges (const juce::var& value, std::string& error)
        {
            const auto* const list = value.getArray();

            if (list == nullptr || std::cmp_greater (list->size(), maxTempoChanges))
            {
                error = "tempoChanges must be a list of at most " + std::to_string (maxTempoChanges) + " changes";
                return std::nullopt;
            }

            std::vector<TempoChange> changes;
            changes.reserve (static_cast<std::size_t> (list->size()));

            for (const auto& item : *list)
            {
                const auto bar = wholeTickInRange (item["bar"], 0, maxSongBars - 1);
                const auto bpm = numberInRange (item["bpm"], minBpm, maxBpm);

                if (! hasExactly (item, { "bar", "bpm" }) || ! bar.has_value() || ! bpm.has_value())
                {
                    error = "each tempo change needs a bar (0-999) and a bpm (20-300)";
                    return std::nullopt;
                }

                changes.push_back ({ .bar = *bar, .bpm = *bpm });
            }

            return changes;
        }
    } // namespace

    SongParseResult parseSetSongArgs (const juce::Array<juce::var>& args)
    {
        const auto fail = [] (const std::string& message)
        { return SongParseResult { .song = std::nullopt, .error = "setSong: " + message }; };

        if (args.size() != 1 || ! hasExactly (args[0], { "clips", "tempoChanges", "loopRange" }))
            return fail ("expects one object with clips, tempoChanges and loopRange");

        const auto& argument = args[0];
        const auto* const clipList = argument["clips"].getArray();

        if (clipList == nullptr || std::cmp_greater (clipList->size(), maxSongBars))
            return fail ("clips must be a list of at most " + std::to_string (maxSongBars) + " clips");

        SongDescription song;
        song.clips.reserve (static_cast<std::size_t> (clipList->size()));
        std::size_t hitCount = 0;
        std::string error;

        for (const auto& item : *clipList)
        {
            auto clip = parseClip (item, hitCount, error);

            if (! clip.has_value())
                return fail (error);

            song.clips.push_back (std::move (*clip));
        }

        auto tempoChanges = parseTempoChanges (argument["tempoChanges"], error);

        if (! tempoChanges.has_value())
            return fail (error);

        song.tempoChanges = std::move (*tempoChanges);

        const auto& loopRange = argument["loopRange"];

        if (loopRange.isObject())
        {
            const auto startBar = wholeTickInRange (loopRange["startBar"], 0, maxSongBars - 1);
            const auto endBar = wholeTickInRange (loopRange["endBar"], 1, maxSongBars);

            if (! hasExactly (loopRange, { "startBar", "endBar" }) || ! startBar.has_value() || ! endBar.has_value())
                return fail ("the loop range needs startBar (0-999) and endBar (1-1000)");

            song.loopRange = BarRange { .startBar = *startBar, .endBar = *endBar };
        }
        else if (! loopRange.isVoid() && ! loopRange.isUndefined())
        {
            return fail ("the loop range must be an object or null");
        }

        return { .song = std::move (song), .error = {} };
    }

    juce::var patternToVar (const Groove& groove)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("name", juce::String (groove.name));
        object->setProperty ("hits", hitsToVar (groove.hits));
        object->setProperty ("lengthInTicks", static_cast<juce::int64> (groove.lengthInTicks));
        object->setProperty ("timeSignature", timeSignatureToVar (groove.timeSignature));
        return juce::var { object.get() };
    }

    std::optional<PlaySource> parsePlaySourceArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! args[0].isString())
            return std::nullopt;

        const auto name = args[0].toString();

        if (name == "pattern")
            return PlaySource::pattern;

        if (name == "song")
            return PlaySource::song;

        return std::nullopt;
    }

    std::optional<std::int64_t> parseSongPositionArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1)
            return std::nullopt;

        return wholeTickInRange (args[0], 0, maxSongBars - 1);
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

    MixerParseResult parseSetMixerArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || args[0].getDynamicObject() == nullptr)
            return { .mixer = std::nullopt, .error = "setMixer expects one mixer object" };

        std::string error;
        auto mixer = parseMixer (args[0], error);
        return { .mixer = mixer, .error = mixer.has_value() ? std::string() : "setMixer: " + error };
    }

    juce::var metersToVar (const MixerMeters& meters)
    {
        juce::Array<juce::var> channels;

        for (const auto peak : meters.channels)
            channels.add (peak);

        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("channels", channels);
        object->setProperty ("master", meters.master);
        object->setProperty ("limiterGain", meters.limiterGain);
        return juce::var { object.get() };
    }

    namespace
    {
        bool isWhole (const juce::var& value) noexcept
        {
            return (value.isInt() || value.isInt64() || value.isDouble()) && std::isfinite (static_cast<double> (value))
                   && std::floor (static_cast<double> (value)) == static_cast<double> (value);
        }

        bool hasKeys (const juce::var& value, std::initializer_list<const char*> keys)
        {
            const auto* const object = value.getDynamicObject();

            if (object == nullptr || object->getProperties().size() != static_cast<int> (keys.size()))
                return false;

            return std::ranges::all_of (keys, [object] (const char* key)
                                        { return object->hasProperty (key); });
        }

        std::optional<ExportSource> parseExportSource (const juce::var& object)
        {
            ExportSource source;
            const auto& kind = object["source"];

            if (! kind.isString() || (kind.toString() != "song" && kind.toString() != "pattern"))
                return std::nullopt;

            source.song = kind.toString() == "song";

            if (const auto& range = object["range"]; ! range.isVoid() && range != juce::var())
            {
                if (! hasKeys (range, { "startBar", "endBar" }) || ! isWhole (range["startBar"]) || ! isWhole (range["endBar"]))
                    return std::nullopt;

                const auto start = static_cast<std::int64_t> (static_cast<double> (range["startBar"]));
                const auto end = static_cast<std::int64_t> (static_cast<double> (range["endBar"]));

                if (start < 0 || end <= start || end > maxSongBars)
                    return std::nullopt;

                source.range = BarRange { .startBar = start, .endBar = end };
            }

            const auto& repeats = object["repeats"];

            if (! isWhole (repeats) || static_cast<double> (repeats) < 1.0 || static_cast<double> (repeats) > maxExportRepeats)
                return std::nullopt;

            source.repeats = static_cast<int> (static_cast<double> (repeats));
            return source;
        }
    } // namespace

    std::optional<ExportAudioRequest> parseExportAudioArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! hasKeys (args[0], { "source", "range", "repeats", "sampleRate", "bitDepth" }))
            return std::nullopt;

        const auto& object = args[0];
        auto source = parseExportSource (object);

        if (! source.has_value() || ! isWhole (object["sampleRate"]) || ! isWhole (object["bitDepth"]))
            return std::nullopt;

        const auto rate = static_cast<int> (static_cast<double> (object["sampleRate"]));
        const auto bits = static_cast<int> (static_cast<double> (object["bitDepth"]));

        if (rate != 44100 && rate != 48000 && rate != 96000)
            return std::nullopt;

        if (bits != 16 && bits != 24 && bits != 32)
            return std::nullopt;

        const auto depth = bits == 16 ? WavBitDepth::int16 : (bits == 24 ? WavBitDepth::int24 : WavBitDepth::float32);
        return ExportAudioRequest { .source = *source, .wav = { .sampleRate = static_cast<double> (rate), .bitDepth = depth } };
    }

    std::optional<ExportMidiRequest> parseExportMidiArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! hasKeys (args[0], { "source", "range", "repeats", "humanize" }) || ! args[0]["humanize"].isBool())
            return std::nullopt;

        auto source = parseExportSource (args[0]);

        if (! source.has_value())
            return std::nullopt;

        return ExportMidiRequest { .source = *source, .humanize = static_cast<bool> (args[0]["humanize"]) };
    }

    juce::var exportProgressToVar (double fraction)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("fraction", std::clamp (fraction, 0.0, 1.0));
        return juce::var { object.get() };
    }

    juce::var exportResultToVar (const ExportResult& result)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("ok", result.ok);

        if (result.ok)
        {
            object->setProperty ("cancelled", result.cancelled);
            object->setProperty ("path", juce::String (result.path));
        }
        else
        {
            object->setProperty ("error", juce::String (result.error));
        }

        return juce::var { object.get() };
    }

    std::optional<ProvidedProjectState> parseProvideProjectStateArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 2 || ! isWhole (args[0]) || args[1].getDynamicObject() == nullptr)
            return std::nullopt;

        return ProvidedProjectState { .requestId = static_cast<std::int64_t> (static_cast<double> (args[0])), .ui = args[1] };
    }

    std::optional<bool> parseProjectDirtyArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! args[0].isBool())
            return std::nullopt;

        return static_cast<bool> (args[0]);
    }

    std::optional<ProjectCommand> parseProjectCommandArgs (const juce::Array<juce::var>& args)
    {
        if (args.size() != 1 || ! args[0].isString())
            return std::nullopt;

        const auto name = args[0].toString();

        if (name == "new")
            return ProjectCommand::newProject;
        if (name == "open")
            return ProjectCommand::open;
        if (name == "save")
            return ProjectCommand::save;
        if (name == "saveAs")
            return ProjectCommand::saveAs;

        return std::nullopt;
    }

    juce::var projectStateRequestToVar (std::int64_t requestId)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("requestId", static_cast<juce::int64> (requestId));
        return juce::var { object.get() };
    }

    juce::var projectLoadedToVar (const juce::var& ui, const MixerSettings& mixer, const std::optional<std::string>& missingKit)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("ui", ui.getDynamicObject() != nullptr ? ui : juce::var (new juce::DynamicObject()));
        object->setProperty ("mixer", mixerToVar (mixer));
        object->setProperty ("missingKit", missingKit.has_value() ? juce::var (juce::String (*missingKit)) : juce::var());
        return juce::var { object.get() };
    }

    juce::var projectSavedToVar (std::int64_t requestId)
    {
        return projectStateRequestToVar (requestId);
    }

    juce::var projectInfoToVar (const std::string& name, const std::string& path, bool dirty)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("name", juce::String (name));
        object->setProperty ("path", juce::String (path));
        object->setProperty ("dirty", dirty);
        return juce::var { object.get() };
    }
} // namespace dc::bridge
