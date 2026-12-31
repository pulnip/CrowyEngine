#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    // looks along its actor's +Z; the camera with the lowest FileId is the one
    // extracted
    struct CameraComponent {
        f32 fovY = 1.0471976f;
        f32 nearZ = 0.1f;
        f32 farZ = 1000.0f;
    };
}
