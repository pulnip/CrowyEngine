#pragma once

#include "AssetRoots.hpp"
#include "GeometryPool.hpp"
#include "MaterialAsset.hpp"
#include "RHIFWD.hpp"
#include "RenderAssets.hpp"
#include "RenderScene.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // The scene and the material store that fills it, over a RenderAssets it
    // owns or borrows; it must die before the assets it borrows.
    class RenderSession {
    private:
        // before everything that holds a handle into it
        RAII<RenderAssets> ownedAssets;
        RenderAssets& assets;
        RenderScene scene;
        // after the scene whose material rows it removes
        MaterialStore materials;

    public:
        ~RenderSession() = default;
        CROWY_DECLARE_PINNED(RenderSession)

        RenderSession(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& roots
        );
        RenderSession(RenderAssets& shared, const AssetRoots& roots);

        // what the scene's own Sync let go leaves with this call
        void Collect();

        auto& Meshes() noexcept { return assets.Meshes(); }
        auto& Textures() noexcept { return assets.Textures(); }
        auto& Materials() noexcept { return materials; }
        auto& Scene() noexcept { return scene; }
        const auto& Scene() const noexcept { return scene; }

    private:
        MaterialStore makeMaterials(const AssetRoots& roots);
    };
}
