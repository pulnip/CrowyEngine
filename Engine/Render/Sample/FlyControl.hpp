#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    class InputProvider;

    // a held right button turns by the mouse; true when it turned
    bool flyLook(
        const InputProvider& input,
        f32 sensitivity,
        f32& yaw,
        f32& pitch
    );

    // WASD, Space and Shift: x to the right, y up, z forward
    Vec3 flyMoveInput(const InputProvider& input);
    f32 flySpeedScale(const InputProvider& input, f32 scale);

    Vec4 flyRotation(f32 yaw, f32 pitch);
    Vec3 flyMove(
        Vec3 position,
        Vec4 rotation,
        Vec3 moveInput,
        f32 speed,
        f64 seconds
    );

    Transform flyStep(
        const Transform& local,
        f32 yaw,
        f32 pitch,
        Vec3 moveInput,
        f32 speed,
        f64 seconds
    );

    struct CameraLook {
        f32 yaw = 0.0f;
        f32 pitch = 0.0f;
    };

    // input between PollInput and Step, which changes the transform
    class FlyState {
    public:
        CameraLook look;

    private:
        Vec3 moveInput{};
        f32 speedScale = 1.0f;
        bool looked = false;

    public:
        FlyState() = default;

        explicit FlyState(CameraLook look) noexcept
            : look(look) {}

        // true when it turned
        bool PollInput(const InputProvider& input, f32 sensitivity);

        bool Moving() const noexcept;
        Transform Step(
            const Transform& local,
            f32 moveSpeed,
            f64 seconds
        ) const;
    };
}
