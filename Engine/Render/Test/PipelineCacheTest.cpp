#include <array>
#include <filesystem>
#include <stdexcept>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "FakeDevice.hpp"
#include "PipelineCache.hpp"

using namespace Crowy;

namespace
{
    constexpr std::array Formats = {RHIPixelFormat::RGBA8_UNORM};

    MaterialPipelineDesc OpaqueMaterial() {
        return MaterialPipelineDesc{
            .vertexShader =
                {.path = "Engine/Shader/X.slang", .entryPoint = "vs_main"},
            .fragmentShader =
                {.path = "Engine/Shader/X.slang", .entryPoint = "fs_main"}
        };
    }

    std::array<MaterialPipelineDesc, 3> ThreeMaterials() {
        auto doubleSided = OpaqueMaterial();
        doubleSided.rasterizer.cullMode = RHICullMode::None;

        auto translucent = OpaqueMaterial();
        translucent.domain = MaterialDomain::Translucent;
        translucent.blend = RHIBlendState{};

        return {OpaqueMaterial(), doubleSided, translucent};
    }

    PassPipelineDesc BasePass() {
        return PassPipelineDesc{
            .renderTargetFormats = Formats,
            .depthFormat = RHIPixelFormat::D32_FLOAT
        };
    }

    std::vector<RHIGraphicsPipelineState*> ResolveAll(PipelineCache& cache) {
        std::vector<RHIGraphicsPipelineState*> states;
        for(const auto& material: ThreeMaterials())
            states.push_back(&cache.Resolve(material, BasePass()));

        return states;
    }
}

TEST(PipelineCache, RebuildRecreatesEveryKeyAndRetiresTheOld) {
    FakeDevice device;
    PipelineCache cache(device);
    const auto before = ResolveAll(cache);

    const auto rebuild = cache.Rebuild();
    const auto after = ResolveAll(cache);

    EXPECT_EQ(rebuild.pipelines, 3u);
    EXPECT_EQ(cache.Count(), 3u);
    EXPECT_EQ(device.creates, 6u);
    for(usize i = 0; i < after.size(); ++i)
        EXPECT_NE(after[i], before[i]);
    EXPECT_EQ(device.destroyed, 0u);
    EXPECT_EQ(device.deferred.size(), 3u);

    device.RunDeferred();
    EXPECT_EQ(device.destroyed, 3u);
}

TEST(PipelineCache, RebuildKeepsTheOldStatesWhenOneFails) {
    FakeDevice device;
    PipelineCache cache(device);
    const auto before = ResolveAll(cache);
    device.failAt = device.creates + 2;

    EXPECT_THAT(
        [&] { cache.Rebuild(); },
        testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr(
            "Engine/Shader/X.slang (vs_main, fs_main) + "
            "Engine/Shader/PBR.slang: "
            "fake compile error"
        ))
    );
    const auto after = ResolveAll(cache);

    EXPECT_EQ(cache.Count(), 3u);
    EXPECT_EQ(after, before);
    EXPECT_TRUE(device.deferred.empty());
    EXPECT_EQ(device.destroyed, 1u);
}

TEST(PipelineCache, RebuildOfAnEmptyCacheCreatesNothing) {
    FakeDevice device;
    PipelineCache cache(device);

    const auto rebuild = cache.Rebuild();

    EXPECT_EQ(rebuild.pipelines, 0u);
    EXPECT_EQ(device.creates, 0u);
    EXPECT_TRUE(device.deferred.empty());
}

TEST(PipelineCache, AnOverriddenPassResolvesItsOwnVariants) {
    FakeDevice device;
    PipelineCache cache(device);
    const auto plain = ResolveAll(cache);

    auto wireframe = BasePass();
    wireframe.debug.fillMode = RHIFillMode::Wireframe;
    std::vector<RHIGraphicsPipelineState*> variants;
    for(const auto& material: ThreeMaterials())
        variants.push_back(&cache.Resolve(material, wireframe));

    EXPECT_EQ(cache.Count(), 6u);
    EXPECT_EQ(device.creates, 6u);
    for(usize i = 0; i < variants.size(); ++i)
        EXPECT_NE(variants[i], plain[i]);
    EXPECT_EQ(ResolveAll(cache), plain);
    EXPECT_EQ(device.creates, 6u);
}

TEST(PipelineCache, ADepthOnlyPassSharesKeysAcrossFragmentShaders) {
    FakeDevice device;
    PipelineCache cache(device);

    auto grid = OpaqueMaterial();
    grid.fragmentShader.path = "Engine/Render/Sample/Playground.slang";
    auto doubleSided = OpaqueMaterial();
    doubleSided.rasterizer.cullMode = RHICullMode::None;

    const PassPipelineDesc prepass{.depthFormat = RHIPixelFormat::D32_FLOAT};
    auto& gridState = cache.Resolve(grid, prepass);
    auto& opaqueState = cache.Resolve(OpaqueMaterial(), prepass);
    cache.Resolve(doubleSided, prepass);

    EXPECT_EQ(cache.Count(), 2u);
    EXPECT_EQ(device.creates, 2u);
    EXPECT_EQ(&gridState, &opaqueState);
}

TEST(PipelineCache, MaskedMaterialsShareOneDepthPipeline) {
    FakeDevice device;
    PipelineCache cache(device);

    auto masked = OpaqueMaterial();
    masked.domain = MaterialDomain::Masked;
    masked.fragmentShader.entryPoint = "fs_masked";
    masked.maskShader = {
        .path = "Engine/Shader/X.slang",
        .entryPoint = "fs_masked_depth"
    };
    auto toon = masked;
    toon.fragmentShader.entryPoint = "fs_masked_toon";
    toon.shadingModule = "Engine/Shader/Toon.slang";
    auto doubleSided = masked;
    doubleSided.rasterizer.cullMode = RHICullMode::None;

    const PassPipelineDesc prepass{.depthFormat = RHIPixelFormat::D32_FLOAT};
    auto& first = cache.Resolve(masked, prepass);
    auto& second = cache.Resolve(toon, prepass);
    cache.Resolve(OpaqueMaterial(), prepass);
    EXPECT_EQ(&first, &second);
    EXPECT_EQ(device.creates, 2u);
    ASSERT_TRUE(device.pipelineCreates.front().fragmentShader.has_value());
    EXPECT_EQ(
        device.pipelineCreates.front().fragmentShader->entryPoint,
        "fs_masked_depth"
    );

    cache.Resolve(doubleSided, prepass);
    EXPECT_EQ(device.creates, 3u);
}

TEST(PipelineCache, ARawDescIsKeyedAndRebuiltLikeAComposedOne) {
    FakeDevice device;
    PipelineCache cache(device);
    auto& composed = cache.Resolve(OpaqueMaterial(), BasePass());

    EXPECT_EQ(&cache.Resolve(Compose(OpaqueMaterial(), BasePass())), &composed);

    auto raw = Compose(OpaqueMaterial(), BasePass());
    raw.depthStencil = std::nullopt;
    raw.rasterizer.cullMode = RHICullMode::None;
    auto& fullscreen = cache.Resolve(raw);
    EXPECT_EQ(&cache.Resolve(raw), &fullscreen);
    EXPECT_EQ(cache.Count(), 2u);
    EXPECT_EQ(device.creates, 2u);

    const auto rebuild = cache.Rebuild();

    EXPECT_EQ(rebuild.pipelines, 2u);
    EXPECT_EQ(device.creates, 4u);
    EXPECT_EQ(device.deferred.size(), 2u);
    EXPECT_NE(&cache.Resolve(raw), &fullscreen);
    EXPECT_EQ(device.creates, 4u);
}

TEST(PipelineCache, RebuildNamesTheLinkedModule) {
    FakeDevice device;
    PipelineCache cache(device);
    auto toon = OpaqueMaterial();
    toon.shadingModule = "Engine/Shader/Toon.slang";
    cache.Resolve(toon, BasePass());
    device.failAt = device.creates + 1;

    EXPECT_THAT(
        [&] { cache.Rebuild(); },
        testing::ThrowsMessage<std::runtime_error>(testing::HasSubstr(
            "Engine/Shader/X.slang (vs_main, fs_main) + "
            "Engine/Shader/Toon.slang: fake compile error"
        ))
    );
}

TEST(PipelineCache, ModelsShareTheDepthOnlyPipeline) {
    FakeDevice device;
    PipelineCache cache(device);
    auto toon = OpaqueMaterial();
    toon.shadingModule = "Engine/Shader/Toon.slang";

    const PassPipelineDesc prepass{.depthFormat = RHIPixelFormat::D32_FLOAT};
    auto& pbrDepth = cache.Resolve(OpaqueMaterial(), prepass);
    auto& toonDepth = cache.Resolve(toon, prepass);

    EXPECT_EQ(&pbrDepth, &toonDepth);
    EXPECT_EQ(device.creates, 1u);
    EXPECT_TRUE(device.pipelineCreates.back().linkedModules.empty());

    auto& pbrColour = cache.Resolve(OpaqueMaterial(), BasePass());
    auto& toonColour = cache.Resolve(toon, BasePass());

    EXPECT_NE(&pbrColour, &toonColour);
    EXPECT_EQ(device.creates, 3u);
    EXPECT_EQ(
        device.pipelineCreates.back().linkedModules,
        std::vector<std::filesystem::path>{"Engine/Shader/Toon.slang"}
    );
}
