#pragma once

#include "Primitives.hpp"

namespace Crowy
{
    namespace PanelTitle
    {
        inline constexpr CStr Hierarchy = "Hierarchy";
        inline constexpr CStr Inspector = "Inspector";
        inline constexpr CStr Project = "Project";
        inline constexpr CStr Console = "Console";
        inline constexpr CStr Viewport = "Viewport";
    }

    // Submits the dock space over the work area, building the default layout
    // when none is saved. Hidden, it is only kept alive.
    void submitDockSpace(bool visible);
}
