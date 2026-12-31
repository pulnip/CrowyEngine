#pragma once

#include <expected>
#include <vector>

#include "AssetRoots.hpp"
#include "AssetStore.hpp"
#include "DOM.hpp"
#include "Primitives.hpp"
#include "RenderMaterial.hpp"
#include "RenderScene.hpp"
#include "RenderTexture.hpp"
#include "TextureAsset.hpp"

namespace Crowy
{
    struct MaterialDesc;
    struct MaterialAsset;

    using MaterialStore = AssetStore<MaterialAsset>;
    using MaterialAssetHandle = AssetHandle<MaterialAsset>;
    using MaterialAssetHandles = std::vector<MaterialAssetHandle>;

    std::expected<MaterialDesc, Str> parseMaterialDesc(DOM::Value document);
    DOM::Value serializeMaterialDesc(const MaterialDesc& desc);
    std::expected<MaterialResource, Str> materialResourceOf(
        const MaterialDesc& desc,
        const AssetRoots& roots
    );

    // a texture that fails to load is told and sampled as
    // engine:Builtin/Missing
    std::expected<MaterialAsset, Str> loadMaterialAsset(
        RenderScene& scene,
        TextureStore& textures,
        const AssetRoots& roots,
        const AssetRef& ref
    );
    void releaseMaterialAsset(RenderScene& scene, MaterialAsset asset);

    // colors are read as sRGB
    struct MaterialTexture {
        AssetRef texture;
        TextureSampler sampler = TextureSampler::LinearWrap;
    };

    struct MaterialDesc {
        MaterialDomain domain = MaterialDomain::Opaque;
        // exports vs_main and fs_main, and fs_masked_depth when Masked; none
        // draws the standard forward shader
        AssetRef shader;
        // none links PBR
        AssetRef shadingModule;
        bool doubleSided = false;
        bool receiveShadow = true;
        MaterialData data{};
        MaterialTexture albedoMap;
        MaterialTexture emissiveMap;
    };

    struct MaterialTextureAsset {
        TextureAssetHandle asset;
        TextureHandle row;
    };

    struct MaterialAsset {
        MaterialHandle row;
        MaterialTextureAsset albedo;
        MaterialTextureAsset emissive;
    };
}
