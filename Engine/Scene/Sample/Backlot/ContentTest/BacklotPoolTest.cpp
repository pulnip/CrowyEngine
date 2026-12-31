#include <memory>
#include <vector>

#include <gtest/gtest.h>

#include "AssetRoots.hpp"
#include "FakeCommandList.hpp"
#include "FakeDevice.hpp"
#include "GameSession.hpp"
#include "GeometryPool.hpp"
#include "PathUtil.hpp"
#include "RHICommandList.hpp"
#include "RHIFrameScope.hpp"
#include "RHISwapchain.hpp"
#include "RenderAssets.hpp"
#include "Sink.hpp"
#include "System.hpp"
#include "Vertex.hpp"
#include "WorldSession.hpp"

using namespace Crowy;

namespace
{
    constexpr u32 EditorVertexCapacity = 1u << 18;
    constexpr u32 EditorIndexCapacity = 1u << 19;
    constexpr u32 StagingBytes = 64u << 20;

    struct CapturedLine {
        LogLevel level = LogLevel::Info;
        Str text;
    };

    // a sink cannot be removed, so one lives for the process and keeps only
    // what is written between Begin and End
    struct Capture {
        bool on = false;
        std::vector<CapturedLine> lines;
    };

    Capture& capture() {
        static Capture store;
        return store;
    }

    class CaptureSink final: public Sink {
    public:
        void Write(const LogMessage& message) override {
            auto& store = capture();
            if(store.on)
                store.lines.push_back({message.level, message.text});
        }
    };

    // a FakeDevice whose staging holds a whole Backlot upload
    class StagingDevice final: public RHIDevice {
    public:
        FakeDevice inner;

    private:
        FakeBuffer staging{StagingBytes};
        u32 stagedBytes = 0;

    public:
        u32 StagedBytes() const noexcept { return stagedBytes; }
        void EndFrame() noexcept { stagedBytes = 0; }

        RHIFrameScopeRAII CreateFrameScope() override {
            return inner.CreateFrameScope();
        }
        RHIGraphicsPipelineStateRAII CreatePipelineState(
            const RHIGraphicsPipelineStateDesc& desc,
            StrView name
        ) override {
            return inner.CreatePipelineState(desc, name);
        }
        RHIComputePipelineStateRAII CreatePipelineState(
            const RHIComputePipelineStateDesc& desc,
            StrView name
        ) override {
            return inner.CreatePipelineState(desc, name);
        }
        RHISwapchainRAII CreateSwapchain(
            const RHISwapchainCreateDesc& desc,
            StrView name
        ) override {
            return inner.CreateSwapchain(desc, name);
        }
        RHICommandListRAII CreateCommandList() override {
            return inner.CreateCommandList();
        }
        u64 GetCompletedFrame() const noexcept override {
            return inner.GetCompletedFrame();
        }
        void WaitFrame(u64 frame) override { inner.WaitFrame(frame); }
        void WaitIdle() override { inner.WaitIdle(); }
        void DeferRetire(std::move_only_function<void()> reclaim) override {
            inner.DeferRetire(std::move(reclaim));
        }
        RHIBufferSlice AllocateTransient(u32 size, u32 align) override {
            const auto offset = nextMul(stagedBytes, align);
            CROWY_ASSERT(offset + size <= StagingBytes);

            stagedBytes = offset + size;
            return RHIBufferSlice{
                .buffer = &staging,
                .offset = offset,
                .size = size,
                .cpuPtr = staging.bytes.data() + offset
            };
        }
        RHICapabilities GetCapabilities() const noexcept override {
            return inner.GetCapabilities();
        }

    private:
        void submit(std::span<RHICommandList*> lists, u64 frame) override {
            inner.Submit(lists, frame);
        }
        void submitAndPresent(
            std::span<RHICommandList*> lists,
            RHISwapchain& swapchain,
            u64 frame
        ) override {
            inner.SubmitAndPresent(lists, swapchain, frame);
        }
        RHIBufferRAII createBuffer(
            const RHIBufferCreateDesc& desc,
            StrView name
        ) override {
            return inner.CreateBuffer(desc, name);
        }
        RHITextureRAII createTexture(
            const RHITextureCreateDesc& desc,
            StrView name
        ) override {
            return inner.CreateTexture(desc, name);
        }
    };

    struct Upload {
        usize vertices = 0;
        usize indices = 0;
        u32 stagedBytes = 0;
    };

    struct Loaded {
        usize refused = 0;
        usize meshes = 0;
    };

    class BacklotPoolTest: public testing::Test {
    protected:
        StagingDevice device;
        GeometryPool pool;
        AssetRoots roots{
            .engine = toPath(CROWY_ENGINE_ROOT),
            .content = toPath(CROWY_CONTENT_ROOT)
        };
        const std::filesystem::path backlot =
            toPath(CROWY_CONTENT_ROOT) / "Backlot/Backlot.json";
        // after the pool and the device it frees into, before the sessions
        // that borrow it
        RenderAssets assets{device, pool, roots};

        BacklotPoolTest(u32 vertexCapacity, u32 indexCapacity)
            : pool(device, vertexCapacity, indexCapacity) {}

        static void SetUpTestSuite() {
            static const bool registered = [] {
                AddSink(std::make_unique<CaptureSink>());
                return true;
            }();
            (void)registered;
        }

        void SetUp() override {
            capture().lines.clear();
            capture().on = true;
        }

        void TearDown() override { capture().on = false; }

        std::unique_ptr<RenderSession> makeRender() {
            return std::make_unique<RenderSession>(device, pool, roots);
        }

        std::unique_ptr<RenderSession> makeSharedRender() {
            return std::make_unique<RenderSession>(assets, roots);
        }

        std::unique_ptr<WorldSession> makeSharedEdit() {
            return std::make_unique<WorldSession>(
                makeSharedRender(),
                SystemRegistry::Global().WithoutGameplay()
            );
        }

        std::unique_ptr<GameSession> makeSharedPlay() {
            return std::make_unique<GameSession>(makeSharedRender());
        }

        std::unique_ptr<WorldSession> makeEdit() {
            return std::make_unique<WorldSession>(
                makeRender(),
                SystemRegistry::Global().WithoutGameplay()
            );
        }

        std::unique_ptr<GameSession> makePlay() {
            return std::make_unique<GameSession>(makeRender());
        }

        // a mesh the pool refused is told as an error and drawn as Missing
        usize refusedSince(usize firstLine) const {
            usize refused = 0;
            const auto& lines = capture().lines;
            for(auto i = firstLine; i < lines.size(); ++i) {
                if(lines[i].level == LogLevel::Error &&
                   lines[i].text.contains("geometry pool"))
                    ++refused;
            }
            return refused;
        }

        Loaded load(WorldSession& session) {
            const auto firstLine = capture().lines.size();
            session.Load(backlot);

            return Loaded{
                .refused = refusedSince(firstLine),
                .meshes = session.Render().Meshes().Count()
            };
        }

        // one frame's RecordUploads
        Upload recordFrame() {
            FakeCommandList list;
            pool.RecordUploads(list);

            Upload upload{.stagedBytes = device.StagedBytes()};
            for(const auto& pass: list.blitPasses) {
                for(const auto& copy: pass.bufferCopies) {
                    if(copy.dst == &pool.GetVertexBuffer())
                        upload.vertices += copy.size / sizeof(Vertex);
                    else
                        upload.indices += copy.size / sizeof(u32);
                }
            }
            device.EndFrame();

            return upload;
        }

        Str poolStats() {
            const auto firstLine = capture().lines.size();
            pool.LogAllocationStats();

            return capture().lines.at(firstLine).text;
        }
    };

    class EditorPoolTest: public BacklotPoolTest {
    protected:
        EditorPoolTest()
            : BacklotPoolTest(EditorVertexCapacity, EditorIndexCapacity) {}
    };
}

// the counts came from a run; the case that made the sessions share
TEST_F(
    EditorPoolTest,
    SessionsWithTheirOwnAssetsDoNotFitBesideEachOtherAtEditorCapacity
) {
    const auto empty = poolStats();
    {
        auto edit = makeEdit();
        const auto editLoad = load(*edit);
        EXPECT_EQ(editLoad.refused, 0u);
        EXPECT_EQ(editLoad.meshes, 126u);

        const auto editUpload = recordFrame();
        EXPECT_EQ(editUpload.vertices, 148284u);
        EXPECT_EQ(editUpload.indices, 340200u);
        EXPECT_EQ(editUpload.stagedBytes, 8478528u);

        auto play = makePlay();
        const auto playLoad = load(*play);
        recordFrame();
        EXPECT_EQ(playLoad.refused, 1333u);
        EXPECT_EQ(playLoad.meshes, 48u);
    }

    device.inner.RunDeferred();
    EXPECT_EQ(poolStats(), empty);
}

// the counts and the stats line came from a run
TEST_F(EditorPoolTest, AnEditAndAPlaySessionOnOneRenderAssetsHoldOneCopy) {
    const auto empty = poolStats();
    {
        auto edit = makeSharedEdit();
        const auto editLoad = load(*edit);
        EXPECT_EQ(editLoad.refused, 0u);
        EXPECT_EQ(editLoad.meshes, 126u);
        EXPECT_EQ(recordFrame().vertices, 148284u);
        const auto textureCount = assets.Textures().Count();
        EXPECT_GT(textureCount, 0u);

        auto play = makeSharedPlay();
        const auto playLoad = load(*play);
        EXPECT_EQ(playLoad.refused, 0u);
        EXPECT_EQ(playLoad.meshes, 126u);
        EXPECT_EQ(assets.Textures().Count(), textureCount);

        const auto playUpload = recordFrame();
        EXPECT_EQ(playUpload.vertices, 0u);
        EXPECT_EQ(playUpload.indices, 0u);
        EXPECT_EQ(playUpload.stagedBytes, 0u);
        EXPECT_TRUE(poolStats().contains("vertices 148284/262144 used"))
            << poolStats();
    }

    assets.Collect();
    EXPECT_EQ(assets.Textures().Count(), 0u);
    device.inner.RunDeferred();
    EXPECT_EQ(poolStats(), empty);
}

TEST_F(EditorPoolTest, StopThenPlayAtOnceFreesAndStagesNothing) {
    auto edit = makeSharedEdit();
    ASSERT_EQ(load(*edit).refused, 0u);
    recordFrame();
    const auto oneCopy = poolStats();

    auto play = makeSharedPlay();
    for(int round = 0; round < 3; ++round) {
        play->Render().Collect();
        play.reset();
        assets.Collect();
        play = makeSharedPlay();

        const auto replay = load(*play);
        const auto upload = recordFrame();
        EXPECT_EQ(replay.refused, 0u);
        EXPECT_EQ(upload.vertices, 0u);
        EXPECT_EQ(upload.stagedBytes, 0u);
        EXPECT_EQ(pool.FreesInFlight(), 0u);
        EXPECT_EQ(poolStats(), oneCopy);
    }
}

// 126 meshes came from a run
TEST_F(EditorPoolTest, DestroyingTheLastSessionFreesTheSharedAssets) {
    const auto empty = poolStats();
    auto edit = makeSharedEdit();
    auto play = makeSharedPlay();
    ASSERT_EQ(load(*edit).refused, 0u);
    ASSERT_EQ(load(*play).refused, 0u);
    recordFrame();

    play.reset();
    assets.Collect();
    EXPECT_EQ(pool.FreesInFlight(), 0u);
    EXPECT_EQ(assets.Meshes().Count(), 126u);
    EXPECT_GT(assets.Textures().Count(), 0u);

    edit.reset();
    assets.Collect();
    EXPECT_GT(pool.FreesInFlight(), 0u);
    EXPECT_EQ(assets.Meshes().Count(), 0u);
    EXPECT_EQ(assets.Textures().Count(), 0u);

    device.inner.RunDeferred();
    EXPECT_EQ(pool.FreesInFlight(), 0u);
    EXPECT_EQ(poolStats(), empty);
}
