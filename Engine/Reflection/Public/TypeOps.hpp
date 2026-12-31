#pragma once

#include <span>

#include "DOM.hpp"
#include "EnumUtil.hpp"
#include "Primitives.hpp"

#define DECLARE_TYPETRAITS(TYPE)                                               \
    template<>                                                                 \
    struct TypeTraits<TYPE> {                                                  \
        static constexpr CStr name = #TYPE;                                    \
        static bool deserialize(void*, const DOM::Value&);                     \
        static void serialize(const void*, DOM::Value&);                       \
    };

namespace Crowy
{
    struct TypeDesc;

    template<typename T>
    struct TypeTraits {};

    template<typename T>
        requires HasEnumTraits<T>
    struct TypeTraits<T> {
        static constexpr CStr name = EnumTraits<T>::name;
        static bool deserialize(void* data, const DOM::Value& value) {
            if(auto v = value.asString()) {
                if(auto parsed = enumFromName<T>(*v)) {
                    *static_cast<T*>(data) = *parsed;
                    return true;
                }
            }
            return false;
        }
        static void serialize(const void* data, DOM::Value& out) {
            const auto name = enumName(*static_cast<const T*>(data));
            out = name != nullptr ? DOM::Value(name) : DOM::Value();
        }
    };

    DECLARE_TYPETRAITS(bool)
    DECLARE_TYPETRAITS(i8)
    DECLARE_TYPETRAITS(i16)
    DECLARE_TYPETRAITS(i32)
    DECLARE_TYPETRAITS(i64)
    DECLARE_TYPETRAITS(u8)
    DECLARE_TYPETRAITS(u16)
    DECLARE_TYPETRAITS(u32)
    DECLARE_TYPETRAITS(u64)
    DECLARE_TYPETRAITS(f32)
    DECLARE_TYPETRAITS(f64)
    DECLARE_TYPETRAITS(Str)
    DECLARE_TYPETRAITS(Vec2)
    DECLARE_TYPETRAITS(Vec3)
    DECLARE_TYPETRAITS(Vec4)
    DECLARE_TYPETRAITS(Quat)
    DECLARE_TYPETRAITS(Size2D)
    DECLARE_TYPETRAITS(Transform)

    template<typename T>
    concept HasTypeTraits = requires {
        TypeTraits<T>::name;
        TypeTraits<T>::deserialize;
        TypeTraits<T>::serialize;
    };

    struct EnumeratorDesc {
        CStr name;
        i64 value;
    };

    struct TypeOps;

    struct ListOps {
        const TypeOps* (*elementOps)() = nullptr;
        usize (*count)(const void*) = nullptr;
        void (*resize)(void*, usize) = nullptr;
        void* (*element)(void*, usize) = nullptr;
        const void* (*constElement)(const void*, usize) = nullptr;
    };

    struct TypeOps {
        CStr name = nullptr;
        usize size = 0;
        usize align = 0;
        // null where the type has no such constructor
        void (*construct)(void*) = nullptr;
        void (*moveConstruct)(void* to, void* from) = nullptr;
        void (*destroy)(void*) = nullptr;
        // a leaf; false leaves the member untouched
        bool (*deserialize)(void*, const DOM::Value&) = nullptr;
        void (*serialize)(const void*, DOM::Value&) = nullptr;
        // a reflected type; lazy, so the desc may register later
        const TypeDesc* (*getDesc)() = nullptr;
        // an enum
        std::span<const EnumeratorDesc> (*enumerators)() = nullptr;
        // an enum, as the i64 enumerators() lists
        i64 (*enumLoad)(const void*) = nullptr;
        void (*enumStore)(void*, i64) = nullptr;
        // a list
        const ListOps* list = nullptr;
    };
}

#undef DECLARE_TYPETRAITS
