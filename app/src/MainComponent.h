#pragma once

#include "AppSettings.h"
#include "AudioHost.h"
#include "BackgroundKitLoader.h"

#include <dc/engine/DrumEngine.h>
#include <dc/engine/bridge/BridgeMessages.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <optional>
#include <string>

namespace dc::app
{
    /** A WebBrowserComponent that refuses to navigate away from our own UI. */
    class UiBrowser : public juce::WebBrowserComponent
    {
    public:
        using WebBrowserComponent::WebBrowserComponent;

        bool pageAboutToLoad (const juce::String& newUrl) override;
    };

    /** Hosts the React UI and exposes the C++ <-> JS bridge (native functions and events). Owns the
        engine, the audio device and kit loading. */
    class MainComponent : public juce::Component,
                          private juce::Timer
    {
    public:
        MainComponent();
        ~MainComponent() override;

        void resized() override;

    private:
        using Completion = juce::WebBrowserComponent::NativeFunctionCompletion;

        // Declaration order matters: the audio host stops the device before the engine goes away,
        // and the loader stops before the engine and the settings it reports to.
        AppSettings settings;
        DrumEngine engine;
        AudioHost audio { engine, settings };
        BackgroundKitLoader loader;
        bridge::KitState kitState;
        bridge::GrooveState grooveState;
        std::unique_ptr<juce::FileChooser> kitChooser;
        std::unique_ptr<juce::FileChooser> grooveChooser;
        std::unique_ptr<juce::FileChooser> saveChooser;
        std::optional<Groove> pattern; // the groove playing, kept for saving
        PlayPosition lastPlayhead;
        bool lastPlayingSent = false;
        bool lastCountingInSent = false;
        bool uiReady = false;
        UiBrowser browser;

        juce::WebBrowserComponent::Options createBrowserOptions();

        void handlePing (const juce::Array<juce::var>& args, const Completion& complete) const;
        void handleUiReady (const Completion& complete);
        void handleChooseKit (const Completion& complete);
        void handleTriggerPad (const juce::Array<juce::var>& args, const Completion& complete);
        void handleOpenAudioSettings (const Completion& complete);
        void handleChooseGroove (const Completion& complete);
        void handleUpdateTransport (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetPattern (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSaveGroove (const Completion& complete);

        void startLoadingKit (const juce::File& sfzFile);
        void kitLoadProgressed (float progress);
        void kitLoadFinished (const juce::File& sfzFile, KitLoadResult result);
        void emitKitState();

        void loadGroove (const juce::File& midiFile);
        void usePattern (Groove groove, bool edited);
        [[nodiscard]] std::string saveGroove (const juce::File& midiFile);
        void restoreTransport();
        void saveTransportPreferences();
        void emitGrooveState();
        void emitTransportState();
        void emitPlayhead (const PlayPosition& position);

        void timerCallback() override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
} // namespace dc::app
