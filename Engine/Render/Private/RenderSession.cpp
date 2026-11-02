#include "RenderSession.hpp"

#include <memory>
#include <utility>

namespace Crowy
{
    RenderSession::RenderSession(
        RHIDevice& device,
        GeometryPool& pool,
        const AssetRoots& roots
    )
        : ownedAssets(std::make_unique<RenderAssets>(device, pool, roots)),
          assets(*ownedAssets),
          materials(makeMaterials(roots)) {}

    RenderSession::RenderSession(RenderAssets& shared, const AssetRoots& roots)
        : assets(shared), materials(makeMaterials(roots)) {}

    MaterialStore RenderSession::makeMaterials(const AssetRoots& roots) {
        return MaterialStore(
            [this, roots](const AssetRef& ref) {
                return loadMaterialAsset(scene, assets.Textures(), roots, ref);
            },
            [this](MaterialAsset asset) {
                releaseMaterialAsset(scene, std::move(asset));
            }
        );
    }

    void RenderSession::Collect() {
        assets.Meshes().Collect();
        materials.Collect();
        assets.Textures().Collect();
    }
}
