#pragma once

#include "EnumUtil.hpp"
#include "RenderScene.hpp"

namespace Crowy
{
    struct MeshRowComponent {
        MeshHandle mesh;
        PrimitiveFlags flags =
            combine(PrimitiveFlags::Visible, PrimitiveFlags::CastShadow);
        PrimitiveHandle row;
    };
}
