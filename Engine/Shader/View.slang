#pragma once

// ViewData on the C++ side

// scalars and float4 only, so HLSL and Metal lay it out alike
cbuffer view : register(b1) {
    float4x4 viewProj;
    uint debugMode;
    uint shadowFilter;
    uint _pad1;
    uint _pad2;
    float4 cameraPosition;
    float4 skyAmbient;
    float4 groundAmbient;
};
