#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <string>

namespace trp {

struct PlayerInputState {
    // Analog / 8-directional movement vector (magnitude clamped to [0, 1])
    Vector2 move{0.0f, 0.0f};

    // Edge-triggered directional presses (keyboard + D-pad + analog stick latch)
    bool upPressed = false;
    bool downPressed = false;
    bool leftPressed = false;
    bool rightPressed = false;

    // Action 1 (Gamepad A / Face Down | P1: F | P2: K)
    bool action1Down = false;
    bool action1Pressed = false;

    // Action 2 (Gamepad X / Face Left | P1: G | P2: L)
    bool action2Down = false;
    bool action2Pressed = false;

    // Secondary cancel / back (Gamepad B / Face Right | Esc)
    bool cancelPressed = false;

    // Pause (Gamepad Start | Esc / P)
    bool pausePressed = false;

    // Connection & display info
    bool gamepadConnected = false;
    int gamepadIndex = 0;
    std::string gamepadName;
    std::string statusLabel;   // "Connected" or "Keyboard Mode"
    std::string controlHint;   // Compact control summary
};

class InputManager {
public:
    InputManager();

    // Poll Raylib gamepad + keyboard state once per frame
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

private:
    struct AnalogLatch {
        bool up = false;
        bool down = false;
        bool left = false;
        bool right = false;
    };

    void UpdatePlayer(int index);

    float analogDeadzone_ = 0.22f;
    float digitalStickThreshold_ = 0.55f;
    std::array<PlayerInputState, PLAYER_COUNT> states_{};
    std::array<AnalogLatch, PLAYER_COUNT> prevAnalog_{};
};

} // namespace trp
