#pragma once

#include "raylib.h"

namespace trp::duel {

// ============================================================================
// PROCEDURAL 2D-TO-3D SDF CLAY SCULPTOR (DynaMesh + Surface Nets + Cavity AO)
// ============================================================================
// Inspired by Meshy / TripoSG SDF representations and ZBrush/Blender stylized
// sculpting from 2D concept art (Tupi the Squirrel & Rara the Bunny):
//   - Continuous watertight manifold surfaces via polynomial smooth-min (smin)
//   - Subtractive carving (smax) for recessed orbital eye sockets & concave ears
//   - Quad-based Surface Nets extraction + Taubin volume-preserving smoothing
//   - Exact zero-isosurface re-projection + analytical central-difference normals
//   - 5-tap warm-tinted SDF Cavity Ambient Occlusion baked into vertex colors
//   - Native 3D Polypaint (Tupi's heart-shaped cream face mask & cheek blush,
//     Rara's marshmallow pastel blush-pink fur & concave inner ear shading)
//
// Local axis convention matches DuelScene's right-handed basis:
//   +X = forward (face direction)
//   +Y = up (crown / ears)
//   +Z = right (bilateral symmetry across Z = 0)
// ============================================================================

struct SculptedCharacterMeshes {
    Mesh tupiHead{};
    Mesh tupiTail{};
    Mesh raraHead{};
    Mesh raraEar{};
};

Mesh SculptTupiHeadMesh();
Mesh SculptTupiTailMesh();
Mesh SculptRaraHeadMesh();
Mesh SculptRaraEarMesh();

} // namespace trp::duel
