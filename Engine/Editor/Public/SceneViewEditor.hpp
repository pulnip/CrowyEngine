#pragma once

#include <optional>

#include "CommandPort.hpp"
#include "EditorCamera.hpp"
#include "EulerInspector.hpp"
#include "InputProvider.hpp"
#include "PropertyWalker.hpp"
#include "ViewCamera.hpp"
#include "WorldEditor.hpp"
#include "WorldEditorOverlay.hpp"

struct ImDrawList;

namespace Crowy
{
    struct SceneImage {
        Vec2 origin;
        Vec2 size;
    };

    class SceneViewEditor {
    private:
        World& world;
        const RenderScene& scene;
        EditorCamera camera;
        // before the panel built on its overrides
        EulerInspector eulerInspector;
        WorldEditor editor;
        std::optional<SceneImage> image;
        // the window list the image went into
        ImDrawList* imageDraw = nullptr;
        bool imageHovered = false;
        bool imageHeld = false;
        bool mouseHolds = false;
        // after everything its callback reaches
        PortExposures cameraExposure;

    public:
        ~SceneViewEditor() = default;
        CROWY_DECLARE_PINNED(SceneViewEditor)

        // a null port exposes nothing
        SceneViewEditor(
            World& world,
            RenderScene& scene,
            const EditorCut& cut,
            CommandPort* port
        );

        // whether the cursor hides for a look; the calls below split this one,
        // for a host that separates them
        bool PollInput(const InputProvider& input, bool viewRuns);
        // a held handle is cancelled, else the selection clears
        void Escape();
        // `point` in image points; takes a handle only when `grabs`; nothing
        // without an interactive image
        void PollMouse(const InputProvider& input, Vec2 point, bool grabs);
        // as the button's release would
        void ReleaseHold();
        void PollCamera(const InputProvider& input);
        void PollCameraKeys(const InputProvider& input);
        // until the next PollCamera
        void HaltCamera() noexcept { camera.Halt(); }
        void Update(f64 seconds, ViewCamera& view, bool viewRuns);
        // at the cursor of the window being drawn; only an interactive image
        // takes the mouse and the overlay, any other lets go of what the last
        // one held
        std::optional<SceneImage> DrawImage(
            u64 sceneView,
            Vec2 size,
            bool interactive
        );
        // in a "Scene View" window of its own; returns the window's content
        // size, while it is open
        std::optional<Size2D> DrawWindow(u64 sceneView);
        // whether the selection section needs building again
        bool UpdateOverlay(OverlayShow show = {});
        // none without a selected actor
        std::optional<Widget> SelectionSection(const DirtyCallback& onChange);
        ValueOverrides Overrides() { return eulerInspector.Overrides(); }

        const std::optional<SceneImage>& Image() const noexcept {
            return image;
        }
        ImDrawList* ImageDraw() const noexcept { return imageDraw; }
        // under the cursor with nothing over it, or held by a press
        bool ImageHot() const noexcept { return imageHovered || imageHeld; }
        bool ImageHeld() const noexcept { return imageHeld; }
        EditorCamera& Camera() noexcept { return camera; }
        WorldEditor& Editor() noexcept { return editor; }
        const WorldEditor& Editor() const noexcept { return editor; }
    };
}
