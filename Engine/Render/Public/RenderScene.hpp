#pragma once

#include <vector>

#include "EnumUtil.hpp"
#include "Geometry/Overlap3D.hpp"
#include "GeometryPool.hpp"
#include "LinearAlgebra.hpp"
#include "MeshAsset.hpp"
#include "PackedTable.hpp"
#include "Primitives.hpp"
#include "RHIFWD.hpp"
#include "RenderLight.hpp"
#include "RenderMaterial.hpp"
#include "RenderTexture.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    struct MeshResource;
    struct PrimitiveSnapshot;

    using MeshHandle = GenericHandle<MeshResource>;
    using MeshTable = PackedTable<MeshResource>;
    using PrimitiveHandle = GenericHandle<PrimitiveSnapshot>;
    using PrimitiveTable = PackedTable<PrimitiveSnapshot>;

    enum class PrimitiveFlags : u32 {
        None = 0,
        Visible = 1u << 0,
        CastShadow = 1u << 1,
    };

    struct SubMesh {
        GeometryAllocation geometry{};
        AABB3D localBounds{};
        // index into MeshResource::materials, not a row in the material table
        u32 materialSlot = 0;
    };

    using SubMeshes = std::vector<SubMesh>;
    using MaterialHandles = std::vector<MaterialHandle>;

    MeshResource meshResourceOf(
        MeshAssetHandle asset,
        MaterialHandles materials
    );

    struct MeshResource {
        SubMeshes subMeshes;
        // one per material slot the submeshes name
        MaterialHandles materials;
        AABB3D localBounds{};
        // keeps the pool ranges subMeshes draw alive; empty for geometry the
        // caller placed itself
        MeshAssetHandle source;
    };

    struct PrimitiveSnapshot {
        Mat4 localToWorld = unitMat();
        // in world space
        AABB3D worldBounds{};
        MeshHandle mesh;
        PrimitiveFlags flags =
            combine(PrimitiveFlags::Visible, PrimitiveFlags::CastShadow);
    };

    // Written only by extraction.
    class RenderScene {
    private:
        TextureTable textures;
        MaterialTable materials;
        MeshTable meshes;
        PrimitiveTable primitives;
        LightTable lights;
        EnvironmentSnapshot environment;

    public:
        RenderScene() = default;
        ~RenderScene() = default;
        CROWY_DECLARE_TRANSFERABLE(RenderScene)

        auto& Textures(this auto& self) noexcept { return self.textures; }
        auto& Materials(this auto& self) noexcept { return self.materials; }
        auto& Meshes(this auto& self) noexcept { return self.meshes; }
        auto& Primitives(this auto& self) noexcept { return self.primitives; }
        auto& Lights(this auto& self) noexcept { return self.lights; }
        auto& Environment(this auto& self) noexcept { return self.environment; }

        void RetireTextures(RHIDevice& device);
    };
}
