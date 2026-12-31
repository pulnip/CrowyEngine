#pragma once

#include <functional>
#include <optional>

#include "LinearAlgebra.hpp"
#include "Primitives.hpp"
#include "SceneViewEditor.hpp"
#include "ToolStrip.hpp"

namespace Crowy
{
    class ViewportPanel {
    public:
        struct Hooks {
            // a size draws the image that big; none lets go of the last one
            std::function<std::optional<SceneImage>(std::optional<Vec2>)>
                drawImage;
            // in whole pixels
            std::function<void(u32 width, u32 height)> resize;
        };

    private:
        ToolStrip toolStrip;

    public:
        // `hasImage`: there is an image to draw; returns where it was drawn
        std::optional<SceneImage> DrawFull(bool hasImage, const Hooks& hooks);
        std::optional<SceneImage> DrawDocked(
            bool hasImage,
            const ToolStrip::State& state,
            const ToolStrip::Actions& actions,
            const Hooks& hooks
        );
    };
}
