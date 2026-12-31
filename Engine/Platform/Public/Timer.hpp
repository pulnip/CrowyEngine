#pragma once

#include <chrono>

#include "Primitives.hpp"

namespace Crowy
{
    class Timer {
    public:
        using Duration = std::chrono::high_resolution_clock::duration;

    private:
        using Clock = std::chrono::high_resolution_clock;
        using TimePoint = std::chrono::time_point<Clock, Duration>;

        TimePoint lastPoint;

        Duration deltaTime = Duration(0);
        Duration elapsedTime = Duration(0);

    public:
        Timer() noexcept;
        ~Timer() = default;

        void NewFrame() noexcept;
        void Step(Duration step) noexcept;
        void Rebase() noexcept;

        f64 GetDeltaTime() const noexcept;
        f64 GetElapsedTime() const noexcept;
    };
}
