#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <string>

namespace trp {

enum class ControllerFamily : int {
    Keyboard = 0,
    PlayStation3,
    PlayStation4,
    PlayStation5,
    PlayStationGeneric
};

struct DecodedPSGamepad {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool cross = false;    // [X] Silang
    bool square = false;   // [Kotak]
    bool triangle = false; // [Segitiga]
    bool circle = false;   // [Bulat]
    bool l1 = false;
    bool r1 = false;
    bool l2 = false;
    bool r2 = false;
    bool start = false;    // START / OPTIONS
    bool select = false;   // SELECT / SHARE
};

struct PlayerInputState {
    // Analog / 8-directional movement vector (magnitude clamped to [0, 1])
    Vector2 move{0.0f, 0.0f};

    // Edge-triggered directional presses (keyboard + D-pad + analog stick latch)
    bool upPressed = false;
    bool downPressed = false;
    bool leftPressed = false;
    bool rightPressed = false;

    // Action 1 (PlayStation [X] Cross / Face Down | P1: F | P2: K)
    bool action1Down = false;
    bool action1Pressed = false;

    // Action 2 (PlayStation [Kotak] Square / Face Left | P1: G | P2: L)
    bool action2Down = false;
    bool action2Pressed = false;

    // Dedicated PlayStation Face & Shoulder Buttons (PS3 / PS4 / PS5)
    bool psCrossDown = false;
    bool psCrossPressed = false;
    bool psSquareDown = false;
    bool psSquarePressed = false;
    bool psTriangleDown = false;
    bool psTrianglePressed = false;
    bool psCircleDown = false;
    bool psCirclePressed = false;

    bool l1Down = false;
    bool l1Pressed = false;
    bool r1Down = false;
    bool r1Pressed = false;
    bool l2Down = false;
    bool l2Pressed = false;
    bool r2Down = false;
    bool r2Pressed = false;

    // Keyboard-only action flags (useful for Tekken PS vs KB binding separation in Duel!)
    bool kbAction1Down = false;
    bool kbAction1Pressed = false;
    bool kbAction2Down = false;
    bool kbAction2Pressed = false;

    // Secondary cancel / back (PlayStation [Bulat] Circle | Esc)
    bool cancelPressed = false;

    // Pause (PlayStation START / OPTIONS | Esc / P)
    bool pausePressed = false;

    // Connection & display info
    bool gamepadConnected = false;
    bool rawDirectInputMode = false;
    int gamepadIndex = 0;
    ControllerFamily controllerFamily = ControllerFamily::Keyboard;
    std::string controllerTag = "[KB]"; // "[PS3]", "[PS4]", "[PS5]", "[PS]", or "[KB]"
    std::string gamepadName;
    std::string statusLabel;   // "PS3 Connected", "PS4 Connected", or "Keyboard Mode"
    std::string controlHint;   // Compact PlayStation or Keyboard control summary
};

class InputManager {
public:
    InputManager();

    // Register comprehensive Windows & Linux SDL_GameControllerDB mappings for PS3, PS3-base clones, PS4 & PS5!
    static void RegisterPlayStationMappings();

    // Pure testable helpers for PS3/PS4 identification & raw DirectInput decoding
    static ControllerFamily DetectControllerFamily(const char* rawName);
    static const char* GetControllerTag(ControllerFamily family);
    static DecodedPSGamepad DecodeRawDirectInputPS(ControllerFamily family,
                                                   const unsigned char* buttons, int buttonCount,
                                                   const unsigned char* hats, int hatCount);

    // Poll Raylib/GLFW gamepad (mapped + automatic raw PS3/PS4 DirectInput fallback) + keyboard
    void Update();

    // Access per-player state
    const PlayerInputState& GetState(PlayerId player) const;
    const PlayerInputState& GetState(int playerIndex) const;

    // Convenience global queries (either player pressed)
    bool IsAnyPausePressed() const;
    bool IsAnyConfirmPressed() const;
    bool IsAnyCancelPressed() const;
    bool IsAnyUpPressed() const;
    bool IsAnyDownPressed() const;
    bool IsAnyLeftPressed() const;
    bool IsAnyRightPressed() const;

    // Deadzone tuning for analog sticks
    void SetAnalogDeadzone(float deadzone);
    float GetAnalogDeadzone() const { return analogDeadzone_; }

    // Calibrated virtual 1280x720 mouse helpers for UI hover, click, and slider drag
    void SetViewportTransform(int destX, int destY, float scale);
    Vector2 GetMouseVirtualPos() const { return mouseVirtualPos_; }
    bool IsMouseMoved() const { return mouseMoved_; }
    bool IsMouseLeftPressed() const { return mouseLeftPressed_; }
    bool IsMouseLeftDown() const { return mouseLeftDown_; }
    bool IsMouseHovered(Rectangle rect) const;
    bool IsMouseClicked(Rectangle rect) const;
    bool IsMouseHeld(Rectangle rect) const;

private:
    struct AnalogLatch {
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
    };

    void UpdatePlayer(int index, int assignedJoystick);

    float analogDeadzone_ = 0.22f;
    float digitalStickThreshold_ = 0.55f;
    std::array<PlayerInputState, PLAYER_COUNT> states_{};
    std::array<AnalogLatch, PLAYER_COUNT> prevAnalog_{};
    std::array<DecodedPSGamepad, PLAYER_COUNT> prevPad_{};

    int viewDestX_ = 0;
    int viewDestY_ = 0;
    float viewScale_ = 1.0f;
    Vector2 mouseVirtualPos_{-1000.0f, -1000.0f};
    Vector2 prevMouseVirtualPos_{-1000.0f, -1000.0f};
    bool mouseInitialized_ = false;
    bool mouseMoved_ = false;
    bool mouseLeftPressed_ = false;
    bool mouseLeftDown_ = false;
};

} // namespace trp
