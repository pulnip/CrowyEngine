#pragma once

// ShadowSampleSpike pins this on both backends
float2 clipToTextureUV(float2 clipXY){
    return float2(0.5 + 0.5 * clipXY.x, 0.5 - 0.5 * clipXY.y);
}

// for uv in [0, 1)
int2 textureUVToTexel(float2 uv, uint2 size){
    return int2(uv * float2(size));
}
