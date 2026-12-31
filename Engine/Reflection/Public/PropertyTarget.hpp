#pragma once

#include <functional>
#include <utility>

#include "Primitives.hpp"

namespace Crowy
{
    struct TypeDesc;

    // found again at every access, so a row that moved is never reached through
    // a stale address
    class PropertyTarget {
    public:
        // nullptr when the target is gone
        using Reader = std::function<const void*()>;
        using Writer = std::function<void*()>;

    private:
        Reader reader;
        Writer writer;
        const TypeDesc* desc = nullptr;

    public:
        PropertyTarget(Reader reader, Writer writer, const TypeDesc& desc)
            : reader(std::move(reader)),
              writer(std::move(writer)),
              desc(&desc) {}

        static PropertyTarget Fixed(void* object, const TypeDesc& desc) {
            return PropertyTarget(
                [object]() -> const void* { return object; },
                [object] { return object; },
                desc
            );
        }

        const void* Read() const { return reader(); }
        void* Write() const { return writer(); }

        const TypeDesc& Desc() const noexcept { return *desc; }
    };
}
