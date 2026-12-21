#include <dc/engine/bridge/BridgeMessages.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <set>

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
        return juce::var { object.get() };
    }

    juce::var transportStateToVar (const TransportState& state)
    {
        const juce::DynamicObject::Ptr timeSignature { new juce::DynamicObject() };
        timeSignature->setProperty ("numerator", state.settings.timeSignature.numerator);
        timeSignature->setProperty ("denominator", state.settings.timeSignature.denominator);

        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("playing", state.playing);
        object->setProperty ("countingIn", state.countingIn);
        object->setProperty ("bpm", state.settings.bpm);
        object->setProperty ("timeSignature", juce::var { timeSignature.get() });
        object->setProperty ("loop", state.settings.loop);
        object->setProperty ("metronome", state.metronome);
        object->setProperty ("countIn", state.settings.countIn);
        object->setProperty ("grooveVolume", static_cast<double> (state.grooveVolume));
        object->setProperty ("metronomeVolume", static_cast<double> (state.metronomeVolume));
        return juce::var { object.get() };
    }

    juce::var playheadToVar (const PlayPosition& position)
    {
        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("playing", position.playing);
        object->setProperty ("countingIn", position.countingIn);
        object->setProperty ("bar", static_cast<juce::int64> (position.bar));
        object->setProperty ("beat", position.beat);
        return juce::var { object.get() };
    }

    std::vector<int> grooveNotes (const Groove& groove)
    {
        std::set<int> notes;
        for (const auto& hit : groove.hits)
            notes.insert (hit.note);
        return { notes.begin(), notes.end() };
    }
} // namespace dc::bridge
