#pragma once

#include "RenderScene.hpp"
#include "World.hpp"

namespace Crowy
{
    void writePrimitiveRow(
        const World& world,
        ActorId actor,
        RenderScene& scene,
        PrimitiveHandle row,
        MeshHandle mesh,
        PrimitiveFlags flags
    );
}
