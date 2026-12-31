#pragma once

#include <functional>
#include <optional>

#include "Actor.hpp"
#include "HierarchyRows.hpp"
#include "World.hpp"

namespace Crowy
{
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

        // call when the World is another one
        void Reset();
    };
}
