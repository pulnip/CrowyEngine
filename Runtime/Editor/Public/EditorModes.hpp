#pragma once

#include <bitset>

#include "EnumUtil.hpp"
#include "KeyCode.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    // Explore: the viewport fills the window and the mouse turns the camera.
    // Peek: Alt held, the camera still and the cursor on the image. Panel:
    // the dock, with the UI holding the mouse and the keyboard except over
    // the Scene tab's image.
    enum class EditorMode : u8 { Explore, Peek, Panel };

    // clang-format off
    CROWY_ENUM_BEGIN(EditorMode)
        CROWY_ENUM_VALUE(Explore)
        CROWY_ENUM_VALUE(Peek)
        CROWY_ENUM_VALUE(Panel)
    CROWY_ENUM_END()
    // clang-format on

    // what a mode asks of a frame
    struct ModeWants {
        bool relativeMouse = false;
        bool panels = false;
        bool uiHasMouse = false;
        bool uiHasKeyboard = false;
        bool gizmo = false;
        // the Scene tab's image takes the mouse where the cursor is on it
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

    // who holds the mouse and the keyboard on the frame after
    struct UiCapture {
        bool mouse = false;
        bool keyboard = false;
    };

    // `imageHot`: the cursor is on the image with nothing over it, or a press
    // on it is held. `imageHeld`: a press on the image is held.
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

    // The one priority of Esc: a held handle is cancelled in any mode; else
    // Explore and Peek enter Panel with the selection kept; else Panel clears
    // a selection, or is left when there is none.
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

    // what a change of mode asks of the caller
    struct Transition {
        bool changed = false;
        // the mouse's hold ends as a release
        bool releaseHold = false;
        // the frame's mouse and key edges are spent: the new mode must not
        // act on the one that made the change
        bool consumeEdge = false;
    };

    struct EscapeResult {
        EscapeAction action = EscapeAction::EnterPanel;
        Transition transition;
    };

    class EditorModes {
    private:
        EditorMode mode = EditorMode::Panel;
        // an Alt press brought Peek in, so an Alt let go ends it; a Peek set
        // by hand holds until set otherwise
        bool altHolds = false;

    public:
        EditorMode Mode() const noexcept { return mode; }
        ModeWants Wants() const noexcept { return wantsOf(mode); }

        Transition Enter(EditorMode next) noexcept;
        // the caller acts on `action` unless it is a mode change
        EscapeResult Escape(bool handleHeld, bool selectionPresent) noexcept;
        // each frame: Alt's press this frame and whether it is down now
        Transition PollAlt(bool pressed, bool down) noexcept;
    };

    // Keys held when the mode changed read as up until they are let go, so a
    // key that was for the last mode does not act in the next.
    class HeldKeyMask {
    public:
        using Keys = std::bitset<NUM_KEY>;

    private:
        Keys masked;

    public:
        void Arm(const Keys& held) noexcept { masked = held; }
        // `held`: every key down now; the ones let go leave the mask
        const Keys& Update(const Keys& held) noexcept {
            masked &= held;

            return masked;
        }
    };
}
