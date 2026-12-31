#pragma once

#include "Primitives.hpp"

// Modules a material links into its color passes, each exporting
// MaterialShading for ForwardShading.slang.
namespace Crowy
{
    struct ToonLanes;

    inline constexpr CStr PBRShadingModule = "Engine/Shader/PBR.slang";
    // a terminator band, a hard highlight, a rim
    inline constexpr CStr ToonShadingModule = "Engine/Shader/Toon.slang";
    inline constexpr CStr UnlitShadingModule = "Engine/Shader/Unlit.slang";

    // Toon.slang's reading of the lanes, custom0 then custom1
    struct ToonLanes {
        // the attenuation that counts as lit; 0 lights what the shadow darkens
        f32 shadowThreshold = 0.5f;
        // 1 - cos of the highlight's radius; 0 turns it off
        f32 highlightSize = 0.05f;
        f32 rimStrength = 0.0f;
        // how far in from the silhouette the rim reaches, in 1 - N.V
        f32 rimWidth = 0.3f;
        // multiplied into the unlit albedo
        Vec3 shadeTint{0.30f, 0.28f, 0.42f};
    };

    inline constexpr Vec4 toonCustom0(const ToonLanes& lanes) {
        return {
            lanes.shadowThreshold,
            lanes.highlightSize,
            lanes.rimStrength,
            lanes.rimWidth
        };
    }

    inline constexpr Vec4 toonCustom1(const ToonLanes& lanes) {
        return {lanes.shadeTint.x, lanes.shadeTint.y, lanes.shadeTint.z, 0.0f};
    }
}
