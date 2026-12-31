#pragma once

#include <memory>
#include <typeindex>
#include <unordered_map>
#include <vector>

#include "Actor.hpp"
#include "Assert.hpp"
#include "ClassRegistry.hpp"
#include "Component.hpp"
#include "ComponentPool.hpp"
#include "ErasedValue.hpp"
#include "FixedTickClock.hpp"
#include "LinearAlgebra.hpp"
#include "Primitives.hpp"
#include "PropertyTarget.hpp"
#include "Semantics.hpp"
#include "System.hpp"
#include "TransformHierarchy.hpp"

namespace Crowy
{
    // Structure lands at the frame's Sync, but a handle turns valid or invalid
    // at once.
    class World {
    private:
        struct ComponentStore {
            const ComponentInfo& info;

            ComponentPool rows;
            ComponentPool pendingAdds;

            std::vector<ActorId> pendingRemoves;
            std::vector<ActorId> changed;
            // by actor slot: the epoch it last joined `changed` in
            std::vector<u64> changedIn;

            ComponentStore(const ComponentInfo& info, const TypeOps& ops)
                : info(info), rows(ops), pendingAdds(ops) {}
        };

        using Stores = std::vector<RAII<ComponentStore>>;
        using StoreOfType =
            std::unordered_map<const TypeDesc*, ComponentStore*>;
        using Services = std::unordered_map<std::type_index, void*>;

        TransformHierarchy hierarchy;
        std::vector<ActorId> dyingActors;
        // by actor slot
        std::vector<Str> names;
        // by actor slot
        std::vector<i64> fileIds;
        i64 nextFileId = 1;

        // in the order each type was first added
        Stores stores;
        StoreOfType storeOfType;

        Services services;

        bool applyingStructure = false;
        bool extracting = false;

        u64 epoch = 1;
        // moves with anything a saved scene could differ by
        u64 revision = 0;
        PhaseSchedule schedule;

        FixedTickClock fixedClock;
        u64 ticks = 0;
        u32 frameTicks = 0;

    public:
        ~World() = default;
        CROWY_DECLARE_PINNED(World)

        explicit World(
            const SystemRegistry& systems = SystemRegistry::Global()
        );

        ActorId Spawn(
            const Transform& local = Transform::Identity(),
            ActorId parent = ActorId::InvalidHandle()
        );
        // and every actor below it
        void Destroy(ActorId actor);
        // an invalid parent makes it a root
        void SetParent(ActorId actor, ActorId parent);
        // invalid for a root
        ActorId Parent(ActorId actor) const noexcept;
        bool IsValid(ActorId actor) const noexcept;

        // empty until set, and not unique
        const Str& Name(ActorId actor) const noexcept;
        void SetName(ActorId actor, Str name);

        // the id a scene file knows the actor by
        i64 FileId(ActorId actor) const noexcept;
        // the caller keeps it unique
        void SetFileId(ActorId actor, i64 id);

        // the name, or "actor-<FileId>" while it has none
        Str DisplayName(ActorId actor) const;

        const Transform& LocalTransform(ActorId actor) const noexcept;
        void SetLocalTransform(ActorId actor, const Transform& local) noexcept;
        // as of the last Sync
        const Mat4& WorldMatrix(ActorId actor) const noexcept;
        Vec3 WorldPosition(ActorId actor) const noexcept;
        // without the shear of an uneven scale above
        Vec4 WorldRotation(ActorId actor) const noexcept;

        // reads nullptr before the component's Sync, and once it or the actor
        // is gone
        PropertyTarget Target(ActorId actor, const TypeDesc& desc);
        // a write moves the actor at the next Sync
        PropertyTarget TransformTarget(ActorId actor);

        template<typename T>
        PropertyTarget Target(ActorId actor) {
            return Target(actor, *getDesc<T>());
        }

        // moves the row out of `component`
        void Add(ActorId actor, ErasedValue& component);

        template<typename T>
        void Add(ActorId actor, T component) {
            addComponent(*getDesc<T>(), actor, &component);
        }

        template<typename T>
        void Remove(ActorId actor) {
            removeComponent(*getDesc<T>(), actor);
        }

        // nullptr until the component's Sync, and once it or its actor is gone
        template<typename T>
        const T* Get(ActorId actor) const noexcept {
            return static_cast<const T*>(findRow(*getDesc<T>(), actor));
        }

        // the only way to change a row, so the next Extract sees it
        template<typename T>
        T* Write(ActorId actor) noexcept {
            return static_cast<T*>(writeRow(*getDesc<T>(), actor));
        }

        // f(ActorId, const T&)
        template<typename T, typename F>
        void Each(F&& f) {
            const auto store = findStore(*getDesc<T>());
            if(store == nullptr)
                return;

            for(usize i = 0; i < store->rows.Count(); ++i) {
                auto id = store->rows.OwnerAt(i);
                if(!IsValid(id))
                    continue;

                f(id, *static_cast<const T*>(store->rows.At(i)));
            }
        }

        // f(ActorId, const T&) for each row changed since the last Extract,
        // once
        template<typename T, typename F>
        void EachChanged(F&& f) {
            const auto store = findStore(*getDesc<T>());
            if(store == nullptr)
                return;

            for(const auto actor: store->changed) {
                if(auto row = static_cast<const T*>(store->rows.Find(actor)))
                    f(actor, *row);
            }
        }

        // f(ActorId actor, ActorId parent), a parent before its children
        template<typename F>
        void EachActor(F&& f) const {
            CROWY_ASSERT(
                !hasPendingStructure(),
                "walking the actors before Sync applied a change"
            );

            for(usize i = 0; i < hierarchy.Size(); ++i) {
                const auto node = hierarchy.HandleAt(i);
                f(actorOf(node), actorOf(hierarchy.GetParent(node)));
            }
        }

        // f(const ComponentInfo&, const void* row)
        template<typename F>
        void EachComponent(ActorId actor, F&& f) const {
            CROWY_ASSERT(
                !hasPendingStructure(),
                "reading the components before Sync applied a change"
            );

            for(const auto& store: stores) {
                if(const void* row = store->rows.Find(actor))
                    f(store->info, row);
            }
        }

        template<typename T>
        void Provide(T& service) {
            const auto idx = std::type_index(typeid(T));
            services[idx] = &service;
        }

        template<typename T>
        T& Service() const noexcept {
            const auto idx = std::type_index(typeid(T));
            const auto it = services.find(idx);
            CROWY_ASSERT(it != services.end(), "no such service was provided");

            return *static_cast<T*>(it->second);
        }

        // nullptr when none was provided
        template<typename T>
        T* FindService() const noexcept {
            const auto it = services.find(std::type_index(typeid(T)));

            return it == services.end() ? nullptr : static_cast<T*>(it->second);
        }

        // the FixedUpdate phases run once per fixed tick the game clock owes
        void Frame(f64 realSeconds) { Frame(realSeconds, realSeconds); }
        // gameSeconds is already scaled
        void Frame(f64 realSeconds, f64 gameSeconds);

        u64 Ticks() const noexcept { return ticks; }
        u32 FrameTicks() const noexcept { return frameTicks; }

        // a hint that a save may differ, not a promise that it does
        u64 Revision() const noexcept { return revision; }

    private:
        static TransformHandle nodeOf(ActorId actor) noexcept;
        static ActorId actorOf(TransformHandle node) noexcept;

        void addComponent(const TypeDesc& desc, ActorId actor, void* component);
        void removeComponent(const TypeDesc& desc, ActorId actor);
        ComponentStore& storeFor(const TypeDesc& desc);
        ComponentStore* findStore(const TypeDesc& desc) const noexcept;
        const void* findRow(const TypeDesc& desc, ActorId actor) const noexcept;
        void* writeRow(const TypeDesc& desc, ActorId actor) noexcept;
        void markChanged(ComponentStore& store, ActorId actor);
        bool hasPendingStructure() const noexcept;

        void run(Phase phase, const FrameTime& time);
        void sync(const FrameTime& time);
    };
}
