#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <optional>

namespace dc::app
{
    /** URL of the Vite dev server used by Debug builds (see ui/vite.config.ts). */
    inline constexpr const char* devServerUrl = "http://localhost:5173/";

    /** The first URL the WebView loads: the dev server in Debug, the embedded UI otherwise. */
    juce::String getUiStartUrl();

    /** Only our own UI may be loaded: the dev server (Debug only) or the embedded resources. */
    bool isAllowedUiUrl (const juce::String& url);

    /** Serves the embedded UI build (ui/dist) to the WebView. Returns nothing in Debug builds. */
    std::optional<juce::WebBrowserComponent::Resource> getUiResource (const juce::String& path);

    /** MIME type for a file extension without the dot, e.g. "js". */
    juce::String getMimeType (const juce::String& extension);
} // namespace dc::app
