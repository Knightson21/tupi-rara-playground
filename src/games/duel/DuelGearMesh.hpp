#pragma once

#include "raylib.h"

namespace trp::duel {

// ============================================================================
// PROCEDURAL HARD-SURFACE & HYBRID 3D EQUIPMENT MESH LIBRARY
// ============================================================================
// Custom GPU meshes with crisp bevels, vertex-colored material accents, and
// smooth/faceted PBR normals for Duel Taman 3D weapons, wings, armor & capes:
//   - Curved shinogi-zukuri Samurai Katana blade + ornate hilt/tsuba + Saya
//   - Swept aerodynamic Feathered Jet Wing fin (used in 5-feather layered fans)
//   - Cyber-Valkyrie rounded-nose Chainsaw guide bar (paired with spinning teeth)
//   - Faceted Crystal Mystic Claw gauntlet blade
//   - 3D wavy multi-fold draped Cape with golden trim hem
//   - Tiered curved Samurai Sode shoulder armor plates
//   - Creased-crown curved-brim Adventurer / Cowboy Hat
//
// Local axis convention matches DuelScene's right-handed basis:
//   +X = forward, +Y = up / blade length, +Z = right
// ============================================================================

struct DuelGearModels {
    Model katanaBlade{};
    Model katanaSaya{};
    Model wingFeather{};
    Model chainsawBar{};
    Model mysticClaw{};
    Model pleatedCape{};
    Model samuraiSode{};
    Model sculptedHat{};
};

Mesh BuildKatanaBladeMesh();
Mesh BuildKatanaSayaMesh();
Mesh BuildWingFeatherMesh();
Mesh BuildChainsawBarMesh();
Mesh BuildMysticClawMesh();
Mesh BuildPleatedCapeMesh();
Mesh BuildSamuraiSodeMesh();
Mesh BuildSculptedHatMesh();

} // namespace trp::duel
