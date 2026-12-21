#include "AppSettings.h"

namespace dc::app
{
    namespace
    {
        constexpr const char* audioDeviceStateKey = "audioDeviceState";
        constexpr const char* kitFileKey = "kitFile";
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

    juce::File AppSettings::kitFile() const
    {
        const auto path = file().getValue (kitFileKey);
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    void AppSettings::setKitFile (const juce::File& kit)
    {
        file().setValue (kitFileKey, kit.getFullPathName());
        file().saveIfNeeded();
    }
} // namespace dc::app
