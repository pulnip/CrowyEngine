#include <algorithm>
#include <numbers>

#include <gtest/gtest.h>

#include "BacklotContent.hpp"
#include "StageScene.hpp"

using namespace Crowy;

TEST(BacklotCuts, CutsTakeTheEnginesSignsAndFittedNearPlanes) {
    const auto stage = loadStage(backlotRoot());
    const auto cuts = makeStageCuts(stage);
    const auto named = [&](StrView name) -> const StageCut& {
        return *std::ranges::find(cuts, name, &StageCut::name);
    };
    ASSERT_EQ(cuts.size(), stage.document.cameras.size());
    EXPECT_EQ(stage.sprites.size(), 1u);

    const auto& establishing = named("establishing");
    EXPECT_NEAR(establishing.yaw, std::numbers::pi_v<f32> / 4, 1e-4f);
    EXPECT_NEAR(establishing.pitch, 0.2793f, 1e-4f);
    EXPECT_NEAR(establishing.fovY, 0.6981f, 1e-4f);
    EXPECT_FLOAT_EQ(establishing.nearZ, 1.0f);
    // half the 1.42 m between the street camera and the nearest box
    EXPECT_NEAR(named("street").nearZ, 0.71f, 1e-3f);

    const auto& plan = named("plan");
    EXPECT_TRUE(plan.orthographic);
    EXPECT_FLOAT_EQ(plan.orthoHalfHeight, 52.0f);
    EXPECT_NEAR(plan.pitch, std::numbers::pi_v<f32> / 2, 1e-5f);
}
