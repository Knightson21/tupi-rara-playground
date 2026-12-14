#include "core/InputManager.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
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
        KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_K, KEY_L, "Panah + K / L"
    };

    std::string ToLowerStr(const char* s) {
        if (!s) return "";
        std::string out(s);
        for (char& c : out) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        return out;
    }

    std::string ShortenGamepadName(const char* rawName, ControllerFamily family, int index) {
        if (!rawName || rawName[0] == '\0') {
            return std::string(InputManager::GetControllerTag(family)) + " Stik #" + std::to_string(index + 1);
        }
        std::string name(rawName);
        if (name.size() > 24) {
            name = name.substr(0, 21) + "...";
        }
        return name;
    }

    // Comprehensive SDL_GameControllerDB mappings for Sony PS3, PS3-base USB/Wireless clones
    // (DragonRise, ShanWan, Gasia, Twin USB, GreenAsia, DsHidMini, SCP), Sony PS4 (DS4 v1/v2/BT/Dongle),
    // and Sony PS5 DualSense on Windows & Linux!
    constexpr const char* PLAYSTATION_GAMEPAD_MAPPINGS =
        // --- PS3 Official & Drivers (Windows) ---
        "030000004c0500006802000000000000,PS3 DualShock 3,a:b2,b:b1,back:b9,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b6,leftstick:b10,lefttrigger:b4,leftx:a0,lefty:a1,rightshoulder:b7,rightstick:b11,righttrigger:b5,rightx:a2,righty:a3,start:b8,x:b3,y:b0,platform:Windows,\n"
        // --- PS3-Base USB & 2.4G Wireless Clones (DragonRise / ShanWan / Twin USB / GreenAsia — Windows) ---
        "03000000790000000600000000000000,DragonRise PS3/USB Joystick,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a4,start:b9,x:b3,y:b0,platform:Windows,\n"
        "03000000632500002305000000000000,ShanWan PS3/PC USB Gamepad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b3,y:b0,platform:Windows,\n"
        "03000000632500002605000000000000,ShanWan PS3 Wireless Gamepad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b3,y:b0,platform:Windows,\n"
        "03000000632500007505000000000000,ShanWan PS3 Controller,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b3,y:b0,platform:Windows,\n"
        "03000000100800000100000000000000,Twin USB PS3/PS2 Joystick,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b6,leftstick:b10,lefttrigger:b4,leftx:a0,lefty:a1,rightshoulder:b7,rightstick:b11,righttrigger:b5,rightx:a3,righty:a2,start:b9,x:b3,y:b0,platform:Windows,\n"
        "03000000100800000300000000000000,Twin USB PS3 Gamepad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a2,start:b9,x:b3,y:b0,platform:Windows,\n"
        "030000001008000001e5000000000000,PS3 USB Gamepad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a2,start:b9,x:b3,y:b0,platform:Windows,\n"
        "030000008f0e00000300000000000000,GreenAsia PS3/USB Pad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a2,start:b9,x:b3,y:b0,platform:Windows,\n"
        "030000008f0e00001200000000000000,GreenAsia PS3 Dual Pad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a2,start:b9,x:b3,y:b0,platform:Windows,\n"
        "030000008f0e00000d31000000000000,PS3 Generic Wireless Pad,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b0,y:b3,platform:Windows,\n"
        "03000000ff1100003133000000000000,PS3 USB Clone Pad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b3,y:b0,platform:Windows,\n"
        // --- Sony PS4 DualShock 4 (v1, v2, USB, Bluetooth & Wireless Dongle — Windows) ---
        "030000004c050000c405000000000000,PS4 DualShock 4 v1,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        "030000004c050000cc09000000000000,PS4 DualShock 4 v2,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        "030000004c050000a00b000000000000,PS4 Wireless Adapter,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        "030000004c050000c405000000006800,PS4 DualShock 4 BT,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        "030000004c050000cc09000000006800,PS4 DualShock 4 v2 BT,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        // --- Sony PS5 DualSense Bonus (Windows) ---
        "030000004c050000e60c000000000000,PS5 DualSense,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        "030000004c050000f20d000000000000,PS5 DualSense Edge,a:b1,b:b2,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:a3,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:a4,rightx:a2,righty:a5,start:b9,x:b0,y:b3,platform:Windows,\n"
        // --- Linux PS3 / PS3-Base Clones / PS4 / PS5 ---
        "030000004c0500006802000011010000,PS3 DualShock 3,a:b0,b:b1,back:b8,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n"
        "050000004c0500006802000000810000,PS3 DualShock 3 BT,a:b0,b:b1,back:b8,dpdown:b14,dpleft:b15,dpright:b16,dpup:b13,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n"
        "03000000790000000600000010010000,DragonRise PS3/USB Joystick,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a3,righty:a4,start:b9,x:b3,y:b0,platform:Linux,\n"
        "03000000632500002305000010010000,ShanWan PS3/PC Gamepad,a:b2,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b12,leftshoulder:b4,leftstick:b10,lefttrigger:b6,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b11,righttrigger:b7,rightx:a2,righty:a3,start:b9,x:b3,y:b0,platform:Linux,\n"
        "030000004c050000c405000011810000,PS4 DualShock 4 v1,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n"
        "030000004c050000cc09000011810000,PS4 DualShock 4 v2,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n"
        "050000004c050000cc09000000810000,PS4 DualShock 4 v2 BT,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n"
        "030000004c050000e60c000011810000,PS5 DualSense,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,guide:b10,leftshoulder:b4,leftstick:b11,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b12,righttrigger:a5,rightx:a3,righty:a4,start:b9,x:b3,y:b2,platform:Linux,\n";
}

InputManager::InputManager() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        states_[i].gamepadIndex = i;
    }
}

void InputManager::RegisterPlayStationMappings() {
    SetGamepadMappings(PLAYSTATION_GAMEPAD_MAPPINGS);
}

ControllerFamily InputManager::DetectControllerFamily(const char* rawName) {
    std::string lower = ToLowerStr(rawName);
    if (lower.empty()) return ControllerFamily::PlayStationGeneric;

    if (lower.find("dualsense") != std::string::npos || lower.find("ps5") != std::string::npos) {
        return ControllerFamily::PlayStation5;
    }
    if (lower.find("dualshock 4") != std::string::npos ||
        lower.find("ps4") != std::string::npos ||
        lower.find("wireless controller") != std::string::npos ||
        lower.find("054c-05c4") != std::string::npos ||
        lower.find("054c-09cc") != std::string::npos) {
        return ControllerFamily::PlayStation4;
    }
    if (lower.find("ps3") != std::string::npos ||
        lower.find("playstation(r)3") != std::string::npos ||
        lower.find("playstation 3") != std::string::npos ||
        lower.find("dualshock 3") != std::string::npos ||
        lower.find("sixaxis") != std::string::npos ||
        lower.find("shanwan") != std::string::npos ||
        lower.find("gasia") != std::string::npos ||
        lower.find("dragonrise") != std::string::npos ||
        lower.find("twin usb") != std::string::npos ||
        lower.find("usb joystick") != std::string::npos ||
        lower.find("generic usb") != std::string::npos ||
        lower.find("greenasia") != std::string::npos) {
        return ControllerFamily::PlayStation3;
    }
    // User's game defaults to PlayStation iconography for any connected gamepad!
    return ControllerFamily::PlayStationGeneric;
}

const char* InputManager::GetControllerTag(ControllerFamily family) {
    switch (family) {
        case ControllerFamily::PlayStation3: return "[PS3]";
        case ControllerFamily::PlayStation4: return "[PS4]";
        case ControllerFamily::PlayStation5: return "[PS5]";
        case ControllerFamily::PlayStationGeneric: return "[PS]";
        case ControllerFamily::Keyboard: default: return "[KB]";
    }
}

DecodedPSGamepad InputManager::DecodeRawDirectInputPS(ControllerFamily family,
                                                      const unsigned char* buttons, int buttonCount,
                                                      const unsigned char* hats, int hatCount) {
    DecodedPSGamepad out{};
    auto btn = [&](int idx) -> bool {
        return (buttons != nullptr && idx >= 0 && idx < buttonCount && buttons[idx] != 0);
    };

    // D-Pad from POV Hat 0 (universal across Windows DirectInput PS3/PS4 drivers)
    if (hats != nullptr && hatCount > 0) {
        unsigned char h = hats[0];
        out.up    = (h & GLFW_HAT_UP) != 0;
        out.down  = (h & GLFW_HAT_DOWN) != 0;
        out.left  = (h & GLFW_HAT_LEFT) != 0;
        out.right = (h & GLFW_HAT_RIGHT) != 0;
    }

    if (family == ControllerFamily::PlayStation4 || family == ControllerFamily::PlayStation5) {
        // Standard Windows DirectInput DualShock 4 / DualSense raw button order:
        // b0=Square, b1=Cross, b2=Circle, b3=Triangle, b4=L1, b5=R1, b6=L2, b7=R2, b8=Share, b9=Options
        out.square   = btn(0);
        out.cross    = btn(1);
        out.circle   = btn(2);
        out.triangle = btn(3);
        out.l1       = btn(4);
        out.r1       = btn(5);
        out.l2       = btn(6);
        out.r2       = btn(7);
        out.select   = btn(8);
        out.start    = btn(9);
    } else {
        // Standard Windows DirectInput PS3 / DragonRise / ShanWan / Twin USB raw button order:
        // b0=Triangle, b1=Circle, b2=Cross, b3=Square, b4=L1, b5=R1, b6=L2, b7=R2, b8=Select, b9=Start
        out.triangle = btn(0);
        out.circle   = btn(1);
        out.cross    = btn(2);
        out.square   = btn(3);
        out.l1       = btn(4);
        out.r1       = btn(5);
        out.l2       = btn(6);
        out.r2       = btn(7);
        out.select   = btn(8);
        out.start    = btn(9);

        // Some native Sony DS3 Linux/DirectInput drivers expose D-Pad as b13..b16 when hatCount == 0
        if (hatCount == 0 && buttonCount >= 17) {
            out.up    |= btn(13);
            out.down  |= btn(14);
            out.left  |= btn(15);
            out.right |= btn(16);
        }
    }

    return out;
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

    // Auto-assign the first two connected physical gamepads across GLFW slots 0..15 to P1 & P2!
    // Prevents Windows USB slot gaps (e.g., virtual joystick at slot 0) from breaking P1's PS3/PS4 stick.
    std::array<int, PLAYER_COUNT> assigned{-1, -1};
    int found = 0;
    for (int jid = 0; jid <= GLFW_JOYSTICK_LAST && found < PLAYER_COUNT; ++jid) {
        if (glfwJoystickPresent(jid) == GLFW_TRUE) {
            assigned[found++] = jid;
        }
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        UpdatePlayer(i, assigned[i]);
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

void InputManager::UpdatePlayer(int index, int assignedJoystick) {
    PlayerInputState& state = states_[index];
    AnalogLatch& prevLatch = prevAnalog_[index];
    DecodedPSGamepad& prevPad = prevPad_[index];
    const KeyboardBindings& keys = (index == 0) ? P1_KEYS : P2_KEYS;

    state = PlayerInputState{};
    state.gamepadIndex = (assignedJoystick >= 0) ? assignedJoystick : index;

    bool hasJoystick = (assignedJoystick >= 0 && glfwJoystickPresent(assignedJoystick) == GLFW_TRUE);
    state.gamepadConnected = hasJoystick;

    Vector2 moveVec{0.0f, 0.0f};
    bool gpUpNow = false;
    bool gpDownNow = false;
    bool gpLeftNow = false;
    bool gpRightNow = false;
    DecodedPSGamepad curPad{};

    if (hasJoystick) {
        const char* rawName = glfwGetJoystickName(assignedJoystick);
        state.controllerFamily = DetectControllerFamily(rawName);
        state.controllerTag = GetControllerTag(state.controllerFamily);
        state.gamepadName = ShortenGamepadName(rawName, state.controllerFamily, index);

        bool mappedAsGamepad = (glfwJoystickIsGamepad(assignedJoystick) == GLFW_TRUE);
        state.rawDirectInputMode = !mappedAsGamepad;

        if (state.controllerFamily == ControllerFamily::PlayStation3) {
            state.statusLabel = "PS3 Connected";
        } else if (state.controllerFamily == ControllerFamily::PlayStation4) {
            state.statusLabel = "PS4 Connected";
        } else if (state.controllerFamily == ControllerFamily::PlayStation5) {
            state.statusLabel = "PS5 Connected";
        } else {
            state.statusLabel = "PS Pad Connected";
        }
        state.controlHint = "Analog/D-Pad + [X] / [Kotak]";

        float ax = 0.0f;
        float ay = 0.0f;

        if (mappedAsGamepad) {
            // Standard GLFW Gamepad Mapping (Sony DS3/DS4/DS5 & mapped PS3-base clones!)
            GLFWgamepadstate gs{};
            if (glfwGetGamepadState(assignedJoystick, &gs) == GLFW_TRUE) {
                ax = gs.axes[GLFW_GAMEPAD_AXIS_LEFT_X];
                ay = gs.axes[GLFW_GAMEPAD_AXIS_LEFT_Y];

                curPad.up       = (gs.buttons[GLFW_GAMEPAD_BUTTON_DPAD_UP] == GLFW_PRESS);
                curPad.down     = (gs.buttons[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] == GLFW_PRESS);
                curPad.left     = (gs.buttons[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] == GLFW_PRESS);
                curPad.right    = (gs.buttons[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] == GLFW_PRESS);

                // PlayStation physical face positions mapped from standard gamepad layout:
                curPad.cross    = (gs.buttons[GLFW_GAMEPAD_BUTTON_A] == GLFW_PRESS); // Face Down  = [X]
                curPad.circle   = (gs.buttons[GLFW_GAMEPAD_BUTTON_B] == GLFW_PRESS); // Face Right = [Bulat]
                curPad.square   = (gs.buttons[GLFW_GAMEPAD_BUTTON_X] == GLFW_PRESS); // Face Left  = [Kotak]
                curPad.triangle = (gs.buttons[GLFW_GAMEPAD_BUTTON_Y] == GLFW_PRESS); // Face Up    = [Segitiga]

                curPad.l1       = (gs.buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] == GLFW_PRESS);
                curPad.r1       = (gs.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] == GLFW_PRESS);
                curPad.l2       = (gs.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] > 0.25f);
                curPad.r2       = (gs.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] > 0.25f);
                curPad.select   = (gs.buttons[GLFW_GAMEPAD_BUTTON_BACK] == GLFW_PRESS);
                curPad.start    = (gs.buttons[GLFW_GAMEPAD_BUTTON_START] == GLFW_PRESS);
            }
        } else {
            // Automatic Raw DirectInput PlayStation Fallback for unmapped OEM PS3/PS4 USB controllers!
            int axisCount = 0;
            const float* rawAxes = glfwGetJoystickAxes(assignedJoystick, &axisCount);
            if (rawAxes != nullptr && axisCount >= 2) {
                ax = rawAxes[0];
                ay = rawAxes[1];
            }
            int btnCount = 0;
            const unsigned char* rawBtns = glfwGetJoystickButtons(assignedJoystick, &btnCount);
            int hatCount = 0;
            const unsigned char* rawHats = glfwGetJoystickHats(assignedJoystick, &hatCount);
            curPad = DecodeRawDirectInputPS(state.controllerFamily, rawBtns, btnCount, rawHats, hatCount);
        }

        float mag = std::sqrt(ax * ax + ay * ay);
        if (mag > analogDeadzone_) {
            float scaledMag = std::min(1.0f, (mag - analogDeadzone_) / (1.0f - analogDeadzone_));
            moveVec.x += (ax / mag) * scaledMag;
            moveVec.y += (ay / mag) * scaledMag;
        }

        gpUpNow    = (ay < -digitalStickThreshold_);
        gpDownNow  = (ay > digitalStickThreshold_);
        gpLeftNow  = (ax < -digitalStickThreshold_);
        gpRightNow = (ax > digitalStickThreshold_);

        if (curPad.up)    moveVec.y -= 1.0f;
        if (curPad.down)  moveVec.y += 1.0f;
        if (curPad.left)  moveVec.x -= 1.0f;
        if (curPad.right) moveVec.x += 1.0f;

        state.upPressed    |= (curPad.up    && !prevPad.up)    || (gpUpNow && !prevLatch.up);
        state.downPressed  |= (curPad.down  && !prevPad.down)  || (gpDownNow && !prevLatch.down);
        state.leftPressed  |= (curPad.left  && !prevPad.left)  || (gpLeftNow && !prevLatch.left);
        state.rightPressed |= (curPad.right && !prevPad.right) || (gpRightNow && !prevLatch.right);

        // PlayStation Face Buttons
        state.psCrossDown       = curPad.cross;
        state.psCrossPressed    = curPad.cross && !prevPad.cross;
        state.psSquareDown      = curPad.square;
        state.psSquarePressed   = curPad.square && !prevPad.square;
        state.psTriangleDown    = curPad.triangle;
        state.psTrianglePressed = curPad.triangle && !prevPad.triangle;
        state.psCircleDown      = curPad.circle;
        state.psCirclePressed   = curPad.circle && !prevPad.circle;

        // PlayStation Shoulder Buttons (L1 / R1 / L2 / R2)
        state.l1Down    = curPad.l1;
        state.l1Pressed = curPad.l1 && !prevPad.l1;
        state.r1Down    = curPad.r1;
        state.r1Pressed = curPad.r1 && !prevPad.r1;
        state.l2Down    = curPad.l2;
        state.l2Pressed = curPad.l2 && !prevPad.l2;
        state.r2Down    = curPad.r2;
        state.r2Pressed = curPad.r2 && !prevPad.r2;

        // Unified Action 1 = [X] Cross, Action 2 = [Kotak] Square, Cancel = [Bulat] Circle, Pause = START/OPTIONS
        state.action1Down    |= state.psCrossDown;
        state.action1Pressed |= state.psCrossPressed;
        state.action2Down    |= state.psSquareDown;
        state.action2Pressed |= state.psSquarePressed;
        state.cancelPressed  |= state.psCirclePressed;
        state.pausePressed   |= (curPad.start && !prevPad.start);
    } else {
        state.controllerFamily = ControllerFamily::Keyboard;
        state.controllerTag = "[KB]";
        state.gamepadName = "Keyboard";
        state.statusLabel = "Keyboard Mode";
        state.controlHint = keys.hint;
    }

    prevPad = curPad;
    prevLatch.up = gpUpNow;
    prevLatch.down = gpDownNow;
    prevLatch.left = gpLeftNow;
    prevLatch.right = gpRightNow;

    // 3. Keyboard Fallback (always active simultaneously for seamless play)
    if (IsKeyDown(keys.up))    moveVec.y -= 1.0f;
    if (IsKeyDown(keys.down))  moveVec.y += 1.0f;
    if (IsKeyDown(keys.left))  moveVec.x -= 1.0f;
    if (IsKeyDown(keys.right)) moveVec.x += 1.0f;

    state.upPressed    |= IsKeyPressed(keys.up);
    state.downPressed  |= IsKeyPressed(keys.down);
    state.leftPressed  |= IsKeyPressed(keys.left);
    state.rightPressed |= IsKeyPressed(keys.right);

    state.kbAction1Down    = IsKeyDown(keys.action1);
    state.kbAction1Pressed = IsKeyPressed(keys.action1);
    state.kbAction2Down    = IsKeyDown(keys.action2);
    state.kbAction2Pressed = IsKeyPressed(keys.action2);

    state.action1Down    |= state.kbAction1Down;
    state.action1Pressed |= state.kbAction1Pressed;
    state.action2Down    |= state.kbAction2Down;
    state.action2Pressed |= state.kbAction2Pressed;

    if (index == 0) {
        bool kbPause = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P);
        state.pausePressed  |= kbPause;
        state.cancelPressed |= IsKeyPressed(KEY_ESCAPE);
    }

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
