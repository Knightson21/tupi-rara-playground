#include "core/InputManager.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace {
    struct KeyboardBindings {
        int up;
        int down;
        int left;
        int right;
        int action1;
        int action2;
        const char* hint;
    };

    constexpr KeyboardBindings P1_KEYS = {
        KEY_W, KEY_S, KEY_A, KEY_D, KEY_F, KEY_G, "WASD + F / G"
    };

    constexpr KeyboardBindings P2_KEYS = {
        KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_K, KEY_L, "Arrows + K / L"
    };

    std::string ShortenGamepadName(const char* rawName, int index) {
        if (!rawName || rawName[0] == '\0') {
            return "Gamepad #" + std::to_string(index + 1);
        }
        std::string name(rawName);
        if (name.size() > 24) {
            name = name.substr(0, 21) + "...";
        }
        return name;
    }
}

InputManager::InputManager() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        states_[i].gamepadIndex = i;
    }
}

void InputManager::SetAnalogDeadzone(float deadzone) {
    analogDeadzone_ = std::clamp(deadzone, 0.05f, 0.6f);
}

void InputManager::SetViewportTransform(int destX, int destY, float scale) {
    viewDestX_ = destX;
    viewDestY_ = destY;
    viewScale_ = (scale > 0.001f) ? scale : 1.0f;
}

void InputManager::Update() {
    Vector2 rawMouse = GetMousePosition();
    Vector2 nextVirtual{
        (rawMouse.x - static_cast<float>(viewDestX_)) / viewScale_,
        (rawMouse.y - static_cast<float>(viewDestY_)) / viewScale_
    };

    if (!mouseInitialized_) {
        prevMouseVirtualPos_ = nextVirtual;
        mouseVirtualPos_ = nextVirtual;
        mouseMoved_ = false;
        mouseInitialized_ = true;
    } else {
        prevMouseVirtualPos_ = mouseVirtualPos_;
        mouseVirtualPos_ = nextVirtual;
        float dx = mouseVirtualPos_.x - prevMouseVirtualPos_.x;
        float dy = mouseVirtualPos_.y - prevMouseVirtualPos_.y;
        mouseMoved_ = (dx * dx + dy * dy) > 0.25f;
    }

    mouseLeftPressed_ = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    mouseLeftDown_ = IsMouseButtonDown(MOUSE_BUTTON_LEFT);

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        UpdatePlayer(i);
    }
}

bool InputManager::IsMouseHovered(Rectangle rect) const {
    return CheckCollisionPointRec(mouseVirtualPos_, rect);
}

bool InputManager::IsMouseClicked(Rectangle rect) const {
    return mouseLeftPressed_ && CheckCollisionPointRec(mouseVirtualPos_, rect);
}

bool InputManager::IsMouseHeld(Rectangle rect) const {
    return mouseLeftDown_ && CheckCollisionPointRec(mouseVirtualPos_, rect);
}

void InputManager::UpdatePlayer(int index) {
    PlayerInputState& state = states_[index];
    AnalogLatch& prevLatch = prevAnalog_[index];
    const KeyboardBindings& keys = (index == 0) ? P1_KEYS : P2_KEYS;

    state = PlayerInputState{};
    state.gamepadIndex = index;

    // 1. Check Gamepad availability (Gamepad 0 -> P1 Tupi, Gamepad 1 -> P2 Rara)
    state.gamepadConnected = IsGamepadAvailable(index);
    if (state.gamepadConnected) {
        state.gamepadName = ShortenGamepadName(GetGamepadName(index), index);
        state.statusLabel = "Connected";
        state.controlHint = "Stick/D-Pad + A / X";
    } else {
        state.gamepadName = "Keyboard";
        state.statusLabel = "Keyboard Mode";
        state.controlHint = keys.hint;
    }

    // 2. Movement vector: combine Gamepad Analog + D-Pad + Keyboard fallback
    Vector2 moveVec{0.0f, 0.0f};

    bool gpUpNow = false;
    bool gpDownNow = false;
    bool gpLeftNow = false;
    bool gpRightNow = false;

    if (state.gamepadConnected) {
        float ax = GetGamepadAxisMovement(index, GAMEPAD_AXIS_LEFT_X);
        float ay = GetGamepadAxisMovement(index, GAMEPAD_AXIS_LEFT_Y);
        float mag = std::sqrt(ax * ax + ay * ay);

        if (mag > analogDeadzone_) {
            // Smooth rescaling outside radial deadzone
            float scaledMag = std::min(1.0f, (mag - analogDeadzone_) / (1.0f - analogDeadzone_));
            moveVec.x += (ax / mag) * scaledMag;
            moveVec.y += (ay / mag) * scaledMag;
        }

        gpUpNow = (ay < -digitalStickThreshold_);
        gpDownNow = (ay > digitalStickThreshold_);
        gpLeftNow = (ax < -digitalStickThreshold_);
        gpRightNow = (ax > digitalStickThreshold_);

        if (IsGamepadButtonDown(index, GAMEPAD_BUTTON_LEFT_FACE_UP))    moveVec.y -= 1.0f;
        if (IsGamepadButtonDown(index, GAMEPAD_BUTTON_LEFT_FACE_DOWN))  moveVec.y += 1.0f;
        if (IsGamepadButtonDown(index, GAMEPAD_BUTTON_LEFT_FACE_LEFT))  moveVec.x -= 1.0f;
        if (IsGamepadButtonDown(index, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) moveVec.x += 1.0f;

        state.upPressed    |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_LEFT_FACE_UP)    || (gpUpNow && !prevLatch.up);
        state.downPressed  |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_LEFT_FACE_DOWN)  || (gpDownNow && !prevLatch.down);
        state.leftPressed  |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_LEFT_FACE_LEFT)  || (gpLeftNow && !prevLatch.left);
        state.rightPressed |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || (gpRightNow && !prevLatch.right);

        // Action 1: Face Down (A / Cross)
        state.action1Down    |= IsGamepadButtonDown(index, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        state.action1Pressed |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);

        // Action 2: Face Left (X / Square)
        state.action2Down    |= IsGamepadButtonDown(index, GAMEPAD_BUTTON_RIGHT_FACE_LEFT);
        state.action2Pressed |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_RIGHT_FACE_LEFT);

        // Cancel: Face Right (B / Circle)
        state.cancelPressed  |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT);

        // Pause: Start (Middle Right)
        state.pausePressed   |= IsGamepadButtonPressed(index, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    }

    prevLatch.up = gpUpNow;
    prevLatch.down = gpDownNow;
    prevLatch.left = gpLeftNow;
    prevLatch.right = gpRightNow;

    // 3. Keyboard Fallback (always active simultaneously for seamless testing)
    if (IsKeyDown(keys.up))    moveVec.y -= 1.0f;
    if (IsKeyDown(keys.down))  moveVec.y += 1.0f;
    if (IsKeyDown(keys.left))  moveVec.x -= 1.0f;
    if (IsKeyDown(keys.right)) moveVec.x += 1.0f;

    state.upPressed    |= IsKeyPressed(keys.up);
    state.downPressed  |= IsKeyPressed(keys.down);
    state.leftPressed  |= IsKeyPressed(keys.left);
    state.rightPressed |= IsKeyPressed(keys.right);

    state.action1Down    |= IsKeyDown(keys.action1);
    state.action1Pressed |= IsKeyPressed(keys.action1);

    state.action2Down    |= IsKeyDown(keys.action2);
    state.action2Pressed |= IsKeyPressed(keys.action2);

    if (index == 0) {
        // Keyboard Pause shortcuts
        bool kbPause = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P);
        state.pausePressed  |= kbPause;
        state.cancelPressed |= IsKeyPressed(KEY_ESCAPE);
    }

    // Clamp movement vector length to 1.0f so diagonals aren't faster
    float len = std::sqrt(moveVec.x * moveVec.x + moveVec.y * moveVec.y);
    if (len > 1.0f) {
        moveVec.x /= len;
        moveVec.y /= len;
    }
    state.move = moveVec;
}

const PlayerInputState& InputManager::GetState(PlayerId player) const {
    return states_[static_cast<int>(player)];
}

const PlayerInputState& InputManager::GetState(int playerIndex) const {
    int clamped = std::clamp(playerIndex, 0, PLAYER_COUNT - 1);
    return states_[clamped];
}

bool InputManager::IsAnyPausePressed() const {
    return states_[0].pausePressed || states_[1].pausePressed;
}

bool InputManager::IsAnyConfirmPressed() const {
    return states_[0].action1Pressed || states_[1].action1Pressed ||
           IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE);
}

bool InputManager::IsAnyCancelPressed() const {
    return states_[0].cancelPressed || states_[1].cancelPressed;
}

bool InputManager::IsAnyUpPressed() const {
    return states_[0].upPressed || states_[1].upPressed;
}

bool InputManager::IsAnyDownPressed() const {
    return states_[0].downPressed || states_[1].downPressed;
}

bool InputManager::IsAnyLeftPressed() const {
    return states_[0].leftPressed || states_[1].leftPressed;
}

bool InputManager::IsAnyRightPressed() const {
    return states_[0].rightPressed || states_[1].rightPressed;
}

} // namespace trp
