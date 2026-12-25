#pragma once

#include "AppSettings.h"
#include "AudioHost.h"
#include "BackgroundKitLoader.h"
#include "ExportJob.h"

#include "ShippedGrooveData.h"
#include <dc/engine/export/MidiExport.h>

#include <dc/engine/DrumEngine.h>
#include <dc/engine/bridge/BridgeMessages.h>
#include <dc/engine/library/GrooveLibrary.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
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
        GrooveLibrary library { shippedGrooveIndex(), readShippedGroove, settings.folder().getChildFile ("Grooves") };
        DrumEngine engine;
        AudioHost audio { engine, settings };
        BackgroundKitLoader loader;
        bridge::KitState kitState;
        bridge::GrooveState grooveState;
        std::unique_ptr<juce::FileChooser> kitChooser;
        std::unique_ptr<juce::FileChooser> grooveChooser;
        std::unique_ptr<juce::FileChooser> saveChooser;
        std::unique_ptr<juce::FileChooser> importChooser;
        std::unique_ptr<juce::FileChooser> exportChooser;
        std::function<void (const juce::File&)> exportChosen; // what to do with the file exportChooser picks
        std::unique_ptr<ExportJob> exportJob;
        double lastExportProgressSent = -1.0;
        std::optional<Groove> pattern; // the editor's groove, kept for saving and to come back after a preview

        // Preview (docs/PLAN_M4.md): a library groove plays in place of the pattern until it ends.
        std::string previewId; // empty when there is no preview
        bool previewStartedTransport = false; // the preview started playback, so its end stops it
        bool previewSawPlaying = false; // the transport ran during the preview, so a stop ends it
        TimeSignature timeSignatureBeforePreview;
        PlaySource sourceBeforePreview = PlaySource::pattern; // a preview plays as a pattern, even in the arranger
        PlayPosition lastPlayhead;
        bool lastPlayingSent = false;
        bool lastCountingInSent = false;
        bool uiReady = false;
        MixerSettings currentMixer; // as the UI last sent it; saved with the project
        bool metersWereSounding = false; // so one silent meters event follows the last sounding one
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
        void handlePreviewGroove (const juce::Array<juce::var>& args, const Completion& complete);
        void handleStopPreview (const Completion& complete);
        void handleUseGroove (const juce::Array<juce::var>& args, const Completion& complete);
        void handleImportGrooves (const juce::Array<juce::var>& args, const Completion& complete);
        void handleRenameGroove (const juce::Array<juce::var>& args, const Completion& complete);
        void handleRemoveGroove (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetSong (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetPlaySource (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetSongPosition (const juce::Array<juce::var>& args, const Completion& complete);
        void handleReadLibraryGroove (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetMixer (const juce::Array<juce::var>& args, const Completion& complete);
        void handleExportAudio (const juce::Array<juce::var>& args, const Completion& complete);
        void handleCancelExport (const Completion& complete);
        void handleExportMidi (const juce::Array<juce::var>& args, const Completion& complete);

        void startLoadingKit (const juce::File& sfzFile);
        void kitLoadProgressed (float progress);
        void kitLoadFinished (const juce::File& sfzFile, KitLoadResult result);
        void emitKitState();

        void loadGroove (const juce::File& midiFile);
        void usePattern (Groove groove, bool edited);
        [[nodiscard]] std::string saveGroove (const juce::File& midiFile);
        [[nodiscard]] std::string useLibraryGroove (const std::string& id, bool tempoFromGroove);
        void endPreview();
        void forgetPreview();
        void emitGrooveLibrary();
        void emitLibraryPreview();
        void restoreTransport();
        void saveTransportPreferences();
        void emitGrooveState();
        void emitTransportState();
        void emitPlayhead (const PlayPosition& position, const std::vector<PlayedHit>& hits);
        void emitMeters();
        void pollExport();
        [[nodiscard]] static bridge::ExportResult writeMidiExport (const juce::File& file, const Arrangement& music, std::optional<BarRange> range, MidiHumanize humanize, const std::string& name);
        [[nodiscard]] std::string exportName (const bridge::ExportSource& source) const;
        void chooseExportFile (const juce::String& title, const juce::String& extension, const bridge::ExportSource& source, std::function<void (const juce::File&)> chosen);

        void timerCallback() override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
} // namespace dc::app
