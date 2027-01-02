#include "AudioHost.h"

#include <juce_audio_utils/juce_audio_utils.h>

namespace dc::app
{
    namespace
    {
        constexpr int outputChannels = 2;
    } // namespace

    AudioHost::AudioHost (DrumEngine& drumEngine, AppSettings& appSettings)
        : engine (drumEngine),
          settings (appSettings)
    {
        const auto savedState = settings.audioDeviceState();
        const auto error = deviceManager.initialise (0, outputChannels, savedState.get(), true);

        if (error.isNotEmpty())
            juce::Logger::writeToLog ("Audio device: " + error);

        deviceManager.addAudioCallback (this);
        deviceManager.addChangeListener (this);
    }

    AudioHost::~AudioHost()
    {
        deviceManager.removeChangeListener (this);
        deviceManager.removeAudioCallback (this);
        deviceManager.closeAudioDevice();
    }

    void AudioHost::showSettingsDialog()
    {
        // The dialog is modal, but on macOS clicks still reach the WebView behind it.
        if (settingsDialog != nullptr)
        {
            settingsDialog->toFront (true);
            return;
        }

        auto selector = std::make_unique<juce::AudioDeviceSelectorComponent> (deviceManager, 0, 0, outputChannels, outputChannels, false, false, true, false);
        selector->setSize (520, 420);

        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned (selector.release());
        options.dialogTitle = "Audio Settings";
        options.useNativeTitleBar = true;
        options.resizable = false;
        settingsDialog = options.launchAsync();
    }

    void AudioHost::audioDeviceIOCallbackWithContext (const float* const*,
                                                      int,
                                                      float* const* outputChannelData,
                                                      int numOutputChannels,
                                                      int numSamples,
                                                      const juce::AudioIODeviceCallbackContext&)
    {
        // Refers to the device's buffers; no allocation for up to 32 channels.
        juce::AudioBuffer<float> output (outputChannelData, numOutputChannels, numSamples);
        engine.process (output, 0, numSamples);
    }

    void AudioHost::audioDeviceAboutToStart (juce::AudioIODevice* device)
    {
        engine.prepare (device->getCurrentSampleRate());
    }

    void AudioHost::audioDeviceStopped() {}

    void AudioHost::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        const auto state = deviceManager.createStateXml();
        settings.setAudioDeviceState (state.get());
    }
} // namespace dc::app
