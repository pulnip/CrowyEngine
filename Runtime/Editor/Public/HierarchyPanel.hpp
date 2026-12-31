#pragma once

#include <functional>
#include <optional>

#include "Actor.hpp"
#include "HierarchyRows.hpp"
#include "World.hpp"

namespace Crowy
{
    // The "Hierarchy" window: the actors by parent, selecting through a
    // callback.
    class HierarchyPanel {
    public:
        using SelectActor = std::function<void(ActorId)>;

    private:
        HierarchyRows model;
        std::optional<ActorId> shownSelection;
        bool revealOwed = false;

    public:
        void Draw(
            const World& world,
            std::optional<ActorId> selection,
            const SelectActor& select
        );

        // the World changed: what was expanded belonged to the old one
        void Reset();
    };
}
