#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    // the effect of this name in the EffectSystem follows the actor, and
    // outlives this
    struct EffectComponent {
        Str effect;
    };
}
