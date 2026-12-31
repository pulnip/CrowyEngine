#pragma once

#include <SDL3/SDL_events.h>

#include "InputEvent.hpp"
#include "InputProvider.hpp"

namespace Crowy
{
    struct InputGate {
        bool mouse = false;
        bool keyboard = false;
    };

    class SDLInputProvider final: public InputProvider {
    private:
        std::bitset<NUM_KEY> keyHeldState;
        std::bitset<NUM_MOUSE_BUTTON> mouseHeldState;
        InputGate gate;

        bool ownsCursor = true;
        bool relative = false;

    public:
        explicit SDLInputProvider(bool ownsCursor = true);
        ~SDLInputProvider();

        bool IsKeyDown(KeyCode) const noexcept override;
        bool IsKeyDownUngated(KeyCode) const noexcept override;

        bool IsKeyDown(MouseButton) const noexcept override;

        // call before the frame's events
        void NewFrame(InputGate gate = {}) noexcept;

        void Reset() noexcept {
            InputProvider::ConsumeEdge();

            keyHeldState.reset();
            mouseHeldState.reset();
        }

        void SetRelativeMouse(
            SDL_Window* window,
            bool relative,
            bool restore = true
        ) noexcept;
        bool IsRelativeMouse() const noexcept { return relative; }
        const InputGate& Gate() const noexcept { return gate; }
        // SDL releases the keys, but the buttons only once the window is
        // focused again
        void OnFocusLost(SDL_Window* window) noexcept;

        SDL_Event Synthesize(
            const InputEvent& input,
            SDL_WindowID window
        ) const noexcept;

        void OnPlatformEvent(const SDL_KeyboardEvent& event) noexcept;
        void OnPlatformEvent(const SDL_MouseMotionEvent& event) noexcept;
        void OnPlatformEvent(const SDL_MouseButtonEvent& event) noexcept;
        void OnPlatformEvent(const SDL_MouseWheelEvent& event) noexcept;
    };
}
