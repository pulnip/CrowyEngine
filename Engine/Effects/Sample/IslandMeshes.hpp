#pragma once

#include "MeshData.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // with the stretch's own normals: the vertex stage turns a normal by the
    // rotation alone
    MeshData makeEllipsoid(Vec3 radii);

    MeshData makeCylinder(f32 radius, f32 halfLength, u32 segments);

    MeshData makeTipiCanvas();

    MeshData makeSeaGrid(f32 inner, f32 outer, u32 segments);
}
