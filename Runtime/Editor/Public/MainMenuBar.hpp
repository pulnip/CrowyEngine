#pragma once

#include <functional>

namespace Crowy
{
    class MainMenuBar {
    public:
        struct Actions {
            std::function<void()> save;
            std::function<void()> saveAs;
        };

        void Draw(const Actions& actions) const;
    };
}
