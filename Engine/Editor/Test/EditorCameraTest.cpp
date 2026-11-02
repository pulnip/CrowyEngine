#include <bitset>
#include <numbers>

#include <gtest/gtest.h>

#include "EditorCamera.hpp"
#include "InputProvider.hpp"
#include "LinearAlgebra.hpp"

using namespace Crowy;

namespace
{
    class HeldInput final: public InputProvider {
    private:
        std::bitset<NUM_KEY> keys;
        bool rightButton = false;

    public:
        bool IsKeyDown(KeyCode key) const noexcept override {
            return keys.test(static_cast<usize>(key));
        }
        bool IsKeyDown(MouseButton button) const noexcept override {
            return rightButton && button == MouseButton::RButton;
        }

        void Hold(KeyCode key) { keys.set(static_cast<usize>(key)); }
        void HoldRightButton() { rightButton = true; }
        void MoveMouse(Vec2 by) { SetMouseMotion(GetMousePos() + by, by); }
    };

    const EditorCut Level{.name = "level"};
}

TEST(EditorCut, ALookTurnedFromACameraSnapshotComesBackAsTheSameCut) {
    const EditorCut yawed{
        .name = "scene",
        .position = {1.0f, 2.0f, -3.0f},
        .yaw = 2.5f,
        .pitch = -0.4f,
        .lens = {.fovY = 0.9f, .nearZ = 0.2f, .farZ = 80.0f}
    };
    const EditorCamera camera{yawed};

    const auto cut = editorCutOf(
        CameraSnapshot{
            .view = camera.View(),
            .position = camera.Position(),
            .fovY = yawed.lens.fovY,
            .nearZ = yawed.lens.nearZ,
            .farZ = yawed.lens.farZ
        }
    );

    EXPECT_EQ(cut.name, "scene");
    EXPECT_EQ(cut.position, yawed.position);
    EXPECT_NEAR(cut.yaw, yawed.yaw, 1e-5f);
    EXPECT_NEAR(cut.pitch, yawed.pitch, 1e-5f);
    EXPECT_EQ(cut.lens.fovY, yawed.lens.fovY);
    EXPECT_EQ(cut.lens.nearZ, yawed.lens.nearZ);
    EXPECT_EQ(cut.lens.farZ, yawed.lens.farZ);
}

TEST(EditorCamera, ALookNeedsRightButtonHeldUnlessTheCallerSetsNoButton) {
    HeldInput motion;
    motion.MoveMouse({100.0f, 0.0f});
    EditorCamera byDefault{Level};
    EditorCamera buttonless{Level};
    buttonless.SetLookButton(std::nullopt);

    byDefault.PollInput(motion);
    buttonless.PollInput(motion);

    EXPECT_EQ(byDefault.yaw, 0.0f);
    EXPECT_NEAR(buttonless.yaw, 100.0f * buttonless.lookSensitivity, 1e-6f);

    motion.HoldRightButton();
    byDefault.PollInput(motion);
    EXPECT_NEAR(byDefault.yaw, 100.0f * byDefault.lookSensitivity, 1e-6f);
}

TEST(EditorCamera, AnIgnoredKeyDoesNotFlyTheCamera) {
    HeldInput held;
    held.Hold(KeyCode::W);
    EditorCamera camera{Level};
    std::bitset<NUM_KEY> ignored;
    ignored.set(static_cast<usize>(KeyCode::W));
    camera.SetIgnoredKeys(ignored);

    camera.PollInput(held);
    camera.Update(1.0);
    EXPECT_EQ(camera.position, zeros());

    camera.SetIgnoredKeys({});
    camera.PollInput(held);
    camera.Update(1.0);
    EXPECT_GT(camera.position.z, 0.0f);
}

TEST(EditorCamera, AnOrthographicLookStraightDownKeepsNorthUp) {
    EditorCamera camera{EditorCut{
        .name = "plan",
        .position = {0.0f, 100.0f, 0.0f},
        .pitch = std::numbers::pi_v<f32> / 2,
        .lens = {
            .nearZ = 0.3f,
            .farZ = 200.0f,
            .orthographic = true,
            .orthoHalfHeight = 52.0f
        }
    }};

    const auto clip = camera.Projection(1.0f) * camera.View() *
                      toVec4(Vec3{0.0f, 0.0f, 52.0f}, 1.0f);

    EXPECT_NEAR(clip.y / clip.w, 1.0f, 1e-4f);
    EXPECT_NEAR(clip.x / clip.w, 0.0f, 1e-4f);
}
