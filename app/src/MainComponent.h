#pragma once

#include "AppSettings.h"
#include "AudioHost.h"
#include "BackgroundKitLoader.h"
#include "BackgroundSampleLoader.h"
#include "ExportJob.h"
#include "ProjectMenu.h"

#include "ShippedGrooveData.h"
#include <dc/engine/export/MidiExport.h>

#include <dc/engine/DrumEngine.h>
#include <dc/engine/bridge/BridgeMessages.h>
#include <dc/engine/library/GrooveLibrary.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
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
                          public juce::ApplicationCommandTarget,
                          private juce::Timer
    {
    public:
        MainComponent();
        ~MainComponent() override;

        void resized() override;

        /** The File menu, for the window to show (docs/PLAN_M6.md). */
        [[nodiscard]] juce::MenuBarModel& menu() noexcept { return projectMenu; }
        [[nodiscard]] juce::ApplicationCommandManager& commandManager() noexcept { return commands; }

        /** Runs proceed once unsaved changes are saved or the user lets them go; does nothing
            when the user cancels. Quit, New and Open go through here. */
        void confirmDiscard (std::function<void()> proceed);

        ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
        void getAllCommands (juce::Array<juce::CommandID>& commandIds) override;
        void getCommandInfo (juce::CommandID commandId, juce::ApplicationCommandInfo& result) override;
        bool perform (const InvocationInfo& info) override;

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

        // Pad samples (docs/PLAN_M7.md): the loaded SFZ kit is kept apart and, with the pad
        // samples, composed into the kit that plays.
        struct PadSlot
        {
            juce::File file;
            std::shared_ptr<const SampleData> sample; // null until it loaded; the previous one while a new one loads
            bridge::PadSampleStatus status = bridge::PadSampleStatus::loading;
            std::string error;
            std::uint64_t job = 0; // the load whose result the slot waits for
        };

        std::unique_ptr<Kit> baseKit;
        std::map<int, PadSlot> padSlots; // by note
        std::uint64_t nextPadJob = 1;
        BackgroundSampleLoader sampleLoader;
        std::unique_ptr<juce::FileChooser> padSampleChooser;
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

        // Projects (docs/PLAN_M6.md): the app owns the file, the kit and the transport; the UI
        // owns the song, the pattern and the mixer and sends them when asked.
        struct AppPart
        {
            juce::String kitPath;
            juce::StringArray padSamples; // "note path" per pad sample, by note
            ProjectTransport transport;
        };

        struct PendingSave
        {
            std::int64_t requestId = 0;
            juce::File file;
            std::function<void()> then;
        };

        juce::ApplicationCommandManager commands;
        juce::RecentlyOpenedFilesList recentProjects;
        ProjectMenu projectMenu { commands, recentProjects, [this] (const juce::File& file)
                                  { openRecentProject (file); } };
        std::unique_ptr<juce::FileChooser> projectChooser;
        juce::File projectFile; // juce::File() until the first save
        juce::File projectKitFile; // the kit the project names, found or not
        AppPart savedAppPart;
        bool uiDirty = false;
        bool lastDirtySent = false;
        juce::String lastProjectNameSent;
        bool confirming = false; // a "Save changes?" question is open
        std::function<void()> afterConfirm; // what follows once the question is answered
        std::int64_t nextProjectRequest = 1;
        std::optional<PendingSave> pendingSave;
        std::optional<juce::var> projectToSend; // a projectLoaded event waiting for uiReady
        juce::ScopedMessageBox projectMessageBox; // closes with the component, so its callback never outlives it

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
        void handleProvideProjectState (const juce::Array<juce::var>& args, const Completion& complete);
        void handleSetProjectDirty (const juce::Array<juce::var>& args, const Completion& complete);
        void handleProjectCommand (const juce::Array<juce::var>& args, const Completion& complete);
        void handleChoosePadSample (const juce::Array<juce::var>& args, const Completion& complete);
        void handleClearPadSample (const juce::Array<juce::var>& args, const Completion& complete);

        void runProjectCommand (bridge::ProjectCommand command);
        void newProject();
        void chooseProjectToOpen();
        void openRecentProject (const juce::File& file);
        void chooseProjectFile (std::function<void()> then);
        void saveProject (const juce::File& file, std::function<void()> then);
        [[nodiscard]] std::string writeProjectFile (const juce::File& file, const juce::var& ui);
        [[nodiscard]] std::string openProject (const juce::File& file);
        void rememberProject (const juce::File& file);
        void sendLoadedProject (const juce::var& ui, const std::optional<std::string>& missingKit);
        [[nodiscard]] AppPart appPart() const;
        [[nodiscard]] bool projectDirty() const;
        [[nodiscard]] juce::String projectName() const;
        void emitProjectInfo (bool force);
        void showProjectError (const juce::String& title, const std::string& message);

        void startLoadingKit (const juce::File& sfzFile);
        void kitLoadProgressed (float progress);
        void kitLoadFinished (const juce::File& sfzFile, KitLoadResult result);
        void emitKitState();

        void startLoadingPadSample (int note, const juce::File& file);
        void padSampleLoaded (std::uint64_t job, SampleFileResult result);
        void clearPadSamples();
        void composeKitThatPlays();
        [[nodiscard]] std::vector<bridge::PadSampleState> padSampleStates() const;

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
