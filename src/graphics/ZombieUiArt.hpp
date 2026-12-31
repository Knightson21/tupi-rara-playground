#pragma once

#include "games/zombie/ZombieLogic.hpp"
#include "raylib.h"

namespace trp {

namespace ZombieUiArt {

// Tactile oak wood plank panel with wood grain streaks, bevel sheen & corner brass rivets
void DrawOakWoodPlank(Rectangle r, float roundness = 0.14f, bool brassStuds = true,
                      Color tint = {124, 78, 44, 255});

// Aged cream parchment sheet panel with subtle ruled texture & ink outline
void DrawParchmentPanel(Rectangle r, Color borderCol, float borderThick = 2.4f, float roundness = 0.12f);

// Tactile Top HUD Seed-Bank Oak Plank Bar, Sun Bank (with pop scale), Seed Envelope Packet, Shovel & Wave Meter
void DrawHudOakHeaderBg(float barHeight);
void DrawSunBankPanel(Rectangle r, int sunAmount, float popScale, float time);
void DrawSeedPacketCard(Rectangle card, zombie::PlantType type, int sunCost, const char* shortName,
                        bool affordable, bool p1Sel, bool p2Sel, float cooldownPct, float time, int idx,
                        bool fusionCompatible = false);
void DrawShovelToolSlot(Rectangle r, bool active, bool hovered, float time);
void DrawWaveProgressPanel(Rectangle r, const char* headerTitle, int kills, float progress,
                           int totalFlags, bool isEndless, bool isBreather, const char* subLabel,
                           Color biomeAccent, float time);

// Classic PvZ Main Menu: Full Illustrated Backyard Panorama, Wrought-Iron Fence & Mossy Granite Tombstone
void DrawPvzMenuBackdrop(float time);
void DrawGraniteTombstoneMonument(Rectangle monument, float time);
void DrawCarvedTombSlab(Rectangle r, int idx, const char* title, const char* sub,
                        Color accent, bool selected, float time);

// Open Leather-Bound Garden Almanac Book with Cream Pages, Red Silk Bookmark Ribbon & Polaroid Photo Frame
void DrawAlmanacLeatherBook(Rectangle bookBounds, float spineX, float time);
void DrawPolaroidFrame(Rectangle stageBox, zombie::LawnBiome biome, float time);

// Small detailed PvZ zombie head icon (for Wave Meter & badges)
void DrawMiniZombieHeadIcon(Vector2 center, float radius);

} // namespace ZombieUiArt

} // namespace trp
