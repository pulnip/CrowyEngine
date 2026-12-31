#pragma once

#include <array>
#include <filesystem>

#include "StringUtil.hpp"

namespace Crowy
{
    struct BacklotKeyInventory {
        CStr key = "";
        usize instances = 0;
    };

    inline constexpr usize BacklotInstances = 1489;
    inline constexpr usize BacklotQuads = 179;
    inline constexpr usize BacklotKeyedQuads = 161;
    inline constexpr std::array BacklotKeys{
        BacklotKeyInventory{.key = "day", .instances = 1329},
        BacklotKeyInventory{.key = "evening", .instances = 1440},
        BacklotKeyInventory{.key = "sunset", .instances = 1440},
        BacklotKeyInventory{.key = "night", .instances = BacklotInstances},
    };

    std::filesystem::path backlotRoot();
}
