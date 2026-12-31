#pragma once

#include "Primitives.hpp"
#include "SampleScene.hpp"

namespace Crowy
{
    // open toward -Z, red at -X, green at +X, every wall facing inward
    SceneData MakeCornellBox(f32 halfSize = 1.0f);
}
