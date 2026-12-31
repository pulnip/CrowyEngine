#pragma once

#include "ImageLoader.hpp"

namespace Crowy
{
    // one level of RGBA8 to a chain down to 1 x 1; other formats throw
    void generateMipChain(ImageData& image);
}
