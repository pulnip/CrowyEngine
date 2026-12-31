#include "ForwardShading.slang"

[shader("fragment")]
float4 fs_normals(VertexOut v, bool frontFace : SV_IsFrontFace) : SV_Target {
    Surface s = makeSurface(v, frontFace);

    return float4(s.normal * 0.5 + 0.5, 1.0);
}
