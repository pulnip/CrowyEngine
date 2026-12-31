#pragma once

#include "EditorModes.hpp"
#include "InputProvider.hpp"
#include "ModeOverlay.hpp"
#include "SceneViewEditor.hpp"

namespace Crowy
{
    // The keys the mode machine reads before the UI's capture can hide them.
    struct ReservedKeys {
        bool escape = false;
        bool save = false;
        bool altPressed = false;
        bool altDown = false;
    };

    // `uiTakesKeys`: a text field or a popup is open, and Esc and Ctrl+S (Cmd+S
    // on macOS) are the UI's then
    [[nodiscard]] ReservedKeys readReservedKeys(
        const InputProvider& input,
        bool uiTakesKeys
    );

    // the keys held now that the camera reads, as a mode starts
    void armHeldKeys(const InputProvider& input, HeldKeyMask& mask);

    [[nodiscard]] bool statsTogglePressed(const InputProvider& input);

    struct HandlerContext {
        const InputProvider& input;
        SceneViewEditor& sceneView;
        ModeOverlay& overlay;
        HeldKeyMask& heldKeys;
        // the OS holds the mouse for a look; after a focus loss it does not,
        // and Explore flies but does not look or click
        bool relativeMouse = false;
        // the mode just changed on this frame's edges, which belong to the
        // old mode
        bool edgesSpent = false;
        // the cursor is on the image with nothing over it, or a press on it
        // is held; Panel hands the mouse to the image only then
        bool imageHot = false;
        // a press on the image is held; only that one starts a look
        bool imageHeld = false;
    };

    // One function per mode, each the only reader of its keys and mouse.
    void handleExplore(const HandlerContext& context);
    void handlePeek(const HandlerContext& context);
    // whether an RMB look holds the mouse: the caller asks the OS for a
    // relative mouse while it does
    [[nodiscard]] bool handlePanel(const HandlerContext& context);
}
