#pragma once

#include "Primitives.hpp"
#include "WorldSession.hpp"

namespace Crowy
{
    class GameSession: public WorldSession {
    private:
        f64 timeScale = 1.0;
        bool paused = false;

    public:
        explicit GameSession(RAII<RenderSession> render);

        void SetTimeScale(f64 scale) noexcept { timeScale = scale; }
        f64 TimeScale() const noexcept { return timeScale; }
        void SetPaused(bool pause) noexcept { paused = pause; }
        bool Paused() const noexcept { return paused; }

        void Frame(f64 realSeconds) override;
    };
}
