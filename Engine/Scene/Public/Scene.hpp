#pragma once

#include <filesystem>

#include "DOM.hpp"
#include "World.hpp"

namespace Crowy
{
    // parents before children; throws, naming every component it cannot
    // write
    DOM::Value saveScene(const World& world);
    // Into an empty World, as of its next Sync. Throws with every problem the
    // document has, and then no actor of it lands.
    void loadScene(World& world, DOM::Value scene);

    // exactly the bytes a scene file holds
    Str saveSceneText(const World& world);
    // saveSceneText replacing the file's contents; a failed write leaves the
    // old file
    void saveSceneFile(const World& world, const std::filesystem::path& path);
    void loadSceneFile(World& world, const std::filesystem::path& path);
}
