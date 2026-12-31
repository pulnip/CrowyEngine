#pragma once

#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "Semantics.hpp"
#include "Widget.hpp"

struct ImGuiContext;
struct ImTextureData;

namespace Crowy
{
    class UIRenderer {
    private:
        ImGuiContext* context = nullptr;

        RHIDevice& device;
        RHICapabilities capabilities;
        u32 srgbTarget = 0;

        RHIGraphicsPipelineStateRAII pso;

        RHIBufferSlice vertices;
        RHIBufferSlice indices;

        std::unordered_map<u64, RHITextureRAII> textures;

        std::vector<RHITextureBarrier> textureAcquires;

    public:
        // depthFormat must be the format the pass that draws the UI binds
        UIRenderer(
            RHIDevice&,
            RHIPixelFormat renderTargetFormat,
            RHIPixelFormat depthFormat = RHIPixelFormat::Unknown
        );
        ~UIRenderer();
        CROWY_DECLARE_PINNED(UIRenderer)

        u32 BeginDockSpace();

        void DrawPanel(CStr title, Widget&);
        // ends the ImGui frame, so call it even on a frame that draws no panel
        void Prepare(RHICommandList&);
        void Record(RHICommandList&);

        // for the BeginRenderPass that draws the UI, after Prepare
        std::span<const RHITextureBarrier> TextureAcquires() const {
            return textureAcquires;
        }

    private:
        void setupRenderState(RHICommandList&, Vec2 framebuffer);

        void createTexture(ImTextureData&);
        void updateTextures(RHICommandList&);
        void updateTexture(RHICommandList&, ImTextureData&);
        void destroyTexture(ImTextureData&);

        void uploadGeometry();
    };
}
