#pragma once

#include <expected>
#include <vector>

#include "AssetRoots.hpp"
#include "AssetStore.hpp"
#include "Geometry/Overlap3D.hpp"
#include "GeometryPool.hpp"
#include "MeshData.hpp"
#include "ModelLoader.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct MeshAsset;
    struct MeshAssetSlot;

    using MeshStore = AssetStore<MeshAsset>;
    using MeshAssetHandle = AssetHandle<MeshAsset>;
    using MeshAssetSlots = std::vector<MeshAssetSlot>;

    std::expected<MeshAsset, Str> loadMeshAsset(
        GeometryPool& pool,
        const AssetRoots& roots,
        const AssetRef& ref
    );
    std::expected<MeshAsset, Str> uploadMeshAsset(
        GeometryPool& pool,
        ModelData model
    );
    void releaseMeshAsset(GeometryPool& pool, MeshAsset asset);

    struct MeshAssetSlot {
        // kept for picking
        MeshData mesh;
        GeometryAllocation geometry;
        // as the file names it; empty for faces that have none
        Str material;
    };

    struct MeshAsset {
        MeshAssetSlots slots;
        AABB3D bounds;
    };
}
