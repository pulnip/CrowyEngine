#include <filesystem>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "MiniStage.hpp"
#include "StageLoad.hpp"

using namespace Crowy;

TEST(StageLoad, MissingRootThrowsNamingTheFile) {
    EXPECT_THAT(
        [] {
            loadStage(
                std::filesystem::temp_directory_path() /
                "StageLoadTest_no_such_root"
            );
        },
        testing::ThrowsMessage<std::runtime_error>(
            testing::HasSubstr("scene.json")
        )
    );
}

TEST(StageLoad, AModelDrawingWithAMaterialTheFileLacksThrows) {
    const auto stage = miniStage();
    const auto plan = planStageMaterials;

    // the lamp and its glow dropped: the table still names PaletteEmissive
    auto dropped = stage;
    std::erase_if(dropped.document.materials, [](const StageMaterial& row) {
        return row.id == "PaletteEmissive";
    });
    EXPECT_THAT(
        [&] { plan(dropped); },
        testing::ThrowsMessage<std::runtime_error>(
            testing::HasSubstr("PaletteEmissive")
        )
    );

    auto allGlow = stage;
    allGlow.document.materials[0].emissive = true;
    EXPECT_THAT(
        [&] { plan(allGlow); },
        testing::ThrowsMessage<std::runtime_error>(
            testing::HasSubstr("does not glow")
        )
    );

    auto strayedSlot = stage;
    strayedSlot.models[1].slots[0].material = "Chalk";
    EXPECT_THAT(
        [&] { plan(strayedSlot); },
        testing::ThrowsMessage<std::runtime_error>(
            testing::HasSubstr("'Chalk', which the file does not hold")
        )
    );
}
