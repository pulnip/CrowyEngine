#pragma once

#include "DX12Definitions.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // call right before Present, while the back buffer still holds the frame
    bool DumpFrame(CommandQueue& queue, Texture& backBuffer, const Str& path);
}
