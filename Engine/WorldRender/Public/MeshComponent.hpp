#pragma once

#include <vector>

#include "AssetRef.hpp"
#include "MaterialAsset.hpp"
#include "RenderScene.hpp"

namespace Crowy
{
    // materials go by slot index; a slot without one draws
    // engine:Builtin/Opaque
    struct MeshComponent {
        AssetRef mesh;
        std::vector<AssetRef> materials;
        bool visible = true;
        bool castShadow = true;

        // the refs the rows below were built from
        AssetRef builtMesh;
        std::vector<AssetRef> builtMaterials;
        MaterialAssetHandles materialAssets;
        MeshHandle resource;
        PrimitiveHandle row;
    };
}
