#pragma once

#include "RenderEnums.h"

static const float3 OverdrawLayer = float3(0.2, 0.1, 0.05);

// called last; shadow is 1 lit, 0 shadowed
float3 applyDebugView(
    uint mode,
    float3 lit,
    float3 unshaded,
    float3 normalWS,
    float deviceDepth,
    float shadow
){
    switch(mode) {
    case DebugModeUnshaded:
        return unshaded;
    case DebugModeNormals:
        return normalWS * 0.5 + 0.5;
    case DebugModeDepth:
        // tuned to a near plane around 0.05
        return (1.0 - pow(deviceDepth, 100.0)).xxx;
    case DebugModeOverdraw:
        return OverdrawLayer;
    case DebugModeShadow:
        return shadow.xxx;
    default:
        return lit;
    }
}
