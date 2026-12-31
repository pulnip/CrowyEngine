#pragma once

#include "LinearAlgebra.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // one per World, its sun a directional LightComponent on the same actor;
    // colors are linear
    struct EnvironmentComponent {
        Vec3 skyAmbient = zeros();
        Vec3 groundAmbient = zeros();
        Vec3 skyColor = zeros();
    };
}
