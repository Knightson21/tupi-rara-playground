#pragma once

#include "core/Constants.hpp"
#include "raylib.h"

namespace trp {

struct CharacterVisualState {
    Vector2 pos{0.0f, 0.0f};      // Ground foot/center position
    Vector2 facing{0.0f, 1.0f};   // Look direction
    float walkPhase = 0.0f;       // Continuous stride timer
    bool isMoving = false;
    float hopHeight = 0.0f;       // Jump/hop height above ground
    float emoteTimer = 0.0f;      // >0 when waving/celebrating (Action 2)
    float scale = 1.0f;
    bool isDowned = false;        // For co-op downed state (Pertahankan Benteng)
    bool showNameTag = true;
};

class ParticleSystem;

namespace CharacterRenderer {

// Draw expressive procedural 2D Tupi or Rara character
void DrawCharacter(PlayerId id, const CharacterVisualState& state);

// Draw mini portrait icon for UI cards / HUD
void DrawPortrait(PlayerId id, Vector2 center, float radius);

// Emit configured TrailType cosmetic particle behind moving character
void EmitTrailParticle(ParticleSystem& particles, PlayerId id, Vector2 pos, float time);

} // namespace CharacterRenderer

} // namespace trp
