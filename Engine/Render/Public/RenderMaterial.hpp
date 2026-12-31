#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <type_traits>

#include "EnumUtil.hpp"
#include "PackedTable.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RenderEnums.h"
#include "RenderTexture.hpp"
#include "ShadingModel.hpp"

namespace Crowy
{
    struct MaterialResource;

    using MaterialHandle = GenericHandle<MaterialResource>;
    using MaterialTable = PackedTable<MaterialResource>;

    // glTF 2.0 metallic-roughness
    struct MaterialData {
        Vec3 albedo = ones();
        f32 metallic = 0.0f;
        Vec3 emissive = zeros();
        f32 roughness = 0.5f;

        // 1 + a row of the frame's texture table, 0 for none; written from
        // MaterialResource::maps
        u32 albedoMapID = 0;
        u32 normalMapID = 0;
        u32 mrMapID = 0;
        // times the albedo texel's alpha; only the translucent pass blends with
        // it
        f32 opacity = 1.0f;

        // the engine never reads these; each shading model gives them a meaning
        Vec4 custom0{};
        Vec4 custom1{};

        // uv' = uv * xy + zw before any map is read
        Vec4 uvScaleOffset{1.0f, 1.0f, 0.0f, 0.0f};
        // multiplies `emissive`
        u32 emissiveMapID = 0;
        // a Masked material cuts where its opacity falls below it
        f32 alphaCutoff = 0.5f;
        // MaterialFlags
        u32 flags = 0;
        u32 _pad = 0;
    };
    static_assert(sizeof(MaterialData) == 112);
    static_assert(offsetof(MaterialData, emissive) == 16);
    static_assert(offsetof(MaterialData, albedoMapID) == 32);
    static_assert(offsetof(MaterialData, opacity) == 44);
    static_assert(offsetof(MaterialData, custom0) == 48);
    static_assert(offsetof(MaterialData, custom1) == 64);
    static_assert(offsetof(MaterialData, uvScaleOffset) == 80);
    static_assert(offsetof(MaterialData, emissiveMapID) == 96);
    static_assert(offsetof(MaterialData, alphaCutoff) == 100);
    static_assert(offsetof(MaterialData, flags) == 104);
    static_assert(std::is_trivially_copyable_v<MaterialData>);

    enum class MaterialFlags : u32 { CROWY_MATERIAL_FLAGS(CROWY_ENUMERATOR) };

    struct MaterialMaps {
        TextureHandle albedo;
        TextureHandle emissive;
    };

    // a DrawFilter admits a mask of these
    enum class MaterialDomain : u32 {
        Opaque = 1u << 0,
        Translucent = 1u << 1,
        // opaque where opacity reaches alphaCutoff, cut elsewhere, in depth too
        Masked = 1u << 2,
    };

    // clang-format off
    CROWY_ENUM_BEGIN(MaterialDomain)
        CROWY_ENUM_VALUE(Opaque)
        CROWY_ENUM_VALUE(Translucent)
        CROWY_ENUM_VALUE(Masked)
    CROWY_ENUM_END()
    // clang-format on

    struct MaterialPipelineDesc {
        RHIShaderDesc vertexShader{.entryPoint = "vs_main"};
        RHIShaderDesc fragmentShader{.entryPoint = "fs_main"};
        RHIShaderDesc maskShader{.entryPoint = "fs_masked_depth"};
        std::filesystem::path shadingModule = PBRShadingModule;
        RHIPrimitiveTopology topology = RHIPrimitiveTopology::TriangleList;
        // every pass culls alike, or Equal fails on double-sided back faces
        RHIRasterizerState rasterizer{};
        std::optional<RHIBlendState> blend = std::nullopt;
        MaterialDomain domain = MaterialDomain::Opaque;
    };

    struct MaterialResource {
        MaterialData data{};
        MaterialPipelineDesc pipeline{};
        MaterialMaps maps{};
    };
}
