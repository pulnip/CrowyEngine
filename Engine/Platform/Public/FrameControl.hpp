#pragma once

#include <optional>

#include "Primitives.hpp"

namespace Crowy
{
    class FrameControl {
    public:
        // Step: a frame of a counted run, which takes a fixed step
        enum class Gate : u8 { Hold, Free, Step };

    private:
        enum class Mode : u8 { Free, Held, Frames, Until };

        Mode mode = Mode::Free;
        // Frames: how many more may begin; Until: the frame to hold after
        u64 target = 0;

    public:
        void Run() noexcept;
        void Hold() noexcept;
        void RunFrames(u64 count) noexcept;
        void RunUntil(u64 frame) noexcept;

        Gate Advance(u64 lastFrame) noexcept;
        bool IsHeld(u64 lastFrame) const noexcept;
        std::optional<u64> HoldAt(u64 lastFrame) const noexcept;
    };
}
