#pragma once

#include <expected>
#include <vector>

#include "AssetRoots.hpp"
#include "AssetStore.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "RenderTexture.hpp"

namespace Crowy
{
    struct TextureAsset;

    using TextureStore = AssetStore<TextureAsset>;
    using TextureAssetHandle = AssetHandle<TextureAsset>;

    enum class TextureColorSpace : u8 {
        Srgb,
        Linear,
    };

    // a PNG gets a full mip chain on the CPU, a KTX2 keeps the file's mips
    std::expected<TextureAsset, Str> loadTextureAsset(
        RHIDevice& device,
        const AssetRoots& roots,
        const AssetRef& ref
    );
    void releaseTextureAsset(RHIDevice& device, TextureAsset asset);

    // one mip under a nearest sampler, which would otherwise walk the chain
    RHITextureViewDesc readViewOf(
        RHIPixelFormat format,
        TextureColorSpace space,
        TextureSampler sampler
    );

    struct TextureAsset {
        RHITextureRAII texture;
    };
}
