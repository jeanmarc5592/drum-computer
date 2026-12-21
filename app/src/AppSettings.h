#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <memory>

namespace dc::app
{
    /** Settings that survive a restart: the audio device setup and the last kit. Message thread only. */
    class AppSettings
    {
    public:
        AppSettings();
        ~AppSettings() = default;

        [[nodiscard]] std::unique_ptr<juce::XmlElement> audioDeviceState() const;
        void setAudioDeviceState (const juce::XmlElement* state);

        /** The last kit that loaded, or juce::File() if there is none. */
        [[nodiscard]] juce::File kitFile() const;
        void setKitFile (const juce::File& kit);

    private:
        mutable juce::ApplicationProperties properties; // creates its file object lazily

        [[nodiscard]] juce::PropertiesFile& file() const;

        JUCE_DECLARE_NON_COPYABLE (AppSettings)
    };
} // namespace dc::app
