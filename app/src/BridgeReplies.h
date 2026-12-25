#pragma once

#include <juce_core/juce_core.h>

#include <initializer_list>
#include <utility>

namespace dc::app
{
    /** A reply object for a native function. */
    inline juce::var makeObject (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
    {
        auto object = juce::DynamicObject::Ptr { new juce::DynamicObject() };

        for (const auto& [name, value] : properties)
            object->setProperty (name, value);

        return juce::var { object.get() };
    }

    /** The reply of a native function that failed: {ok: false, error}. */
    inline juce::var failure (const juce::String& message)
    {
        return makeObject ({ { "ok", false }, { "error", message } });
    }
} // namespace dc::app
