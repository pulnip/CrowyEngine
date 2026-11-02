#include "ModeHandlers.hpp"

#include <array>

namespace Crowy
{
    namespace
    {
        constexpr std::array<KeyCode, 7> CameraKeys{
            KeyCode::W,
            KeyCode::A,
            KeyCode::S,
            KeyCode::D,
            KeyCode::Q,
            KeyCode::E,
            KeyCode::Shift
        };

        HeldKeyMask::Keys heldCameraKeys(const InputProvider& input) {
            HeldKeyMask::Keys held;
            for(const auto key: CameraKeys) {
                if(input.IsKeyDownUngated(key))
                    held.set(static_cast<usize>(key));
            }

            return held;
        }
    }

    ReservedKeys readReservedKeys(
        const InputProvider& input,
        bool uiTakesKeys
    ) {
        return {
            .escape =
                !uiTakesKeys && input.IsKeyPressedUngated(KeyCode::Escape),
            .save = !uiTakesKeys && input.IsKeyPressedUngated(KeyCode::S) &&
                    (input.IsKeyDownUngated(KeyCode::Ctrl) ||
                     input.IsKeyDownUngated(KeyCode::Gui)),
            .altPressed = input.IsKeyPressedUngated(KeyCode::Alt),
            .altDown = input.IsKeyDownUngated(KeyCode::Alt)
        };
    }

    void armHeldKeys(const InputProvider& input, HeldKeyMask& mask) {
        mask.Arm(heldCameraKeys(input));
    }

    bool statsTogglePressed(const InputProvider& input) {
        return input.IsKeyPressed(KeyCode::I);
    }

    void handleExplore(const HandlerContext& context) {
        const auto& input = context.input;
        auto& sceneView = context.sceneView;

        sceneView.Camera().SetLookButton(std::nullopt);
        sceneView.Camera().SetIgnoredKeys(
            context.heldKeys.Update(heldCameraKeys(input))
        );
        // the mouse is the camera's only while the OS holds it for a look
        if(!context.relativeMouse || context.edgesSpent) {
            sceneView.PollCameraKeys(input);

            return;
        }

        sceneView.PollCamera(input);
        // the image's center, since a look freezes the mouse's position
        if(sceneView.Image()) {
            sceneView.PollMouse(input, sceneView.Image()->size * 0.5f, false);
        }
    }

    void handlePeek(const HandlerContext& context) {
        const auto& input = context.input;
        auto& sceneView = context.sceneView;

        sceneView.HaltCamera();
        if(context.edgesSpent || !sceneView.Image())
            return;

        const auto at = input.GetMousePos();
        const auto clicked = input.IsKeyPressed(MouseButton::LButton) &&
                             !input.IsKeyDown(MouseButton::RButton);
        sceneView.PollMouse(input, at - sceneView.Image()->origin, true);
        if(clicked && sceneView.Editor().Held() == GizmoHandle::None)
            context.overlay.OpenCard(at, sceneView.Editor().Selection());
    }

    bool handlePanel(const HandlerContext& context) {
        const auto& input = context.input;
        auto& sceneView = context.sceneView;

        sceneView.Camera().SetLookButton(MouseButton::RButton);
        sceneView.Camera().SetIgnoredKeys(
            context.heldKeys.Update(heldCameraKeys(input))
        );
        sceneView.HaltCamera();
        if(!context.imageHot || !sceneView.Image()) {
            sceneView.ReleaseHold();

            return false;
        }
        if(context.edgesSpent)
            return false;

        // a press the UI wanted never arrives here, and one that took a
        // handle holds the mouse until its release
        const auto image = *sceneView.Image();
        const auto point = input.GetMousePos() - image.origin;
        // the gate is last frame's: a press that moved off the image into a
        // panel on this frame is the panel's
        const auto onImage = point.x >= 0.0f && point.y >= 0.0f &&
                             point.x < image.size.x && point.y < image.size.y;
        if(onImage || !input.IsKeyPressed(MouseButton::LButton))
            sceneView.PollMouse(input, point, true);
        // a look belongs to a press on the image, not to a button that is
        // down while the cursor happens to be over it
        if(!context.imageHeld || !input.IsKeyDown(MouseButton::RButton))
            return false;

        if(context.relativeMouse)
            sceneView.PollCamera(input);
        else
            sceneView.PollCameraKeys(input);

        return true;
    }
}
