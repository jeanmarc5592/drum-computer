#include "ShippedGrooveData.h"

#include "ShippedGrooveFiles.h"

#include <algorithm>

namespace dc::app
{
    namespace
    {
        const EmbeddedFile* findFile (std::string_view path)
        {
            const auto files = shippedGrooveFiles();
            const auto found = std::ranges::find (files, path, &EmbeddedFile::path);
            return found == files.end() ? nullptr : &*found;
        }
    } // namespace

    std::string shippedGrooveIndex()
    {
        const auto* file = findFile ("library.json");

        if (file == nullptr)
            return {};

        const auto bytes = std::as_bytes (file->bytes);
        std::string text (bytes.size(), '\0');
        std::ranges::transform (bytes, text.begin(), [] (std::byte b)
                                { return static_cast<char> (b); });
        return text;
    }

    std::optional<std::vector<std::byte>> readShippedGroove (const std::string& file)
    {
        const auto* found = findFile (file);

        if (found == nullptr)
            return std::nullopt;

        const auto bytes = std::as_bytes (found->bytes);
        return std::vector<std::byte> (bytes.begin(), bytes.end());
    }
} // namespace dc::app
