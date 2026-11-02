#include "HierarchyRows.hpp"

#include <algorithm>
#include <ranges>
#include <unordered_map>
#include <utility>

namespace Crowy
{
    const HierarchyRows::Rows& HierarchyRows::Update(const World& world) {
        if(!stale && world.Revision() == builtRevision)
            return rows;

        using Children = std::vector<ActorId>;
        std::unordered_map<ActorId, Children> childrenOf;
        Children roots;
        world.EachActor([&](ActorId actor, ActorId parent) {
            if(parent.IsValid())
                childrenOf[parent].push_back(actor);
            else
                roots.push_back(actor);
        });

        ++builds;
        rows.clear();
        struct Pending {
            ActorId actor;
            u32 depth = 0;
        };
        std::vector<Pending> pending;
        for(const auto actor: roots | std::views::reverse)
            pending.push_back({actor, 0});

        while(!pending.empty()) {
            const auto [actor, depth] = pending.back();
            pending.pop_back();

            const auto children = childrenOf.find(actor);
            const bool hasChildren = children != childrenOf.end();
            const bool open = hasChildren && expanded.contains(actor);
            rows.push_back(
                HierarchyRow{
                    .actor = actor,
                    .depth = depth,
                    .hasChildren = hasChildren,
                    .expanded = open,
                    .label = world.DisplayName(actor)
                }
            );
            if(open) {
                for(const auto child: children->second | std::views::reverse)
                    pending.push_back({child, depth + 1});
            }
        }

        std::erase_if(expanded, [&](ActorId actor) {
            return !world.IsValid(actor);
        });
        builtRevision = world.Revision();
        stale = false;

        return rows;
    }

    void HierarchyRows::Toggle(ActorId actor) {
        if(!expanded.erase(actor))
            expanded.insert(actor);
        stale = true;
    }

    void HierarchyRows::Reveal(const World& world, ActorId actor) {
        if(!world.IsValid(actor))
            return;

        for(auto above = world.Parent(actor); above.IsValid();
            above = world.Parent(above))
            expanded.insert(above);
        stale = true;
    }

    void HierarchyRows::Reset() {
        expanded.clear();
        rows.clear();
        stale = true;
    }

    std::optional<usize> HierarchyRows::IndexOf(ActorId actor) const {
        const auto found = std::ranges::find(rows, actor, &HierarchyRow::actor);
        if(found == rows.end())
            return std::nullopt;

        return static_cast<usize>(found - rows.begin());
    }
}
