#pragma once

#include <array>
#include <span>

#include "Primitives.hpp"
#include "Puzzle.hpp"

namespace Crowy
{
    struct PuzzlePin;

    // tick 0 pins the build itself
    inline constexpr std::array<u64, 6>
        PinTicks{0, 1, 10, 60, 240, PuzzleHorizon};

    std::span<const PuzzlePin> puzzlePins();
    const PuzzlePin* findPin(PuzzleKind kind, PuzzleMode mode);
    Str formatHash(u64 hash);
    Str formatPin(const PuzzlePin& pin);
    // empty when the two agree
    Str firstDivergence(const PuzzlePin& pinned, const PuzzlePin& actual);

    struct PuzzlePin {
        PuzzleKind kind = PuzzleKind::KickerJump;
        PuzzleMode mode = PuzzleMode::Solution;
        // 0: not within the horizon
        u64 solvedAt = 0;
        std::array<u64, PinTicks.size()> hashes{};

        friend bool operator==(const PuzzlePin&, const PuzzlePin&) = default;
    };
}
