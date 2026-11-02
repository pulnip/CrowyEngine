#pragma once

#include <optional>
#include <unordered_set>
#include <vector>

#include "Actor.hpp"
#include "Primitives.hpp"
#include "World.hpp"

namespace Crowy
{
    struct HierarchyRow {
        ActorId actor;
        u32 depth = 0;
        bool hasChildren = false;
        bool expanded = false;
        Str label;
    };

    // The actors of a World as the rows of its expanded nodes, in the World's
    // order. Which nodes are expanded belongs to one World: Reset for another.
    class HierarchyRows {
    public:
        using Rows = std::vector<HierarchyRow>;

    private:
        std::unordered_set<ActorId> expanded;
        Rows rows;
        u64 builtRevision = 0;
        bool stale = true;
        u64 builds = 0;

    public:
        // rebuilt only when the World was written to since the last call or
        // a node was toggled
        const Rows& Update(const World& world);

        void Toggle(ActorId actor);
        // expands every node above `actor`
        void Reveal(const World& world, ActorId actor);
        void Reset();

        std::optional<usize> IndexOf(ActorId actor) const;
        u64 Builds() const noexcept { return builds; }
    };
}
