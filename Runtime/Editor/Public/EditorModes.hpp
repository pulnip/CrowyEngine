#pragma once

#include <bitset>

#include "EnumUtil.hpp"
#include "KeyCode.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // Explore: the mouse turns the camera. Peek: Alt held, the camera still and
    // the cursor free. Panel: the dock, with the UI holding the input except
    // over the image.
    enum class EditorMode : u8 { Explore, Peek, Panel };

    // clang-format off
    CROWY_ENUM_BEGIN(EditorMode)
        CROWY_ENUM_VALUE(Explore)
        CROWY_ENUM_VALUE(Peek)
        CROWY_ENUM_VALUE(Panel)
    CROWY_ENUM_END()
    // clang-format on

    struct ModeWants {
        bool relativeMouse = false;
        bool panels = false;
        bool uiHasMouse = false;
        bool uiHasKeyboard = false;
        bool gizmo = false;
        bool imageMouse = false;
    };

    [[nodiscard]] inline constexpr ModeWants wantsOf(EditorMode mode) {
        using enum EditorMode;

        switch(mode) {
        case Explore:
            return {.relativeMouse = true};
        case Peek:
            return {.gizmo = true};
        case Panel:
            return {
                .panels = true,
                .uiHasMouse = true,
                .uiHasKeyboard = true,
                .gizmo = true,
                .imageMouse = true
            };
        }
        return {};
    }

    // on the frame after
    struct UiCapture {
        bool mouse = false;
        bool keyboard = false;
    };

    // `imageHot`: under the cursor with nothing over it, or held by a press
    [[nodiscard]] inline constexpr UiCapture captureOf(
        const ModeWants& wants,
        bool imageHot,
        bool imageHeld
    ) {
        return {
            .mouse = wants.uiHasMouse && !(wants.imageMouse && imageHot),
            .keyboard = wants.uiHasKeyboard && !(wants.imageMouse && imageHeld)
        };
    }

    enum class EscapeAction : u8 {
        CancelHandle,
        ClearSelection,
        EnterPanel,
        LeavePanel
    };

    // clang-format off
    CROWY_ENUM_BEGIN(EscapeAction)
        CROWY_ENUM_VALUE(CancelHandle)
        CROWY_ENUM_VALUE(ClearSelection)
        CROWY_ENUM_VALUE(EnterPanel)
        CROWY_ENUM_VALUE(LeavePanel)
    CROWY_ENUM_END()
    // clang-format on

    [[nodiscard]] inline constexpr EscapeAction escapeActionOf(
        bool handleHeld,
        bool selectionPresent,
        EditorMode mode
    ) {
        using enum EscapeAction;

        if(handleHeld)
            return CancelHandle;
        if(mode != EditorMode::Panel)
            return EnterPanel;

        return selectionPresent ? ClearSelection : LeavePanel;
    }

    struct Transition {
        bool changed = false;
        // the mouse's hold ends as a release
        bool releaseHold = false;
        // the new mode must not act on the edge that made the change
        bool consumeEdge = false;
    };

    struct EscapeResult {
        EscapeAction action = EscapeAction::EnterPanel;
        Transition transition;
    };

    class EditorModes {
    private:
        EditorMode mode = EditorMode::Panel;
        // an Alt let go ends a Peek that an Alt press began, and no other
        bool altHolds = false;

    public:
        EditorMode Mode() const noexcept { return mode; }
        ModeWants Wants() const noexcept { return wantsOf(mode); }

        Transition Enter(EditorMode next) noexcept;
        // the caller acts on `action` unless it is a mode change
        EscapeResult Escape(bool handleHeld, bool selectionPresent) noexcept;
        Transition PollAlt(bool pressed, bool down) noexcept;
    };

    // Keys held when the mode changed read as up until they are let go.
    class HeldKeyMask {
    public:
        using Keys = std::bitset<NUM_KEY>;

    private:
        Keys masked;

    public:
        void Arm(const Keys& held) noexcept { masked = held; }
        // `held`: every key down now
        const Keys& Update(const Keys& held) noexcept {
            masked &= held;

            return masked;
        }
    };
}
