#pragma once

#include <filesystem>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "AssetRoots.hpp"
#include "FileUtil.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // The "Project" window: the content root and the engine: mount as
    // read-only trees, each listing kept until it closes or is refreshed.
    class ProjectPanel {
    public:
        using OpenFile = std::function<void(const std::filesystem::path&)>;

    private:
        using Listings = std::unordered_map<Str, std::vector<DirectoryEntry>>;

        Listings listings;
        std::unordered_set<Str> listedThisFrame;
        Str selected;

    public:
        // `open` is asked for a double-clicked .json file
        void Draw(const AssetRoots& roots, const OpenFile& open);

    private:
        void drawRoot(
            CStr label,
            const std::filesystem::path& root,
            const OpenFile& open
        );
        void drawDirectory(
            const std::filesystem::path& directory,
            const OpenFile& open
        );
        void drawFile(const DirectoryEntry& entry, const OpenFile& open);
    };
}
