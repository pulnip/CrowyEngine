#pragma once

#include <expected>
#include <stdexcept>
#include <utility>

#include "Primitives.hpp"

namespace Crowy
{
    template<typename T>
    T valueOrThrow(std::expected<T, Str> result) {
        if(!result)
            throw std::runtime_error(std::move(result).error());

        return std::move(result).value();
    }
}
