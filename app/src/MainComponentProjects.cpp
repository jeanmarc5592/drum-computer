// The project half of MainComponent (docs/PLAN_M6.md, "Projects"): the File menu, New, Open,
// Save, the recent projects, the last project on start and the question about unsaved changes.

#include "BridgeReplies.h"
#include "MainComponent.h"

#include <utility>

namespace dc::app
{
    namespace
    {
        constexpr const char* projectExtension = "drumproj";
        constexpr const char* untitledName = "Untitled";

        // The result codes of the "Save changes?" buttons.
        constexpr int cancelResult = 0;
        constexpr int saveResult = 1;
        constexpr int discardResult = 2;

        bool sameTransport (const ProjectTransport& a, const ProjectTransport& b) noexcept
        {
            return a.bpm == b.bpm && a.timeSignature.numerator == b.timeSignature.numerator
                   && a.timeSignature.denominator == b.timeSignature.denominator && a.loop == b.loop && a.metronome == b.metronome
                   && a.countIn == b.countIn && a.humanizeTiming == b.humanizeTiming && a.humanizeVelocity == b.humanizeVelocity;
        }

        juce::var emptyUiPart()
        {
            const juce::DynamicObject::Ptr object { new juce::DynamicObject() };
            return juce::var { object.get() };
        }
    } // namespace

    //==============================================================================
    // Commands and the File menu

    void MainComponent::getAllCommands (juce::Array<juce::CommandID>& commandIds)
    {
        commandIds.addArray ({ newProjectCommand, openProjectCommand, saveProjectCommand, saveProjectAsCommand });
    }

    void MainComponent::getCommandInfo (juce::CommandID commandId, juce::ApplicationCommandInfo& result)
    {
        const auto command = juce::ModifierKeys::commandModifier;
        const auto commandShift = juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier;

        switch (commandId)
        {
            case newProjectCommand:
                result.setInfo ("New", "Start a new project", "File", 0);
                result.addDefaultKeypress ('n', command);
                break;
            case openProjectCommand:
                result.setInfo ("Open...", "Open a project", "File", 0);
                result.addDefaultKeypress ('o', command);
                break;
            case saveProjectCommand:
                result.setInfo ("Save", "Save the project", "File", 0);
                result.addDefaultKeypress ('s', command);
                break;
            case saveProjectAsCommand:
                result.setInfo ("Save As...", "Save the project in a new file", "File", 0);
                result.addDefaultKeypress ('s', commandShift);
                break;
            default:
                break;
        }
    }

    bool MainComponent::perform (const InvocationInfo& info)
    {
        switch (info.commandID)
        {
            case newProjectCommand:
                runProjectCommand (bridge::ProjectCommand::newProject);
                return true;
            case openProjectCommand:
                runProjectCommand (bridge::ProjectCommand::open);
                return true;
            case saveProjectCommand:
                runProjectCommand (bridge::ProjectCommand::save);
                return true;
            case saveProjectAsCommand:
                runProjectCommand (bridge::ProjectCommand::saveAs);
                return true;
            default:
                return false;
        }
    }

    void MainComponent::runProjectCommand (bridge::ProjectCommand command)
    {
        // One file dialog or question at a time; a save in flight finishes first.
        if (projectChooser != nullptr || confirming || pendingSave.has_value())
            return;

        switch (command)
        {
            case bridge::ProjectCommand::newProject:
                confirmDiscard ([this]
                                { newProject(); });
                break;
            case bridge::ProjectCommand::open:
                confirmDiscard ([this]
                                { chooseProjectToOpen(); });
                break;
            case bridge::ProjectCommand::save:
                if (projectFile == juce::File())
                    chooseProjectFile ({});
                else
                    saveProject (projectFile, {});
                break;
            case bridge::ProjectCommand::saveAs:
                chooseProjectFile ({});
                break;
        }
    }

    //==============================================================================
    // The UI's messages

    void MainComponent::handleProvideProjectState (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto provided = bridge::parseProvideProjectStateArgs (args);

        if (! provided.has_value())
        {
            complete (failure ("provideProjectState expects a request id and an object"));
            return;
        }

        // An answer to an older request (the user saved again meanwhile) is dropped.
        if (! pendingSave.has_value() || pendingSave->requestId != provided->requestId)
        {
            complete (makeObject ({ { "ok", true } }));
            return;
        }

        auto save = std::move (*pendingSave);
        pendingSave.reset();
        complete (makeObject ({ { "ok", true } }));

        if (const auto error = writeProjectFile (save.file, provided->ui); ! error.empty())
        {
            showProjectError ("The project could not be saved", error);
            return;
        }

        projectFile = save.file;
        savedAppPart = appPart();
        rememberProject (save.file);
        browser.emitEventIfBrowserIsVisible (bridge::events::projectSaved, bridge::projectSavedToVar (save.requestId));
        emitProjectInfo (true);

        if (save.then)
            save.then();
    }

    void MainComponent::handleSetProjectDirty (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto dirty = bridge::parseProjectDirtyArgs (args);

        if (! dirty.has_value())
        {
            complete (failure ("setProjectDirty expects true or false"));
            return;
        }

        uiDirty = *dirty;
        emitProjectInfo (false);
        complete (makeObject ({ { "ok", true } }));
    }

    void MainComponent::handleProjectCommand (const juce::Array<juce::var>& args, const Completion& complete)
    {
        const auto command = bridge::parseProjectCommandArgs (args);

        if (! command.has_value())
        {
            complete (failure ("projectCommand expects new, open, save or saveAs"));
            return;
        }

        complete (makeObject ({ { "ok", true } }));
        runProjectCommand (*command);
    }

    //==============================================================================
    // New, open, save

    void MainComponent::confirmDiscard (std::function<void()> proceed)
    {
        if (! projectDirty())
        {
            proceed();
            return;
        }

        if (confirming || pendingSave.has_value() || projectChooser != nullptr)
            return;

        confirming = true;
        const auto options = juce::MessageBoxOptions()
                                 .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                 .withTitle ("Save changes?")
                                 .withMessage ("Do you want to save the changes to \"" + projectName() + "\"?")
                                 .withButton ("Save", saveResult)
                                 .withButton ("Don't Save", discardResult)
                                 .withButton ("Cancel", cancelResult)
                                 .withAssociatedComponent (this);

        afterConfirm = std::move (proceed);
        projectMessageBox = juce::NativeMessageBox::showScopedAsync (options, [this] (int result)
                                                                     {
            confirming = false;
            auto then = std::exchange (afterConfirm, nullptr);

            if (result == saveResult)
            {
                if (projectFile == juce::File())
                    chooseProjectFile (std::move (then));
                else
                    saveProject (projectFile, std::move (then));
            }
            else if (result == discardResult)
            {
                then();
            } });
    }

    void MainComponent::newProject()
    {
        forgetPreview();
        static_cast<void> (engine.stop());

        // A fresh mixer and the transport defaults; the kit stays (docs/PLAN_M6.md).
        const ProjectTransport defaults;
        static_cast<void> (engine.setTempo (defaults.bpm));
        static_cast<void> (engine.setTimeSignature (defaults.timeSignature));
        engine.setLoop (defaults.loop);
        engine.setMetronome (defaults.metronome);
        engine.setCountIn (defaults.countIn);
        static_cast<void> (engine.setHumanizeTiming (defaults.humanizeTiming));
        static_cast<void> (engine.setHumanizeVelocity (defaults.humanizeVelocity));
        saveTransportPreferences();
        currentMixer = {};
        engine.setMixer (currentMixer);

        // Pad samples belong to the project (docs/PLAN_M7.md).
        clearPadSamples();
        emitKitState();

        projectFile = juce::File();
        uiDirty = false;
        savedAppPart = appPart();
        settings.setLastProjectFile (juce::File());
        sendLoadedProject (emptyUiPart(), std::nullopt);
        emitTransportState();
        emitProjectInfo (true);
    }

    void MainComponent::chooseProjectToOpen()
    {
        const auto folder = projectFile != juce::File() ? projectFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        projectChooser = std::make_unique<juce::FileChooser> ("Open a project", folder, juce::String ("*.") + projectExtension);

        constexpr auto chooserFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        projectChooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& chooser)
                                     {
            const auto file = chooser.getResult();
            projectChooser.reset();

            if (file == juce::File())
                return;

            if (const auto error = openProject (file); ! error.empty())
                showProjectError ("The project could not be opened", error); });
    }

    void MainComponent::openRecentProject (const juce::File& file)
    {
        if (projectChooser != nullptr || confirming || pendingSave.has_value())
            return;

        confirmDiscard ([this, file]
                        {
            if (! file.existsAsFile())
            {
                recentProjects.removeFile (file);
                settings.setRecentProjects (recentProjects.toString());
                projectMenu.menuItemsChanged();
                showProjectError ("The project could not be opened", "the file " + file.getFullPathName().toStdString() + " no longer exists");
                return;
            }

            if (const auto error = openProject (file); ! error.empty())
                showProjectError ("The project could not be opened", error); });
    }

    void MainComponent::chooseProjectFile (std::function<void()> then)
    {
        const auto folder = projectFile != juce::File() ? projectFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        const auto suggestion = folder.getChildFile (juce::File::createLegalFileName (projectName())).withFileExtension (projectExtension);
        projectChooser = std::make_unique<juce::FileChooser> ("Save the project", suggestion, juce::String ("*.") + projectExtension);

        constexpr auto chooserFlags = static_cast<int> (static_cast<unsigned> (juce::FileBrowserComponent::saveMode)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::canSelectFiles)
                                                        | static_cast<unsigned> (juce::FileBrowserComponent::warnAboutOverwriting));
        projectChooser->launchAsync (chooserFlags, [this, after = std::move (then)] (const juce::FileChooser& chooser)
                                     {
            const auto file = chooser.getResult();
            projectChooser.reset();

            // Cancelling the dialog cancels what was to follow the save (quit, new, open).
            if (file != juce::File())
                saveProject (file.hasFileExtension (projectExtension) ? file : file.withFileExtension (projectExtension), after); });
    }

    void MainComponent::saveProject (const juce::File& file, std::function<void()> then)
    {
        if (! uiReady)
            return;

        // The UI answers with provideProjectState; handleProvideProjectState writes the file.
        const auto requestId = nextProjectRequest++;
        pendingSave = PendingSave { .requestId = requestId, .file = file, .then = std::move (then) };
        browser.emitEventIfBrowserIsVisible (bridge::events::projectStateRequest, bridge::projectStateRequestToVar (requestId));
    }

    std::string MainComponent::writeProjectFile (const juce::File& file, const juce::var& ui)
    {
        Project project;
        project.transport = appPart().transport;
        project.mixer = currentMixer;
        project.ui = ui;

        if (projectKitFile != juce::File())
            project.kit = kitReference (projectKitFile, file);

        for (const auto& [note, slot] : padSlots)
            project.padSamples.push_back ({ .note = note, .file = kitReference (slot.file, file) });

        // Written next to the target first, so a failed save never leaves half a project.
        const juce::TemporaryFile temporary (file);

        if (! temporary.getFile().replaceWithText (writeProject (project)) || ! temporary.overwriteTargetFileWithTemporary())
            return "could not write " + file.getFullPathName().toStdString();

        return {};
    }

    std::string MainComponent::openProject (const juce::File& file)
    {
        if (file.getSize() > static_cast<juce::int64> (maxProjectFileBytes))
            return "the file is too large";

        const auto text = file.loadFileAsString();

        if (text.isEmpty())
            return "the file " + file.getFullPathName().toStdString() + " could not be read";

        auto read = parseProject (text);

        if (! read.project.has_value())
            return read.error.value_or ("the file is not a project");

        const auto& project = *read.project;
        forgetPreview();
        static_cast<void> (engine.stop());

        // The values are checked, so the engine takes them.
        static_cast<void> (engine.setTempo (project.transport.bpm));
        static_cast<void> (engine.setTimeSignature (project.transport.timeSignature));
        engine.setLoop (project.transport.loop);
        engine.setMetronome (project.transport.metronome);
        engine.setCountIn (project.transport.countIn);
        static_cast<void> (engine.setHumanizeTiming (project.transport.humanizeTiming));
        static_cast<void> (engine.setHumanizeVelocity (project.transport.humanizeVelocity));
        saveTransportPreferences();
        currentMixer = project.mixer;
        engine.setMixer (currentMixer);

        // A missing kit leaves the current one playing; the UI offers "Find kit…".
        std::optional<std::string> missingKit;

        if (project.kit.has_value())
        {
            if (const auto kit = resolveKit (*project.kit, file); kit.has_value())
            {
                projectKitFile = *kit;

                if (*kit != settings.kitFile() || kitState.status != bridge::KitStatus::ready)
                    startLoadingKit (*kit);
            }
            else
            {
                projectKitFile = juce::File (project.kit->path);
                missingKit = project.kit->path;
            }
        }

        // Pad samples: a missing file stays on its pad, named, so saving keeps it and the UI
        // offers "Find sample…" (docs/PLAN_M7.md).
        padSlots.clear();

        for (const auto& padSample : project.padSamples)
        {
            if (const auto sample = resolveKit (padSample.file, file); sample.has_value())
            {
                startLoadingPadSample (padSample.note, *sample);
            }
            else
            {
                auto& slot = padSlots[padSample.note];
                slot.file = juce::File::isAbsolutePath (padSample.file.path) ? juce::File (padSample.file.path)
                                                                             : file.getParentDirectory().getChildFile (padSample.file.relativePath);
                slot.status = bridge::PadSampleStatus::missing;
            }
        }

        composeKitThatPlays();
        emitKitState();

        projectFile = file;
        uiDirty = false;
        savedAppPart = appPart();
        rememberProject (file);
        sendLoadedProject (project.ui, missingKit);
        emitTransportState();
        emitProjectInfo (true);
        return {};
    }

    void MainComponent::rememberProject (const juce::File& file)
    {
        recentProjects.addFile (file);
        settings.setRecentProjects (recentProjects.toString());
        settings.setLastProjectFile (file);
        projectMenu.menuItemsChanged();
    }

    void MainComponent::sendLoadedProject (const juce::var& ui, const std::optional<std::string>& missingKit)
    {
        auto event = bridge::projectLoadedToVar (ui, currentMixer, missingKit);

        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::projectLoaded, event);
        else
            projectToSend = std::move (event);
    }

    //==============================================================================
    // State

    MainComponent::AppPart MainComponent::appPart() const
    {
        const auto transport = engine.transportSettings();
        juce::StringArray padSamples;

        for (const auto& [note, slot] : padSlots)
            padSamples.add (juce::String (note) + " " + slot.file.getFullPathName());

        return { .kitPath = projectKitFile.getFullPathName(),
                 .padSamples = padSamples,
                 .transport = { .bpm = transport.bpm,
                                .timeSignature = transport.timeSignature,
                                .loop = transport.loop,
                                .metronome = engine.metronomeEnabled(),
                                .countIn = transport.countIn,
                                .humanizeTiming = engine.humanizeTiming(),
                                .humanizeVelocity = engine.humanizeVelocity() } };
    }

    bool MainComponent::projectDirty() const
    {
        const auto current = appPart();
        return uiDirty || current.kitPath != savedAppPart.kitPath || current.padSamples != savedAppPart.padSamples || ! sameTransport (current.transport, savedAppPart.transport);
    }

    juce::String MainComponent::projectName() const
    {
        return projectFile == juce::File() ? juce::String (untitledName) : projectFile.getFileNameWithoutExtension();
    }

    void MainComponent::emitProjectInfo (bool force)
    {
        const auto dirty = projectDirty();
        const auto name = projectName();

        if (! force && dirty == lastDirtySent && name == lastProjectNameSent)
            return;

        lastDirtySent = dirty;
        lastProjectNameSent = name;

        if (auto* const window = findParentComponentOfClass<juce::DocumentWindow>())
            window->setName (name + " - " + JUCE_APPLICATION_NAME_STRING);

        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::projectInfo,
                                                 bridge::projectInfoToVar (name.toStdString(), projectFile.getFullPathName().toStdString(), dirty));
    }

    void MainComponent::showProjectError (const juce::String& title, const std::string& message)
    {
        projectMessageBox = juce::NativeMessageBox::showScopedAsync (juce::MessageBoxOptions()
                                                                         .withIconType (juce::MessageBoxIconType::WarningIcon)
                                                                         .withTitle (title)
                                                                         .withMessage (juce::String (message))
                                                                         .withButton ("OK", cancelResult)
                                                                         .withAssociatedComponent (this),
                                                                     nullptr);
    }
} // namespace dc::app
