#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dc::app
{
    /** The shipped library index (grooves/library.json), embedded as binary data. */
    [[nodiscard]] std::string shippedGrooveIndex();

    /** A shipped groove file by its path in the index (for example midi/blast.mid). */
    [[nodiscard]] std::optional<std::vector<std::byte>> readShippedGroove (const std::string& file);
} // namespace dc::app
