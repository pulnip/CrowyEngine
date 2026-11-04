#include <utility>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <gtest/gtest.h>

#include "SDLInputProvider.hpp"

using namespace Crowy;

namespace
{
    SDL_KeyboardEvent keyEvent(
        SDL_Scancode scancode,
        bool down,
        bool repeat = false
    ) {
        SDL_KeyboardEvent event{};
        event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        event.scancode = scancode;
        event.down = down;
        event.repeat = repeat;
        return event;
    }

    SDL_MouseButtonEvent buttonEvent(Uint8 button, bool down) {
        SDL_MouseButtonEvent event{};
        event.type =
            down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        event.button = button;
        event.down = down;
        return event;
    }

    SDL_MouseMotionEvent motionEvent(Vec2 at, Vec2 by) {
        SDL_MouseMotionEvent event{};
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.x = at.x;
        event.y = at.y;
        event.xrel = by.x;
        event.yrel = by.y;
        return event;
    }

    SDL_MouseWheelEvent wheelEvent(f32 notches) {
        SDL_MouseWheelEvent event{};
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.y = notches;
        event.direction = SDL_MOUSEWHEEL_NORMAL;
        return event;
    }
}

class SDLInputProviderTest: public ::testing::Test {
protected:
    SDLInputProvider provider;

    void Key(SDL_Scancode scancode, bool down, bool repeat = false) {
        provider.OnPlatformEvent(keyEvent(scancode, down, repeat));
    }
};

TEST_F(SDLInputProviderTest, RightAndLeftModifierMakeOneLogicalKey) {
    provider.NewFrame();
    Key(SDL_SCANCODE_LSHIFT, true);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::Shift));
    EXPECT_TRUE(provider.IsKeyPressed(KeyCode::Shift));

    provider.NewFrame();
    Key(SDL_SCANCODE_RSHIFT, true);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::Shift));
    EXPECT_FALSE(provider.IsKeyPressed(KeyCode::Shift));
    EXPECT_FALSE(provider.Raw().IsPressed(KeyCode::Shift));

    provider.NewFrame();
    Key(SDL_SCANCODE_LSHIFT, false);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::Shift));
    EXPECT_FALSE(provider.IsKeyReleased(KeyCode::Shift));
    EXPECT_FALSE(provider.Raw().IsReleased(KeyCode::Shift));

    provider.NewFrame();
    Key(SDL_SCANCODE_RSHIFT, false);
    EXPECT_FALSE(provider.IsKeyDown(KeyCode::Shift));
    EXPECT_TRUE(provider.IsKeyReleased(KeyCode::Shift));
    EXPECT_TRUE(provider.Raw().IsReleased(KeyCode::Shift));
    EXPECT_FALSE(provider.Raw().IsDown(KeyCode::Shift));
}

TEST_F(SDLInputProviderTest, AloneARightModifierIsTheLogicalKey) {
    for(const auto [scancode, code]: {
            std::pair{SDL_SCANCODE_RCTRL, KeyCode::Ctrl},
            std::pair{SDL_SCANCODE_RALT, KeyCode::Alt},
            std::pair{SDL_SCANCODE_RGUI, KeyCode::Gui},
            std::pair{SDL_SCANCODE_RSHIFT, KeyCode::Shift},
        }) {
        provider.NewFrame();
        Key(scancode, true);
        EXPECT_TRUE(provider.IsKeyDown(code));
        EXPECT_TRUE(provider.IsKeyPressed(code));

        provider.NewFrame();
        Key(scancode, false);
        EXPECT_FALSE(provider.IsKeyDown(code));
        EXPECT_TRUE(provider.IsKeyReleased(code));
    }
}

TEST_F(SDLInputProviderTest, BothSidesInOneFrameGiveOnePressAndOneRelease) {
    provider.NewFrame();
    Key(SDL_SCANCODE_LCTRL, true);
    Key(SDL_SCANCODE_RCTRL, true);
    EXPECT_TRUE(provider.IsKeyPressed(KeyCode::Ctrl));

    provider.NewFrame();
    Key(SDL_SCANCODE_LCTRL, false);
    Key(SDL_SCANCODE_RCTRL, false);
    EXPECT_TRUE(provider.IsKeyReleased(KeyCode::Ctrl));
    EXPECT_FALSE(provider.IsKeyDown(KeyCode::Ctrl));
}

TEST_F(SDLInputProviderTest, ARightModifierUnderTheGateReadsRawOnly) {
    provider.NewFrame({.keyboard = true});
    Key(SDL_SCANCODE_RALT, true);
    EXPECT_FALSE(provider.IsKeyDown(KeyCode::Alt));
    EXPECT_FALSE(provider.IsKeyPressed(KeyCode::Alt));
    EXPECT_TRUE(provider.Raw().IsDown(KeyCode::Alt));
    EXPECT_TRUE(provider.Raw().IsPressed(KeyCode::Alt));
}

TEST_F(SDLInputProviderTest, AReleaseUnderTheKeyboardGateShowsRawOnly) {
    provider.NewFrame();
    Key(SDL_SCANCODE_A, true);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::A));

    provider.NewFrame({.keyboard = true});
    Key(SDL_SCANCODE_A, false);
    EXPECT_FALSE(provider.IsKeyDown(KeyCode::A));
    EXPECT_FALSE(provider.IsKeyReleased(KeyCode::A));
    EXPECT_TRUE(provider.Raw().IsReleased(KeyCode::A));
    EXPECT_FALSE(provider.Raw().IsDown(KeyCode::A));
    EXPECT_FALSE(provider.IsKeyDownUngated(KeyCode::A));
}

TEST_F(SDLInputProviderTest, APressUnderTheGateIsHeldRawAndShownOnceItLifts) {
    provider.NewFrame({.keyboard = true});
    Key(SDL_SCANCODE_W, true);
    EXPECT_FALSE(provider.IsKeyPressed(KeyCode::W));
    EXPECT_TRUE(provider.Raw().IsPressed(KeyCode::W));
    EXPECT_TRUE(provider.IsKeyPressedUngated(KeyCode::W));

    provider.NewFrame();
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::W));
    EXPECT_FALSE(provider.IsKeyPressed(KeyCode::W));
    EXPECT_FALSE(provider.Raw().IsPressed(KeyCode::W));

    Key(SDL_SCANCODE_W, false);
    EXPECT_TRUE(provider.IsKeyReleased(KeyCode::W));
    EXPECT_TRUE(provider.Raw().IsReleased(KeyCode::W));
}

TEST_F(SDLInputProviderTest, AKeyRepeatIsNoEdge) {
    provider.NewFrame();
    Key(SDL_SCANCODE_A, true);

    provider.NewFrame();
    Key(SDL_SCANCODE_A, true, true);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::A));
    EXPECT_FALSE(provider.IsKeyPressed(KeyCode::A));
    EXPECT_FALSE(provider.Raw().IsPressed(KeyCode::A));
}

TEST_F(SDLInputProviderTest, MouseMotionAndWheelUnderTheMouseGateShowRawOnly) {
    provider.NewFrame({.mouse = true});
    provider.OnPlatformEvent(motionEvent({30.0f, 40.0f}, {3.0f, 4.0f}));
    provider.OnPlatformEvent(wheelEvent(2.0f));

    EXPECT_EQ(provider.GetMouseDPos(), (Vec2{0.0f, 0.0f}));
    EXPECT_EQ(provider.GetMouseWheel(), 0.0f);
    EXPECT_EQ(provider.Raw().GetMouseDPos(), (Vec2{3.0f, 4.0f}));
    EXPECT_EQ(provider.Raw().GetMouseWheel(), 2.0f);
    EXPECT_EQ(provider.GetMousePos(), (Vec2{30.0f, 40.0f}));
    EXPECT_EQ(provider.Raw().GetMousePos(), (Vec2{30.0f, 40.0f}));

    provider.NewFrame();
    provider.OnPlatformEvent(motionEvent({31.0f, 40.0f}, {1.0f, 0.0f}));
    provider.OnPlatformEvent(wheelEvent(1.0f));
    EXPECT_EQ(provider.GetMouseDPos(), (Vec2{1.0f, 0.0f}));
    EXPECT_EQ(provider.GetMouseWheel(), 1.0f);
    EXPECT_EQ(provider.Raw().GetMouseDPos(), (Vec2{1.0f, 0.0f}));
    EXPECT_EQ(provider.Raw().GetMouseWheel(), 1.0f);
}

TEST_F(SDLInputProviderTest, AButtonUnderTheMouseGateShowsRawOnly) {
    provider.NewFrame({.mouse = true});
    provider.OnPlatformEvent(buttonEvent(SDL_BUTTON_LEFT, true));
    EXPECT_FALSE(provider.IsKeyDown(MouseButton::LButton));
    EXPECT_FALSE(provider.IsKeyPressed(MouseButton::LButton));
    EXPECT_TRUE(provider.Raw().IsDown(MouseButton::LButton));
    EXPECT_TRUE(provider.Raw().IsPressed(MouseButton::LButton));

    provider.NewFrame({.mouse = true});
    provider.OnPlatformEvent(buttonEvent(SDL_BUTTON_LEFT, false));
    EXPECT_FALSE(provider.IsKeyReleased(MouseButton::LButton));
    EXPECT_TRUE(provider.Raw().IsReleased(MouseButton::LButton));
    EXPECT_FALSE(provider.Raw().IsDown(MouseButton::LButton));
}

TEST_F(SDLInputProviderTest, SynthesizedKeyCarriesBothSidesOfTheModifiers) {
    provider.NewFrame();
    Key(SDL_SCANCODE_RCTRL, true);
    Key(SDL_SCANCODE_LSHIFT, true);

    const auto event = provider.Synthesize(KeyInput{KeyCode::A, true}, 0);
    EXPECT_EQ(event.key.scancode, SDL_SCANCODE_A);
    EXPECT_EQ(event.key.mod, SDL_KMOD_RCTRL | SDL_KMOD_LSHIFT);

    const auto shiftUp =
        provider.Synthesize(KeyInput{KeyCode::Shift, false}, 0);
    EXPECT_EQ(shiftUp.key.mod, SDL_KMOD_RCTRL);
}

TEST_F(SDLInputProviderTest, ResetLetsGoOfEverythingHeld) {
    provider.NewFrame();
    Key(SDL_SCANCODE_RSHIFT, true);
    Key(SDL_SCANCODE_LSHIFT, true);
    provider.OnPlatformEvent(buttonEvent(SDL_BUTTON_RIGHT, true));

    provider.Reset();
    EXPECT_FALSE(provider.Raw().IsDown(KeyCode::Shift));
    EXPECT_FALSE(provider.Raw().IsDown(MouseButton::RButton));

    provider.NewFrame();
    Key(SDL_SCANCODE_LSHIFT, true);
    EXPECT_TRUE(provider.IsKeyPressed(KeyCode::Shift));
    Key(SDL_SCANCODE_RSHIFT, false);
    EXPECT_TRUE(provider.IsKeyDown(KeyCode::Shift));
}
