#pragma once

#include "games/duel/DuelLogic.hpp"
#include "games/duel/DuelPBR.hpp"
#include "raylib.h"

namespace trp::duel {

// Phase 4 — Modular AAA 3D Tekken-Grade Arena Environment Renderer
// Renders all 3 distinctive PBR-lit stages (Dojo Taman, Atap Kastil, Pantai Sunset)
// with camera-aware foreground cutaway, procedural architectural geometry,
// animated water/banners/foliage/torches, and layered atmospheric sky backdrops.
class DuelArenaRenderer {
public:
    DuelArenaRenderer() = default;
    ~DuelArenaRenderer();

    DuelArenaRenderer(const DuelArenaRenderer&) = delete;
    DuelArenaRenderer& operator=(const DuelArenaRenderer&) = delete;

    void Init(const DuelPBRRenderer& pbr);
    void Unload();
    bool IsReady() const { return ready_; }

    // 2D layered atmospheric sky, sun/moon, distant mountain/citadel/island silhouettes & drifting clouds
    void DrawSkyBackdrop(ArenaTheme arena, int screenW, int screenH, float time) const;

    // Full 3D PBR stage environment (call inside BeginMode3D)
    void DrawArena(ArenaTheme arena, const DuelPBRRenderer& pbr,
                   Vector3 camPos, Vector3 camTarget, float time) const;

private:
    // PBR-lit geometric primitives
    void DrawBox(Vector3 center, Vector3 fwd, Vector3 rgt, Vector3 up,
                 float sx, float sy, float sz, Color col) const;
    void DrawCyl(Vector3 basePos, float radius, float height, Color col) const;
    void DrawSegment(Vector3 a, Vector3 b, float rA, float rB, Color col) const;
    void DrawConeMesh(Vector3 basePos, float radius, float height, Color col) const;
    void DrawSphereMesh(Vector3 center, float radius, Color col) const;
    void DrawEllipsoid(Vector3 center, Vector3 fwd, Vector3 rgt, Vector3 up,
                       float sf, float sr, float su, Color col) const;

    // Reusable detailed architectural & nature props
    void DrawFlickeringFlame(Vector3 basePos, float scale, float time, float seed,
                             const DuelPBRRenderer& pbr) const;
    void DrawPaperLantern(Vector3 center, float scale, const DuelPBRRenderer& pbr) const;
    void DrawStoneToroLantern(Vector3 basePos, float scale, const DuelPBRRenderer& pbr) const;
    void DrawSakuraOrPineTree(Vector3 basePos, float scale, bool isSakura, float time,
                              float seed, const DuelPBRRenderer& pbr) const;
    void DrawDojoPavilion(Vector3 basePos, float yaw, const DuelPBRRenderer& pbr) const;
    void DrawToriiGate(Vector3 basePos, float yaw, float scale, const DuelPBRRenderer& pbr) const;

    void DrawGothicTower(Vector3 basePos, float radius, float height, Color roofTint,
                         float time, float seed, const DuelPBRRenderer& pbr) const;
    void DrawCastleKeep(Vector3 basePos, float yaw, float time, const DuelPBRRenderer& pbr) const;
    void DrawWavingBanner(Vector3 topAnchor, Vector3 outDir, float width, float height,
                          Color primary, Color trim, float time, float seed,
                          const DuelPBRRenderer& pbr) const;

    void DrawCurvedPalmTree(Vector3 basePos, Vector3 leanDir, float height, float time,
                            float seed, const DuelPBRRenderer& pbr) const;
    void DrawTikiCabana(Vector3 basePos, float yaw, float time, const DuelPBRRenderer& pbr) const;
    void DrawHangingRope(Vector3 a, Vector3 b, float sag, float thickness, Color col,
                         bool withPennants, int pennantSeed) const;

    // Stage-specific complete renderers
    void DrawDojoTaman(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const;
    void DrawAtapKastil(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const;
    void DrawPantaiSunset(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const;

    bool ready_ = false;
    Shader defaultShader_{};
    Model boxModel_{};
    Model cylModel_{};
    Model cylHiModel_{};
    Model coneModel_{};
    Model sphereModel_{};
};

} // namespace trp::duel
