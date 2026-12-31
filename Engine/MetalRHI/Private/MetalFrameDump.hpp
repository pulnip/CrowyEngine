#pragma once

#include <functional>

#include <Metal/MTLCommandBuffer.hpp>
#include <QuartzCore/CAMetalDrawable.hpp>

#include "Primitives.hpp"

namespace Crowy
{
    // for 8-bit RGBA or BGRA; onDone runs on the completion handler's thread
    void DumpFrame(
        MTL::CommandBuffer&,
        CA::MetalDrawable&,
        Str path,
        std::function<void(bool written)> onDone
    );
}
