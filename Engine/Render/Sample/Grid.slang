#pragma once

static const float GridMajor = 1.0;
static const float GridMinor = 0.25;

float gridLine(float2 coord, float2 footprint, float spacing) {
    float2 toLine = abs(frac(coord / spacing - 0.5) - 0.5) * spacing;
    float2 pixels = toLine / max(footprint, 1e-5);
    float cellPixels = spacing / max(max(footprint.x, footprint.y), 1e-5);

    return (1.0 - saturate(min(pixels.x, pixels.y))) *
        saturate((cellPixels - 2.0) / 4.0);
}

float gridDarkening(float3 posWorld, float3 N) {
    // derivatives are undefined in a branch neighbors might not take; the
    // vector fwidth does not target Metal
    float3 footprint = float3(
        fwidth(posWorld.x),
        fwidth(posWorld.y),
        fwidth(posWorld.z)
    );

    float3 a = abs(N);
    float2 coord = posWorld.xy;
    float2 width = footprint.xy;
    if(a.y >= a.x && a.y >= a.z) {
        coord = posWorld.xz;
        width = footprint.xz;
    } else if(a.x >= a.z) {
        coord = posWorld.zy;
        width = footprint.zy;
    }

    float major = gridLine(coord, width, GridMajor);
    float minor = gridLine(coord, width, GridMinor);

    return max(0.55 * major, 0.25 * minor);
}
