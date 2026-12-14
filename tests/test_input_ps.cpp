#include "core/InputManager.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <array>
#include <cstring>
#include <iostream>

using namespace trp;

namespace {

int g_failed = 0;

void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failed;
    }
}

void TestControllerFamilyDetection() {
    // PS3 official & PS3-base clones (DragonRise, ShanWan, Twin USB, GreenAsia, SIXAXIS)
    Expect(InputManager::DetectControllerFamily("PLAYSTATION(R)3 Controller") == ControllerFamily::PlayStation3,
           "Sony PLAYSTATION(R)3 Controller should be PlayStation3");
    Expect(InputManager::DetectControllerFamily("Sony DualShock 3 SIXAXIS") == ControllerFamily::PlayStation3,
           "Sony DualShock 3 SIXAXIS should be PlayStation3");
    Expect(InputManager::DetectControllerFamily("ShanWan PS3/PC USB Gamepad") == ControllerFamily::PlayStation3,
           "ShanWan PS3/PC should be PlayStation3");
    Expect(InputManager::DetectControllerFamily("DragonRise Inc. Generic USB Joystick") == ControllerFamily::PlayStation3,
           "DragonRise Generic USB Joystick should be PlayStation3");
    Expect(InputManager::DetectControllerFamily("Twin USB Joystick") == ControllerFamily::PlayStation3,
           "Twin USB Joystick should be PlayStation3");
    Expect(InputManager::DetectControllerFamily("GreenAsia Inc. USB Joystick") == ControllerFamily::PlayStation3,
           "GreenAsia USB Joystick should be PlayStation3");

    // PS4 official (USB / Bluetooth / Dongle)
    Expect(InputManager::DetectControllerFamily("Wireless Controller") == ControllerFamily::PlayStation4,
           "Wireless Controller (DS4) should be PlayStation4");
    Expect(InputManager::DetectControllerFamily("Sony Interactive Entertainment DualShock 4") == ControllerFamily::PlayStation4,
           "DualShock 4 should be PlayStation4");
    Expect(InputManager::DetectControllerFamily("PS4 Controller USB") == ControllerFamily::PlayStation4,
           "PS4 Controller should be PlayStation4");

    // PS5 DualSense bonus
    Expect(InputManager::DetectControllerFamily("DualSense Wireless Controller") == ControllerFamily::PlayStation5,
           "DualSense should be PlayStation5");

    // Generic fallback defaults to PlayStationGeneric
    Expect(InputManager::DetectControllerFamily("Custom Arcade Fightstick") == ControllerFamily::PlayStationGeneric,
           "Unknown controller should default to PlayStationGeneric");
    Expect(InputManager::DetectControllerFamily(nullptr) == ControllerFamily::PlayStationGeneric,
           "Null name should default to PlayStationGeneric");

    // ASCII tags
    Expect(std::strcmp(InputManager::GetControllerTag(ControllerFamily::Keyboard), "[KB]") == 0,
           "Keyboard tag should be [KB]");
    Expect(std::strcmp(InputManager::GetControllerTag(ControllerFamily::PlayStation3), "[PS3]") == 0,
           "PS3 tag should be [PS3]");
    Expect(std::strcmp(InputManager::GetControllerTag(ControllerFamily::PlayStation4), "[PS4]") == 0,
           "PS4 tag should be [PS4]");
    Expect(std::strcmp(InputManager::GetControllerTag(ControllerFamily::PlayStation5), "[PS5]") == 0,
           "PS5 tag should be [PS5]");
    Expect(std::strcmp(InputManager::GetControllerTag(ControllerFamily::PlayStationGeneric), "[PS]") == 0,
           "Generic PS tag should be [PS]");
}

void TestRawDirectInputPS3Decoding() {
    // Standard Windows DirectInput PS3 / DragonRise / ShanWan / Twin USB button layout:
    // b0=Triangle, b1=Circle, b2=Cross, b3=Square, b4=L1, b5=R1, b6=L2, b7=R2, b8=Select, b9=Start
    std::array<unsigned char, 12> btns{};
    unsigned char hat = GLFW_HAT_UP | GLFW_HAT_RIGHT;

    btns[0] = 1; // Triangle
    btns[2] = 1; // Cross
    btns[4] = 1; // L1
    btns[7] = 1; // R2
    btns[9] = 1; // Start

    DecodedPSGamepad d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation3, btns.data(), static_cast<int>(btns.size()), &hat, 1);

    Expect(d.triangle && !d.circle && d.cross && !d.square,
           "PS3 raw DirectInput face buttons (b0=Tri, b1=Cir, b2=Cross, b3=Sq) mismatch");
    Expect(d.l1 && !d.r1 && !d.l2 && d.r2,
           "PS3 raw DirectInput shoulders (b4=L1, b5=R1, b6=L2, b7=R2) mismatch");
    Expect(!d.select && d.start, "PS3 raw DirectInput Select/Start (b8/b9) mismatch");
    Expect(d.up && d.right && !d.down && !d.left, "PS3 raw POV hat diagonal Up-Right mismatch");

    // Verify Circle & Square individually
    btns.fill(0);
    btns[1] = 1; // Circle
    btns[3] = 1; // Square
    btns[5] = 1; // R1
    btns[6] = 1; // L2
    btns[8] = 1; // Select
    hat = GLFW_HAT_DOWN | GLFW_HAT_LEFT;

    d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation3, btns.data(), static_cast<int>(btns.size()), &hat, 1);
    Expect(!d.triangle && d.circle && !d.cross && d.square,
           "PS3 raw DirectInput Circle/Square mismatch");
    Expect(!d.l1 && d.r1 && d.l2 && !d.r2 && d.select && !d.start,
           "PS3 raw DirectInput R1/L2/Select mismatch");
    Expect(!d.up && d.down && d.left && !d.right, "PS3 raw POV hat Down-Left mismatch");

    // Verify DS3 native b13..b16 D-Pad fallback when hatCount == 0
    std::array<unsigned char, 17> ds3Btns{};
    ds3Btns[13] = 1; // Up
    ds3Btns[15] = 1; // Left
    d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation3, ds3Btns.data(), static_cast<int>(ds3Btns.size()), nullptr, 0);
    Expect(d.up && !d.down && d.left && !d.right,
           "PS3 b13..b16 D-Pad fallback when hatCount==0 mismatch");
}

void TestRawDirectInputPS4Decoding() {
    // Standard Windows DirectInput DualShock 4 / DualSense button layout:
    // b0=Square, b1=Cross, b2=Circle, b3=Triangle, b4=L1, b5=R1, b6=L2, b7=R2, b8=Share, b9=Options
    std::array<unsigned char, 14> btns{};
    unsigned char hat = GLFW_HAT_LEFT;

    btns[0] = 1; // Square
    btns[1] = 1; // Cross
    btns[5] = 1; // R1
    btns[6] = 1; // L2
    btns[8] = 1; // Share

    DecodedPSGamepad d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation4, btns.data(), static_cast<int>(btns.size()), &hat, 1);

    Expect(d.square && d.cross && !d.circle && !d.triangle,
           "PS4 raw DirectInput Square/Cross (b0/b1) mismatch");
    Expect(!d.l1 && d.r1 && d.l2 && !d.r2 && d.select && !d.start,
           "PS4 raw DirectInput R1/L2/Share mismatch");
    Expect(!d.up && !d.down && d.left && !d.right, "PS4 raw POV hat Left mismatch");

    // Verify Circle, Triangle, L1, R2, Options on PS5 DualSense as well
    btns.fill(0);
    btns[2] = 1; // Circle
    btns[3] = 1; // Triangle
    btns[4] = 1; // L1
    btns[7] = 1; // R2
    btns[9] = 1; // Options
    hat = GLFW_HAT_RIGHT;

    d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation5, btns.data(), static_cast<int>(btns.size()), &hat, 1);
    Expect(!d.square && !d.cross && d.circle && d.triangle,
           "PS5 raw DirectInput Circle/Triangle (b2/b3) mismatch");
    Expect(d.l1 && !d.r1 && !d.l2 && d.r2 && !d.select && d.start,
           "PS5 raw DirectInput L1/R2/Options mismatch");
    Expect(!d.up && !d.down && !d.left && d.right, "PS5 raw POV hat Right mismatch");
}

void TestNullSafety() {
    DecodedPSGamepad d = InputManager::DecodeRawDirectInputPS(
        ControllerFamily::PlayStation3, nullptr, 0, nullptr, 0);
    Expect(!d.cross && !d.square && !d.triangle && !d.circle &&
           !d.l1 && !d.r1 && !d.l2 && !d.r2 && !d.start && !d.select &&
           !d.up && !d.down && !d.left && !d.right,
           "Null button/hat pointers should return all-false DecodedPSGamepad");
}

} // namespace

int main() {
    TestControllerFamilyDetection();
    TestRawDirectInputPS3Decoding();
    TestRawDirectInputPS4Decoding();
    TestNullSafety();

    if (g_failed == 0) {
        std::cout << "[PASS] All PlayStation PS3/PS4/PS5 InputManager tests passed!\n";
        return 0;
    }
    std::cerr << "[FAIL] " << g_failed << " PlayStation InputManager test(s) failed.\n";
    return 1;
}
