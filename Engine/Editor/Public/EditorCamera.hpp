#pragma once

#include <bitset>
#include <optional>

#include "Camera.hpp"
#include "Geometry/Projection.hpp"
#include "KeyCode.hpp"
#include "LinearAlgebra.hpp"
#include "Primitives.hpp"
#include "RenderCamera.hpp"

namespace Crowy
{
    // yaw clockwise from +Z, positive pitch looks down
    struct EditorCut {
        Str name;
        Vec3 position{};
        f32 yaw = 0.0f;
        f32 pitch = 0.0f;
        CameraLens lens;

        bool operator==(const EditorCut&) const = default;
    };

    // the cut that looks where a snapshot's camera does, upright
    EditorCut editorCutOf(const CameraSnapshot& snapshot);

    class EditorCamera final: public Camera {
    public:
        Vec3 position{};
        f32 yaw = 0.0f;
        f32 pitch = 0.0f;
        CameraLens lens;
        f32 moveSpeed = 15.0f;
        f32 lookSensitivity = 0.003f;

    private:
        Vec3 moveInput{};
        bool fast = false;
        bool moved = false;
        Mat4 view = unitMat();
        std::optional<MouseButton> lookButton = MouseButton::RButton;
        std::bitset<NUM_KEY> ignoredKeys;

    public:
        explicit EditorCamera(const EditorCut& cut) noexcept;

        void PollInput(const InputProvider& input) override;
        // the fly and the speed keys alone, with no look
        void PollKeys(const InputProvider& input);
        void Update(f64 deltaTime) override;

        Vec3 Position() const noexcept override { return position; }
        Mat4 View() const noexcept override { return view; }
        Mat4 Projection(f32 aspect) const noexcept override;

        // the button a look needs held; none turns with the mouse alone
        void SetLookButton(std::optional<MouseButton> button) noexcept {
            lookButton = button;
        }
        // keys the fly and the speed keys read as up
        void SetIgnoredKeys(const std::bitset<NUM_KEY>& keys) noexcept {
            ignoredKeys = keys;
        }
        // the fly stops until the next poll
        void Halt() noexcept { moveInput = zeros(); }
        void Snap(const EditorCut& cut) noexcept;
        void RecomputeView() noexcept;
        Vec4 Rotation() const noexcept;
        Vec3 Forward() const noexcept;
        bool TakeMoved() noexcept;
    };
}
