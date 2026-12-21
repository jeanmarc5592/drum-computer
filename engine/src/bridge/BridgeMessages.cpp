#include <dc/engine/bridge/BridgeMessages.h>

#include <algorithm>
#include <array>
#include <cmath>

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
        juce::Array<juce::var> notes;

        for (const auto note : state.availableNotes)
            notes.add (note);

        juce::Array<juce::var> warnings;
        const auto sent = std::min (state.warnings.size(), maxWarningsSent);

        for (std::size_t i = 0; i < sent; ++i)
            warnings.add (juce::String (state.warnings[i]));

        if (state.warnings.size() > sent)
            warnings.add ("... and " + juce::String (state.warnings.size() - sent) + " more warnings");

        const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
        object->setProperty ("status", statusName (state.status));
        object->setProperty ("kitName", juce::String (state.kitName));
        object->setProperty ("progress", static_cast<double> (state.progress));
        object->setProperty ("availableNotes", notes);
        object->setProperty ("warnings", warnings);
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
} // namespace dc::bridge
