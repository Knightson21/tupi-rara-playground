#pragma once

#include "games/zombie/ZombieLogic.hpp"
#include "raylib.h"

namespace trp {

namespace ZombiePlantArt {

struct PlantRenderParams {
    zombie::PlantType type = zombie::PlantType::Sunflower;
    Vector2 center{0.0f, 0.0f};
    float scale = 1.0f;
    float animPhase = 0.0f;
    float hpRatio = 1.0f;
    bool armed = true;
    float recoil = 0.0f;      // 0..1 normalized shoot / sun-emit recoil
    float spawnPop = 0.0f;    // 0..1 normalized elastic pop-in bounce
    float sunGlow = 0.0f;     // 0..1 warm golden charge glow before Sun spawn
    float hurtFlash = 0.0f;   // 0..1 bite hit tint
    float blinkSeed = 0.0f;   // async eye blinking seed
    bool isChewing = false;   // true when Chomper family is chewing a devoured zombie
    bool isPreview = false;   // true for HUD cards / Almanac / carried preview
};

// Hand-painted organic contact shadow on grass/dirt
void DrawPlantShadow(Vector2 center, float scale = 1.0f);

// Detailed floating notched Lily Pad with radiating veins, water droplets & ripples
void DrawLilyPad(Vector2 center, float scale, float time, float seed);

// Detailed 3D tapered terracotta Flower Pot with rim highlight & potting soil mound
void DrawFlowerPot(Vector2 center, float scale);

// Hand-painted Storybook PvZ HD renderer for all 8 Base Plants + 12 PvZ Fusion Hybrids!
void DrawPlant(const PlantRenderParams& params);

} // namespace ZombiePlantArt

} // namespace trp
