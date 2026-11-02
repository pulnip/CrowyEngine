#pragma once

#include "WorldEditor.hpp"

struct ImDrawList;

namespace Crowy
{
    // what the editor shows over a view whose top-left is `origin` in window
    // points: a marker for each actor with no mesh, the selection, the gizmo.
    // `draw` is the view's own window list, so windows above it cover it.
    void drawWorldEditorOverlay(
        const WorldEditor& editor,
        const World& world,
        const RenderScene& scene,
        const EditorCamera& camera,
        ImDrawList& draw,
        Vec2 origin,
        Vec2 size
    );
}
