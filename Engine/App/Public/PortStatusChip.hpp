#pragma once

#include "CommandPort.hpp"

namespace Crowy
{
    // steps with the drain count, never wall time, so a capture repeats its
    // pixels
    void drawPortStatusChip(const CommandPortStatus& status);
}
