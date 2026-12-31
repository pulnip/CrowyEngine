#pragma once

#include "WorldEditor.hpp"

struct ImDrawList;

namespace Crowy
{
    struct OverlayShow {
        bool gizmo = true;
    };

    // `origin` is the view's top-left in window points; `draw` is the view's
    // own list, so windows above it cover it
    void drawWorldEditorOverlay(
        const WorldEditor& editor,
        const World& world,
        const RenderScene& scene,
        const EditorCamera& camera,
        ImDrawList& draw,
        Vec2 origin,
        Vec2 size,
        OverlayShow show = {}
    );
}
