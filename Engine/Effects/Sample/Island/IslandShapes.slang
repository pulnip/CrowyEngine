#pragma once

#include "IslandScene.h"

static const float3 IslandRadii = float3(ISLAND_RADII);
static const float TipiFacetAngle = 6.2831853 / float(ISLAND_TIPI_FACETS);

float islandCrown(float2 xz) {
    float2 q = xz / IslandRadii.xz;
    float inside = 1.0 - dot(q, q);
    return inside > 0.0
        ? ISLAND_CENTER_Y + IslandRadii.y * sqrt(inside)
        : ISLAND_CENTER_Y;
}

float2 tipiFacetNormal(uint k) {
    float azimuth =
        ISLAND_TIPI_FIRST_POLE + (float(k) + 0.5) * TipiFacetAngle;
    return float2(sin(azimuth), cos(azimuth));
}

float tipiReach(float2 xz, out uint facet) {
    float reach = dot(xz, tipiFacetNormal(0u));
    facet = 0u;
    for(uint k = 1u; k < ISLAND_TIPI_FACETS; ++k) {
        float across = dot(xz, tipiFacetNormal(k));
        if(across > reach) {
            reach = across;
            facet = k;
        }
    }
    return reach;
}

float tipiApothem(float y) {
    float base = ISLAND_TIPI_RADIUS * cos(0.5 * TipiFacetAngle);
    return base * (ISLAND_TIPI_APEX_Y - y) /
           (ISLAND_TIPI_APEX_Y - ISLAND_TIPI_BASE_Y);
}

float tipiRoof(float2 xz) {
    uint facet;
    float reach = tipiReach(xz, facet);
    float base = ISLAND_TIPI_RADIUS * cos(0.5 * TipiFacetAngle);
    return ISLAND_TIPI_APEX_Y -
           (ISLAND_TIPI_APEX_Y - ISLAND_TIPI_BASE_Y) * reach / base;
}
