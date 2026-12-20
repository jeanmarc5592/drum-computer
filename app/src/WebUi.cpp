#include "WebUi.h"

#include <unordered_map>

#if ! DC_UI_DEV_SERVER
    #include <UiBinaryData.h>
#endif

namespace dc::app
{
    juce::String getUiStartUrl()
    {
#if DC_UI_DEV_SERVER
        return juce::String { devServerUrl };
#else
        return juce::WebBrowserComponent::getResourceProviderRoot();
#endif
    }

    bool isAllowedUiUrl (const juce::String& url)
    {
#if DC_UI_DEV_SERVER
        return url.startsWith (devServerUrl);
#else
        return url.startsWith (juce::WebBrowserComponent::getResourceProviderRoot());
#endif
    }

    juce::String getMimeType (const juce::String& extension)
    {
        static const std::unordered_map<juce::String, const char*> mimeTypes {
            { "html", "text/html" },
            { "js", "text/javascript" },
            { "mjs", "text/javascript" },
            { "css", "text/css" },
            { "json", "application/json" },
            { "svg", "image/svg+xml" },
            { "png", "image/png" },
            { "ico", "image/x-icon" },
            { "woff2", "font/woff2" },
        };

        const auto it = mimeTypes.find (extension.toLowerCase());
        return it != mimeTypes.end() ? juce::String { it->second } : juce::String { "application/octet-stream" };
    }

    std::optional<juce::WebBrowserComponent::Resource> getUiResource ([[maybe_unused]] const juce::String& path)
    {
#if DC_UI_DEV_SERVER
        return std::nullopt;
#else
        // Vite emits unique file names (index.html, assets/index-<hash>.js, ...), so the file name
        // alone identifies a resource. JUCE's binary data keeps only the file name.
        const auto requested = path == "/" ? juce::String { "index.html" } : path.fromLastOccurrenceOf ("/", false, false);

        for (int i = 0; i < UiBinaryData::namedResourceListSize; ++i)
        {
            if (requested != UiBinaryData::originalFilenames[i])
                continue;

            int size = 0;
            const auto* data = UiBinaryData::getNamedResource (UiBinaryData::namedResourceList[i], size);

            if (data == nullptr)
                return std::nullopt;

            const auto* bytes = reinterpret_cast<const std::byte*> (data);
            return juce::WebBrowserComponent::Resource { { bytes, bytes + size },
                                                         getMimeType (requested.fromLastOccurrenceOf (".", false, false)) };
        }

        return std::nullopt;
#endif
    }
} // namespace dc::app
