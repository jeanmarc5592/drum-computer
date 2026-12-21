#include "MainComponent.h"

#include "WebUi.h"

#include <dc/engine/sequencer/MidiGrooveReader.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <span>

namespace dc::app
{
    namespace
    {
        constexpr int maxPingMessageLength = 256;
        constexpr int timerHz = 30; // playhead updates and freeing replaced kits and grooves

        juce::var makeObject (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
        {
            auto object = juce::DynamicObject::Ptr { new juce::DynamicObject() };

            for (const auto& [name, value] : properties)
                object->setProperty (name, value);

            return juce::var { object.get() };
        }

        juce::var failure (const juce::String& message)
        {
            return makeObject ({ { "ok", false }, { "error", message } });
        }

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
          browser (createBrowserOptions())
    {
        addAndMakeVisible (browser);
        browser.goToURL (getUiStartUrl());
        setSize (1100, 720);
        startTimerHz (timerHz);
        restoreTransport();

        if (const auto lastKit = settings.kitFile(); lastKit.existsAsFile())
            startLoadingKit (lastKit);

        if (const auto lastGroove = settings.grooveFile(); lastGroove != juce::File())
            loadGroove (lastGroove);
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
        emitPlayhead (engine.playPosition());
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
        kitState.availableNotes = bridge::availableNotes (*result.kit);
        kitState.error.clear();

        engine.setKit (std::move (result.kit));
        settings.setKitFile (sfzFile);
        emitKitState();
    }

    void MainComponent::emitKitState()
    {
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

    void MainComponent::emitPlayhead (const PlayPosition& position)
    {
        lastPlayhead = position;

        if (uiReady)
            browser.emitEventIfBrowserIsVisible (bridge::events::playhead, bridge::playheadToVar (position));
    }

    void MainComponent::timerCallback()
    {
        engine.releaseUnused();

        // The audio thread starts and stops the transport (play, stop, the end of a groove with
        // loop off), so the UI hears about it here.
        const auto position = engine.playPosition();

        if (position.playing != lastPlayingSent || position.countingIn != lastCountingInSent)
            emitTransportState();

        // While playing, every tick moves the editor's playhead line; stopped, only changes count.
        if (position.playing || position.playing != lastPlayhead.playing || position.countingIn != lastPlayhead.countingIn
            || position.bar != lastPlayhead.bar || position.beat != lastPlayhead.beat)
            emitPlayhead (position);
    }
} // namespace dc::app
