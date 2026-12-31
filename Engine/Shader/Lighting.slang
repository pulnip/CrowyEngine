#pragma once

#include "ClipToTexture.slang"
#include "RenderEnums.h"
#include "SceneData.slang"
// a module cannot see its importer's includes, so LightSample lives in the
// module both import
import Shading;

uint lightCount() {
    return pass.lightCount;
}

LightData loadLight(uint i) {
    StructuredBuffer<LightData> lights = pass.lights;

    return lights[pass.lightBase + i];
}

float shadowPcf2x2(Texture2D<float> map, uint2 size, float2 uv, float depth) {
    float2 texel = uv * float2(size) - 0.5;
    int2 base = int2(floor(texel));
    float2 weight = texel - float2(base);
    // an out-of-range Load is undefined on Metal
    int2 last = int2(size) - 1;

    float lit[4];
    for(int i = 0; i < 4; ++i) {
        int2 at = clamp(base + int2(i & 1, i >> 1), int2(0, 0), last);
        lit[i] = depth <= map.Load(int3(at, 0)) ? 1.0 : 0.0;
    }

    return lerp(
        lerp(lit[0], lit[1], weight.x),
        lerp(lit[2], lit[3], weight.x),
        weight.y
    );
}

// in world meters
float shadowTexelSize(LightData light, uint width) {
    return 2.0 / (length(light.worldToShadow[0].xyz) * float(width));
}

// 1 lit, 0 shadowed
float shadowVisibility(LightData light, float3 posWorld, float3 geoNormal) {
    Texture2D<float> map = pass.shadowMap;
    uint width;
    uint height;
    map.GetDimensions(width, height);
    bool pcf = shadowFilter == ShadowFilterPcf2x2;

    float3 L = -light.direction;
    float normalBias = light.shadowNormalBias;
    if(pcf)
        normalBias += shadowTexelSize(light, width);
    float NoL = saturate(dot(geoNormal, L));
    float3 p = posWorld + L * light.shadowBias +
        geoNormal * (normalBias * (1.0 - NoL));

    float4 clip = mul(light.worldToShadow, float4(p, 1.0));
    float2 uv = clipToTextureUV(clip.xy);
    if(any(uv < 0.0) || any(uv >= 1.0))
        return 1.0;
    float depth = min(clip.z, 1.0);

    if(pcf)
        return shadowPcf2x2(map, uint2(width, height), uv, depth);

    float stored = map.Load(int3(textureUVToTexel(uv, uint2(width, height)), 0));

    return depth <= stored ? 1.0 : 0.0;
}

LightSample evaluateLight(LightData light, float3 posWorld) {
    LightSample s;
    s.radiance = light.color;
    s.shadow = 1.0;
    s.attenuation = 1.0;
    if(light.kind == LightKindDirectional) {
        s.direction = -light.direction;

        return s;
    }

    float3 toLight = light.position - posWorld;
    float d2 = max(dot(toLight, toLight), 1e-4);
    s.direction = toLight * rsqrt(d2);
    // inverse square, windowed to 0 at the range
    float x = d2 * light.invRange * light.invRange;
    float window = saturate(1.0 - x * x);
    // glTF's cone; a point light's (0, 1) leaves 1
    float cone = saturate(
        dot(light.direction, -s.direction) * light.coneScale + light.coneOffset
    );
    s.attenuation = window * window / d2 * cone * cone;

    return s;
}

LightSample sampleLight(uint i, float3 posWorld, float3 geoNormal) {
    LightData light = loadLight(i);
    LightSample s = evaluateLight(light, posWorld);
    if(light.shadowIndex != NoShadow)
        s.shadow = shadowVisibility(light, posWorld, geoNormal);
    s.attenuation *= s.shadow;

    return s;
}

float shadowTerm(float3 posWorld, float3 geoNormal) {
    float shadow = 1.0;
    for(uint i = 0; i < lightCount(); ++i)
        shadow *= sampleLight(i, posWorld, geoNormal).shadow;

    return shadow;
}

float3 ambientIrradiance(float3 N) {
    return lerp(groundAmbient.xyz, skyAmbient.xyz, N.y * 0.5 + 0.5);
}
