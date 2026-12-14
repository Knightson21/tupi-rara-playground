#include "games/duel/DuelArena.hpp"
#include "core/Constants.hpp"
#include "rlgl.h"

#include <algorithm>
#include <cmath>

namespace trp::duel {

namespace {

Vector3 Add3(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector3 Sub3(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector3 Scale3(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
float Len3(Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
Vector3 Cross3(Vector3 a, Vector3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vector3 Norm3(Vector3 v, Vector3 fallback = {0.0f, 1.0f, 0.0f}) {
    float l = Len3(v);
    if (l < 0.0001f) return fallback;
    return {v.x / l, v.y / l, v.z / l};
}
Vector3 BasisToWorld(Vector3 base, Vector3 fwd, Vector3 rgt, Vector3 up, float f, float r, float u) {
    return {
        base.x + fwd.x * f + rgt.x * r + up.x * u,
        base.y + fwd.y * f + rgt.y * r + up.y * u,
        base.z + fwd.z * f + rgt.z * r + up.z * u
    };
}
Matrix MakeScaleTranslate(Vector3 pos, float sx, float sy, float sz) {
    Matrix m{};
    m.m0  = sx;   m.m4  = 0.0f; m.m8  = 0.0f; m.m12 = pos.x;
    m.m1  = 0.0f; m.m5  = sy;   m.m9  = 0.0f; m.m13 = pos.y;
    m.m2  = 0.0f; m.m6  = 0.0f; m.m10 = sz;   m.m14 = pos.z;
    m.m3  = 0.0f; m.m7  = 0.0f; m.m11 = 0.0f; m.m15 = 1.0f;
    return m;
}

} // namespace

DuelArenaRenderer::~DuelArenaRenderer() {
    Unload();
}

void DuelArenaRenderer::Init(const DuelPBRRenderer& pbr) {
    if (ready_ || !pbr.IsReady()) return;

    boxModel_    = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    cylModel_    = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 16));
    cylHiModel_  = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 40));
    coneModel_   = LoadModelFromMesh(GenMeshCone(1.0f, 1.0f, 16));
    sphereModel_ = LoadModelFromMesh(GenMeshSphere(1.0f, 14, 10));

    defaultShader_ = boxModel_.materials[0].shader;
    Shader sh = pbr.GetShader();
    boxModel_.materials[0].shader    = sh;
    cylModel_.materials[0].shader    = sh;
    cylHiModel_.materials[0].shader  = sh;
    coneModel_.materials[0].shader   = sh;
    sphereModel_.materials[0].shader = sh;

    ready_ = true;
}

void DuelArenaRenderer::Unload() {
    if (!ready_) return;
    if (IsWindowReady()) {
        boxModel_.materials[0].shader    = defaultShader_;
        cylModel_.materials[0].shader    = defaultShader_;
        cylHiModel_.materials[0].shader  = defaultShader_;
        coneModel_.materials[0].shader   = defaultShader_;
        sphereModel_.materials[0].shader = defaultShader_;
        UnloadModel(boxModel_);
        UnloadModel(cylModel_);
        UnloadModel(cylHiModel_);
        UnloadModel(coneModel_);
        UnloadModel(sphereModel_);
    }
    boxModel_ = {};
    cylModel_ = {};
    cylHiModel_ = {};
    coneModel_ = {};
    sphereModel_ = {};
    ready_ = false;
}

// =============================================================================
// PBR-LIT GEOMETRIC PRIMITIVES
// =============================================================================

void DuelArenaRenderer::DrawBox(Vector3 center, Vector3 fwd, Vector3 rgt, Vector3 up,
                                float sf, float sr, float su, Color col) const {
    if (!ready_) return;
    Matrix m{};
    m.m0  = fwd.x * sf; m.m4  = up.x * su;  m.m8  = rgt.x * sr; m.m12 = center.x;
    m.m1  = fwd.y * sf; m.m5  = up.y * su;  m.m9  = rgt.y * sr; m.m13 = center.y;
    m.m2  = fwd.z * sf; m.m6  = up.z * su;  m.m10 = rgt.z * sr; m.m14 = center.z;
    m.m3  = 0.0f;       m.m7  = 0.0f;       m.m11 = 0.0f;       m.m15 = 1.0f;
    boxModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(boxModel_.meshes[0], boxModel_.materials[0], m);
}

void DuelArenaRenderer::DrawCyl(Vector3 basePos, float radius, float height, Color col) const {
    if (!ready_) return;
    const Model& mdl = (radius > 1.8f) ? cylHiModel_ : cylModel_;
    Matrix m = MakeScaleTranslate(basePos, radius, height, radius);
    mdl.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(mdl.meshes[0], mdl.materials[0], m);
}

void DuelArenaRenderer::DrawConeMesh(Vector3 basePos, float radius, float height, Color col) const {
    if (!ready_) return;
    Matrix m = MakeScaleTranslate(basePos, radius, height, radius);
    coneModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(coneModel_.meshes[0], coneModel_.materials[0], m);
}

void DuelArenaRenderer::DrawSphereMesh(Vector3 center, float radius, Color col) const {
    if (!ready_) return;
    Matrix m = MakeScaleTranslate(center, radius, radius, radius);
    sphereModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(sphereModel_.meshes[0], sphereModel_.materials[0], m);
}

void DuelArenaRenderer::DrawEllipsoid(Vector3 center, Vector3 fwd, Vector3 rgt, Vector3 up,
                                      float sf, float sr, float su, Color col) const {
    if (!ready_) return;
    Matrix m{};
    m.m0  = fwd.x * sf; m.m4  = up.x * su;  m.m8  = rgt.x * sr; m.m12 = center.x;
    m.m1  = fwd.y * sf; m.m5  = up.y * su;  m.m9  = rgt.y * sr; m.m13 = center.y;
    m.m2  = fwd.z * sf; m.m6  = up.z * su;  m.m10 = rgt.z * sr; m.m14 = center.z;
    m.m3  = 0.0f;       m.m7  = 0.0f;       m.m11 = 0.0f;       m.m15 = 1.0f;
    sphereModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(sphereModel_.meshes[0], sphereModel_.materials[0], m);
}

void DuelArenaRenderer::DrawSegment(Vector3 a, Vector3 b, float rA, float rB, Color col) const {
    if (!ready_) return;
    Vector3 diff = Sub3(b, a);
    float len = Len3(diff);
    if (len < 0.001f) return;
    Vector3 up = Scale3(diff, 1.0f / len);
    Vector3 ref = (std::fabs(up.y) < 0.94f) ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{1.0f, 0.0f, 0.0f};
    Vector3 rgt = Norm3(Cross3(ref, up), {1.0f, 0.0f, 0.0f});
    Vector3 fwd = Norm3(Cross3(up, rgt), {0.0f, 0.0f, 1.0f});
    float rAvg = (rA + rB) * 0.5f;
    Matrix m{};
    m.m0  = rgt.x * rAvg; m.m4  = up.x * len; m.m8  = fwd.x * rAvg; m.m12 = a.x;
    m.m1  = rgt.y * rAvg; m.m5  = up.y * len; m.m9  = fwd.y * rAvg; m.m13 = a.y;
    m.m2  = rgt.z * rAvg; m.m6  = up.z * len; m.m10 = fwd.z * rAvg; m.m14 = a.z;
    m.m3  = 0.0f;         m.m7  = 0.0f;       m.m11 = 0.0f;         m.m15 = 1.0f;
    cylModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(cylModel_.meshes[0], cylModel_.materials[0], m);
}

// =============================================================================
// 2D LAYERED ATMOSPHERIC SKY BACKDROPS (MOUNTAINS, CITADELS, SUNSET ISLANDS)
// =============================================================================

void DuelArenaRenderer::DrawSkyBackdrop(ArenaTheme arena, int w, int h, float time) const {
    float fw = static_cast<float>(w);
    float fh = static_cast<float>(h);

    if (arena == ArenaTheme::AtapKastil) {
        // Moonlit Gothic Citadel Midnight Sky
        DrawRectangleGradientV(0, 0, w, static_cast<int>(fh * 0.62f), {14, 18, 46, 255}, {44, 38, 86, 255});
        DrawRectangleGradientV(0, static_cast<int>(fh * 0.60f), w, h - static_cast<int>(fh * 0.60f),
                               {44, 38, 86, 255}, {76, 52, 108, 255});

        // Subtle twinkling starfield
        for (int i = 0; i < 42; ++i) {
            float sx = std::fmod(static_cast<float>(i) * 197.3f + 43.0f, fw);
            float sy = std::fmod(static_cast<float>(i) * 89.7f + 19.0f, fh * 0.42f);
            float tw = 0.40f + 0.60f * (0.5f + 0.5f * std::sin(time * 2.4f + static_cast<float>(i) * 1.7f));
            DrawCircle(static_cast<int>(sx), static_cast<int>(sy), (i % 4 == 0) ? 2.0f : 1.2f,
                       ColorAlpha({228, 236, 255, 255}, tw * 0.72f));
        }

        // Luminous Full Moon + layered atmospheric halo
        int moonX = static_cast<int>(fw * 0.76f);
        int moonY = static_cast<int>(fh * 0.22f);
        DrawCircle(moonX, moonY, fh * 0.145f, ColorAlpha({146, 178, 255, 255}, 0.10f));
        DrawCircle(moonX, moonY, fh * 0.092f, ColorAlpha({216, 228, 255, 255}, 0.22f));
        DrawCircle(moonX, moonY, fh * 0.056f, {246, 248, 255, 255});

        // Drifting moonlit clouds
        for (int c = 0; c < 6; ++c) {
            float cx = std::fmod(static_cast<float>(c) * fw * 0.24f + time * (6.0f + (c % 3) * 3.0f), fw + 260.0f) - 130.0f;
            float cy = fh * (0.18f + (c % 3) * 0.09f);
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), fw * 0.11f, fh * 0.024f,
                        ColorAlpha({108, 96, 156, 255}, 0.26f));
        }

        // Distant jagged mountain ridge silhouette
        int horizonY = static_cast<int>(fh * 0.56f);
        for (int m = 0; m < 10; ++m) {
            float mx = (static_cast<float>(m) - 0.5f) * (fw / 8.5f);
            float mw = fw * 0.22f;
            float mh = fh * (0.10f + static_cast<float>((m * 7) % 5) * 0.025f);
            DrawTriangle({mx, static_cast<float>(horizonY)},
                         {mx + mw, static_cast<float>(horizonY)},
                         {mx + mw * 0.48f, static_cast<float>(horizonY) - mh},
                         {24, 24, 54, 255});
        }
    } else if (arena == ArenaTheme::PantaiSunset) {
        // Rich Tropical Golden-Hour Sunset Sky
        DrawRectangleGradientV(0, 0, w, static_cast<int>(fh * 0.36f), {62, 34, 96, 255}, {166, 66, 108, 255});
        DrawRectangleGradientV(0, static_cast<int>(fh * 0.35f), w, static_cast<int>(fh * 0.24f),
                               {166, 66, 108, 255}, {252, 148, 72, 255});
        DrawRectangleGradientV(0, static_cast<int>(fh * 0.58f), w, h - static_cast<int>(fh * 0.58f),
                               {252, 168, 86, 255}, {214, 118, 78, 255});

        // Blazing Golden Sunset Sun + multi-band warm atmospheric bloom
        int sunX = w / 2;
        int sunY = static_cast<int>(fh * 0.43f);
        DrawCircle(sunX, sunY, fh * 0.22f, ColorAlpha({255, 166, 72, 255}, 0.16f));
        DrawCircle(sunX, sunY, fh * 0.145f, ColorAlpha({255, 206, 98, 255}, 0.30f));
        DrawCircle(sunX, sunY, fh * 0.088f, {255, 232, 134, 255});

        // Warm lit horizontal sunset cloud bands
        for (int c = 0; c < 7; ++c) {
            float cx = std::fmod(static_cast<float>(c) * fw * 0.21f + time * (5.0f + (c % 2) * 3.0f), fw + 280.0f) - 140.0f;
            float cy = fh * (0.16f + (c % 4) * 0.065f);
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), fw * 0.12f, fh * 0.018f,
                        ColorAlpha({255, 198, 128, 255}, 0.32f));
        }

        // Distant tropical volcanic island silhouettes along the horizon
        int horizonY = static_cast<int>(fh * 0.52f);
        DrawTriangle({fw * 0.04f, static_cast<float>(horizonY)},
                     {fw * 0.28f, static_cast<float>(horizonY)},
                     {fw * 0.15f, fh * 0.41f}, {94, 52, 86, 220});
        DrawTriangle({fw * 0.72f, static_cast<float>(horizonY)},
                     {fw * 0.98f, static_cast<float>(horizonY)},
                     {fw * 0.86f, fh * 0.40f}, {94, 52, 86, 220});
    } else {
        // Dojo Taman — Crisp Golden-Morning Japanese Mountain Sky
        DrawRectangleGradientV(0, 0, w, static_cast<int>(fh * 0.52f), {64, 146, 226, 255}, {162, 212, 246, 255});
        DrawRectangleGradientV(0, static_cast<int>(fh * 0.50f), w, h - static_cast<int>(fh * 0.50f),
                               {162, 212, 246, 255}, {252, 228, 186, 255});

        // Soft warm morning sun glow
        int sunX = static_cast<int>(fw * 0.22f);
        int sunY = static_cast<int>(fh * 0.20f);
        DrawCircle(sunX, sunY, fh * 0.13f, ColorAlpha({255, 246, 206, 255}, 0.24f));
        DrawCircle(sunX, sunY, fh * 0.055f, ColorAlpha({255, 252, 232, 255}, 0.75f));

        // Drifting cumulus clouds
        for (int c = 0; c < 6; ++c) {
            float cx = std::fmod(static_cast<float>(c) * fw * 0.23f + time * (4.5f + (c % 3) * 2.0f), fw + 260.0f) - 130.0f;
            float cy = fh * (0.14f + (c % 3) * 0.07f);
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), fw * 0.095f, fh * 0.025f,
                        ColorAlpha(WHITE, 0.52f));
            DrawEllipse(static_cast<int>(cx + fw * 0.03f), static_cast<int>(cy - fh * 0.01f),
                        fw * 0.06f, fh * 0.022f, ColorAlpha(WHITE, 0.45f));
        }

        // Distant Mt. Fuji-inspired misty blue mountain range
        int horizonY = static_cast<int>(fh * 0.56f);
        DrawTriangle({fw * 0.24f, static_cast<float>(horizonY)},
                     {fw * 0.76f, static_cast<float>(horizonY)},
                     {fw * 0.50f, fh * 0.30f}, {116, 152, 198, 210});
        // Snow-dusted peak cap
        DrawTriangle({fw * 0.435f, fh * 0.365f},
                     {fw * 0.565f, fh * 0.365f},
                     {fw * 0.50f, fh * 0.30f}, {244, 248, 255, 225});
        // Flanking misty foothills
        DrawTriangle({-fw * 0.04f, static_cast<float>(horizonY)},
                     {fw * 0.38f, static_cast<float>(horizonY)},
                     {fw * 0.16f, fh * 0.42f}, {92, 134, 156, 220});
        DrawTriangle({fw * 0.62f, static_cast<float>(horizonY)},
                     {fw * 1.04f, static_cast<float>(horizonY)},
                     {fw * 0.84f, fh * 0.41f}, {92, 134, 156, 220});
    }
}

// =============================================================================
// REUSABLE DETAILED 3D PROPS (LANTERNS, TORCHES, TREES, PAVILIONS, TOWERS)
// =============================================================================

void DuelArenaRenderer::DrawFlickeringFlame(Vector3 basePos, float scale, float time, float seed,
                                            const DuelPBRRenderer& pbr) const {
    float f1 = std::sin(time * 12.0f + seed * 3.1f);
    float f2 = std::cos(time * 17.5f + seed * 5.7f);
    float f3 = std::sin(time * 9.2f + seed * 2.3f);

    // Glowing ember bed
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.9f));
    DrawEllipsoid({basePos.x, basePos.y + 0.04f * scale, basePos.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  0.18f * scale, 0.18f * scale, 0.08f * scale, {236, 72, 22, 255});

    // Organic overlapping flickering fire tongues (crimson-orange outer -> amber mid -> golden core)
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(2.5f));
    DrawEllipsoid({basePos.x + f2 * 0.04f * scale, basePos.y + (0.20f + 0.04f * f1) * scale, basePos.z + f3 * 0.03f * scale},
                  {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  0.145f * scale, 0.135f * scale, (0.24f + 0.05f * f1) * scale, {255, 108, 24, 255});
    DrawEllipsoid({basePos.x - 0.07f * scale, basePos.y + (0.16f - 0.03f * f2) * scale, basePos.z + 0.04f * scale},
                  {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  0.095f * scale, 0.095f * scale, (0.18f + 0.04f * f2) * scale, {255, 148, 34, 255});
    DrawEllipsoid({basePos.x + 0.06f * scale, basePos.y + (0.18f + 0.03f * f3) * scale, basePos.z - 0.04f * scale},
                  {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  0.090f * scale, 0.090f * scale, (0.20f + 0.03f * f3) * scale, {255, 168, 42, 255});
    // Bright white-gold inner core + rising flame wisps
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(3.0f));
    DrawEllipsoid({basePos.x, basePos.y + 0.14f * scale, basePos.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  0.085f * scale, 0.085f * scale, 0.14f * scale, {255, 232, 134, 255});
    float sparkU = std::fmod(time * 1.4f + seed * 0.7f, 1.0f);
    DrawSphereMesh({basePos.x + std::sin(sparkU * 6.0f + seed) * 0.09f * scale,
                    basePos.y + (0.34f + sparkU * 0.42f) * scale,
                    basePos.z + std::cos(sparkU * 5.0f + seed) * 0.07f * scale},
                   0.028f * scale * (1.0f - sparkU * 0.6f), {255, 212, 92, 255});
}

void DuelArenaRenderer::DrawPaperLantern(Vector3 center, float scale, const DuelPBRRenderer& pbr) const {
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
    DrawBox({center.x, center.y - 0.18f * scale, center.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
            0.28f * scale, 0.28f * scale, 0.05f * scale, {62, 34, 24, 255});
    // Glowing warm shoji paper lantern core
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.9f));
    DrawBox(center, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
            0.22f * scale, 0.22f * scale, 0.30f * scale, {255, 214, 134, 255});
    // Dark lacquered timber corner struts & pagoda roof cap
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.40f));
    DrawBox({center.x, center.y + 0.18f * scale, center.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
            0.34f * scale, 0.34f * scale, 0.05f * scale, {54, 28, 22, 255});
    DrawConeMesh({center.x, center.y + 0.20f * scale, center.z}, 0.25f * scale, 0.16f * scale, {48, 26, 22, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.90f));
    DrawSphereMesh({center.x, center.y + 0.37f * scale, center.z}, 0.045f * scale, {226, 182, 74, 255});
}

void DuelArenaRenderer::DrawStoneToroLantern(Vector3 basePos, float scale, const DuelPBRRenderer& pbr) const {
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    Color st{148, 152, 146, 255};
    Color stDark{114, 118, 114, 255};
    DrawCyl(basePos, 0.34f * scale, 0.16f * scale, stDark);
    DrawCyl({basePos.x, basePos.y + 0.16f * scale, basePos.z}, 0.15f * scale, 0.85f * scale, st);
    DrawCyl({basePos.x, basePos.y + 1.00f * scale, basePos.z}, 0.32f * scale, 0.14f * scale, stDark);
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.85f));
    DrawBox({basePos.x, basePos.y + 1.28f * scale, basePos.z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
            0.24f * scale, 0.24f * scale, 0.34f * scale, {255, 206, 118, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    DrawConeMesh({basePos.x, basePos.y + 1.46f * scale, basePos.z}, 0.44f * scale, 0.28f * scale, stDark);
    DrawSphereMesh({basePos.x, basePos.y + 1.76f * scale, basePos.z}, 0.07f * scale, st);
}

void DuelArenaRenderer::DrawSakuraOrPineTree(Vector3 basePos, float scale, bool isSakura, float time,
                                             float seed, const DuelPBRRenderer& pbr) const {
    float sway = std::sin(time * 1.4f + seed) * 0.08f * scale;
    Vector3 lean{std::cos(seed * 2.1f) * 0.45f * scale, 0.0f, std::sin(seed * 2.1f) * 0.45f * scale};

    // Sculpted gnarled dark-bark curved trunk + 3 structural limbs (ZERO straight sticks!)
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.78f));
    Color bark = isSakura ? Color{78, 52, 44, 255} : Color{86, 62, 44, 255};
    Vector3 p0 = basePos;
    Vector3 p1 = {p0.x + lean.x * 0.35f, p0.y + 1.15f * scale, p0.z + lean.z * 0.35f};
    Vector3 p2 = {p0.x + lean.x * 0.85f + sway * 0.3f, p0.y + 2.35f * scale, p0.z + lean.z * 0.85f};
    DrawSegment(p0, p1, 0.32f * scale, 0.24f * scale, bark);
    DrawSegment(p1, p2, 0.24f * scale, 0.15f * scale, bark);

    // Flared surface roots & garden moss boulder
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.86f));
    DrawEllipsoid({basePos.x + 0.42f * scale, basePos.y + 0.16f * scale, basePos.z + 0.22f * scale},
                  {1, 0, 0}, {0, 0, 1}, {0, 1, 0}, 0.42f * scale, 0.32f * scale, 0.24f * scale, {124, 130, 122, 255});

    // Branching limbs + layered flat-crowned Japanese foliage clouds!
    const float brAngles[4] = {0.2f + seed, 1.85f + seed, 3.4f + seed, 4.95f + seed};
    const float brLen[4]    = {1.45f, 1.25f, 1.35f, 1.05f};
    const float brRise[4]   = {0.65f, 0.92f, 0.55f, 1.15f};
    Color leafA = isSakura ? Color{252, 178, 206, 255} : Color{48, 126, 68, 255};
    Color leafB = isSakura ? Color{255, 206, 226, 255} : Color{68, 154, 82, 255};
    Color leafC = isSakura ? Color{236, 136, 176, 255} : Color{36, 102, 56, 255};

    for (int b = 0; b < 4; ++b) {
        Vector3 start = (b < 2) ? p2 : Add3(Scale3(p1, 0.35f), Scale3(p2, 0.65f));
        Vector3 tip{
            start.x + std::cos(brAngles[b]) * brLen[b] * scale + sway,
            start.y + brRise[b] * scale,
            start.z + std::sin(brAngles[b]) * brLen[b] * scale + sway * 0.4f
        };
        pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.76f));
        DrawSegment(start, tip, 0.12f * scale, 0.055f * scale, bark);

        pbr.SetMaterial(DuelPBRRenderer::PresetFoliage(0.66f));
        DrawEllipsoid(tip, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                      1.15f * scale, 1.02f * scale, 0.48f * scale, (b % 2 == 0) ? leafA : leafB);
        DrawEllipsoid({tip.x + 0.38f * scale, tip.y - 0.16f * scale, tip.z - 0.24f * scale},
                      {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                      0.82f * scale, 0.78f * scale, 0.36f * scale, leafC);
    }
    // Crown apex cluster
    pbr.SetMaterial(DuelPBRRenderer::PresetFoliage(0.64f));
    DrawEllipsoid({p2.x + sway, p2.y + 1.05f * scale, p2.z},
                  {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                  1.32f * scale, 1.18f * scale, 0.56f * scale, leafB);
}

void DuelArenaRenderer::DrawDojoPavilion(Vector3 basePos, float yaw, const DuelPBRRenderer& pbr) const {
    Vector3 fwd{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgt{-fwd.z, 0.0f, fwd.x};
    Vector3 up{0.0f, 1.0f, 0.0f};

    // 1. Carved stone veranda plinth + front temple steps
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 0.35f), fwd, rgt, up, 4.4f, 9.6f, 0.70f, {136, 138, 134, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 2.35f, 0.0f, 0.16f), fwd, rgt, up, 0.75f, 3.2f, 0.32f, {150, 152, 148, 255});

    // 2. Warm glowing shoji sliding screens + dark cedar hall framing
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.25f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.1f, 0.0f, 2.15f), fwd, rgt, up, 2.8f, 7.6f, 2.9f, {255, 224, 158, 255});

    // 3. Vermilion & dark-cedar vertical timber pillars + horizontal lintels
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.44f));
    const float colR[5] = {-4.1f, -2.05f, 0.0f, 2.05f, 4.1f};
    for (float cr : colR) {
        Vector3 cBase = BasisToWorld(basePos, fwd, rgt, up, 1.68f, cr, 0.70f);
        DrawCyl(cBase, 0.17f, 3.05f, {146, 38, 34, 255});
    }
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.72f, 0.0f, 3.62f), fwd, rgt, up, 0.34f, 9.2f, 0.28f, {72, 38, 26, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.72f, 0.0f, 1.05f), fwd, rgt, up, 0.20f, 8.8f, 0.16f, {84, 46, 30, 255});

    // 4. Sweeping Two-Tier Pagoda Tiled Roofs with upturned eaves & golden ridge finials!
    auto drawPagodaRoof = [&](float yBase, float width, float depth, float roofH) {
        pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.62f));
        Color tileDark{46, 54, 68, 255};
        Color tileMid{58, 68, 84, 255};
        for (int tier = 0; tier < 4; ++tier) {
            float u = static_cast<float>(tier) / 3.0f;
            float wT = width * (1.0f - u * 0.42f);
            float dT = depth * (1.0f - u * 0.52f);
            DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, yBase + u * roofH),
                    fwd, rgt, up, dT, wT, roofH * 0.34f, (tier % 2 == 0) ? tileDark : tileMid);
        }
        // Upturned gable end eaves
        for (int s = -1; s <= 1; s += 2) {
            DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, s * (width * 0.50f), yBase + 0.18f),
                    fwd, rgt, up, depth * 0.96f, 0.55f, 0.24f, {42, 48, 62, 255});
        }
        // Golden ceremonial ridge beam & finials
        pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.92f));
        DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, yBase + roofH + 0.18f),
                fwd, rgt, up, 0.28f, width * 0.62f, 0.22f, {222, 178, 72, 255});
    };

    drawPagodaRoof(3.85f, 11.4f, 5.4f, 1.35f);
    // Upper pavilion story
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 5.65f), fwd, rgt, up, 2.8f, 5.8f, 1.15f, {86, 46, 32, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.30f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.44f, 0.0f, 5.65f), fwd, rgt, up, 0.12f, 4.4f, 0.72f, {255, 224, 156, 255});
    drawPagodaRoof(6.25f, 8.2f, 4.2f, 1.20f);

    // Warm hanging lanterns under the veranda eaves
    DrawPaperLantern(BasisToWorld(basePos, fwd, rgt, up, 1.95f, -2.9f, 3.10f), 1.05f, pbr);
    DrawPaperLantern(BasisToWorld(basePos, fwd, rgt, up, 1.95f,  2.9f, 3.10f), 1.05f, pbr);
}

void DuelArenaRenderer::DrawToriiGate(Vector3 basePos, float yaw, float scale, const DuelPBRRenderer& pbr) const {
    Vector3 fwd{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgt{-fwd.z, 0.0f, fwd.x};
    Vector3 up{0.0f, 1.0f, 0.0f};
    Color vermilion{196, 42, 36, 255};
    Color darkCap{34, 32, 38, 255};

    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    for (int s = -1; s <= 1; s += 2) {
        DrawCyl(BasisToWorld(basePos, fwd, rgt, up, 0.0f, s * 1.45f * scale, 0.0f), 0.30f * scale, 0.42f * scale, {64, 66, 72, 255});
    }
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.40f));
    for (int s = -1; s <= 1; s += 2) {
        DrawCyl(BasisToWorld(basePos, fwd, rgt, up, 0.0f, s * 1.45f * scale, 0.38f * scale), 0.20f * scale, 3.35f * scale, vermilion);
    }
    // Lower tie beam (Nuki) & Upper lintel (Kasagi)
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 3.05f * scale), fwd, rgt, up, 0.24f * scale, 4.2f * scale, 0.22f * scale, vermilion);
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 3.72f * scale), fwd, rgt, up, 0.38f * scale, 4.9f * scale, 0.28f * scale, vermilion);
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 3.92f * scale), fwd, rgt, up, 0.46f * scale, 5.2f * scale, 0.16f * scale, darkCap);
    // Center calligraphy plaque
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.25f, 0.90f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.14f * scale, 0.0f, 3.38f * scale), fwd, rgt, up, 0.10f * scale, 0.52f * scale, 0.62f * scale, {222, 178, 72, 255});
}

void DuelArenaRenderer::DrawWavingBanner(Vector3 topAnchor, Vector3 outDir, float width, float height,
                                         Color primary, Color trim, float time, float seed,
                                         const DuelPBRRenderer& pbr) const {
    Vector3 up{0.0f, 1.0f, 0.0f};
    Vector3 rgt = Norm3(Cross3(up, outDir), {1.0f, 0.0f, 0.0f});

    // Iron crossbar
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.32f, 0.88f));
    DrawBox(topAnchor, outDir, rgt, up, 0.08f, width * 1.18f, 0.08f, {54, 58, 68, 255});

    // Multi-segment gently billowing fabric banner!
    pbr.SetMaterial(DuelPBRRenderer::PresetFabric(0.78f, 0.35f));
    constexpr int segs = 5;
    float segH = height / static_cast<float>(segs);
    for (int s = 0; s < segs; ++s) {
        float u = (static_cast<float>(s) + 0.5f) / static_cast<float>(segs);
        float wave = std::sin(time * 3.4f - u * 3.8f + seed) * (0.14f * u);
        float segW = width * (1.0f - (s == segs - 1 ? 0.26f : 0.0f));
        Vector3 c = BasisToWorld(topAnchor, outDir, rgt, up, wave, 0.0f, -(static_cast<float>(s) + 0.5f) * segH);
        DrawBox(c, outDir, rgt, up, 0.035f, segW, segH * 1.04f, primary);
        // Gold vertical center trim stripe
        DrawBox(BasisToWorld(c, outDir, rgt, up, 0.022f, 0.0f, 0.0f), outDir, rgt, up, 0.02f, segW * 0.20f, segH * 0.96f, trim);
    }
}

void DuelArenaRenderer::DrawGothicTower(Vector3 basePos, float radius, float height, Color roofTint,
                                        float time, float seed, const DuelPBRRenderer& pbr) const {
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    Color stone{86, 94, 118, 255};
    Color stoneDark{60, 66, 86, 255};

    // Heavy masonry tower shaft + flaring corbel battlement collar
    DrawCyl(basePos, radius * 1.12f, 0.75f, stoneDark);
    DrawCyl({basePos.x, basePos.y + 0.70f, basePos.z}, radius, height, stone);
    DrawCyl({basePos.x, basePos.y + height + 0.45f, basePos.z}, radius * 1.16f, 0.42f, stoneDark);

    // Tall steep gothic conical slate roof spire + metal finial!
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.62f));
    DrawConeMesh({basePos.x, basePos.y + height + 0.86f, basePos.z}, radius * 1.24f, radius * 2.65f, roofTint);
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.92f));
    DrawCyl({basePos.x, basePos.y + height + 0.86f + radius * 2.55f, basePos.z}, 0.055f, 0.75f, {214, 178, 86, 255});

    // Warm torchlit gothic arched window facing arena center!
    Vector3 toCenter = Norm3({-basePos.x, 0.0f, -basePos.z}, {0.0f, 0.0f, 1.0f});
    Vector3 rgt = Norm3(Cross3({0, 1, 0}, toCenter), {1, 0, 0});
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.65f));
    Vector3 winPos = BasisToWorld({basePos.x, basePos.y + height * 0.66f, basePos.z}, toCenter, rgt, {0, 1, 0}, radius * 0.96f, 0.0f, 0.0f);
    DrawBox(winPos, toCenter, rgt, {0, 1, 0}, 0.14f, 0.36f, 0.86f, {255, 192, 92, 255});

    // Fluttering heraldic cloth banner hung from the turret parapet!
    Vector3 banPos = BasisToWorld({basePos.x, basePos.y + height + 0.32f, basePos.z}, toCenter, rgt, {0, 1, 0}, radius * 1.22f, 0.0f, 0.0f);
    Color banCol = (static_cast<int>(seed) % 2 == 0) ? Color{176, 36, 54, 255} : Color{42, 84, 178, 255};
    DrawWavingBanner(banPos, toCenter, 0.68f, 1.95f, banCol, {226, 186, 78, 255}, time, seed, pbr);
}

void DuelArenaRenderer::DrawCastleKeep(Vector3 basePos, float yaw, float time, const DuelPBRRenderer& pbr) const {
    Vector3 fwd{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgt{-fwd.z, 0.0f, fwd.x};
    Vector3 up{0.0f, 1.0f, 0.0f};

    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
    Color keepStone{76, 84, 108, 255};
    Color keepDark{54, 60, 82, 255};

    // Main Citadel Keep Wall + Crenellated Battlements (framed cleanly below HUD!)
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 2.35f), fwd, rgt, up, 3.6f, 8.8f, 4.7f, keepStone);
    for (float br : {-3.4f, -1.4f, 1.4f, 3.4f}) {
        DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.88f, br, 2.25f), fwd, rgt, up, 0.50f, 0.62f, 4.5f, keepDark);
    }
    for (int m = -4; m <= 4; ++m) {
        DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.68f, static_cast<float>(m) * 1.00f, 4.92f),
                fwd, rgt, up, 0.42f, 0.54f, 0.54f, keepDark);
    }

    // Center Gothic Slate Peak Roof over Keep Hall
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.62f));
    DrawConeMesh(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 4.70f), 2.15f, 2.55f, {46, 56, 98, 255});

    // Grand Arched Gothic Stained-Glass Windows glowing warmly!
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.55f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.88f, 0.0f, 2.75f), fwd, rgt, up, 0.14f, 1.25f, 1.95f, {255, 198, 102, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.88f, -2.40f, 2.90f), fwd, rgt, up, 0.14f, 0.58f, 1.32f, {124, 198, 255, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 1.88f,  2.40f, 2.90f), fwd, rgt, up, 0.14f, 0.58f, 1.32f, {124, 198, 255, 255});

    // Twin Flanking Gothic Bell Turrets with steep pointed spires & fluttering heraldic banners!
    DrawGothicTower(BasisToWorld(basePos, fwd, rgt, up, 0.4f, -4.9f, 0.0f), 1.18f, 4.35f, {48, 68, 134, 255}, time, 1.0f, pbr);
    DrawGothicTower(BasisToWorld(basePos, fwd, rgt, up, 0.4f,  4.9f, 0.0f), 1.18f, 4.35f, {132, 38, 66, 255}, time, 2.0f, pbr);
}

void DuelArenaRenderer::DrawCurvedPalmTree(Vector3 basePos, Vector3 leanDir, float height, float time,
                                           float seed, const DuelPBRRenderer& pbr) const {
    Vector3 lean = Norm3({leanDir.x, 0.0f, leanDir.z}, {1.0f, 0.0f, 0.0f});
    float breeze = std::sin(time * 1.9f + seed) * 0.12f;

    // 5-segment curving ringed palm trunk
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.74f));
    Vector3 prev = basePos;
    constexpr int segs = 5;
    for (int s = 1; s <= segs; ++s) {
        float u = static_cast<float>(s) / static_cast<float>(segs);
        float curve = u * u * 1.35f + breeze * u * u;
        Vector3 next{
            basePos.x + lean.x * curve,
            basePos.y + height * u,
            basePos.z + lean.z * curve
        };
        float rA = 0.25f * (1.0f - (u - 0.2f) * 0.42f);
        float rB = 0.25f * (1.0f - u * 0.46f);
        Color bark = (s % 2 == 0) ? Color{148, 104, 64, 255} : Color{128, 88, 54, 255};
        DrawSegment(prev, next, rA, rB, bark);
        prev = next;
    }

    // Clustered coconuts under the crown
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.68f));
    for (int c = 0; c < 3; ++c) {
        float ca = seed + c * (2.0f * PI / 3.0f);
        DrawSphereMesh({prev.x + std::cos(ca) * 0.18f, prev.y - 0.14f, prev.z + std::sin(ca) * 0.18f},
                       0.12f, {86, 54, 30, 255});
    }

    // 8 Individually Arched Segmented Palm Frond Blades (ZERO green spheres!)
    pbr.SetMaterial(DuelPBRRenderer::PresetFoliage(0.58f));
    constexpr int fronds = 8;
    for (int f = 0; f < fronds; ++f) {
        float fa = seed + (static_cast<float>(f) / static_cast<float>(fronds)) * 2.0f * PI;
        float fSway = std::sin(time * 2.5f + seed + static_cast<float>(f) * 0.8f) * 0.08f;
        Vector3 dir{std::cos(fa), 0.0f, std::sin(fa)};
        Vector3 rgt{-dir.z, 0.0f, dir.x};
        Vector3 up{0.0f, 1.0f, 0.0f};
        Color frondCol = (f % 2 == 0) ? Color{52, 152, 68, 255} : Color{68, 174, 76, 255};

        Vector3 fPrev = prev;
        for (int seg = 1; seg <= 3; ++seg) {
            float u = static_cast<float>(seg) / 3.0f;
            float reach = 2.05f * u;
            float archY = std::sin(u * PI * 0.65f) * 0.55f - u * u * 0.78f + fSway * u;
            Vector3 fNext{prev.x + dir.x * reach, prev.y + archY, prev.z + dir.z * reach};
            Vector3 mid = Scale3(Add3(fPrev, fNext), 0.5f);
            Vector3 segFwd = Norm3(Sub3(fNext, fPrev), dir);
            Vector3 segUp = Norm3(Cross3(rgt, segFwd), up);
            float segLen = Len3(Sub3(fNext, fPrev));
            float leafW = (seg == 1) ? 0.34f : ((seg == 2) ? 0.44f : 0.24f);
            DrawBox(mid, segFwd, rgt, segUp, segLen * 1.08f, leafW, 0.045f, frondCol);
            fPrev = fNext;
        }
    }
}

void DuelArenaRenderer::DrawTikiCabana(Vector3 basePos, float yaw, float time, const DuelPBRRenderer& pbr) const {
    Vector3 fwd{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgt{-fwd.z, 0.0f, fwd.x};
    Vector3 up{0.0f, 1.0f, 0.0f};

    // Raised timber cabana deck & bamboo stilts
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.56f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 0.40f), fwd, rgt, up, 3.4f, 5.2f, 0.28f, {158, 108, 62, 255});
    for (float fx : {-1.4f, 1.4f}) {
        for (float fr : {-2.2f, 2.2f}) {
            DrawCyl(BasisToWorld(basePos, fwd, rgt, up, fx, fr, -0.35f), 0.13f, 3.25f, {136, 92, 52, 255});
        }
    }
    // Thatched tropical pyramid roof (layered golden straw cones/tiers)
    pbr.SetMaterial(DuelPBRRenderer::PresetFabric(0.90f, 0.10f));
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 2.95f), fwd, rgt, up, 4.3f, 6.2f, 0.32f, {212, 168, 92, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 3.35f), fwd, rgt, up, 3.3f, 5.0f, 0.42f, {196, 150, 78, 255});
    DrawBox(BasisToWorld(basePos, fwd, rgt, up, 0.0f, 0.0f, 3.82f), fwd, rgt, up, 2.1f, 3.5f, 0.46f, {182, 138, 68, 255});

    // Warm glowing tiki bar lanterns strung across the cabana eaves!
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(2.0f));
    for (int l = -2; l <= 2; ++l) {
        float fl = static_cast<float>(l);
        float sway = std::sin(time * 2.2f + fl) * 0.03f;
        Vector3 lPos = BasisToWorld(basePos, fwd, rgt, up, 1.85f, fl * 1.05f + sway, 2.66f - std::fabs(fl) * 0.04f);
        DrawSphereMesh(lPos, 0.11f, (l % 2 == 0) ? Color{255, 206, 96, 255} : Color{255, 132, 82, 255});
    }
}

void DuelArenaRenderer::DrawHangingRope(Vector3 a, Vector3 b, float sag, float thickness, Color col,
                                        bool withPennants, int pennantSeed) const {
    constexpr int segs = 6;
    Vector3 prev = a;
    const Color pennants[4] = {
        {242, 78, 64, 255}, {252, 198, 56, 255}, {58, 196, 224, 255}, {244, 108, 178, 255}
    };
    for (int s = 1; s <= segs; ++s) {
        float u = static_cast<float>(s) / static_cast<float>(segs);
        Vector3 next{
            a.x + (b.x - a.x) * u,
            a.y + (b.y - a.y) * u - std::sin(u * PI) * sag,
            a.z + (b.z - a.z) * u
        };
        DrawSegment(prev, next, thickness, thickness, col);
        if (withPennants && s < segs) {
            Vector3 dir = Norm3(Sub3(next, prev), {1, 0, 0});
            Vector3 up{0, 1, 0};
            Vector3 out = Norm3(Cross3(up, dir), {0, 0, 1});
            DrawBox({next.x, next.y - 0.14f, next.z}, dir, out, up,
                    0.22f, 0.025f, 0.24f, pennants[(s + pennantSeed) % 4]);
        }
        prev = next;
    }
}

// =============================================================================
// STAGE 1 — DOJO TAMAN (TRADITIONAL JAPANESE GARDEN COURTYARD)
// =============================================================================

void DuelArenaRenderer::DrawDojoTaman(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const {
    // 1. Lush Japanese Moss & Raked Zen Gravel Outer Courtyard
    pbr.SetMaterial(DuelPBRRenderer::PresetFoliage(0.86f));
    DrawCyl({0.0f, -0.44f, 0.0f}, 28.0f, 0.26f, {76, 138, 68, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.88f));
    DrawCyl({0.0f, -0.22f, 0.0f}, ARENA_RADIUS + 2.4f, 0.12f, {196, 190, 176, 255}); // Raked zen gravel ring

    // 2. Carved Stone Foundation Plinth + Warm Hinoki Cedar Plank Fighting Deck!
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.82f));
    DrawCyl({0.0f, -0.18f, 0.0f}, ARENA_RADIUS + 0.56f, 0.18f, {128, 130, 126, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
    DrawCyl({0.0f, -0.04f, 0.0f}, ARENA_RADIUS + 0.20f, 0.06f, {118, 72, 42, 255});    // Dark mahogany bevel rim
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.42f));
    DrawCyl({0.0f,  0.00f, 0.0f}, ARENA_RADIUS - 0.06f, 0.036f, {218, 176, 122, 255}); // Sunlit cedar planks!
    // Center Crimson-Gold Dojo Crest Inlay
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.36f));
    DrawCyl({0.0f,  0.035f, 0.0f}, 1.56f, 0.008f, {162, 46, 42, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.28f, 0.85f));
    DrawCyl({0.0f,  0.039f, 0.0f}, 1.38f, 0.006f, {218, 174, 78, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.40f));
    DrawCyl({0.0f,  0.042f, 0.0f}, 1.24f, 0.006f, {232, 194, 140, 255});

    // 3. Camera-Aware Traditional Wooden Balustrade & Glowing Andon Corner Lanterns!
    constexpr int sides = 8;
    for (int i = 0; i < sides; ++i) {
        float a0 = (static_cast<float>(i) / sides) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / sides) * 2.0f * PI;
        Vector3 p0{std::cos(a0) * ARENA_RADIUS, 0.0f, std::sin(a0) * ARENA_RADIUS};
        Vector3 p1{std::cos(a1) * ARENA_RADIUS, 0.0f, std::sin(a1) * ARENA_RADIUS};
        Vector3 midWall{(p0.x + p1.x) * 0.5f, 0.0f, (p0.z + p1.z) * 0.5f};

        float p0Dot = (p0.x * camDir.x + p0.z * camDir.z) / ARENA_RADIUS;
        float segDot = (midWall.x * camDir.x + midWall.z * camDir.z) / ARENA_RADIUS;

        if (p0Dot < 0.48f) {
            pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
            DrawCyl({p0.x, 0.0f, p0.z}, 0.28f, 0.24f, {126, 128, 124, 255});
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.42f));
            DrawCyl({p0.x, 0.22f, p0.z}, 0.16f, 1.56f, {92, 48, 30, 255});
            pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.90f));
            DrawCyl({p0.x, 1.66f, p0.z}, 0.19f, 0.10f, {218, 174, 72, 255});
            DrawPaperLantern({p0.x, 1.98f, p0.z}, 0.92f, pbr);
        } else {
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
            DrawCyl({p0.x, 0.0f, p0.z}, 0.18f, 0.22f, {92, 48, 30, 255});
        }

        if (segDot < 0.40f) {
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.44f));
            DrawSegment({p0.x, 0.36f, p0.z}, {p1.x, 0.36f, p1.z}, 0.065f, 0.065f, {118, 68, 40, 255});
            DrawSegment({p0.x, 0.96f, p0.z}, {p1.x, 0.96f, p1.z}, 0.075f, 0.075f, {154, 42, 36, 255});
            DrawSegment({p0.x, 1.32f, p0.z}, {p1.x, 1.32f, p1.z}, 0.085f, 0.085f, {84, 44, 28, 255});
            // Vertical lattice balusters
            for (int b = 1; b <= 3; ++b) {
                float u = static_cast<float>(b) / 4.0f;
                Vector3 bp{p0.x + (p1.x - p0.x) * u, 0.04f, p0.z + (p1.z - p0.z) * u};
                DrawCyl(bp, 0.042f, 1.28f, {116, 66, 38, 255});
            }
        }
    }

    // 4. Hero Background Architecture — Grand Dojo Pavilion, Vermilion Torii, Sakura Grove & Stone Lanterns!
    Vector3 farCenter{-camDir.x * 13.5f, -0.18f, -camDir.z * 13.5f};
    float pavilionYaw = std::atan2(camDir.z, camDir.x);
    DrawDojoPavilion(farCenter, pavilionYaw, pbr);

    Vector3 sideAxis{-camDir.z, 0.0f, camDir.x};
    DrawToriiGate(Add3(Scale3(camDir, -9.2f), Scale3(sideAxis, -6.0f)), pavilionYaw - 0.42f, 0.90f, pbr);
    DrawStoneToroLantern(Add3(Scale3(camDir, -8.2f), Scale3(sideAxis,  4.2f)), 0.98f, pbr);
    DrawStoneToroLantern(Add3(Scale3(camDir, -8.2f), Scale3(sideAxis, -4.2f)), 0.98f, pbr);

    // Hero Framing Sakura Cherry Blossom Trees visible on both flanks of the Dojo!
    DrawSakuraOrPineTree(Add3(Scale3(camDir, -9.6f), Scale3(sideAxis,  5.8f)), 0.84f, true, time, 1.1f, pbr);
    DrawSakuraOrPineTree(Add3(Scale3(camDir, -11.6f), Scale3(sideAxis, -8.2f)), 0.88f, true, time, 2.7f, pbr);
    DrawSakuraOrPineTree(Add3(Scale3(camDir, -11.8f), Scale3(sideAxis,  8.6f)), 0.90f, false, time, 4.1f, pbr);

    // 5. Additional Sculpted 3D Sakura & Pine Trees around outer courtyard perimeter
    for (int i = 0; i < 6; ++i) {
        float ang = (static_cast<float>(i) / 6.0f) * 2.0f * PI + 0.48f;
        float dist = 11.4f + (i % 2) * 1.6f;
        Vector3 base{std::cos(ang) * dist, -0.18f, std::sin(ang) * dist};
        float treeDot = (base.x * camDir.x + base.z * camDir.z) / dist;
        if (treeDot > 0.30f || treeDot < -0.58f) continue;
        DrawSakuraOrPineTree(base, 0.86f + (i % 2) * 0.10f, (i % 2 == 0), time, static_cast<float>(i) * 1.9f + 5.0f, pbr);
    }

    // 6. Drifting 3D Pink Sakura Petals floating across the dojo courtyard!
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.25f));
    for (int p = 0; p < 30; ++p) {
        float fp = static_cast<float>(p);
        float px = std::fmod(fp * 1.9f + time * (0.85f + (p % 3) * 0.25f), 14.0f) - 7.0f;
        float py = 3.8f - std::fmod(fp * 0.67f + time * (0.42f + (p % 2) * 0.16f), 3.6f);
        float pz = -5.5f + std::fmod(fp * 2.3f, 9.0f) + std::sin(time * 2.1f + fp) * 0.35f;
        DrawSphereMesh({px, py, pz}, 0.036f, (p % 2 == 0) ? Color{255, 198, 222, 255} : Color{255, 226, 238, 255});
    }
}

// =============================================================================
// STAGE 2 — ATAP KASTIL (MOONLIT GOTHIC CASTLE ROOFTOP CITADEL)
// =============================================================================

void DuelArenaRenderer::DrawAtapKastil(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const {
    // 1. Lower Castle Battlement Courtyard Below + Chiseled Granite Flagstone Fighting Deck!
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.88f));
    DrawCyl({0.0f, -1.80f, 0.0f}, 24.0f, 1.40f, {36, 42, 64, 255});
    DrawCyl({0.0f, -0.32f, 0.0f}, ARENA_RADIUS + 0.62f, 0.32f, {64, 72, 96, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.76f));
    DrawCyl({0.0f, -0.02f, 0.0f}, ARENA_RADIUS + 0.05f, 0.055f, {112, 124, 150, 255});

    // Center Brushed-Steel & Arcane Azure Castle Crest Compass
    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.28f, 0.88f));
    DrawCyl({0.0f, 0.034f, 0.0f}, 1.62f, 0.008f, {76, 98, 152, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(1.55f));
    DrawCyl({0.0f, 0.039f, 0.0f}, 1.42f, 0.005f, {92, 198, 255, 255});
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.72f));
    DrawCyl({0.0f, 0.042f, 0.0f}, 1.28f, 0.006f, {132, 144, 172, 255});

    // 2. Camera-Aware Crenellated Stone Parapet Battlements & Blazing Iron Fire Braziers!
    constexpr int sides = 8;
    for (int i = 0; i < sides; ++i) {
        float a0 = (static_cast<float>(i) / sides) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / sides) * 2.0f * PI;
        Vector3 p0{std::cos(a0) * ARENA_RADIUS, 0.0f, std::sin(a0) * ARENA_RADIUS};
        Vector3 p1{std::cos(a1) * ARENA_RADIUS, 0.0f, std::sin(a1) * ARENA_RADIUS};
        Vector3 midWall{(p0.x + p1.x) * 0.5f, 0.0f, (p0.z + p1.z) * 0.5f};

        float p0Dot = (p0.x * camDir.x + p0.z * camDir.z) / ARENA_RADIUS;
        float segDot = (midWall.x * camDir.x + midWall.z * camDir.z) / ARENA_RADIUS;

        if (p0Dot < 0.48f) {
            pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.82f));
            DrawCyl({p0.x, 0.0f, p0.z}, 0.36f, 0.24f, {74, 82, 106, 255});
            DrawCyl({p0.x, 0.22f, p0.z}, 0.28f, 1.54f, {94, 104, 130, 255});
            DrawCyl({p0.x, 1.72f, p0.z}, 0.34f, 0.14f, {70, 78, 102, 255});
            // Wrought-iron Brazier Bowl + Blazing 3D Fire!
            pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.32f, 0.90f));
            DrawCyl({p0.x, 1.86f, p0.z}, 0.26f, 0.16f, {48, 52, 62, 255});
            DrawFlickeringFlame({p0.x, 2.00f, p0.z}, 1.05f, time, static_cast<float>(i) * 1.9f, pbr);
        } else {
            pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.84f));
            DrawCyl({p0.x, 0.0f, p0.z}, 0.24f, 0.22f, {84, 94, 118, 255});
        }

        if (segDot < 0.40f) {
            Vector3 segDir = Norm3(Sub3(p1, p0), {1, 0, 0});
            Vector3 segOut = Norm3(Cross3({0, 1, 0}, segDir), {0, 0, 1});
            float segLen = Len3(Sub3(p1, p0));
            // Low stone parapet wall + 3 crenellated stone merlons!
            pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.82f));
            DrawBox({midWall.x, 0.46f, midWall.z}, segDir, segOut, {0, 1, 0}, segLen * 0.94f, 0.32f, 0.88f, {86, 96, 122, 255});
            for (int m = -1; m <= 1; ++m) {
                Vector3 mp = Add3(midWall, Scale3(segDir, static_cast<float>(m) * (segLen * 0.28f)));
                DrawBox({mp.x, 1.12f, mp.z}, segDir, segOut, {0, 1, 0}, 0.56f, 0.34f, 0.48f, {98, 108, 136, 255});
            }
            // Iron security chain draped across the battlements
            pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.30f, 0.88f));
            DrawHangingRope({p0.x, 1.48f, p0.z}, {p1.x, 1.48f, p1.z}, 0.22f, 0.036f, {64, 70, 84, 255}, false, i);
        }
    }

    // 3. Hero Background Architecture — Towering Gothic Citadel Keep & Flanking Bell Turrets!
    Vector3 keepPos{-camDir.x * 16.4f, -0.6f, -camDir.z * 16.4f};
    float keepYaw = std::atan2(camDir.z, camDir.x);
    DrawCastleKeep(keepPos, keepYaw, time, pbr);

    // Additional outlying gothic watchtowers around the far flanks
    for (int i = 0; i < 6; ++i) {
        float ang = (static_cast<float>(i) / 6.0f) * 2.0f * PI + 0.52f;
        float dist = 12.2f + (i % 2) * 1.4f;
        Vector3 base{std::cos(ang) * dist, -0.8f, std::sin(ang) * dist};
        float dot = (base.x * camDir.x + base.z * camDir.z) / dist;
        if (dot > 0.30f || dot < -0.68f) continue;
        Color roofTint = (i % 2 == 0) ? Color{54, 78, 146, 255} : Color{138, 42, 68, 255};
        DrawGothicTower(base, 0.95f, 3.4f + (i % 3) * 0.65f, roofTint, time, static_cast<float>(i) + 3.0f, pbr);
    }

    // 4. Rising Golden Fire Embers drifting upward from the castle braziers!
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(2.4f));
    for (int e = 0; e < 28; ++e) {
        float fe = static_cast<float>(e);
        float ang = fe * 1.37f;
        float r = 4.6f + std::fmod(fe * 0.73f, 3.2f);
        float ex = std::cos(ang) * r + std::sin(time * 2.4f + fe) * 0.35f;
        float ey = 0.6f + std::fmod(fe * 0.53f + time * (0.75f + (e % 3) * 0.2f), 4.2f);
        float ez = std::sin(ang) * r;
        DrawSphereMesh({ex, ey, ez}, 0.032f, (e % 2 == 0) ? Color{255, 168, 56, 255} : Color{255, 224, 112, 255});
    }
}

// =============================================================================
// STAGE 3 — PANTAI SUNSET (TROPICAL GOLDEN-HOUR BEACH PIER)
// =============================================================================

void DuelArenaRenderer::DrawPantaiSunset(const DuelPBRRenderer& pbr, Vector3 camDir, float time) const {
    // 1. Expansive Animated Shimmering Sunset Ocean Plane (OceanWater PBR Shader!)
    pbr.SetMaterial(DuelPBRRenderer::PresetWater(8.7f));
    DrawCyl({0.0f, -0.52f, 0.0f}, 38.0f, 0.14f, {32, 134, 178, 255});

    // 2. Warm Tropical Golden-Sand Island Shoal + Volcanic Coastal Boulders
    pbr.SetMaterial(DuelPBRRenderer::PresetFabric(0.92f, 0.06f));
    DrawCyl({0.0f, -0.40f, 0.0f}, 9.1f, 0.16f, {232, 192, 128, 255});
    DrawCyl({0.0f, -0.26f, 0.0f}, 7.6f, 0.12f, {244, 208, 146, 255});

    // 3. Elevated Weathered Timber Pier Fighting Deck + Heavy Pilings!
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.54f));
    DrawCyl({0.0f, -0.20f, 0.0f}, ARENA_RADIUS + 0.44f, 0.22f, {136, 82, 44, 255});   // Timber pier substructure
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
    DrawCyl({0.0f, -0.01f, 0.0f}, ARENA_RADIUS + 0.04f, 0.045f, {218, 168, 108, 255}); // Sun-bleached cedar pier planks!

    // Coral-Sunset Sun Medallion inlaid at deck center
    pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.38f));
    DrawCyl({0.0f, 0.034f, 0.0f}, 1.54f, 0.008f, {218, 86, 56, 255});
    DrawCyl({0.0f, 0.039f, 0.0f}, 1.18f, 0.006f, {246, 198, 118, 255});

    // 4. Camera-Aware Bamboo-Lashed Pier Posts, Blazing Tiki Torches & Festive Pennant Ropes!
    constexpr int sides = 8;
    for (int i = 0; i < sides; ++i) {
        float a0 = (static_cast<float>(i) / sides) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / sides) * 2.0f * PI;
        Vector3 p0{std::cos(a0) * ARENA_RADIUS, 0.0f, std::sin(a0) * ARENA_RADIUS};
        Vector3 p1{std::cos(a1) * ARENA_RADIUS, 0.0f, std::sin(a1) * ARENA_RADIUS};
        Vector3 midWall{(p0.x + p1.x) * 0.5f, 0.0f, (p0.z + p1.z) * 0.5f};

        float p0Dot = (p0.x * camDir.x + p0.z * camDir.z) / ARENA_RADIUS;
        float segDot = (midWall.x * camDir.x + midWall.z * camDir.z) / ARENA_RADIUS;

        if (p0Dot < 0.48f) {
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.58f));
            DrawCyl({p0.x, -0.35f, p0.z}, 0.22f, 2.20f, {146, 94, 50, 255});
            // Woven rope lashing bands & carved tiki torch cup
            pbr.SetMaterial(DuelPBRRenderer::PresetFabric(0.86f, 0.08f));
            DrawCyl({p0.x, 1.38f, p0.z}, 0.245f, 0.14f, {204, 168, 114, 255});
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.52f));
            DrawCyl({p0.x, 1.80f, p0.z}, 0.25f, 0.22f, {108, 66, 36, 255});
            DrawFlickeringFlame({p0.x, 2.00f, p0.z}, 0.96f, time, static_cast<float>(i) * 2.3f, pbr);
        } else {
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.58f));
            DrawCyl({p0.x, -0.25f, p0.z}, 0.20f, 0.48f, {146, 94, 50, 255});
        }

        if (segDot < 0.40f) {
            pbr.SetMaterial(DuelPBRRenderer::PresetWood(0.56f));
            DrawSegment({p0.x, 0.46f, p0.z}, {p1.x, 0.46f, p1.z}, 0.065f, 0.065f, {186, 134, 78, 255});
            pbr.SetMaterial(DuelPBRRenderer::PresetFabric(0.84f, 0.12f));
            DrawHangingRope({p0.x, 1.12f, p0.z}, {p1.x, 1.12f, p1.z}, 0.18f, 0.048f, {212, 178, 124, 255}, false, i);
            DrawHangingRope({p0.x, 1.56f, p0.z}, {p1.x, 1.56f, p1.z}, 0.24f, 0.028f, {224, 194, 142, 255}, true, i);
        }
    }

    // 5. Hero Background Scenery — Beachside Tiki Cabana, Volcanic Rocks & Arched Palm Grove!
    Vector3 sideAxis{-camDir.z, 0.0f, camDir.x};
    float cabanaYaw = std::atan2(camDir.z, camDir.x) - 0.35f;
    DrawTikiCabana(Add3(Scale3(camDir, -11.6f), Scale3(sideAxis, -5.6f)), cabanaYaw, time, pbr);

    // Coastal weathered volcanic boulders on the sandbar
    pbr.SetMaterial(DuelPBRRenderer::PresetStone(0.86f));
    const Vector3 rockOffs[4] = {
        Add3(Scale3(camDir, -8.2f), Scale3(sideAxis,  5.6f)),
        Add3(Scale3(camDir, -9.2f), Scale3(sideAxis,  3.8f)),
        Add3(Scale3(camDir, -8.4f), Scale3(sideAxis, -3.2f)),
        Add3(Scale3(camDir, -9.8f), Scale3(sideAxis,  1.6f))
    };
    for (int r = 0; r < 4; ++r) {
        DrawEllipsoid({rockOffs[r].x, -0.10f, rockOffs[r].z}, {1, 0, 0}, {0, 0, 1}, {0, 1, 0},
                      0.95f + (r % 2) * 0.35f, 0.72f, 0.48f + (r % 3) * 0.14f, {92, 86, 82, 255});
    }

    // Hero Framing Curved Tropical Palm Trees (full arched frond crowns & coconuts visible in 16:9!)
    Vector3 leftPalmBase  = Add3(Scale3(camDir, -10.4f), Scale3(sideAxis,  5.2f));
    leftPalmBase.y = -0.26f;
    DrawCurvedPalmTree(leftPalmBase, Add3(Scale3(sideAxis, -0.75f), Scale3(camDir, 0.45f)), 3.15f, time, 1.3f, pbr);

    Vector3 rightPalmBase = Add3(Scale3(camDir, -11.2f), Scale3(sideAxis, -8.2f));
    rightPalmBase.y = -0.26f;
    DrawCurvedPalmTree(rightPalmBase, Add3(Scale3(sideAxis, 0.80f), Scale3(camDir, 0.35f)), 3.35f, time, 3.7f, pbr);

    // Additional Arched 3D Palm Trees along the outer tropical sandbar
    for (int i = 0; i < 6; ++i) {
        float ang = (static_cast<float>(i) / 6.0f) * 2.0f * PI + 0.45f;
        float dist = 10.4f + (i % 2) * 1.25f;
        Vector3 base{std::cos(ang) * dist, -0.26f, std::sin(ang) * dist};
        float dot = (base.x * camDir.x + base.z * camDir.z) / dist;
        if (dot > 0.30f || dot < -0.72f) continue;
        Vector3 leanDir{-std::cos(ang) * 0.65f + std::sin(ang) * 0.55f, 0.0f, -std::sin(ang) * 0.65f - std::cos(ang) * 0.55f};
        DrawCurvedPalmTree(base, leanDir, 3.05f + (i % 2) * 0.35f, time, static_cast<float>(i) * 2.1f + 5.0f, pbr);
    }

    // 6. Warm Golden Sunset Light Motes & Torch Sparks drifting on the sea breeze!
    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(2.0f));
    for (int m = 0; m < 24; ++m) {
        float fm = static_cast<float>(m);
        float mx = std::fmod(fm * 2.1f + time * 0.65f, 13.0f) - 6.5f;
        float my = 0.8f + std::fmod(fm * 0.55f + time * 0.35f, 3.0f);
        float mz = -5.0f + std::fmod(fm * 1.7f, 8.0f);
        DrawSphereMesh({mx, my, mz}, 0.028f, {255, 212, 118, 255});
    }
}

void DuelArenaRenderer::DrawArena(ArenaTheme arena, const DuelPBRRenderer& pbr,
                                  Vector3 camPos, Vector3 camTarget, float time) const {
    if (!ready_) return;
    pbr.SetTime(time);

    Vector3 camDir{camPos.x - camTarget.x, 0.0f, camPos.z - camTarget.z};
    float camLen = std::sqrt(camDir.x * camDir.x + camDir.z * camDir.z);
    if (camLen > 0.001f) {
        camDir.x /= camLen;
        camDir.z /= camLen;
    } else {
        camDir = {0.0f, 0.0f, 1.0f};
    }

    if (arena == ArenaTheme::AtapKastil) {
        DrawAtapKastil(pbr, camDir, time);
    } else if (arena == ArenaTheme::PantaiSunset) {
        DrawPantaiSunset(pbr, camDir, time);
    } else {
        DrawDojoTaman(pbr, camDir, time);
    }
}

} // namespace trp::duel
