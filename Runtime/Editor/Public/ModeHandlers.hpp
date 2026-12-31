#pragma once

#include "EditorModes.hpp"
#include "InputProvider.hpp"
#include "ModeOverlay.hpp"
#include "SceneViewEditor.hpp"

namespace Crowy
{
    // read before the UI's capture can hide them
    struct ReservedKeys {
        bool escape = false;
        bool save = false;
        bool altPressed = false;
        bool altDown = false;
    };

    // `uiTakesKeys`: a text field or a popup is open, and Esc and Ctrl+S are
    // the UI's then
    [[nodiscard]] ReservedKeys readReservedKeys(
        const InputProvider& input,
        bool uiTakesKeys
    );

    void armHeldKeys(const InputProvider& input, HeldKeyMask& mask);

    [[nodiscard]] bool statsTogglePressed(const InputProvider& input);

    struct HandlerContext {
        const InputProvider& input;
        SceneViewEditor& sceneView;
        ModeOverlay& overlay;
        HeldKeyMask& heldKeys;
        // the OS holds the mouse for a look; not after a focus loss, when
        // Explore flies but does not look or click
        bool relativeMouse = false;
        // this frame's edges belong to the mode before the change
        bool edgesSpent = false;
        // under the cursor with nothing over it, or held by a press
        bool imageHot = false;
        // only a press on the image starts a look
        bool imageHeld = false;
    };

    // Each is the only reader of its mode's keys and mouse.
    void handleExplore(const HandlerContext& context);
    void handlePeek(const HandlerContext& context);
    // whether a look holds the mouse, so the caller asks the OS for a relative
    // one
    [[nodiscard]] bool handlePanel(const HandlerContext& context);
}
