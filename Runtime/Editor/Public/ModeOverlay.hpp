#pragma once

#include <optional>

#include "EditorModes.hpp"
#include "ProbePacing.hpp"
#include "SceneViewEditor.hpp"
#include "World.hpp"

namespace Crowy
{
    // What the modes draw over the viewport: the crosshair and the name of the
    // actor under it, the card a click in Peek opens, and the label saying
    // which mode runs.
    class ModeOverlay {
    private:
        struct Card {
            // window points
            Vec2 at;
            ActorId actor;
        };

        ProbePacing pacing;
        std::optional<ActorId> underCrosshair;
        std::optional<Card> card;

    public:
        // Explore, each frame: reads the actor under the image's center when
        // the pacing says so. None without an image.
        void Probe(f64 seconds, SceneViewEditor& sceneView);
        // a click at `at` in window points that selected `picked`, or nothing
        void OpenCard(Vec2 at, std::optional<ActorId> picked);
        // the document changed under what was read
        void Forget() noexcept;

        // in the Scene View's draw list, inside its image
        void DrawOnImage(
            const SceneViewEditor& sceneView,
            const World& world,
            EditorMode mode
        ) const;
    };

    // The mode, and whether Play runs, in the corner of `image`.
    void drawModeLabel(const SceneImage& image, EditorMode mode, bool playing);
}
