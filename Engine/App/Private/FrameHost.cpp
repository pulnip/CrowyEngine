#include "FrameHost.hpp"

#include <cstdlib>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "Assert.hpp"
#include "ClassRegistry.hpp"
#include "JsonLoader.hpp"
#include "Log.hpp"
#include "ProjectFile.hpp"
#include "ProjectRoot.hpp"
#include "RHICommandList.hpp"
#include "RHIDevice.hpp"
#include "RHISwapchain.hpp"
#include "StringUtil.hpp"

namespace Crowy
{
    namespace
    {
        MeshPassOverride meshPassOverride(const RenderDebug& debug) {
            MeshPassOverride overrides;
            if(debug.wireframe)
                overrides.fillMode = RHIFillMode::Wireframe;
            if(debug.mode == DebugMode::Overdraw) {
                // spelled out: Metal blends without blendEnable, D3D12 does not
                RHIBlendState additive{};
                additive.renderTargets[0] = RHIRenderTargetBlendState{
                    .blendEnable = true,
                    .srcBlend = RHIBlend::One,
                    .dstBlend = RHIBlend::One,
                    .blendOp = RHIBlendOp::Add
                };
                overrides.blend = additive;
                overrides.depthFunc = RHIComparisonFunc::Always;
                overrides.depthWrite = false;
            }

            return overrides;
        }

        // Overdraw tests Always, and Equal cannot test lines against the line
        // depths a wireframe prepass stores
        bool wantsDepthPrepass(
            const RenderDebug& debug,
            const MeshPassOverride& overrides
        ) {
            return debug.depthPrepass && !overrides.fillMode &&
                   !overrides.depthFunc && !overrides.depthWrite;
        }

        bool showsData(DebugMode mode) {
            using enum DebugMode;

            switch(mode) {
            case Lit:
            case Unshaded:
                return false;
            case Normals:
            case Depth:
            case Overdraw:
            case Shadow:
                return true;
            }

            return false;
        }

        StandardFrameConfig standardConfig(
            const FrameHost::Config& config,
            const RenderDebug& debug,
            RHIPixelFormat backBufferFormat
        ) {
            StandardFrameConfig standard{
                .depthFormat = config.depthFormat,
                .sceneColorFormat = config.sceneColorFormat,
                .clearColor = config.clearColor,
                .drawCapacity = config.drawCapacity,
                .depthPrepass =
                    wantsDepthPrepass(debug, meshPassOverride(debug)),
                .shadowMapSize = config.shadowMapSize,
                .post = config.post,
                .sceneView = debug.sceneView && config.showsSceneView,
                .sceneViewFormat = backBufferFormat
            };
            if(showsData(debug.mode)) {
                standard.clearColor = Colors::Black;
                standard.post = {presentPass()};
            }

            return standard;
        }
    }

    FrameHost::~FrameHost() = default;

    FrameHost::FrameHost(const Config& config, CameraRAII camera)
        : config(config), camera(std::move(camera)) {}

    FrameGraphRAII FrameHost::buildPipeline() {
        return std::make_unique<FrameGraph>(
            *device,
            describePipeline(pipelineConfig),
            swapchain->GetFormat(),
            swapchain->GetWidth(),
            swapchain->GetHeight()
        );
    }

    void FrameHost::init(RHIDevice& device, RHISwapchain& swapchain) {
        this->device = &device;
        this->swapchain = &swapchain;

        aspect = static_cast<f32>(swapchain.GetWidth()) / swapchain.GetHeight();

        geometryPool = std::make_unique<GeometryPool>(
            device,
            config.vertexPoolCapacity,
            config.indexPoolCapacity
        );
        const AssetRoots roots{
            .engine = projectRoot() / "Engine",
            .content = resolveContentPath("")
        };
        session = &openSession(device, *geometryPool, roots);
        pipelineConfig = standardConfig(config, debug, swapchain.GetFormat());
        pipeline = buildPipeline();
        captures = std::make_unique<FrameCaptures>(
            device,
            swapchain,
            pipeline,
            [this] { return FrameNumber(); }
        );
        framePort = std::make_unique<FramePort>(*captures, [this] {
            return QuitRefusal();
        });
        renderer = std::make_unique<SceneRenderer>(
            device,
            SceneRendererDesc{
                .materialCapacity = config.materialCapacity,
                .viewCount = pipeline->ViewCount()
            }
        );

        frameInputs.bindMeshPass =
            [this](RHICommandList& cmdList, const ScenePush& push) {
                bindPass(cmdList, push);
            };
        frameInputs.recordOverlay = [this](RHICommandList& cmdList) {
            recordUI(cmdList);
        };

        initUI(device, pipeline->Overlay());

        applyDebugFromEnvironment();
#if CROWY_DEBUG_BUILD
        openCommandPort();
#endif

        if(Runtime().hold)
            framePort->Hold();
        framePort->CheckPortInput();

        buildGeometry(*geometryPool);
        geometryPool->LogAllocationStats();

        // after the geometry, because a snapshot carries the allocation
        extractScene(session->Scene());
    }

    // a JSON object applied to `debug` through its reflection
    void FrameHost::applyDebugFromEnvironment() {
        const char* env = std::getenv("CROWY_DEBUG");
        if(env == nullptr || *env == '\0')
            return;

        if(const auto errors = applyProperties(&debug, parseJsonString(env));
           !errors.empty()) {
            throw std::runtime_error(
                std::format("CROWY_DEBUG: {};", join(errors, "; "))
            );
        }
        if(debug.sceneView && !config.showsSceneView) {
            throw std::runtime_error(
                "CROWY_DEBUG: sceneView needs a sample that draws the scene "
                "view;"
            );
        }

        DOM::Value applied;
        serializeProperties(&debug, applied);
        LOG_INFO("RenderApp", "CROWY_DEBUG: debug is {}", emitJson(applied));
    }

    void FrameHost::refuseSceneView() {
        if(!debug.sceneView || config.showsSceneView)
            return;

        debug.sceneView = false;
        LOG_WARN(
            "RenderApp",
            "debug.sceneView needs a sample that draws the scene view; it "
            "stays off"
        );
    }

    void FrameHost::openCommandPort() {
        framePort->Open();
        auto* port = framePort->Port();
        if(port == nullptr)
            return;

        port->Expose("debug", &debug, *getDesc<RenderDebug>(), [this] {
            refuseSceneView();
        });
        if(port->Port() == 0)
            return;

        framePort->RegisterVerbs();
        captures->RegisterVerbs(*port);
        stats.RegisterVerbs(*port, [this] { return FrameNumber(); });
        port->RegisterVerb(
            "reload_shaders",
            {},
            [this](const DOM::Value&, Reply reply) {
                const auto rebuild = renderer->ReloadPipelines();
                const auto programs = reloadShaders();

                DOM::Table result;
                result.emplace(
                    "pipelines",
                    DOM::Value(static_cast<i64>(rebuild.pipelines))
                );
                result.emplace(
                    "programs",
                    DOM::Value(static_cast<i64>(programs))
                );
                result.emplace("ms", DOM::Value(rebuild.milliseconds));
                reply.Ok(std::move(result));
            }
        );
    }

    void FrameHost::newFrame() {
        if(framePort->Port() == nullptr)
            return;

        captures->Collect();
        framePort->Drain();
    }

    void FrameHost::processInput(const InputProvider& input) {
        relativeMouse = false;
        camera->PollInput(input);
        pollInput(input);
    }

    void FrameHost::update(f64 deltaTime, f64) {
        camera->Update(deltaTime);
        updateScene(deltaTime);
        session->Collect();
    }

    void FrameHost::reportCullStatsOnce() {
        if(reportedCullStats)
            return;

        reportedCullStats = true;
        LOG_INFO(
            "RenderApp",
            "first frame: {} of {} primitives survived culling, "
            "{} draws in {} runs over {} pipelines",
            stats.Recorded().visiblePrimitives,
            session->Scene().Primitives().Count(),
            stats.Recorded().draws,
            stats.Recorded().runs,
            renderer->PipelineCount()
        );
    }

    void FrameHost::DrawSession(RenderSession& next) noexcept {
        CROWY_ASSERT(!recording, "the drawn session changed inside a frame");
        session = &next;
    }

    void FrameHost::record(
        RHICommandList& cmdList,
        const RHIColorAttachment& backBuffer
    ) {
        recording = true;
        // PrepareUI below may write the original, and the pipelines and the
        // clear must agree
        const auto frameDebug = debug;
        const auto overrides = meshPassOverride(frameDebug);
        auto& scene = session->Scene();

        auto wanted =
            standardConfig(config, frameDebug, swapchain->GetFormat());
        if(const auto& sky = scene.Environment().sky;
           sky && !showsData(frameDebug.mode)) {
            wanted.clearColor = toVec4(*sky, 1.0f);
        }
        const auto sceneClear = wanted.clearColor;
        wanted.clearColor = pipelineConfig.clearColor;
        if(wanted != pipelineConfig) {
            wanted.clearColor = sceneClear;
            pipelineConfig = std::move(wanted);
            auto rebuilt = buildPipeline();
            CROWY_ASSERT(
                rebuilt->Overlay() == pipeline->Overlay(),
                "the UI's formats are frozen at initUI"
            );
            CROWY_ASSERT(
                rebuilt->ViewCount() == renderer->ViewCount(),
                "the renderer's view rows are sized at Init"
            );
            pipeline = std::move(rebuilt);
        }

        if(const auto extent = pipeline->FindExtent(SceneViewName);
           extent && sceneViewSize.x != 0) {
            pipeline->ResizeExtent(*extent, sceneViewSize.x, sceneViewSize.y);
        }
        const auto sceneSize = pipeline->TargetSize(pipeline->SceneColor());
        aspect = static_cast<f32>(sceneSize.x) / sceneSize.y;

        auto& view = renderer->View(ViewMain);
        view.viewProj = camera->ViewProj(aspect);
        view.debugMode = static_cast<u32>(frameDebug.mode);
        view.shadowFilter = static_cast<u32>(frameDebug.shadowFilter);
        view.cameraPosition = toVec4(camera->Position(), 1.0f);

        updateFrameData();

        renderer->BeginFrame(scene, pipeline->ShadowMapSize());
        pipeline->Prepare(*renderer, scene, overrides);
        renderer->Upload();

        stats.Begin(renderer->Visible(ViewMain).primitiveCount);

        frameInputs.backBuffer = backBuffer.texture;
        frameInputs.sceneClear = sceneClear;
        frameInputs.indices =
            RHIIndexBufferView{.buffer = &geometryPool->GetIndexBuffer()};
        frameInputs.vertices = geometryPool->GetVertexBufferID();
        frameInputs.geometryAcquires = geometryPool->RecordUploads(cmdList);
        frameInputs.overlayAcquires = prepareUI(cmdList);
        frameHooks = recordSimulation(cmdList);
        frameInputs.hooks = frameHooks;
        frameInputs.frame = FrameNumber();
        frameInputs.captures = captures->TakeDue();

        pipeline->Record(cmdList, *renderer, frameInputs);

        captures->HandOff();
        frameInputs.captures = {};
        frameInputs.hooks = {};
        frameHooks.clear();

        stats.AddPasses(pipeline->Stats());
        reportCullStatsOnce();
        recording = false;
    }

    void FrameHost::endFrame(const FrameReport& report) {
        CROWY_ASSERT(
            report.frame == FrameNumber(),
            "the profiler and the app count different frames"
        );

        stats.End(
            FrameNumber(),
            report,
            session->Scene().Primitives().Count(),
            renderer->PipelineCount()
        );
    }

    void FrameHost::resize(u32 width, u32 height) {
        pipeline->Resize(width, height);
    }

    void FrameHost::SetSceneViewSize(u32 width, u32 height) noexcept {
        if(width == 0 || height == 0)
            return;

        sceneViewSize = Size2D{width, height};
    }

    u64 FrameHost::SceneViewID() const {
        const auto id = pipeline->FindTarget(SceneViewName);

        return id ? pipeline->OverlayReadableID(*id) : 0;
    }

    // clang-format off
    CROWY_STRUCT(RenderDebug)
        .AddProperty("mode", &RenderDebug::mode)
        .AddProperty("wireframe", &RenderDebug::wireframe)
        .AddProperty("depthPrepass", &RenderDebug::depthPrepass)
        .AddProperty("shadowFilter", &RenderDebug::shadowFilter)
        .AddProperty("showStats", &RenderDebug::showStats)
        .AddProperty("showPanel", &RenderDebug::showPanel)
        .AddProperty("sceneView", &RenderDebug::sceneView)
    CROWY_STRUCT_END(RenderDebug)
    // clang-format on
}
