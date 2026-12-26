#include "scenes/AdventureScene.hpp"

#include "core/Constants.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace trp {

namespace {

constexpr float kPi = 3.14159265358979323846f;

Color BrickColorByIdx(int idx) {
    static constexpr Color kPalette[6] = {
        {214, 134, 62, 255},  // Warm Wood / Tan Brick
        {158, 152, 144, 255}, // Temple Stone Brick
        {74, 178, 76, 255},   // Jungle Green Brick
        {218, 92, 54, 255},   // Terracotta Urn Brick
        {246, 198, 48, 255},  // LEGO Treasure Gold Brick
        {238, 104, 168, 255}  // Rara Explorer Pink Brick
    };
    return kPalette[((idx % 6) + 6) % 6];
}

Color DarkenColor(Color c, float factor) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.r) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.g) * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.b) * factor, 0.0f, 255.0f)),
        c.a
    };
}

Color LightenColor(Color c, float add) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.r) + add, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.g) + add, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(static_cast<float>(c.b) + add, 0.0f, 255.0f)),
        c.a
    };
}

Vector3 ToRayVec(adventure::Vec3 v) {
    return {v.x, v.y, v.z};
}

} // namespace

// ============================================================================
// 3D LEGO PRIMITIVE & PROP HELPERS
// ============================================================================
void AdventureScene::DrawBoxLit(Vector3 center, Vector3 size, Color col, float rotYDeg) const {
    DrawModelEx(unitCube_, center, {0.0f, 1.0f, 0.0f}, rotYDeg, size, col);
}

void AdventureScene::DrawCylLit(Vector3 baseCenter, float radius, float height, Color col) const {
    DrawModelEx(unitCyl_, baseCenter, {0.0f, 1.0f, 0.0f}, 0.0f, {radius * 2.0f, height, radius * 2.0f}, col);
}

void AdventureScene::DrawSphereLit(Vector3 center, float radius, Color col) const {
    DrawModelEx(unitSphere_, center, {0.0f, 1.0f, 0.0f}, 0.0f, {radius * 2.0f, radius * 2.0f, radius * 2.0f}, col);
}

void AdventureScene::DrawConeLit(Vector3 baseCenter, float radius, float height, Color col) const {
    DrawModelEx(unitCone_, baseCenter, {0.0f, 1.0f, 0.0f}, 0.0f, {radius * 2.0f, height, radius * 2.0f}, col);
}

void AdventureScene::DrawTorusLit(Vector3 center, float scale, Color col, float pitchDeg, float yawDeg) const {
    rlPushMatrix();
    rlTranslatef(center.x, center.y, center.z);
    if (std::fabs(yawDeg) > 0.01f) rlRotatef(yawDeg, 0.0f, 1.0f, 0.0f);
    if (std::fabs(pitchDeg) > 0.01f) rlRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
    DrawModelEx(unitTorus_, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {scale, scale, scale}, col);
    rlPopMatrix();
}

void AdventureScene::DrawSlimRing3D(Vector3 center, float radius, float tubeWidth, float height,
                                    Color col, int segments, float pitchDeg, float yawDeg) const {
    if (radius <= 0.02f || segments < 8) return;
    float segLen = (2.0f * kPi * radius / static_cast<float>(segments)) * 1.12f;
    rlPushMatrix();
    rlTranslatef(center.x, center.y, center.z);
    if (std::fabs(yawDeg) > 0.01f) rlRotatef(yawDeg, 0.0f, 1.0f, 0.0f);
    if (std::fabs(pitchDeg) > 0.01f) rlRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
    for (int i = 0; i < segments; ++i) {
        float ang = static_cast<float>(i) * (2.0f * kPi / static_cast<float>(segments));
        float cx = std::cos(ang) * radius;
        float cz = std::sin(ang) * radius;
        float deg = -ang * RAD2DEG;
        DrawModelEx(unitCube_, {cx, 0.0f, cz}, {0.0f, 1.0f, 0.0f}, deg, {tubeWidth, height, segLen}, col);
    }
    rlPopMatrix();
}

void AdventureScene::DrawHemiLit(Vector3 baseCenter, float radius, float heightScale, Color col) const {
    DrawModelEx(unitSphere_, baseCenter, {0.0f, 1.0f, 0.0f}, 0.0f,
                {radius * 2.0f, radius * 2.0f * heightScale, radius * 2.0f}, col);
}

void AdventureScene::DrawContactShadow(Vector3 pos, float rx, float rz, float alpha) const {
    pbr_.SetShadowPass(true);
    rlPushMatrix();
    rlTranslatef(pos.x, pos.y + 0.025f, pos.z);
    rlScalef(rx * 2.0f, 0.02f, rz * 2.0f);
    DrawModel(unitCyl_, {0.0f, 0.0f, 0.0f}, 1.0f, ColorAlpha(BLACK, alpha));
    rlPopMatrix();
    pbr_.SetShadowPass(false);
}

void AdventureScene::DrawBrick(Vector3 center, float sx, float sy, float sz, Color col,
                               int studsX, int studsZ, float rotYDeg) const {
    rlPushMatrix();
    rlTranslatef(center.x, center.y, center.z);
    if (std::fabs(rotYDeg) > 0.01f) rlRotatef(rotYDeg, 0.0f, 1.0f, 0.0f);

    // Subtle darker bottom lip seam gives authentic stacked LEGO brick crispness!
    if (sy >= 0.35f) {
        Color seamCol = DarkenColor(col, 0.72f);
        DrawModelEx(unitCube_, {0.0f, -sy * 0.45f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f,
                    {sx * 0.992f, sy * 0.11f, sz * 0.992f}, seamCol);
        DrawModelEx(unitCube_, {0.0f, sy * 0.05f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f,
                    {sx, sy * 0.90f, sz}, col);
    } else {
        DrawModelEx(unitCube_, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {sx, sy, sz}, col);
    }

    if (studsX > 0 && studsZ > 0) {
        float stepX = sx / static_cast<float>(studsX);
        float stepZ = sz / static_cast<float>(studsZ);
        float studR = std::min(stepX, stepZ) * 0.29f;
        float studH = std::min(0.14f, sy * 0.28f);
        Color studCol = LightenColor(col, 10.0f);
        for (int ix = 0; ix < studsX; ++ix) {
            for (int iz = 0; iz < studsZ; ++iz) {
                float ox = -sx * 0.5f + stepX * (static_cast<float>(ix) + 0.5f);
                float oz = -sz * 0.5f + stepZ * (static_cast<float>(iz) + 0.5f);
                DrawModelEx(unitCyl_, {ox, sy * 0.5f, oz}, {0.0f, 1.0f, 0.0f}, 0.0f,
                            {studR * 2.0f, studH, studR * 2.0f}, studCol);
            }
        }
    }
    rlPopMatrix();
}

void AdventureScene::DrawTorchBrazier3D(Vector3 basePos, float scale, Color innerCol, Color outerCol, float phase) const {
    float flick = std::sin(elapsedTime_ * 14.5f + phase) * 0.12f + std::cos(elapsedTime_ * 23.0f + phase * 1.7f) * 0.07f;
    float swayX = std::sin(elapsedTime_ * 9.0f + phase) * 0.05f * scale;

    // Iron / bronze stepped brazier bowl
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.36f, 0.78f));
    DrawCylLit(basePos, 0.22f * scale, 0.42f * scale, {62, 54, 48, 255});
    DrawCylLit({basePos.x, basePos.y + 0.36f * scale, basePos.z}, 0.42f * scale, 0.22f * scale, {78, 66, 56, 255});
    DrawTorusLit({basePos.x, basePos.y + 0.56f * scale, basePos.z}, 0.84f * scale, {196, 152, 56, 255}, 90.0f, 0.0f);

    // Glowing coal bed + 3-layer licking LEGO flame tongues!
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.6f));
    DrawSphereLit({basePos.x, basePos.y + 0.62f * scale, basePos.z}, (0.28f + flick * 0.12f) * scale, outerCol);
    DrawConeLit({basePos.x + swayX, basePos.y + 0.64f * scale, basePos.z},
                (0.28f + flick * 0.10f) * scale, (0.86f + flick * 0.45f) * scale, outerCol);
    DrawConeLit({basePos.x - swayX * 0.6f, basePos.y + 0.68f * scale, basePos.z},
                (0.18f + flick * 0.06f) * scale, (0.62f + flick * 0.30f) * scale, innerCol);
    // Floating flickering spark above flame
    float sparkY = std::fmod(elapsedTime_ * 1.3f + phase * 0.37f, 1.0f);
    DrawSphereLit({basePos.x + std::sin(elapsedTime_ * 6.0f + phase) * 0.18f * scale,
                   basePos.y + (1.25f + sparkY * 0.95f) * scale, basePos.z},
                  (1.0f - sparkY) * 0.085f * scale, innerCol);
}

void AdventureScene::DrawPalmTree3D(Vector3 basePos, float height, float leanDeg, float phase) const {
    float breeze = std::sin(elapsedTime_ * 1.9f + phase) * 3.8f;

    // Curved segmented LEGO brown palm trunk
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.62f));
    int segs = 6;
    Vector3 cur = basePos;
    float segH = height / static_cast<float>(segs);
    for (int i = 0; i < segs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(segs);
        float angRad = (leanDeg + breeze * t * 0.5f) * DEG2RAD;
        float r = 0.34f - t * 0.08f;
        rlPushMatrix();
        rlTranslatef(cur.x, cur.y, cur.z);
        rlRotatef(leanDeg * t * 0.8f, 0.0f, 0.0f, 1.0f);
        DrawCylLit({0.0f, 0.0f, 0.0f}, r, segH * 1.08f, (i % 2 == 0) ? Color{138, 86, 46, 255} : Color{118, 70, 36, 255});
        rlPopMatrix();
        cur.x += std::sin(angRad * 0.55f) * segH * 0.45f;
        cur.y += segH * 0.95f;
    }

    // Coconuts tucked under canopy
    pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.36f, 0.04f, 0.0f, 0.0f});
    for (int c = 0; c < 3; ++c) {
        float ca = static_cast<float>(c) * (2.0f * kPi / 3.0f) + phase;
        DrawSphereLit({cur.x + std::cos(ca) * 0.28f, cur.y - 0.14f, cur.z + std::sin(ca) * 0.28f},
                      0.18f, {92, 56, 28, 255});
    }

    // 6 Drooping layered emerald/lime LEGO palm fronds swaying in jungle breeze!
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetFoliage(0.45f));
    for (int f = 0; f < 6; ++f) {
        float yaw = static_cast<float>(f) * 60.0f + phase * 20.0f;
        float frondSway = std::sin(elapsedTime_ * 2.4f + phase + static_cast<float>(f)) * 4.5f;
        Color leafCol = (f % 2 == 0) ? Color{56, 184, 68, 255} : Color{86, 206, 78, 255};
        rlPushMatrix();
        rlTranslatef(cur.x, cur.y + 0.06f, cur.z);
        rlRotatef(yaw, 0.0f, 1.0f, 0.0f);
        // Inner arch brick
        rlRotatef(14.0f + frondSway * 0.5f, 0.0f, 0.0f, 1.0f);
        DrawBrick({0.78f, 0.0f, 0.0f}, 1.45f, 0.18f, 0.58f, leafCol, 3, 1);
        // Outer drooping tip brick
        rlTranslatef(1.42f, -0.02f, 0.0f);
        rlRotatef(-36.0f + frondSway, 0.0f, 0.0f, 1.0f);
        DrawBrick({0.58f, 0.0f, 0.0f}, 1.15f, 0.14f, 0.42f, LightenColor(leafCol, 16.0f), 2, 1);
        rlPopMatrix();
    }
}

void AdventureScene::DrawCrystalCluster3D(Vector3 basePos, Color col, float scale, float phase) const {
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.80f));
    DrawCylLit(basePos, 0.45f * scale, 0.18f * scale, {92, 86, 80, 255});

    float pulse = 1.9f + std::sin(elapsedTime_ * 3.5f + phase) * 0.35f;
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(pulse));
    const float tilts[3][2] = {{0.0f, 0.0f}, {22.0f, 110.0f}, {-24.0f, 240.0f}};
    const float heights[3] = {1.15f, 0.82f, 0.72f};
    const float rads[3] = {0.24f, 0.18f, 0.16f};
    for (int i = 0; i < 3; ++i) {
        rlPushMatrix();
        rlTranslatef(basePos.x, basePos.y + 0.12f * scale, basePos.z);
        rlRotatef(tilts[i][1] + phase * 30.0f, 0.0f, 1.0f, 0.0f);
        rlRotatef(tilts[i][0], 0.0f, 0.0f, 1.0f);
        DrawConeLit({0.0f, 0.0f, 0.0f}, rads[i] * scale, heights[i] * scale,
                    (i == 0) ? col : LightenColor(col, 24.0f));
        rlPopMatrix();
    }
}

// ============================================================================
// SKY BACKDROP & PER-STAGE CINEMATIC PBR LIGHTING RIG
// ============================================================================
void AdventureScene::DrawSkyBackdrop2D() const {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float swf = static_cast<float>(sw);
    float shf = static_cast<float>(sh);
    auto st = world_.GetStage();

    if (st == adventure::StageId::JungleTemple) {
        // Sunlit tropical sky gradient + warm golden glow + distant Mayan pyramid & jungle hills
        DrawRectangleGradientV(0, 0, sw, static_cast<int>(sh * 0.65f), {34, 144, 232, 255}, {148, 224, 255, 255});
        DrawRectangleGradientV(0, static_cast<int>(sh * 0.55f), sw, static_cast<int>(sh * 0.45f),
                               {148, 224, 255, 255}, {252, 236, 186, 255});
        // Radiant sun & soft diagonal golden sunbeams
        float sunX = swf * 0.80f;
        float sunY = shf * 0.17f;
        DrawCircleGradient(static_cast<int>(sunX), static_cast<int>(sunY), swf * 0.14f,
                           ColorAlpha({255, 244, 178, 255}, 0.55f), ColorAlpha({255, 238, 168, 255}, 0.0f));
        DrawCircle(static_cast<int>(sunX), static_cast<int>(sunY), swf * 0.036f, {255, 250, 212, 255});

        // Soft drifting clouds
        for (int c = 0; c < 4; ++c) {
            float cx = std::fmod(swf * (0.14f + c * 0.25f) + elapsedTime_ * (8.0f + c * 2.5f), swf + 220.0f) - 110.0f;
            float cy = shf * (0.12f + (c % 2) * 0.08f);
            Color cc = ColorAlpha(WHITE, 0.78f);
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy), swf * 0.032f, cc);
            DrawCircle(static_cast<int>(cx + swf * 0.028f), static_cast<int>(cy - shf * 0.01f), swf * 0.038f, cc);
            DrawCircle(static_cast<int>(cx + swf * 0.058f), static_cast<int>(cy + shf * 0.004f), swf * 0.028f, cc);
        }

        // Distant misty jungle mountains & Mayan stepped pyramid silhouette
        float parX = -camFocus_.x * 8.0f;
        Color hillFar = {78, 152, 134, 180};
        for (int h = -1; h < 6; ++h) {
            float hx = parX * 0.35f + static_cast<float>(h) * swf * 0.26f;
            DrawCircle(static_cast<int>(hx), static_cast<int>(shf * 0.44f), swf * 0.17f, hillFar);
        }
        // Distant stepped Mayan Temple Pyramid silhouette on horizon
        float px = swf * 0.56f + parX * 0.5f;
        float py = shf * 0.36f;
        Color pyrCol = {86, 128, 108, 200};
        DrawRectangle(static_cast<int>(px - swf * 0.09f), static_cast<int>(py), static_cast<int>(swf * 0.18f), static_cast<int>(shf * 0.08f), pyrCol);
        DrawRectangle(static_cast<int>(px - swf * 0.068f), static_cast<int>(py - shf * 0.045f), static_cast<int>(swf * 0.136f), static_cast<int>(shf * 0.05f), pyrCol);
        DrawRectangle(static_cast<int>(px - swf * 0.045f), static_cast<int>(py - shf * 0.085f), static_cast<int>(swf * 0.09f), static_cast<int>(shf * 0.045f), pyrCol);
        DrawRectangle(static_cast<int>(px - swf * 0.022f), static_cast<int>(py - shf * 0.115f), static_cast<int>(swf * 0.044f), static_cast<int>(shf * 0.035f), pyrCol);
    } else if (st == adventure::StageId::BoulderTrap) {
        // Torchlit subterranean sandstone cavern ceiling with warm amber depth haze
        DrawRectangleGradientV(0, 0, sw, sh, {24, 16, 22, 255}, {92, 54, 30, 255});
        for (int a = 0; a < 5; ++a) {
            float ax = swf * (0.10f + a * 0.20f);
            float pulse = 0.16f + std::sin(elapsedTime_ * 9.0f + static_cast<float>(a) * 1.3f) * 0.04f;
            DrawCircleGradient(static_cast<int>(ax), static_cast<int>(shf * 0.32f), swf * 0.14f,
                               ColorAlpha({255, 162, 62, 255}, pulse), ColorAlpha({255, 120, 32, 255}, 0.0f));
        }
    } else if (st == adventure::StageId::ChasmRuins) {
        // Epic Indiana Jones golden-magenta sunset canyon sky!
        DrawRectangleGradientV(0, 0, sw, static_cast<int>(sh * 0.50f), {42, 34, 86, 255}, {162, 68, 96, 255});
        DrawRectangleGradientV(0, static_cast<int>(sh * 0.48f), sw, static_cast<int>(sh * 0.52f),
                               {162, 68, 96, 255}, {248, 168, 86, 255});
        // Glowing setting sun on canyon horizon
        float sunX = swf * 0.50f - camFocus_.x * 5.0f;
        float sunY = shf * 0.30f;
        DrawCircleGradient(static_cast<int>(sunX), static_cast<int>(sunY), swf * 0.18f,
                           ColorAlpha({255, 212, 118, 255}, 0.55f), ColorAlpha({255, 132, 72, 255}, 0.0f));
        DrawCircle(static_cast<int>(sunX), static_cast<int>(sunY), swf * 0.048f, {255, 232, 162, 255});
        // Distant stepped sunset canyon mesas (clean tapered silhouettes, CCW triangles!)
        Color mesaCol = {96, 44, 70, 175};
        Color mesaLit = {152, 68, 86, 150};
        DrawTriangle({-swf * 0.02f, shf * 0.48f}, {swf * 0.24f, shf * 0.48f}, {swf * 0.09f, shf * 0.22f}, mesaCol);
        DrawTriangle({swf * 0.06f, shf * 0.48f}, {swf * 0.28f, shf * 0.48f}, {swf * 0.17f, shf * 0.28f}, mesaLit);
        DrawTriangle({swf * 0.72f, shf * 0.48f}, {swf * 1.02f, shf * 0.48f}, {swf * 0.88f, shf * 0.20f}, mesaCol);
        DrawTriangle({swf * 0.66f, shf * 0.48f}, {swf * 0.88f, shf * 0.48f}, {swf * 0.77f, shf * 0.29f}, mesaLit);
    } else if (st == adventure::StageId::TreasureVault) {
        // Opulent Royal Sapphire & Gold Vault Chamber!
        DrawRectangleGradientV(0, 0, sw, sh, {18, 28, 54, 255}, {92, 70, 34, 255});
        for (int g = 0; g < 6; ++g) {
            float gx = swf * (0.08f + g * 0.17f);
            float gy = shf * (0.16f + (g % 2) * 0.09f);
            float tw = 0.14f + std::sin(elapsedTime_ * 4.5f + static_cast<float>(g) * 1.9f) * 0.06f;
            DrawCircleGradient(static_cast<int>(gx), static_cast<int>(gy), swf * 0.10f,
                               ColorAlpha({255, 222, 92, 255}, tw), ColorAlpha({255, 200, 62, 255}, 0.0f));
        }
    } else {
        // Stage 5: Stormy Twilight Volcanic Boss Sanctuary!
        DrawRectangleGradientV(0, 0, sw, static_cast<int>(sh * 0.52f), {28, 16, 48, 255}, {112, 34, 68, 255});
        DrawRectangleGradientV(0, static_cast<int>(sh * 0.50f), sw, static_cast<int>(sh * 0.50f),
                               {112, 34, 68, 255}, {232, 102, 46, 255});
        // Glowing volcanic horizon aura behind the Golem Boss
        DrawCircleGradient(sw / 2, static_cast<int>(shf * 0.38f), swf * 0.32f,
                           ColorAlpha({255, 132, 48, 255}, 0.36f + std::sin(elapsedTime_ * 3.0f) * 0.06f),
                           ColorAlpha({255, 72, 32, 255}, 0.0f));
        // Distant jagged volcano peaks (CCW screen-space winding!)
        Color volc = {46, 20, 42, 215};
        DrawTriangle({swf * 0.02f, shf * 0.45f}, {swf * 0.34f, shf * 0.45f}, {swf * 0.18f, shf * 0.18f}, volc);
        DrawTriangle({swf * 0.66f, shf * 0.45f}, {swf * 0.98f, shf * 0.45f}, {swf * 0.82f, shf * 0.16f}, volc);
    }
}

duel::StageLightingRig AdventureScene::BuildStageLightingRig() const {
    duel::StageLightingRig rig = duel::DuelPBRRenderer::GetNeutralStudioRig();
    auto st = world_.GetStage();
    if (st == adventure::StageId::JungleTemple) {
        rig.keyDir = {0.46f, 0.82f, 0.34f};
        rig.keyColor = {2.72f, 2.48f, 2.02f};
        rig.rimDir = {-0.55f, 0.45f, -0.68f};
        rig.rimColor = {0.82f, 1.38f, 1.88f};
        rig.skyColor = {0.56f, 0.82f, 1.06f};
        rig.groundColor = {0.34f, 0.44f, 0.24f};
    } else if (st == adventure::StageId::BoulderTrap) {
        float flick = 1.0f + std::sin(elapsedTime_ * 12.0f) * 0.05f;
        rig.keyDir = {0.32f, 0.78f, 0.54f};
        rig.keyColor = {2.60f * flick, 1.98f * flick, 1.38f * flick};
        rig.rimDir = {-0.62f, 0.36f, -0.70f};
        rig.rimColor = {0.72f, 0.92f, 1.48f};
        rig.skyColor = {0.46f, 0.34f, 0.28f};
        rig.groundColor = {0.42f, 0.30f, 0.18f};
    } else if (st == adventure::StageId::ChasmRuins) {
        rig.keyDir = {-0.38f, 0.68f, 0.62f};
        rig.keyColor = {2.74f, 1.92f, 1.32f};
        rig.rimDir = {0.58f, 0.42f, -0.70f};
        rig.rimColor = {0.78f, 1.52f, 1.96f};
        rig.skyColor = {0.68f, 0.46f, 0.58f};
        rig.groundColor = {0.42f, 0.28f, 0.24f};
    } else if (st == adventure::StageId::TreasureVault) {
        rig.keyDir = {0.36f, 0.86f, 0.36f};
        rig.keyColor = {2.70f, 2.42f, 1.76f};
        rig.rimDir = {-0.54f, 0.48f, -0.68f};
        rig.rimColor = {0.74f, 1.32f, 1.98f};
        rig.skyColor = {0.38f, 0.52f, 0.84f};
        rig.groundColor = {0.50f, 0.40f, 0.18f};
    } else {
        // BossAltar: Dramatic fiery lava sanctuary!
        float pulse = 1.0f + std::sin(elapsedTime_ * 6.0f) * 0.06f;
        rig.keyDir = {0.35f, 0.78f, 0.52f};
        rig.keyColor = {2.68f * pulse, 2.08f * pulse, 1.52f * pulse};
        rig.rimDir = {-0.52f, 0.38f, -0.76f};
        rig.rimColor = {1.38f, 0.92f, 1.88f};
        rig.skyColor = {0.56f, 0.32f, 0.56f};
        rig.groundColor = {0.62f, 0.24f, 0.12f};
    }
    return rig;
}

// ============================================================================
// EXPRESSIVE ARTICULATED LEGO MINIFIGURES (TUPI = TUPAI, RARA = KELINCI!)
// ============================================================================
void AdventureScene::DrawMinifig(const adventure::LegoPlayer& pl, const adventure::PlayerAnimState& anim) const {
    if (pl.respawnTimer > 0.0f) return;
    if (pl.invulnTimer > 0.0f && static_cast<int>(elapsedTime_ * 18.0f) % 2 == 0) return;

    bool isTupi = (pl.id == 0);
    bool isBuilding = (pl.buildingProjectId >= 0);
    bool isAttacking = (pl.attackTimer > 0.0f);
    bool inAir = !pl.onGround;

    float runAmt = anim.smoothSpeed;
    float strideSin = std::sin(pl.walkPhase);
    float legAngleDeg = inAir ? 32.0f : (strideSin * 44.0f * runAmt);
    float runBob = inAir ? 0.0f : (std::fabs(std::cos(pl.walkPhase)) * 0.09f * runAmt);
    float idleBreath = std::sin(elapsedTime_ * 3.2f + static_cast<float>(pl.id) * 1.4f) * 0.025f;
    float buildBounce = isBuilding ? std::fabs(std::sin(elapsedTime_ * 15.0f)) * 0.12f : 0.0f;

    // Articulated arm pitch angles around shoulder pivot!
    float lArmDeg = -legAngleDeg * 0.85f;
    float rArmDeg = legAngleDeg * 0.85f;
    float torsoTwistDeg = -strideSin * 9.0f * runAmt;

    if (isBuilding) {
        lArmDeg = -72.0f + std::sin(elapsedTime_ * 18.0f) * 38.0f;
        rArmDeg = -72.0f - std::sin(elapsedTime_ * 18.0f) * 38.0f;
        torsoTwistDeg = std::sin(elapsedTime_ * 18.0f) * 14.0f;
    } else if (isAttacking) {
        float atkProg = 1.0f - std::clamp(pl.attackTimer / 0.24f, 0.0f, 1.0f);
        float punchCurve = std::sin(atkProg * kPi);
        rArmDeg = -18.0f - punchCurve * 108.0f;
        lArmDeg = 22.0f * punchCurve;
        torsoTwistDeg = -28.0f * punchCurve;
    } else if (isTupi && pl.whipTimer > 0.0f) {
        rArmDeg = -112.0f;
        lArmDeg = 28.0f;
        torsoTwistDeg = -32.0f;
    } else if (inAir) {
        lArmDeg = -55.0f;
        rArmDeg = -55.0f;
    }

    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.20f, 0.06f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    // Soft dynamic contact shadow shrinking naturally when jumping!
    float shadowScale = std::clamp(1.0f - pl.pos.y * 0.12f, 0.45f, 1.0f);
    DrawContactShadow({pl.pos.x, std::max(0.0f, pl.pos.y > 0.05f ? 0.0f : pl.pos.y), pl.pos.z},
                      0.56f * shadowScale, 0.48f * shadowScale, 0.38f * shadowScale);

    // Colored player base ring for instant readability in hectic co-op!
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.35f));
    DrawSlimRing3D({pl.pos.x, pl.pos.y + 0.04f, pl.pos.z}, 0.56f, 0.07f, 0.05f,
                   isTupi ? Color{255, 168, 62, 220} : Color{255, 118, 192, 220}, 24);
    pbr_.SetMaterial(legoPlastic);

    float sy = anim.squashY;
    float sxz = 1.0f / std::sqrt(std::max(0.6f, sy));

    rlPushMatrix();
    rlTranslatef(pl.pos.x, pl.pos.y + runBob + buildBounce, pl.pos.z);
    rlRotatef(anim.smoothYawDeg, 0.0f, 1.0f, 0.0f);
    rlScalef(sxz, sy, sxz);

    Color furCol   = isTupi ? Color{242, 134, 42, 255}  : Color{248, 136, 186, 255};
    Color creamCol = isTupi ? Color{254, 240, 214, 255} : Color{255, 244, 250, 255};
    Color torsoCol = isTupi ? Color{118, 72, 42, 255}   : Color{234, 92, 148, 255};
    Color shirtCol = isTupi ? Color{238, 220, 186, 255} : Color{252, 244, 248, 255};
    Color legCol   = isTupi ? Color{88, 64, 46, 255}    : Color{64, 84, 132, 255};
    Color bootCol  = isTupi ? Color{56, 38, 24, 255}    : Color{232, 226, 236, 255};

    // === HINGED LEGO LEGS (Pivoting cleanly from hip y=0.50!) ===
    auto drawLeg = [&](float hipX, float swingDeg) {
        rlPushMatrix();
        rlTranslatef(hipX, 0.50f, 0.0f);
        rlRotatef(swingDeg, 1.0f, 0.0f, 0.0f);
        // Upper leg + knee block
        DrawBoxLit({0.0f, -0.22f, 0.0f}, {0.26f, 0.42f, 0.30f}, legCol);
        // Explorer boot / foot toe sticking slightly forward
        DrawBoxLit({0.0f, -0.44f, 0.05f}, {0.27f, 0.14f, 0.38f}, bootCol);
        rlPopMatrix();
    };
    drawLeg(-0.18f, legAngleDeg);
    drawLeg( 0.18f, -legAngleDeg);

    // Classic LEGO Hip Joint & Explorer Utility Belt with Silver Buckle
    DrawBoxLit({0.0f, 0.52f, 0.0f}, {0.62f, 0.14f, 0.34f}, {62, 42, 26, 255});
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
    DrawBoxLit({0.0f, 0.52f, 0.18f}, {0.16f, 0.12f, 0.04f}, {238, 206, 86, 255});
    pbr_.SetMaterial(legoPlastic);

    // === UPPER BODY (Torso Lean + Twist + Breathing!) ===
    rlPushMatrix();
    rlTranslatef(0.0f, 0.58f + idleBreath, 0.0f);
    rlRotatef(anim.runLeanDeg + (isBuilding ? 12.0f : 0.0f), 1.0f, 0.0f, 0.0f);
    rlRotatef(torsoTwistDeg, 0.0f, 1.0f, 0.0f);

    // Classic Tapered LEGO Minifigure Torso Block (two-tier taper for genuine minifig silhouette!)
    DrawBoxLit({0.0f, 0.18f, 0.0f}, {0.64f, 0.34f, 0.36f}, torsoCol);
    DrawBoxLit({0.0f, 0.46f, 0.0f}, {0.56f, 0.28f, 0.34f}, torsoCol);
    // Shirt V-neck / front printed placket & buttons
    DrawBoxLit({0.0f, 0.32f, 0.185f}, {0.26f, 0.50f, 0.04f}, shirtCol);
    DrawBoxLit({-0.18f, 0.34f, 0.19f}, {0.12f, 0.44f, 0.04f}, DarkenColor(torsoCol, 0.85f));
    DrawBoxLit({ 0.18f, 0.34f, 0.19f}, {0.12f, 0.44f, 0.04f}, DarkenColor(torsoCol, 0.85f));

    if (isTupi) {
        // Tupi Indy: Diagonal leather satchel strap + hip pouch + ANIMATED CURLY SQUIRREL TAIL!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetLeather(0.36f));
        rlPushMatrix();
        rlTranslatef(0.0f, 0.32f, 0.195f);
        rlRotatef(28.0f, 0.0f, 0.0f, 1.0f);
        DrawBoxLit({0.0f, 0.0f, 0.0f}, {0.10f, 0.64f, 0.04f}, {66, 40, 22, 255});
        rlPopMatrix();
        DrawBrick({-0.34f, 0.04f, -0.04f}, 0.16f, 0.28f, 0.28f, {92, 56, 30, 255}, 1, 1); // Indy satchel bag

        // Upright bushy curled LEGO Squirrel (Tupai) Tail wagging smoothly!
        pbr_.SetMaterial(legoPlastic);
        float tailWag = std::sin(anim.tailWagPhase) * (8.0f + runAmt * 14.0f);
        rlPushMatrix();
        rlTranslatef(0.0f, 0.08f, -0.22f);
        rlRotatef(tailWag, 0.0f, 1.0f, 0.0f);
        rlRotatef(-10.0f - runAmt * 12.0f, 1.0f, 0.0f, 0.0f);
        DrawBrick({0.0f, 0.06f, -0.14f}, 0.28f, 0.28f, 0.34f, furCol, 1, 1);
        DrawBrick({0.0f, 0.34f, -0.26f}, 0.34f, 0.38f, 0.34f, furCol, 1, 1);
        DrawBrick({0.0f, 0.68f, -0.20f}, 0.38f, 0.34f, 0.40f, furCol, 2, 1);
        // Fluffy cream inner swirl stripes
        DrawBoxLit({0.0f, 0.42f, -0.11f}, {0.22f, 0.44f, 0.14f}, creamCol);
        DrawBoxLit({0.0f, 0.82f, -0.06f}, {0.26f, 0.18f, 0.22f}, creamCol);
        rlPopMatrix();
    } else {
        // Rara Explorer: Mint adventurer scarf + detailed studded LEGO Backpack with bedroll & canteen!
        DrawBoxLit({0.0f, 0.57f, 0.02f}, {0.60f, 0.13f, 0.40f}, {78, 222, 178, 255});
        DrawBoxLit({0.14f, 0.44f, 0.21f}, {0.16f, 0.22f, 0.06f}, {62, 196, 156, 255}); // Scarf knot tail
        // Studded Explorer Backpack
        DrawBrick({0.0f, 0.30f, -0.28f}, 0.48f, 0.46f, 0.24f, {196, 148, 86, 255}, 2, 1);
        DrawBoxLit({0.0f, 0.38f, -0.41f}, {0.36f, 0.18f, 0.06f}, {162, 114, 58, 255}); // Flap
        // Rolled green explorer bedroll strapped on top of backpack
        rlPushMatrix();
        rlTranslatef(0.0f, 0.56f, -0.28f);
        rlRotatef(90.0f, 0.0f, 0.0f, 1.0f);
        DrawCylLit({0.0f, -0.26f, 0.0f}, 0.11f, 0.52f, {74, 178, 122, 255});
        rlPopMatrix();
        // Cute fluffy pink LEGO bunny pom-pom tail below backpack!
        DrawSphereLit({0.0f, 0.04f, -0.28f}, 0.14f, creamCol);
    }

    // === HINGED LEGO ARMS + C-GRIP HANDS + TOOLS ===
    auto drawArm = [&](float shX, float armPitchDeg, bool isRight) {
        rlPushMatrix();
        rlTranslatef(shX, 0.52f, 0.0f);
        rlRotatef(armPitchDeg, 1.0f, 0.0f, 0.0f);
        // Rounded LEGO shoulder cap + angled arm sleeve
        DrawSphereLit({0.0f, 0.0f, 0.0f}, 0.12f, torsoCol);
        DrawBoxLit({0.0f, -0.22f, 0.04f}, {0.20f, 0.44f, 0.22f}, torsoCol);
        // Wrist cuff + Iconic Curved LEGO C-Grip Hand!
        DrawCylLit({0.0f, -0.47f, 0.06f}, 0.08f, 0.07f, creamCol);
        DrawTorusLit({0.0f, -0.52f, 0.12f}, 0.24f, furCol, 0.0f, 90.0f);

        if (isRight) {
            if (isTupi) {
                // Coiled braided Indy Leather Whip held in hand
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetLeather(0.32f));
                DrawCylLit({0.0f, -0.56f, 0.14f}, 0.055f, 0.24f, {92, 52, 24, 255});
                DrawTorusLit({0.0f, -0.52f, 0.28f}, 0.28f, {118, 68, 32, 255}, 90.0f, 0.0f);
                pbr_.SetMaterial(legoPlastic);
            } else if (isAttacking) {
                // Rara's Y-Shaped LEGO Explorer Slingshot during attack!
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.45f));
                DrawBoxLit({0.0f, -0.50f, 0.24f}, {0.08f, 0.26f, 0.08f}, {148, 92, 46, 255});
                DrawBoxLit({-0.09f, -0.34f, 0.26f}, {0.06f, 0.20f, 0.06f}, {148, 92, 46, 255});
                DrawBoxLit({ 0.09f, -0.34f, 0.26f}, {0.06f, 0.20f, 0.06f}, {148, 92, 46, 255});
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.0f));
                DrawSphereLit({0.0f, -0.34f, 0.30f}, 0.09f, Palette::RARA_PRIMARY);
                pbr_.SetMaterial(legoPlastic);
            } else {
                // Gleaming Chrome Dual-Jaw LEGO Wrench (spins slightly while building!)
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
                rlPushMatrix();
                rlTranslatef(0.0f, -0.52f, 0.18f);
                if (isBuilding) rlRotatef(elapsedTime_ * 420.0f, 0.0f, 0.0f, 1.0f);
                DrawBoxLit({0.0f, 0.0f, 0.22f}, {0.09f, 0.09f, 0.50f}, {204, 216, 232, 255});
                DrawBoxLit({-0.08f, 0.0f, 0.48f}, {0.08f, 0.09f, 0.16f}, {204, 216, 232, 255});
                DrawBoxLit({ 0.08f, 0.0f, 0.48f}, {0.08f, 0.09f, 0.16f}, {204, 216, 232, 255});
                rlPopMatrix();
                pbr_.SetMaterial(legoPlastic);
            }
        }
        rlPopMatrix();
    };
    drawArm(-0.42f, lArmDeg, false);
    drawArm( 0.42f, rArmDeg, true);

    // === ICONIC CYLINDRICAL LEGO MINIFIGURE HEAD + EXPRESSIVE PRINTED FACE ===
    rlPushMatrix();
    rlTranslatef(0.0f, 0.62f, 0.0f);
    // Subtle cheerful head bob/tilt
    rlRotatef(std::sin(elapsedTime_ * 2.4f + static_cast<float>(pl.id)) * 4.0f, 0.0f, 0.0f, 1.0f);

    DrawCylLit({0.0f, 0.0f, 0.0f}, 0.16f, 0.10f, furCol); // Neck post
    DrawCylLit({0.0f, 0.06f, 0.0f}, 0.32f, 0.50f, furCol); // Main glossy LEGO cylinder head
    DrawCylLit({0.0f, 0.56f, 0.0f}, 0.15f, 0.12f, furCol); // Top LEGO stud!

    // Warm cream muzzle & rosy printed LEGO cheeks
    DrawSphereLit({0.0f, 0.20f, 0.27f}, 0.13f, creamCol);
    DrawSphereLit({0.0f, 0.23f, 0.36f}, 0.045f, isTupi ? Color{64, 36, 22, 255} : Color{236, 98, 146, 255}); // Cute nose!
    DrawSphereLit({-0.20f, 0.24f, 0.24f}, 0.055f, {255, 166, 178, 255}); // Rosy cheek L
    DrawSphereLit({ 0.20f, 0.24f, 0.24f}, 0.055f, {255, 166, 178, 255}); // Rosy cheek R

    // Expressive LEGO Eyes (with periodic blink!)
    bool blinking = (anim.blinkDuration > 0.0f);
    if (blinking) {
        DrawBoxLit({-0.12f, 0.35f, 0.30f}, {0.11f, 0.025f, 0.04f}, {22, 26, 36, 255});
        DrawBoxLit({ 0.12f, 0.35f, 0.30f}, {0.11f, 0.025f, 0.04f}, {22, 26, 36, 255});
    } else {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEye());
        DrawSphereLit({-0.12f, 0.35f, 0.29f}, 0.068f, {20, 24, 34, 255});
        DrawSphereLit({ 0.12f, 0.35f, 0.29f}, 0.068f, {20, 24, 34, 255});
        DrawSphereLit({-0.10f, 0.37f, 0.34f}, 0.024f, WHITE);
        DrawSphereLit({ 0.14f, 0.37f, 0.34f}, 0.024f, WHITE);
        pbr_.SetMaterial(legoPlastic);
    }
    // Determined adventurer eyebrows when attacking or building!
    float browTilt = (isAttacking || isBuilding) ? 16.0f : 4.0f;
    rlPushMatrix();
    rlTranslatef(-0.12f, 0.44f, 0.30f);
    rlRotatef(-browTilt, 0.0f, 0.0f, 1.0f);
    DrawBoxLit({0.0f, 0.0f, 0.0f}, {0.12f, 0.03f, 0.04f}, {54, 34, 20, 255});
    rlPopMatrix();
    rlPushMatrix();
    rlTranslatef(0.12f, 0.44f, 0.30f);
    rlRotatef(browTilt, 0.0f, 0.0f, 1.0f);
    DrawBoxLit({0.0f, 0.0f, 0.0f}, {0.12f, 0.03f, 0.04f}, {54, 34, 20, 255});
    rlPopMatrix();

    // Character-specific Ears & Adventurer Headgear!
    if (isTupi) {
        // Cute rounded LEGO Squirrel (Tupai) ears peeking neatly below the Indy Fedora!
        DrawSphereLit({-0.30f, 0.50f, 0.02f}, 0.135f, furCol);
        DrawSphereLit({ 0.30f, 0.50f, 0.02f}, 0.135f, furCol);
        DrawSphereLit({-0.30f, 0.50f, 0.08f}, 0.075f, {254, 214, 186, 255});
        DrawSphereLit({ 0.30f, 0.50f, 0.08f}, 0.075f, {254, 214, 186, 255});

        // Sculpted Jaunty Indy Fedora Hat with pinched crown & dark ribbon!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetLeather(0.46f));
        rlPushMatrix();
        rlTranslatef(0.0f, 0.55f, 0.0f);
        rlRotatef(-6.0f, 1.0f, 0.0f, 0.0f);
        DrawCylLit({0.0f, 0.0f, 0.0f}, 0.52f, 0.065f, {114, 72, 38, 255});   // Wide brim
        DrawCylLit({0.0f, 0.06f, 0.0f}, 0.33f, 0.25f, {136, 88, 48, 255});   // Crown
        DrawCylLit({0.0f, 0.07f, 0.0f}, 0.34f, 0.075f, {52, 32, 18, 255});   // Dark ribbon band
        DrawBoxLit({0.0f, 0.30f, 0.0f}, {0.22f, 0.06f, 0.38f}, {112, 70, 36, 255}); // Pinched fedora crease
        rlPopMatrix();
        pbr_.SetMaterial(legoPlastic);
    } else {
        // Rara Explorer: Sculpted Safari Pith Helmet + Pink Band + Mint Bow + TALL BOBBING BUNNY EARS!
        DrawCylLit({0.0f, 0.54f, 0.0f}, 0.50f, 0.065f, {228, 196, 142, 255});
        DrawHemiLit({0.0f, 0.59f, 0.0f}, 0.32f, 0.72f, {244, 216, 166, 255});
        DrawCylLit({0.0f, 0.59f, 0.0f}, 0.33f, 0.07f, Palette::RARA_PRIMARY);

        // Mint Explorer Bow on hat brim
        DrawBoxLit({0.26f, 0.67f, 0.16f}, {0.16f, 0.11f, 0.09f}, {78, 226, 182, 255}, -20.0f);
        DrawSphereLit({0.26f, 0.67f, 0.20f}, 0.055f, {248, 252, 255, 255});

        // Articulated Tall LEGO Bunny Ears swaying with motion!
        float earBob = std::sin(anim.tailWagPhase * 1.1f) * (6.0f + runAmt * 14.0f) + (inAir ? -16.0f : 0.0f);
        auto drawBunnyEar = [&](float ex, float tiltZ) {
            rlPushMatrix();
            rlTranslatef(ex, 0.74f, -0.02f);
            rlRotatef(tiltZ, 0.0f, 0.0f, 1.0f);
            rlRotatef(earBob, 1.0f, 0.0f, 0.0f);
            DrawBoxLit({0.0f, 0.22f, 0.0f}, {0.14f, 0.44f, 0.12f}, furCol);
            DrawBoxLit({0.0f, 0.20f, 0.05f}, {0.07f, 0.32f, 0.04f}, {255, 212, 228, 255}); // Inner pink ear
            DrawSphereLit({0.0f, 0.44f, 0.0f}, 0.07f, furCol);
            rlPopMatrix();
        };
        drawBunnyEar(-0.15f,  9.0f);
        drawBunnyEar( 0.15f, -9.0f);
    }

    rlPopMatrix(); // end head
    rlPopMatrix(); // end upper body
    rlPopMatrix(); // end minifig

    // Dynamic 3D Braided Indy Whip Lash + Glowing Kinetic Ribbon + Star Tip Flash!
    if (isTupi && pl.whipTimer > 0.0f) {
        Vector3 start{pl.pos.x + pl.facingX * 0.35f, pl.pos.y + 1.05f, pl.pos.z + pl.facingZ * 0.35f};
        Vector3 end = ToRayVec(pl.whipTip);
        end.y += 0.65f;
        float whipWave = pl.whipTimer * 18.0f;

        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetLeather(0.30f));
        for (int s = 0; s <= 14; ++s) {
            float t = static_cast<float>(s) / 14.0f;
            float arch = std::sin(t * kPi) * 0.62f + std::sin(t * 2.0f * kPi + whipWave) * 0.14f * (1.0f - t);
            Vector3 p{
                start.x + (end.x - start.x) * t,
                start.y + (end.y - start.y) * t + arch,
                start.z + (end.z - start.z) * t
            };
            float rad = 0.085f * (1.0f - t * 0.45f);
            DrawSphereLit(p, rad, (s % 2 == 0) ? Color{118, 68, 32, 255} : Color{86, 48, 22, 255});
        }
        // Bright golden-white kinetic star flash at the whip crack tip!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.8f));
        float tipPulse = 0.28f * (pl.whipTimer / 0.35f);
        DrawSphereLit(end, tipPulse, {255, 246, 178, 255});
        DrawTorusLit(end, tipPulse * 2.6f, Palette::UI_GOLD, 90.0f, elapsedTime_ * 220.0f);
        pbr_.SetMaterial(legoPlastic);
    }
}

// ============================================================================
// RICH 5-STAGE 3D LEGO ENVIRONMENTS
// ============================================================================
void AdventureScene::DrawEnvironment3D() const {
    auto st = world_.GetStage();
    float minX = world_.GetWorldMinX();
    float maxX = world_.GetWorldMaxX();
    float cMin = world_.GetChasmMinX();
    float cMax = world_.GetChasmMaxX();

    Color floorA = {196, 172, 128, 255};
    Color floorB = {184, 160, 116, 255};
    Color curbCol = {144, 134, 118, 255};
    Color wallCol = {156, 138, 108, 255};
    Color trimCol = {228, 186, 68, 255};

    if (st == adventure::StageId::JungleTemple) {
        floorA  = {102, 186, 78, 255};
        floorB  = {88, 168, 68, 255};
        curbCol = {138, 136, 122, 255};
        wallCol = {136, 140, 124, 255};
        trimCol = {84, 156, 74, 255};
    } else if (st == adventure::StageId::BoulderTrap) {
        floorA  = {194, 152, 96, 255};
        floorB  = {176, 134, 82, 255};
        curbCol = {136, 98, 58, 255};
        wallCol = {148, 108, 66, 255};
        trimCol = {236, 188, 58, 255};
    } else if (st == adventure::StageId::ChasmRuins) {
        floorA  = {156, 148, 142, 255};
        floorB  = {138, 132, 128, 255};
        curbCol = {112, 106, 104, 255};
        wallCol = {124, 118, 126, 255};
        trimCol = {78, 198, 236, 255};
    } else if (st == adventure::StageId::TreasureVault) {
        floorA  = {212, 178, 104, 255};
        floorB  = {194, 158, 86, 255};
        curbCol = {54, 78, 138, 255};
        wallCol = {168, 132, 68, 255};
        trimCol = {252, 212, 58, 255};
    } else {
        // Stage 5: Boss Altar — Carved Obsidian & Sandstone Temple Sanctuary!
        floorA  = {166, 150, 126, 255};
        floorB  = {146, 130, 108, 255};
        curbCol = {78, 68, 72, 255};
        wallCol = {96, 82, 82, 255};
        trimCol = {246, 192, 52, 255};
    }

    duel::PBRMaterialParams legoBase{duel::PBRMaterialType::Standard, 0.30f, 0.04f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoBase);

    float zHalf = (st == adventure::StageId::BossAltar) ? 7.2f : 5.4f;
    int tileIdx = 0;

    // 1. Checkered Studded LEGO Baseplates + Chasm / River Treatment!
    for (float x = minX - 2.0f; x <= maxX + 2.0f; x += 2.0f, ++tileIdx) {
        bool inChasm = (x + 0.9f > cMin && x - 0.9f < cMax);
        if (inChasm) {
            if (st == adventure::StageId::JungleTemple) {
                // Multi-layered glossy studded LEGO jungle river + animated wave crests + pink-lotus lily pads!
                pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.12f, 0.14f, 0.0f, 0.0f});
                DrawBrick({x, -2.25f, 0.0f}, 2.0f, 0.50f, zHalf * 2.0f + 1.4f, {36, 158, 238, 255}, 2, 5);
                // Animated flowing turquoise water ripple strips & white foam
                float waveZ = std::fmod(elapsedTime_ * 1.8f + x * 1.3f, zHalf * 1.7f) - zHalf * 0.85f;
                DrawBoxLit({x, -1.94f, waveZ}, {1.25f, 0.07f, 0.65f}, {112, 214, 255, 255});
                DrawBoxLit({x + 0.3f, -1.92f, -waveZ * 0.75f}, {0.72f, 0.07f, 0.42f}, {232, 248, 255, 255});
                // Floating LEGO lily pad with pink lotus flower!
                if (tileIdx % 2 == 0) {
                    float bob = std::sin(elapsedTime_ * 2.8f + x) * 0.05f;
                    float lz = (tileIdx % 4 == 0) ? -3.1f : 3.2f;
                    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetFoliage(0.45f));
                    DrawCylLit({x, -1.96f + bob, lz}, 0.56f, 0.09f, {58, 178, 72, 255});
                    DrawSphereLit({x, -1.80f + bob, lz}, 0.16f, {252, 132, 182, 255});
                }
            } else {
                // Stage 3: Deep Sunset Canyon Chasm with misty glowing sunset haze & jagged rock cliffs below!
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.2f));
                DrawBoxLit({x, -4.4f, 0.0f}, {2.05f, 0.35f, zHalf * 2.4f}, {168, 78, 72, 255});
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.84f));
                if (tileIdx % 2 == 0) {
                    DrawBrick({x, -3.5f, -3.8f}, 1.6f, 1.8f, 1.6f, {92, 68, 74, 255}, 2, 2);
                    DrawBrick({x, -3.7f,  4.1f}, 1.4f, 1.4f, 1.4f, {84, 62, 68, 255}, 2, 2);
                }
            }
            pbr_.SetMaterial(legoBase);
            continue;
        }

        // Solid ground baseplate tile (split front/back for subtle checker mosaic!)
        Color cBack = (tileIdx % 2 == 0) ? floorA : floorB;
        Color cFront = (tileIdx % 2 == 0) ? floorB : floorA;
        DrawBrick({x, -0.45f, -zHalf * 0.5f}, 2.0f, 0.90f, zHalf, cBack, 2, 3);
        DrawBrick({x, -0.45f,  zHalf * 0.5f}, 2.0f, 0.90f, zHalf, cFront, 2, 3);

        // Decorative front/back stone curb trim & central temple runner!
        DrawBrick({x, 0.04f, -zHalf + 0.32f}, 2.0f, 0.16f, 0.64f, curbCol, 2, 1);
        DrawBrick({x, 0.04f,  zHalf - 0.32f}, 2.0f, 0.16f, 0.64f, curbCol, 2, 1);

        if (st == adventure::StageId::BoulderTrap || st == adventure::StageId::TreasureVault) {
            // Ornate center temple mosaic path tiles!
            Color runner = (st == adventure::StageId::TreasureVault) ? Color{236, 196, 72, 255} : Color{162, 118, 68, 255};
            DrawBoxLit({x, 0.025f, 0.0f}, {1.88f, 0.05f, 2.2f}, (tileIdx % 2 == 0) ? runner : DarkenColor(runner, 0.90f));
        }

        // Chasm / River cliff edge retaining masonry!
        if (cMin < 500.0f && (std::fabs((x + 1.0f) - cMin) < 1.2f || std::fabs((x - 1.0f) - cMax) < 1.2f)) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.76f));
            DrawBrick({x, -1.35f, 0.0f}, 1.96f, 1.8f, zHalf * 2.0f, {118, 114, 102, 255}, 1, 4);
            pbr_.SetMaterial(legoBase);
        }
    }

    // 2. Elevated Platforms & Built Bridges (upgraded with side handrails & undersides!)
    for (const auto& plat : world_.GetPlatforms()) {
        if (plat.requiredBuildId >= 0) {
            bool built = false;
            for (const auto& b : world_.GetBuilds()) {
                if (b.id == plat.requiredBuildId && b.completed) built = true;
            }
            if (!built) continue;
        }
        Vector3 c{(plat.minPos.x + plat.maxPos.x) * 0.5f, (plat.minPos.y + plat.maxPos.y) * 0.5f, (plat.minPos.z + plat.maxPos.z) * 0.5f};
        Vector3 s{plat.maxPos.x - plat.minPos.x, plat.maxPos.y - plat.minPos.y, plat.maxPos.z - plat.minPos.z};
        DrawBrick(c, s.x, s.y, s.z, BrickColorByIdx(plat.colorIndex),
                  std::max(2, static_cast<int>(s.x)), std::max(2, static_cast<int>(s.z)));

        // If this platform is a built wooden bridge or gear lift across a chasm, add side rope posts & rails!
        if (plat.requiredBuildId >= 0) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.54f));
            for (int side = -1; side <= 1; side += 2) {
                float pz = c.z + static_cast<float>(side) * (s.z * 0.5f - 0.16f);
                DrawBrick({plat.minPos.x + 0.3f, plat.maxPos.y + 0.45f, pz}, 0.24f, 0.90f, 0.24f, {128, 82, 42, 255}, 1, 1);
                DrawBrick({plat.maxPos.x - 0.3f, plat.maxPos.y + 0.45f, pz}, 0.24f, 0.90f, 0.24f, {128, 82, 42, 255}, 1, 1);
                DrawBoxLit({c.x, plat.maxPos.y + 0.72f, pz}, {s.x - 0.4f, 0.12f, 0.10f}, {214, 176, 108, 255});
            }
            pbr_.SetMaterial(legoBase);
        } else if (st == adventure::StageId::ChasmRuins && plat.minPos.x > 3.5f) {
            // Center chasm island rocky spire column reaching into the gorge!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.80f));
            DrawBrick({c.x, -2.4f, c.z}, s.x * 0.88f, 4.2f, s.z * 0.88f, {114, 108, 104, 255}, 2, 2);
            pbr_.SetMaterial(legoBase);
        }
    }

    // 3. Stage 5: VOLCANIC MOLTEN LAVA MOAT + Sleek Central Mayan Ritual Rune Circle!
    if (st == adventure::StageId::BossAltar) {
        // Scorched crimson lava sea base + swirling bright magma streams + floating volcanic basalt crust slabs!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.25f));
        DrawBoxLit({0.75f, -1.62f, 0.0f}, {46.0f, 0.30f, 36.0f}, {168, 36, 16, 255});

        float lavaPulse = 2.0f + std::sin(elapsedTime_ * 3.8f) * 0.32f;
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(lavaPulse));
        // Glowing orange-gold magma rivers flanking left, right & behind the obsidian altar
        for (int s = -2; s <= 2; ++s) {
            float sx = (s < 0) ? (-14.8f + static_cast<float>(s) * 1.4f) : (15.4f + static_cast<float>(s) * 1.4f);
            float wave = std::sin(elapsedTime_ * 1.6f + static_cast<float>(s) * 1.3f) * 1.2f;
            DrawBoxLit({sx, -1.42f, wave}, {1.05f, 0.08f, 18.0f}, {255, 134, 34, 255});
        }
        // Floating dark volcanic basalt crust LEGO bricks drifting in the lava moat!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.84f));
        const float crustPos[8][3] = {
            {-14.2f, -1.36f, -3.2f}, {-15.8f, -1.36f,  2.6f}, {-13.8f, -1.36f,  6.4f},
            { 15.2f, -1.36f, -3.5f}, { 16.4f, -1.36f,  1.8f}, { 14.8f, -1.36f,  5.8f},
            { -6.2f, -1.36f,  9.2f}, {  6.8f, -1.36f,  9.0f}
        };
        for (int cr = 0; cr < 8; ++cr) {
            float drift = std::sin(elapsedTime_ * 0.9f + static_cast<float>(cr) * 1.7f) * 0.25f;
            DrawBrick({crustPos[cr][0] + drift, crustPos[cr][1], crustPos[cr][2]},
                      2.4f, 0.36f, 2.2f, {54, 44, 52, 255}, 2, 2, static_cast<float>(cr) * 23.0f);
        }
        // Pulsing glowing magma bubbles around the moat edges
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
        for (int lv = 0; lv < 10; ++lv) {
            float ang = static_cast<float>(lv) * (2.0f * kPi / 10.0f) + elapsedTime_ * 0.06f;
            float rx = 14.8f + std::sin(elapsedTime_ * 1.4f + static_cast<float>(lv)) * 0.7f;
            float rz = 9.0f + std::cos(elapsedTime_ * 1.2f + static_cast<float>(lv)) * 0.5f;
            float bRad = 0.38f + std::fabs(std::sin(elapsedTime_ * 2.5f + static_cast<float>(lv) * 1.3f)) * 0.38f;
            DrawSphereLit({std::cos(ang) * rx, -1.38f, std::sin(ang) * rz}, bRad, {255, 206, 62, 255});
        }
        // Obsidian stepped retaining wall underneath the boss platform
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.74f));
        DrawBrick({0.75f, -1.05f, 0.0f}, 26.8f, 0.85f, zHalf * 2.0f + 0.6f, {62, 54, 58, 255}, 8, 4);

        // Sleek Glowing Inlaid Central Mayan Ritual Rune Circles on the Boss Altar floor!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.45f + std::sin(elapsedTime_ * 2.8f) * 0.22f));
        DrawSlimRing3D({0.0f, 0.04f, -0.4f}, 3.4f, 0.16f, 0.05f, {255, 178, 56, 220}, 36);
        DrawSlimRing3D({0.0f, 0.04f, -0.4f}, 2.1f, 0.12f, 0.05f, {255, 118, 48, 210}, 28);
        pbr_.SetMaterial(legoBase);

        // Four Towering Carved Obsidian Corner Idol Pillars with Roaring Fire Braziers!
        const Vector3 corners[4] = {
            {-10.6f, 0.0f, -6.5f}, {11.6f, 0.0f, -6.5f},
            {-10.6f, 0.0f,  5.8f}, {11.6f, 0.0f,  5.8f}
        };
        for (int ci = 0; ci < 4; ++ci) {
            Vector3 cp = corners[ci];
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
            DrawBrick({cp.x, 0.55f, cp.z}, 1.9f, 1.1f, 1.9f, {74, 64, 68, 255}, 2, 2);
            DrawBrick({cp.x, 2.35f, cp.z}, 1.35f, 2.5f, 1.35f, {92, 80, 82, 255}, 2, 2);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
            DrawBrick({cp.x, 3.72f, cp.z}, 1.65f, 0.34f, 1.65f, trimCol, 2, 2);
            DrawTorchBrazier3D({cp.x, 3.92f, cp.z}, 1.35f, {255, 242, 138, 255}, {255, 108, 34, 255}, static_cast<float>(ci) * 1.4f);
        }
        pbr_.SetMaterial(legoBase);
    }

    // 4. Sculpted Back Architectural Temple Wall + Stage-Specific Set Pieces!
    float wallZ = -zHalf - 0.85f;
    int colIdx = 0;
    for (float x = minX - 2.0f; x <= maxX + 2.0f; x += 3.0f, ++colIdx) {
        // Skip center back wall behind Boss Altar so dramatic volcano horizon shines through!
        if (st == adventure::StageId::BossAltar && std::fabs(x) < 4.5f) continue;

        // Tiered temple masonry wall + top carved cornice
        DrawBrick({x, 1.55f, wallZ}, 3.0f, 3.1f, 1.35f, (colIdx % 2 == 0) ? wallCol : DarkenColor(wallCol, 0.92f), 2, 1);
        DrawBrick({x, 3.30f, wallZ + 0.12f}, 3.05f, 0.44f, 1.55f, trimCol, 3, 1);

        // Fluted protruding stone buttress pillar every 2 segments
        if (colIdx % 2 == 0) {
            DrawBrick({x, 1.85f, wallZ + 0.72f}, 0.95f, 3.7f, 0.78f, LightenColor(wallCol, 12.0f), 2, 1);
            DrawBrick({x, 3.85f, wallZ + 0.74f}, 1.20f, 0.36f, 0.96f, trimCol, 2, 1);

            // Flickering Wall Torch Brazier (Blue crystal flame in Treasure Vault, warm fire elsewhere!)
            Color fIn  = (st == adventure::StageId::TreasureVault) ? Color{198, 248, 255, 255} : Color{255, 244, 152, 255};
            Color fOut = (st == adventure::StageId::TreasureVault) ? Color{64, 186, 255, 255}  : Color{255, 118, 36, 255};
            DrawTorchBrazier3D({x, 2.35f, wallZ + 1.18f}, 0.85f, fIn, fOut, x * 0.7f);
            pbr_.SetMaterial(legoBase);
        }

        // Stage-specific wall embellishments!
        if (st == adventure::StageId::JungleTemple) {
            // Hanging emerald LEGO vines swaying down the mossy ruins!
            if (colIdx % 2 == 1) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetFoliage(0.45f));
                for (int v = 0; v < 4; ++v) {
                    float vx = x - 0.5f + std::sin(elapsedTime_ * 2.2f + x + static_cast<float>(v) * 0.6f) * 0.12f;
                    DrawBrick({vx, 3.0f - static_cast<float>(v) * 0.58f, wallZ + 0.78f},
                              0.26f, 0.52f, 0.16f, (v % 2 == 0) ? Color{56, 174, 68, 255} : Color{82, 202, 78, 255}, 1, 1);
                }
                pbr_.SetMaterial(legoBase);
            }
        } else if (st == adventure::StageId::BoulderTrap && colIdx % 2 == 1) {
            // Recessed golden Mayan idol relief plaque along the sandstone chase corridor!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.24f, 0.86f));
            DrawBrick({x, 1.85f, wallZ + 0.70f}, 1.05f, 1.15f, 0.18f, {236, 186, 54, 255}, 2, 1);
            pbr_.SetMaterial(legoBase);
        } else if (st == adventure::StageId::ChasmRuins && colIdx % 3 == 0) {
            // Glowing Cyan-Rune Obelisk Monolith rising behind the canyon ridge!
            DrawBrick({x, 3.2f, wallZ - 0.25f}, 1.15f, 4.6f, 1.05f, {92, 96, 114, 255}, 1, 1);
            DrawConeLit({x, 5.5f, wallZ - 0.25f}, 0.72f, 0.95f, {118, 124, 146, 255});
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.9f));
            DrawBoxLit({x, 4.3f, wallZ + 0.30f}, {0.36f, 1.35f, 0.08f}, {86, 224, 255, 255});
            pbr_.SetMaterial(legoBase);
        } else if (st == adventure::StageId::TreasureVault && colIdx % 2 == 1) {
            // Opulent Stepped Gold Bullion Pyramids & Prominent Glowing Crystal Clusters!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
            DrawBrick({x - 0.35f, 0.40f, wallZ + 1.10f}, 1.75f, 0.75f, 1.05f, {248, 204, 48, 255}, 3, 1);
            DrawBrick({x - 0.35f, 1.05f, wallZ + 1.10f}, 1.10f, 0.55f, 0.75f, {255, 220, 72, 255}, 2, 1);
            const Color gemCols[3] = {{252, 56, 92, 255}, {56, 238, 148, 255}, {72, 178, 255, 255}};
            DrawCrystalCluster3D({x + 0.95f, 0.05f, wallZ + 1.50f}, gemCols[(colIdx / 2) % 3], 1.18f, x);
            pbr_.SetMaterial(legoBase);
        }
    }

    // 5. Stage 1 Signature Set-Pieces: Curved LEGO Palm Trees, Mayan River Arch & Tropical Flowers!
    if (st == adventure::StageId::JungleTemple) {
        const float treeXs[6] = {-9.2f, -3.4f, -0.4f, 6.8f, 14.8f, 19.6f};
        const float leans[6]  = {-12.0f, 10.0f, -8.0f, 12.0f, -10.0f, 8.0f};
        for (int ti = 0; ti < 6; ++ti) {
            DrawPalmTree3D({treeXs[ti], 0.0f, wallZ + 1.2f}, 3.9f + (ti % 2) * 0.75f, leans[ti], static_cast<float>(ti) * 1.1f);
        }
        // Stepped Mayan mossy temple archway spanning above the jungle river backdrop!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.76f));
        DrawBrick({3.0f, 3.65f, wallZ + 0.85f}, 4.8f, 0.75f, 1.35f, {132, 138, 120, 255}, 4, 1);
        DrawBrick({3.0f, 4.35f, wallZ + 0.85f}, 3.0f, 0.65f, 1.15f, {92, 168, 78, 255}, 3, 1);
        // Colorful LEGO tropical flower tufts bordering front & back grass
        const Color flCols[4] = {{252, 76, 112, 255}, {255, 214, 52, 255}, {238, 108, 238, 255}, {255, 134, 52, 255}};
        pbr_.SetMaterial(legoBase);
        for (int fi = 0; fi < 10; ++fi) {
            float fx = -8.6f + static_cast<float>(fi) * 2.9f;
            if (fx > cMin - 0.5f && fx < cMax + 0.5f) continue;
            float fz = (fi % 2 == 0) ? (zHalf - 0.55f) : (-zHalf + 0.75f);
            DrawCylLit({fx, 0.06f, fz}, 0.24f, 0.14f, {62, 182, 72, 255});
            DrawSphereLit({fx, 0.26f, fz}, 0.13f, flCols[fi % 4]);
            DrawSphereLit({fx, 0.34f, fz}, 0.06f, Palette::UI_GOLD);
        }
    }

    // Stage 2 Foreground Low Broken Pillars for dramatic depth framing!
    if (st == adventure::StageId::BoulderTrap) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.78f));
        for (float px = -6.0f; px <= 16.0f; px += 7.0f) {
            DrawBrick({px, 0.45f, zHalf + 0.45f}, 1.05f, 0.90f, 1.05f, {146, 114, 76, 255}, 2, 2);
        }
        pbr_.SetMaterial(legoBase);
    }

    // Stage 3 Signature Golden Whip-Swing Chandelier Arch above the left chasm edge!
    if (st == adventure::StageId::ChasmRuins) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.76f));
        DrawBrick({2.7f, 2.4f, -4.6f}, 0.95f, 4.8f, 0.95f, {132, 126, 134, 255}, 1, 1);
        DrawBrick({2.7f, 4.8f, -2.2f}, 0.85f, 0.65f, 5.4f, {148, 142, 150, 255}, 1, 4);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.95f));
        float swing = std::sin(elapsedTime_ * 2.6f) * 10.0f;
        rlPushMatrix();
        rlTranslatef(2.7f, 4.5f, -0.4f);
        rlRotatef(swing, 0.0f, 0.0f, 1.0f);
        DrawCylLit({0.0f, -1.1f, 0.0f}, 0.07f, 1.1f, {246, 198, 48, 255});
        DrawTorusLit({0.0f, -1.25f, 0.0f}, 0.56f, {255, 220, 62, 255}, 0.0f, 0.0f);
        rlPopMatrix();
        pbr_.SetMaterial(legoBase);
    }

    // 6. Grand Mayan Temple Exit Archway (Stages 1-4) with Twin Torches & Magic Portal!
    if (st != adventure::StageId::BossAltar) {
        Vector3 ep = ToRayVec(world_.GetExitPos());
        bool open = world_.IsExitOpen();
        Color gateCol = open ? Color{246, 204, 62, 255} : Color{134, 128, 118, 255};
        pbr_.SetMaterial(open ? duel::DuelPBRRenderer::PresetMetal(0.22f, 0.84f) : legoBase);
        DrawBrick({ep.x, 1.85f, ep.z - 2.05f}, 1.35f, 3.7f, 1.35f, gateCol, 2, 2);
        DrawBrick({ep.x, 1.85f, ep.z + 2.05f}, 1.35f, 3.7f, 1.35f, gateCol, 2, 2);
        DrawBrick({ep.x, 3.95f, ep.z}, 1.65f, 0.95f, 5.7f, gateCol, 2, 5);
        DrawBrick({ep.x, 4.65f, ep.z}, 1.25f, 0.65f, 3.4f, LightenColor(gateCol, 14.0f), 2, 3); // Stepped Mayan pediment!

        DrawTorchBrazier3D({ep.x - 0.65f, 2.3f, ep.z - 2.05f}, 0.72f, {255, 246, 152, 255}, {255, 134, 42, 255}, 0.3f);
        DrawTorchBrazier3D({ep.x - 0.65f, 2.3f, ep.z + 2.05f}, 0.72f, {255, 246, 152, 255}, {255, 134, 42, 255}, 2.1f);

        if (open) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.3f));
            DrawBoxLit({ep.x + 0.25f, 1.75f, ep.z}, {0.22f, 3.3f, 2.9f}, {98, 246, 184, 255});
            DrawTorusLit({ep.x - 0.05f, 1.80f, ep.z}, 2.2f + std::sin(elapsedTime_ * 4.0f) * 0.14f,
                         {255, 232, 92, 255}, 0.0f, 90.0f);
        } else {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.80f));
            DrawBrick({ep.x, 1.75f, ep.z}, 0.65f, 3.3f, 2.9f, {96, 86, 76, 255}, 1, 3);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.24f, 0.88f));
            DrawSphereLit({ep.x - 0.38f, 1.75f, ep.z}, 0.36f, {236, 188, 52, 255}); // Golden lock emblem
        }
        pbr_.SetMaterial(legoBase);
    }
}

// ============================================================================
// DETAILED PROPS, MECHANISMS & SECRET GOLDEN ARTIFACT
// ============================================================================
void AdventureScene::DrawPropsAndMechanisms3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.22f, 0.05f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    for (const auto& prop : world_.GetProps()) {
        if (!prop.alive) continue;
        Vector3 p = ToRayVec(prop.pos);
        Color col = BrickColorByIdx(prop.colorIndex);
        DrawContactShadow(p, 0.72f, 0.72f, 0.32f);

        if (prop.kind == adventure::PropKind::Crate) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.50f));
            DrawBrick({p.x, p.y + 0.58f, p.z}, 1.24f, 1.16f, 1.24f, col, 2, 2);
            // Wood reinforcement frame & cross-planks
            Color frameCol = DarkenColor(col, 0.72f);
            DrawBoxLit({p.x, p.y + 0.58f, p.z + 0.64f}, {1.26f, 0.16f, 0.06f}, frameCol);
            DrawBoxLit({p.x, p.y + 1.06f, p.z + 0.64f}, {1.26f, 0.16f, 0.06f}, frameCol);
            DrawBoxLit({p.x, p.y + 0.12f, p.z + 0.64f}, {1.26f, 0.16f, 0.06f}, frameCol);
            pbr_.SetMaterial(legoPlastic);
        } else if (prop.kind == adventure::PropKind::Bush) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetFoliage(0.45f));
            DrawBrick({p.x, p.y + 0.42f, p.z}, 1.48f, 0.84f, 1.48f, {58, 182, 72, 255}, 2, 2);
            DrawBrick({p.x, p.y + 0.98f, p.z}, 0.98f, 0.48f, 0.98f, {88, 212, 82, 255}, 2, 2);
            // Bright red/yellow LEGO jungle berries!
            pbr_.SetMaterial(legoPlastic);
            DrawSphereLit({p.x - 0.38f, p.y + 0.72f, p.z + 0.68f}, 0.12f, {248, 62, 78, 255});
            DrawSphereLit({p.x + 0.32f, p.y + 0.92f, p.z + 0.48f}, 0.11f, {255, 214, 52, 255});
        } else if (prop.kind == adventure::PropKind::TempleUrn) {
            DrawCylLit({p.x, p.y, p.z}, 0.44f, 0.30f, DarkenColor(col, 0.82f));
            DrawSphereLit({p.x, p.y + 0.66f, p.z}, 0.54f, col);
            DrawCylLit({p.x, p.y + 1.05f, p.z}, 0.32f, 0.28f, col);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.90f));
            DrawTorusLit({p.x, p.y + 1.32f, p.z}, 0.66f, {252, 206, 54, 255}, 90.0f, 0.0f);
            pbr_.SetMaterial(legoPlastic);
        } else if (prop.kind == adventure::PropKind::CrackedPillar) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.76f));
            DrawBrick({p.x, p.y + 0.55f, p.z}, 1.24f, 1.10f, 1.24f, {162, 154, 144, 255}, 2, 2);
            DrawBrick({p.x + 0.04f, p.y + 1.65f, p.z}, 1.16f, 1.10f, 1.16f, {150, 142, 132, 255}, 2, 2, 4.0f);
            // Glowing amber crack hint showing it's smashable!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.5f));
            DrawBoxLit({p.x, p.y + 1.10f, p.z + 0.62f}, {0.92f, 0.09f, 0.06f}, {255, 198, 72, 255});
            pbr_.SetMaterial(legoPlastic);
        } else {
            // Ornate Banded Golden LEGO Treasure Chest!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.42f));
            DrawBrick({p.x, p.y + 0.42f, p.z}, 1.46f, 0.84f, 1.04f, {138, 82, 42, 255}, 2, 2);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
            DrawBrick({p.x, p.y + 0.92f, p.z}, 1.50f, 0.32f, 1.08f, {252, 206, 52, 255}, 3, 2);
            DrawBoxLit({p.x, p.y + 0.62f, p.z + 0.54f}, {0.28f, 0.34f, 0.08f}, {255, 224, 72, 255});
            pbr_.SetMaterial(legoPlastic);
        }
    }

    for (const auto& m : world_.GetMechanisms()) {
        if (!m.active) continue;
        Vector3 p = ToRayVec(m.pos);
        DrawContactShadow(p, 0.82f, 0.82f, 0.30f);

        if (m.kind == adventure::MechKind::WhipRing) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
            DrawBrick({p.x, 1.05f, p.z}, 0.82f, 2.1f, 0.82f, {146, 138, 126, 255}, 1, 1);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.95f));
            Color ringCol = m.activated ? Color{86, 232, 132, 255} : Color{255, 212, 48, 255};
            DrawTorusLit({p.x, 2.45f, p.z}, 0.78f, ringCol, 0.0f, elapsedTime_ * (m.activated ? 20.0f : 90.0f));
            if (!m.activated) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.8f));
                DrawSphereLit({p.x, 2.45f, p.z}, 0.16f + std::sin(elapsedTime_ * 6.0f) * 0.04f, {255, 238, 132, 255});
            }
        } else if (m.kind == adventure::MechKind::WrenchPanel) {
            pbr_.SetMaterial(legoPlastic);
            Color body = m.activated ? Color{68, 212, 126, 255} : Color{56, 162, 242, 255};
            DrawBrick({p.x, 0.85f, p.z}, 1.36f, 1.70f, 0.82f, body, 2, 1);
            // Spinning interlocking brass LEGO gear on top!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
            float gearAng = elapsedTime_ * (m.activated ? 180.0f : 42.0f);
            rlPushMatrix();
            rlTranslatef(p.x, 1.85f, p.z);
            rlRotatef(gearAng, 0.0f, 1.0f, 0.0f);
            DrawCylLit({0.0f, -0.10f, 0.0f}, 0.46f, 0.22f, Palette::UI_GOLD);
            for (int t = 0; t < 6; ++t) {
                float a = static_cast<float>(t) * (kPi / 3.0f);
                DrawBoxLit({std::cos(a) * 0.48f, 0.0f, std::sin(a) * 0.48f}, {0.16f, 0.20f, 0.16f}, {255, 224, 78, 255});
            }
            rlPopMatrix();
        } else if (m.kind == adventure::MechKind::GlyphTablet) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.74f));
            DrawBrick({p.x, 1.28f, p.z}, 1.72f, 2.56f, 0.58f, {162, 148, 126, 255}, 2, 1);
            DrawBrick({p.x, 2.66f, p.z}, 1.92f, 0.34f, 0.72f, Palette::UI_GOLD, 3, 1);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.1f));
            Color g1 = m.activated ? Color{86, 252, 148, 255} : Color{78, 212, 255, 255};
            DrawBoxLit({p.x - 0.42f, 1.60f, p.z + 0.32f}, {0.30f, 0.30f, 0.08f}, g1);
            DrawBoxLit({p.x,         1.60f, p.z + 0.32f}, {0.30f, 0.30f, 0.08f}, Palette::UI_GOLD);
            DrawBoxLit({p.x + 0.42f, 1.60f, p.z + 0.32f}, {0.30f, 0.30f, 0.08f}, Palette::RARA_PRIMARY);
            DrawBoxLit({p.x,         1.05f, p.z + 0.32f}, {1.15f, 0.14f, 0.08f}, g1);
        } else if (m.kind == adventure::MechKind::SlingshotTarget) {
            if (!m.activated) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.1f));
                DrawTorusLit(p, 1.25f, {248, 52, 68, 255}, 0.0f, 0.0f);
                DrawTorusLit({p.x, p.y, p.z + 0.06f}, 0.75f, WHITE, 0.0f, 0.0f);
                DrawSphereLit({p.x, p.y, p.z + 0.12f}, 0.24f, {248, 52, 68, 255});
            }
        } else if (m.kind == adventure::MechKind::GoldenIdol) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.70f));
            DrawBrick({p.x, 0.58f, p.z}, 1.44f, 1.16f, 1.44f, {146, 138, 126, 255}, 2, 2);
            if (!m.activated) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.12f, 0.98f));
                float bob = std::sin(elapsedTime_ * 4.5f) * 0.14f;
                rlPushMatrix();
                rlTranslatef(p.x, 1.32f + bob, p.z);
                rlRotatef(elapsedTime_ * 55.0f, 0.0f, 1.0f, 0.0f);
                DrawCylLit({0.0f, 0.0f, 0.0f}, 0.38f, 0.92f, {255, 214, 48, 255});
                DrawSphereLit({0.0f, 1.08f, 0.0f}, 0.36f, {255, 226, 72, 255});
                DrawBrick({0.0f, 1.44f, 0.0f}, 0.78f, 0.22f, 0.32f, {255, 232, 86, 255}, 2, 1); // Crown!
                rlPopMatrix();
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.8f));
                DrawSlimRing3D({p.x, 1.24f, p.z}, 0.78f, 0.08f, 0.06f, {255, 216, 72, 220}, 24);
            }
        } else if (m.kind == adventure::MechKind::TwinPlateA || m.kind == adventure::MechKind::TwinPlateB) {
            pbr_.SetMaterial(legoPlastic);
            Color c = m.activated ? Color{72, 232, 124, 255} : Color{244, 88, 72, 255};
            DrawBrick({p.x, 0.10f, p.z}, 1.80f, 0.20f, 1.80f, {92, 88, 96, 255}, 2, 2);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.5f));
            DrawBrick({p.x, m.activated ? 0.16f : 0.24f, p.z}, 1.38f, 0.14f, 1.38f, c, 2, 2);
        }
        pbr_.SetMaterial(legoPlastic);
    }

    // Secret Golden Artifact Relic with sleek orbiting golden halo ring!
    const auto& art = world_.GetArtifact();
    if (art.unlocked && !art.collected) {
        Vector3 ap = ToRayVec(art.pos);
        ap.y += std::sin(elapsedTime_ * 4.2f) * 0.20f;
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.12f, 0.98f));
        DrawBrick(ap, 0.86f, 0.86f, 0.86f, {255, 218, 48, 255}, 2, 2, elapsedTime_ * 95.0f);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.2f));
        DrawSlimRing3D(ap, 0.76f, 0.07f, 0.07f, {255, 238, 128, 240}, 24, 24.0f, elapsedTime_ * 120.0f);
        pbr_.SetMaterial(legoPlastic);
    }
}

// ============================================================================
// ICONIC LEGO MASTER-BUILDER ANIMATION & DETAILED COMPLETED STRUCTURES
// ============================================================================
void AdventureScene::DrawBuilds3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.20f, 0.06f, 0.0f, 0.0f};

    for (const auto& b : world_.GetBuilds()) {
        if (!b.unlocked) continue;
        Vector3 p = ToRayVec(b.pos);

        if (!b.completed) {
            bool active = (b.beingBuiltByP1 || b.beingBuiltByP2);
            bool coop2x = (b.beingBuiltByP1 && b.beingBuiltByP2);

            // Sleek glowing concentric LEGO Master-Builder foundation rings!
            Color ringCol = coop2x ? Palette::UI_GREEN : (active ? Color{86, 224, 255, 255} : Palette::UI_GOLD);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(active ? 2.2f : 1.6f));
            float pulseR = b.radius * (0.86f + std::sin(elapsedTime_ * (active ? 10.0f : 4.5f)) * 0.05f);
            DrawSlimRing3D({p.x, 0.07f, p.z}, pulseR, 0.14f, 0.08f, ringCol, 32);
            DrawSlimRing3D({p.x, 0.05f, p.z}, pulseR * 0.72f, 0.08f, 0.05f, ColorAlpha(ringCol, 0.75f), 24);

            // Translucent pulsing blueprint ghost silhouette in center!
            DrawBoxLit({p.x, 0.85f, p.z}, {1.65f, 1.55f, 1.25f}, ColorAlpha(ringCol, 0.14f + b.progress * 0.12f));

            // Iconic Bouncing Bricks pile + Individual 3D Bricks SPIRALING & SNAPPING layer-by-layer!
            pbr_.SetMaterial(legoPlastic);
            constexpr int kTotalBricks = 10;
            float exactCount = b.progress * static_cast<float>(kTotalBricks);
            int snappedCount = static_cast<int>(exactCount);
            float flyFrac = exactCount - static_cast<float>(snappedCount);

            for (int k = 0; k < kTotalBricks; ++k) {
                float phase = elapsedTime_ * (active ? 11.0f : 6.5f) + static_cast<float>(k) * 0.95f;
                float hop = std::fabs(std::sin(phase)) * (active ? 0.72f : 0.36f);
                float ang = static_cast<float>(k) * (2.0f * kPi / static_cast<float>(kTotalBricks));
                Vector3 pilePos{p.x + std::cos(ang) * 1.15f, 0.24f + hop, p.z + std::sin(ang) * 0.98f};
                Vector3 builtPos{
                    p.x + (static_cast<float>(k % 3) - 1.0f) * 0.62f,
                    0.30f + static_cast<float>(k / 3) * 0.46f,
                    p.z + ((k % 2 == 0) ? -0.22f : 0.22f)
                };

                if (k < snappedCount) {
                    DrawBrick(builtPos, 0.78f, 0.42f, 0.56f, BrickColorByIdx(k), 2, 1);
                } else if (k == snappedCount && active) {
                    // Actively flying along a parabolic spiral arc into the structure!
                    float t = flyFrac;
                    float ease = t * t * (3.0f - 2.0f * t);
                    Vector3 curPos{
                        pilePos.x + (builtPos.x - pilePos.x) * ease,
                        pilePos.y + (builtPos.y - pilePos.y) * ease + std::sin(t * kPi) * 1.45f,
                        pilePos.z + (builtPos.z - pilePos.z) * ease
                    };
                    DrawBrick(curPos, 0.78f, 0.42f, 0.56f, BrickColorByIdx(k), 2, 1, (1.0f - ease) * 360.0f);
                    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
                    DrawSphereLit(curPos, 0.14f, {255, 242, 148, 255});
                    pbr_.SetMaterial(legoPlastic);
                } else {
                    DrawBrick(pilePos, 0.68f, 0.36f, 0.44f, BrickColorByIdx(k), 2, 1,
                              elapsedTime_ * (active ? 95.0f : 42.0f) + static_cast<float>(k) * 34.0f);
                }
            }
        } else {
            // Completed Detailed LEGO Structures!
            pbr_.SetMaterial(legoPlastic);
            if (b.kind == adventure::BuildKind::StoneBarricade) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
                DrawBrick({p.x, 1.30f, p.z}, 1.45f, 2.60f, 5.2f, {158, 152, 142, 255}, 2, 5);
                DrawBrick({p.x - 0.72f, 0.65f, p.z - 1.6f}, 0.90f, 1.30f, 0.95f, {136, 130, 122, 255}, 1, 1);
                DrawBrick({p.x - 0.72f, 0.65f, p.z + 1.6f}, 0.90f, 1.30f, 0.95f, {136, 130, 122, 255}, 1, 1);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.90f));
                DrawBrick({p.x, 2.82f, p.z}, 1.65f, 0.52f, 5.4f, Palette::UI_GOLD, 2, 5);
                DrawTorusLit({p.x - 0.76f, 1.60f, p.z}, 1.1f, {255, 214, 52, 255}, 0.0f, 90.0f);
            } else if (b.kind == adventure::BuildKind::GoldenKey) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
                float bob = std::sin(elapsedTime_ * 3.5f) * 0.14f;
                rlPushMatrix();
                rlTranslatef(p.x, 1.35f + bob, p.z);
                rlRotatef(elapsedTime_ * 48.0f, 0.0f, 1.0f, 0.0f);
                DrawBrick({0.35f, 0.0f, 0.0f}, 2.2f, 0.42f, 0.42f, {255, 214, 48, 255}, 3, 1);
                DrawBrick({1.10f, -0.45f, 0.0f}, 0.42f, 0.55f, 0.38f, {255, 214, 48, 255}, 1, 1);
                DrawBrick({0.55f, -0.35f, 0.0f}, 0.36f, 0.42f, 0.38f, {255, 214, 48, 255}, 1, 1);
                DrawTorusLit({-1.05f, 0.0f, 0.0f}, 1.25f, {255, 224, 68, 255}, 0.0f, 0.0f);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.2f));
                DrawSphereLit({-1.05f, 0.0f, 0.0f}, 0.24f, {248, 56, 86, 255}); // Ruby heart gem!
                rlPopMatrix();
            } else if (b.kind == adventure::BuildKind::BossCatapult) {
                // Wheeled LEGO Timber Catapult with Throwing Arm & Glowing Magma Boulder!
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.48f));
                DrawBrick({p.x, 0.48f, p.z}, 2.3f, 0.72f, 1.85f, {154, 96, 48, 255}, 3, 2);
                // 4 LEGO Wheels
                for (int wx = -1; wx <= 1; wx += 2) {
                    for (int wz = -1; wz <= 1; wz += 2) {
                        rlPushMatrix();
                        rlTranslatef(p.x + wx * 0.88f, 0.36f, p.z + wz * 0.98f);
                        rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
                        DrawCylLit({0.0f, -0.10f, 0.0f}, 0.36f, 0.20f, {64, 44, 28, 255});
                        rlPopMatrix();
                    }
                }
                // Pivoted Throwing Arm
                rlPushMatrix();
                rlTranslatef(p.x, 0.92f, p.z + 0.35f);
                rlRotatef(-26.0f + std::sin(elapsedTime_ * 3.0f) * 6.0f, 1.0f, 0.0f, 0.0f);
                DrawBrick({0.0f, 0.75f, -0.35f}, 0.48f, 1.65f, 0.42f, {246, 178, 48, 255}, 1, 1);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.2f));
                DrawSphereLit({0.0f, 1.65f, -0.45f}, 0.44f, {255, 138, 42, 255});
                rlPopMatrix();
            } else if (b.kind == adventure::BuildKind::BossWhipCrane) {
                // Tall Braced Timber Crane with Rotating Golden Pulley & Suspended Weight!
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetWood(0.48f));
                DrawBrick({p.x, 0.45f, p.z}, 1.75f, 0.90f, 1.75f, {136, 86, 44, 255}, 2, 2);
                DrawBrick({p.x, 2.20f, p.z}, 0.76f, 2.90f, 0.76f, {164, 108, 52, 255}, 1, 1);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
                DrawBrick({p.x - 1.15f, 3.65f, p.z}, 2.95f, 0.50f, 0.65f, {246, 198, 48, 255}, 3, 1);
                DrawTorusLit({p.x - 2.35f, 3.25f, p.z}, 0.56f, {255, 224, 68, 255}, 0.0f, 0.0f);
                DrawCylLit({p.x - 2.35f, 2.15f, p.z}, 0.06f, 1.10f, {214, 184, 118, 255});
                DrawBrick({p.x - 2.35f, 1.85f, p.z}, 0.85f, 0.68f, 0.85f, {126, 120, 114, 255}, 1, 1);
            } else if (b.kind == adventure::BuildKind::BossSunCannon) {
                // Ornate Golden Sun Crystal Cannon with Focusing Dish & Blazing Sunbeam!
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
                DrawBrick({p.x, 0.58f, p.z}, 2.45f, 1.16f, 2.05f, {246, 198, 48, 255}, 3, 2);
                DrawTorusLit({p.x, 1.72f, p.z - 0.55f}, 1.32f, {255, 224, 72, 255}, 24.0f, 0.0f);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.8f));
                DrawSphereLit({p.x, 1.72f, p.z - 0.55f}, 0.46f, {255, 246, 142, 255});
                // Glowing golden beam lance pointing toward the Boss!
                rlPushMatrix();
                rlTranslatef(p.x, 1.72f, p.z - 0.65f);
                rlRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
                DrawCylLit({0.0f, 0.0f, 0.0f}, 0.24f + std::sin(elapsedTime_ * 14.0f) * 0.04f, 4.2f, {255, 232, 92, 220});
                rlPopMatrix();
            } else if (b.kind == adventure::BuildKind::PlaygroundGate) {
                // GRAND TUPI & RARA PLAYGROUND GATE with Twin Banners & Swirling Portal!
                DrawBrick({p.x - 3.1f, 2.35f, p.z}, 1.45f, 4.7f, 1.45f, Palette::TUPI_PRIMARY, 2, 2);
                DrawBrick({p.x + 3.1f, 2.35f, p.z}, 1.45f, 4.7f, 1.45f, Palette::RARA_PRIMARY, 2, 2);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.92f));
                DrawBrick({p.x, 4.95f, p.z}, 8.0f, 1.20f, 1.65f, Palette::UI_GOLD, 6, 2);
                DrawBrick({p.x, 5.80f, p.z}, 4.8f, 0.72f, 1.35f, {255, 226, 86, 255}, 4, 1);
                // Festive waving playground flags on top!
                DrawCylLit({p.x - 3.1f, 5.5f, p.z}, 0.08f, 1.4f, WHITE);
                DrawCylLit({p.x + 3.1f, 5.5f, p.z}, 0.08f, 1.4f, WHITE);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
                DrawBoxLit({p.x, 2.25f, p.z}, {4.7f, 4.1f, 0.35f}, {98, 248, 198, 255});
                DrawTorusLit({p.x, 2.25f, p.z + 0.22f}, 2.8f + std::sin(elapsedTime_ * 4.0f) * 0.16f,
                             Palette::UI_GOLD, 0.0f, 0.0f);
            }
        }
    }
}

// ============================================================================
// GIANT ROLLING BOULDER, UPGRADED ENEMIES & ARTICULATED BOSS IDOL GOLEM!
// ============================================================================
void AdventureScene::DrawEnemiesAndBoss3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.22f, 0.05f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    // 1. Stage 2: Multi-Faceted Studded Moss-Cracked LEGO Rolling Boulder!
    const auto& bld = world_.GetBoulder();
    if (bld.enabled && !bld.destroyed) {
        DrawContactShadow({bld.pos.x, 0.0f, bld.pos.z}, bld.radius * 1.15f, bld.radius * 1.05f, 0.45f);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.76f));
        rlPushMatrix();
        rlTranslatef(bld.pos.x, bld.pos.y, bld.pos.z);
        rlRotatef(-bld.rotAngle, 0.0f, 0.0f, 1.0f);
        DrawSphereLit({0.0f, 0.0f, 0.0f}, bld.radius, {142, 132, 116, 255});
        // Multi-ring embossed LEGO boulder rock bricks + moss plates + gold ore studs!
        for (int a = 0; a < 8; ++a) {
            float rad = static_cast<float>(a) * (kPi * 0.25f);
            float cx = std::cos(rad) * (bld.radius - 0.12f);
            float cy = std::sin(rad) * (bld.radius - 0.12f);
            Color chunk = (a % 3 == 0) ? Color{96, 128, 72, 255} : Color{118, 108, 94, 255};
            DrawBoxLit({cx, cy, 0.0f}, {0.68f, 0.68f, 1.45f}, chunk);
            DrawBoxLit({cx * 0.72f, cy * 0.72f,  1.20f}, {0.65f, 0.65f, 0.55f}, {126, 116, 102, 255});
            DrawBoxLit({cx * 0.72f, cy * 0.72f, -1.20f}, {0.65f, 0.65f, 0.55f}, {126, 116, 102, 255});
        }
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.90f));
        DrawSphereLit({0.0f, 0.0f, bld.radius - 0.05f}, 0.34f, {236, 192, 56, 255});
        rlPopMatrix();
        pbr_.SetMaterial(legoPlastic);
    }

    // 2. Upgraded Brick Slimes & Articulated Plumed LEGO Temple Guards!
    for (const auto& en : world_.GetEnemies()) {
        if (!en.alive) continue;
        Vector3 p = ToRayVec(en.pos);
        DrawContactShadow(p, 0.62f, 0.56f, 0.34f);

        if (en.kind == adventure::EnemyKind::BrickSlime) {
            float hopRaw = std::sin(en.hopPhase);
            float hop = std::fabs(hopRaw) * 0.42f;
            float sy = 1.0f + (hop > 0.12f ? 0.16f : -0.14f);
            float sxz = 1.0f / std::sqrt(sy);
            Color c = (en.hitFlash > 0.0f) ? WHITE : Color{76, 218, 86, 255};

            pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.12f, 0.08f, 0.0f, 0.0f});
            rlPushMatrix();
            rlTranslatef(p.x, p.y + hop, p.z);
            rlScalef(sxz, sy, sxz);
            DrawBrick({0.0f, 0.44f, 0.0f}, 1.08f, 0.86f, 1.08f, c, 2, 2);
            // Glossy expressive googly eyes & tiny angry brow
            DrawSphereLit({-0.24f, 0.58f, 0.52f}, 0.14f, WHITE);
            DrawSphereLit({ 0.24f, 0.58f, 0.52f}, 0.14f, WHITE);
            DrawSphereLit({-0.22f, 0.58f, 0.63f}, 0.07f, {20, 24, 34, 255});
            DrawSphereLit({ 0.26f, 0.58f, 0.63f}, 0.07f, {20, 24, 34, 255});
            rlPopMatrix();
            pbr_.SetMaterial(legoPlastic);
        } else {
            // Articulated LEGO Temple Guard Warrior Minifig with Plumed Helmet, Spear & Ornate Shield!
            float stride = std::sin(elapsedTime_ * 8.0f + static_cast<float>(en.id)) * 28.0f;
            float yaw = (en.dir >= 0.0f) ? 90.0f : -90.0f;
            Color armorCol = (en.hitFlash > 0.0f) ? WHITE : Color{186, 56, 48, 255};

            rlPushMatrix();
            rlTranslatef(p.x, p.y, p.z);
            rlRotatef(yaw, 0.0f, 1.0f, 0.0f);
            // Hinged Legs
            rlPushMatrix(); rlTranslatef(-0.18f, 0.48f, 0.0f); rlRotatef(stride, 1, 0, 0);
            DrawBoxLit({0.0f, -0.24f, 0.0f}, {0.26f, 0.48f, 0.28f}, {68, 52, 46, 255}); rlPopMatrix();
            rlPushMatrix(); rlTranslatef( 0.18f, 0.48f, 0.0f); rlRotatef(-stride, 1, 0, 0);
            DrawBoxLit({0.0f, -0.24f, 0.0f}, {0.26f, 0.48f, 0.28f}, {68, 52, 46, 255}); rlPopMatrix();

            // Armored Torso & Gold Breastplate
            DrawBrick({0.0f, 0.86f, 0.0f}, 0.66f, 0.66f, 0.38f, armorCol, 2, 1);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
            DrawBoxLit({0.0f, 0.88f, 0.20f}, {0.42f, 0.42f, 0.06f}, {246, 198, 48, 255});

            // Warrior Head + Crested Golden Mayan Helmet with Red Plume!
            pbr_.SetMaterial(legoPlastic);
            DrawCylLit({0.0f, 1.20f, 0.0f}, 0.30f, 0.48f, {242, 202, 78, 255});
            DrawSphereLit({-0.11f, 1.46f, 0.28f}, 0.055f, {24, 24, 30, 255});
            DrawSphereLit({ 0.11f, 1.46f, 0.28f}, 0.055f, {24, 24, 30, 255});
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
            DrawHemiLit({0.0f, 1.60f, 0.0f}, 0.36f, 0.75f, {248, 202, 52, 255});
            pbr_.SetMaterial(legoPlastic);
            DrawBrick({0.0f, 1.94f, -0.04f}, 0.16f, 0.36f, 0.56f, {226, 46, 54, 255}, 1, 2); // Red helmet plume!

            // Spear in Right Hand
            DrawBoxLit({-0.44f, 0.92f, 0.12f}, {0.18f, 0.46f, 0.20f}, armorCol);
            DrawCylLit({-0.44f, 0.35f, 0.28f}, 0.055f, 1.85f, {126, 82, 42, 255});
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
            DrawConeLit({-0.44f, 2.20f, 0.28f}, 0.13f, 0.36f, {222, 232, 244, 255});

            // Ornate Golden Studded Tower Shield in Left Hand (stripped by Tupi's Whip!)
            if (en.shielded) {
                DrawBrick({0.46f, 0.92f, 0.36f}, 0.88f, 1.32f, 0.22f, {252, 206, 52, 255}, 2, 1);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.8f));
                DrawSphereLit({0.46f, 0.92f, 0.48f}, 0.18f, {248, 66, 62, 255});
            }
            pbr_.SetMaterial(legoPlastic);
            rlPopMatrix();
        }
    }

    // 3. Stage 5: TOWERING ARTICULATED MAYAN LEGO IDOL GOLEM BOSS!
    const auto& boss = world_.GetBoss();
    if (boss.enabled && boss.state != adventure::BossState::Defeated) {
        Vector3 bp = ToRayVec(boss.pos);
        bool stunned = (boss.state == adventure::BossState::Stunned);
        bool smashTele = (boss.state == adventure::BossState::TelegraphSmash);
        bool slamming = (boss.state == adventure::BossState::Shockwave);
        bool throwing = (boss.state == adventure::BossState::ThrowRocks);

        float breathe = std::sin(elapsedTime_ * 3.6f) * 0.14f;
        float torsoDrop = stunned ? -0.58f : (slamming ? -0.35f : (smashTele ? 0.38f : 0.0f));
        float torsoTilt = stunned ? 18.0f : (slamming ? 22.0f : (smashTele ? -14.0f : 0.0f));

        Color stoneCol = (boss.hitFlash > 0.0f) ? WHITE
                         : (stunned ? Color{142, 158, 186, 255} : Color{138, 122, 98, 255});
        Color darkStone = DarkenColor(stoneCol, 0.78f);
        Color goldCol = {252, 204, 48, 255};
        Color coreCol = stunned ? Color{78, 224, 255, 255}
                        : ((boss.phase == 0) ? Color{255, 162, 42, 255}
                                             : ((boss.phase == 1) ? Color{255, 92, 36, 255} : Color{255, 42, 68, 255}));

        // Huge ground contact shadow beneath the Boss Golem
        DrawContactShadow(bp, 2.75f, 2.10f, 0.46f);

        rlPushMatrix();
        rlTranslatef(bp.x, bp.y, bp.z);

        // Massive Tiered LEGO Stone Legs + Golden Knee Armor!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
        DrawBrick({-1.15f, 0.85f, 0.0f}, 1.38f, 1.70f, 1.48f, stoneCol, 2, 2);
        DrawBrick({ 1.15f, 0.85f, 0.0f}, 1.38f, 1.70f, 1.48f, stoneCol, 2, 2);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
        DrawBrick({-1.15f, 0.95f, 0.78f}, 0.92f, 0.58f, 0.24f, goldCol, 2, 1);
        DrawBrick({ 1.15f, 0.95f, 0.78f}, 0.92f, 0.58f, 0.24f, goldCol, 2, 1);
        DrawBrick({0.0f, 1.62f, 0.12f}, 2.95f, 0.48f, 1.56f, darkStone, 3, 2);

        // Articulated Upper Body Pivot
        rlPushMatrix();
        rlTranslatef(0.0f, 1.85f + breathe + torsoDrop, 0.0f);
        rlRotatef(torsoTilt, 1.0f, 0.0f, 0.0f);

        // Broad Sculpted Stone Chest + Tiered Mayan Shoulder Pauldrons
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
        DrawBrick({0.0f, 0.95f, 0.0f}, 3.65f, 2.15f, 2.20f, stoneCol, 4, 2);
        DrawBrick({-2.05f, 1.65f, 0.0f}, 1.35f, 0.95f, 1.95f, darkStone, 2, 2);
        DrawBrick({ 2.05f, 1.65f, 0.0f}, 1.35f, 0.95f, 1.95f, darkStone, 2, 2);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
        DrawBrick({-2.05f, 2.22f, 0.0f}, 1.48f, 0.30f, 2.05f, goldCol, 2, 2);
        DrawBrick({ 2.05f, 2.22f, 0.0f}, 1.48f, 0.30f, 2.05f, goldCol, 2, 2);

        // Engraved Golden Chestplate Frame + PULSING MOLTEN ENERGY CORE!
        DrawBrick({0.0f, 0.98f, 1.14f}, 2.15f, 1.42f, 0.28f, goldCol, 3, 1);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f + std::sin(elapsedTime_ * 7.0f) * 0.45f));
        DrawSphereLit({0.0f, 0.98f, 1.24f}, 0.56f + std::sin(elapsedTime_ * 6.5f) * 0.05f, coreCol);
        DrawTorusLit({0.0f, 0.98f, 1.28f}, 1.22f, {255, 224, 86, 255}, 0.0f, 0.0f);

        // === ARTICULATED HEAVY STONE ARMS (Raise Overhead on TelegraphSmash, Slam Down on Shockwave!) ===
        float lArmPitch = std::sin(elapsedTime_ * 3.8f) * 14.0f;
        float rArmPitch = -lArmPitch;
        if (smashTele) {
            lArmPitch = -148.0f + std::sin(elapsedTime_ * 20.0f) * 6.0f;
            rArmPitch = -148.0f - std::sin(elapsedTime_ * 20.0f) * 6.0f;
        } else if (slamming) {
            lArmPitch = -22.0f;
            rArmPitch = -22.0f;
        } else if (throwing) {
            rArmPitch = -115.0f;
            lArmPitch = 15.0f;
        } else if (stunned) {
            lArmPitch = 28.0f;
            rArmPitch = 28.0f;
        }

        auto drawBossArm = [&](float shX, float pitchDeg) {
            rlPushMatrix();
            rlTranslatef(shX, 1.45f, 0.15f);
            rlRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.74f));
            DrawBrick({0.0f, -0.62f, 0.0f}, 0.95f, 1.25f, 0.95f, darkStone, 1, 1); // Upper arm
            DrawBrick({0.0f, -1.68f, 0.25f}, 1.38f, 1.45f, 1.42f, stoneCol, 2, 2); // Massive LEGO fist!
            // Golden knuckle band & glowing magma rune on fist
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.92f));
            DrawBrick({0.0f, -1.78f, 0.94f}, 1.24f, 0.42f, 0.24f, goldCol, 2, 1);
            if (smashTele || slamming) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.6f));
                DrawSphereLit({0.0f, -2.28f, 0.25f}, 0.48f, coreCol);
            }
            rlPopMatrix();
        };
        drawBossArm(-2.62f, lArmPitch);
        drawBossArm( 2.62f, rArmPitch);

        // === SCULPTED MAYAN IDOL HEAD + ROARING JAW + FEATHERED GOLDEN CROWN! ===
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.72f));
        DrawBrick({0.0f, 2.75f, 0.0f}, 2.45f, 1.62f, 2.05f, stoneCol, 3, 2);
        // Carved angry Mayan brow ridge
        DrawBrick({0.0f, 3.22f, 1.08f}, 2.35f, 0.34f, 0.34f, darkStone, 3, 1);
        // Animated Roaring Stone Jaw!
        float jawOpen = (smashTele || slamming) ? 0.32f : (stunned ? 0.18f : 0.04f);
        DrawBrick({0.0f, 2.16f - jawOpen, 0.92f}, 1.65f, 0.38f, 0.48f, darkStone, 2, 1);
        if (jawOpen > 0.12f) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
            DrawBoxLit({0.0f, 2.38f - jawOpen * 0.4f, 0.96f}, {1.20f, 0.28f, 0.20f}, coreCol);
        }

        // Glowing Ruby / Cyan Eyes
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.6f));
        Color eyeCol = stunned ? Color{86, 224, 255, 255} : Color{255, 56, 46, 255};
        DrawBoxLit({-0.56f, 2.86f, 1.06f}, {0.52f, 0.32f, 0.14f}, eyeCol);
        DrawBoxLit({ 0.56f, 2.86f, 1.06f}, {0.52f, 0.32f, 0.14f}, eyeCol);

        // Grand Feathered Golden Mayan Headdress Crown!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
        DrawBrick({0.0f, 3.74f, 0.0f}, 2.95f, 0.56f, 2.25f, goldCol, 4, 2);
        DrawBrick({0.0f, 4.25f, 0.0f}, 1.75f, 0.52f, 1.45f, {255, 226, 76, 255}, 2, 1);
        // Radiating feathered emerald & ruby Mayan crown plumes!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.9f));
        for (int plIdx = -2; plIdx <= 2; ++plIdx) {
            rlPushMatrix();
            rlTranslatef(static_cast<float>(plIdx) * 0.56f, 4.18f, -0.25f);
            rlRotatef(static_cast<float>(-plIdx) * 18.0f, 0.0f, 0.0f, 1.0f);
            DrawConeLit({0.0f, 0.0f, 0.0f}, 0.24f, 1.05f - std::fabs(static_cast<float>(plIdx)) * 0.12f,
                        (plIdx % 2 == 0) ? Color{68, 226, 132, 255} : Color{255, 86, 62, 255});
            rlPopMatrix();
        }

        // Orbiting Golden LEGO Stars when Stunned!
        if (stunned) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.5f));
            for (int s = 0; s < 5; ++s) {
                float ang = elapsedTime_ * 5.2f + static_cast<float>(s) * (2.0f * kPi / 5.0f);
                DrawSphereLit({std::cos(ang) * 2.0f, 4.65f, std::sin(ang) * 1.55f}, 0.24f, Palette::UI_GOLD);
            }
        }

        rlPopMatrix(); // end upper body
        rlPopMatrix(); // end boss

        // Dramatic Expanding Double-Ring Glowing Magma Shockwave!
        if (boss.shockwaveActive) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.8f));
            DrawSlimRing3D({bp.x, 0.22f, bp.z}, boss.shockwaveRadius, 0.28f, 0.22f, {255, 212, 62, 255}, 40);
            if (boss.shockwaveRadius > 0.9f) {
                DrawSlimRing3D({bp.x, 0.14f, bp.z}, boss.shockwaveRadius - 0.45f, 0.18f, 0.14f, {255, 92, 34, 240}, 36);
            }
            for (int seg = 0; seg < 16; ++seg) {
                float ang = static_cast<float>(seg) * (2.0f * kPi / 16.0f) + elapsedTime_ * 3.0f;
                DrawConeLit({bp.x + std::cos(ang) * boss.shockwaveRadius, 0.12f, bp.z + std::sin(ang) * boss.shockwaveRadius},
                            0.18f, 0.62f, {255, 224, 92, 255});
            }
        }
    }

    // 4. Active Projectiles (Rara slingshot glowing pink bolts & Boss molten lava rocks!)
    for (const auto& pr : world_.GetProjectiles()) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
        Vector3 pos = ToRayVec(pr.pos);
        if (pr.owner == -1) {
            DrawSphereLit(pos, 0.56f, {255, 118, 38, 255});
            DrawSlimRing3D(pos, 0.72f, 0.08f, 0.08f, {255, 214, 72, 220}, 20, elapsedTime_ * 180.0f, elapsedTime_ * 120.0f);
        } else {
            DrawSphereLit(pos, 0.24f, Palette::RARA_PRIMARY);
            DrawSphereLit(pos, 0.14f, WHITE);
        }
    }
}

// ============================================================================
// GLEAMING STUDS, TUMBLING 3D BRICK DEBRIS & 3D VFX SYSTEM
// ============================================================================
void AdventureScene::DrawStudsAndDebris3D() const {
    // Gleaming Metallic Spinning LEGO Studs + soft shadow dots!
    for (const auto& s : world_.GetStuds()) {
        if (s.collected) continue;
        Color c = {210, 218, 232, 255};                     // Silver 10
        if (s.value >= 10000) c = {206, 92, 255, 255};      // Purple 10,000
        else if (s.value >= 1000) c = {56, 178, 255, 255};  // Blue 1,000
        else if (s.value >= 100) c = {255, 214, 48, 255};   // Gold 100

        DrawContactShadow({s.pos.x, 0.0f, s.pos.z}, 0.22f, 0.22f, 0.26f);

        pbr_.SetMaterial((s.value >= 1000) ? duel::DuelPBRRenderer::PresetEmissive(1.9f)
                                           : duel::DuelPBRRenderer::PresetMetal(0.12f, 0.98f));
        rlPushMatrix();
        rlTranslatef(s.pos.x, s.pos.y + std::sin(elapsedTime_ * 5.2f + s.pos.x) * 0.10f, s.pos.z);
        rlRotatef(elapsedTime_ * 155.0f + s.pos.x * 32.0f, 0.0f, 1.0f, 0.0f);
        DrawModelEx(unitCyl_, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 90.0f, {0.46f, 0.16f, 0.46f}, c);
        // Inner embossed LEGO stud lip!
        DrawModelEx(unitCyl_, {0.0f, 0.0f, 0.07f}, {1.0f, 0.0f, 0.0f}, 90.0f, {0.26f, 0.12f, 0.26f}, LightenColor(c, 28.0f));
        rlPopMatrix();
    }

    // Bursting Multi-Axis Tumbling 3D LEGO Brick Debris!
    pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.22f, 0.06f, 0.0f, 0.0f});
    for (const auto& d : world_.GetDebris()) {
        rlPushMatrix();
        rlTranslatef(d.pos.x, d.pos.y, d.pos.z);
        rlRotatef(d.rotY, 0.0f, 1.0f, 0.0f);
        rlRotatef(d.rotY * 0.7f, 1.0f, 0.0f, 0.0f);
        DrawBrick({0.0f, 0.0f, 0.0f}, 0.36f, 0.24f, 0.24f, BrickColorByIdx(d.colorIndex), 2, 1);
        rlPopMatrix();
    }
}

void AdventureScene::DrawVfx3D() const {
    // 1. Expanding 3D Shockwave & Build-Snap Rings
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
    for (const auto& r : vfxRings_) {
        float t = 1.0f - (r.life / std::max(0.01f, r.maxLife));
        float rad = r.radius + (r.maxRadius - r.radius) * (1.0f - (1.0f - t) * (1.0f - t));
        float alpha = std::clamp(1.0f - t, 0.0f, 1.0f);
        DrawSlimRing3D(r.pos, rad, r.thickness * (0.6f + alpha * 0.6f), r.thickness * 0.75f,
                       ColorAlpha(r.color, alpha * 0.90f), 28);
    }

    // 2. 3D VFX Particles (Dust puffs, sparks, embers, stars, brick chips!)
    duel::PBRMaterialParams matteDust{duel::PBRMaterialType::Standard, 0.86f, 0.0f, 0.0f, 0.0f};
    for (const auto& pt : vfxParticles_) {
        float frac = std::clamp(pt.life / std::max(0.01f, pt.maxLife), 0.0f, 1.0f);
        float sc = pt.size * (pt.shape == adventure::VfxShape::Dust ? (0.65f + (1.0f - frac) * 0.85f) : frac);
        if (sc <= 0.01f) continue;

        if (pt.emissive) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.3f));
        } else {
            pbr_.SetMaterial(matteDust);
        }
        Color col = ColorAlpha(pt.color, std::clamp(frac * 1.25f, 0.0f, 1.0f));

        if (pt.shape == adventure::VfxShape::BrickChip) {
            rlPushMatrix();
            rlTranslatef(pt.pos.x, pt.pos.y, pt.pos.z);
            rlRotatef(pt.rotDeg, 0.6f, 1.0f, 0.4f);
            DrawBoxLit({0.0f, 0.0f, 0.0f}, {sc * 1.6f, sc, sc}, col);
            rlPopMatrix();
        } else if (pt.shape == adventure::VfxShape::Star) {
            DrawSphereLit(pt.pos, sc * 0.95f, col);
            DrawBoxLit(pt.pos, {sc * 2.4f, sc * 0.45f, sc * 0.45f}, col, pt.rotDeg);
            DrawBoxLit(pt.pos, {sc * 0.45f, sc * 2.4f, sc * 0.45f}, col, pt.rotDeg);
        } else {
            DrawSphereLit(pt.pos, sc, col);
        }
    }
}

void AdventureScene::Draw3D(const InputManager& input) const {
    (void)input;
    if (!assetsLoaded_) return;

    DrawSkyBackdrop2D();

    duel::StageLightingRig rig = BuildStageLightingRig();
    pbr_.BeginStage(cam_, rig);
    pbr_.SetTime(elapsedTime_);
    pbr_.SetShadowPass(false);
    pbr_.SetImpactLight(dynamicLightPos_, dynamicLightCol_, dynamicLightIntensity_);

    BeginMode3D(cam_);
    DrawEnvironment3D();
    DrawPropsAndMechanisms3D();
    DrawBuilds3D();
    DrawEnemiesAndBoss3D();
    DrawMinifig(world_.GetPlayers()[0], playerAnim_[0]);
    DrawMinifig(world_.GetPlayers()[1], playerAnim_[1]);
    DrawStudsAndDebris3D();
    DrawVfx3D();
    EndMode3D();
}

} // namespace trp
