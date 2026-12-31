#pragma once

#include <functional>

#include "SessionRequests.hpp"

namespace Crowy
{
    class ToolStrip {
    public:
        struct State {
            ViewTab tab = ViewTab::Scene;
            bool playing = false;
            bool paused = false;
        };

        struct Actions {
            std::function<void(ViewTab)> showTab;
            std::function<void()> play;
            std::function<void()> togglePause;
            std::function<void()> stop;
        };

        void Draw(const State& state, const Actions& actions) const;
    };
}
