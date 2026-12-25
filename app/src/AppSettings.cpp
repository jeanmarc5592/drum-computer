#include "AppSettings.h"

#include <cmath>

namespace dc::app
{
    namespace
    {
        constexpr const char* audioDeviceStateKey = "audioDeviceState";
        constexpr const char* kitFileKey = "kitFile";
        constexpr const char* grooveFileKey = "grooveFile";
        constexpr const char* grooveLibraryIdKey = "grooveLibraryId";
        constexpr const char* lastProjectFileKey = "lastProjectFile";
        constexpr const char* recentProjectsKey = "recentProjects";
        constexpr const char* loopKey = "loop";
        constexpr const char* metronomeKey = "metronome";
        constexpr const char* countInKey = "countIn";
        constexpr const char* grooveVolumeKey = "grooveVolume";
        constexpr const char* metronomeVolumeKey = "metronomeVolume";
        constexpr const char* humanizeTimingKey = "humanizeTiming";
        constexpr const char* humanizeVelocityKey = "humanizeVelocity";

        float volumeOr (const juce::PropertiesFile& file, const char* key, float fallback)
        {
            const auto value = file.getDoubleValue (key, static_cast<double> (fallback));
            return std::isfinite (value) && value >= 0.0 && value <= 1.0 ? static_cast<float> (value) : fallback;
        }
    } // namespace

    AppSettings::AppSettings()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = "DrumComputer";
        options.folderName = "DrumComputer";
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        properties.setStorageParameters (options);
    }

    juce::PropertiesFile& AppSettings::file() const
    {
        auto* const settings = properties.getUserSettings();
        jassert (settings != nullptr);
        return *settings;
    }

    std::unique_ptr<juce::XmlElement> AppSettings::audioDeviceState() const
    {
        return file().getXmlValue (audioDeviceStateKey);
    }

    void AppSettings::setAudioDeviceState (const juce::XmlElement* state)
    {
        file().setValue (audioDeviceStateKey, state);
        file().saveIfNeeded();
    }

    juce::File AppSettings::fileSetting (const char* key) const
    {
        const auto path = file().getValue (key);
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    void AppSettings::setFileSetting (const char* key, const juce::File& value)
    {
        file().setValue (key, value.getFullPathName());
        file().saveIfNeeded();
    }

    juce::File AppSettings::kitFile() const
    {
        return fileSetting (kitFileKey);
    }

    void AppSettings::setKitFile (const juce::File& kit)
    {
        setFileSetting (kitFileKey, kit);
    }

    juce::File AppSettings::lastProjectFile() const
    {
        return fileSetting (lastProjectFileKey);
    }

    void AppSettings::setLastProjectFile (const juce::File& project)
    {
        setFileSetting (lastProjectFileKey, project);
    }

    juce::String AppSettings::recentProjects() const
    {
        return file().getValue (recentProjectsKey);
    }

    void AppSettings::setRecentProjects (const juce::String& recent)
    {
        file().setValue (recentProjectsKey, recent);
        file().saveIfNeeded();
    }

    juce::File AppSettings::grooveFile() const
    {
        return fileSetting (grooveFileKey);
    }

    void AppSettings::setGrooveFile (const juce::File& groove)
    {
        file().removeValue (grooveLibraryIdKey);
        setFileSetting (grooveFileKey, groove);
    }

    std::string AppSettings::grooveLibraryId() const
    {
        return file().getValue (grooveLibraryIdKey).toStdString();
    }

    void AppSettings::setGrooveLibraryId (const std::string& id)
    {
        file().removeValue (grooveFileKey);
        file().setValue (grooveLibraryIdKey, juce::String (id));
        file().saveIfNeeded();
    }

    juce::File AppSettings::folder() const
    {
        return file().getFile().getParentDirectory();
    }

    TransportPreferences AppSettings::transportPreferences() const
    {
        const TransportPreferences defaults;
        const auto& settings = file();

        return { .loop = settings.getBoolValue (loopKey, defaults.loop),
                 .metronome = settings.getBoolValue (metronomeKey, defaults.metronome),
                 .countIn = settings.getBoolValue (countInKey, defaults.countIn),
                 .grooveVolume = volumeOr (settings, grooveVolumeKey, defaults.grooveVolume),
                 .metronomeVolume = volumeOr (settings, metronomeVolumeKey, defaults.metronomeVolume),
                 .humanizeTiming = volumeOr (settings, humanizeTimingKey, defaults.humanizeTiming),
                 .humanizeVelocity = volumeOr (settings, humanizeVelocityKey, defaults.humanizeVelocity) };
    }

    void AppSettings::setTransportPreferences (const TransportPreferences& preferences)
    {
        auto& settings = file();
        settings.setValue (loopKey, preferences.loop);
        settings.setValue (metronomeKey, preferences.metronome);
        settings.setValue (countInKey, preferences.countIn);
        settings.setValue (grooveVolumeKey, static_cast<double> (preferences.grooveVolume));
        settings.setValue (metronomeVolumeKey, static_cast<double> (preferences.metronomeVolume));
        settings.setValue (humanizeTimingKey, static_cast<double> (preferences.humanizeTiming));
        settings.setValue (humanizeVelocityKey, static_cast<double> (preferences.humanizeVelocity));
        settings.saveIfNeeded();
    }
} // namespace dc::app
