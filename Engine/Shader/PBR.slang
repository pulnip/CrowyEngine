// glTF metallic-roughness: GGX, height-correlated Smith, Schlick's Fresnel,
// Lambert
#include "BRDF.slang"
import Shading;

struct PBRShading : IShadingModel {
    static void accumulate(Surface s, LightSample light, float3 toViewer, inout LightSum sum) {
        float3 N = s.normal;
        float3 V = toViewer;
        float3 L = light.direction;

        float NoL = saturate(dot(N, L));
        float NoV = saturate(dot(N, V)) + 1e-5;

        float3 H = normalize(L + V);
        float NoH = saturate(dot(N, H));
        float VoH = saturate(dot(V, H));

        float a = max(s.roughness * s.roughness, 1e-3);
        float3 f0 = lerp(float3(0.04, 0.04, 0.04), s.albedo, s.metallic);
        float3 F = fresnelSchlick(f0, VoH);

        float3 specular = F * distributionGGX(NoH, a) * visibilitySmith(NoV, NoL, a);
        float3 diffuse = (1.0 - F) * (1.0 - s.metallic) * s.albedo / PI;

        // the goldens depend on the order of these terms
        sum.diffuse += (diffuse + specular) * light.radiance * NoL * light.attenuation;
    }

    static float3 ambient(Surface s, float3 toViewer, float3 irradiance) {
        return irradiance * s.albedo;
    }

    static float3 compose(Surface s, LightSum sum, float3 ambient) {
        return sum.diffuse + sum.specular + ambient + s.emissive;
    }
}

export struct MaterialShading : IShadingModel = PBRShading;
