#pragma once

#include <bitset>

#include "KeyCode.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    // What the devices did, whatever the UI took: held state, the edges of
    // the frame, and the mouse.
    class RawInput {
    private:
        std::bitset<NUM_KEY> keyDown;
        std::bitset<NUM_KEY> keyPressed;
        std::bitset<NUM_KEY> keyReleased;

        std::bitset<NUM_MOUSE_BUTTON> buttonDown;
        std::bitset<NUM_MOUSE_BUTTON> buttonPressed;
        std::bitset<NUM_MOUSE_BUTTON> buttonReleased;

        Vec2 pos;
        Vec2 dpos{0.0f, 0.0f};
        f32 wheel = 0.0f;

        friend class InputProvider;

    public:
        bool IsDown(KeyCode keyCode) const noexcept {
            return keyDown.test(static_cast<usize>(keyCode));
        }
        bool IsPressed(KeyCode keyCode) const noexcept {
            return keyPressed.test(static_cast<usize>(keyCode));
        }
        bool IsReleased(KeyCode keyCode) const noexcept {
            return keyReleased.test(static_cast<usize>(keyCode));
        }

        bool IsDown(MouseButton button) const noexcept {
            return buttonDown.test(static_cast<usize>(button));
        }
        bool IsPressed(MouseButton button) const noexcept {
            return buttonPressed.test(static_cast<usize>(button));
        }
        bool IsReleased(MouseButton button) const noexcept {
            return buttonReleased.test(static_cast<usize>(button));
        }

        Vec2 GetMousePos() const noexcept { return pos; }
        Vec2 GetMouseDPos() const noexcept { return dpos; }
        f32 GetMouseWheel() const noexcept { return wheel; }
    };

    class InputProvider {
    private:
        RawInput raw;

        std::bitset<NUM_KEY> pressedState;
        std::bitset<NUM_KEY> releasedState;

        struct MouseState {
            Vec2 dpos{0.0f, 0.0f};
            // notches this frame, positive away from the user
            f32 wheel = 0.0f;

            std::bitset<NUM_MOUSE_BUTTON> pressedState;
            std::bitset<NUM_MOUSE_BUTTON> releasedState;
        } mouse;

    public:
        CROWY_DECLARE_INTERFACE(InputProvider)

        // Call After All Event Process Done
        virtual bool IsKeyDown(KeyCode) const noexcept = 0;

        bool IsKeyPressed(KeyCode keyCode) const noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            return pressedState.test(ordKey);
        }
        bool IsKeyReleased(KeyCode keyCode) const noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            return releasedState.test(ordKey);
        }

        // The reads of a key the UI may be holding back: held, and a press
        // this frame, whatever the UI took. A provider with no gate has no
        // difference to show.
        virtual bool IsKeyDownUngated(KeyCode keyCode) const noexcept {
            return IsKeyDown(keyCode);
        }
        bool IsKeyPressedUngated(KeyCode keyCode) const noexcept {
            return raw.IsPressed(keyCode);
        }

        virtual bool IsKeyDown(MouseButton) const noexcept = 0;

        bool IsKeyPressed(MouseButton button) const noexcept {
            auto ordKey = static_cast<usize>(button);

            return mouse.pressedState.test(ordKey);
        }
        bool IsKeyReleased(MouseButton button) const noexcept {
            auto ordKey = static_cast<usize>(button);

            return mouse.releasedState.test(ordKey);
        }

        // the devices' own state, which the UI's hold on them does not touch
        const RawInput& Raw() const noexcept { return raw; }

        Vec2 GetMousePos() const noexcept { return raw.pos; }
        Vec2 GetMouseDPos() const noexcept { return mouse.dpos; }
        f32 GetMouseWheel() const noexcept { return mouse.wheel; }

    protected:
        void ConsumeEdge() noexcept {
            pressedState.reset();
            releasedState.reset();
            raw.keyPressed.reset();
            raw.keyReleased.reset();

            mouse.pressedState.reset();
            mouse.releasedState.reset();
            mouse.wheel = 0.0f;
            raw.buttonPressed.reset();
            raw.buttonReleased.reset();
            raw.wheel = 0.0f;
        }
        void ClearHeld() noexcept {
            raw.keyDown.reset();
            ClearButtonsDown();
        }
        void ClearButtonsDown() noexcept { raw.buttonDown.reset(); }

        void PressKey(KeyCode keyCode) noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            pressedState.set(ordKey);
            PressKeyBehindGate(keyCode);
        }
        // a press the UI took: only the raw read sees it
        void PressKeyBehindGate(KeyCode keyCode) noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            raw.keyPressed.set(ordKey);
            raw.keyDown.set(ordKey);
        }
        void ReleaseKey(KeyCode keyCode) noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            releasedState.set(ordKey);
            ReleaseKeyBehindGate(keyCode);
        }
        void ReleaseKeyBehindGate(KeyCode keyCode) noexcept {
            auto ordKey = static_cast<usize>(keyCode);

            raw.keyReleased.set(ordKey);
            raw.keyDown.reset(ordKey);
        }

        void PressKey(MouseButton button) noexcept {
            auto ordKey = static_cast<usize>(button);

            mouse.pressedState.set(ordKey);
            PressKeyBehindGate(button);
        }
        void PressKeyBehindGate(MouseButton button) noexcept {
            auto ordKey = static_cast<usize>(button);

            raw.buttonPressed.set(ordKey);
            raw.buttonDown.set(ordKey);
        }
        void ReleaseKey(MouseButton button) noexcept {
            auto ordKey = static_cast<usize>(button);

            mouse.releasedState.set(ordKey);
            ReleaseKeyBehindGate(button);
        }
        void ReleaseKeyBehindGate(MouseButton button) noexcept {
            auto ordKey = static_cast<usize>(button);

            raw.buttonReleased.set(ordKey);
            raw.buttonDown.reset(ordKey);
        }

        void AddMouseWheel(f32 notches) noexcept {
            mouse.wheel += notches;
            raw.wheel += notches;
        }
        void AddMouseWheelBehindGate(f32 notches) noexcept {
            raw.wheel += notches;
        }

        void SetCurrentMousePos(Vec2 pos) noexcept {
            SetMouseMotion(pos, pos - raw.pos);
        }
        // the motion a frame reports, apart from where the mouse ended up
        void SetMouseMotion(Vec2 pos, Vec2 dpos) noexcept {
            mouse.dpos = dpos;
            raw.dpos = dpos;
            raw.pos = pos;
        }
        void SetMousePos(Vec2 pos) noexcept { raw.pos = pos; }
        void AddMouseMotion(Vec2 delta) noexcept {
            mouse.dpos = mouse.dpos + delta;
            raw.dpos = raw.dpos + delta;
        }
        void AddMouseMotionBehindGate(Vec2 delta) noexcept {
            raw.dpos = raw.dpos + delta;
        }
    };
}
