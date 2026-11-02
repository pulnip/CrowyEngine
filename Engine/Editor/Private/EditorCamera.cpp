#include "EditorCamera.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

#include "ClassRegistry.hpp"
#include "InputProvider.hpp"

namespace Crowy
{
    namespace
    {
        constexpr f32 MaxPitch = std::numbers::pi_v<f32> / 2 - 0.01f;
    }

    EditorCut editorCutOf(const CameraSnapshot& snapshot) {
        const auto forward = static_cast<Vec3>(inverseRigid(snapshot.view)[2]);

        return EditorCut{
            .name = "scene",
            .position = snapshot.position,
            .yaw = std::atan2(forward.x, forward.z),
            .pitch = std::asin(std::clamp(-forward.y, -1.0f, 1.0f)),
            .lens = {
                .fovY = snapshot.fovY,
                .nearZ = snapshot.nearZ,
                .farZ = snapshot.farZ
            }
        };
    }

    EditorCamera::EditorCamera(const EditorCut& cut) noexcept {
        Snap(cut);
    }

    void EditorCamera::PollInput(const InputProvider& input) {
        if(!lookButton || input.IsKeyDown(*lookButton)) {
            const auto delta = input.GetMouseDPos();
            if(delta.x != 0.0f || delta.y != 0.0f) {
                yaw += delta.x * lookSensitivity;
                pitch = std::clamp(
                    pitch + delta.y * lookSensitivity,
                    -MaxPitch,
                    MaxPitch
                );
                moved = true;
                RecomputeView();
            }
        }

        PollKeys(input);
    }

    void EditorCamera::PollKeys(const InputProvider& input) {
        const auto down = [&](KeyCode key) {
            return !ignoredKeys.test(static_cast<usize>(key)) &&
                   input.IsKeyDown(key);
        };
        const auto axis = [&](KeyCode positive, KeyCode negative) {
            return (down(positive) ? 1.0f : 0.0f) -
                   (down(negative) ? 1.0f : 0.0f);
        };
        moveInput = Vec3{
            axis(KeyCode::D, KeyCode::A),
            axis(KeyCode::E, KeyCode::Q),
            axis(KeyCode::W, KeyCode::S)
        };
        fast = down(KeyCode::Shift);
    }

    void EditorCamera::Update(f64 deltaTime) {
        if(moveInput == zeros())
            return;

        const auto rotation = rotateMat(Rotation());
        const auto right = static_cast<Vec3>(rotation[0]);
        const auto forward = static_cast<Vec3>(rotation[2]);
        const auto direction = normalize(
            right * moveInput.x + unitY() * moveInput.y + forward * moveInput.z
        );
        const auto speed = moveSpeed * (fast ? 4.0f : 1.0f);

        position = position + direction * (speed * static_cast<f32>(deltaTime));
        moved = true;
        RecomputeView();
    }

    Mat4 EditorCamera::Projection(f32 aspect) const noexcept {
        return projectionOf(lens, aspect);
    }

    void EditorCamera::Snap(const EditorCut& cut) noexcept {
        position = cut.position;
        yaw = cut.yaw;
        pitch = cut.pitch;
        lens = cut.lens;
        moveInput = zeros();
        RecomputeView();
    }

    void EditorCamera::RecomputeView() noexcept {
        view = viewMat(position, Rotation());
    }

    Vec4 EditorCamera::Rotation() const noexcept {
        return quat(rotateY(yaw), rotateX(pitch));
    }

    Vec3 EditorCamera::Forward() const noexcept {
        return static_cast<Vec3>(rotateMat(Rotation())[2]);
    }

    bool EditorCamera::TakeMoved() noexcept {
        return std::exchange(moved, false);
    }

    // clang-format off
    CROWY_STRUCT(EditorCamera)
        .AddProperty("position", &EditorCamera::position)
        .AddProperty("yaw", &EditorCamera::yaw)
        .AddProperty("pitch", &EditorCamera::pitch)
        .SetUIRange(-MaxPitch, MaxPitch)
        .AddProperty("fovY", &EditorCamera::lens, &CameraLens::fovY)
        .SetUIRange(0.2f, 2.4f)
        .AddProperty("orthographic", &EditorCamera::lens, &CameraLens::orthographic)
        .AddProperty("orthoHalfHeight", &EditorCamera::lens, &CameraLens::orthoHalfHeight)
        .AddProperty("nearZ", &EditorCamera::lens, &CameraLens::nearZ)
    CROWY_STRUCT_END(EditorCamera)
    // clang-format on
}
