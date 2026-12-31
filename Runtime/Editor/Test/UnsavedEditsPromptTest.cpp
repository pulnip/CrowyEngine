#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "UnsavedEditsPrompt.hpp"

using namespace Crowy;

namespace
{
    class UnsavedEditsPromptTest: public testing::Test {
    protected:
        std::vector<OpenScene> opened;
        int saves = 0;
        int quits = 0;
        std::optional<Str> saveFails;
        UnsavedEditsPrompt prompt{
            {.save = [this]() -> std::expected<void, Str> {
                 ++saves;
                 if(saveFails)
                     return std::unexpected(*saveFails);

                 return {};
             },
             .open = [this](OpenScene open) { opened.push_back(open); },
             .quit = [this] { ++quits; }}
        };
    };
}

TEST_F(UnsavedEditsPromptTest, DiscardRunsTheRefusedOpenDroppingTheEdits) {
    prompt.AskOpen(OpenScene{"next.json"}, "a.json");
    ASSERT_TRUE(prompt.Asking());

    prompt.Resolve(UnsavedEditsPrompt::Choice::Discard);

    ASSERT_EQ(opened.size(), 1u);
    EXPECT_EQ(opened[0].path, "next.json");
    EXPECT_TRUE(opened[0].dropEdits);
    EXPECT_EQ(saves, 0);
    EXPECT_FALSE(prompt.Asking());
}

TEST_F(UnsavedEditsPromptTest, SaveThenQuitSavesFirst) {
    prompt.AskQuit("a.json");

    prompt.Resolve(UnsavedEditsPrompt::Choice::Save);

    EXPECT_EQ(saves, 1);
    EXPECT_EQ(quits, 1);
    EXPECT_FALSE(prompt.Asking());
}

TEST_F(UnsavedEditsPromptTest, AFailedSaveKeepsTheAskWithItsReason) {
    saveFails = "disk full";
    prompt.AskOpen(OpenScene{"next.json"}, "a.json");

    prompt.Resolve(UnsavedEditsPrompt::Choice::Save);

    EXPECT_TRUE(prompt.Asking());
    EXPECT_EQ(prompt.Error(), "disk full");
    EXPECT_TRUE(opened.empty());

    saveFails.reset();
    prompt.Resolve(UnsavedEditsPrompt::Choice::Save);

    ASSERT_EQ(opened.size(), 1u);
    EXPECT_FALSE(opened[0].dropEdits);
}

TEST_F(UnsavedEditsPromptTest, CancelRunsNothing) {
    prompt.AskQuit("a.json");

    prompt.Resolve(UnsavedEditsPrompt::Choice::Cancel);

    EXPECT_EQ(saves + quits + static_cast<int>(opened.size()), 0);
    EXPECT_FALSE(prompt.Asking());
}
