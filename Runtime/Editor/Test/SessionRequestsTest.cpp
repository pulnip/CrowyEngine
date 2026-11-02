#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "FakeDevice.hpp"
#include "GeometryPool.hpp"
#include "PathUtil.hpp"
#include "SceneDocument.hpp"
#include "SessionRequests.hpp"
#include "System.hpp"

using namespace Crowy;

namespace
{
    constexpr auto BoxScene = R"({
    "metadata": {"version": 1, "type": "scene"},
    "actors": [
        {
            "id": 1,
            "name": "box",
            "parent": null,
            "transform": {
                "position": [0.0, 0.0, 0.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "scale": [1.0, 1.0, 1.0]
            },
            "components": []
        }
    ]
})";

    enum class Call { Unbind, Bind, Destroy, Done };

    class RecordingSession: public WorldSession {
        std::vector<Call>* calls;

    public:
        RecordingSession(
            RAII<RenderSession> render,
            const SystemRegistry& systems,
            std::vector<Call>* calls
        )
            : WorldSession(std::move(render), systems), calls(calls) {}

        ~RecordingSession() override {
            if(calls != nullptr)
                calls->push_back(Call::Destroy);
        }
    };

    class RecordingBindings: public SessionBindings {
    public:
        SceneDocument* document = nullptr;
        bool landed = true;
        std::vector<Call> calls;
        const WorldSession* unboundFrom = nullptr;
        const WorldSession* boundTo = nullptr;

        void Unbind() override {
            calls.push_back(Call::Unbind);
            unboundFrom = &document->Session();
        }

        void Bind(WorldSession& session) override {
            calls.push_back(Call::Bind);
            boundTo = &session;
        }

        bool FreesLanded() const override { return landed; }
    };

    class SessionRequestsTest: public testing::Test {
    protected:
        FakeDevice device;
        AssetRoots roots{
            .engine = toPath(CROWY_ENGINE_ROOT),
            .content = toPath(CROWY_ENGINE_ROOT)
        };
        GeometryPool pool{device, 1024, 4096};
        std::filesystem::path folder;
        RecordingBindings bindings;
        std::unique_ptr<SceneDocument> document;
        std::unique_ptr<SessionRequests> requests;
        std::filesystem::path opened;
        int sessionsMade = 0;

        void SetUp() override {
            folder = std::filesystem::temp_directory_path() /
                     "CrowySessionRequestsTest";
            std::filesystem::remove_all(folder);
            std::filesystem::create_directories(folder);

            document = std::make_unique<SceneDocument>([this] {
                return std::make_unique<RecordingSession>(
                    std::make_unique<RenderSession>(device, pool, roots),
                    SystemRegistry::Global().WithoutGameplay(),
                    sessionsMade++ == 0 ? &bindings.calls : nullptr
                );
            });
            opened = writeScene("first.scene.json");
            document->Open(opened);
            bindings.document = document.get();
            requests = std::make_unique<SessionRequests>(*document, bindings);
        }

        void TearDown() override { std::filesystem::remove_all(folder); }

        std::filesystem::path writeScene(const char* name) {
            const auto file = folder / name;
            std::ofstream(file, std::ios::binary) << BoxScene;
            return file;
        }

        void edit() {
            auto& world = document->Session().GetWorld();
            world.EachActor([&](ActorId actor, ActorId) {
                world.SetLocalTransform(
                    actor,
                    Transform{.position = {2.0f, 0.0f, 0.0f}}
                );
            });
            document->Session().Frame(0.0);
            document->Track();
        }

        RequestDone recordInto(Str& result, int& done) {
            return [&](const Str& error) {
                result = error;
                ++done;
                bindings.calls.push_back(Call::Done);
            };
        }
    };
}

TEST_F(SessionRequestsTest, ASuccessfulOpenUnbindsTheOldSessionBeforeBinding) {
    const auto* old = &document->Session();
    const auto other = writeScene("other.scene.json");
    Str error = "unset";
    int done = 0;

    requests->Push(OpenScene{other}, recordInto(error, done));
    requests->RunNext();

    EXPECT_EQ(
        bindings.calls,
        (std::vector{Call::Unbind, Call::Bind, Call::Destroy, Call::Done})
    );
    EXPECT_EQ(bindings.unboundFrom, old);
    EXPECT_EQ(bindings.boundTo, &document->Session());
    EXPECT_NE(bindings.boundTo, old);
    EXPECT_TRUE(error.empty());
    EXPECT_EQ(document->Path(), other);
}

TEST_F(
    SessionRequestsTest,
    AFailedLoadTouchesNeitherTheDocumentNorTheBindings
) {
    const auto* session = &document->Session();
    Str error;
    int done = 0;

    requests->Push(
        OpenScene{folder / "missing.scene.json"},
        recordInto(error, done)
    );
    requests->RunNext();

    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(&document->Session(), session);
    EXPECT_EQ(document->Path(), opened);
}

TEST_F(SessionRequestsTest, ADirtyDocumentRefusesAnOpenUnlessEditsAreDropped) {
    edit();
    ASSERT_TRUE(document->Dirty());
    const auto* session = &document->Session();
    const auto other = writeScene("other.scene.json");
    Str error;
    int done = 0;

    requests->Push(OpenScene{other}, recordInto(error, done));
    requests->RunNext();

    EXPECT_EQ(done, 1);
    EXPECT_NE(error.find("save_scene"), Str::npos);
    EXPECT_NE(error.find("discard"), Str::npos);
    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
    EXPECT_EQ(&document->Session(), session);
    EXPECT_EQ(document->Path(), opened);
    EXPECT_TRUE(document->Dirty());

    requests->Push(OpenScene{other, true}, recordInto(error, done));
    requests->RunNext();

    EXPECT_TRUE(error.empty());
    EXPECT_EQ(document->Path(), other);
    EXPECT_FALSE(document->Dirty());
}

TEST_F(SessionRequestsTest, DiscardReloadsWhatWasLastSaved) {
    edit();
    ASSERT_TRUE(document->Dirty());
    const auto* old = &document->Session();
    Str error = "unset";
    int done = 0;

    requests->Push(DiscardEdits{}, recordInto(error, done));
    requests->RunNext();

    EXPECT_TRUE(error.empty());
    EXPECT_EQ(
        bindings.calls,
        (std::vector{Call::Unbind, Call::Bind, Call::Destroy, Call::Done})
    );
    EXPECT_EQ(bindings.unboundFrom, old);
    EXPECT_NE(&document->Session(), old);
    EXPECT_EQ(document->Path(), opened);
    EXPECT_FALSE(document->Dirty());
}

TEST_F(SessionRequestsTest, ALoadWaitsForFreesAndOneRunsPerBoundary) {
    const auto first = writeScene("a.scene.json");
    const auto second = writeScene("b.scene.json");
    Str error;
    int firstDone = 0;
    int secondDone = 0;
    requests->Push(OpenScene{first}, recordInto(error, firstDone));
    requests->Push(OpenScene{second}, recordInto(error, secondDone));

    bindings.landed = false;
    requests->RunNext();
    EXPECT_EQ(firstDone, 0);
    EXPECT_TRUE(bindings.calls.empty());
    EXPECT_EQ(document->Path(), opened);

    bindings.landed = true;
    requests->RunNext();
    EXPECT_EQ(firstDone, 1);
    EXPECT_EQ(secondDone, 0);
    EXPECT_EQ(document->Path(), first);

    requests->RunNext();
    EXPECT_EQ(secondDone, 1);
    EXPECT_EQ(document->Path(), second);
}
