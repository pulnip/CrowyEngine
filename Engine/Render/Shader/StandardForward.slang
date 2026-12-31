#include "ForwardShading.slang"

[shader("fragment")]
float4 fs_opaque(VertexOut v, bool frontFace : SV_IsFrontFace) : SV_Target {
    Surface s = makeSurface(v, frontFace);

    return float4(sceneColor(s, v), 1.0);
}

[shader("fragment")]
float4 fs_translucent(VertexOut v, bool frontFace : SV_IsFrontFace) : SV_Target {
    Surface s = makeSurface(v, frontFace);

    return float4(sceneColor(s, v), s.opacity);
}

[shader("fragment")]
float4 fs_masked(VertexOut v, bool frontFace : SV_IsFrontFace) : SV_Target {
    Surface s = makeSurface(v, frontFace);
    cutMasked(s, v.materialIndex);

    return float4(sceneColor(s, v), 1.0);
}

[shader("fragment")]
void fs_masked_depth(VertexOut v, bool frontFace : SV_IsFrontFace) {
    cutMasked(makeSurface(v, frontFace), v.materialIndex);
}
