#pragma once

#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "AssetRoots.hpp"
#include "Camera.hpp"
#include "CommandPort.hpp"
#include "DebugMode.hpp"
#include "EnumUtil.hpp"
#include "FrameCaptures.hpp"
#include "FrameClock.hpp"
#include "FrameGraph.hpp"
#include "FramePort.hpp"
#include "FrameProfiler.hpp"
#include "FrameStatsLog.hpp"
#include "GeometryPool.hpp"
#include "InputProvider.hpp"
#include "MainLoop.hpp"
#include "OS.hpp"
#include "Primitives.hpp"
#include "RHIDefinitions.hpp"
#include "RHIFWD.hpp"
#include "RenderScene.hpp"
#include "RenderSession.hpp"
#include "RuntimeConfig.hpp"
#include "SceneRenderer.hpp"
#include "Semantics.hpp"
#include "StandardFrame.hpp"

namespace Crowy
{
    using FrameGraphRAII = RAII<FrameGraph>;
    using GeometryPoolRAII = RAII<GeometryPool>;
    using SceneRendererRAII = RAII<SceneRenderer>;
    using FrameCapturesRAII = RAII<FrameCaptures>;
    using FramePortRAII = RAII<FramePort>;

    struct RenderDebug {
        DebugMode mode = DebugMode::Lit;
        bool wireframe = false;
        bool depthPrepass = true;
        // Hard is what every golden is recorded with
        ShadowFilter shadowFilter = ShadowFilter::Hard;
        bool showStats = false;
        bool showPanel = false;
        // sized by SetSceneViewSize; needs Config::showsSceneView
        bool sceneView = false;

        friend bool operator==(const RenderDebug&, const RenderDebug&) =
            default;
    };

    class FrameHost: public MainLoop {
    public:
        struct Config {
            RHIPixelFormat depthFormat = RHIPixelFormat::D32_FLOAT;
            // RGBA8_UNORM for a scene already in display values
            RHIPixelFormat sceneColorFormat = RHIPixelFormat::RGBA16_FLOAT;
            // the lit views' only; the data views clear black
            Color clearColor = Colors::Black;
            // the lit views' only
            std::vector<PostPassDesc> post{tonemapPass()};

            // reserved, not a limit
            u32 drawCapacity = 4096;
            u32 materialCapacity = 256;
            // 0 for no lights: no Shadow pass
            u32 shadowMapSize = 2048;

            // element counts, as GeometryPool takes them
            u32 vertexPoolCapacity = 1024;
            u32 indexPoolCapacity = 4096;

            // the UI draws SceneViewID()
            bool showsSceneView = false;
        };

        static constexpr u32 ViewMain = 0;

    private:
        Config config;

        RHIDevice* device = nullptr;
        RHISwapchain* swapchain = nullptr;
        f32 aspect = 1.0f;
        // 0 keeps the back buffer's size
        Size2D sceneViewSize;

        GeometryPoolRAII geometryPool;
        // drawn from init on; must die before the pool
        RenderSession* session = nullptr;
        SceneRendererRAII renderer;
        StandardFrameConfig pipelineConfig;
        FrameGraphRAII pipeline;
        FrameInputs frameInputs;
        CameraRAII camera;
        // before the port, which points at it
        RenderDebug debug;

        FrameStatsLog stats;
        FrameCapturesRAII captures;
        // last, so its verbs go first
        FramePortRAII framePort;
        // alive until the walker has recorded
        std::vector<PassHook> frameHooks;

        bool relativeMouse = false;
        bool reportedCullStats = false;
        bool recording = false;

    public:
        ~FrameHost() override;
        CROWY_DECLARE_PINNED(FrameHost)

        FrameHost(const Config& config, CameraRAII camera);

    protected:
        const RuntimeConfig& Runtime() const { return OS::Get()->Config(); }
        // the frame being recorded, or between frames the last one that ended
        u64 FrameNumber() const { return OS::Get()->Clock().Frame(); }

        // from the next frame; a zero side is ignored
        void SetSceneViewSize(u32 width, u32 height) noexcept;
        // 0 without debug.sceneView
        u64 SceneViewID() const;
        // for this frame only
        void RequestRelativeMouse() noexcept { relativeMouse = true; }

        // the subclass owns it; never inside record
        void DrawSession(RenderSession& next) noexcept;

        auto& Device() noexcept { return *device; }
        auto& Geometry() noexcept { return *geometryPool; }
        auto& Meshes() noexcept { return session->Meshes(); }
        auto& Textures() noexcept { return session->Textures(); }
        auto& Materials() noexcept { return session->Materials(); }
        auto& Scene() noexcept { return session->Scene(); }
        auto& Renderer() noexcept { return *renderer; }
        const auto& Camera() const noexcept { return *camera; }
        auto& Camera() noexcept { return *camera; }
        RenderDebug& Debug() noexcept { return debug; }
        f32 Aspect() const noexcept { return aspect; }
        // null without one
        CommandPort* Port() noexcept {
            return framePort != nullptr ? framePort->Port() : nullptr;
        }
        // empty before frame 1 has ended
        const FrameStats& LastFrameStats() const noexcept {
            return stats.Last();
        }
        // empty when no pass of the running list names `hook`
        std::optional<HookPassFormats> FindHook(StrView hook) const noexcept {
            return pipeline->FindHook(hook);
        }

        // Override to push a struct that starts with the same members. Runs in
        // every mesh pass.
        virtual void bindPass(RHICommandList& cmdList, const ScenePush& push) {
            cmdList.SetPushGraphicsConstants(push);
        }

    private:
        void init(RHIDevice& device, RHISwapchain& swapchain) override final;
        void newFrame() override final;
        void processInput(const InputProvider& input) override final;
        void update(f64 deltaTime, f64 elapsedTime) override final;
        bool wantsRelativeMouse() override final { return relativeMouse; }
        void record(
            RHICommandList& cmdList,
            const RHIColorAttachment& backBuffer
        ) override final;
        void endFrame(const FrameReport& report) override final;
        void resize(u32 width, u32 height) override final;

        // once, before buildGeometry; the subclass owns the session
        virtual RenderSession& openSession(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& roots
        ) = 0;

        // once; the first frame records the copies the pool queues
        virtual void buildGeometry(GeometryPool& pool) = 0;

        // The only sample code that sees both the world and what the renderer
        // stores about it.
        virtual void extractScene(RenderScene& scene) = 0;

        // called again on every config change; an own desc clears scene color
        // with config.clearColor and ends with appendPostChain(config.post)
        virtual FrameGraphDesc describePipeline(
            const StandardFrameConfig& frameConfig
        ) {
            return describeStandardFrame(frameConfig);
        }

        // before any pass opens
        virtual void updateFrameData() {}

        virtual void pollInput(const InputProvider&) {}

        // a counted run and a capture's run pass a fixed 1/60
        virtual void updateScene(f64) {}

        // the formats of the pass the UI rides, which never change
        virtual void initUI(RHIDevice&, const OverlayFormats&) {}

        // runs before the first pass; the acquires ride the overlay pass
        virtual std::span<const RHITextureBarrier> prepareUI(RHICommandList&) {
            return {};
        }

        // inside the overlay pass, after its draws
        virtual void recordUI(RHICommandList&) {}

        // rebuilds the subclass's own programs; returns how many
        virtual usize reloadShaders() { return 0; }

        // before the first pass, after prepareUI; one binding per hook pass of
        // the running list
        virtual std::vector<PassHook> recordSimulation(RHICommandList&) {
            return {};
        }

        FrameGraphRAII buildPipeline();
        void openCommandPort();
        void applyDebugFromEnvironment();
        void refuseSceneView();
        void reportCullStatsOnce();
    };
}
