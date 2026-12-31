#pragma once

#include <filesystem>

#include "DOM.hpp"
#include "World.hpp"

namespace Crowy
{
    // parents before children; throws, naming every component it cannot write
    DOM::Value saveScene(const World& world);
    // into an empty World, as of its next Sync; throws with every problem
    // found, and then no actor lands
    void loadScene(World& world, DOM::Value scene);

    // exactly the bytes a scene file holds
    Str saveSceneText(const World& world);
    // a failed write leaves the old file
    void saveSceneFile(const World& world, const std::filesystem::path& path);
    void loadSceneFile(World& world, const std::filesystem::path& path);
}
