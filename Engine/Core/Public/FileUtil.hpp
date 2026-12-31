#pragma once

#include <filesystem>
#include <vector>

#include "Primitives.hpp"

namespace Crowy
{
    struct DirectoryEntry {
        Str name;
        std::filesystem::path path;
        bool isDirectory = false;
    };

    Str readFileAsString(const std::filesystem::path&);
    std::vector<u8> readFileAsBinary(const std::filesystem::path&);

    bool isLfsPointer(const std::filesystem::path&);

    // sorted by name; an unreadable or missing directory gives none
    std::vector<DirectoryEntry> listDirectory(const std::filesystem::path&);

    // through a new file beside the target, renamed over it; a failure throws
    // and leaves the target untouched
    void replaceFileContents(const std::filesystem::path&, StrView contents);
}
