// Reads depth and blends nothing onto the scene color, which must stay byte for
// byte.

#include "Fullscreen.slang"

[shader("fragment")]
float4 fs_blend(FullscreenVertexOut input) : SV_Target {
    // weighted by an alpha of 0 into every channel
    const float depth = loadTexel(fullscreen.source, input.position).r;

    return float4(depth, depth, depth, 0.0);
}
