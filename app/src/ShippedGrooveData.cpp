#include "ShippedGrooveData.h"

#include <GrooveBinaryData.h>

#include <juce_core/juce_core.h>

namespace dc::app
{
    namespace
    {
        /** JUCE's binary data keeps only file names; the groove ids, and so the file names, are unique. */
        std::optional<std::vector<std::byte>> resource (const juce::String& fileName)
        {
            for (int i = 0; i < GrooveBinaryData::namedResourceListSize; ++i)
            {
                if (fileName != GrooveBinaryData::originalFilenames[i])
                    continue;

                int size = 0;
                const auto* data = GrooveBinaryData::getNamedResource (GrooveBinaryData::namedResourceList[i], size);

                if (data == nullptr)
                    return std::nullopt;

                const auto* bytes = reinterpret_cast<const std::byte*> (data);
                return std::vector<std::byte> { bytes, bytes + size };
            }

            return std::nullopt;
        }
    } // namespace

    std::string shippedGrooveIndex()
    {
        const auto bytes = resource ("library.json");

        if (! bytes.has_value())
            return {};

        return { reinterpret_cast<const char*> (bytes->data()), bytes->size() };
    }

    std::optional<std::vector<std::byte>> readShippedGroove (const std::string& file)
    {
        return resource (juce::String (file).fromLastOccurrenceOf ("/", false, false));
    }
} // namespace dc::app
