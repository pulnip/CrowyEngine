#pragma once

#include <array>
#include <expected>
#include <filesystem>
#include <functional>

#include "Primitives.hpp"

namespace Crowy
{
    // The modal that asks for a path and saves the document there. A failure
    // stays in the modal, with its reason.
    class SaveAsDialog {
    public:
        using SaveTo = std::function<
            std::expected<void, Str>(const std::filesystem::path&)>;

    private:
        SaveTo saveTo;
        std::array<char, 1024> path{};
        Str error;
        bool popupOwed = false;
        bool showing = false;

    public:
        explicit SaveAsDialog(SaveTo saveTo)
            : saveTo(std::move(saveTo)) {}

        // the field starts as `current`
        void Open(const std::filesystem::path& current);

        // asked for or on screen
        bool IsOpen() const noexcept { return popupOwed || showing; }

        // every frame, wherever the panels are
        void Draw();

    private:
        void submit();
    };
}
