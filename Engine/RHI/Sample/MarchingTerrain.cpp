#include <array>
#include <print>
#include <vector>

#include "FrameClock.hpp"
#include "Main.hpp"
#include "OS.hpp"
#include "RHIBuffer.hpp"
#include "RHICommandList.hpp"
#include "RHIDevice.hpp"
#include "Terrain.hpp"
#include "TerrainCamera.hpp"
#include "TerrainMarch.hpp"
#include "TerrainSurface.hpp"
#include "TerrainUI.hpp"
#include "UIRenderer.hpp"

namespace Crowy
{
    // The CPU never learns the triangle count: a compute pass writes the draw
    // arguments for ExecuteIndirect, and only the counter comes back, late.
    class MarchingTerrain: public MainLoop {
        // the defaults mesh ~99k triangles; this leaves room for cave sliders
        // without reserving the 1.5M the cell count would permit
        static constexpr u32 TRIANGLE_CAPACITY = 600'000;

        static constexpr Color SKY_COLOR{0.52f, 0.68f, 0.86f, 1.0f};

        RHIDevice* device = nullptr;

        RAII<TerrainSurface> surface;
        RHITextureRAII depthBuffer;
        RHIBufferSlice frameCB;

        RAII<TerrainMarcher> marcher;
        RHIBufferRAII counterReadback;

        RAII<UIRenderer> uiRenderer = nullptr;
        TerrainState state;
        RAII<TerrainPanel> panel;

        bool rebuildPending = true;
        bool counterCopyInFlight = false;
        u64 counterCopyFrame = 0;
        TerrainMarchCounter counter{};
        bool overflowReported = false;
        // what the panel asks for, and what the mesh in the buffers actually
        // is - they differ between a toggle and the rebuild that follows it
        TerrainMarchMode mode = TerrainMarchMode::Soup;
        TerrainMarchMode drawnMode = TerrainMarchMode::Soup;

        TerrainCamera camera;

        void CreateDepthBuffer(RHIDevice& device, u32 width, u32 height) {
            depthBuffer = device.CreateTexture(
                RHITextureCreateDesc{
                    .width = width,
                    .height = height,
                    .format = TERRAIN_DEPTH_FORMAT,
                    .usage = RHITextureUsage::DepthStencil,
                    .clearDepthStencil = {.depth = 1.0f}
                }
            );
        }

        // the copy rides frame counterCopyFrame's batch, so reading once that
        // frame completes costs no wait; the stats trail by a few frames
        void CollectCounter() {
            if(!counterCopyInFlight)
                return;
            if(device->GetCompletedFrame() < counterCopyFrame)
                return;

            counterReadback->Download(&counter, sizeof(counter));
            counterCopyInFlight = false;

            state.stats.triangleCount = counter.DrawableTriangles();
            state.stats.vertexCount = mode == TerrainMarchMode::Soup
                                          ? state.stats.triangleCount * 3
                                          : counter.vertexCount;

            // once per episode, not once per rebuild - dragging a slider
            // through an overflowing range re-marches every frame
            if(counter.overflowed == 0) {
                overflowReported = false;
            }
            else if(!overflowReported) {
                std::println(
                    "MarchingTerrain: triangle capacity {} exceeded "
                    "({} reserved), terrain truncated. "
                    "Raise caveThreshold or lower caveFreq.",
                    TRIANGLE_CAPACITY,
                    counter.triangleCount
                );
                overflowReported = true;
            }
        }

        u32 MeshBytes() const {
            const auto vertexBytes = state.stats.vertexCount *
                                     static_cast<u32>(sizeof(TerrainVertex));
            if(mode == TerrainMarchMode::Soup)
                return vertexBytes;

            return vertexBytes + state.stats.triangleCount * 3 *
                                     static_cast<u32>(sizeof(u32));
        }

        std::vector<Widget> MakeSampleStats() {
            return {
                Checkbox{
                    .label = "weld vertices",
                    .onChanged =
                        [this](bool v) {
                            mode = v ? TerrainMarchMode::Welded
                                     : TerrainMarchMode::Soup;
                            state.paramsDirty = true;
                        },
                    .v = mode == TerrainMarchMode::Welded
                },
                FloatField{
                    .label = "mesh (MB)",
                    .get = [this] { return MeshBytes() / (1024.0f * 1024.0f); }
                },
                FloatField{
                    // reservations, not written triangles, so this runs past
                    // 100 to show by how much the parameters overshot
                    .label = "capacity used (%)",
                    .get =
                        [this] {
                            return 100.0f * counter.triangleCount /
                                   TRIANGLE_CAPACITY;
                        }
                },
                IntField{.label = "overflowed", .get = [this] {
                             return counter.overflowed != 0 ? 1 : 0;
                         }}
            };
        }

        void init(RHIDevice& device, RHISwapchain& swapchain) override {
            this->device = &device;

            surface =
                std::make_unique<TerrainSurface>(device, swapchain.GetFormat());

            CreateDepthBuffer(
                device,
                swapchain.GetWidth(),
                swapchain.GetHeight()
            );
            camera.SetViewport(swapchain.GetWidth(), swapchain.GetHeight());

            marcher =
                std::make_unique<TerrainMarcher>(device, TRIANGLE_CAPACITY);
            counterReadback = device.CreateBuffer(
                RHIBufferCreateDesc{
                    .size = sizeof(TerrainMarchCounter),
                    .memory = RHIMemoryType::CPURead
                },
                "TerrainMarchCounterReadback"
            );

            uiRenderer = std::make_unique<UIRenderer>(
                device,
                swapchain.GetFormat(),
                TERRAIN_DEPTH_FORMAT
            );
            // re-marching is cheap enough to chase a slider with
            state.autoRebuild = true;
            panel = std::make_unique<TerrainPanel>(state, MakeSampleStats());
        }

        void processInput(const InputProvider& input) override {
            camera.PollInput(input);
        }

        void update(f64 deltaTime, f64) override {
            state.stats.frameTimeMs = deltaTime * 1000.0;

            CollectCounter();
            camera.Update(deltaTime);

            // panel callbacks run during Prepare; a press lands here next frame
            if(state.ShouldRebuild()) {
                state.ClearRebuild();
                rebuildPending = true;
            }
        }

        void record(
            RHICommandList& cmdList,
            const RHIColorAttachment& backBuffer
        ) override {
            std::vector<RHIBufferBarrier> bufferAcquires;

            if(rebuildPending) {
                // only ask for the counter when the last one has been read,
                // so the copy never overtakes the CPU still reading it
                const bool copyCounter = !counterCopyInFlight;

                // the mode is latched here so the pass, the draw and the
                // stats all speak about the same recording
                drawnMode = mode;

                const auto edges = marcher->Record(
                    cmdList,
                    state.params,
                    drawnMode,
                    {.counter = copyCounter ? RHIResourceUsage::CopySrc
                                            : RHIResourceUsage::StorageCompute}
                );

                if(copyCounter) {
                    const std::array acquires{edges.counter};
                    cmdList.BeginBlitPass({}, acquires);
                    cmdList.Copy(
                        marcher->Counter(),
                        *counterReadback,
                        0,
                        0,
                        sizeof(TerrainMarchCounter)
                    );
                    cmdList.EndBlitPass();

                    counterCopyInFlight = true;
                    counterCopyFrame = OS::Get()->Clock().Frame();
                }

                // the draw reads what the march just wrote; a frame
                // without a rebuild reads the same bytes, barrier-free
                bufferAcquires = {edges.vertices, edges.args};
                if(drawnMode == TerrainMarchMode::Welded)
                    bufferAcquires.push_back(edges.indices);

                rebuildPending = false;
            }

            frameCB = OS::Get()->Device().UploadTransient(
                TerrainFrameUniforms{
                    .viewProj = camera.ViewProj(),
                    .toLight = {0.38f, 0.82f, 0.43f},
                    .ambient = 0.28f
                }
            );

            uiRenderer->DrawPanel("Crowy", panel->Get());
            uiRenderer->Prepare(cmdList);

            auto colorAttachment = backBuffer;
            colorAttachment.clearColor = SKY_COLOR;
            std::array colorAttachments = {colorAttachment};

            std::vector<RHITextureBarrier> textureAcquires{
                AcquireBackBuffer(backBuffer),
                // WAR with the previous frame's depth; the pass clears anyway
                makeCrossSubmissionBarrier(
                    *depthBuffer,
                    RHIResourceUsage::DepthWrite,
                    RHIResourceUsage::DepthWrite,
                    /*discardContents=*/true
                )
            };
            // the pass samples the font atlas Prepare just refreshed
            textureAcquires.append_range(uiRenderer->TextureAcquires());

            cmdList.BeginRenderPass(
                RHIRenderPassDesc{
                    .colorAttachments = colorAttachments,
                    .depthAttachment =
                        RHIDepthAttachment{
                            .texture = depthBuffer.get(),
                            .loadAction = RHILoadAction::Clear,
                            .storeAction = RHIStoreAction::DontCare,
                            .clearDepthStencil = {.depth = 1.0f}
                        }
                },
                textureAcquires,
                bufferAcquires
            );
            cmdList.SetViewport(fullViewport(*backBuffer.texture));
            cmdList.SetScissorRect(fullScissorRect(*backBuffer.texture));

            cmdList.SetGraphicsConstantBuffer(frameCB, 0);
            cmdList.SetPushGraphicsConstants(
                TerrainSurfacePush{
                    .vertices = marcher->Vertices().GetReadableID(
                        static_cast<u32>(sizeof(TerrainVertex))
                    )
                }
            );
            auto& pipeline = surface->Pipeline(state.debug);
            auto& args = marcher->Args(drawnMode);
            if(drawnMode == TerrainMarchMode::Welded) {
                cmdList.ExecuteIndirectIndexed(
                    DrawBatchIndexed{
                        .pso = &pipeline,
                        .args = &args,
                        .drawCount = 1,
                        .indices =
                            RHIIndexBufferView{.buffer = &marcher->Indices()}
                    }
                );
            }
            else {
                cmdList.ExecuteIndirect(
                    DrawBatch{.pso = &pipeline, .args = &args, .drawCount = 1}
                );
            }

            uiRenderer->Record(cmdList);

            const std::array releases{ReleaseBackBuffer(backBuffer)};
            cmdList.EndRenderPass(releases);
        }

        void resize(u32 width, u32 height) override {
            CreateDepthBuffer(*device, width, height);
            camera.SetViewport(width, height);
        }
    };
}

int main(int argc, char** argv) {
    using namespace Crowy;

    const WindowConfig windowConfig{
        .width = 1280,
        .height = 720,
        .format = RHIPixelFormat::RGBA8_UNORM,
        .resizable = true,
    };
    return Main<MarchingTerrain>(argc, argv, windowConfig);
}
