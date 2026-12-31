#pragma once

#include <optional>

#include "HandleMap.hpp"
#include "RenderScene.hpp"
#include "World.hpp"

namespace Crowy
{
    std::optional<PrimitiveHandle> primitiveOfActor(
        const World& world,
        ActorId actor
    );

    class PrimitiveActors {
    private:
        HandleMap<PrimitiveHandle, ActorId> actors;

    public:
        void Bind(PrimitiveHandle primitive, ActorId actor) {
            actors.Set(primitive, actor);
        }
        void Unbind(PrimitiveHandle primitive) { actors.Erase(primitive); }
        std::optional<ActorId> ActorOf(PrimitiveHandle primitive) const {
            return actors.Find(primitive);
        }
    };
}
