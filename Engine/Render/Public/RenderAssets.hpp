#pragma once

#include "AssetRoots.hpp"
#include "GeometryPool.hpp"
#include "MeshAsset.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"
#include "TextureAsset.hpp"

namespace Crowy
{
    // The meshes and textures that sessions on one pool share; it dies after
    // every session that borrows it and before the device and pool.
    class RenderAssets {
    private:
        // after the pool it frees into
        MeshStore meshes;
        // after the device it retires into
        TextureStore textures;

    public:
        ~RenderAssets() = default;
        CROWY_DECLARE_PINNED(RenderAssets)

        RenderAssets(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& roots
        );

        void Collect();

        auto& Meshes() noexcept { return meshes; }
        auto& Textures() noexcept { return textures; }
    };
}
