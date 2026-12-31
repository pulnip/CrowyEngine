#pragma once

#include <string_view>
#include <vector>

#include "EnumUtil.hpp"
#include "PhysicsTypes.hpp"
#include "Primitives.hpp"

namespace Crowy
{
    struct Puzzle;
    struct PuzzleBody;
    struct PuzzleHinge;
    struct PuzzleZone;
    struct PoseKey;
    struct PoseTrack;
    struct HingeRelease;
    struct PuzzleScript;

    using PuzzleBodies = std::vector<PuzzleBody>;
    using PuzzleHinges = std::vector<PuzzleHinge>;
    using PuzzleZones = std::vector<PuzzleZone>;
    using PoseKeys = std::vector<PoseKey>;
    using PoseTracks = std::vector<PoseTrack>;
    using HingeReleases = std::vector<HingeRelease>;
    using Waters = std::vector<WaterDesc>;

    inline constexpr u64 PuzzleHorizon = 600;
    inline constexpr f32 PuzzleHalfWidth = 1.5f;
    inline constexpr f32 PuzzleHeight = 3.5f;

    enum class PuzzleKind : u8 {
        KickerJump,
        TiltTray,
        CarriedScoop,
        SwingCut,
        LeverCatapult,
        BuoyPop,
    };

    enum class PuzzleMode : u8 {
        Solution,
        // the solution without the move that works the mechanism
        Control,
    };

    enum class PieceRole : u8 {
        Ground,
        Wall,
        Mover,
        Lever,
        Weight,
        Payload,
        Goal,
    };

    enum class Easing : u8 {
        Linear,
        Smooth,
        EaseIn,
        EaseOut,
    };

    Puzzle makePuzzle(PuzzleKind kind);
    const PuzzleScript& scriptOf(const Puzzle& puzzle, PuzzleMode mode);
    // after the Step that ends at `tick`
    BodyPose poseAt(const PoseTrack& track, const BodyPose& start, u64 tick);
    inline constexpr usize eventCountOf(const PuzzleScript& script);

    struct PuzzleBody {
        std::string_view name;
        PieceRole role = PieceRole::Wall;
        BodyDesc desc;
    };

    // a session fills desc.body from `body`
    struct PuzzleHinge {
        u32 body = 0;
        HingeDesc desc;
        // drawn as a rod while it holds
        bool tethered = false;
    };

    struct PuzzleZone {
        std::string_view name;
        Vec3 center = zeros();
        Vec3 halfExtent{0.5f, 0.5f, 0.5f};
    };

    // reached after the Step that ends at `tick`
    struct PoseKey {
        u64 tick = 0;
        BodyPose pose;
        Easing easing = Easing::Smooth;
    };

    // rising keys, held after the last
    struct PoseTrack {
        u32 body = 0;
        PoseKeys keys;
    };

    // released at the world's `tick`, before it steps
    struct HingeRelease {
        u64 tick = 0;
        u32 hinge = 0;
    };

    struct PuzzleScript {
        PoseTracks tracks;
        HingeReleases releases;
    };

    struct PuzzleGoal {
        u32 body = 0;
        u32 zone = 0;
    };

    struct Puzzle {
        PuzzleKind kind = PuzzleKind::KickerJump;
        std::string_view task;
        PuzzleBodies bodies;
        PuzzleHinges hinges;
        PuzzleZones zones;
        Waters waters;
        PuzzleScript solution;
        PuzzleScript control;
        PuzzleGoal goal;
    };

    inline constexpr usize eventCountOf(const PuzzleScript& script) {
        return script.releases.size();
    }

    // clang-format off
    CROWY_ENUM_BEGIN(PuzzleKind)
        CROWY_ENUM_VALUE(KickerJump)
        CROWY_ENUM_VALUE(TiltTray)
        CROWY_ENUM_VALUE(CarriedScoop)
        CROWY_ENUM_VALUE(SwingCut)
        CROWY_ENUM_VALUE(LeverCatapult)
        CROWY_ENUM_VALUE(BuoyPop)
    CROWY_ENUM_END()

    CROWY_ENUM_BEGIN(PuzzleMode)
        CROWY_ENUM_VALUE(Solution)
        CROWY_ENUM_VALUE(Control)
    CROWY_ENUM_END()

    CROWY_ENUM_BEGIN(PieceRole)
        CROWY_ENUM_VALUE(Ground)
        CROWY_ENUM_VALUE(Wall)
        CROWY_ENUM_VALUE(Mover)
        CROWY_ENUM_VALUE(Lever)
        CROWY_ENUM_VALUE(Weight)
        CROWY_ENUM_VALUE(Payload)
        CROWY_ENUM_VALUE(Goal)
    CROWY_ENUM_END()

    CROWY_ENUM_BEGIN(Easing)
        CROWY_ENUM_VALUE(Linear)
        CROWY_ENUM_VALUE(Smooth)
        CROWY_ENUM_VALUE(EaseIn)
        CROWY_ENUM_VALUE(EaseOut)
    CROWY_ENUM_END()
    // clang-format on
}
