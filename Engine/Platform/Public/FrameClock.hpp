#pragma once

#include "FrameControl.hpp"
#include "Primitives.hpp"
#include "Timer.hpp"

namespace Crowy
{
    class FrameClock {
    private:
        Timer timer;
        FrameControl control;
        u64 frame = 0;
        bool held = true;
        bool stepped = false;
        bool quitRequested = false;
        bool fixedSteps = false;

    public:
        FrameClock() = default;
        explicit FrameClock(bool fixedSteps) noexcept
            : fixedSteps(fixedSteps) {}

        // false while the loop is held
        bool Advance();
        void BeginFrame(u64 frame) noexcept { this->frame = frame; }
        void Tick() noexcept;
        void RequestQuit() noexcept { quitRequested = true; }

        FrameControl& Control() noexcept { return control; }
        const FrameControl& Control() const noexcept { return control; }
        u64 Frame() const noexcept { return frame; }
        bool QuitRequested() const noexcept { return quitRequested; }
        f64 DeltaTime() const noexcept { return timer.GetDeltaTime(); }
        f64 ElapsedTime() const noexcept { return timer.GetElapsedTime(); }
    };
}
