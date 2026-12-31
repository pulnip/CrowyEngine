#pragma once

#include <optional>

#include "EditorModes.hpp"
#include "ProbePacing.hpp"
#include "SceneViewEditor.hpp"
#include "World.hpp"

namespace Crowy
{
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
        // each frame of Explore; reads the actor under the image's center when
        // the pacing says so
        void Probe(f64 seconds, SceneViewEditor& sceneView);
        // `at` in window points
        void OpenCard(Vec2 at, std::optional<ActorId> picked);
        void Forget() noexcept;

        // in the Scene View's draw list, inside its image
        void DrawOnImage(
            const SceneViewEditor& sceneView,
            const World& world,
            EditorMode mode
        ) const;
    };

    void drawModeLabel(const SceneImage& image, EditorMode mode, bool playing);
}
