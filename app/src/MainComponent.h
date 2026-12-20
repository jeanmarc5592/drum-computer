#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace dc::app
{
    /** A WebBrowserComponent that refuses to navigate away from our own UI. */
    class UiBrowser : public juce::WebBrowserComponent
    {
    public:
        using WebBrowserComponent::WebBrowserComponent;

        bool pageAboutToLoad (const juce::String& newUrl) override;
    };

    /** Hosts the React UI and exposes the C++ <-> JS bridge (native functions and events). */
    class MainComponent : public juce::Component
    {
    public:
        MainComponent();
        ~MainComponent() override = default;

        void resized() override;

    private:
        juce::WebBrowserComponent::Options createBrowserOptions();
        void handlePing (const juce::Array<juce::var>& args, const juce::WebBrowserComponent::NativeFunctionCompletion& complete) const;
        void handleUiReady (const juce::WebBrowserComponent::NativeFunctionCompletion& complete);

        bool uiReady = false;
        UiBrowser browser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
} // namespace dc::app
