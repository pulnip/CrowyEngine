#pragma once

#include <filesystem>
#include <vector>

#include "Primitives.hpp"

namespace Crowy
{
    Str readFileAsString(const std::filesystem::path&);
    std::vector<u8> readFileAsBinary(const std::filesystem::path&);

    // Writes `<path>.tmp` beside the target and renames it over; on failure
    // the temporary is removed, the target is untouched and it throws.
    void replaceFileContents(const std::filesystem::path&, StrView contents);
}
