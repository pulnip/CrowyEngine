// Metal promises the same position from two pipelines only under [[invariant]].
// PASS: no magenta, and the golden drawn with depthPrepass off. FAIL: magenta
// where Equal missed.

#include "ForwardShading.slang"

[shader("fragment")]
float4 fs_main(VertexOut v) : SV_Target {
    return float4(loadMaterial(v.materialIndex).albedo, 1.0);
}
