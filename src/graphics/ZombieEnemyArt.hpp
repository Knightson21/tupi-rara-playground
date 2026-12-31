#pragma once

#include "games/zombie/ZombieLogic.hpp"
#include "raylib.h"

namespace trp {

namespace ZombieEnemyArt {

struct ZombieRenderParams {
    zombie::ZombieType type = zombie::ZombieType::Basic;
    Vector2 pos{0.0f, 0.0f};
    float scale = 1.0f;
    float animPhase = 0.0f;
    float biteCycle = 0.0f;
    float hpRatio = 1.0f;
    float hitFlash = 0.0f;
    float armorBreakFlash = 0.0f;
    float visualTime = 0.0f;
    bool isBiting = false;
    bool inPool = false;
    bool chilled = false;
    bool frozen = false;
    bool enraged = false;
    bool showHpBar = false;
    bool isPreview = false;
};

// Render a live simulation zombie entity with full Storybook PvZ HD articulation & damage states
void DrawZombie(const zombie::ZombieEntity& z, float visualTime, bool showHpBar = true);

// Render any zombie type in Almanac / QA showcases with custom damage, pool, chill, or rage states
void DrawZombiePreview(zombie::ZombieType type, Vector2 center, float scale, float animPhase,
                       float hpRatio = 1.0f, bool inPool = false, bool chilled = false, bool enraged = false);

// Full parameterized renderer
void DrawZombieDetailed(const ZombieRenderParams& p);

} // namespace ZombieEnemyArt

} // namespace trp
