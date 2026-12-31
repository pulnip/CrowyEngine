#include "Fullscreen.slang"

[shader("fragment")]
float4 fs_main(FullscreenVertexOut input) : SV_Target {
    return loadTexel(fullscreen.source, input.position);
}
