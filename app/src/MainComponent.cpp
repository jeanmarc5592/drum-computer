#include "MainComponent.h"

#include "WebUi.h"

namespace dc::app
{
    namespace
    {
        constexpr int maxPingMessageLength = 256;
        constexpr int releaseKitsIntervalMs = 250;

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
        startTimer (releaseKitsIntervalMs);

        if (const auto lastKit = settings.kitFile(); lastKit.existsAsFile())
            startLoadingKit (lastKit);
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

    void MainComponent::timerCallback()
    {
        engine.releaseUnusedKits();
    }
} // namespace dc::app
