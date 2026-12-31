#pragma once

#include "WorldEditor.hpp"

struct ImDrawList;

namespace Crowy
{
    // what of the overlay is drawn
    struct OverlayShow {
        bool gizmo = true;
    };

    // what the editor shows over a view whose top-left is `origin` in window
    // points: an icon for each actor with no mesh (a camera, a light or an
    // empty actor), the selection, the gizmo.
    // `draw` is the view's own window list, so windows above it cover it.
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
