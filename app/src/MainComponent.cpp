#include "MainComponent.h"

#include "BridgeReplies.h"
#include "WebUi.h"

#include <dc/engine/export/MidiExport.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>
#include <dc/engine/song/Arrangement.h>

#include <algorithm>
#include <span>
#include <utility>

namespace dc::app
{
    namespace
    {
        constexpr int maxPingMessageLength = 256;
        constexpr int timerHz = 30; // playhead updates and freeing replaced kits and grooves
        constexpr int initialWidth = 1440; // the window shrinks to the screen if it is smaller
        constexpr int initialHeight = 900;

        std::vector<std::string> describeAll (const std::vector<sfz::Diagnostic>& diagnostics)
        {
            std::vector<std::string> lines;
            lines.reserve (diagnostics.size());

            for (const auto& diagnostic : diagnostics)
                lines.push_back (describe (diagnostic));

            return lines;
        }
    } // namespace

    bool UiBrowser::pageAboutToLoad (const juce::String& newUrl)
    {
        return isAllowedUiUrl (newUrl);
    }

    MainComponent::MainComponent()
        : loader ([this] (float progress)
                  { kitLoadProgressed (progress); },
                  [this] (const juce::File& file, KitLoadResult result)
                  { kitLoadFinished (file, std::move (result)); }),
          sampleLoader ([this] (std::uint64_t job, SampleFileResult result)
                        { padSampleLoaded (job, std::move (result)); }),
          browser (createBrowserOptions())
    {
        addAndMakeVisible (browser);
        browser.goToURL (getUiStartUrl());
        setSize (initialWidth, initialHeight);
        startTimerHz (timerHz);
        restoreTransport();
        recentProjects.setMaxNumberOfItems (ProjectMenu::maxRecentProjects);
        recentProjects.restoreFromString (settings.recentProjects());
        commands.registerAllCommandsForTarget (this);
        commands.setFirstCommandTarget (this);

        // The last project opens on start (docs/PLAN_M6.md); without one, the last kit and groove.
        const auto lastProject = settings.lastProjectFile();

        if (lastProject.existsAsFile() && openProject (lastProject).empty())
            return;

        if (const auto lastKit = settings.kitFile(); lastKit.existsAsFile())
        {
            projectKitFile = lastKit;
            startLoadingKit (lastKit);
        }

        if (const auto lastLibraryGroove = settings.grooveLibraryId(); ! lastLibraryGroove.empty())
            static_cast<void> (useLibraryGroove (lastLibraryGroove, true));
        else if (const auto lastGroove = settings.grooveFile(); lastGroove != juce::File())
            loadGroove (lastGroove);

        savedAppPart = appPart();
    }

    MainComponent::~MainComponent()
    {
        stopTimer();
    }

    void MainComponent::resized()
    {
        browser.setBounds (getLocalBounds());
    }

    juce::WebBrowserComponent::Options MainComponent::createBrowserOptions()
    {
        using Options = juce::WebBrowserComponent::Options;

        const auto userDataFolder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                        .getChildFile ("DrumComputer")
                                        .getChildFile ("WebView2");

        return Options {}
            .withBackend (Options::Backend::webview2)
            .withWinWebView2Options (Options::WinWebView2 {}.withUserDataFolder (userDataFolder))
            .withNativeIntegrationEnabled()
            .withNativeFunction ("ping", [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handlePing (args, complete); })
            .withNativeFunction ("uiReady", [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleUiReady (complete); })
            .withNativeFunction (bridge::nativeFunctions::chooseKit, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleChooseKit (complete); })
            .withNativeFunction (bridge::nativeFunctions::triggerPad, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleTriggerPad (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::openAudioSettings, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleOpenAudioSettings (complete); })
            .withNativeFunction (bridge::nativeFunctions::chooseGroove, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleChooseGroove (complete); })
            .withNativeFunction (bridge::nativeFunctions::updateTransport, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleUpdateTransport (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setPattern, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetPattern (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::saveGroove, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleSaveGroove (complete); })
            .withNativeFunction (bridge::nativeFunctions::previewGroove, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handlePreviewGroove (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::stopPreview, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleStopPreview (complete); })
            .withNativeFunction (bridge::nativeFunctions::useGroove, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleUseGroove (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::importGrooves, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleImportGrooves (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::renameGroove, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleRenameGroove (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::removeGroove, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleRemoveGroove (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setSong, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetSong (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setPlaySource, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetPlaySource (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setSongPosition, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetSongPosition (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::readLibraryGroove, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleReadLibraryGroove (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setMixer, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetMixer (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::exportAudio, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleExportAudio (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::cancelExport, [this] (const juce::Array<juce::var>&, const auto& complete)
                                 { handleCancelExport (complete); })
            .withNativeFunction (bridge::nativeFunctions::exportMidi, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleExportMidi (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::provideProjectState, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleProvideProjectState (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::setProjectDirty, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleSetProjectDirty (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::projectCommand, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleProjectCommand (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::choosePadSample, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleChoosePadSample (args, complete); })
            .withNativeFunction (bridge::nativeFunctions::clearPadSample, [this] (const juce::Array<juce::var>& args, const auto& complete)
                                 { handleClearPadSample (args, complete); })
            .withResourceProvider ([] (const juce::String& path)
                                   { return getUiResource (path); });
    }

    void MainComponent::handlePing (const juce::Array<juce::var>& args, const Completion& complete) const
    {
        // Validate everything that comes from JS.
        if (args.size() != 1 || ! args[0].isString() || args[0].toString().length() > maxPingMessageLength)
        {
            complete (failure ("ping expects one string of at most 256 characters"));
            return;
        }

        complete (makeObject ({ { "ok", true }, { "reply", "pong" }, { "echo", args[0] } }));
    }

    void MainComponent::handleUiReady (const Completion& complete)
    {
        uiReady = true;
        complete (juce::var { true });

        // Events may only be sent once the page has told us it is listening.
        browser.emitEventIfBrowserIsVisible ("engineInfo",
                                             makeObject ({ { "appVersion", JUCE_APPLICATION_VERSION_STRING },
                                                           { "juceVersion", juce::SystemStats::getJUCEVersion() } }));
        emitKitState();
        emitGrooveState();
        emitTransportState();
        emitPlayhead (engine.playPosition(), {});
        emitGrooveLibrary();
        emitLibraryPreview();

        if (projectToSend.has_value())
        {
            const auto project = projectToSend.value_or (juce::var());
            projectToSend.reset();
            browser.emitEventIfBrowserIsVisible (bridge::events::projectLoaded, project);
        }

        emitProjectInfo (true);
    }

    void MainComponent::handleChooseKit (const Completion& complete)
    {
        if (kitChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        const auto startFolder = settings.kitFile().getParentDirectory();
        kitChooser = std::make_unique<juce::FileChooser> ("Choose an SFZ drum kit", startFolder, "*.sfz");

        constexpr auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        kitChooser->launchAsync (chooserFlags, [this, complete] (const juce::FileChooser& chooser)
                                 {
            const auto file = chooser.getResult();
            const auto cancelled = file == juce::File();

            if (! cancelled)
                startLoadingKit (file);

            complete (makeObject ({ { "ok", true }, { "cancelled", cancelled } }));
            kitChooser.reset(); });
    }

    void MainComponent::handleTriggerPad (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto hit = bridge::parseTriggerPadArgs (args);

        if (! hit.has_value())
        {
            complete (failure ("triggerPad expects a note (0-127) and a velocity (1-127)"));
            return;
        }

        if (! engine.triggerNote (hit->note, hit->velocity))
        {
            complete (failure ("too many pad hits at once"));
            return;
        }

        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleOpenAudioSettings (const Completion& complete)
    {
        audio.showSettingsDialog();
        complete (juce::var { true });
    }

    void MainComponent::startLoadingKit (const juce::File& sfzFile)
    {
        kitState.status = bridge::KitStatus::loading;
        kitState.kitName = sfzFile.getFileNameWithoutExtension().toStdString();
        kitState.progress = 0.0f;
        kitState.warnings.clear();
        kitState.error.clear();
        emitKitState();

        loader.load (sfzFile);
    }

    void MainComponent::kitLoadProgressed (float progress)
    {
        kitState.progress = progress;
        emitKitState();
    }

    void MainComponent::kitLoadFinished (const juce::File& sfzFile, KitLoadResult result)
    {
        kitState.warnings = describeAll (result.warnings);

        if (result.kit == nullptr)
        {
            // The previous kit, if any, keeps playing: availableNotes stays as it is.
            kitState.status = bridge::KitStatus::error;
            kitState.error = result.error.value_or ("the kit could not be loaded");
            emitKitState();
            return;
        }

        kitState.status = bridge::KitStatus::ready;
        kitState.kitName = result.kit->name;
        kitState.progress = 1.0f;
        kitState.error.clear();

        baseKit = std::move (result.kit);
        composeKitThatPlays();
        settings.setKitFile (sfzFile);
        projectKitFile = sfzFile;
        emitKitState();
    }

    void MainComponent::emitKitState()
    {
        kitState.padSamples = padSampleStates();

        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::kitState, bridge::toVar (kitState));
    }

    void MainComponent::handleChooseGroove (const Completion& complete)
    {
        if (grooveChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        const auto startFolder = settings.grooveFile().getParentDirectory();
        grooveChooser = std::make_unique<juce::FileChooser> ("Choose a MIDI groove", startFolder, "*.mid;*.midi");

        constexpr auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        grooveChooser->launchAsync (chooserFlags, [this, complete] (const juce::FileChooser& chooser)
                                    {
            const auto file = chooser.getResult();
            const auto cancelled = file == juce::File();

            if (! cancelled)
                loadGroove (file);

            complete (makeObject ({ { "ok", true }, { "cancelled", cancelled } }));
            grooveChooser.reset(); });
    }

    void MainComponent::handleUpdateTransport (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto parsed = bridge::parseUpdateTransportArgs (args);

        if (! parsed.update.has_value())
        {
            complete (failure (parsed.error));
            return;
        }

        const auto& update = *parsed.update;

        // The values are validated, so the engine accepts them.
        if (update.bpm.has_value())
            static_cast<void> (engine.setTempo (*update.bpm));
        if (update.timeSignature.has_value())
            static_cast<void> (engine.setTimeSignature (*update.timeSignature));
        if (update.loop.has_value())
            engine.setLoop (*update.loop);
        if (update.metronome.has_value())
            engine.setMetronome (*update.metronome);
        if (update.countIn.has_value())
            engine.setCountIn (*update.countIn);
        if (update.grooveVolume.has_value())
            static_cast<void> (engine.setGrooveVolume (*update.grooveVolume));
        if (update.metronomeVolume.has_value())
            static_cast<void> (engine.setMetronomeVolume (*update.metronomeVolume));
        if (update.humanizeTiming.has_value())
            static_cast<void> (engine.setHumanizeTiming (*update.humanizeTiming));
        if (update.humanizeVelocity.has_value())
            static_cast<void> (engine.setHumanizeVelocity (*update.humanizeVelocity));

        saveTransportPreferences();

        // Stopping during a preview ends it: the pattern comes back, and the stop below applies.
        if (update.playing == std::optional { false } && ! previewId.empty())
        {
            previewStartedTransport = false;
            endPreview();
        }

        // Settings first, so a count-in switched on in the same update applies to this start.
        if (update.playing.has_value() && ! (*update.playing ? engine.play() : engine.stop()))
        {
            complete (failure ("too many transport commands at once"));
            return;
        }

        complete (makeObject ({ { "ok", true } }));
        emitTransportState();
    }

    void MainComponent::loadGroove (const juce::File& midiFile)
    {
        const auto fail = [this, &midiFile] (const std::string& message)
        {
            grooveState.status = bridge::GrooveStatus::error;
            grooveState.name = midiFile.getFileNameWithoutExtension().toStdString();
            grooveState.warnings.clear();
            grooveState.error = message;
            emitGrooveState();
        };

        if (! midiFile.existsAsFile())
        {
            fail ("the file " + midiFile.getFullPathName().toStdString() + " does not exist");
            return;
        }

        if (midiFile.getSize() > static_cast<juce::int64> (maxMidiFileBytes))
        {
            fail ("the file is too large (more than 1 MB)");
            return;
        }

        juce::MemoryBlock data;

        if (! midiFile.loadFileAsData (data))
        {
            fail ("the file could not be read");
            return;
        }

        const auto bytes = std::span { static_cast<const std::byte*> (data.getData()), data.getSize() };
        auto result = readMidiGroove (bytes, midiFile.getFileNameWithoutExtension().toStdString());

        if (! result.groove.has_value())
        {
            fail (result.error.value_or ("the file could not be read"));
            return;
        }

        // Tempo and time signature start from the file; the user changes them freely afterwards.
        forgetPreview();
        static_cast<void> (engine.setTempo (result.groove->bpm));
        static_cast<void> (engine.setTimeSignature (result.groove->timeSignature));
        usePattern (std::move (*result.groove), false);
        grooveState.warnings = std::move (result.warnings);
        settings.setGrooveFile (midiFile);

        emitGrooveState();
        emitTransportState();
    }

    void MainComponent::usePattern (Groove groove, bool edited)
    {
        grooveState.status = bridge::GrooveStatus::ready;
        grooveState.name = groove.name;
        grooveState.bars = groove.lengthInTicks / ticksPerBar (groove.timeSignature);
        grooveState.notes = bridge::grooveNotes (groove);
        grooveState.warnings.clear();
        grooveState.error.clear();
        grooveState.hits = groove.hits;
        grooveState.lengthInTicks = groove.lengthInTicks;
        grooveState.timeSignature = groove.timeSignature;
        grooveState.edited = edited;

        engine.setGroove (std::make_unique<Groove> (groove));
        pattern = std::move (groove);
    }

    void MainComponent::handleSetPattern (const juce::Array<juce::var>& args, const Completion& complete)
    {
        auto parsed = bridge::parseSetPatternArgs (args);

        if (! parsed.groove.has_value())
        {
            complete (failure (parsed.error));
            return;
        }

        // The UI owns the pattern while editing, so no grooveState goes back (docs/PLAN_M3.md).
        // An edit ends a preview: the edited pattern plays again.
        if (! previewId.empty())
        {
            pattern = *parsed.groove;
            endPreview();
        }

        usePattern (std::move (*parsed.groove), true);
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleSaveGroove (const Completion& complete)
    {
        if (! pattern.has_value())
        {
            complete (failure ("there is no pattern to save"));
            return;
        }

        if (saveChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        const auto folder = settings.grooveFile().getParentDirectory();
        const auto suggestion = folder.getChildFile (juce::File::createLegalFileName (pattern->name.empty() ? "Untitled" : pattern->name)).withFileExtension ("mid");
        saveChooser = std::make_unique<juce::FileChooser> ("Save the groove as a MIDI file", suggestion, "*.mid;*.midi");

        constexpr auto chooserFlags = static_cast<int> (static_cast<unsigned> (juce::FileBrowserComponent::saveMode)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::canSelectFiles)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::warnAboutOverwriting));
        saveChooser->launchAsync (chooserFlags, [this, complete] (const juce::FileChooser& chooser)
                                  {
            const auto file = chooser.getResult();
            const auto cancelled = file == juce::File();
            const auto error = cancelled ? std::string {} : saveGroove (file);

            complete (error.empty() ? makeObject ({ { "ok", true }, { "cancelled", cancelled } }) : failure (error));
            saveChooser.reset(); });
    }

    std::string MainComponent::saveGroove (const juce::File& midiFile)
    {
        if (! pattern.has_value())
            return "there is no pattern to save";

        const auto target = midiFile.hasFileExtension ("mid;midi") ? midiFile : midiFile.withFileExtension ("mid");
        const auto bytes = writeMidiGroove (*pattern, engine.transportSettings().bpm);

        if (! target.replaceWithData (bytes.data(), bytes.size()))
            return "could not write " + target.getFullPathName().toStdString();

        pattern->name = target.getFileNameWithoutExtension().toStdString();
        grooveState.name = pattern->name;
        grooveState.edited = false;
        settings.setGrooveFile (target);
        emitGrooveState();
        return {};
    }

    void MainComponent::handlePreviewGroove (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto id = bridge::parseGrooveIdArgs (args);

        if (! id.has_value())
        {
            complete (failure ("previewGroove expects a groove id"));
            return;
        }

        auto read = library.read (*id);

        if (! read.groove.has_value())
        {
            complete (failure (read.error.value_or ("the groove cannot be read")));
            return;
        }

        const auto starting = previewId.empty();

        if (starting)
        {
            timeSignatureBeforePreview = engine.transportSettings().timeSignature;
            sourceBeforePreview = engine.playSource();
            previewStartedTransport = ! engine.playPosition().playing;
            previewSawPlaying = false;
        }

        // The preview keeps the current tempo; the time signature follows the groove.
        static_cast<void> (engine.setTimeSignature (read.groove->timeSignature));
        engine.setGroove (std::make_unique<Groove> (std::move (*read.groove)));
        engine.setPlaySource (PlaySource::pattern);
        previewId = *id;

        if (starting && previewStartedTransport && ! engine.play())
        {
            previewStartedTransport = false;
            endPreview();
            complete (failure ("too many transport commands at once"));
            return;
        }

        complete (makeObject ({ { "ok", true } }));
        emitLibraryPreview();
        emitTransportState();
    }

    void MainComponent::handleStopPreview (const Completion& complete)
    {
        endPreview();
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleUseGroove (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto id = bridge::parseGrooveIdArgs (args);

        if (! id.has_value())
        {
            complete (failure ("useGroove expects a groove id"));
            return;
        }

        const auto error = useLibraryGroove (*id, false);
        complete (error.empty() ? makeObject ({ { "ok", true } }) : failure (error));
    }

    std::string MainComponent::useLibraryGroove (const std::string& id, bool tempoFromGroove)
    {
        auto read = library.read (id);

        if (! read.groove.has_value())
            return read.error.value_or ("the groove cannot be read");

        // Playback goes on with the chosen groove, so a preview simply becomes the pattern.
        forgetPreview();

        if (tempoFromGroove)
            static_cast<void> (engine.setTempo (read.groove->bpm));

        static_cast<void> (engine.setTimeSignature (read.groove->timeSignature));
        usePattern (std::move (*read.groove), false);
        grooveState.warnings = std::move (read.warnings);
        settings.setGrooveLibraryId (id);

        emitGrooveState();
        emitTransportState();
        return {};
    }

    void MainComponent::handleImportGrooves (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto request = bridge::parseImportGroovesArgs (args);

        if (! request.has_value())
        {
            complete (failure ("importGrooves expects an object with style and part"));
            return;
        }

        if (const auto problem = GrooveLibrary::checkImportCategory (request->style, request->part))
        {
            complete (failure (*problem));
            return;
        }

        if (importChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        const auto startFolder = settings.grooveFile().getParentDirectory();
        importChooser = std::make_unique<juce::FileChooser> ("Import MIDI grooves", startFolder, "*.mid;*.midi");

        constexpr auto chooserFlags = static_cast<int> (static_cast<unsigned> (juce::FileBrowserComponent::openMode)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::canSelectFiles)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::canSelectMultipleItems));
        importChooser->launchAsync (chooserFlags, [this, complete, request = *request] (const juce::FileChooser& chooser)
                                    {
            const auto files = chooser.getResults();
            juce::Array<juce::var> errors;
            int imported = 0;

            for (const auto& file : files)
            {
                const auto result = library.importFile (file, request.style, request.part);

                if (result.entry.has_value())
                    ++imported;
                else
                    errors.add (juce::String (result.error.value_or ("the file cannot be imported")));
            }

            complete (makeObject ({ { "ok", true }, { "cancelled", files.isEmpty() }, { "imported", imported }, { "errors", errors } }));

            if (imported > 0)
                emitGrooveLibrary();

            importChooser.reset(); });
    }

    void MainComponent::handleRenameGroove (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto request = bridge::parseRenameGrooveArgs (args);

        if (! request.has_value())
        {
            complete (failure ("renameGroove expects an object with id and name"));
            return;
        }

        if (const auto error = library.rename (request->id, request->name))
        {
            complete (failure (*error));
            return;
        }

        complete (makeObject ({ { "ok", true } }));
        emitGrooveLibrary();
    }

    void MainComponent::handleRemoveGroove (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto id = bridge::parseGrooveIdArgs (args);

        if (! id.has_value())
        {
            complete (failure ("removeGroove expects a groove id"));
            return;
        }

        if (previewId == *id)
            endPreview();

        if (const auto error = library.remove (*id))
        {
            complete (failure (*error));
            return;
        }

        // The pattern stays in the editor, but it no longer loads on the next start.
        if (settings.grooveLibraryId() == *id)
            settings.setGrooveLibraryId ({});

        complete (makeObject ({ { "ok", true } }));
        emitGrooveLibrary();
    }

    void MainComponent::handleSetSong (const juce::Array<juce::var>& args, const Completion& complete)
    {
        auto parsed = bridge::parseSetSongArgs (args);

        if (! parsed.song.has_value())
        {
            complete (failure (parsed.error));
            return;
        }

        // The UI owns the song (docs/PLAN_M5.md): the engine plays what it was sent last.
        auto arranged = arrangeSong (*parsed.song);

        if (! arranged.arrangement.has_value())
        {
            complete (failure ("setSong: " + arranged.error.value_or ("the song cannot be played")));
            return;
        }

        engine.setArrangement (std::make_unique<Arrangement> (std::move (*arranged.arrangement)));
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleSetPlaySource (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto source = bridge::parsePlaySourceArgs (args);

        if (! source.has_value())
        {
            complete (failure ("setPlaySource expects pattern or song"));
            return;
        }

        // During a preview the source comes back when the preview ends.
        if (! previewId.empty())
        {
            sourceBeforePreview = *source;
            complete (makeObject ({ { "ok", true } }));
            return;
        }

        // Switching between the editor and the arranger stops the transport.
        const auto changed = *source != engine.playSource();

        if (changed && engine.playPosition().playing)
            static_cast<void> (engine.stop());

        engine.setPlaySource (*source);
        complete (makeObject ({ { "ok", true } }));

        if (changed)
            emitTransportState();
    }

    void MainComponent::handleSetSongPosition (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto bar = bridge::parseSongPositionArgs (args);

        if (! bar.has_value())
        {
            complete (failure ("setSongPosition expects a bar from 0 to 999"));
            return;
        }

        engine.setSongStart (*bar);
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleSetMixer (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto parsed = bridge::parseSetMixerArgs (args);

        if (! parsed.mixer.has_value())
        {
            complete (failure (parsed.error));
            return;
        }

        currentMixer = *parsed.mixer;
        engine.setMixer (currentMixer);
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleReadLibraryGroove (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto id = bridge::parseGrooveIdArgs (args);

        if (! id.has_value())
        {
            complete (failure ("readLibraryGroove expects a groove id"));
            return;
        }

        // The arranger copies the groove into a clip; nothing changes in the engine.
        const auto read = library.read (*id);

        if (! read.groove.has_value())
        {
            complete (failure (read.error.value_or ("the groove cannot be read")));
            return;
        }

        complete (makeObject ({ { "ok", true }, { "pattern", bridge::patternToVar (*read.groove) } }));
    }

    void MainComponent::endPreview()
    {
        if (previewId.empty())
            return;

        previewId.clear();
        static_cast<void> (engine.setTimeSignature (timeSignatureBeforePreview));
        engine.setGroove (pattern.has_value() ? std::make_unique<Groove> (*pattern) : nullptr);
        engine.setPlaySource (sourceBeforePreview); // the song comes back at the same position

        if (std::exchange (previewStartedTransport, false))
            static_cast<void> (engine.stop());

        emitLibraryPreview();
        emitTransportState();
    }

    void MainComponent::forgetPreview()
    {
        if (previewId.empty())
            return;

        previewId.clear();
        previewStartedTransport = false;
        engine.setPlaySource (sourceBeforePreview);
        emitLibraryPreview();
    }

    void MainComponent::emitGrooveLibrary()
    {
        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::grooveLibrary, bridge::grooveLibraryToVar (library.entries(), library.problems()));
    }

    void MainComponent::emitLibraryPreview()
    {
        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::libraryPreview, bridge::libraryPreviewToVar (previewId));
    }

    void MainComponent::restoreTransport()
    {
        const auto preferences = settings.transportPreferences();
        engine.setLoop (preferences.loop);
        engine.setMetronome (preferences.metronome);
        engine.setCountIn (preferences.countIn);
        static_cast<void> (engine.setGrooveVolume (preferences.grooveVolume));
        static_cast<void> (engine.setMetronomeVolume (preferences.metronomeVolume));
        static_cast<void> (engine.setHumanizeTiming (preferences.humanizeTiming));
        static_cast<void> (engine.setHumanizeVelocity (preferences.humanizeVelocity));
    }

    void MainComponent::saveTransportPreferences()
    {
        const auto transport = engine.transportSettings();
        settings.setTransportPreferences ({ .loop = transport.loop,
                                            .metronome = engine.metronomeEnabled(),
                                            .countIn = transport.countIn,
                                            .grooveVolume = engine.grooveVolume(),
                                            .metronomeVolume = engine.metronomeVolume(),
                                            .humanizeTiming = engine.humanizeTiming(),
                                            .humanizeVelocity = engine.humanizeVelocity() });
    }

    void MainComponent::emitGrooveState()
    {
        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::grooveState, bridge::grooveStateToVar (grooveState));
    }

    void MainComponent::emitTransportState()
    {
        const auto position = engine.playPosition();
        lastPlayingSent = position.playing;
        lastCountingInSent = position.countingIn;

        if (! uiReady)
            return;

        const bridge::TransportState state { .playing = position.playing,
                                             .countingIn = position.countingIn,
                                             .settings = engine.transportSettings(),
                                             .metronome = engine.metronomeEnabled(),
                                             .grooveVolume = engine.grooveVolume(),
                                             .metronomeVolume = engine.metronomeVolume(),
                                             .humanizeTiming = engine.humanizeTiming(),
                                             .humanizeVelocity = engine.humanizeVelocity() };
        browser.emitEventIfBrowserIsVisible (bridge::events::transportState, bridge::transportStateToVar (state));
    }

    void MainComponent::emitPlayhead (const PlayPosition& position, const std::vector<PlayedHit>& hits)
    {
        lastPlayhead = position;

        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::playhead, bridge::playheadToVar (position, hits));
    }

    std::string MainComponent::exportName (const bridge::ExportSource& source) const
    {
        if (! source.song)
            return pattern.has_value() && ! pattern->name.empty() ? pattern->name : "Pattern";

        return "Song";
    }

    void MainComponent::chooseExportFile (const juce::String& title, const juce::String& extension, const bridge::ExportSource& source, std::function<void (const juce::File&)> chosen)
    {
        const auto folder = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
        const auto suggestion = folder.getChildFile (juce::File::createLegalFileName (exportName (source))).withFileExtension (extension);
        exportChooser = std::make_unique<juce::FileChooser> (title, suggestion, "*." + extension);

        constexpr auto chooserFlags = static_cast<int> (static_cast<unsigned> (juce::FileBrowserComponent::saveMode)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::canSelectFiles)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::warnAboutOverwriting));
        exportChosen = std::move (chosen);
        exportChooser->launchAsync (chooserFlags, [this, extension] (const juce::FileChooser& chooser)
                                    {
            const auto file = chooser.getResult();
            const auto chosenAction = std::exchange (exportChosen, nullptr);
            chosenAction (file == juce::File() || file.hasFileExtension (extension) ? file : file.withFileExtension (extension));
            exportChooser.reset(); });
    }

    void MainComponent::handleExportAudio (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto request = bridge::parseExportAudioArgs (args);

        if (! request.has_value())
        {
            complete (failure ("exportAudio expects a source, a range, repeats, a sample rate and a bit depth"));
            return;
        }

        if (exportJob != nullptr || exportChooser != nullptr)
        {
            complete (failure ("an export is already running"));
            return;
        }

        const auto* const kit = engine.currentKit();

        if (kit == nullptr)
        {
            complete (failure ("load a kit before exporting audio"));
            return;
        }

        // Copy the music now: the UI may change it while the file dialog is open.
        auto music = std::make_shared<std::variant<ExportJob::Song, ExportJob::Pattern>>();

        if (request->source.song)
        {
            if (engine.currentArrangement() == nullptr || engine.currentArrangement()->hits.empty())
            {
                complete (failure ("the song has no clips to export"));
                return;
            }

            *music = ExportJob::Song { .arrangement = *engine.currentArrangement(), .range = request->source.range };
        }
        else
        {
            if (! pattern.has_value())
            {
                complete (failure ("there is no pattern to export"));
                return;
            }

            *music = ExportJob::Pattern { .groove = *pattern, .repeats = request->source.repeats, .bpm = engine.transportSettings().bpm };
        }

        const RenderSettings renderSettings { .sampleRate = request->wav.sampleRate,
                                              .mixer = currentMixer,
                                              .grooveVolume = engine.grooveVolume(),
                                              .humanizeTiming = engine.humanizeTiming(),
                                              .humanizeVelocity = engine.humanizeVelocity() };
        auto renderer = std::make_shared<OfflineRenderer> (*kit, renderSettings);
        const auto wav = request->wav;

        chooseExportFile ("Export as WAV", "wav", request->source, [this, complete, renderer, wav, music] (const juce::File& file)
                          {
            if (file == juce::File())
            {
                complete (makeObject ({ { "ok", true }, { "cancelled", true } }));
                return;
            }

            std::string error;
            auto writer = WavFileWriter::create (file, wav, error);

            if (writer == nullptr)
            {
                complete (failure (error));
                return;
            }

            // Playback stops: the export takes the processor, and the user waits for it anyway.
            static_cast<void> (engine.stop());
            exportJob = std::make_unique<ExportJob> (std::move (*renderer), std::move (*music), std::move (writer), file);
            lastExportProgressSent = -1.0;
            exportJob->start();
            complete (makeObject ({ { "ok", true }, { "cancelled", false } })); });
    }

    void MainComponent::handleCancelExport (const Completion& complete)
    {
        if (exportJob != nullptr)
            exportJob->cancel();

        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleExportMidi (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto request = bridge::parseExportMidiArgs (args);

        if (! request.has_value())
        {
            complete (failure ("exportMidi expects a source, a range, repeats and humanize"));
            return;
        }

        if (exportChooser != nullptr)
        {
            complete (failure ("a file dialog is already open"));
            return;
        }

        std::shared_ptr<const Arrangement> music;

        if (request->source.song && engine.currentArrangement() != nullptr && ! engine.currentArrangement()->hits.empty())
            music = std::make_shared<const Arrangement> (*engine.currentArrangement());
        else if (! request->source.song && pattern.has_value())
            music = std::make_shared<const Arrangement> (patternArrangement (*pattern, request->source.repeats, engine.transportSettings().bpm));

        if (music == nullptr)
        {
            complete (failure (request->source.song ? "the song has no clips to export" : "there is no pattern to export"));
            return;
        }

        const auto humanize = request->humanize ? MidiHumanize { .timing = engine.humanizeTiming(), .velocity = engine.humanizeVelocity() } : MidiHumanize {};
        const auto range = request->source.song ? request->source.range : std::nullopt;
        auto name = exportName (request->source); // not const: the lambda below moves it

        chooseExportFile ("Export as MIDI", "mid", request->source, [complete, humanize, range, name = std::move (name), music] (const juce::File& file)
                          { complete (bridge::exportResultToVar (writeMidiExport (file, *music, range, humanize, name))); });
    }

    bridge::ExportResult MainComponent::writeMidiExport (const juce::File& file, const Arrangement& music, std::optional<BarRange> range, MidiHumanize humanize, const std::string& name)
    {
        if (file == juce::File())
            return { .ok = true, .cancelled = true, .error = {}, .path = {} };

        const auto bytes = writeMidiSong (music, range, humanize, name);

        if (! file.replaceWithData (bytes.data(), bytes.size()))
            return { .ok = false, .cancelled = false, .error = "could not write " + file.getFullPathName().toStdString(), .path = {} };

        return { .ok = true, .cancelled = false, .error = {}, .path = file.getFullPathName().toStdString() };
    }

    void MainComponent::pollExport()
    {
        if (exportJob == nullptr || ! uiReady)
            return;

        if (exportJob->finished())
        {
            browser.emitEventIfBrowserIsVisible (bridge::events::exportDone, bridge::exportResultToVar (exportJob->result()));
            exportJob.reset();
            return;
        }

        if (const auto progress = exportJob->progress(); progress - lastExportProgressSent >= 0.01)
        {
            lastExportProgressSent = progress;
            browser.emitEventIfBrowserIsVisible (bridge::events::exportProgress, bridge::exportProgressToVar (progress));
        }
    }

    void MainComponent::emitMeters()
    {
        const auto meters = engine.takeMeters();
        const auto sounding = meters.master > 0.0f || meters.limiterGain < 1.0f
                              || std::ranges::any_of (meters.channels, [] (float peak)
                                                      { return peak > 0.0f; });

        // Silence is sent once, so the meters fall back to the bottom, then not again.
        if (uiReady && (sounding || metersWereSounding))
            browser.emitEventIfBrowserIsVisible (bridge::events::meters, bridge::metersToVar (meters));

        metersWereSounding = sounding;
    }

    void MainComponent::timerCallback()
    {
        engine.releaseUnused();

        // The audio thread starts and stops the transport (play, stop, the end of a groove with
        // loop off), so the UI hears about it here.
        const auto position = engine.playPosition();

        if (position.playing != lastPlayingSent || position.countingIn != lastCountingInSent)
            emitTransportState();

        // A preview ends when playback stops by itself (the end of the groove with loop off).
        if (! previewId.empty())
        {
            if (position.playing)
                previewSawPlaying = true;
            else if (previewSawPlaying)
            {
                previewStartedTransport = false;
                endPreview();
            }
        }

        // The hits played since the last tick light up the pads.
        std::vector<PlayedHit> hits;
        PlayedHit hit;
        while (engine.popPlayedHit (hit))
            hits.push_back (hit);

        // While playing, every tick moves the editor's playhead line; stopped, only changes count.
        if (position.playing || ! hits.empty() || position.playing != lastPlayhead.playing || position.countingIn != lastPlayhead.countingIn
            || position.bar != lastPlayhead.bar || position.beat != lastPlayhead.beat)
            emitPlayhead (position, hits);

        emitMeters();
        pollExport();
        emitProjectInfo (false);
    }
} // namespace dc::app
