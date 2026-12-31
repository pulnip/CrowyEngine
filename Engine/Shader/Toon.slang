// after Godot's DIFFUSE_TOON
// custom0 = (shadowThreshold, highlightSize, rimStrength, rimWidth)
// custom1 = (shadeTint.rgb, unused); ToonLanes in ShadingModel.hpp mirrors it
import Shading;

static const float PI = 3.14159265;

struct ToonShading : IShadingModel {
    static void accumulate(Surface s, LightSample light, float3 toViewer, inout LightSum sum) {
        float NoL = dot(s.normal, light.direction);
        float w = max(s.roughness, 0.01);

        // in the band the map's terminator lands as texel stairs, so the band
        // alone shades
        float unshadowed = light.shadow > 0.0 ? light.attenuation / light.shadow : 1.0;
        float lit = step(s.custom0.x, NoL < w ? unshadowed : light.attenuation);

        float band = smoothstep(-w, w, NoL) * lit;
        sum.diffuse += light.radiance * band / PI;

        float3 R = reflect(-light.direction, s.normal);
        float highlight = step(1.0 - s.custom0.y, dot(R, toViewer)) * band;
        // step(1, x) is 1 at x = 1 exactly
        highlight *= step(1e-6, s.custom0.y);

        float edge = 1.0 - saturate(dot(s.normal, toViewer));
        float rim = smoothstep(1.0 - max(s.custom0.w, 1e-3), 1.0, edge) * s.custom0.z;

        sum.specular += light.radiance * (highlight + rim);
    }

    static float3 ambient(Surface s, float3 toViewer, float3 irradiance) {
        return s.custom1.rgb;
    }

    static float3 compose(Surface s, LightSum sum, float3 ambient) {
        return s.albedo * (ambient + sum.diffuse) + sum.specular + s.emissive;
    }
}

export struct MaterialShading : IShadingModel = ToonShading;
