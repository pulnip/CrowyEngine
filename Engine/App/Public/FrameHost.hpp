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
        // off, the opaque round tests Less and writes depth itself; a view
        // that overrides fill mode or depth draws without a prepass anyway
        bool depthPrepass = true;
        // Hard is the exact 0 or 1 every golden is recorded with
        ShadowFilter shadowFilter = ShadowFilter::Hard;
        // read by a sample that hosts the stats overlay or a panel
        bool showStats = false;
        bool showPanel = false;
        // the scene drawn into a target the sample's UI shows, sized by
        // SetSceneViewSize; refused where Config::showsSceneView is off
        bool sceneView = false;

        friend bool operator==(const RenderDebug&, const RenderDebug&) =
            default;
    };

    class FrameHost: public MainLoop {
    public:
        struct Config {
            RHIPixelFormat depthFormat = RHIPixelFormat::D32_FLOAT;
            // what the color passes write; RGBA8_UNORM for a scene already
            // in display values
            RHIPixelFormat sceneColorFormat = RHIPixelFormat::RGBA16_FLOAT;
            // the lit views' scene color; the data views clear black
            Color clearColor = Colors::Black;
            // the lit views' post list; the data views copy through Present
            std::vector<PostPassDesc> post{tonemapPass()};

            // reserves: the scratch grows, and the transient ring is the limit
            u32 drawCapacity = 4096;
            u32 materialCapacity = 256;
            // the standard pipeline's shadow map; 0 for a sample with no
            // lights, which keeps one view row and no Shadow pass
            u32 shadowMapSize = 2048;

            // element counts, as GeometryPool takes them
            u32 vertexPoolCapacity = 1024;
            u32 indexPoolCapacity = 4096;

            // the UI draws SceneViewID(); without it the window would only
            // get the UI pass over black
            bool showsSceneView = false;
        };

        static constexpr u32 ViewMain = 0;

    private:
        Config config;

        RHIDevice* device = nullptr;
        RHISwapchain* swapchain = nullptr;
        // the scene's, from its color target
        f32 aspect = 1.0f;
        // the scene view's, applied at the next frame; 0 keeps the back
        // buffer's
        Size2D sceneViewSize;

        GeometryPoolRAII geometryPool;
        // the subclass's, drawn from init on and repointed between frames by
        // DrawSession; it must die before the pool
        RenderSession* session = nullptr;
        SceneRendererRAII renderer;
        // what DescribePipeline was last asked for, from config and the debug
        // view; a change rebuilds it
        StandardFrameConfig pipelineConfig;
        FrameGraphRAII pipeline;
        // bindMeshPass and recordOverlay are set once; the rest, hooks
        // included, is refilled every frame
        FrameInputs frameInputs;
        CameraRAII camera;
        // declared before the port, which points at it, so it outlives it
        RenderDebug debug;

        FrameStatsLog stats;
        FrameCapturesRAII captures;
        // its port opens in debug builds only; last, so its verbs go first
        FramePortRAII framePort;
        // recordSimulation's, alive until the walker has recorded
        std::vector<PassHook> frameHooks;

        // this frame's, asked by a look while it turns
        bool relativeMouse = false;
        bool reportedCullStats = false;
        // set for the length of record, where the session may not change
        bool recording = false;

    public:
        ~FrameHost() override;
        CROWY_DECLARE_PINNED(FrameHost)

        FrameHost(const Config& config, CameraRAII camera);

    protected:
        const RuntimeConfig& Runtime() const { return OS::Get()->Config(); }
        // the pacer's: the one being recorded, or between frames the last
        // that ended
        u64 FrameNumber() const { return OS::Get()->Clock().Frame(); }

        // the lit views' clear, as a lighting key's sky, from the next frame;
        // the pipeline stays as it is
        void SetClearColor(Color color) noexcept { config.clearColor = color; }
        // the scene view's size from the next frame on; a zero side is
        // ignored, as a collapsed window's
        void SetSceneViewSize(u32 width, u32 height) noexcept;
        // the scene view target for the UI to sample this frame; 0 without
        // debug.sceneView
        u64 SceneViewID() const;
        // the cursor hidden for this frame, as a look turning the camera
        // asks; asked again every frame it holds
        void RequestRelativeMouse() noexcept { relativeMouse = true; }
        // the back buffer of `frame` to `path` as a BMP, with the
        // capture_frame verb's checks; why not, empty once queued
        Str RequestCapture(Str path, u64 frame) {
            return captures->Request(std::move(path), frame);
        }

        // the session the next frame draws, which the subclass owns; never
        // inside record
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
        // for a sample that registers verbs of its own
        CommandPort* Port() noexcept {
            return framePort != nullptr ? framePort->Port() : nullptr;
        }
        // the newest frame that ended; empty before frame 1 has
        const FrameStats& LastFrameStats() const noexcept {
            return stats.Last();
        }
        // the formats of the running list's pass naming `hook`; empty when
        // the list has none, as a data view's
        std::optional<HookPassFormats> FindHook(StrView hook) const noexcept {
            return pipeline->FindHook(hook);
        }

        // Override to push a struct starting with the same members
        // when a shader wants more root constants. Runs in every mesh pass.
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

        // once, from init, with the pool made and before buildGeometry: the
        // session the host draws, which the subclass owns
        virtual RenderSession& openSession(
            RHIDevice& device,
            GeometryPool& pool,
            const AssetRoots& roots
        ) = 0;

        // once, from init; the pool queues the copies and the first frame
        // records them
        virtual void buildGeometry(GeometryPool& pool) = 0;

        // The only sample code allowed to see both where a thing is in the
        // world and what the renderer stores about it.
        virtual void extractScene(RenderScene& scene) = 0;

        // called again on every config change; an own desc clears scene color
        // with config.clearColor and ends with appendPostChain(config.post)
        virtual FrameGraphDesc describePipeline(
            const StandardFrameConfig& frameConfig
        ) {
            return describeStandardFrame(frameConfig);
        }

        // The sample's own per-frame buffers, written here
        // because the pass has not opened yet.
        virtual void updateFrameData() {}

        // input a sample reads beyond the camera's
        virtual void pollInput(const InputProvider&) {}

        // after the camera: the frame's time, or the fixed 1/60 step in a
        // counted run and a frame capture's run
        virtual void updateScene(f64) {}

        // the formats of the pass the UI rides, frozen for the app's life
        virtual void initUI(RHIDevice&, const OverlayFormats&) {}

        // runs before the first pass; the acquires ride the overlay pass
        virtual std::span<const RHITextureBarrier> prepareUI(RHICommandList&) {
            return {};
        }

        // runs inside the overlay pass, after its draws
        virtual void recordUI(RHICommandList&) {}

        // after the reload_shaders verb rebuilt the renderer's pipelines: the
        // sample's own programs; returns how many it rebuilt
        virtual usize reloadShaders() { return 0; }

        // runs before the first pass, after prepareUI: the sample's own
        // GPU work, and one binding per hook pass of the running list
        virtual std::vector<PassHook> recordSimulation(RHICommandList&) {
            return {};
        }

        FrameGraphRAII buildPipeline();
        void openCommandPort();
        void applyDebugFromEnvironment();
        // a port write of debug.sceneView where nothing draws the view
        void refuseSceneView();
        void reportCullStatsOnce();
    };
}
