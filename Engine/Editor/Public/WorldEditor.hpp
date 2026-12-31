#pragma once

#include <optional>
#include <vector>

#include "CommandPort.hpp"
#include "EditorCamera.hpp"
#include "EditorGizmo.hpp"
#include "EditorPick.hpp"
#include "PrimitiveActors.hpp"
#include "World.hpp"

namespace Crowy
{
    struct ActorSection {
        Str label;
        PropertyTarget target;
    };

    // viewport points, EditorNoPick where a handle is not shown
    struct GizmoAims {
        Vec2 pivot = EditorNoPick;
        f32 length = 0.0f;
        GizmoAim moveX;
        GizmoAim moveY;
        GizmoAim moveZ;
        GizmoAim ring;
        GizmoAim ringX;
        GizmoAim ringZ;
        GizmoAim scaleX;
        GizmoAim scaleY;
        GizmoAim scaleZ;
    };

    // Sync applies what a write changed, and reverts what it cannot apply.
    struct WorldEditorState {
        Str selected;
        // viewport points; a write acts, then reads back as EditorNoPick
        Vec2 pickAt = EditorNoPick;
        Vec2 grab = EditorNoPick;
        Vec2 drag = EditorNoPick;
        GizmoHandle handle = GizmoHandle::None;
        bool snap = false;
        bool cancel = false;
        Str status;
    };

    class WorldEditor {
    public:
        static constexpr CStr StateTarget = "editor";
        static constexpr CStr GizmoTarget = "gizmo";
        // a component's is "selection.<label>"
        static constexpr CStr SelectionTarget = "selection";
        // viewport points
        static constexpr f32 MarkerRadius = 8.0f;

    private:
        struct GizmoHold {
            GizmoDrag drag;
            Transform start;
        };

        World& world;
        const RenderScene& scene;
        const EditorCamera& camera;
        const PrimitiveActors& primitives;
        CommandPort* port;
        WorldEditorState state;
        WorldEditorState applied;
        std::optional<ActorId> selection;
        // empty while it takes changes
        Str readOnlyReason;
        std::optional<Vec2> viewport;
        std::vector<ActorSection> sections;
        std::optional<GizmoHold> hold;
        GizmoAims aims;
        bool selectionChanged = false;
        bool inspectorDirty = false;
        mutable std::vector<const MeshData*> meshes;
        // after everything their callbacks reach
        PortExposures exposures;
        PortExposures selectionExposures;

    public:
        ~WorldEditor() = default;
        CROWY_DECLARE_PINNED(WorldEditor)

        // the World must provide PrimitiveActors; a null port exposes nothing
        WorldEditor(
            World& world,
            const RenderScene& scene,
            const EditorCamera& camera,
            CommandPort* port = nullptr
        );

        void Sync();
        // nullopt while no view shows
        void Update(std::optional<Vec2> viewSize);
        void Select(std::optional<ActorId> actor);
        void PickAt(Vec2 point);
        // what PickAt would select, without selecting it
        std::optional<ActorId> ActorAt(Vec2 point) const;
        // whether a handle took the press
        bool Grab(Vec2 point);
        void DragTo(Vec2 point, bool snap);
        void Release();
        void Cancel();
        void Report(Str status);
        // the selection's targets and the gizmo refuse changes with it; empty
        // lifts it, and selecting stays
        void SetReadOnly(Str reason);

        Str DisplayName(ActorId actor) const;
        std::optional<GizmoLayout> SelectionGizmo() const;
        // the actors with no mesh to click
        std::vector<ActorId> MarkedActors() const;
        bool TakeSelectionChanged() noexcept;
        bool TakeInspectorDirty() noexcept;

        std::optional<ActorId> Selection() const noexcept { return selection; }
        const std::vector<ActorSection>& Sections() const noexcept {
            return sections;
        }
        GizmoHandle Held() const noexcept {
            return hold ? hold->drag.handle : GizmoHandle::None;
        }
        const GizmoAims& Gizmo() const noexcept { return aims; }
        WorldEditorState& State() noexcept { return state; }

    private:
        bool inView(Vec2 point) const;
        MeshList meshesOf(PrimitiveHandle primitive) const;
        std::optional<ActorId> markerAt(Vec2 point) const;
        void select(std::optional<ActorId> actor);
        PropertyTarget guarded(PropertyTarget target);
        void refuseGizmoWrites();
        bool applySelected();
        void applyPickAt();
        void applyGrab();
        void applyDrag();
        void applyHandle();
        void applyCancel();
        void release();
        void refreshGizmo();
    };
}
