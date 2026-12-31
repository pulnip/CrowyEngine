#pragma once

#include <optional>
#include <unordered_map>

#include "Actor.hpp"
#include "Semantics.hpp"
#include "TypeOps.hpp"

namespace Crowy
{
    // in JSON, the scene file's id inside an ActorRefScope, else the live
    // [index, generation]
    struct ActorRef {
        ActorId actor;

        bool operator==(const ActorRef&) const noexcept = default;
    };

    // in force on this thread for the scope's life
    class ActorRefScope {
    private:
        using FileIds = std::unordered_map<ActorId, i64>;
        using ActorsById = std::unordered_map<i64, ActorId>;

        FileIds fileIds;
        ActorsById actors;
        const ActorRefScope* outer = nullptr;

    public:
        ~ActorRefScope();
        CROWY_DECLARE_PINNED(ActorRefScope)

        ActorRefScope();

        // nullptr outside any scope
        static const ActorRefScope* Current() noexcept;

        void Bind(i64 fileId, ActorId actor);
        std::optional<i64> FileIdOf(ActorId actor) const;
        std::optional<ActorId> ActorOf(i64 fileId) const;
    };

    template<>
    struct TypeTraits<ActorRef> {
        static constexpr CStr name = "ActorRef";
        static bool deserialize(void*, const DOM::Value&);
        static void serialize(const void*, DOM::Value&);
    };
}
