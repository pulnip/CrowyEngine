#include <array>
#include <filesystem>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "PipelineCache.hpp"

using namespace Crowy;

namespace
{
    // Built from separate literals: the key compares what strings say, not
    // where they live.
    MaterialPipelineDesc OpaqueMaterial() {
        return MaterialPipelineDesc{
            .vertexShader =
                {.path = "Engine/Shader/X.slang", .entryPoint = "vs_main"},
            .fragmentShader =
                {.path = "Engine/Shader/X.slang", .entryPoint = "fs_main"}
        };
    }

    PassPipelineDesc BasePass(std::span<const RHIPixelFormat> formats) {
        return PassPipelineDesc{
            .renderTargetFormats = formats,
            .depthFormat = RHIPixelFormat::D32_FLOAT
        };
    }
}

TEST(PipelineKey, SameMaterialAndPassCompareEqual) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    const auto lhs = Compose(OpaqueMaterial(), BasePass(formats));
    const auto rhs = Compose(OpaqueMaterial(), BasePass(formats));

    EXPECT_EQ(lhs, rhs);
    EXPECT_EQ(
        std::hash<RHIGraphicsPipelineStateDesc>{}(lhs),
        std::hash<RHIGraphicsPipelineStateDesc>{}(rhs)
    );
}

TEST(PipelineKey, PassStateSeparatesTheSameMaterial) {
    const std::array base = {RHIPixelFormat::RGBA8_UNORM};
    const std::array hdr = {RHIPixelFormat::RGBA16_FLOAT};

    EXPECT_NE(
        Compose(OpaqueMaterial(), BasePass(base)),
        Compose(OpaqueMaterial(), BasePass(hdr))
    );

    auto prepass = BasePass(base);
    prepass.depthFormat = RHIPixelFormat::D24_UNORM_S8_UINT;
    EXPECT_NE(
        Compose(OpaqueMaterial(), BasePass(base)),
        Compose(OpaqueMaterial(), prepass)
    );
}

TEST(PipelineKey, MaterialStateSeparatesPipelines) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto doubleSided = OpaqueMaterial();
    doubleSided.rasterizer.cullMode = RHICullMode::None;

    auto translucent = OpaqueMaterial();
    translucent.domain = MaterialDomain::Translucent;
    translucent.blend = RHIBlendState{};

    const auto opaque = Compose(OpaqueMaterial(), BasePass(formats));
    EXPECT_NE(opaque, Compose(doubleSided, BasePass(formats)));
    EXPECT_NE(opaque, Compose(translucent, BasePass(formats)));
}

TEST(PipelineKey, PassOverridesReplaceTheMaterialState) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto translucent = OpaqueMaterial();
    translucent.domain = MaterialDomain::Translucent;
    RHIBlendState alpha{};
    alpha.renderTargets[0] = RHIRenderTargetBlendState{
        .blendEnable = true,
        .srcBlend = RHIBlend::SrcAlpha,
        .dstBlend = RHIBlend::InvSrcAlpha
    };
    translucent.blend = alpha;

    RHIBlendState additive{};
    additive.renderTargets[0] = RHIRenderTargetBlendState{
        .blendEnable = true,
        .srcBlend = RHIBlend::One,
        .dstBlend = RHIBlend::One
    };
    auto overdraw = BasePass(formats);
    overdraw.state.depthFunc = RHIComparisonFunc::Equal;
    overdraw.state.depthWrite = false;
    overdraw.debug = MeshPassOverride{
        .fillMode = RHIFillMode::Wireframe,
        .blend = additive,
        .depthFunc = RHIComparisonFunc::Always,
        .depthWrite = false
    };

    for(const auto& material: {OpaqueMaterial(), translucent}) {
        const auto desc = Compose(material, overdraw);

        EXPECT_EQ(desc.rasterizer.fillMode, RHIFillMode::Wireframe);
        ASSERT_TRUE(desc.blend.has_value());
        EXPECT_EQ(*desc.blend, additive);
        // Metal blends whatever this says, D3D12 honours it
        EXPECT_TRUE(desc.blend->renderTargets[0].blendEnable);
        ASSERT_TRUE(desc.depthStencil.has_value());
        EXPECT_EQ(desc.depthStencil->format, RHIPixelFormat::D32_FLOAT);
        EXPECT_EQ(desc.depthStencil->depthFunc, RHIComparisonFunc::Always);
        EXPECT_FALSE(desc.depthStencil->depthWriteEnable);
        EXPECT_NE(desc, Compose(material, BasePass(formats)));
    }
}

TEST(PipelineKey, APassWithoutOverridesKeepsTheMaterialState) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto material = OpaqueMaterial();
    material.rasterizer.fillMode = RHIFillMode::Wireframe;
    material.blend = RHIBlendState{};

    auto pass = BasePass(formats);
    pass.state.depthFunc = RHIComparisonFunc::LessEqual;
    pass.state.depthWrite = false;

    const auto desc = Compose(material, pass);

    EXPECT_EQ(desc.rasterizer, material.rasterizer);
    EXPECT_EQ(desc.blend, material.blend);
    ASSERT_TRUE(desc.depthStencil.has_value());
    EXPECT_EQ(desc.depthStencil->depthFunc, RHIComparisonFunc::LessEqual);
    EXPECT_FALSE(desc.depthStencil->depthWriteEnable);
}

TEST(PipelineKey, AnAbsentFragmentStageKeysApart) {
    const auto withoutStage = Compose(OpaqueMaterial(), BasePass({}));
    auto withStage = withoutStage;
    withStage.fragmentShader = OpaqueMaterial().fragmentShader;

    ASSERT_EQ(withoutStage.renderTargetCount, 0u);
    ASSERT_FALSE(withoutStage.fragmentShader.has_value());
    EXPECT_NE(withStage, withoutStage);
}

TEST(PipelineKey, AbsentFragmentStagesCompareAndHashAlike) {
    const auto hash = std::hash<RHIGraphicsPipelineStateDesc>{};

    auto lhs = Compose(OpaqueMaterial(), BasePass({}));
    auto rhs = Compose(OpaqueMaterial(), BasePass({}));
    lhs.fragmentShader = std::nullopt;
    rhs.fragmentShader = std::nullopt;

    EXPECT_EQ(lhs, rhs);
    EXPECT_EQ(hash(lhs), hash(rhs));
}

TEST(PipelineKey, ComposeKeepsTheMaterialFragmentShader) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    const auto desc = Compose(OpaqueMaterial(), BasePass(formats));

    ASSERT_TRUE(desc.fragmentShader.has_value());
    EXPECT_EQ(*desc.fragmentShader, OpaqueMaterial().fragmentShader);
}

TEST(PipelineKey, OneMaterialKeysApartInTwoPasses) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto opaque = BasePass(formats);
    opaque.state.depthFunc = RHIComparisonFunc::Equal;
    opaque.state.depthWrite = false;

    const auto prepassDesc = Compose(OpaqueMaterial(), BasePass({}));
    const auto opaqueDesc = Compose(OpaqueMaterial(), opaque);

    EXPECT_NE(prepassDesc, opaqueDesc);
    EXPECT_EQ(prepassDesc.topology, opaqueDesc.topology);
    EXPECT_EQ(prepassDesc.vertexShader, opaqueDesc.vertexShader);
    ASSERT_TRUE(prepassDesc.depthStencil.has_value());
    EXPECT_EQ(prepassDesc.depthStencil->depthFunc, RHIComparisonFunc::Less);
    EXPECT_TRUE(prepassDesc.depthStencil->depthWriteEnable);
    ASSERT_TRUE(opaqueDesc.depthStencil.has_value());
    EXPECT_EQ(opaqueDesc.depthStencil->depthFunc, RHIComparisonFunc::Equal);
    EXPECT_FALSE(opaqueDesc.depthStencil->depthWriteEnable);
    EXPECT_TRUE(opaqueDesc.fragmentShader.has_value());
}

TEST(PipelineKey, APassWithoutTargetsHasNoFragmentStage) {
    const auto hash = std::hash<RHIGraphicsPipelineStateDesc>{};

    auto grid = OpaqueMaterial();
    grid.fragmentShader.path = "Engine/Render/Sample/Playground.slang";
    grid.blend = RHIBlendState{};

    auto prepass = BasePass({});
    const auto opaqueDesc = Compose(OpaqueMaterial(), prepass);
    const auto gridDesc = Compose(grid, prepass);
    prepass.debug.fillMode = RHIFillMode::Wireframe;
    prepass.debug.depthFunc = RHIComparisonFunc::Always;

    EXPECT_FALSE(opaqueDesc.fragmentShader.has_value());
    EXPECT_FALSE(gridDesc.blend.has_value());
    EXPECT_EQ(opaqueDesc.renderTargetCount, 0u);
    EXPECT_EQ(opaqueDesc, gridDesc);
    EXPECT_EQ(hash(opaqueDesc), hash(gridDesc));
    EXPECT_EQ(Compose(OpaqueMaterial(), prepass), opaqueDesc);
}

TEST(PipelineKey, APassFragmentShaderReplacesTheMaterials) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};
    const RHIShaderDesc normals{
        .path = "Engine/Shader/Y.slang",
        .entryPoint = "fs_normals"
    };

    auto pass = BasePass(formats);
    pass.state.fragmentShader = normals;
    const auto desc = Compose(OpaqueMaterial(), pass);

    ASSERT_TRUE(desc.fragmentShader.has_value());
    EXPECT_EQ(*desc.fragmentShader, normals);
    EXPECT_NE(desc, Compose(OpaqueMaterial(), BasePass(formats)));
}

TEST(PipelineKey, PassDepthBiasReplacesTheMaterialsBias) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto material = OpaqueMaterial();
    material.rasterizer.depthBias = 3;
    material.rasterizer.depthBiasClamp = 0.5f;
    material.rasterizer.slopeScaledDepthBias = 1.5f;
    material.rasterizer.cullMode = RHICullMode::None;

    for(auto pass: {BasePass({}), BasePass(formats)}) {
        pass.state.depthBias = PassDepthBias{.depthBias = -1};
        const auto desc = Compose(material, pass);

        EXPECT_EQ(desc.rasterizer.depthBias, -1);
        EXPECT_EQ(desc.rasterizer.depthBiasClamp, 0.0f);
        EXPECT_EQ(desc.rasterizer.slopeScaledDepthBias, 0.0f);
        EXPECT_EQ(desc.rasterizer.cullMode, RHICullMode::None);
    }
}

TEST(PipelineKey, ShadingModuleKeysByValue) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};
    const auto hash = std::hash<RHIGraphicsPipelineStateDesc>{};

    auto pbr = OpaqueMaterial();
    pbr.shadingModule = Str{"Engine/Shader/PBR.slang"};
    auto toon = OpaqueMaterial();
    toon.shadingModule = "Engine/Shader/Toon.slang";

    const auto defaultDesc = Compose(OpaqueMaterial(), BasePass(formats));
    const auto pbrDesc = Compose(pbr, BasePass(formats));
    const auto toonDesc = Compose(toon, BasePass(formats));

    EXPECT_EQ(
        defaultDesc.linkedModules,
        std::vector<std::filesystem::path>{PBRShadingModule}
    );
    EXPECT_EQ(pbrDesc, defaultDesc);
    EXPECT_EQ(hash(pbrDesc), hash(defaultDesc));
    EXPECT_NE(toonDesc, defaultDesc);
    EXPECT_EQ(
        toonDesc.linkedModules,
        std::vector<std::filesystem::path>{"Engine/Shader/Toon.slang"}
    );
}

TEST(PipelineKey, ADepthOnlyPassDropsTheModule) {
    const auto hash = std::hash<RHIGraphicsPipelineStateDesc>{};

    auto toon = OpaqueMaterial();
    toon.shadingModule = "Engine/Shader/Toon.slang";

    const auto pbrDesc = Compose(OpaqueMaterial(), BasePass({}));
    const auto toonDesc = Compose(toon, BasePass({}));

    EXPECT_TRUE(pbrDesc.linkedModules.empty());
    EXPECT_EQ(pbrDesc, toonDesc);
    EXPECT_EQ(hash(pbrDesc), hash(toonDesc));
}

TEST(PipelineKey, AMaterialWithoutAModuleLinksNothing) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};

    auto unlinked = OpaqueMaterial();
    unlinked.shadingModule.clear();
    EXPECT_TRUE(Compose(unlinked, BasePass(formats)).linkedModules.empty());

    auto normals = BasePass(formats);
    normals.state.fragmentShader = RHIShaderDesc{
        .path = "Engine/Shader/Y.slang",
        .entryPoint = "fs_normals"
    };
    normals.state.linksShading = false;
    const auto desc = Compose(OpaqueMaterial(), normals);

    EXPECT_TRUE(desc.linkedModules.empty());
    ASSERT_TRUE(desc.fragmentShader.has_value());
    EXPECT_EQ(desc.fragmentShader->entryPoint, "fs_normals");
}

TEST(PipelineKey, AMaskedMaterialRunsItsMaskEntryInADepthOnlyPass) {
    auto masked = OpaqueMaterial();
    masked.domain = MaterialDomain::Masked;
    masked.maskShader = {
        .path = "Engine/Shader/X.slang",
        .entryPoint = "fs_masked_depth"
    };
    masked.shadingModule = "Engine/Shader/Toon.slang";
    masked.blend = RHIBlendState{};

    auto prepass = BasePass({});
    const auto desc = Compose(masked, prepass);
    ASSERT_TRUE(desc.fragmentShader.has_value());
    EXPECT_EQ(*desc.fragmentShader, masked.maskShader);
    EXPECT_EQ(desc.renderTargetCount, 0u);
    EXPECT_TRUE(desc.linkedModules.empty());
    EXPECT_FALSE(desc.blend.has_value());
    EXPECT_TRUE(desc.depthStencil->depthWriteEnable);
    EXPECT_EQ(desc.depthStencil->depthFunc, RHIComparisonFunc::Less);
    EXPECT_NE(desc, Compose(OpaqueMaterial(), prepass));

    prepass.debug.fillMode = RHIFillMode::Wireframe;
    EXPECT_EQ(Compose(masked, prepass), desc);
}

TEST(PipelineKey, AnOpaqueMaterialNeverRunsItsMaskEntry) {
    const auto hash = std::hash<RHIGraphicsPipelineStateDesc>{};
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};
    auto other = OpaqueMaterial();
    other.maskShader = {
        .path = "Engine/Shader/Y.slang",
        .entryPoint = "fs_other"
    };

    for(const auto& pass: {BasePass({}), BasePass(formats)}) {
        EXPECT_EQ(Compose(other, pass), Compose(OpaqueMaterial(), pass));
        EXPECT_EQ(
            hash(Compose(other, pass)),
            hash(Compose(OpaqueMaterial(), pass))
        );
    }
}

TEST(PipelineKey, AMaskedMaterialDrawsItsOwnEntryInAColorPass) {
    const std::array formats = {RHIPixelFormat::RGBA8_UNORM};
    auto masked = OpaqueMaterial();
    masked.domain = MaterialDomain::Masked;
    masked.fragmentShader.entryPoint = "fs_masked";
    masked.maskShader = {
        .path = "Engine/Shader/X.slang",
        .entryPoint = "fs_masked_depth"
    };

    auto pass = BasePass(formats);
    pass.state.depthFunc = RHIComparisonFunc::Equal;
    pass.state.depthWrite = false;
    const auto desc = Compose(masked, pass);
    ASSERT_TRUE(desc.fragmentShader.has_value());
    EXPECT_EQ(desc.fragmentShader->entryPoint, "fs_masked");
    EXPECT_EQ(
        desc.linkedModules,
        std::vector<std::filesystem::path>{PBRShadingModule}
    );

    pass.state.fragmentShader = RHIShaderDesc{
        .path = "Engine/Shader/Y.slang",
        .entryPoint = "fs_normals"
    };
    pass.state.linksShading = false;
    EXPECT_EQ(Compose(masked, pass).fragmentShader->entryPoint, "fs_normals");
}
