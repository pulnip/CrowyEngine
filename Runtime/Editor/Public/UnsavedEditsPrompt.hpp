#pragma once

#include <expected>
#include <filesystem>
#include <functional>
#include <variant>

#include "Primitives.hpp"
#include "SessionRequests.hpp"

namespace Crowy
{
    // The modal a refused open or a refused quit raises: save, discard or
    // cancel, then the open or the quit that was refused runs.
    class UnsavedEditsPrompt {
    public:
        enum class Choice : u8 { Save, Discard, Cancel };

        struct Actions {
            // to the open path
            std::function<std::expected<void, Str>()> save;
            std::function<void(OpenScene)> open;
            std::function<void()> quit;
        };

    private:
        struct Quit {};
        using Refused = std::variant<std::monostate, OpenScene, Quit>;

        Actions actions;
        Refused refused;
        Str document;
        Str error;
        bool popupOwed = false;

    public:
        explicit UnsavedEditsPrompt(Actions actions)
            : actions(std::move(actions)) {}

        // `document` names what holds the edits; a new ask replaces the last
        void AskOpen(OpenScene open, Str document);
        void AskQuit(Str document);
        // Save that fails keeps the ask, with its error
        void Resolve(Choice choice);

        bool Asking() const noexcept {
            return !std::holds_alternative<std::monostate>(refused);
        }
        const Str& Error() const noexcept { return error; }

        // every frame, wherever the panels are; an ask waits while another
        // modal is open, so it does not close that one
        void Draw(bool otherModalOpen);

    private:
        void run(bool dropEdits);
    };
}
