#pragma once

#include <vector>

#include "ModelLoader.hpp"
#include "World.hpp"

namespace Crowy
{
    // one actor per node, by node; the top ones go under `parent`
    std::vector<ActorId> spawnModelActors(
        World& world,
        const ModelData& model,
        ActorId parent = ActorId::InvalidHandle()
    );
}
