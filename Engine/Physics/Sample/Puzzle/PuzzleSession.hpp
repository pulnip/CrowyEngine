#pragma once

#include <memory>
#include <vector>

#include "PhysicsRuntime.hpp"
#include "PhysicsWorld.hpp"
#include "Primitives.hpp"
#include "Puzzle.hpp"
#include "PuzzlePins.hpp"
#include "Semantics.hpp"

namespace Crowy
{
    using HingeHandles = std::vector<HingeHandle>;

    struct PuzzleStatus {
        u64 tick = 0;
        u64 hash = 0;
        bool solved = false;
        // 0 while unsolved
        u64 solvedAt = 0;
        u32 checkpointsMatched = 0;
        u32 checkpointsMissed = 0;
        u32 eventsApplied = 0;

        friend bool operator==(const PuzzleStatus&, const PuzzleStatus&) =
            default;
    };

    class PuzzleSession {
    private:
        RAII<PhysicsWorld> world;
        Puzzle puzzle;
        PuzzleMode mode = PuzzleMode::Solution;
        BodyHandles bodies;
        HingeHandles hinges;
        usize nextRelease = 0;
        const PuzzlePin* pin = nullptr;
        PuzzlePin actual;
        PuzzleStatus status;

    public:
        ~PuzzleSession();
        CROWY_DECLARE_PINNED(PuzzleSession)

        PuzzleSession(
            PhysicsRuntime& runtime,
            PuzzleKind kind,
            PuzzleMode mode
        );
        PuzzleSession(PhysicsRuntime& runtime, Puzzle puzzle, PuzzleMode mode);

        void Tick();

        const Puzzle& GetPuzzle() const noexcept { return puzzle; }
        PuzzleMode GetMode() const noexcept { return mode; }
        const PhysicsWorld& GetWorld() const noexcept { return *world; }
        const PuzzleStatus& GetStatus() const noexcept { return status; }
        const PuzzlePin* GetPin() const noexcept { return pin; }
        const PuzzlePin& GetActualPin() const noexcept { return actual; }
        BodyHandle HandleOf(u32 body) const;
        HingeHandle HingeHandleOf(u32 hinge) const;

    private:
        void applyReleases();
        void driveTracks();
        void latchGoal();
        void checkpoint();
    };
}
