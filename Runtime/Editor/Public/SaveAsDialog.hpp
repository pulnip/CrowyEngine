#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <functional>

#include "Primitives.hpp"

namespace Crowy
{
    // The modal that asks for a path and saves the document there. A file it
    // would replace is confirmed first; a failure stays in the modal, with its
    // reason.
    class SaveAsDialog {
    public:
        using SaveTo = std::function<
            std::expected<void, Str>(const std::filesystem::path&, bool)>;
        using WouldOverwrite =
            std::function<bool(const std::filesystem::path&)>;

    private:
        SaveTo saveTo;
        WouldOverwrite wouldOverwrite;
        std::array<char, 1024> path{};
        Str error;
        bool popupOwed = false;
        bool showing = false;
        bool confirming = false;

    public:
        SaveAsDialog(SaveTo saveTo, WouldOverwrite wouldOverwrite)
            : saveTo(std::move(saveTo)),
              wouldOverwrite(std::move(wouldOverwrite)) {}

        // the field starts as `current`
        void Open(const std::filesystem::path& current);

        // asked for or on screen
        bool IsOpen() const noexcept { return popupOwed || showing; }

        // every frame, wherever the panels are
        void Draw();

    private:
        void drawField();
        void drawConfirmation();
        void submit(bool overwrite);
    };
}
