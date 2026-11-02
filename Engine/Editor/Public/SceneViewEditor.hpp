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
    // the Scene View's image, window points
    struct SceneImage {
        Vec2 origin;
        Vec2 size;
    };

    // What a host adds to edit a World through a Scene View: the camera the
    // view looks through, the WorldEditor on its image, the "Scene View"
    // window and the selection section of a panel. The port targets of
    // WorldEditor and `sceneCamera` are exposed while it lives.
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
        // a hold the mouse took, which only the mouse drags and lets go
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

        // Esc, the mouse on the image and, while the view runs, the camera's
        // keys; whether the cursor hides for a look. The three calls below
        // apart, for a host that tells them from each other.
        bool PollInput(const InputProvider& input, bool viewRuns);
        // a held handle is cancelled, else the selection clears
        void Escape();
        // a press on the image picks at `point` (image points), or takes a
        // handle there when `grabs`; a held handle follows `point` and is
        // let go with the button. Nothing without an interactive image.
        void PollMouse(const InputProvider& input, Vec2 point, bool grabs);
        // lets go of what the mouse holds, as the button's release would
        void ReleaseHold();
        void PollCamera(const InputProvider& input);
        // the fly keys with no look: the mouse is not the camera's
        void PollCameraKeys(const InputProvider& input);
        // the camera stops where it is until the next PollCamera
        void HaltCamera() noexcept { camera.Halt(); }
        // shows the camera in `view` while the view runs
        void Update(f64 seconds, ViewCamera& view, bool viewRuns);
        // `sceneView` as an image of `size` at the cursor of the window being
        // drawn (0: none); where it is, and none for no room. Only an
        // interactive image takes the mouse and the editor's overlay; any
        // other lets go of what the last one held.
        std::optional<SceneImage> DrawImage(
            u64 sceneView,
            Vec2 size,
            bool interactive
        );
        // the interactive image in a "Scene View" window of its own (0:
        // none); the window's content size, while it is open
        std::optional<Size2D> DrawWindow(u64 sceneView);
        // the editor's update on this frame's image, and the overlay over
        // it; whether the selection section needs building again
        bool UpdateOverlay(OverlayShow show = {});
        // the panel section of the selected actor, none without one;
        // `onChange` runs when its fields write
        std::optional<Widget> SelectionSection(const DirtyCallback& onChange);
        ValueOverrides Overrides() { return eulerInspector.Overrides(); }

        // where the interactive image is and the list it was drawn into
        const std::optional<SceneImage>& Image() const noexcept {
            return image;
        }
        ImDrawList* ImageDraw() const noexcept { return imageDraw; }
        // the cursor is on the interactive image with no popup or window over
        // it, or a press on it is held
        bool ImageHot() const noexcept { return imageHovered || imageHeld; }
        // a press on the interactive image is held
        bool ImageHeld() const noexcept { return imageHeld; }
        EditorCamera& Camera() noexcept { return camera; }
        WorldEditor& Editor() noexcept { return editor; }
        const WorldEditor& Editor() const noexcept { return editor; }
    };
}
