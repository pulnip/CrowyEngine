#pragma once

#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "DrawList.hpp"
#include "Function.hpp"
#include "PipelineCache.hpp"
#include "Primitives.hpp"
#include "RHICommandList.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "RenderSceneData.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    class RenderScene;
    class SceneRenderer;
    struct PassDesc;
    struct FixedSize;
    struct FrameExtentDesc;
    struct FrameTargetDesc;

    enum class FrameTargetID : u32 {};
    enum class FrameExtentID : u32 {};
    using FrameTargetSize = std::variant<FrameExtentID, FixedSize>;
    using FrameExtentDescs = std::vector<FrameExtentDesc>;
    using FrameTargetDescs = std::vector<FrameTargetDesc>;
    using PassDescs = std::vector<PassDesc>;

    // the swapchain image Record is handed each frame
    inline constexpr FrameTargetID BackBufferTarget{0};
    inline constexpr FrameExtentID BackBufferExtent{0};

    struct FixedSize {
        u32 width = 0;
        u32 height = 0;

        friend bool operator==(const FixedSize&, const FixedSize&) = default;
    };

    // extents[i] is ID i + 1
    struct FrameExtentDesc {
        Str name;
    };

    // targets[i] is ID i + 1; usage bits come from the uses
    struct FrameTargetDesc {
        Str name;
        RHIPixelFormat format = RHIPixelFormat::Unknown;
        FrameTargetSize size = BackBufferExtent;
        Color clearColor = Colors::Black;
        f32 clearDepth = 1.0f;
    };

    struct ColorTargetUse {
        FrameTargetID target = BackBufferTarget;
        RHILoadAction load = RHILoadAction::Clear;
        RHIStoreAction store = RHIStoreAction::Store;
    };

    struct DepthTargetUse {
        FrameTargetID target = BackBufferTarget;
        RHILoadAction load = RHILoadAction::Clear;
        RHIStoreAction store = RHIStoreAction::Store;
    };

    struct MeshPassDesc {
        u32 view = 0;
        DrawFilter filter;
        DrawOrder order = DrawOrder::PipelineThenNearFirst;
        MeshPassState state;
        // a reserve; the scratch grows
        u32 drawCapacity = 256;
    };

    struct FullscreenPassDesc {
        RHIShaderDesc fragmentShader;
        // Load and blend onto a target the pass does not read
        std::optional<RHIBlendState> blend;
        Vec4 params{};
    };

    // FrameInputs::hooks binds a record to the name, called after the pass
    // opens and binds view 0
    struct HookPassDesc {
        Str hook;
    };

    // no draws of its own: the UI samples its reads by OverlayReadableID
    struct OverlayPassDesc {};

    struct PassDesc {
        Str name;
        // empty: depth-only
        std::vector<ColorTargetUse> colors;
        std::optional<DepthTargetUse> depth;
        // sampled in the fragment stage
        std::vector<FrameTargetID> reads;
        std::variant<
            MeshPassDesc,
            FullscreenPassDesc,
            HookPassDesc,
            OverlayPassDesc>
            kind;
    };

    struct FrameGraphDesc {
        FrameTargetDescs targets;
        PassDescs passes;
        // the target whose clear a debug view edits
        FrameTargetID sceneColor = BackBufferTarget;
        // a fixed-size square depth target; the back buffer for none
        FrameTargetID shadowMap = BackBufferTarget;
        FrameExtentDescs extents;

        // any target but the back buffer, which has no desc
        auto& Target(this auto& self, FrameTargetID id) {
            return self.targets[std::to_underlying(id) - 1];
        }
    };

    struct OverlayFormats {
        RHIPixelFormat color = RHIPixelFormat::Unknown;
        RHIPixelFormat depth = RHIPixelFormat::Unknown;

        friend bool operator==(const OverlayFormats&, const OverlayFormats&) =
            default;
    };

    struct HookPassFormats {
        std::span<const RHIPixelFormat> colors;
        RHIPixelFormat depth = RHIPixelFormat::Unknown;
    };

    struct HookPassContext {
        StrView pass;
        HookPassFormats formats;
        // the readable IDs of the pass's reads, in order
        std::span<const u64> reads;
    };

    // the acquires are what the caller's own work released for the draws
    struct PassHook {
        Str name;
        std::span<const RHIBufferBarrier> bufferAcquires;
        std::span<const RHITextureBarrier> textureAcquires;
        // returns the draws it recorded
        std::move_only_function<u32(RHICommandList&, const HookPassContext&)>
            record;
    };

    struct PassStats {
        Str name;
        u32 draws = 0;
        u32 runs = 0;
        u64 triangles = 0;
        u32 barrierEdges = 0;
    };

    // written to `path` as a BMP
    struct TargetCaptureRequest {
        u64 frame = 0;
        Str target;
        Str path;
    };

    struct TargetReadback {
        TargetCaptureRequest request;
        // resolved from the name by the caller; Record fills the rest
        FrameTargetID target = BackBufferTarget;
        // the frame whose submission carries the copy
        u64 recorded = 0;
        RHIBufferRAII buffer;
        RHIPixelFormat format = RHIPixelFormat::Unknown;
        u32 width = 0;
        u32 height = 0;
        u32 rowPitch = 0;
    };

    struct FrameInputs {
        RHITexture* backBuffer = nullptr;
        Color sceneClear = Colors::Black;
        RHIIndexBufferView indices{};
        // ScenePush::vertices
        u64 vertices = 0;
        std::span<const RHIBufferBarrier> geometryAcquires;
        // unset, the walker pushes the ScenePush as it is
        std::move_only_function<void(RHICommandList&, const ScenePush&)>
            bindMeshPass;
        std::span<const RHITextureBarrier> overlayAcquires;
        // inside the overlay pass, after its draws
        std::move_only_function<void(RHICommandList&)> recordOverlay;
        std::span<PassHook> hooks;
        // the frame Record runs in, as Submit numbers it
        u64 frame = 0;
        std::span<TargetReadback> captures;
    };

    class FrameGraph {
    private:
        // the texture resolves at Record: the back buffer changes every frame,
        // a target on Resize
        struct CompiledBarrier {
            FrameTargetID target = BackBufferTarget;
            RHIResourceUsage before = RHIResourceUsage::Undefined;
            RHIResourceUsage after = RHIResourceUsage::Undefined;
            bool crossSubmission = false;
        };

        using CompiledBarriers = std::vector<CompiledBarrier>;
        using PixelFormats = std::vector<RHIPixelFormat>;

        struct CompiledPass {
            PixelFormats colorFormats;
            RHIPixelFormat depthFormat = RHIPixelFormat::Unknown;
            CompiledBarriers acquires;
            CompiledBarriers releases;
            RAII<DrawList> drawList;
            std::optional<RHIGraphicsPipelineStateDesc> fullscreenDesc;
            RHIGraphicsPipelineState* fullscreenPipeline = nullptr;
        };

        struct LastUse {
            usize pass = 0;
            RHIResourceUsage usage = RHIResourceUsage::Undefined;
        };

        using CompiledPasses = std::vector<CompiledPass>;
        using ExtentSizes = std::vector<Size2D>;
        using LastUses = std::vector<LastUse>;
        using PassStatsList = std::vector<PassStats>;
        using TargetTextures = std::vector<RHITextureRAII>;
        using TargetUsages = std::vector<RHITextureUsage>;
        using TextureBarriers = std::vector<RHITextureBarrier>;
        using ColorAttachments = std::vector<RHIColorAttachment>;
        using HookBindings = std::vector<PassHook*>;
        using ReadIDs = std::vector<u64>;

    private:
        RHIDevice& device;
        FrameGraphDesc desc;
        RHIPixelFormat backBufferFormat = RHIPixelFormat::Unknown;
        ExtentSizes extentSizes;

        // null for the back buffer and an unused target
        TargetTextures textures;
        TargetUsages usages;
        LastUses lastUses;
        CompiledPasses passes;
        PassStatsList stats;
        usize overlayPass = 0;
        u32 viewCount = 1;

        TextureBarriers acquireScratch;
        TextureBarriers releaseScratch;
        ColorAttachments colorScratch;
        HookBindings hookBindings;
        ReadIDs readScratch;

    public:
        ~FrameGraph();
        CROWY_DECLARE_PINNED(FrameGraph)

        FrameGraph(
            RHIDevice& device,
            FrameGraphDesc desc,
            RHIPixelFormat backBufferFormat,
            u32 width,
            u32 height
        );

        void Resize(u32 width, u32 height);
        void ResizeExtent(FrameExtentID extent, u32 width, u32 height);
        void Prepare(
            SceneRenderer& renderer,
            const RenderScene& scene,
            const MeshPassOverride& debug
        );
        void Record(
            RHICommandList& cmdList,
            const SceneRenderer& renderer,
            FrameInputs& inputs
        );

        OverlayFormats Overlay() const noexcept;
        // empty when no pass names `hook`, as in a data view's list
        std::optional<HookPassFormats> FindHook(StrView hook) const noexcept;
        std::span<const PassStats> Stats() const noexcept { return stats; }
        // the ViewData rows the mesh passes name
        u32 ViewCount() const noexcept { return viewCount; }
        // 0 without one
        u32 ShadowMapSize() const noexcept;
        // empty when no pass uses it
        std::optional<FrameTargetID> FindTarget(StrView name) const noexcept;
        std::span<const FrameTargetDesc> Targets() const noexcept {
            return desc.targets;
        }
        std::optional<FrameExtentID> FindExtent(StrView name) const noexcept;
        Size2D TargetSize(FrameTargetID id) const noexcept;
        FrameTargetID SceneColor() const noexcept { return desc.sceneColor; }
        // changes when the target's extent resizes
        u64 OverlayReadableID(FrameTargetID id) const;

    private:
        // every target when `only` is empty, else those that follow it
        void createTargets(std::optional<FrameExtentID> only);
        RHITexture& texture(FrameTargetID id, const FrameInputs& inputs) const;
        RHITextureBarrier resolveBarrier(
            const CompiledBarrier& half,
            const FrameInputs& inputs
        ) const;
        bool capturedAfter(
            usize pass,
            FrameTargetID id,
            const FrameInputs& inputs
        ) const noexcept;
        void recordCaptures(RHICommandList& cmdList, FrameInputs& inputs);
        void bindHooks(FrameInputs& inputs);
    };
}
