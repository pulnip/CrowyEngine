#pragma once

#include <functional>

#include "Actor.hpp"
#include "System.hpp"

namespace Crowy
{
    // run once a frame in Update
    struct ScriptComponent {
        std::function<void(World&, ActorId, const FrameTime&)> run;
    };
}
