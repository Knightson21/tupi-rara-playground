#pragma once

#include "core/Constants.hpp"
#include "raylib.h"

namespace trp {

enum class CowSizeClass {
    Small,
    Medium,
    Large,
    HubRodeo,
    Rocket,
    Golden
};

struct CowDrawParams {
    Vector2 pos{0.0f, 0.0f};      // Ground / lane center anchor
    float halfWidth = 34.0f;      // Physical collision half-width (used for lane sizing)
    float dir = 1.0f;             // +1 facing right, -1 facing left
    CowSizeClass sizeClass = CowSizeClass::Medium;
    Color teamPrimary = Palette::TUPI_PRIMARY;
    Color teamAccent = Palette::TUPI_ACCENT;
    Color spotColor = {104, 56, 36, 255};
    float animPhase = 0.0f;
    float elapsedTime = 0.0f;
    float idSeed = 0.0f;
    bool isClashing = false;
    bool isBeingPushed = false;
    bool boosted = false;
    int weightBadge = 0;          // 0 = no badge (used for Hub Rodeo prop)
};

namespace CowRenderer {

// Hand-drawn premium cartoon style cow with organic silhouette, multi-tone cel shading,
// curved horns, expressive anime-storybook face, and dynamic attire
void DrawPremiumCow(const CowDrawParams& params);

// Matching hand-drawn premium front-facing portrait icon for HUD queue cards
void DrawPremiumCowPortrait(Vector2 center, CowSizeClass sizeClass, Color teamPrimary, Color spotColor, float scale = 1.0f);

} // namespace CowRenderer

} // namespace trp
