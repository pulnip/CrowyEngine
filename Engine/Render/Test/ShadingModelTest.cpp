#include <gtest/gtest.h>

#include "ShadingModel.hpp"

using namespace Crowy;

TEST(ShadingModel, ToonLanesPackInTheOrderToonReadsThem) {
    constexpr ToonLanes lanes{
        .shadowThreshold = 0.1f,
        .highlightSize = 0.2f,
        .rimStrength = 0.3f,
        .rimWidth = 0.4f,
        .shadeTint = {0.5f, 0.6f, 0.7f}
    };

    EXPECT_EQ(toonCustom0(lanes), (Vec4{0.1f, 0.2f, 0.3f, 0.4f}));
    EXPECT_EQ(toonCustom1(lanes), (Vec4{0.5f, 0.6f, 0.7f, 0.0f}));

    constexpr auto defaults = ToonLanes{};
    EXPECT_GT(toonCustom0(defaults).x, 0.0f);
    EXPECT_GT(toonCustom1(defaults).x + toonCustom1(defaults).y, 0.0f);
}
