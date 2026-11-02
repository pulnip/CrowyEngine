#include <gtest/gtest.h>

#include "EditorModes.hpp"
#include "ProbePacing.hpp"

using namespace Crowy;
using enum EditorMode;
using enum EscapeAction;

namespace
{
    constexpr auto Handle = true;
    constexpr auto Selected = true;

    EditorModes exploring() {
        EditorModes modes;
        (void)modes.Enter(Explore);

        return modes;
    }
}

TEST(EscapeAction, AHeldHandleIsCancelledFirstInAnyMode) {
    EXPECT_EQ(escapeActionOf(Handle, Selected, Explore), CancelHandle);
    EXPECT_EQ(escapeActionOf(Handle, !Selected, Peek), CancelHandle);
    EXPECT_EQ(escapeActionOf(Handle, Selected, Panel), CancelHandle);
    EXPECT_EQ(escapeActionOf(Handle, !Selected, Panel), CancelHandle);
}

TEST(EscapeAction, ExploreAndPeekEnterPanelWhateverIsSelected) {
    EXPECT_EQ(escapeActionOf(!Handle, Selected, Explore), EnterPanel);
    EXPECT_EQ(escapeActionOf(!Handle, !Selected, Explore), EnterPanel);
    EXPECT_EQ(escapeActionOf(!Handle, Selected, Peek), EnterPanel);
    EXPECT_EQ(escapeActionOf(!Handle, !Selected, Peek), EnterPanel);
}

TEST(EscapeAction, PanelClearsASelectionThenIsLeft) {
    EXPECT_EQ(escapeActionOf(!Handle, Selected, Panel), ClearSelection);
    EXPECT_EQ(escapeActionOf(!Handle, !Selected, Panel), LeavePanel);
}

TEST(EditorModes, StartsInPanelWhichShowsTheDockAndHoldsTheMouseAndKeys) {
    const EditorModes modes;

    EXPECT_EQ(modes.Mode(), Panel);
    EXPECT_FALSE(modes.Wants().relativeMouse);
    EXPECT_TRUE(modes.Wants().panels);
    EXPECT_TRUE(modes.Wants().uiHasMouse);
    EXPECT_TRUE(modes.Wants().uiHasKeyboard);
}

TEST(EditorModes, EveryModeWantsWhatItIsFor) {
    const auto explore = wantsOf(Explore);
    const auto peek = wantsOf(Peek);
    const auto panel = wantsOf(Panel);

    EXPECT_TRUE(explore.relativeMouse);
    EXPECT_FALSE(explore.gizmo);

    EXPECT_FALSE(peek.relativeMouse);
    EXPECT_TRUE(peek.gizmo);
    EXPECT_FALSE(peek.uiHasMouse);

    EXPECT_TRUE(panel.panels);
    EXPECT_TRUE(panel.uiHasMouse);
    EXPECT_TRUE(panel.uiHasKeyboard);
    EXPECT_FALSE(panel.relativeMouse);
    EXPECT_TRUE(panel.gizmo);
    EXPECT_TRUE(panel.imageMouse);
    EXPECT_FALSE(explore.imageMouse);
    EXPECT_FALSE(peek.imageMouse);
}

TEST(UiCapture, PanelHandsTheMouseToTheImageOnlyWhereItIsHot) {
    const auto panel = wantsOf(Panel);

    EXPECT_TRUE(captureOf(panel, false, false).mouse);
    EXPECT_FALSE(captureOf(panel, true, false).mouse);
    EXPECT_FALSE(captureOf(panel, true, true).mouse);
}

TEST(UiCapture, PanelHandsTheKeysToTheImageOnlyWhileAPressIsHeld) {
    const auto panel = wantsOf(Panel);

    EXPECT_TRUE(captureOf(panel, false, false).keyboard);
    EXPECT_TRUE(captureOf(panel, true, false).keyboard);
    EXPECT_FALSE(captureOf(panel, true, true).keyboard);
}

TEST(UiCapture, ExploreAndPeekLeaveTheUiWhatTheyWant) {
    for(const auto mode: {Explore, Peek}) {
        EXPECT_FALSE(captureOf(wantsOf(mode), true, true).mouse);
        EXPECT_FALSE(captureOf(wantsOf(mode), true, true).keyboard);
    }
}

TEST(EditorModes, AChangeReleasesTheHoldAndSpendsTheEdges) {
    auto modes = exploring();

    const auto change = modes.Enter(Panel);

    EXPECT_TRUE(change.changed);
    EXPECT_TRUE(change.releaseHold);
    EXPECT_TRUE(change.consumeEdge);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, EnteringTheModeItIsInAsksNothing) {
    EditorModes modes;

    const auto same = modes.Enter(Panel);

    EXPECT_FALSE(same.changed);
    EXPECT_FALSE(same.releaseHold);
    EXPECT_FALSE(same.consumeEdge);
}

TEST(EditorModes, EscInTheStartingPanelLeavesForExplore) {
    EditorModes modes;

    const auto leave = modes.Escape(!Handle, !Selected);

    EXPECT_EQ(leave.action, LeavePanel);
    EXPECT_TRUE(leave.transition.changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, EscEntersPanelFromExploreAndLeavesItAgain) {
    auto modes = exploring();

    const auto enter = modes.Escape(!Handle, !Selected);
    EXPECT_EQ(enter.action, EnterPanel);
    EXPECT_TRUE(enter.transition.changed);
    EXPECT_EQ(modes.Mode(), Panel);

    const auto leave = modes.Escape(!Handle, !Selected);
    EXPECT_EQ(leave.action, LeavePanel);
    EXPECT_TRUE(leave.transition.changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, EscInExploreWithASelectionKeepsItAndEntersPanel) {
    auto modes = exploring();

    const auto result = modes.Escape(!Handle, Selected);

    EXPECT_EQ(result.action, EnterPanel);
    EXPECT_TRUE(result.transition.changed);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, EscInPanelWithASelectionClearsItAndStaysPut) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Panel).changed);

    const auto result = modes.Escape(!Handle, Selected);

    EXPECT_EQ(result.action, ClearSelection);
    EXPECT_FALSE(result.transition.changed);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, EscInPanelWithAHeldHandleCancelsItAndStaysPut) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Panel).changed);

    const auto result = modes.Escape(Handle, !Selected);

    EXPECT_EQ(result.action, CancelHandle);
    EXPECT_FALSE(result.transition.changed);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, EscWithAHeldHandleCancelsItAndStaysPut) {
    auto modes = exploring();
    ASSERT_TRUE(modes.PollAlt(true, true).changed);

    const auto result = modes.Escape(Handle, Selected);

    EXPECT_EQ(result.action, CancelHandle);
    EXPECT_FALSE(result.transition.changed);
    EXPECT_EQ(modes.Mode(), Peek);
}

TEST(EditorModes, EscInPeekWithASelectionKeepsItAndOpensPanel) {
    auto modes = exploring();
    ASSERT_TRUE(modes.PollAlt(true, true).changed);

    const auto result = modes.Escape(!Handle, Selected);

    EXPECT_EQ(result.action, EnterPanel);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, AltPressedPeeksAndAltLetGoReturns) {
    auto modes = exploring();

    const auto press = modes.PollAlt(true, true);
    EXPECT_TRUE(press.changed);
    EXPECT_TRUE(press.releaseHold);
    EXPECT_EQ(modes.Mode(), Peek);

    EXPECT_FALSE(modes.PollAlt(false, true).changed);
    EXPECT_EQ(modes.Mode(), Peek);

    const auto release = modes.PollAlt(false, false);
    EXPECT_TRUE(release.changed);
    EXPECT_TRUE(release.releaseHold);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, AltTappedWithinOneFrameStillPeeksForAFrame) {
    auto modes = exploring();

    EXPECT_TRUE(modes.PollAlt(true, false).changed);
    EXPECT_EQ(modes.Mode(), Peek);

    EXPECT_TRUE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, AltOnlyPeeksFromExplore) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Panel).changed);

    EXPECT_FALSE(modes.PollAlt(true, true).changed);
    EXPECT_EQ(modes.Mode(), Panel);
    EXPECT_FALSE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Panel);
}

TEST(EditorModes, AltHeldThroughPanelDoesNotPeekWhenPanelIsLeft) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Panel).changed);
    ASSERT_TRUE(modes.Escape(!Handle, !Selected).transition.changed);

    // Alt is down but no press came in Explore
    EXPECT_FALSE(modes.PollAlt(false, true).changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, APeekSetByHandHoldsWithNoAltDown) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Peek).changed);

    EXPECT_FALSE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Peek);
}

TEST(EditorModes, ARealAltLetGoEndsAPeekSetByHand) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Peek).changed);

    EXPECT_FALSE(modes.PollAlt(true, true).changed);
    EXPECT_EQ(modes.Mode(), Peek);
    EXPECT_TRUE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, ARealAltAlreadyDownWhenPeekIsSetByHandEndsItWhenLetGo) {
    auto modes = exploring();
    ASSERT_TRUE(modes.Enter(Panel).changed);
    ASSERT_FALSE(modes.PollAlt(true, true).changed);
    ASSERT_TRUE(modes.Enter(Peek).changed);

    EXPECT_FALSE(modes.PollAlt(false, true).changed);
    EXPECT_EQ(modes.Mode(), Peek);
    EXPECT_TRUE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, PeekSetByHandDuringAnAltPeekStillEndsWithTheAlt) {
    auto modes = exploring();
    ASSERT_TRUE(modes.PollAlt(true, true).changed);
    ASSERT_FALSE(modes.Enter(Peek).changed);

    EXPECT_FALSE(modes.PollAlt(false, true).changed);
    EXPECT_TRUE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Explore);
}

TEST(EditorModes, LeavingPeekByEscForgetsTheAltThatBroughtItIn) {
    auto modes = exploring();
    ASSERT_TRUE(modes.PollAlt(true, true).changed);
    ASSERT_TRUE(modes.Escape(!Handle, !Selected).transition.changed);
    ASSERT_TRUE(modes.Escape(!Handle, !Selected).transition.changed);
    ASSERT_TRUE(modes.Enter(Peek).changed);

    EXPECT_FALSE(modes.PollAlt(false, false).changed);
    EXPECT_EQ(modes.Mode(), Peek);
}

TEST(HeldKeyMask, AKeyHeldAtTheChangeStaysMaskedUntilItIsLetGo) {
    HeldKeyMask mask;
    HeldKeyMask::Keys held;
    held.set(static_cast<usize>(KeyCode::W));
    mask.Arm(held);

    EXPECT_TRUE(mask.Update(held).test(static_cast<usize>(KeyCode::W)));
    EXPECT_TRUE(mask.Update(held).test(static_cast<usize>(KeyCode::W)));
    EXPECT_FALSE(mask.Update({}).test(static_cast<usize>(KeyCode::W)));
    // pressed again, it flies
    EXPECT_FALSE(mask.Update(held).test(static_cast<usize>(KeyCode::W)));
}

TEST(HeldKeyMask, AKeyPressedAfterTheChangeIsNotMasked) {
    HeldKeyMask mask;
    mask.Arm({});
    HeldKeyMask::Keys held;
    held.set(static_cast<usize>(KeyCode::D));

    EXPECT_TRUE(mask.Update(held).none());
}

TEST(ProbePacing, PicksAtMostFifteenTimesASecondWhileTheViewMoves) {
    ProbePacing pacing;
    ViewPose pose;
    int picks = 0;

    // two seconds of 120 Hz frames, the view moving each one
    for(int frame = 0; frame < 240; ++frame) {
        pose.yaw += 0.01f;
        if(pacing.Due(1.0 / 120.0, pose))
            ++picks;
    }

    EXPECT_GE(picks, 28);
    EXPECT_LE(picks, 31);
}

TEST(ProbePacing, AStillViewIsPickedAgainOnlyWhenTheLastPickIsStale) {
    ProbePacing pacing;
    const ViewPose pose;
    int picks = 0;

    for(int frame = 0; frame < 240; ++frame) {
        if(pacing.Due(1.0 / 120.0, pose))
            ++picks;
    }

    // the first, then one every half second
    EXPECT_GE(picks, 3);
    EXPECT_LE(picks, 5);
}

TEST(ProbePacing, AResetPicksOnTheNextFrame) {
    ProbePacing pacing;
    const ViewPose pose;
    ASSERT_TRUE(pacing.Due(1.0, pose));
    ASSERT_FALSE(pacing.Due(1.0 / 120.0, pose));

    pacing.Reset();

    EXPECT_TRUE(pacing.Due(1.0 / 120.0, pose));
}
