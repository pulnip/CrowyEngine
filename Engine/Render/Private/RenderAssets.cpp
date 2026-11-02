#include "RenderAssets.hpp"

#include <utility>

namespace Crowy
{
    RenderAssets::RenderAssets(
        RHIDevice& device,
        GeometryPool& pool,
        const AssetRoots& roots
    )
        : meshes(
              [&pool, roots](const AssetRef& ref) {
                  return loadMeshAsset(pool, roots, ref);
              },
              [&pool](MeshAsset asset) {
                  releaseMeshAsset(pool, std::move(asset));
              }
          ),
          textures(
              [&device, roots](const AssetRef& ref) {
                  return loadTextureAsset(device, roots, ref);
              },
              [&device](TextureAsset asset) {
                  releaseTextureAsset(device, std::move(asset));
              }
          ) {}

    void RenderAssets::Collect() {
        meshes.Collect();
        textures.Collect();
    }
}
