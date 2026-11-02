#include <expected>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "FakeDevice.hpp"
#include "GameSession.hpp"
#include "GeometryPool.hpp"
#include "PathUtil.hpp"
#include "SceneDocument.hpp"
#include "SessionRequests.hpp"
#include "System.hpp"
#include "UnsavedEditsPrompt.hpp"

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

    enum class Call { Unbind, Bind, Show, Lock, Destroy, Done };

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
        SessionRequests* requests = nullptr;
        bool landed = true;
        std::vector<Call> calls;
        const WorldSession* unboundFrom = nullptr;
        const WorldSession* boundTo = nullptr;
        const WorldSession* shown = nullptr;
        ViewTab shownIn = ViewTab::Scene;
        const GameSession* locked = nullptr;
        std::vector<bool> playAliveAtShow;
        std::vector<bool> playAliveAtLock;

        void Unbind() override {
            calls.push_back(Call::Unbind);
            unboundFrom = &document->Session();
        }

        void Bind(WorldSession& session) override {
            calls.push_back(Call::Bind);
            boundTo = &session;
        }

        bool FreesLanded() const override { return landed; }

        void Show(WorldSession& drawn, ViewTab tab) override {
            calls.push_back(Call::Show);
            shown = &drawn;
            shownIn = tab;
            playAliveAtShow.push_back(requests->Playing() != nullptr);
        }

        void Lock(GameSession* playing) override {
            calls.push_back(Call::Lock);
            locked = playing;
            playAliveAtLock.push_back(requests->Playing() != nullptr);
        }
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
        bool playFails = false;
        Refusal refusal = Refusal::None;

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
            requests = std::make_unique<SessionRequests>(
                *document,
                bindings,
                [this]() -> RAII<GameSession> {
                    if(playFails)
                        throw std::runtime_error("no play");

                    return std::make_unique<GameSession>(
                        std::make_unique<RenderSession>(device, pool, roots)
                    );
                }
            );
            bindings.requests = requests.get();
        }

        void TearDown() override { std::filesystem::remove_all(folder); }

        std::filesystem::path writeScene(const char* name) {
            const auto file = folder / name;
            std::ofstream(file, std::ios::binary) << BoxScene;
            return file;
        }

        void writeWithoutTracking() {
            auto& world = document->Session().GetWorld();
            world.EachActor([&](ActorId actor, ActorId) {
                world.SetLocalTransform(
                    actor,
                    Transform{.position = {2.0f, 0.0f, 0.0f}}
                );
            });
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

        Vec3 boxPosition(const WorldSession& session) {
            Vec3 position;
            session.GetWorld().EachActor([&](ActorId actor, ActorId) {
                position = session.GetWorld().LocalTransform(actor).position;
            });

            return position;
        }

        Str run(SessionRequest request) {
            Str error = "unset";
            int done = 0;
            requests->Push(std::move(request), recordInto(error, done));
            requests->RunNext();
            EXPECT_EQ(done, 1);

            return error;
        }

        RequestDone recordInto(Str& result, int& done) {
            return [&](const Str& error, Refusal why) {
                result = error;
                refusal = why;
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

TEST_F(SessionRequestsTest, OnlyTheDirtyRefusalIsOneAPersonMaySettle) {
    const auto other = writeScene("other.scene.json");
    Str error;
    int done = 0;

    requests->Push(
        OpenScene{folder / "missing.scene.json"},
        recordInto(error, done)
    );
    requests->RunNext();
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(refusal, Refusal::None);

    edit();
    requests->Push(OpenScene{other}, recordInto(error, done));
    requests->RunNext();
    EXPECT_FALSE(error.empty());
    EXPECT_EQ(refusal, Refusal::UnsavedEdits);

    requests->Push(OpenScene{other, true}, recordInto(error, done));
    requests->RunNext();
    EXPECT_TRUE(error.empty());
    EXPECT_EQ(refusal, Refusal::None);
}

TEST_F(SessionRequestsTest, ARefusedOpenAsksThePromptWhichDiscardOpens) {
    edit();
    const auto other = writeScene("other.scene.json");
    UnsavedEditsPrompt prompt{
        {.save = []() -> std::expected<void, Str> { return {}; },
         .open =
             [this](OpenScene open) { requests->Push(std::move(open), {}); },
         .quit = [] {}}
    };
    requests->Push(OpenScene{other}, [&](const Str&, Refusal why) {
        if(why == Refusal::UnsavedEdits)
            prompt.AskOpen(OpenScene{other}, "first.scene.json");
    });
    requests->RunNext();
    ASSERT_TRUE(prompt.Asking());
    ASSERT_EQ(document->Path(), opened);

    prompt.Resolve(UnsavedEditsPrompt::Choice::Discard);
    requests->RunNext();

    EXPECT_EQ(document->Path(), other);
    EXPECT_FALSE(document->Dirty());
}

TEST_F(SessionRequestsTest, AWriteNotYetTrackedStillRefusesAnOpenDuringAPlay) {
    writeWithoutTracking();
    ASSERT_TRUE(run(StartPlay{}).empty());
    const auto* playing = requests->Playing();

    const auto error = run(OpenScene{writeScene("other.scene.json")});

    EXPECT_NE(error.find("discard"), Str::npos);
    EXPECT_EQ(requests->Playing(), playing);
    EXPECT_EQ(document->Path(), opened);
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

TEST_F(SessionRequestsTest, APlayCarriesTheUnsavedEditsAndLocksTheDocument) {
    edit();
    ASSERT_TRUE(document->Dirty());

    EXPECT_TRUE(run(StartPlay{}).empty());

    ASSERT_NE(requests->Playing(), nullptr);
    EXPECT_EQ(boxPosition(*requests->Playing()), (Vec3{2.0f, 0.0f, 0.0f}));
    EXPECT_EQ(bindings.shown, requests->Playing());
    EXPECT_EQ(bindings.shownIn, ViewTab::Game);
    EXPECT_EQ(bindings.locked, requests->Playing());
    EXPECT_EQ(requests->Tab(), ViewTab::Game);
    EXPECT_TRUE(document->Dirty());
}

TEST_F(SessionRequestsTest, APlayStartedPausedHoldsTheGameClock) {
    ASSERT_TRUE(run(StartPlay{.paused = true}).empty());

    EXPECT_TRUE(requests->Playing()->Paused());
}

TEST_F(SessionRequestsTest, StoppingWithNoPlayIsIgnored) {
    EXPECT_TRUE(run(StopPlay{}).empty());

    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
    EXPECT_EQ(requests->Playing(), nullptr);
}

TEST_F(SessionRequestsTest, StoppingDrawsTheDocumentBeforeThePlayDies) {
    ASSERT_TRUE(run(StartPlay{}).empty());
    bindings.calls.clear();
    bindings.playAliveAtShow.clear();
    bindings.playAliveAtLock.clear();

    EXPECT_TRUE(run(StopPlay{}).empty());

    EXPECT_EQ(bindings.playAliveAtShow, (std::vector{true}));
    EXPECT_EQ(bindings.playAliveAtLock, (std::vector{true}));
    EXPECT_EQ(requests->Playing(), nullptr);
    EXPECT_EQ(requests->Tab(), ViewTab::Scene);
    EXPECT_EQ(bindings.shown, &document->Session());
    EXPECT_EQ(bindings.shownIn, ViewTab::Scene);
    EXPECT_EQ(bindings.locked, nullptr);
    EXPECT_EQ(
        bindings.calls,
        (std::vector{Call::Show, Call::Lock, Call::Done})
    );
}

TEST_F(SessionRequestsTest, ASecondPlayIsRefusedAndTheFirstRuns) {
    ASSERT_TRUE(run(StartPlay{}).empty());
    const auto* first = requests->Playing();
    bindings.calls.clear();

    const auto error = run(StartPlay{});

    EXPECT_NE(error.find("already playing"), Str::npos);
    EXPECT_EQ(requests->Playing(), first);
    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
}

TEST_F(SessionRequestsTest, AFailedPlayChangesNothing) {
    playFails = true;

    const auto error = run(StartPlay{});

    EXPECT_NE(error.find("no play"), Str::npos);
    EXPECT_EQ(requests->Playing(), nullptr);
    EXPECT_EQ(requests->Tab(), ViewTab::Scene);
    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
}

TEST_F(SessionRequestsTest, AnOpenDuringAPlayStopsItBeforeTheLoad) {
    ASSERT_TRUE(run(StartPlay{}).empty());
    const auto other = writeScene("other.scene.json");
    bindings.calls.clear();

    EXPECT_TRUE(run(OpenScene{other}).empty());

    EXPECT_EQ(requests->Playing(), nullptr);
    EXPECT_EQ(requests->Tab(), ViewTab::Scene);
    EXPECT_EQ(bindings.locked, nullptr);
    EXPECT_EQ(
        bindings.calls,
        (std::vector{
            Call::Show,
            Call::Lock,
            Call::Unbind,
            Call::Bind,
            Call::Destroy,
            Call::Done
        })
    );
    EXPECT_EQ(document->Path(), other);
}

TEST_F(SessionRequestsTest, ADirtyRefusalLeavesThePlayRunning) {
    edit();
    ASSERT_TRUE(run(StartPlay{}).empty());
    const auto* playing = requests->Playing();
    bindings.calls.clear();

    const auto error = run(OpenScene{writeScene("other.scene.json")});

    EXPECT_NE(error.find("discard"), Str::npos);
    EXPECT_EQ(requests->Playing(), playing);
    EXPECT_EQ(bindings.locked, playing);
    EXPECT_EQ(document->Path(), opened);
    EXPECT_EQ(bindings.calls, (std::vector{Call::Done}));
}

TEST_F(
    SessionRequestsTest,
    AFailedOpenDuringAPlayLeavesItStoppedAndTheOldDocument
) {
    ASSERT_TRUE(run(StartPlay{}).empty());
    const auto* session = &document->Session();

    const auto error = run(OpenScene{folder / "missing.scene.json"});

    EXPECT_FALSE(error.empty());
    EXPECT_EQ(requests->Playing(), nullptr);
    EXPECT_EQ(requests->Tab(), ViewTab::Scene);
    EXPECT_EQ(&document->Session(), session);
    EXPECT_EQ(bindings.shown, session);
    EXPECT_EQ(document->Path(), opened);
}

TEST_F(SessionRequestsTest, ThePlayWaitsForFreesLikeALoad) {
    Str error = "unset";
    int done = 0;
    requests->Push(StartPlay{}, recordInto(error, done));

    bindings.landed = false;
    requests->RunNext();
    EXPECT_EQ(done, 0);
    EXPECT_EQ(requests->Playing(), nullptr);

    bindings.landed = true;
    requests->RunNext();
    EXPECT_EQ(done, 1);
    EXPECT_NE(requests->Playing(), nullptr);
}

TEST_F(SessionRequestsTest, ATabChoosesTheSessionDrawn) {
    EXPECT_TRUE(run(ShowTab{ViewTab::Game}).empty());
    EXPECT_EQ(bindings.shown, &document->Session());
    EXPECT_EQ(bindings.shownIn, ViewTab::Game);

    ASSERT_TRUE(run(StartPlay{}).empty());
    EXPECT_TRUE(run(ShowTab{ViewTab::Scene}).empty());
    EXPECT_EQ(bindings.shown, &document->Session());
    EXPECT_EQ(bindings.shownIn, ViewTab::Scene);

    EXPECT_TRUE(run(ShowTab{ViewTab::Game}).empty());
    EXPECT_EQ(bindings.shown, requests->Playing());
    EXPECT_EQ(requests->Tab(), ViewTab::Game);
}
