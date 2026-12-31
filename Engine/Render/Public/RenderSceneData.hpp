#pragma once

#include <cstddef>
#include <type_traits>

#include "LinearAlgebra.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"

namespace Crowy
{
    // `view`, `b1`
    inline constexpr u32 ViewConstantBufferSlot = 0;

    // One row per draw, so baseInstance is the row index.
    struct DrawData {
        Mat4 world = unitMat();
        u32 materialIndex = 0;
        // survives culling, unlike drawID
        u32 objectID = 0;
        // the mesh's first pool row; draws pass baseVertex 0, because
        // SV_VertexID adds it on Metal but not on D3D12
        u32 vbIndex = 0;
        u32 _pad0 = 0;
    };
    static_assert(sizeof(DrawData) == 80);
    static_assert(offsetof(DrawData, materialIndex) == 64);
    static_assert(offsetof(DrawData, objectID) == 68);
    static_assert(offsetof(DrawData, vbIndex) == 72);
    static_assert(std::is_trivially_copyable_v<DrawData>);

    // Only scalars and 16-byte vectors: HLSL packs a float3 after a scalar
    // tighter than Metal does.
    struct ViewData {
        Mat4 viewProj = unitMat();
        // a DebugMode; 0 is none
        u32 debugMode = 0;
        // a ShadowFilter
        u32 shadowFilter = 0;
        u32 _pad0[2]{};
        Vec4 cameraPosition{};
        // sky faces up and ground down; equal colors are a flat ambient
        Vec4 skyAmbient{};
        Vec4 groundAmbient{};

        f32 _pad[32]{};
    };
    static_assert(sizeof(ViewData) == CbAlign);
    static_assert(offsetof(ViewData, debugMode) == 64);
    static_assert(offsetof(ViewData, shadowFilter) == 68);
    static_assert(offsetof(ViewData, cameraPosition) == 80);
    static_assert(offsetof(ViewData, skyAmbient) == 96);
    static_assert(offsetof(ViewData, groundAmbient) == 112);
    static_assert(std::is_trivially_copyable_v<ViewData>);

    // A shader wanting more declares a struct beginning with these members.
    struct ScenePush {
        // DescriptorHandle<StructuredBuffer<DrawData>>
        u64 draws = 0;
        // DescriptorHandle<StructuredBuffer<MaterialData>>
        u64 materials = 0;
        // DescriptorHandle<StructuredBuffer<Vertex>>, indexed by SV_VertexID
        u64 vertices = 0;
        // row 0 of this frame's slice in storage many frames share
        u32 drawBase = 0;
        u32 materialBase = 0;
        // DescriptorHandle<StructuredBuffer<LightData>>, whose row 0 is
        // lightBase
        u64 lights = 0;
        u32 lightBase = 0;
        u32 lightCount = 0;
        // DescriptorHandle<Texture2D<float>>; 0 for a pass that does not read
        // it
        u64 shadowMap = 0;
        // DescriptorHandle<StructuredBuffer<TextureData>>, whose row 0 is
        // textureBase; 0 with no texture
        u64 textures = 0;
        u32 textureBase = 0;
        u32 _pad = 0;
    };
    static_assert(sizeof(ScenePush) == 72);
    static_assert(offsetof(ScenePush, materials) == 8);
    static_assert(offsetof(ScenePush, vertices) == 16);
    static_assert(offsetof(ScenePush, drawBase) == 24);
    static_assert(offsetof(ScenePush, materialBase) == 28);
    static_assert(offsetof(ScenePush, lights) == 32);
    static_assert(offsetof(ScenePush, lightBase) == 40);
    static_assert(offsetof(ScenePush, lightCount) == 44);
    static_assert(offsetof(ScenePush, shadowMap) == 48);
    static_assert(offsetof(ScenePush, textures) == 56);
    static_assert(offsetof(ScenePush, textureBase) == 64);
    static_assert(sizeof(ScenePush) <= PushConstantBytes);
    static_assert(std::is_trivially_copyable_v<ScenePush>);

    // the pass's reads in order, then params
    struct FullscreenPush {
        // DescriptorHandle<Texture2D> each; 0 for a read the pass lacks
        u64 source = 0;
        u64 input0 = 0;
        u64 input1 = 0;
        u64 input2 = 0;
        Vec4 params{};
    };
    static_assert(sizeof(FullscreenPush) == 48);
    static_assert(offsetof(FullscreenPush, input0) == 8);
    static_assert(offsetof(FullscreenPush, params) == 32);
    static_assert(sizeof(FullscreenPush) <= PushConstantBytes);
    static_assert(std::is_trivially_copyable_v<FullscreenPush>);
}
