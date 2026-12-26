#pragma once

#include "raylib.h"
#include <string>

namespace trp::adventure {

enum class VfxShape : int {
    Spark = 0, // Glowing emissive sphere / orb
    Dust,      // Matte soft puff
    BrickChip, // Spinning tiny LEGO stud/brick chip
    Ember,     // Rising glowing volcanic/torch ember
    Star       // Bright emissive flash star
};

struct VfxParticle3D {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    Color color{255, 255, 255, 255};
    float size = 0.14f;
    float life = 0.5f;
    float maxLife = 0.5f;
    float gravity = 9.0f;
    float rotDeg = 0.0f;
    float rotSpeed = 0.0f;
    VfxShape shape = VfxShape::Spark;
    bool emissive = true;
};

struct VfxRing3D {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Color color{255, 214, 72, 255};
    float radius = 0.2f;
    float maxRadius = 2.4f;
    float thickness = 0.12f;
    float life = 0.45f;
    float maxLife = 0.45f;
};

struct WorldPopup {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    std::string text;
    Color color{255, 216, 62, 255};
    float life = 0.95f;
    float maxLife = 0.95f;
    float scale = 1.0f;
};

struct PlayerAnimState {
    Vector3 prevPos{0.0f, 0.0f, 0.0f};
    bool initialized = false;
    bool wasOnGround = true;
    float smoothSpeed = 0.0f;     // 0..1 normalized run speed
    float smoothYawDeg = 90.0f;   // Smoothed facing angle
    float squashY = 1.0f;         // Spring-damped jump/land squash & stretch
    float squashVel = 0.0f;
    float runLeanDeg = 0.0f;      // Forward torso tilt while sprinting
    float blinkTimer = 2.4f;      // Periodic minifigure eye blink
    float blinkDuration = 0.0f;
    float footstepTimer = 0.0f;   // Biome footstep dust cadence
    float buildSparkTimer = 0.0f; // Master-Builder spark cadence
    float tailWagPhase = 0.0f;    // Squirrel tail / Bunny ear secondary motion
    float hurtRecoil = 0.0f;
};

} // namespace trp::adventure
