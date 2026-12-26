#pragma once

#include "games/zombie/ZombieLogic.hpp"
#include "raylib.h"
#include <vector>

namespace trp {

// Hand-Painted Storybook PvZ HD Environment & Prop Renderer (Phase 1)
// Renders all 5 Classic PvZ Biomes (Day, Night, Pool, Fog, Roof), the Tupi & Rara
// house facade/porch, right-side sidewalk/street/sunset vista, carved tombstones,
// detailed lawn mowers & pool cleaners, and tactile 2-player planting cursors.
class ZombieEnvArt {
public:
    static void DrawBackyard(const zombie::ZombieSimulation& sim, float time);
    static void DrawGraves(const std::vector<zombie::GraveStone>& graves, zombie::LawnBiome biome, float time);
    static void DrawMowers(const zombie::ZombieSimulation& sim, float time);
    static void DrawTileCursorFrame(Rectangle cell, Color teamColor, bool canAfford, bool blocked,
                                    bool isPoolBonus, bool isTupi, float time, const char* actionBadge = nullptr);
    static void DrawHeroSwimFloatieBack(PlayerId pid, Vector2 pos, bool inWater, bool isMoving, float time);
    static void DrawHeroSwimFloatieFront(PlayerId pid, Vector2 pos, bool inWater, bool isMoving, float time);
    static void DrawBiomeThumb(zombie::LawnBiome biome, Rectangle r, float time);
};

} // namespace trp
