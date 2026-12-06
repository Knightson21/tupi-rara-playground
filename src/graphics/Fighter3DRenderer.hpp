#pragma once

#include "core/Constants.hpp"
#include "games/duel/DuelLogic.hpp"
#include "raylib.h"
#include <vector>

namespace trp {

struct Spark3D {
    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    Color color{WHITE};
    float size = 0.16f;
    float life = 0.0f;
    float maxLife = 0.4f;
    bool isRing = false;
    float startRadius = 0.2f;
    float endRadius = 1.6f;
};

namespace Fighter3DRenderer {

// Lifecycle for cached 3D lit meshes and Tekken directional+rim lighting shader
void Init();
void Shutdown();

// Update 3D lighting shader camera view position once per frame before drawing 3D geometry
void BeginLit3DFrame(const Camera3D& cam);

// Coordinate conversion between DuelLogic simulation space and 3D Tekken arena space
Vector3 SimPosToWorld3D(float simX, float simY, float simZ = 0.0f);
Vector2 World3DToVirtual2D(Vector3 worldPos, const Camera3D& cam, int viewW, int viewH);

// Draw the complete 3D Tekken-style Sunset Dojo / Sky Temple Tournament Arena
void DrawTekken3DStage(const std::vector<Rectangle>& platforms, float time);

// Draw an articulated 3D cartoon Tupi (Fox) or Rara (Bunny) martial artist with Tekken stances & combo animations
void Draw3DFighter(const duel::FighterState& fighter, bool isRoundWinner, float time);

// Draw 3D Special Projectile (Rara's spinning Star Ribbon Wave)
void Draw3DProjectile(const duel::SpecialProjectile& proj, float time);

// Draw 3D floating arena powerups (Heal crystal / Energy star prism)
void Draw3DPowerup(const duel::ArenaPowerup& pu, float time);

// Draw 3D impact sparks, shockwave rings & drifting dojo sakura petals
void Draw3DSparksAndPetals(const std::vector<Spark3D>& sparks, float time);

} // namespace Fighter3DRenderer

} // namespace trp
