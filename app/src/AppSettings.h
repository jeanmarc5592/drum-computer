#pragma once

#include <juce_data_structures/juce_data_structures.h>

#include <memory>
#include <string>

namespace dc::app
{
    /** The transport settings that survive a restart. BPM and time signature are not among
        them: they come from the groove file each time it loads. */
    struct TransportPreferences
    {
        bool loop = true;
        bool metronome = true;
        bool countIn = false;
        float grooveVolume = 1.0f;
        float metronomeVolume = 1.0f;
        float humanizeTiming = 0.0f;
        float humanizeVelocity = 0.0f;
    };

    /** Settings that survive a restart: the audio device setup, the last kit and groove, and the
        transport preferences. Message thread only. */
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

        /** The last groove that loaded from a file, or juce::File() if there is none. Setting it
            clears the library groove. */
        [[nodiscard]] juce::File grooveFile() const;
        void setGrooveFile (const juce::File& groove);

        /** The id of the last groove used from the library, or an empty string. Setting it clears
            the groove file. */
        [[nodiscard]] std::string grooveLibraryId() const;
        void setGrooveLibraryId (const std::string& id);

        /** The project that was open last, or juce::File() if there is none (docs/PLAN_M6.md). */
        [[nodiscard]] juce::File lastProjectFile() const;
        void setLastProjectFile (const juce::File& project);

        /** The recent projects, as juce::RecentlyOpenedFilesList::toString() writes them. */
        [[nodiscard]] juce::String recentProjects() const;
        void setRecentProjects (const juce::String& recent);

        /** The folder of the settings file; My grooves lives in it (docs/PLAN_M4.md). */
        [[nodiscard]] juce::File folder() const;

        /** Values out of range in the settings file fall back to the defaults. */
        [[nodiscard]] TransportPreferences transportPreferences() const;
        void setTransportPreferences (const TransportPreferences& preferences);

    private:
        mutable juce::ApplicationProperties properties; // creates its file object lazily

        [[nodiscard]] juce::PropertiesFile& file() const;
        [[nodiscard]] juce::File fileSetting (const char* key) const;
        void setFileSetting (const char* key, const juce::File& value);

        JUCE_DECLARE_NON_COPYABLE (AppSettings)
    };
} // namespace dc::app
