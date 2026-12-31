#pragma once

#include <variant>

#include "KeyCode.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct KeyInput {
        KeyCode key = KeyCode::Unknown;
        bool down = false;
    };

    struct ButtonInput {
        MouseButton button = MouseButton::Unknown;
        bool down = false;
    };

    struct MoveInput {
        Vec2 by{0.0f, 0.0f};
    };

    // window points from the top-left
    struct MoveToInput {
        Vec2 at{0.0f, 0.0f};
    };

    // notches, positive away from the user
    struct WheelInput {
        f32 notches = 0.0f;
    };

    using InputEvent =
        std::variant<KeyInput, ButtonInput, MoveInput, MoveToInput, WheelInput>;

    struct InputStatus {
        bool relativeMouse = false;
        bool uiHasMouse = false;
        bool uiHasKeyboard = false;
    };
}
