#pragma once

#include <optional>
#include <tuple>

#include "Primitives.hpp"
#include "TypeOps.hpp"

namespace Crowy
{
    struct PropertyAccessor {
        virtual ~PropertyAccessor() = default;
        virtual void* Get(void* obj) const = 0;
        virtual const void* Get(const void* obj) const = 0;
    };

    namespace detail
    {
        template<typename T>
        struct MemberPointerTraits;

        template<typename Class, typename Member>
        struct MemberPointerTraits<Member Class::*> {
            using Owner = Class;
            using Member_ = Member;
        };

        template<typename... Ptrs>
        struct MemberChain;

        template<typename Ptr>
        struct MemberChain<Ptr> {
            using Root = typename MemberPointerTraits<Ptr>::Owner;
            using Leaf = typename MemberPointerTraits<Ptr>::Member_;
        };

        template<typename Ptr, typename... Rest>
        struct MemberChain<Ptr, Rest...> {
            using Root = typename MemberPointerTraits<Ptr>::Owner;
            using Leaf = typename MemberChain<Rest...>::Leaf;

            static_assert(
                std::is_base_of_v<
                    typename MemberChain<Rest...>::Root,
                    typename MemberPointerTraits<Ptr>::Member_>,
                "member pointer chain is disconnected"
            );
        };

        template<typename... Ptrs>
        concept MemberPointers = sizeof...(Ptrs) > 0 &&
                                 (std::is_member_object_pointer_v<Ptrs> && ...);

        template<typename Class, typename... Ptrs>
        concept MemberChainOf =
            MemberPointers<Ptrs...> &&
            std::is_base_of_v<typename MemberChain<Ptrs...>::Root, Class>;
    }

    // MemberAccessor{&A::b, &B::c} reaches A::b.c
    template<typename... Ptrs>
        requires detail::MemberPointers<Ptrs...>
    struct MemberAccessor: public PropertyAccessor {
    private:
        using Root = typename detail::MemberChain<Ptrs...>::Root;

        std::tuple<Ptrs...> ptrs;

    public:
        explicit MemberAccessor(Ptrs... ptrs)
            : ptrs(ptrs...) {}

        void* Get(void* obj) const override {
            return Resolve<0>(static_cast<Root*>(obj));
        }
        const void* Get(const void* obj) const override {
            return Resolve<0>(static_cast<const Root*>(obj));
        }

    private:
        template<usize I, typename Owner>
        auto* Resolve(Owner* owner) const {
            if constexpr(I == sizeof...(Ptrs)) {
                return owner;
            }
            else {
                return Resolve<I + 1>(&(owner->*std::get<I>(ptrs)));
            }
        }
    };

    struct PropertyMeta {
        // a slider's range; a write is not clamped to it
        std::optional<std::pair<f32, f32>> uiRange = std::nullopt;
        CStr tooltip = nullptr;
    };

    struct PropertyDesc {
        Str name;
        const TypeOps& type;
        RAII<PropertyAccessor> accessor;
        PropertyMeta meta;
    };
}
