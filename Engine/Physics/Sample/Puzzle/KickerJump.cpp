#include "PuzzleContent.hpp"

namespace Crowy
{
    Puzzle makeKickerJump() {
        using enum PieceRole;

        constexpr BodyPose GateRest{.position = {-1.1192741f, 1.68f, 0.0f}};
        constexpr BodyPose KickerRest{.position = {0.12f, 0.6f, 0.0f}};

        return Puzzle{
            .kind = PuzzleKind::KickerJump,
            .task = "raise the kicker, then open the gate",
            .bodies =
                {
                    staticBox(
                        "floor",
                        Ground,
                        {1.5f, 0.25f, 1.5f},
                        {0.0f, -0.25f, 0.0f}
                    ),
                    // 40 degrees
                    PuzzleBody{
                        .name = "ramp",
                        .role = Wall,
                        .desc =
                            BodyDesc{
                                .shape = BoxShape{{0.95f, 0.05f, 0.2f}},
                                .pose =
                                    BodyPose{
                                        .position =
                                            {-0.72497493f, 1.0759279f, 0.0f},
                                        .rotation =
                                            {0.0f,
                                             0.0f,
                                             -0.34202014f,
                                             0.93969262f},
                                    },
                                .motion = BodyMotion::Static,
                                .friction = 0.6f,
                            },
                    },
                    staticBox(
                        "runway",
                        Wall,
                        {0.2f, 0.3f, 0.2f},
                        {0.02f, 0.3f, 0.0f},
                        0.6f
                    ),
                    PuzzleBody{
                        .name = "gate",
                        .role = Mover,
                        .desc =
                            BodyDesc{
                                .shape = BoxShape{{0.05f, 0.15f, 0.2f}},
                                .pose = GateRest,
                                .motion = BodyMotion::Kinematic,
                                .friction = 0.0f,
                            },
                    },
                    PuzzleBody{
                        .name = "kicker",
                        .role = Mover,
                        .desc =
                            BodyDesc{
                                .shape = CompoundShape{{
                                    CompoundPart{
                                        .halfExtent = {0.3f, 0.05f, 0.2f},
                                        .pose =
                                            {.position = {0.2f, -0.05f, 0.0f}},
                                    },
                                }},
                                .pose = KickerRest,
                                .motion = BodyMotion::Kinematic,
                                .friction = 0.6f,
                            },
                    },
                    staticBox(
                        "frontWall",
                        Wall,
                        {0.02f, 0.385f, 0.25f},
                        {0.67f, 0.385f, 0.0f},
                        0.0f
                    ),
                    staticBox(
                        "cupFloor",
                        Goal,
                        {0.345f, 0.25f, 0.25f},
                        {1.035f, 0.25f, 0.0f}
                    ),
                    staticBox(
                        "backWall",
                        Wall,
                        {0.05f, 0.45f, 0.25f},
                        {1.43f, 0.45f, 0.0f}
                    ),
                    PuzzleBody{
                        .name = "marble",
                        .role = Payload,
                        .desc =
                            BodyDesc{
                                .shape = SphereShape{0.1f},
                                .pose =
                                    BodyPose{
                                        .position =
                                            {-1.2692741f, 1.7284602f, 0.0f},
                                    },
                                .mass = 1.0f,
                                .friction = 0.6f,
                                .angularDamping = 0.05f,
                            },
                    },
                },
            .zones =
                {
                    PuzzleZone{
                        .name = "cup",
                        .center = {1.035f, 0.57f, 0.0f},
                        .halfExtent = {0.315f, 0.05f, 0.2f},
                    },
                },
            .solution =
                PuzzleScript{
                    .tracks =
                        {
                            PoseTrack{
                                .body = 4,
                                .keys =
                                    {
                                        PoseKey{.tick = 10, .pose = KickerRest},
                                        PoseKey{
                                            .tick = 40,
                                            .pose =
                                                {
                                                    .position =
                                                        KickerRest.position,
                                                    .rotation =
                                                        {0.0f,
                                                         0.0f,
                                                         0.25881905f,
                                                         0.96592583f},
                                                },
                                        },
                                    },
                            },
                            PoseTrack{
                                .body = 3,
                                .keys =
                                    {
                                        PoseKey{.tick = 60, .pose = GateRest},
                                        PoseKey{
                                            .tick = 64,
                                            .pose =
                                                {
                                                    .position =
                                                        {-1.1192741f,
                                                         2.03f,
                                                         0.0f},
                                                },
                                            .easing = Easing::Linear,
                                        },
                                    },
                            },
                        },
                },
            .control =
                PuzzleScript{
                    .tracks =
                        {
                            PoseTrack{
                                .body = 3,
                                .keys =
                                    {
                                        PoseKey{.tick = 60, .pose = GateRest},
                                        PoseKey{
                                            .tick = 64,
                                            .pose =
                                                {
                                                    .position =
                                                        {-1.1192741f,
                                                         2.03f,
                                                         0.0f},
                                                },
                                            .easing = Easing::Linear,
                                        },
                                    },
                            },
                        },
                },
            .goal = PuzzleGoal{.body = 8, .zone = 0},
        };
    }
}
