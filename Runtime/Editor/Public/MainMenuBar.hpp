#pragma once

#include <functional>

namespace Crowy
{
    // The main menu bar, whose height the dock space leaves out.
    class MainMenuBar {
    public:
        struct Actions {
            std::function<void()> save;
            std::function<void()> saveAs;
        };

        void Draw(const Actions& actions) const;
    };
}
