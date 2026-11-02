#include "EditorModes.hpp"

namespace Crowy
{
    Transition EditorModes::Enter(EditorMode next) noexcept {
        altHolds = false;
        if(next == mode)
            return {};

        mode = next;

        return {.changed = true, .releaseHold = true, .consumeEdge = true};
    }

    EscapeResult EditorModes::Escape(
        bool handleHeld,
        bool selectionPresent
    ) noexcept {
        using enum EscapeAction;

        const auto action = escapeActionOf(handleHeld, selectionPresent, mode);
        if(action == EnterPanel)
            return {action, Enter(EditorMode::Panel)};
        if(action == LeavePanel)
            return {action, Enter(EditorMode::Explore)};

        return {action, {}};
    }

    Transition EditorModes::PollAlt(bool pressed, bool down) noexcept {
        if(mode == EditorMode::Explore && pressed) {
            const auto transition = Enter(EditorMode::Peek);
            altHolds = true;

            return transition;
        }
        if(mode != EditorMode::Peek)
            return {};

        // a real Alt in a Peek set by hand, down already or pressed, takes it
        // over
        altHolds |= pressed || down;
        if(altHolds && !down)
            return Enter(EditorMode::Explore);

        return {};
    }
}
