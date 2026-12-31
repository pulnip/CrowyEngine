#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>

#include <gtest/gtest.h>

#include "FakeDevice.hpp"
#include "FileUtil.hpp"
#include "GeometryPool.hpp"
#include "PathUtil.hpp"
#include "Scene.hpp"
#include "SceneDocument.hpp"
#include "System.hpp"

using namespace Crowy;

namespace
{
    constexpr auto BoxScene = R"({
    "metadata": {"version": 1, "type": "scene"},
    "actors": [
        {
            "id": 1,
            "name": "camera",
            "parent": null,
            "transform": {
                "position": [0.0, 1.0, -4.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "scale": [1.0, 1.0, 1.0]
            },
            "components": [
                {"type": "CameraComponent", "fovY": 1.0, "nearZ": 0.5, "farZ": 50.0}
            ]
        },
        {
            "id": 2,
            "name": "box",
            "parent": null,
            "transform": {
                "position": [0.0, 0.0, 0.0],
                "rotation": [0.0, 0.0, 0.0, 1.0],
                "scale": [1.0, 1.0, 1.0]
            },
            "components": [
                {
                    "type": "MeshComponent",
                    "mesh": "engine:Builtin/Box",
                    "materials": ["engine:Builtin/Opaque"],
                    "visible": true,
                    "castShadow": true
                }
            ]
        }
    ]
})";

    ActorId actorNamed(const World& world, StrView name) {
        auto found = ActorId::InvalidHandle();
        world.EachActor([&](ActorId actor, ActorId) {
            if(world.Name(actor) == name)
                found = actor;
        });
        return found;
    }

    void moveBox(WorldSession& session, f32 x) {
        auto& world = session.GetWorld();
        world.SetLocalTransform(
            actorNamed(world, "box"),
            Transform{.position = {x, 0.0f, 0.0f}}
        );
        session.Frame(0.0);
    }

    class SceneDocumentTest: public testing::Test {
    protected:
        FakeDevice device;
        AssetRoots roots{
            .engine = toPath(CROWY_ENGINE_ROOT),
            .content = toPath(CROWY_ENGINE_ROOT)
        };
        GeometryPool pool{device, 1024, 4096};
        std::filesystem::path folder;

        void SetUp() override {
            folder = std::filesystem::temp_directory_path() /
                     "CrowySceneDocumentTest";
            std::filesystem::remove_all(folder);
            std::filesystem::create_directories(folder);
        }

        void TearDown() override { std::filesystem::remove_all(folder); }

        SceneDocument makeDocument() {
            return SceneDocument([this] {
                return std::make_unique<WorldSession>(
                    std::make_unique<RenderSession>(device, pool, roots),
                    SystemRegistry::Global().WithoutGameplay()
                );
            });
        }

        std::filesystem::path writeScene(const char* name) {
            const auto file = folder / name;
            std::ofstream(file, std::ios::binary) << BoxScene;
            return file;
        }
    };
}

TEST_F(SceneDocumentTest, AFailedLoadLeavesTheDocumentAsItWas) {
    auto document = makeDocument();
    const auto file = writeScene("box.scene.json");
    document.Open(file);
    moveBox(document.Session(), 3.0f);
    document.Track();
    const auto* session = &document.Session();
    const auto revision = session->GetWorld().Revision();

    std::ofstream(folder / "broken.scene.json") << "{";
    EXPECT_FALSE(document.Load(folder / "missing.scene.json").has_value());
    const auto broken = document.Load(folder / "broken.scene.json");
    ASSERT_FALSE(broken.has_value());
    EXPECT_FALSE(broken.error().empty());

    std::ofstream(folder / "unknown.scene.json")
        << R"({"metadata": {"version": 1, "type": "scene"}, "actors": [
        {"id": 1, "name": "a", "parent": null,
         "transform": {"position": [0, 0, 0], "rotation": [0, 0, 0, 1],
                       "scale": [1, 1, 1]},
         "components": [{"type": "NoSuchComponent"}]}]})";
    const auto unknown = document.Load(folder / "unknown.scene.json");
    ASSERT_FALSE(unknown.has_value());
    EXPECT_NE(unknown.error().find("NoSuchComponent"), Str::npos);

    EXPECT_EQ(&document.Session(), session);
    EXPECT_EQ(session->GetWorld().Revision(), revision);
    EXPECT_EQ(document.Path(), file);
    EXPECT_TRUE(document.Dirty());
    EXPECT_TRUE(document.Save().has_value());
    EXPECT_FALSE(document.Dirty());
}

TEST_F(SceneDocumentTest, AnEditMakesItDirtyAndUndoingItByHandEndsClean) {
    auto document = makeDocument();
    document.Open(writeScene("box.scene.json"));
    document.Track();
    ASSERT_FALSE(document.Dirty());

    moveBox(document.Session(), 2.0f);
    document.Track();
    EXPECT_TRUE(document.Dirty());
    document.Track();
    EXPECT_TRUE(document.Dirty());

    moveBox(document.Session(), 0.0f);
    document.Track();
    document.Track();
    EXPECT_FALSE(document.Dirty());
}

TEST_F(SceneDocumentTest, AnEditIsDirtyAtOnceWithoutATrack) {
    auto document = makeDocument();
    document.Open(writeScene("box.scene.json"));
    document.Track();
    ASSERT_FALSE(document.Dirty());

    moveBox(document.Session(), 2.0f);
    EXPECT_TRUE(document.Dirty());
}

TEST_F(SceneDocumentTest, ADragIsDirtyAtEveryFrameAndComparedOnceItSettles) {
    auto document = makeDocument();
    document.Open(writeScene("box.scene.json"));
    document.Track();

    moveBox(document.Session(), 1.0f);
    document.Track();
    moveBox(document.Session(), 0.0f);
    document.Track();
    // back on the saved state, yet no compare has run while it moved
    EXPECT_TRUE(document.Dirty());

    document.Track();
    EXPECT_FALSE(document.Dirty());
}

TEST_F(SceneDocumentTest, AnIdleFrameOfTheEditSessionMovesNothing) {
    auto document = makeDocument();
    document.Open(writeScene("box.scene.json"));
    document.Track();
    const auto revision = document.Session().GetWorld().Revision();

    for(int i = 0; i < 3; ++i) {
        document.Session().Frame(1.0 / 120.0);
        document.Track();
    }

    EXPECT_EQ(document.Session().GetWorld().Revision(), revision);
    EXPECT_FALSE(document.Dirty());
}

TEST_F(SceneDocumentTest, SaveAsMovesThePathOnlyWhenTheWriteSucceeds) {
    auto document = makeDocument();
    const auto file = writeScene("box.scene.json");
    document.Open(file);
    moveBox(document.Session(), 2.0f);
    document.Track();

    const auto failed = document.SaveAs(folder / "missing" / "copy.json");
    EXPECT_FALSE(failed.has_value());
    EXPECT_EQ(document.Path(), file);
    EXPECT_TRUE(document.Dirty());
    auto saved = document.LoadSaved();
    ASSERT_TRUE(saved.has_value());
    auto& savedWorld = saved->session->GetWorld();
    EXPECT_EQ(
        savedWorld.LocalTransform(actorNamed(savedWorld, "box")).position.x,
        0.0f
    );

    const auto copy = folder / "copy.scene.json";
    EXPECT_TRUE(document.SaveAs(copy).has_value());
    EXPECT_EQ(document.Path(), copy);
    EXPECT_FALSE(document.Dirty());
    EXPECT_EQ(
        readFileAsString(copy),
        saveSceneText(document.Session().GetWorld())
    );
}

TEST_F(SceneDocumentTest, SaveAsRefusesAnotherExistingFileUnlessOverwrite) {
    auto document = makeDocument();
    const auto file = writeScene("box.scene.json");
    document.Open(file);
    moveBox(document.Session(), 2.0f);
    document.Track();
    const auto other = writeScene("other.scene.json");
    const auto otherBytes = readFileAsString(other);

    EXPECT_FALSE(document.WouldOverwrite(file));
    EXPECT_TRUE(document.WouldOverwrite(other));
    EXPECT_FALSE(document.WouldOverwrite(folder / "fresh.scene.json"));

    const auto refused = document.SaveAs(other);
    ASSERT_FALSE(refused.has_value());
    EXPECT_NE(refused.error().find("overwrite"), Str::npos);
    EXPECT_EQ(document.Path(), file);
    EXPECT_TRUE(document.Dirty());
    EXPECT_EQ(readFileAsString(other), otherBytes);

    EXPECT_TRUE(document.SaveAs(other, true).has_value());
    EXPECT_EQ(document.Path(), other);
    EXPECT_FALSE(document.Dirty());
    EXPECT_EQ(
        readFileAsString(other),
        saveSceneText(document.Session().GetWorld())
    );
}

TEST_F(SceneDocumentTest, SaveAsToTheOpenPathNeverAsks) {
    auto document = makeDocument();
    const auto file = writeScene("box.scene.json");
    document.Open(file);
    moveBox(document.Session(), 2.0f);
    document.Track();

    EXPECT_TRUE(document.SaveAs(folder / "." / "box.scene.json").has_value());
    EXPECT_FALSE(document.Dirty());
}

TEST_F(SceneDocumentTest, LoadSavedReturnsWhatWasSavedEvenWithTheFileGone) {
    auto document = makeDocument();
    const auto file = writeScene("box.scene.json");
    document.Open(file);
    moveBox(document.Session(), 2.0f);
    ASSERT_TRUE(document.Save().has_value());
    std::filesystem::remove(file);
    moveBox(document.Session(), 5.0f);
    document.Track();
    ASSERT_TRUE(document.Dirty());

    auto saved = document.LoadSaved();
    ASSERT_TRUE(saved.has_value());
    auto& world = saved->session->GetWorld();
    EXPECT_EQ(world.LocalTransform(actorNamed(world, "box")).position.x, 2.0f);
    EXPECT_TRUE(document.Dirty());
}

TEST_F(SceneDocumentTest, AdoptHandsBackTheOldSessionAndStartsClean) {
    auto document = makeDocument();
    document.Open(writeScene("box.scene.json"));
    moveBox(document.Session(), 2.0f);
    document.Track();
    ASSERT_TRUE(document.Dirty());
    const auto* old = &document.Session();

    const auto other = writeScene("other.scene.json");
    auto loaded = document.Load(other);
    ASSERT_TRUE(loaded.has_value());
    const auto* incoming = loaded->session.get();
    auto returned = document.Adopt(std::move(*loaded), other);

    EXPECT_EQ(returned.get(), old);
    EXPECT_EQ(&document.Session(), incoming);
    EXPECT_EQ(document.Path(), other);
    EXPECT_FALSE(document.Dirty());
    document.Track();
    document.Track();
    EXPECT_FALSE(document.Dirty());
}
