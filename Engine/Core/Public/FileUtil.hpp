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

    // Whether the file opens with a Git LFS pointer's signature.
    bool isLfsPointer(const std::filesystem::path&);

    // The entries of a directory sorted by name; an unreadable or missing one
    // gives none.
    std::vector<DirectoryEntry> listDirectory(const std::filesystem::path&);

    // Writes a newly created, uniquely named neighbour of the target and
    // renames it over; on failure the neighbour it created is removed, the
    // target is untouched and it throws.
    void replaceFileContents(const std::filesystem::path&, StrView contents);
}
