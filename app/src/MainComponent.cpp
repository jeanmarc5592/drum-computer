#include "MainComponent.h"

#include "WebUi.h"

namespace dc::app
{
    namespace
    {
        constexpr int maxPingMessageLength = 256;

        juce::var makeObject (std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
        {
            auto object = juce::DynamicObject::Ptr { new juce::DynamicObject() };

            for (const auto& [name, value] : properties)
                object->setProperty (name, value);

            return juce::var { object.get() };
        }
    } // namespace

    bool UiBrowser::pageAboutToLoad (const juce::String& newUrl)
    {
        return isAllowedUiUrl (newUrl);
    }

    MainComponent::MainComponent()
        : browser (createBrowserOptions())
    {
        addAndMakeVisible (browser);
        browser.goToURL (getUiStartUrl());
        setSize (1100, 720);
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
            .withResourceProvider ([] (const juce::String& path)
                                   { return getUiResource (path); });
    }

    void MainComponent::handlePing (const juce::Array<juce::var>& args,
                                    const juce::WebBrowserComponent::NativeFunctionCompletion& complete) const
    {
        // Validate everything that comes from JS.
        if (args.size() != 1 || ! args[0].isString() || args[0].toString().length() > maxPingMessageLength)
        {
            complete (makeObject ({ { "ok", false }, { "error", "ping expects one string of at most 256 characters" } }));
            return;
        }

        complete (makeObject ({ { "ok", true }, { "reply", "pong" }, { "echo", args[0] } }));
    }

    void MainComponent::handleUiReady (const juce::WebBrowserComponent::NativeFunctionCompletion& complete)
    {
        uiReady = true;
        complete (juce::var { true });

        // Events may only be sent once the page has told us it is listening.
        browser.emitEventIfBrowserIsVisible ("engineInfo",
                                             makeObject ({ { "appVersion", JUCE_APPLICATION_VERSION_STRING },
                                                           { "juceVersion", juce::SystemStats::getJUCEVersion() } }));
    }
} // namespace dc::app
