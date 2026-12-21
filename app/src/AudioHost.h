#pragma once

#include "AppSettings.h"

#include <dc/engine/DrumEngine.h>
#include <juce_audio_devices/juce_audio_devices.h>

namespace dc::app
{
    /** Opens the audio device, feeds it from the DrumEngine and remembers the device setup. */
    class AudioHost : private juce::AudioIODeviceCallback,
                      private juce::ChangeListener
    {
    public:
        AudioHost (DrumEngine& engine, AppSettings& settings);
        ~AudioHost() override;

        /** Opens JUCE's audio device settings in a window (output device, sample rate, buffer size). */
        void showSettingsDialog();

    private:
        DrumEngine& engine;
        AppSettings& settings;
        juce::AudioDeviceManager deviceManager;

        void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                               int numInputChannels,
                                               float* const* outputChannelData,
                                               int numOutputChannels,
                                               int numSamples,
                                               const juce::AudioIODeviceCallbackContext& context) override;
        void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
        void audioDeviceStopped() override;

        void changeListenerCallback (juce::ChangeBroadcaster* source) override;

        JUCE_DECLARE_NON_COPYABLE (AudioHost)
    };
} // namespace dc::app
