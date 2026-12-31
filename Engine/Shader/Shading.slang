// Imported, never included, so the pass and the module it links share one
// declaration of each type.

struct Surface {
    float3 albedo;
    float metallic;
    float3 emissive;
    float roughness;
    // world, unit, toward the viewer
    float3 normal;
    float opacity;
    float4 custom0;
    float4 custom1;
};

struct LightSample {
    // unit, surface to light
    float3 direction;
    // before attenuation, before any cosine
    float3 radiance;
    // falloff x shadow
    float attenuation;
    // the shadow term alone
    float shadow;
};

struct LightSum {
    float3 diffuse;
    float3 specular;
};

// The engine walks the lights and calls accumulate once per light, then
// ambient and compose once per fragment.
interface IShadingModel {
    static void accumulate(Surface s, LightSample light, float3 toViewer, inout LightSum sum);
    // irradiance is the view's ambient at s.normal
    static float3 ambient(Surface s, float3 toViewer, float3 irradiance);
    static float3 compose(Surface s, LightSum sum, float3 ambient);
}

// What a program that links no module resolves to; it draws magenta.
struct UnlinkedShading : IShadingModel {
    static void accumulate(Surface s, LightSample light, float3 toViewer, inout LightSum sum) {}
    static float3 ambient(Surface s, float3 toViewer, float3 irradiance) {
        return float3(0.0, 0.0, 0.0);
    }
    static float3 compose(Surface s, LightSum sum, float3 ambient) {
        return float3(1.0, 0.0, 1.0);
    }
}
