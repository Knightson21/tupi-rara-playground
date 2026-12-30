#include "scenes/DuelScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Customization.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "games/duel/DuelSDFSculpt.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace duel;

namespace {
    struct FightingStyleMeta {
        const char* shortName;
        const char* fullName;
        const char* tag;
        const char* summary;
    };

    const std::array<FightingStyleMeta, FIGHTER_COUNT> STYLE_META = {{
        {"PETIR",     "GAYA KARATE PETIR",  "KARATE",    "Pukulan Petir & Sapuan Bawah Kilat"},
        {"SAYAP JET", "GAYA SAYAP JET",     "CYBER JET", "Sayap Roket & Gergaji Energi Kembar"},
        {"TAEKWONDO", "GAYA TAEKWONDO",     "KICK RUSH", "Kombo 4 Tendangan Cepat & Tornado"},
        {"TINJU API", "GAYA TINJU API",     "POWER",     "Pukulan Api Berat & Bantingan Kuat"},
        {"BOXING",    "GAYA TINJU CEPAT",   "BOXING",    "Kombo 4 Pukulan Kilat & Hindar Lincah"},
        {"CAPOEIRA",  "GAYA CAPOEIRA",      "AKROBAT",   "Goyang Ginga & Tendangan Jungkir Balik"},
        {"GURUN",     "GAYA ELANG GURUN",   "ELANG",     "Seluncur Gurun & Tendangan Loncat"},
        {"MISTIS",    "GAYA CAKAR MISTIS",  "MISTIS",    "Cakar Energi Ungu & Gerak Laba-Laba"},
        {"SAMURAI",   "GAYA SAMURAI CAHAYA","SAMURAI",   "Pedang Energi & Putaran Baling-Baling"},
        {"KUNG FU",   "GAYA KUNG FU PHOENIX","KUNG FU",  "Kuda-Kuda Rendah & Jurus Bunga Badai"},
        {"NAGA",      "GAYA NAGA CEPAT",    "NAGA",      "4 Pukulan Naga & Tendangan Salto"},
        {"SAMBO",     "GAYA KOMANDO SAMBO", "SAMBO",     "Pukulan Terbang & Sapuan Taktis"},
        {"GULAT",     "GAYA PEGULAT JAGUAR","GULAT",     "Bantingan Gulat & Dropkick Terbang"},
        {"SAVATE",    "GAYA SAVATE ANGGUN", "SAVATE",    "Tendangan Elegan & Langkah Berputar"}
    }};

    const FightingStyleMeta& GetStyleMeta(FighterId id) {
        int idx = std::clamp(static_cast<int>(id), 0, FIGHTER_COUNT - 1);
        return STYLE_META[idx];
    }

    Vector3 Add3(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    Vector3 Sub3(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    Vector3 Scale3(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
    float Dot3(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    Vector3 Cross3(Vector3 a, Vector3 b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    float Len3(Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
    Vector3 Norm3(Vector3 v, Vector3 fallback) {
        float l = Len3(v);
        if (l < 0.0001f) return fallback;
        return {v.x / l, v.y / l, v.z / l};
    }

    // Analytical 2-bone IK solver so chibi elbows & knees bend smoothly!
    Vector3 SolveTwoBoneIK(Vector3 root, Vector3 target, Vector3 poleDir, float len1, float len2) {
        Vector3 toT = Sub3(target, root);
        float rawDist = Len3(toT);
        Vector3 dir = Norm3(toT, {0.0f, -1.0f, 0.0f});
        float maxReach = (len1 + len2) * 0.992f;
        float minReach = std::fabs(len1 - len2) + 0.03f;
        float d = std::clamp(rawDist, minReach, maxReach);

        float cosA = std::clamp((len1 * len1 + d * d - len2 * len2) / (2.0f * len1 * d), -1.0f, 1.0f);
        float along = cosA * len1;
        float perpDist = std::sqrt(std::max(0.0f, len1 * len1 - along * along));

        Vector3 bend = Sub3(poleDir, Scale3(dir, Dot3(poleDir, dir)));
        bend = Norm3(bend, {0.0f, 0.0f, 1.0f});
        return Add3(Add3(root, Scale3(dir, along)), Scale3(bend, perpDist));
    }

    Vector3 LocalToWorld(Vector3 origin, Vector3 fwd, Vector3 rgt, float f, float r, float u) {
        return {
            origin.x + fwd.x * f + rgt.x * r,
            origin.y + u,
            origin.z + fwd.z * f + rgt.z * r
        };
    }

    Vector3 LocalBasisToWorld(Vector3 origin, Vector3 fwd, Vector3 rgt, Vector3 up, float f, float r, float u) {
        return {
            origin.x + fwd.x * f + rgt.x * r + up.x * u,
            origin.y + fwd.y * f + rgt.y * r + up.y * u,
            origin.z + fwd.z * f + rgt.z * r + up.z * u
        };
    }

    // Helper for drawing crisp angled/beveled 2D quads (AAA fighting HUD bars & badges!)
    void DrawSlantedQuad(Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, Color cTop, Color cBot) {
        rlBegin(RL_TRIANGLES);
        // Triangle 1: tl -> bl -> br
        rlColor4ub(cTop.r, cTop.g, cTop.b, cTop.a); rlVertex2f(tl.x, tl.y);
        rlColor4ub(cBot.r, cBot.g, cBot.b, cBot.a); rlVertex2f(bl.x, bl.y);
        rlColor4ub(cBot.r, cBot.g, cBot.b, cBot.a); rlVertex2f(br.x, br.y);
        // Triangle 2: tl -> br -> tr
        rlColor4ub(cTop.r, cTop.g, cTop.b, cTop.a); rlVertex2f(tl.x, tl.y);
        rlColor4ub(cBot.r, cBot.g, cBot.b, cBot.a); rlVertex2f(br.x, br.y);
        rlColor4ub(cTop.r, cTop.g, cTop.b, cTop.a); rlVertex2f(tr.x, tr.y);
        rlEnd();
    }

    void DrawSlantedQuadH(Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, Color cLeft, Color cRight) {
        rlBegin(RL_TRIANGLES);
        rlColor4ub(cLeft.r, cLeft.g, cLeft.b, cLeft.a);   rlVertex2f(tl.x, tl.y);
        rlColor4ub(cLeft.r, cLeft.g, cLeft.b, cLeft.a);   rlVertex2f(bl.x, bl.y);
        rlColor4ub(cRight.r, cRight.g, cRight.b, cRight.a); rlVertex2f(br.x, br.y);
        rlColor4ub(cLeft.r, cLeft.g, cLeft.b, cLeft.a);   rlVertex2f(tl.x, tl.y);
        rlColor4ub(cRight.r, cRight.g, cRight.b, cRight.a); rlVertex2f(br.x, br.y);
        rlColor4ub(cRight.r, cRight.g, cRight.b, cRight.a); rlVertex2f(tr.x, tr.y);
        rlEnd();
    }
}

DuelScene::DuelScene() {
    Init3DResources();
    Reset();
}

DuelScene::~DuelScene() {
    Unload3DResources();
}

static Mesh GenTaperedFrustumMesh(float rBottom, float rTop, int slices) {
    Mesh mesh{};
    mesh.triangleCount = slices * 2;
    mesh.vertexCount = mesh.triangleCount * 3;
    mesh.vertices  = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3) * sizeof(float)));
    mesh.normals   = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3) * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 2) * sizeof(float)));

    float dr = rBottom - rTop;
    float invN = 1.0f / std::sqrt(1.0f + dr * dr);
    float ny = dr * invN;

    int vIdx = 0;
    int tIdx = 0;
    auto pushV = [&](float vx, float vy, float vz, float nx, float nvy, float nz, float u, float v) {
        mesh.vertices[vIdx]     = vx;
        mesh.vertices[vIdx + 1] = vy;
        mesh.vertices[vIdx + 2] = vz;
        mesh.normals[vIdx]      = nx;
        mesh.normals[vIdx + 1]  = nvy;
        mesh.normals[vIdx + 2]  = nz;
        mesh.texcoords[tIdx]    = u;
        mesh.texcoords[tIdx + 1] = v;
        vIdx += 3;
        tIdx += 2;
    };

    for (int i = 0; i < slices; ++i) {
        float u0 = static_cast<float>(i) / static_cast<float>(slices);
        float u1 = static_cast<float>(i + 1) / static_cast<float>(slices);
        float a0 = u0 * 2.0f * PI;
        float a1 = u1 * 2.0f * PI;
        float c0 = std::cos(a0), s0 = std::sin(a0);
        float c1 = std::cos(a1), s1 = std::sin(a1);

        // CCW outward winding (+X to -Z around +Y)
        float n0x = c0 * invN, n0z = -s0 * invN;
        float n1x = c1 * invN, n1z = -s1 * invN;

        pushV(c0 * rBottom, 0.0f, -s0 * rBottom, n0x, ny, n0z, u0, 0.0f);
        pushV(c1 * rBottom, 0.0f, -s1 * rBottom, n1x, ny, n1z, u1, 0.0f);
        pushV(c1 * rTop,    1.0f, -s1 * rTop,    n1x, ny, n1z, u1, 1.0f);

        pushV(c0 * rBottom, 0.0f, -s0 * rBottom, n0x, ny, n0z, u0, 0.0f);
        pushV(c1 * rTop,    1.0f, -s1 * rTop,    n1x, ny, n1z, u1, 1.0f);
        pushV(c0 * rTop,    1.0f, -s0 * rTop,    n0x, ny, n0z, u0, 1.0f);
    }
    UploadMesh(&mesh, false);
    return mesh;
}

void DuelScene::Init3DResources() {
    if (resourcesReady_) return;
    pbr_.Init();
    arenaRenderer_.Init(pbr_);
    sphereModel_ = LoadModelFromMesh(GenMeshSphere(1.0f, 32, 24));
    cylModel_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 28));
    taperedLimbModel_ = LoadModelFromMesh(GenTaperedFrustumMesh(1.0f, 0.87f, 28));
    boxModel_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    coneModel_ = LoadModelFromMesh(GenMeshCone(1.0f, 1.0f, 28));
    // Bake 2D-to-3D SDF clay sculpts for Tupi (Squirrel) & Rara (Bunny)!
    tupiHeadModel_ = LoadModelFromMesh(SculptTupiHeadMesh());
    tupiTailModel_ = LoadModelFromMesh(SculptTupiTailMesh());
    raraHeadModel_ = LoadModelFromMesh(SculptRaraHeadMesh());
    raraEarModel_  = LoadModelFromMesh(SculptRaraEarMesh());
    // Bake custom Hard-Surface & Hybrid 3D Equipment & Accessories Library!
    gear_.katanaBlade = LoadModelFromMesh(BuildKatanaBladeMesh());
    gear_.katanaSaya  = LoadModelFromMesh(BuildKatanaSayaMesh());
    gear_.wingFeather = LoadModelFromMesh(BuildWingFeatherMesh());
    gear_.chainsawBar = LoadModelFromMesh(BuildChainsawBarMesh());
    gear_.mysticClaw  = LoadModelFromMesh(BuildMysticClawMesh());
    gear_.pleatedCape = LoadModelFromMesh(BuildPleatedCapeMesh());
    gear_.samuraiSode = LoadModelFromMesh(BuildSamuraiSodeMesh());
    gear_.sculptedHat = LoadModelFromMesh(BuildSculptedHatMesh());
    defaultShader_ = sphereModel_.materials[0].shader;
    if (pbr_.IsReady()) {
        Shader pbrSh = pbr_.GetShader();
        sphereModel_.materials[0].shader = pbrSh;
        cylModel_.materials[0].shader = pbrSh;
        taperedLimbModel_.materials[0].shader = pbrSh;
        boxModel_.materials[0].shader = pbrSh;
        coneModel_.materials[0].shader = pbrSh;
        tupiHeadModel_.materials[0].shader = pbrSh;
        tupiTailModel_.materials[0].shader = pbrSh;
        raraHeadModel_.materials[0].shader = pbrSh;
        raraEarModel_.materials[0].shader  = pbrSh;
        gear_.katanaBlade.materials[0].shader = pbrSh;
        gear_.katanaSaya.materials[0].shader  = pbrSh;
        gear_.wingFeather.materials[0].shader = pbrSh;
        gear_.chainsawBar.materials[0].shader = pbrSh;
        gear_.mysticClaw.materials[0].shader  = pbrSh;
        gear_.pleatedCape.materials[0].shader = pbrSh;
        gear_.samuraiSode.materials[0].shader = pbrSh;
        gear_.sculptedHat.materials[0].shader = pbrSh;
    }
    resourcesReady_ = true;
}

void DuelScene::Unload3DResources() {
    if (!resourcesReady_) return;
    if (IsWindowReady()) {
        sphereModel_.materials[0].shader = defaultShader_;
        cylModel_.materials[0].shader = defaultShader_;
        taperedLimbModel_.materials[0].shader = defaultShader_;
        boxModel_.materials[0].shader = defaultShader_;
        coneModel_.materials[0].shader = defaultShader_;
        tupiHeadModel_.materials[0].shader = defaultShader_;
        tupiTailModel_.materials[0].shader = defaultShader_;
        raraHeadModel_.materials[0].shader = defaultShader_;
        raraEarModel_.materials[0].shader  = defaultShader_;
        gear_.katanaBlade.materials[0].shader = defaultShader_;
        gear_.katanaSaya.materials[0].shader  = defaultShader_;
        gear_.wingFeather.materials[0].shader = defaultShader_;
        gear_.chainsawBar.materials[0].shader = defaultShader_;
        gear_.mysticClaw.materials[0].shader  = defaultShader_;
        gear_.pleatedCape.materials[0].shader = defaultShader_;
        gear_.samuraiSode.materials[0].shader = defaultShader_;
        gear_.sculptedHat.materials[0].shader = defaultShader_;
        UnloadModel(sphereModel_);
        UnloadModel(cylModel_);
        UnloadModel(taperedLimbModel_);
        UnloadModel(boxModel_);
        UnloadModel(coneModel_);
        UnloadModel(tupiHeadModel_);
        UnloadModel(tupiTailModel_);
        UnloadModel(raraHeadModel_);
        UnloadModel(raraEarModel_);
        UnloadModel(gear_.katanaBlade);
        UnloadModel(gear_.katanaSaya);
        UnloadModel(gear_.wingFeather);
        UnloadModel(gear_.chainsawBar);
        UnloadModel(gear_.mysticClaw);
        UnloadModel(gear_.pleatedCape);
        UnloadModel(gear_.samuraiSode);
        UnloadModel(gear_.sculptedHat);
        arenaRenderer_.Unload();
        pbr_.Unload();
    }
    resourcesReady_ = false;
}

void DuelScene::DrawSculptedModelEx(const Model& model, Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                                    Vector3 scaleXYZ, Color tint) const {
    if (!resourcesReady_) return;
    // Right-handed local basis: X=fwd, Y=up, Z=rgt (matches DuelSDFSculpt & DuelGearMesh coordinates!)
    float mat[16] = {
        fwd.x * scaleXYZ.x, fwd.y * scaleXYZ.x, fwd.z * scaleXYZ.x, 0.0f,
        up.x  * scaleXYZ.y, up.y  * scaleXYZ.y, up.z  * scaleXYZ.y, 0.0f,
        rgt.x * scaleXYZ.z, rgt.y * scaleXYZ.z, rgt.z * scaleXYZ.z, 0.0f,
        pos.x,              pos.y,              pos.z,              1.0f
    };
    rlPushMatrix();
    rlMultMatrixf(mat);
    DrawModel(model, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    rlPopMatrix();
}

void DuelScene::DrawSculptedModel(const Model& model, Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                                  float scale, Color tint) const {
    DrawSculptedModelEx(model, pos, fwd, rgt, up, {scale, scale, scale}, tint);
}

void DuelScene::DrawLitSphere(Vector3 pos, float radius, Color col) const {
    if (!resourcesReady_) {
        DrawSphere(pos, radius, col);
        return;
    }
    DrawModelEx(sphereModel_, pos, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, radius, radius}, col);
}

void DuelScene::DrawLitEllipsoid(Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                                 float scaleF, float scaleR, float scaleU, Color col) const {
    if (!resourcesReady_) {
        DrawSphere(pos, (scaleF + scaleR + scaleU) / 3.0f, col);
        return;
    }
    // Right-handed OpenGL column-major 4x4 matrix: X=fwd, Y=up, Z=rgt (Cross(fwd, up) = +rgt, det = +1!)
    float mat[16] = {
        fwd.x * scaleF, fwd.y * scaleF, fwd.z * scaleF, 0.0f,
        up.x  * scaleU, up.y  * scaleU, up.z  * scaleU, 0.0f,
        rgt.x * scaleR, rgt.y * scaleR, rgt.z * scaleR, 0.0f,
        pos.x,          pos.y,          pos.z,          1.0f
    };
    rlPushMatrix();
    rlMultMatrixf(mat);
    DrawModel(sphereModel_, {0.0f, 0.0f, 0.0f}, 1.0f, col);
    rlPopMatrix();
}

void DuelScene::DrawLitBox(Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                           float scaleF, float scaleR, float scaleU, Color col) const {
    if (!resourcesReady_) {
        DrawCube(pos, scaleF, scaleU, scaleR, col);
        return;
    }
    float mat[16] = {
        fwd.x * scaleF, fwd.y * scaleF, fwd.z * scaleF, 0.0f,
        up.x  * scaleU, up.y  * scaleU, up.z  * scaleU, 0.0f,
        rgt.x * scaleR, rgt.y * scaleR, rgt.z * scaleR, 0.0f,
        pos.x,          pos.y,          pos.z,          1.0f
    };
    rlPushMatrix();
    rlMultMatrixf(mat);
    DrawModel(boxModel_, {0.0f, 0.0f, 0.0f}, 1.0f, col);
    rlPopMatrix();
}

void DuelScene::DrawLitCone(Vector3 basePos, Vector3 fwd, Vector3 rgt, Vector3 up,
                            float radius, float height, Color col) const {
    if (!resourcesReady_) {
        DrawCylinderEx(basePos, Add3(basePos, Scale3(up, height)), radius, 0.01f, 16, col);
        return;
    }
    float mat[16] = {
        fwd.x * radius, fwd.y * radius, fwd.z * radius, 0.0f,
        up.x  * height, up.y  * height, up.z  * height, 0.0f,
        rgt.x * radius, rgt.y * radius, rgt.z * radius, 0.0f,
        basePos.x,      basePos.y,      basePos.z,      1.0f
    };
    rlPushMatrix();
    rlMultMatrixf(mat);
    DrawModel(coneModel_, {0.0f, 0.0f, 0.0f}, 1.0f, col);
    rlPopMatrix();
}

void DuelScene::DrawLitCylinder(Vector3 basePos, float radius, float height, Color col) const {
    if (!resourcesReady_) {
        DrawCylinder(basePos, radius, radius, height, 16, col);
        return;
    }
    DrawModelEx(cylModel_, basePos, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, height, radius}, col);
}

void DuelScene::DrawSlimRing3D(Vector3 pos, Vector3 normal, float radius, float tubeWidth, Color col, int segs) const {
    if (radius <= 0.01f || segs < 6) return;
    Vector3 n = Norm3(normal, {0.0f, 1.0f, 0.0f});
    Vector3 ref = (std::fabs(n.y) < 0.92f) ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{1.0f, 0.0f, 0.0f};
    Vector3 u = Norm3(Cross3(ref, n), {1.0f, 0.0f, 0.0f});
    Vector3 v = Norm3(Cross3(n, u), {0.0f, 0.0f, 1.0f});
    float segLen = (2.0f * PI * radius / static_cast<float>(segs)) * 1.14f;
    for (int i = 0; i < segs; ++i) {
        float ang = static_cast<float>(i) * (2.0f * PI / static_cast<float>(segs));
        float ca = std::cos(ang), sa = std::sin(ang);
        Vector3 radial = Add3(Scale3(u, ca), Scale3(v, sa));
        Vector3 tangent = Add3(Scale3(u, -sa), Scale3(v, ca));
        Vector3 segPos = Add3(pos, Scale3(radial, radius));
        DrawLitBox(segPos, radial, tangent, n, tubeWidth, segLen, tubeWidth * 0.72f, col);
    }
}

void DuelScene::DrawLitLimb(Vector3 a, Vector3 b, float radius, Color col) const {
    if (!resourcesReady_) {
        DrawCylinderEx(a, b, radius, radius, 12, col);
        return;
    }
    Vector3 d = Sub3(b, a);
    float len = Len3(d);
    if (len < 0.001f) return;

    Vector3 dir = Scale3(d, 1.0f / len);
    Vector3 axis{dir.z, 0.0f, -dir.x};
    float axisLen = std::sqrt(axis.x * axis.x + axis.z * axis.z);
    float angleDeg = std::acos(std::clamp(dir.y, -1.0f, 1.0f)) * RAD2DEG;
    if (axisLen < 0.0005f) {
        axis = {1.0f, 0.0f, 0.0f};
        angleDeg = (dir.y >= 0.0f) ? 0.0f : 180.0f;
    } else {
        axis.x /= axisLen;
        axis.z /= axisLen;
    }
    DrawModelEx(cylModel_, a, axis, angleDeg, {radius, len, radius}, col);
}

void DuelScene::DrawHumanLimb(Vector3 a, Vector3 b, float rA, float rB, Color col) const {
    // Glass-smooth capless tapered frustum + exact tangent joint spheres (zero seams, zero bumps!)
    if (rB > rA) {
        std::swap(a, b);
        std::swap(rA, rB);
    }
    Vector3 d = Sub3(b, a);
    float len = Len3(d);
    if (len >= 0.004f) {
        if (!resourcesReady_) {
            DrawCylinderEx(a, b, rA, rB, 16, col);
        } else {
            Vector3 dir{d.x / len, d.y / len, d.z / len};
            Vector3 axis{dir.z, 0.0f, -dir.x};
            float axisLen = std::sqrt(axis.x * axis.x + axis.z * axis.z);
            float angleDeg = std::acos(std::clamp(dir.y, -1.0f, 1.0f)) * RAD2DEG;
            if (axisLen < 0.0005f) {
                axis = {1.0f, 0.0f, 0.0f};
                angleDeg = (dir.y >= 0.0f) ? 0.0f : 180.0f;
            } else {
                axis.x /= axisLen;
                axis.z /= axisLen;
            }
            DrawModelEx(taperedLimbModel_, a, axis, angleDeg, {rA, len, rA}, col);
        }
    }
    DrawLitSphere(a, rA, col);
    DrawLitSphere(b, std::max(rB, rA * 0.87f), col);
}

void DuelScene::DrawOrganicBone(Vector3 a, Vector3 b, float thickness, Color col) const {
    Vector3 d = Sub3(b, a);
    float len = Len3(d);
    if (len < 0.004f) return;
    Vector3 up = Scale3(d, 1.0f / len);
    Vector3 ref = (std::fabs(up.y) < 0.92f) ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{1.0f, 0.0f, 0.0f};
    Vector3 rgt = Norm3(Cross3(ref, up), {0.0f, 0.0f, 1.0f});
    Vector3 fwd = Norm3(Cross3(up, rgt), {1.0f, 0.0f, 0.0f});
    Vector3 mid = Scale3(Add3(a, b), 0.5f);
    DrawLitEllipsoid(mid, fwd, rgt, up, thickness, thickness, len * 0.54f, col);
}

void DuelScene::OnEnter(SceneManager& manager) {
    (void)manager;
    phase_ = DuelPhase::CharacterSelect;
    selectReady_ = {false, false};
    selectLockDelay_ = 0.0f;
    inputGuard_ = 0.30f;
    demoActionFreeze_ = false;
    sparks3d_.clear();
    shockRings3d_.clear();
    flashes3d_.clear();
    callouts_.clear();
    particles_.Clear();
}

void DuelScene::Reset() {
    if (phase_ == DuelPhase::Fighting) {
        StartFightWithSelectedFighters();
    } else {
        selectIndex_ = {0, 1}; // Karate Petir vs Sayap Jet!
        mokujinMode_ = {false, false};
        selectReady_ = {false, false};
        selectLockDelay_ = 0.0f;
        inputGuard_ = 0.30f;
        demoActionFreeze_ = false;
    }
}

void DuelScene::StartFightWithSelectedFighters() {
    phase_ = DuelPhase::Fighting;
    sim_.SetArena(selectedArena_);
    sim_.SetFighterSelection(static_cast<FighterId>(selectIndex_[0]),
                             static_cast<FighterId>(selectIndex_[1]));
    unsigned int seed = static_cast<unsigned int>(visualTime_ * 1000.0f) ^
                        static_cast<unsigned int>(GetRandomValue(1, 999999));
    sim_.SetMokujinMode(mokujinMode_[0], mokujinMode_[1], seed);
    if (mokujinMode_[0] || mokujinMode_[1]) {
        sim_.ResetMatch();
    }
    lastObservedRound_ = sim_.GetRoundNumber();
    animControllers_[0].Reset(sim_.GetFighter(PlayerId::Tupi));
    animControllers_[1].Reset(sim_.GetFighter(PlayerId::Rara));
    particles_.Clear();
    sparks3d_.clear();
    dust3d_.clear();
    trails3d_.clear();
    shockRings3d_.clear();
    flashes3d_.clear();
    prevTrailValid_.fill(false);
    callouts_.clear();
    if (mokujinMode_[0]) {
        std::string txt = std::string("MOKUJIN: ") + GetStyleMeta(sim_.GetFighter(PlayerId::Tupi).fighter).shortName + "!";
        callouts_.push_back({txt, Palette::TUPI_SECONDARY, -1, 1.45f, 1.45f});
    }
    if (mokujinMode_[1]) {
        std::string txt = std::string("MOKUJIN: ") + GetStyleMeta(sim_.GetFighter(PlayerId::Rara).fighter).shortName + "!";
        callouts_.push_back({txt, Palette::RARA_SECONDARY, +1, 1.45f, 1.45f});
    }
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    confettiTimer_ = 0.0f;
    inputGuard_ = 0.35f;
    demoActionFreeze_ = false;
    resultRecorded_ = false;
    endSelection_ = 0;
    camPos_ = {0.0f, 1.98f, 5.75f};
    camTarget_ = {0.0f, 0.84f, 0.0f};
}

void DuelScene::QuickStartFight(duel::ArenaTheme arena, bool demoRage,
                                duel::FighterId p1, duel::FighterId p2, bool demoAction,
                                duel::MoveId p1DemoMove, duel::MoveId p2DemoMove) {
    selectedArena_ = arena;
    selectIndex_[0] = static_cast<int>(p1);
    selectIndex_[1] = static_cast<int>(p2);
    mokujinMode_ = {false, false};
    StartFightWithSelectedFighters();
    inputGuard_ = 0.0f;
    demoActionFreeze_ = demoAction;

    if (demoRage) {
        auto& f0 = sim_.GetFighterMutable(PlayerId::Tupi);
        f0.hp = f0.maxHp * 0.24f;
        f0.trailHp = f0.maxHp * 0.44f;
        f0.trailHoldTimer = 1.2f;
    }

    if (demoAction) {
        auto& f0 = sim_.GetFighterMutable(PlayerId::Tupi);
        auto& f1 = sim_.GetFighterMutable(PlayerId::Rara);
        f0.pos = {-0.98f, 0.0f, 0.0f};
        f1.pos = {+0.98f, 0.0f, 0.0f};
        f0.facingYaw = 0.0f;
        f1.facingYaw = PI;
        f0.hp = f0.maxHp * (demoRage ? 0.24f : 0.78f);
        f0.trailHp = f0.maxHp * (demoRage ? 0.44f : 0.90f);
        f0.trailHoldTimer = 2.0f;
        f1.hp = f1.maxHp * 0.68f;
        f1.trailHp = f1.maxHp * 0.85f;
        f1.trailHoldTimer = 2.0f;

        if (p1DemoMove != MoveId::None) {
            f0.state = FighterActionState::Attacking;
            f0.currentMove = DuelSimulation::GetMove(f0.fighter, p1DemoMove);
            f0.moveTimer = f0.currentMove.startup + f0.currentMove.active * 0.45f;
        }
        f0.comboHits = 3;
        f0.comboDamage = 41;
        f0.comboDisplayTimer = 2.0f;

        if (p2DemoMove != MoveId::None) {
            f1.state = FighterActionState::Attacking;
            f1.currentMove = DuelSimulation::GetMove(f1.fighter, p2DemoMove);
            f1.moveTimer = f1.currentMove.startup + f1.currentMove.active * 0.45f;
        }

        animControllers_[0].SnapToState(f0, false);
        animControllers_[1].SnapToState(f1, false);

        // Seed expressive Combat VFX at Chibi clash height!
        for (int k = 0; k < 6; ++k) {
            float u0 = static_cast<float>(k) / 6.0f;
            float u1 = static_cast<float>(k + 1) / 6.0f;
            float a0 = -0.95f + u0 * 1.45f;
            float a1 = -0.95f + u1 * 1.45f;
            MotionTrailQuad q{};
            q.tipA  = {-0.48f + std::cos(a0) * 0.50f, 0.88f + std::sin(a0) * 0.44f, 0.06f};
            q.baseA = {-0.48f + std::cos(a0) * 0.26f, 0.84f + std::sin(a0) * 0.22f, 0.06f};
            q.tipB  = {-0.48f + std::cos(a1) * 0.50f, 0.88f + std::sin(a1) * 0.44f, 0.06f};
            q.baseB = {-0.48f + std::cos(a1) * 0.26f, 0.84f + std::sin(a1) * 0.22f, 0.06f};
            q.color = {92, 224, 255, 255};
            q.maxLife = 0.22f;
            q.life = q.maxLife * (0.35f + 0.65f * u1);
            trails3d_.push_back(q);
        }
        for (int k = 0; k < 14; ++k) {
            float ang = static_cast<float>(k) * (2.0f * PI / 14.0f) + 0.25f;
            Spark3D sp{};
            sp.pos = {-0.04f, 0.94f, 0.08f};
            sp.vel = {std::cos(ang) * 4.8f, std::sin(ang) * 4.0f, std::sin(ang * 2.0f) * 2.0f};
            sp.color = (k % 2 == 0) ? Color{255, 232, 128, 255} : Color{98, 230, 255, 255};
            sp.radius = 0.048f;
            sp.streakLen = 0.30f;
            sp.maxLife = 0.32f;
            sp.life = 0.25f;
            sparks3d_.push_back(sp);
        }
        // Seed dual HDR expanding shockwave rings + starburst flash for crisp clash punch!
        {
            ShockRing3D r1{};
            r1.pos = {-0.04f, 0.94f, 0.08f};
            r1.normal = Norm3({0.25f, 0.08f, 0.96f}, {0.0f, 0.0f, 1.0f});
            r1.startRadius = 0.14f;
            r1.maxRadius = 0.78f;
            r1.tubeWidth = 0.038f;
            r1.color = {96, 232, 255, 255};
            r1.maxLife = 0.28f;
            r1.life = 0.16f;
            shockRings3d_.push_back(r1);

            ShockRing3D r2{};
            r2.pos = {-0.04f, 0.94f, 0.08f};
            r2.normal = Norm3({0.92f, 0.12f, 0.36f}, {1.0f, 0.0f, 0.0f});
            r2.startRadius = 0.10f;
            r2.maxRadius = 0.62f;
            r2.tubeWidth = 0.030f;
            r2.color = {255, 224, 118, 255};
            r2.maxLife = 0.24f;
            r2.life = 0.14f;
            shockRings3d_.push_back(r2);

            ImpactFlash3D fl{};
            fl.pos = {-0.04f, 0.94f, 0.08f};
            fl.coreColor = {255, 252, 238, 255};
            fl.rayColor = {104, 234, 255, 255};
            fl.maxScale = 0.56f;
            fl.rotDeg = 24.0f;
            fl.maxLife = 0.16f;
            fl.life = 0.11f;
            flashes3d_.push_back(fl);
        }
        SpawnGroundDust({-0.98f, 0.05f, 0.0f}, 6, 1.6f, 0.13f, {236, 214, 178, 255});
        SpawnGroundDust({+0.98f, 0.05f, 0.0f}, 5, 1.5f, 0.12f, {236, 214, 178, 255});

        camPos_ = {0.0f, 1.88f, 5.10f};
        camTarget_ = {0.0f, 0.80f, 0.0f};
    }
}

void DuelScene::QuickStartInspect(FighterId fighter) {
    Reset();
    phase_ = DuelPhase::Inspection;
    inspectFighter_ = fighter;
    demoActionFreeze_ = true;
}

void DuelScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    particles_.Update(dt);

    if (phase_ == DuelPhase::Inspection) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            phase_ = DuelPhase::CharacterSelect;
            demoActionFreeze_ = false;
        }
        return;
    }

    if (demoActionFreeze_) {
        return;
    }

    for (auto it = sparks3d_.begin(); it != sparks3d_.end();) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;
        it->pos.z += it->vel.z * dt;
        it->vel.y -= 9.8f * dt;
        if (it->life <= 0.0f) it = sparks3d_.erase(it);
        else ++it;
    }

    for (auto it = dust3d_.begin(); it != dust3d_.end();) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;
        it->pos.z += it->vel.z * dt;
        it->vel.x *= (1.0f - std::min(1.0f, dt * 3.8f));
        it->vel.z *= (1.0f - std::min(1.0f, dt * 3.8f));
        it->radius += it->growRate * dt;
        if (it->life <= 0.0f) it = dust3d_.erase(it);
        else ++it;
    }

    for (auto it = trails3d_.begin(); it != trails3d_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) it = trails3d_.erase(it);
        else ++it;
    }

    for (auto it = shockRings3d_.begin(); it != shockRings3d_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) it = shockRings3d_.erase(it);
        else ++it;
    }

    for (auto it = flashes3d_.begin(); it != flashes3d_.end();) {
        it->life -= dt;
        it->rotDeg += dt * 320.0f;
        if (it->life <= 0.0f) it = flashes3d_.erase(it);
        else ++it;
    }

    for (auto it = callouts_.begin(); it != callouts_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) it = callouts_.erase(it);
        else ++it;
    }

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    if (phase_ == DuelPhase::CharacterSelect) {
        UpdateCharacterSelect(dt, input, manager);
        return;
    }

    if (sim_.IsMatchOver()) {
        if (!resultRecorded_) {
            manager.RecordDuelWin(sim_.GetMatchWinner());
            resultRecorded_ = true;
            inputGuard_ = 0.40f;
        }
        for (int p = 0; p < PLAYER_COUNT; ++p) {
            PlayerId pid = static_cast<PlayerId>(p);
            animControllers_[p].Update(dt, sim_.GetFighter(pid), 0.0f, true,
                                       sim_.GetMatchWinner() == pid, false, false);
        }
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 110.0f};
            particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
            confettiTimer_ = 0.22f;
        }
        UpdateEndMenu(input, manager);
        return;
    }

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        DuelCommand cmd;
        cmd.moveX = s.move.x;
        cmd.sidestepUp = s.upPressed || s.l1Pressed;
        cmd.crouchHeld = (s.move.y > 0.48f);

        // Authentic PlayStation layout: [Kotak]/[Segitiga] = Pukul, [X]/[Bulat] = Tendang, R1 / P+K = Banting / Rage Art!
        bool psPunchPressed = s.psSquarePressed || s.psTrianglePressed;
        bool psPunchDown    = s.psSquareDown    || s.psTriangleDown;
        bool psKickPressed  = s.psCrossPressed  || s.psCirclePressed;
        bool psKickDown     = s.psCrossDown     || s.psCircleDown;
        bool psThrow        = s.r1Pressed || (psPunchPressed && psKickDown) || (psKickPressed && psPunchDown);

        // Keyboard fallback preserved 100%: F/K = Pukul, G/L = Tendang, F+G / K+L = Banting / Rage Art
        bool kbThrow = (s.kbAction1Pressed && s.kbAction2Down) || (s.kbAction2Pressed && s.kbAction1Down);

        if (psThrow || kbThrow) {
            cmd.throwPressed = true;
        } else {
            cmd.punchPressed = psPunchPressed || s.kbAction1Pressed;
            cmd.kickPressed  = psKickPressed  || s.kbAction2Pressed;
        }
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Detect round transition for Mokujin style roll announcements!
    if (sim_.GetRoundNumber() != lastObservedRound_) {
        lastObservedRound_ = sim_.GetRoundNumber();
        animControllers_[0].Reset(sim_.GetFighter(PlayerId::Tupi));
        animControllers_[1].Reset(sim_.GetFighter(PlayerId::Rara));
        prevTrailValid_.fill(false);
        if (mokujinMode_[0]) {
            std::string txt = std::string("MOKUJIN: ") + GetStyleMeta(sim_.GetFighter(PlayerId::Tupi).fighter).shortName + "!";
            callouts_.push_back({txt, Palette::TUPI_SECONDARY, -1, 1.55f, 1.55f});
        }
        if (mokujinMode_[1]) {
            std::string txt = std::string("MOKUJIN: ") + GetStyleMeta(sim_.GetFighter(PlayerId::Rara).fighter).shortName + "!";
            callouts_.push_back({txt, Palette::RARA_SECONDARY, +1, 1.55f, 1.55f});
        }
    }

    // Update modular Animation Controllers (layered crossfading, hit-stop sync, spring secondary motion!)
    bool inHitStop = (sim_.GetHitstopTimer() > 0.0f);
    Color stageDustCol = (sim_.GetArena() == ArenaTheme::AtapKastil)
        ? Color{176, 186, 206, 255}
        : Color{234, 212, 174, 255};
    for (int p = 0; p < PLAYER_COUNT; ++p) {
        PlayerId pid = static_cast<PlayerId>(p);
        const auto& f = sim_.GetFighter(pid);
        animControllers_[p].Update(dt, f, sim_.GetRoundBannerTimer(), sim_.IsMatchOver(),
                                   sim_.GetMatchWinner() == pid, inHitStop, false);
        for (const auto& aev : animControllers_[p].GetFrameEvents()) {
            if (aev.type == AnimEventType::Footstep) {
                SpawnGroundDust({f.pos.x, 0.05f, f.pos.z}, 3, 1.1f, 0.08f, stageDustCol);
            } else if (aev.type == AnimEventType::SweepDust) {
                SpawnGroundDust({f.pos.x, 0.05f, f.pos.z}, 8, 2.4f, 0.13f, stageDustCol);
            } else if (aev.type == AnimEventType::GroundSlamImpact) {
                SpawnGroundDust({f.pos.x, 0.06f, f.pos.z}, 12, 3.2f, 0.16f, stageDustCol);
                shakeTimer_ = std::max(shakeTimer_, 0.14f);
                shakeIntensity_ = std::max(shakeIntensity_, 0.16f);
            } else if (aev.type == AnimEventType::WingJetBurst) {
                SpawnGroundDust({f.pos.x, 0.30f, f.pos.z}, 6, 2.2f, 0.10f, {118, 232, 255, 255});
            }
        }
    }

    // Smooth dynamic 3D side-orbiting camera framed for Chibi Tupi & Rara!
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    Vector3 mid{
        (f0.pos.x + f1.pos.x) * 0.5f,
        0.82f + (f0.pos.y + f1.pos.y) * 0.35f,
        (f0.pos.z + f1.pos.z) * 0.5f
    };
    float sep = std::sqrt((f1.pos.x - f0.pos.x) * (f1.pos.x - f0.pos.x) +
                          (f1.pos.z - f0.pos.z) * (f1.pos.z - f0.pos.z));
    float camDist = std::clamp(4.25f + sep * 0.65f, 4.75f, 7.65f);
    float camYaw = sim_.GetArenaCameraYaw();
    Vector3 sideDir{-std::sin(camYaw), 0.0f, std::cos(camYaw)};

    Vector3 desiredPos{
        mid.x + sideDir.x * camDist,
        1.92f + sep * 0.09f,
        mid.z + sideDir.z * camDist
    };

    float smooth = std::min(1.0f, dt * 8.5f);
    camPos_.x += (desiredPos.x - camPos_.x) * smooth;
    camPos_.y += (desiredPos.y - camPos_.y) * smooth;
    camPos_.z += (desiredPos.z - camPos_.z) * smooth;
    camTarget_.x += (mid.x - camTarget_.x) * smooth;
    camTarget_.y += (mid.y - camTarget_.y) * smooth;
    camTarget_.z += (mid.z - camTarget_.z) * smooth;
}

void DuelScene::UpdateCharacterSelect(float dt, const InputManager& input, SceneManager& manager) {
    // Allow locked player to unready with [Bulat]/Circle or Aksi 2 before backing out to Hub
    bool anyUnready = false;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& s = input.GetState(static_cast<PlayerId>(i));
        if (selectReady_[i] && (s.psCirclePressed || s.action2Pressed)) {
            selectReady_[i] = false;
            selectLockDelay_ = 0.0f;
            anyUnready = true;
            AudioManager::PlaySfx(SfxType::UiBack);
        }
    }
    if (!anyUnready && (input.IsAnyPausePressed() || input.IsAnyCancelPressed())) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    if (selectReady_[0] && selectReady_[1]) {
        selectLockDelay_ += dt;
        if (selectLockDelay_ >= 0.65f) {
            StartFightWithSelectedFighters();
        }
        return;
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& s = input.GetState(static_cast<PlayerId>(i));
        if (!selectReady_[i]) {
            int col = selectIndex_[i] % 7;
            int row = selectIndex_[i] / 7;
            if (s.leftPressed) {
                col = (col + 6) % 7;
                selectIndex_[i] = row * 7 + col;
                mokujinMode_[i] = false;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.rightPressed) {
                col = (col + 1) % 7;
                selectIndex_[i] = row * 7 + col;
                mokujinMode_[i] = false;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.upPressed || s.downPressed) {
                row = 1 - row;
                selectIndex_[i] = row * 7 + col;
                mokujinMode_[i] = false;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            // Toggle Mokujin Mode (Acak Gaya Tiap Ronde!) with Action 2 (G / L / [Kotak])!
            if (s.action2Pressed) {
                mokujinMode_[i] = !mokujinMode_[i];
                AudioManager::PlaySfx(SfxType::UiConfirm);
            }
            // Toggle Costume Source (Rumah Tupi & Rara vs Seragam Gaya!) with R/U or [Segitiga]!
            bool costumeToggle = s.psTrianglePressed || ((i == 0) ? IsKeyPressed(KEY_R) : IsKeyPressed(KEY_U));
            if (costumeToggle) {
                useWardrobeCostume_[i] = !useWardrobeCostume_[i];
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.action1Pressed) {
                selectReady_[i] = true;
                AudioManager::PlaySfx(SfxType::UiConfirm);
            }
        }
    }

    // Mouse click support on 14-style 7x2 roster grid!
    float slotW = 68.0f;
    float slotH = 82.0f;
    float gapX = 5.0f;
    float gapY = 8.0f;
    float gridW = 7.0f * slotW + 6.0f * gapX;
    float gridX = (SCREEN_WIDTH - gridW) * 0.5f;
    float gridY = 492.0f;
    for (int m = 0; m < FIGHTER_COUNT; ++m) {
        int col = m % 7;
        int row = m / 7;
        Rectangle slot{gridX + col * (slotW + gapX), gridY + row * (slotH + gapY), slotW, slotH};
        if (input.IsMouseClicked(slot)) {
            int targetP = !selectReady_[0] ? 0 : (!selectReady_[1] ? 1 : -1);
            if (targetP >= 0) {
                selectIndex_[targetP] = m;
                mokujinMode_[targetP] = false;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
    }

    const Rectangle cardRects[2] = {
        {22.0f, 434.0f, 352.0f, 232.0f},
        {SCREEN_WIDTH - 374.0f, 434.0f, 352.0f, 232.0f}
    };
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        // Clickable Mode Mokujin pill in top-right of each player card!
        Rectangle mokuBtn{cardRects[i].x + cardRects[i].width - 126.0f, cardRects[i].y + 10.0f, 114.0f, 24.0f};
        if (input.IsMouseClicked(mokuBtn) && !selectReady_[i]) {
            mokujinMode_[i] = !mokujinMode_[i];
            AudioManager::PlaySfx(SfxType::UiConfirm);
        }

        // Clickable Rumah vs Gaya Costume toggle pill beside stat bars!
        Rectangle cosBtn{cardRects[i].x + 250.0f, cardRects[i].y + 66.0f, 90.0f, 54.0f};
        if (input.IsMouseClicked(cosBtn) && !selectReady_[i]) {
            useWardrobeCostume_[i] = !useWardrobeCostume_[i];
            AudioManager::PlaySfx(SfxType::UiMove);
        }

        Rectangle readyBar{cardRects[i].x + 14.0f, cardRects[i].y + cardRects[i].height - 42.0f, cardRects[i].width - 28.0f, 32.0f};
        if (input.IsMouseClicked(readyBar)) {
            selectReady_[i] = !selectReady_[i];
            if (!selectReady_[i]) selectLockDelay_ = 0.0f;
            AudioManager::PlaySfx(selectReady_[i] ? SfxType::UiConfirm : SfxType::UiBack);
        }
    }

    // 3-Arena selector buttons (Keyboard Tab/Q/E + PlayStation L1/R1 + Mouse Click!)
    bool arenaNext = IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_E) ||
                     input.GetState(PlayerId::Tupi).r1Pressed || input.GetState(PlayerId::Rara).r1Pressed;
    bool arenaPrev = IsKeyPressed(KEY_Q) ||
                     input.GetState(PlayerId::Tupi).l1Pressed || input.GetState(PlayerId::Rara).l1Pressed;
    if (arenaNext) {
        selectedArena_ = static_cast<ArenaTheme>((static_cast<int>(selectedArena_) + 1) % ARENA_COUNT);
        AudioManager::PlaySfx(SfxType::UiMove);
    } else if (arenaPrev) {
        selectedArena_ = static_cast<ArenaTheme>((static_cast<int>(selectedArena_) + ARENA_COUNT - 1) % ARENA_COUNT);
        AudioManager::PlaySfx(SfxType::UiMove);
    }
    for (int a = 0; a < ARENA_COUNT; ++a) {
        Rectangle aBtn{390.0f + a * 168.0f, 448.0f, 162.0f, 34.0f};
        if (input.IsMouseClicked(aBtn)) {
            selectedArena_ = static_cast<ArenaTheme>(a);
            AudioManager::PlaySfx(SfxType::UiMove);
        }
    }

    Rectangle vsHit{SCREEN_WIDTH * 0.5f - 54.0f, 206.0f, 108.0f, 108.0f};
    if (IsKeyPressed(KEY_ENTER) || input.IsMouseClicked(vsHit)) {
        selectReady_[0] = true;
        selectReady_[1] = true;
        AudioManager::PlaySfx(SfxType::FightBell);
    }
}

void DuelScene::SpawnGroundDust(Vector3 pos, int count, float speed, float baseRadius, Color col) {
    for (int i = 0; i < count; ++i) {
        float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
        float spd = speed * (0.45f + static_cast<float>(GetRandomValue(0, 100)) / 120.0f);
        GroundDust3D d;
        d.pos = {pos.x + std::cos(a) * 0.14f, std::max(0.05f, pos.y), pos.z + std::sin(a) * 0.14f};
        d.vel = {std::cos(a) * spd, 0.35f + static_cast<float>(GetRandomValue(0, 60)) * 0.014f, std::sin(a) * spd};
        d.color = col;
        d.radius = baseRadius * (0.75f + static_cast<float>(GetRandomValue(0, 50)) * 0.01f);
        d.growRate = 0.55f + baseRadius * 2.1f;
        d.maxLife = 0.36f + static_cast<float>(GetRandomValue(0, 22)) * 0.01f;
        d.life = d.maxLife;
        dust3d_.push_back(d);
    }
    if (dust3d_.size() > 96) {
        dust3d_.erase(dust3d_.begin(), dust3d_.begin() + static_cast<std::ptrdiff_t>(dust3d_.size() - 96));
    }
}

void DuelScene::SpawnShockRing(Vector3 pos, Vector3 normal, Color col, float startR, float maxR, float tubeW, float life) {
    ShockRing3D r;
    r.pos = pos;
    r.normal = Norm3(normal, {0.0f, 1.0f, 0.0f});
    r.color = col;
    r.startRadius = startR;
    r.maxRadius = maxR;
    r.tubeWidth = tubeW;
    r.maxLife = life;
    r.life = life;
    shockRings3d_.push_back(r);
    if (shockRings3d_.size() > 32) shockRings3d_.erase(shockRings3d_.begin());
}

void DuelScene::SpawnImpactFlash(Vector3 pos, Color coreCol, Color rayCol, float maxScale, float life) {
    ImpactFlash3D fl;
    fl.pos = pos;
    fl.coreColor = coreCol;
    fl.rayColor = rayCol;
    fl.maxScale = maxScale;
    fl.rotDeg = static_cast<float>(GetRandomValue(0, 179));
    fl.maxLife = life;
    fl.life = life;
    flashes3d_.push_back(fl);
    if (flashes3d_.size() > 24) flashes3d_.erase(flashes3d_.begin());
}

void DuelScene::ProcessEvents() {
    auto spawnSparks = [&](Vector3 origin, Color col, int count, float speed, Vector3 biasDir, float streak) {
        for (int i = 0; i < count; ++i) {
            float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            float el = static_cast<float>(GetRandomValue(-20, 72)) * DEG2RAD;
            float spd = speed * (0.55f + static_cast<float>(GetRandomValue(0, 100)) / 120.0f);
            Spark3D sp;
            sp.pos = origin;
            sp.vel = {
                std::cos(a) * std::cos(el) * spd + biasDir.x * speed * 0.45f,
                std::sin(el) * spd + 1.35f + biasDir.y * speed * 0.25f,
                std::sin(a) * std::cos(el) * spd + biasDir.z * speed * 0.45f
            };
            sp.color = col;
            sp.radius = 0.068f + static_cast<float>(GetRandomValue(0, 10)) * 0.007f;
            sp.streakLen = streak * (0.70f + static_cast<float>(GetRandomValue(0, 60)) * 0.01f);
            sp.maxLife = 0.32f;
            sp.life = sp.maxLife;
            sparks3d_.push_back(sp);
        }
    };

    Color stageDustCol = (sim_.GetArena() == ArenaTheme::AtapKastil)
        ? Color{176, 186, 206, 255}
        : Color{234, 212, 174, 255};

    for (const auto& ev : sim_.GetFrameEvents()) {
        int actorIdx = (ev.actor == PlayerId::Tupi) ? 0 : 1;
        int victimIdx = 1 - actorIdx;
        int side = (actorIdx == 0) ? -1 : 1;

        const auto& actorF = sim_.GetFighter(ev.actor);
        const auto& victimF = sim_.GetFighter(victimIdx == 0 ? PlayerId::Tupi : PlayerId::Rara);
        Vector3 knockDir = Norm3(Sub3(victimF.pos, actorF.pos), {std::cos(actorF.facingYaw), 0.0f, std::sin(actorF.facingYaw)});
        Vector3 vicGround{victimF.pos.x, 0.06f, victimF.pos.z};

        switch (ev.type) {
            case DuelEventType::HitLanded:
                spawnSparks(ev.pos, Palette::UI_GOLD, 16, 5.6f, knockDir, 0.36f);
                SpawnShockRing(ev.pos, knockDir, {255, 224, 96, 255}, 0.10f, 0.92f, 0.042f, 0.20f);
                SpawnImpactFlash(ev.pos, WHITE, Palette::UI_GOLD, 0.56f, 0.13f);
                animControllers_[victimIdx].OnHitReceived(false, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.10f;
                shakeIntensity_ = 0.14f;
                break;

            case DuelEventType::ChainsawHit:
                spawnSparks(ev.pos, {255, 86, 188, 255}, 18, 6.8f, knockDir, 0.48f);
                spawnSparks(ev.pos, {68, 240, 255, 255}, 14, 6.0f, knockDir, 0.42f);
                SpawnShockRing(ev.pos, knockDir, {255, 92, 198, 255}, 0.12f, 1.18f, 0.052f, 0.22f);
                SpawnShockRing(ev.pos, knockDir, {72, 242, 255, 255}, 0.08f, 0.88f, 0.036f, 0.18f);
                SpawnImpactFlash(ev.pos, WHITE, {255, 92, 198, 255}, 0.72f, 0.15f);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.16f;
                shakeIntensity_ = 0.22f;
                callouts_.push_back({ev.label, {255, 118, 206, 255}, side, 0.85f, 0.85f});
                break;

            case DuelEventType::CounterHit:
                spawnSparks(ev.pos, {255, 76, 52, 255}, 24, 7.2f, knockDir, 0.54f);
                spawnSparks(ev.pos, Palette::UI_GOLD, 12, 5.8f, knockDir, 0.40f);
                SpawnShockRing(ev.pos, knockDir, {255, 68, 52, 255}, 0.14f, 1.48f, 0.062f, 0.28f);
                SpawnShockRing(ev.pos, knockDir, Palette::UI_GOLD, 0.10f, 1.08f, 0.044f, 0.22f);
                SpawnImpactFlash(ev.pos, WHITE, {255, 76, 52, 255}, 0.86f, 0.17f);
                SpawnGroundDust(vicGround, 8, 2.4f, 0.13f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.22f;
                shakeIntensity_ = 0.28f;
                callouts_.push_back({"COUNTER HIT!", {255, 96, 64, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::LauncherHit:
                spawnSparks(ev.pos, {76, 228, 255, 255}, 24, 7.4f, {knockDir.x * 0.4f, 1.0f, knockDir.z * 0.4f}, 0.52f);
                SpawnShockRing(ev.pos, {0.0f, 1.0f, 0.0f}, {88, 232, 255, 255}, 0.16f, 1.55f, 0.060f, 0.28f);
                SpawnShockRing(vicGround, {0.0f, 1.0f, 0.0f}, Palette::UI_GOLD, 0.18f, 1.35f, 0.048f, 0.26f);
                SpawnImpactFlash(ev.pos, WHITE, {88, 232, 255, 255}, 0.82f, 0.16f);
                SpawnGroundDust(vicGround, 12, 3.0f, 0.15f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, true, {knockDir.x, 1.1f, knockDir.z});
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.20f;
                shakeIntensity_ = 0.26f;
                callouts_.push_back({"LAUNCHER!", {96, 230, 255, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::JuggleHit:
                spawnSparks(ev.pos, {255, 214, 88, 255}, 18, 6.4f, {knockDir.x, 0.6f, knockDir.z}, 0.42f);
                SpawnShockRing(ev.pos, knockDir, Palette::UI_GOLD, 0.12f, 1.08f, 0.046f, 0.22f);
                SpawnImpactFlash(ev.pos, WHITE, {255, 206, 72, 255}, 0.64f, 0.14f);
                animControllers_[victimIdx].OnHitReceived(false, true, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.12f;
                shakeIntensity_ = 0.16f;
                callouts_.push_back({"AIR JUGGLE!", Palette::UI_GOLD, side, 0.80f, 0.80f});
                break;

            case DuelEventType::LowHit:
                spawnSparks(ev.pos, Palette::UI_AMBER, 15, 5.2f, knockDir, 0.34f);
                SpawnShockRing(vicGround, {0.0f, 1.0f, 0.0f}, Palette::UI_AMBER, 0.12f, 1.05f, 0.042f, 0.22f);
                SpawnImpactFlash(ev.pos, WHITE, Palette::UI_AMBER, 0.54f, 0.13f);
                SpawnGroundDust(vicGround, 8, 2.2f, 0.12f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(false, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.12f;
                shakeIntensity_ = 0.16f;
                callouts_.push_back({"LOW!", Palette::UI_AMBER, side, 0.75f, 0.75f});
                break;

            case DuelEventType::ThrowLanded:
                spawnSparks(ev.pos, Palette::RARA_PRIMARY, 24, 6.8f, {knockDir.x, -0.5f, knockDir.z}, 0.46f);
                SpawnShockRing(vicGround, {0.0f, 1.0f, 0.0f}, Palette::UI_GOLD, 0.22f, 1.85f, 0.070f, 0.32f);
                SpawnImpactFlash(ev.pos, WHITE, Palette::RARA_PRIMARY, 0.82f, 0.16f);
                SpawnGroundDust(vicGround, 16, 3.6f, 0.17f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                animControllers_[victimIdx].OnGroundSlam();
                AudioManager::PlaySfx(SfxType::FightThrow);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 0.30f;
                callouts_.push_back({ev.label, Palette::UI_GOLD, side, 1.05f, 1.05f});
                break;

            case DuelEventType::RageArtUsed:
                spawnSparks(ev.pos, Palette::UI_RED, 28, 8.4f, knockDir, 0.62f);
                spawnSparks(ev.pos, Palette::UI_GOLD, 22, 7.2f, knockDir, 0.50f);
                SpawnShockRing({actorF.pos.x, 0.15f, actorF.pos.z}, {0.0f, 1.0f, 0.0f}, Palette::UI_RED, 0.25f, 2.40f, 0.085f, 0.38f);
                SpawnShockRing({actorF.pos.x, 0.95f, actorF.pos.z}, knockDir, Palette::UI_GOLD, 0.20f, 1.90f, 0.068f, 0.34f);
                SpawnImpactFlash(ev.pos, WHITE, Palette::UI_RED, 1.05f, 0.22f);
                SpawnGroundDust({actorF.pos.x, 0.06f, actorF.pos.z}, 16, 3.8f, 0.18f, stageDustCol);
                AudioManager::PlaySfx(SfxType::FightBell);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.34f;
                shakeIntensity_ = 0.38f;
                callouts_.push_back({ev.label, Palette::UI_RED, 0, 1.35f, 1.35f});
                break;

            case DuelEventType::HitBlocked:
                spawnSparks(ev.pos, {112, 222, 255, 255}, 12, 4.4f, Scale3(knockDir, -1.0f), 0.28f);
                SpawnShockRing(ev.pos, knockDir, {104, 218, 255, 255}, 0.14f, 0.88f, 0.044f, 0.18f);
                SpawnImpactFlash(ev.pos, {212, 246, 255, 255}, {88, 198, 255, 255}, 0.44f, 0.10f);
                animControllers_[actorIdx].OnGuardHit(false, Scale3(knockDir, -1.0f));
                AudioManager::PlaySfx(SfxType::FightBlock);
                break;

            case DuelEventType::WallSplat:
                spawnSparks(ev.pos, {255, 130, 48, 255}, 26, 7.2f, Scale3(knockDir, -0.6f), 0.52f);
                SpawnShockRing(ev.pos, knockDir, {255, 152, 48, 255}, 0.20f, 1.75f, 0.068f, 0.32f);
                SpawnImpactFlash(ev.pos, WHITE, {255, 138, 46, 255}, 0.90f, 0.18f);
                SpawnGroundDust(vicGround, 14, 3.2f, 0.16f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, Scale3(knockDir, -1.0f));
                AudioManager::PlaySfx(SfxType::FightWallSplat);
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 0.34f;
                callouts_.push_back({"WALL SPLAT!", {255, 168, 56, 255}, side, 1.15f, 1.15f});
                break;

            case DuelEventType::SidestepEvade:
                spawnSparks(ev.pos, Palette::UI_GREEN, 10, 3.8f, {0.0f, 0.4f, 0.0f}, 0.24f);
                SpawnShockRing({actorF.pos.x, 0.12f, actorF.pos.z}, {0.0f, 1.0f, 0.0f}, Palette::UI_GREEN, 0.15f, 1.05f, 0.040f, 0.22f);
                SpawnGroundDust({actorF.pos.x, 0.05f, actorF.pos.z}, 6, 1.8f, 0.10f, stageDustCol);
                AudioManager::PlaySfx(SfxType::FightSidestep);
                callouts_.push_back({"3D SIDESTEP!", Palette::UI_GREEN, side, 0.75f, 0.75f});
                break;

            case DuelEventType::AirTechEscape:
                animControllers_[actorIdx].OnAirTechEscape(Scale3(knockDir, -1.0f));
                spawnSparks(ev.pos, {88, 248, 224, 255}, 18, 5.4f, {0.0f, 0.6f, 0.0f}, 0.36f);
                SpawnShockRing(ev.pos, {0.0f, 1.0f, 0.0f}, {88, 248, 224, 255}, 0.16f, 1.45f, 0.056f, 0.28f);
                SpawnShockRing(ev.pos, knockDir, WHITE, 0.12f, 1.10f, 0.040f, 0.22f);
                SpawnImpactFlash(ev.pos, WHITE, {88, 248, 224, 255}, 0.68f, 0.15f);
                AudioManager::PlaySfx(SfxType::FightSidestep);
                callouts_.push_back({"AIR TECH!", {88, 248, 224, 255}, side, 0.90f, 0.90f});
                break;

            case DuelEventType::RoundEnded:
                spawnSparks(ev.pos, Palette::UI_GOLD, 32, 7.8f, {0.0f, 0.8f, 0.0f}, 0.56f);
                SpawnShockRing(vicGround, {0.0f, 1.0f, 0.0f}, Palette::UI_GOLD, 0.24f, 2.50f, 0.080f, 0.42f);
                SpawnImpactFlash(ev.pos, WHITE, Palette::UI_GOLD, 1.05f, 0.22f);
                SpawnGroundDust(vicGround, 16, 3.4f, 0.18f, stageDustCol);
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.32f;
                shakeIntensity_ = 0.36f;
                break;

            case DuelEventType::MatchEnded:
                AudioManager::PlaySfx(SfxType::MatchVictory);
                break;
        }
    }
}

void DuelScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    constexpr int count = 3;
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + count - 1) % count;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % count;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    bool clicked = false;
    for (int i = 0; i < count; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 64.0f, modal.width - 230.0f, 50.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (endSelection_ == 0) {
            StartFightWithSelectedFighters();
        } else if (endSelection_ == 1) {
            phase_ = DuelPhase::CharacterSelect;
            selectReady_ = {false, false};
            selectLockDelay_ = 0.0f;
            inputGuard_ = 0.30f;
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

// ============================================================================
// 3D RENDERING PASS (Full Hardware 4x MSAA, Realistic 3D Human Tekken Fighters!)
// ============================================================================

void DuelScene::Draw3D(const InputManager& input) const {
    (void)input;
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    if (phase_ == DuelPhase::Inspection) {
        Draw3DInspectStage();
        return;
    }
    if (phase_ == DuelPhase::CharacterSelect) {
        DrawRectangleGradientV(0, 0, w, h, {30, 46, 86, 255}, {16, 22, 42, 255});
        Draw3DSelectStage();
    } else {
        arenaRenderer_.DrawSkyBackdrop(sim_.GetArena(), w, h, visualTime_);
        Draw3DFightStage();
    }
}

void DuelScene::Draw3DInspectStage() const {
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    DrawRectangleGradientV(0, 0, w, h, {74, 78, 86, 255}, {44, 48, 56, 255});

    struct ViewSpec {
        float camDist;
        float camHeight;
        float targetY;
        float fovy;
        float fighterYaw;
        bool showChainsaws;
    };
    const ViewSpec views[6] = {
        {3.32f, 0.98f, 0.78f, 34.0f, PI * 0.5f,         false}, // 0: Front
        {3.32f, 0.98f, 0.78f, 34.0f, PI * 0.5f - 0.66f, false}, // 1: Three-Quarter
        {3.32f, 0.98f, 0.78f, 34.0f, 0.0f,              false}, // 2: Side Profile
        {3.32f, 0.98f, 0.78f, 34.0f, -PI * 0.5f,        false}, // 3: Back View
        {1.38f, 1.15f, 1.07f, 30.0f, PI * 0.5f - 0.24f, false}, // 4: Face Close-Up
        {2.42f, 1.02f, 0.82f, 32.0f, PI * 0.5f - 0.42f, true}   // 5: Style Gear Close-Up
    };

    int cellW = w / 3;
    int cellH = (h - 56) / 2;
    StageLightingRig studioRig = DuelPBRRenderer::GetNeutralStudioRig();

    for (int idx = 0; idx < 6; ++idx) {
        int col = idx % 3;
        int row = idx / 3;
        int vx = col * cellW;
        int vyTop = row * cellH;
        int vyGL = h - (vyTop + cellH);

        rlDrawRenderBatchActive();
        rlViewport(vx, vyGL, cellW, cellH);
        BeginScissorMode(vx, vyTop, cellW, cellH);

        Camera3D cam{};
        cam.position = {0.0f, views[idx].camHeight, views[idx].camDist};
        cam.target   = {0.0f, views[idx].targetY, 0.0f};
        cam.up       = {0.0f, 1.0f, 0.0f};
        cam.fovy     = views[idx].fovy;
        cam.projection = CAMERA_PERSPECTIVE;

        pbr_.BeginStage(cam, studioRig);

        BeginMode3D(cam);
        pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.90f, 0.05f));
        DrawLitCylinder({0.0f, -0.06f, 0.0f}, 1.25f, 0.06f, {92, 96, 104, 255});
        DrawGrid(10, 0.5f);

        FighterState f{};
        f.player = (inspectFighter_ == FighterId::Alina) ? PlayerId::Rara : PlayerId::Tupi;
        f.fighter = inspectFighter_;
        f.pos = {0.0f, 0.0f, 0.0f};
        f.facingYaw = views[idx].fighterYaw;
        f.animTime = 0.45f;
        f.state = FighterActionState::Idle;
        DrawChibiFighter3D(f, views[idx].showChainsaws && (inspectFighter_ == FighterId::Alina));
        EndMode3D();

        EndScissorMode();
    }

    rlDrawRenderBatchActive();
    rlViewport(0, 0, w, h);
}

void DuelScene::Draw3DSelectStage() const {
    Camera3D cam{};
    cam.position = {0.0f, 1.98f, 6.85f};
    cam.target = {0.0f, 1.10f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 35.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    pbr_.BeginStage(cam, DuelPBRRenderer::GetSelectStageRig());
    pbr_.SetImpactLight({0.0f, 2.5f, -1.6f}, {255, 206, 134, 255}, 2.4f);

    BeginMode3D(cam);

    // 1. Tiered Obsidian-Slate Tournament Hall Floor + Brushed Gold Center Inlay Ring
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.72f, 0.08f));
    DrawLitCylinder({0.0f, 0.24f, 0.0f}, 14.0f, 0.22f, {20, 25, 42, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.32f, 0.85f));
    DrawLitCylinder({0.0f, 0.46f, -0.4f}, 5.2f, 0.025f, {168, 134, 62, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.76f, 0.08f));
    DrawLitCylinder({0.0f, 0.485f, -0.4f}, 4.88f, 0.020f, {26, 33, 54, 255});

    // 2. Background Architectural Tournament Hall Columns & Warm Glowing Lanterns
    const float colX[4] = {-5.4f, -3.0f, 3.0f, 5.4f};
    const float colZ[4] = {-3.4f, -4.5f, -4.5f, -3.4f};
    for (int i = 0; i < 4; ++i) {
        pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.86f, 0.06f));
        DrawLitCylinder({colX[i], 0.45f, colZ[i]}, 0.52f, 0.50f, {48, 56, 78, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetLeather(0.38f));
        DrawLitCylinder({colX[i], 0.94f, colZ[i]}, 0.34f, 5.2f, {42, 34, 48, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.92f));
        DrawLitCylinder({colX[i], 1.12f, colZ[i]}, 0.38f, 0.13f, {218, 174, 76, 255});
        DrawLitCylinder({colX[i], 3.75f, colZ[i]}, 0.38f, 0.13f, {218, 174, 76, 255});
        Vector3 lPos{colX[i] * 0.88f, 2.95f + std::sin(visualTime_ * 1.8f + i) * 0.04f, colZ[i] + 0.65f};
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.25f, 0.88f));
        DrawLitCylinder({lPos.x, lPos.y + 0.28f, lPos.z}, 0.13f, 0.07f, {36, 38, 48, 255});
        DrawLitCylinder({lPos.x, lPos.y - 0.32f, lPos.z}, 0.13f, 0.07f, {36, 38, 48, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.9f));
        DrawLitSphere(lPos, 0.22f, {255, 192, 98, 255});
    }

    // 3. Sculpted Multi-Tier Metallic Character Presentation Pedestals
    auto drawPedestal = [&](Vector3 c, Color accent, bool locked, bool mokujin) {
        Color rimGlow = locked ? Palette::UI_GOLD : (mokujin ? Color{255, 212, 82, 255} : accent);
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.26f, 0.88f));
        DrawLitCylinder({c.x, c.y - 0.24f, c.z}, 1.32f, 0.16f, {42, 52, 78, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive((locked || mokujin) ? 2.1f : 1.5f));
        DrawLitCylinder({c.x, c.y - 0.08f, c.z}, 1.18f, 0.055f, rimGlow);
        pbr_.SetMaterial(DuelPBRRenderer::PresetLeather(0.38f));
        DrawLitCylinder({c.x, c.y - 0.02f, c.z}, 1.10f, 0.08f, {36, 44, 68, 255});
        DrawCylinder({c.x, c.y + 0.065f, c.z}, 0.48f, 0.48f, 0.006f, 20, ColorAlpha(BLACK, 0.40f));
    };
    drawPedestal({-1.92f, 0.64f, 0.42f}, Palette::TUPI_PRIMARY, selectReady_[0], mokujinMode_[0]);
    drawPedestal({+1.92f, 0.64f, 0.42f}, Palette::RARA_PRIMARY, selectReady_[1], mokujinMode_[1]);

    // 4. Floating Golden Tournament Sparks
    pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.8f));
    for (int m = 0; m < 14; ++m) {
        float fm = static_cast<float>(m);
        float mx = std::sin(fm * 2.3f + visualTime_ * 0.35f) * 4.2f;
        float my = 0.85f + std::fmod(fm * 0.47f + visualTime_ * 0.28f, 2.8f);
        float mz = -1.5f + std::cos(fm * 1.7f) * 2.0f;
        DrawSphere({mx, my, mz}, 0.022f, ColorAlpha({255, 214, 132, 255}, 0.68f));
    }

    // If Mode Mokujin is active, preview cycles through styles every 1.6s right on the podium!
    FighterId p1Style = mokujinMode_[0]
        ? static_cast<FighterId>(static_cast<int>(visualTime_ / 1.6f) % FIGHTER_COUNT)
        : static_cast<FighterId>(selectIndex_[0]);
    FighterId p2Style = mokujinMode_[1]
        ? static_cast<FighterId>((static_cast<int>(visualTime_ / 1.6f) + 5) % FIGHTER_COUNT)
        : static_cast<FighterId>(selectIndex_[1]);

    DrawFighterPreview3D(PlayerId::Tupi, p1Style, {-1.92f, 0.70f, 0.42f},
                         0.90f + std::sin(visualTime_ * 0.90f) * 0.26f, visualTime_, selectReady_[0]);
    DrawFighterPreview3D(PlayerId::Rara, p2Style, {+1.92f, 0.70f, 0.42f},
                         PI - 0.90f - std::sin(visualTime_ * 0.90f) * 0.26f, visualTime_ + 0.7f, selectReady_[1]);

    EndMode3D();
}

void DuelScene::DrawWardrobeTurntable3D(float tupiYawRad, float raraYawRad,
                                        float tupiHop, float raraHop,
                                        float tupiEmote, float raraEmote,
                                        float visualTime,
                                        bool tupiReady, bool raraReady) const {
    if (!resourcesReady_) return;

    // Warm sunlit storybook dressing room backdrop
    ClearBackground({234, 212, 178, 255});

    Camera3D cam{};
    cam.position = {0.0f, 1.50f, 6.78f};
    cam.target   = {0.0f, 0.28f, 0.0f};
    cam.up       = {0.0f, 1.0f, 0.0f};
    cam.fovy     = 35.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    // Warm golden sunlit cozy bedroom lighting rig (rich storybook shading without overexposure!)
    StageLightingRig cozyRig{};
    cozyRig.keyDir      = {0.42f, 0.78f, 0.46f};
    cozyRig.keyColor    = {1.92f, 1.78f, 1.56f};
    cozyRig.rimDir      = {-0.48f, 0.50f, -0.72f};
    cozyRig.rimColor    = {0.95f, 1.18f, 1.58f};
    cozyRig.skyColor    = {0.66f, 0.74f, 0.88f};
    cozyRig.groundColor = {0.44f, 0.34f, 0.24f};

    pbr_.BeginStage(cam, cozyRig);
    pbr_.SetTime(visualTime);
    pbr_.SetImpactLight({0.0f, 2.3f, 1.2f}, {255, 224, 166, 255}, 1.35f);

    BeginMode3D(cam);

    // 1. Cozy Honey-Oak Hardwood Studio Floor + Soft Woven Cream Rug
    pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.46f));
    DrawLitCylinder({0.0f, -0.22f, 0.0f}, 14.0f, 0.22f, {158, 108, 62, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.88f, 0.25f));
    DrawLitCylinder({0.0f, 0.005f, 0.15f}, 3.85f, 0.018f, {236, 218, 188, 255});
    DrawLitCylinder({0.0f, 0.002f, 0.15f}, 4.08f, 0.014f, {196, 148, 88, 255});

    // 2. Cozy Storybook Wallpaper Back Wall + Center Arched Sunlit Window + Wooden Wainscoting!
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.88f, 0.08f));
    DrawLitBox({0.0f, 2.4f, -3.4f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
               0.18f, 8.2f, 3.0f, {232, 208, 174, 255});
    // Lower wooden wainscoting trim along the back wall
    pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.54f));
    DrawLitBox({0.0f, 0.56f, -3.18f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
               0.16f, 8.2f, 0.58f, {132, 84, 46, 255});
    DrawLitBox({0.0f, 1.16f, -3.12f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
               0.18f, 8.2f, 0.07f, {182, 126, 72, 255});

    // Center Storybook Round Window overlooking sunny blue playground sky!
    Vector3 winPos{0.0f, 1.66f, -3.14f};
    pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.42f));
    DrawSlimRing3D(winPos, {0.0f, 0.0f, 1.0f}, 0.76f, 0.095f, {136, 82, 42, 255}, 28);
    pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.25f));
    DrawLitEllipsoid({winPos.x, winPos.y, winPos.z - 0.04f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
                     0.02f, 0.70f, 0.70f, {126, 204, 255, 255});
    // Cross window panes
    pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.45f));
    DrawLitBox({winPos.x, winPos.y, winPos.z + 0.02f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
               0.04f, 0.72f, 0.036f, {136, 82, 42, 255});
    DrawLitBox({winPos.x, winPos.y, winPos.z + 0.02f}, {0.0f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f},
               0.04f, 0.036f, 0.72f, {136, 82, 42, 255});

    // Warm Hanging Paper Studio Lanterns flanking the dressing mirrors
    const float lampX[2] = {-3.65f, +3.65f};
    for (int i = 0; i < 2; ++i) {
        Vector3 lp{lampX[i], 2.28f + std::sin(visualTime * 1.6f + i * 2.1f) * 0.03f, -2.1f};
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.88f));
        DrawLitCylinder({lp.x, lp.y + 0.22f, lp.z}, 0.03f, 0.85f, {86, 68, 52, 255});
        DrawLitCylinder({lp.x, lp.y + 0.20f, lp.z}, 0.14f, 0.05f, {218, 174, 76, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.85f));
        DrawLitSphere(lp, 0.20f, {255, 220, 146, 255});
    }

    // 3. Sculpted Rotating Wooden 360-Degree Turntable Pedestals!
    auto drawTurntablePedestal = [&](Vector3 base, float yawRad, Color accent, bool ready) {
        Color ringCol = ready ? Palette::UI_GREEN : accent;
        // Outer carved hardwood base
        pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.42f));
        DrawLitCylinder({base.x, base.y, base.z}, 1.02f, 0.11f, {108, 64, 34, 255});
        // Glowing turntable LED rim ring
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(ready ? 2.1f : 1.55f));
        DrawLitCylinder({base.x, base.y + 0.11f, base.z}, 0.94f, 0.040f, ringCol);
        // Rotating top honey-wood turntable platter
        pbr_.SetMaterial(DuelPBRRenderer::PresetWood(0.36f));
        DrawLitCylinder({base.x, base.y + 0.15f, base.z}, 0.90f, 0.055f, {204, 148, 86, 255});
        // 8 Brass Studs around platter perimeter rotating LIVE with character yaw!
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
        for (int s = 0; s < 8; ++s) {
            float a = yawRad + static_cast<float>(s) * (PI * 0.25f);
            Vector3 studPos{base.x + std::cos(a) * 0.80f, base.y + 0.21f, base.z + std::sin(a) * 0.80f};
            DrawLitSphere(studPos, (s == 0) ? 0.040f : 0.025f, (s == 0) ? Palette::UI_GOLD : Color{186, 142, 62, 255});
        }
        // Soft contact shadow directly under character feet
        DrawCylinder({base.x, base.y + 0.208f, base.z}, 0.44f, 0.44f, 0.005f, 20, ColorAlpha(BLACK, 0.28f));
    };

    const Vector3 tupiBase{-1.86f, 0.0f, 0.35f};
    const Vector3 raraBase{+1.86f, 0.0f, 0.35f};
    drawTurntablePedestal(tupiBase, tupiYawRad, Palette::TUPI_PRIMARY, tupiReady);
    drawTurntablePedestal(raraBase, raraYawRad, Palette::RARA_PRIMARY, raraReady);

    // 4. Live 3D SDF Tupi (Squirrel) & Rara (Bunny) with Full Wardrobe Costume Sync!
    auto drawWardrobeChar = [&](PlayerId pid, Vector3 pedBase, float yawRad, float hopPx, float emote, bool ready) {
        FighterState f{};
        f.player = pid;
        f.fighter = FighterId::Ryuji;
        f.pos = {pedBase.x, pedBase.y + 0.21f + hopPx * 0.0045f, pedBase.z};
        f.facingYaw = yawRad;
        f.animTime = visualTime + (pid == PlayerId::Rara ? 0.8f : 0.0f);
        f.state = (ready || emote > 0.01f) ? FighterActionState::Victory : FighterActionState::Idle;

        // Adorable upright relaxed standing pose (straight natural legs, gentle relaxed arms!)
        FighterPoseParams pose{};
        float breath = std::sin(visualTime * 2.5f + (pid == PlayerId::Rara ? 1.2f : 0.0f));
        pose.hipY = 1.02f + breath * 0.010f;
        pose.torsoTwist = std::sin(visualTime * 1.0f) * 0.04f;
        pose.headYawBias = 0.35f;
        pose.lFootOff = {0.02f, -0.145f, 0.08f};
        pose.rFootOff = {0.02f,  0.145f, 0.08f};

        if (ready || emote > 0.01f) {
            float wave = std::sin(visualTime * 11.0f);
            pose.lHandOff = {0.14f, -0.34f, 1.02f + wave * 0.10f};
            pose.rHandOff = {0.14f,  0.34f, 1.02f - wave * 0.10f};
            pose.bodyPitch = -0.03f;
        } else {
            pose.lHandOff = {0.06f, -0.28f, 0.72f + breath * 0.02f};
            pose.rHandOff = {0.06f,  0.28f, 0.72f - breath * 0.02f};
        }
        pose.clothSway = {std::sin(visualTime * 2.4f) * 0.06f, 0.0f, std::cos(visualTime * 1.9f) * 0.05f};
        pose.ribbonSway = {std::sin(visualTime * 3.1f) * 0.08f, 0.0f, std::cos(visualTime * 2.6f) * 0.06f};

        DrawChibiFighter3D(f, false, &pose, true);

        // Live 3D Trail Aura Sparkles orbiting the turntable feet matching equipped TrailType!
        const auto& lo = CustomizationStore::Get(pid);
        if (lo.trail != TrailType::None) {
            pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(2.2f));
            for (int k = 0; k < 6; ++k) {
                float ang = visualTime * 2.4f + static_cast<float>(k) * (PI / 3.0f);
                float h = 0.28f + 0.22f * std::sin(visualTime * 3.2f + k * 1.1f);
                Vector3 sp{pedBase.x + std::cos(ang) * 0.62f, pedBase.y + h, pedBase.z + std::sin(ang) * 0.62f};
                Color tc = Palette::UI_GOLD;
                if (lo.trail == TrailType::PinkHearts) tc = Palette::RARA_PRIMARY;
                else if (lo.trail == TrailType::Rainbow) {
                    static const Color rb[6] = {
                        {255, 86, 86, 255}, {255, 178, 56, 255}, {255, 236, 72, 255},
                        {88, 226, 118, 255}, {76, 188, 255, 255}, {216, 118, 255, 255}
                    };
                    tc = rb[k % 6];
                } else if (lo.trail == TrailType::Elemental) {
                    tc = (pid == PlayerId::Tupi) ? Color{255, 128, 36, 255} : Color{86, 242, 198, 255};
                }
                DrawLitSphere(sp, 0.034f, tc);
            }
        }
    };

    drawWardrobeChar(PlayerId::Tupi, tupiBase, tupiYawRad, tupiHop, tupiEmote, tupiReady);
    drawWardrobeChar(PlayerId::Rara, raraBase, raraYawRad, raraHop, raraEmote, raraReady);

    // 5. Gentle Floating Warm Sunbeam Dust Motes
    pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.5f));
    for (int m = 0; m < 10; ++m) {
        float fm = static_cast<float>(m);
        float mx = std::sin(fm * 2.1f + visualTime * 0.30f) * 3.4f;
        float my = 0.45f + std::fmod(fm * 0.41f + visualTime * 0.18f, 2.0f);
        float mz = -1.2f + std::cos(fm * 1.5f) * 1.4f;
        DrawSphere({mx, my, mz}, 0.018f, ColorAlpha({255, 234, 166, 255}, 0.65f));
    }

    EndMode3D();
}

void DuelScene::Draw3DFightStage() const {
    Camera3D cam{};
    cam.position = camPos_;
    cam.target = camTarget_;
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 39.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    if (shakeTimer_ > 0.0f) {
        float s = shakeIntensity_ * (shakeTimer_ / 0.28f);
        cam.position.x += std::sin(visualTime_ * 78.0f) * s;
        cam.position.y += std::cos(visualTime_ * 92.0f) * s;
    }

    pbr_.BeginStage(cam, DuelPBRRenderer::GetArenaRig(sim_.GetArena()));

    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);

    // Dynamic real-time PBR combat impact point light
    Vector3 midPos{(f0.pos.x + f1.pos.x) * 0.5f, 1.05f, (f0.pos.z + f1.pos.z) * 0.5f};
    Color impactCol{108, 224, 255, 255};
    float impactInt = 0.0f;
    for (const auto* f : {&f0, &f1}) {
        if (f->state == FighterActionState::Attacking) {
            if (f->currentMove.anim == MoveAnimStyle::ElectricUppercut) {
                impactCol = {88, 214, 255, 255};
                impactInt = 4.2f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.6f, 1.15f, f->pos.z + std::sin(f->facingYaw) * 0.6f};
            } else if (f->currentMove.anim == MoveAnimStyle::ChainsawRush || f->currentMove.id == MoveId::RageArt) {
                impactCol = {255, 92, 198, 255};
                impactInt = 4.6f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.65f, 0.95f, f->pos.z + std::sin(f->facingYaw) * 0.65f};
            } else if (f->currentMove.anim == MoveAnimStyle::MysticClaw) {
                impactCol = {192, 68, 255, 255};
                impactInt = 4.0f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.55f, 0.95f, f->pos.z + std::sin(f->facingYaw) * 0.55f};
            } else if (f->currentMove.anim == MoveAnimStyle::KatanaSlash || f->currentMove.anim == MoveAnimStyle::BladeSpin) {
                impactCol = {72, 255, 192, 255};
                impactInt = 3.8f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.65f, 1.00f, f->pos.z + std::sin(f->facingYaw) * 0.65f};
            }
        }
    }
    if (impactInt < 0.1f && !sparks3d_.empty()) {
        const auto& sp = sparks3d_.back();
        impactCol = sp.color;
        impactInt = 3.2f * std::clamp(sp.life / sp.maxLife, 0.0f, 1.0f);
        midPos = sp.pos;
    }
    pbr_.SetImpactLight(midPos, impactCol, impactInt);

    BeginMode3D(cam);

    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.76f, 0.12f));
    Draw3DArenaEnvironment();

    DrawChibiFighter3D(f0, false, &animControllers_[0].GetCurrentPose());
    DrawChibiFighter3D(f1, false, &animControllers_[1].GetCurrentPose());

    DrawCombatVFX3D();

    EndMode3D();
}

void DuelScene::DrawCombatVFX3D() const {
    // 1. Soft Expanding 3D Ground Dust Puffs (Footsteps, Sweeps, Landings, Throws!)
    for (const auto& d : dust3d_) {
        float t = std::clamp(d.life / std::max(0.01f, d.maxLife), 0.0f, 1.0f);
        float alpha = t * t * 0.44f;
        DrawSphere(d.pos, d.radius, ColorAlpha(d.color, alpha));
    }

    // 2. Smooth Glowing 3D Swept Ribbon Motion Trails (Fists, Kicks, Chainsaws, Katana!)
    if (!trails3d_.empty()) {
        rlDrawRenderBatchActive();
        rlDisableBackfaceCulling();
        rlDisableDepthMask();
        rlBegin(RL_TRIANGLES);
        for (const auto& q : trails3d_) {
            float alpha = std::clamp(q.life / std::max(0.01f, q.maxLife), 0.0f, 1.0f);
            unsigned char aTip  = static_cast<unsigned char>(std::clamp(alpha * 225.0f, 0.0f, 255.0f));
            unsigned char aBase = static_cast<unsigned char>(std::clamp(alpha * 86.0f, 0.0f, 255.0f));
            unsigned char coreR = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.r) + 75));
            unsigned char coreG = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.g) + 75));
            unsigned char coreB = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.b) + 75));

            rlColor4ub(q.color.r, q.color.g, q.color.b, aBase);
            rlVertex3f(q.baseA.x, q.baseA.y, q.baseA.z);
            rlColor4ub(coreR, coreG, coreB, aTip);
            rlVertex3f(q.tipA.x, q.tipA.y, q.tipA.z);
            rlColor4ub(coreR, coreG, coreB, aTip);
            rlVertex3f(q.tipB.x, q.tipB.y, q.tipB.z);

            rlColor4ub(q.color.r, q.color.g, q.color.b, aBase);
            rlVertex3f(q.baseA.x, q.baseA.y, q.baseA.z);
            rlColor4ub(coreR, coreG, coreB, aTip);
            rlVertex3f(q.tipB.x, q.tipB.y, q.tipB.z);
            rlColor4ub(q.color.r, q.color.g, q.color.b, aBase);
            rlVertex3f(q.baseB.x, q.baseB.y, q.baseB.z);
        }
        rlEnd();
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        rlEnableBackfaceCulling();
    }

    // 3. Oriented 3D Expanding HDR Shockwave Rings (Impacts, Launchers, Guard Blocks, Air Tech!)
    if (!shockRings3d_.empty()) {
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(2.6f));
        for (const auto& r : shockRings3d_) {
            float prog = 1.0f - std::clamp(r.life / std::max(0.01f, r.maxLife), 0.0f, 1.0f);
            float ease = 1.0f - (1.0f - prog) * (1.0f - prog);
            float rad = r.startRadius + (r.maxRadius - r.startRadius) * ease;
            float alpha = std::clamp((1.0f - prog) * 1.15f, 0.0f, 1.0f);
            float tw = r.tubeWidth * (0.45f + 0.65f * alpha);
            DrawSlimRing3D(r.pos, r.normal, rad, tw, ColorAlpha(r.color, alpha * 0.92f), 28);
        }
    }

    // 4. Explosive 3D 6-Ray Anime Starburst Hit-Flashes!
    if (!flashes3d_.empty()) {
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(2.8f));
        Vector3 camDir = Norm3(Sub3(camPos_, camTarget_), {0.0f, 0.0f, 1.0f});
        Vector3 fRgt = Norm3(Cross3({0.0f, 1.0f, 0.0f}, camDir), {1.0f, 0.0f, 0.0f});
        Vector3 fUp  = Norm3(Cross3(camDir, fRgt), {0.0f, 1.0f, 0.0f});
        for (const auto& fl : flashes3d_) {
            float alpha = std::clamp(fl.life / std::max(0.01f, fl.maxLife), 0.0f, 1.0f);
            float pop = std::sin(alpha * PI * 0.5f);
            float sc = fl.maxScale * (0.35f + 0.65f * pop);
            DrawLitSphere(fl.pos, sc * 0.24f, ColorAlpha(fl.coreColor, alpha * 0.95f));
            for (int r = 0; r < 6; ++r) {
                float ang = (fl.rotDeg + static_cast<float>(r) * 60.0f) * DEG2RAD;
                Vector3 rayDir = Add3(Scale3(fRgt, std::cos(ang)), Scale3(fUp, std::sin(ang)));
                Vector3 raySide = Add3(Scale3(fRgt, -std::sin(ang)), Scale3(fUp, std::cos(ang)));
                float rayLen = sc * ((r % 2 == 0) ? 1.05f : 0.72f);
                DrawLitCone(fl.pos, camDir, raySide, rayDir, sc * 0.11f * alpha, rayLen,
                            ColorAlpha(fl.rayColor, alpha * 0.90f));
            }
        }
    }

    // 5. Directional Elongated Tekken Impact Spark Streaks + Bright Core Flash!
    for (const auto& sp : sparks3d_) {
        float alpha = std::clamp(sp.life / std::max(0.01f, sp.maxLife), 0.0f, 1.0f);
        Vector3 dir = Norm3(sp.vel, {0.0f, 1.0f, 0.0f});
        float len = sp.streakLen * (0.45f + 0.55f * alpha);
        Vector3 tail = Sub3(sp.pos, Scale3(dir, len));
        DrawCylinderEx(sp.pos, tail, sp.radius * 0.44f * alpha, 0.004f, 6, ColorAlpha(sp.color, alpha * 0.94f));
        DrawSphere(sp.pos, sp.radius * 0.68f * alpha, ColorAlpha(WHITE, alpha * 0.96f));
    }
}

void DuelScene::Draw3DArenaEnvironment() const {
    arenaRenderer_.DrawArena(sim_.GetArena(), pbr_, camPos_, camTarget_, visualTime_);
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.76f, 0.12f));
}

void DuelScene::DrawFighterPreview3D(PlayerId player, FighterId style, Vector3 pos,
                                     float yaw, float time, bool locked) const {
    FighterState preview{};
    preview.player = player;
    preview.fighter = style;
    preview.pos = pos;
    preview.facingYaw = yaw;
    preview.animTime = time;
    preview.state = locked ? FighterActionState::Victory : FighterActionState::Idle;
    bool showSaws = (style == FighterId::Alina) && (locked || std::fmod(time, 5.0f) > 2.8f);
    DrawChibiFighter3D(preview, showSaws);
}

// ============================================================================
// CHIBI 3D TUPI & RARA RENDERER WITH 14 MOKUJIN FIGHTING STYLE COSTUMES/GEAR!
// ============================================================================
void DuelScene::DrawChibiFighter3D(const FighterState& f, bool showPreviewChainsaws,
                                   const FighterPoseParams* poseOverride,
                                   bool forceWardrobeMode) const {
    const bool isTupi = (f.player == PlayerId::Tupi);
    const auto& prof = DuelSimulation::GetProfile(f.fighter);
    const auto& loadout = CustomizationStore::Get(f.player);

    // Core Tupi (warm sunny squirrel) & Rara (sakura pastel-pink bunny) palettes matching 2D art & SDF polypaint!
    Color furMain  = isTupi ? Color{236, 138, 54, 255}  : Color{254, 204, 224, 255};
    Color bowCol   = {72, 220, 178, 255}; // Rara's iconic mint-green bow!
    Color styleSec = prof.outfitSecondary;
    Color accent   = prof.accentColor;
    Color darkInk  = {36, 28, 34, 255};
    Color gloveCol = (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Bara)
        ? Color{208, 42, 46, 255}
        : ((f.fighter == FighterId::Leon) ? Color{44, 108, 224, 255} : styleSec);

    if (f.hitFlashTimer > 0.04f) {
        furMain = WHITE;
        styleSec = WHITE;
    }

    // Pulsing 3D Crimson-Gold Rage Aura when HP <= 30%!
    if (!forceWardrobeMode && f.IsInRage()) {
        float pulse = 0.88f + 0.16f * std::sin(visualTime_ * 14.0f);
        DrawCylinder({f.pos.x, 0.05f, f.pos.z}, 0.74f * pulse, 0.74f * pulse, 0.025f, 24,
                     ColorAlpha(Palette::UI_RED, 0.52f));
        DrawCylinder({f.pos.x, 0.068f, f.pos.z}, 0.56f * pulse, 0.56f * pulse, 0.032f, 24,
                     ColorAlpha(Palette::UI_GOLD, 0.62f));
    }

    // Resolve modular animation pose (shared with all 14 movesets & 6-phase attacks!)
    FighterPoseParams pose;
    if (poseOverride != nullptr) {
        pose = *poseOverride;
    } else {
        AnimClipId fallbackClip = AnimClipId::Idle;
        if (f.state == FighterActionState::Victory) fallbackClip = AnimClipId::Victory;
        else if (f.state == FighterActionState::Attacking) fallbackClip = AnimClipId::Attack;
        pose = FighterAnimController::EvaluateTargetPose(f, fallbackClip, f.animTime, 0.0f, showPreviewChainsaws);
    }

    const float t = f.animTime;
    const bool chainsawsActive = !forceWardrobeMode && (pose.chainsawsActive || showPreviewChainsaws);
    const bool wingsFlared = !forceWardrobeMode && (pose.wingsFlared || (f.fighter == FighterId::Alina));
    const bool electricFist = !forceWardrobeMode && pose.electricFist;
    const bool fireFist = !forceWardrobeMode && pose.fireFist;

    // Build rotated local 3D frame (right-handed: Cross(up, rgt) = +fwd, Cross(fwd, up) = +rgt)
    float yaw = f.facingYaw + pose.extraYaw;
    Vector3 fwdFlat{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgtFlat{-fwdFlat.z, 0.0f, fwdFlat.x};
    Vector3 upWorld{0.0f, 1.0f, 0.0f};

    float cp = std::cos(pose.bodyPitch), sp = std::sin(pose.bodyPitch);
    Vector3 tUp = Add3(Scale3(upWorld, cp), Scale3(fwdFlat, sp));
    Vector3 tFwd = Add3(Scale3(fwdFlat, cp), Scale3(upWorld, -sp));
    float cr = std::cos(pose.bodyRoll), sr = std::sin(pose.bodyRoll);
    Vector3 torsoUp  = Norm3(Add3(Scale3(tUp, cr), Scale3(rgtFlat, sr)), upWorld);
    Vector3 torsoRgt = Norm3(Add3(Scale3(rgtFlat, cr), Scale3(tUp, -sr)), rgtFlat);
    Vector3 torsoFwd = Norm3(Cross3(torsoUp, torsoRgt), tFwd);

    // 1. Pelvis Kinetic Chain Root: hips rotate FIRST via pose.hipYaw!
    float chy = std::cos(pose.hipYaw), shy = std::sin(pose.hipYaw);
    Vector3 pelvisFwd = Norm3(Add3(Scale3(torsoFwd, chy), Scale3(torsoRgt, shy)), torsoFwd);
    Vector3 pelvisRgt = Norm3(Add3(Scale3(torsoRgt, chy), Scale3(torsoFwd, -shy)), torsoRgt);

    // 2. Chest & Shoulders: torsoTwist stacks on top of pelvis hipYaw!
    float chestYaw = pose.hipYaw + pose.torsoTwist;
    float ct = std::cos(chestYaw), st = std::sin(chestYaw);
    Vector3 chestFwd = Norm3(Add3(Scale3(torsoFwd, ct), Scale3(torsoRgt, st)), torsoFwd);
    Vector3 chestRgt = Norm3(Add3(Scale3(torsoRgt, ct), Scale3(torsoFwd, -st)), torsoRgt);

    // 3. Head: natural ~50% shoulder follow (pose.headYawBias) so face tracks naturally while eyes lock on opponent!
    float headYaw = chestYaw * std::clamp(pose.headYawBias, 0.0f, 1.0f);
    float chd = std::cos(headYaw), shd = std::sin(headYaw);
    Vector3 headFwd = Norm3(Add3(Scale3(torsoFwd, chd), Scale3(torsoRgt, shd)), torsoFwd);
    Vector3 headRgt = Norm3(Add3(Scale3(torsoRgt, chd), Scale3(torsoFwd, -shd)), torsoRgt);

    // Map animation pose seamlessly to athletic Action-Chibi 1:1.6 proportions (~1.48m tall!)
    Vector3 origin = f.pos;
    float chibiHipY = std::clamp(pose.hipY * 0.565f, 0.28f, 0.78f) + pose.hoverLift * 0.58f;
    Vector3 pelvis = LocalToWorld(origin, fwdFlat, rgtFlat, pose.hipShiftF * 0.76f, pose.hipShiftR * 0.76f, chibiHipY);
    Vector3 chest  = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.01f, 0.0f, 0.255f);
    Vector3 head   = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.02f, 0.0f, 0.625f);

    auto clampReach = [&](Vector3 root, Vector3 target, float maxLen) {
        Vector3 d = Sub3(target, root);
        float len = Len3(d);
        if (len > maxLen && len > 0.0001f) {
            return Add3(root, Scale3(d, maxLen / len));
        }
        return target;
    };

    // Cute Anime Chibi 2-Bone IK Legs (neat hip spacing + straight knees in relaxed standing!)
    float thighLen = 0.258f;
    float shinLen  = 0.258f;
    float hipHalfW = forceWardrobeMode ? 0.114f : 0.124f;
    Vector3 lHip = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, -hipHalfW, -0.04f);
    Vector3 rHip = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f,  hipHalfW, -0.04f);
    Vector3 lFootTgt = LocalToWorld(origin, fwdFlat, rgtFlat,
                                    pose.lFootOff.x * 0.76f, pose.lFootOff.y * 0.84f,
                                    std::max(0.08f, pose.lFootOff.z * 0.76f));
    Vector3 rFootTgt = LocalToWorld(origin, fwdFlat, rgtFlat,
                                    pose.rFootOff.x * 0.76f, pose.rFootOff.y * 0.84f,
                                    std::max(0.08f, pose.rFootOff.z * 0.76f));

    // When pitched horizontally (Airborne Launch, Knockdown, GroundImpact), keep limbs anatomically grounded relative to torso!
    float supineBlend = (f.state == FighterActionState::Airborne || f.state == FighterActionState::Knockdown)
                      ? std::clamp((std::fabs(pose.bodyPitch) - 0.62f) / 0.55f, 0.0f, 1.0f)
                      : 0.0f;
    if (supineBlend > 0.01f) {
        Vector3 lFootCurl = LocalBasisToWorld(lHip, pelvisFwd, pelvisRgt, torsoUp, 0.16f, -0.04f, -0.34f);
        Vector3 rFootCurl = LocalBasisToWorld(rHip, pelvisFwd, pelvisRgt, torsoUp, 0.12f,  0.04f, -0.36f);
        lFootTgt = Add3(Scale3(lFootTgt, 1.0f - supineBlend), Scale3(lFootCurl, supineBlend));
        rFootTgt = Add3(Scale3(rFootTgt, 1.0f - supineBlend), Scale3(rFootCurl, supineBlend));
    }
    lFootTgt.y = std::max(0.085f, lFootTgt.y);
    rFootTgt.y = std::max(0.085f, rFootTgt.y);

    Vector3 lFoot = clampReach(lHip, lFootTgt, (thighLen + shinLen) * 0.96f);
    Vector3 rFoot = clampReach(rHip, rFootTgt, (thighLen + shinLen) * 0.96f);

    // Knee poles follow rotated pelvis cleanly without bow-legged splay!
    float roundhouseOpen = std::clamp(-pose.hipYaw * 0.75f, 0.0f, 0.65f);
    Vector3 baseKneeFwd = Norm3(Add3(Scale3(pelvisFwd, 0.72f), Scale3(fwdFlat, 0.28f)), fwdFlat);
    Vector3 kneePoleFwd = Norm3(Add3(Scale3(baseKneeFwd, 1.0f - supineBlend), Scale3(torsoFwd, supineBlend)), fwdFlat);
    float kneeOut = forceWardrobeMode ? 0.04f : 0.18f;
    Vector3 lKneePole = Add3(kneePoleFwd, Scale3(pelvisRgt, -kneeOut));
    Vector3 rKneePole = Add3(kneePoleFwd, Scale3(pelvisRgt,  kneeOut + roundhouseOpen * 0.55f));
    Vector3 lKnee = SolveTwoBoneIK(lHip, lFoot, lKneePole, thighLen, shinLen);
    Vector3 rKnee = SolveTwoBoneIK(rHip, rFoot, rKneePole, thighLen, shinLen);

    // Cute Anime Chibi 2-Bone IK Arms (rounder, slimmer shoulders!)
    float shHalfW = forceWardrobeMode ? 0.212f : 0.228f;
    Vector3 lSh = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, -shHalfW, 0.062f);
    Vector3 rSh = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f,  shHalfW, 0.062f);
    float uArmLen = 0.258f;
    float fArmLen = 0.258f;
    float maxArmReach = (uArmLen + fArmLen) * 0.94f;
    Vector3 lHandTgt = LocalToWorld(origin, fwdFlat, rgtFlat,
                                    pose.lHandOff.x * 0.80f, pose.lHandOff.y * 0.95f,
                                    std::clamp(0.36f + (pose.lHandOff.z - 0.65f) * 0.60f, 0.28f, 1.48f));
    Vector3 rHandTgt = LocalToWorld(origin, fwdFlat, rgtFlat,
                                    pose.rHandOff.x * 0.80f, pose.rHandOff.y * 0.95f,
                                    std::clamp(0.36f + (pose.rHandOff.z - 0.65f) * 0.60f, 0.28f, 1.48f));
    if (supineBlend > 0.01f) {
        Vector3 lHandTuck = LocalBasisToWorld(lSh, chestFwd, chestRgt, torsoUp, 0.20f, -0.14f, -0.10f);
        Vector3 rHandTuck = LocalBasisToWorld(rSh, chestFwd, chestRgt, torsoUp, 0.20f,  0.14f, -0.10f);
        lHandTgt = Add3(Scale3(lHandTgt, 1.0f - supineBlend), Scale3(lHandTuck, supineBlend));
        rHandTgt = Add3(Scale3(rHandTgt, 1.0f - supineBlend), Scale3(rHandTuck, supineBlend));
        lHandTgt.y = std::max(0.11f, lHandTgt.y);
        rHandTgt.y = std::max(0.11f, rHandTgt.y);
    }
    Vector3 lHand = clampReach(lSh, lHandTgt, maxArmReach);
    Vector3 rHand = clampReach(rSh, rHandTgt, maxArmReach);
    float lTuck = std::clamp(pose.lElbowTuck, 0.0f, 1.0f);
    float rTuck = std::clamp(pose.rElbowTuck, 0.0f, 1.0f);
    Vector3 lElbPole = Norm3(
        Add3(Scale3(torsoUp, -0.72f * lTuck),
             Add3(Scale3(chestFwd, -0.46f), Scale3(chestRgt, -(0.22f + 0.52f * (1.0f - lTuck))))),
        Scale3(chestRgt, -1.0f));
    Vector3 rElbPole = Norm3(
        Add3(Scale3(torsoUp, -0.72f * rTuck),
             Add3(Scale3(chestFwd, -0.46f), Scale3(chestRgt, +(0.22f + 0.52f * (1.0f - rTuck))))),
        chestRgt);
    Vector3 lElb = SolveTwoBoneIK(lSh, lHand, lElbPole, uArmLen, fArmLen);
    Vector3 rElb = SolveTwoBoneIK(rSh, rHand, rElbPole, uArmLen, fArmLen);

    // Record live 3D Swept Ribbon Motion Trails during active attacks!
    if (phase_ == DuelPhase::Fighting && poseOverride != nullptr && !demoActionFreeze_ && sim_.GetHitstopTimer() <= 0.0f) {
        int pIdx = isTupi ? 0 : 1;
        Color trailCol = accent;
        if (electricFist) trailCol = {88, 224, 255, 255};
        else if (fireFist) trailCol = {255, 134, 42, 255};
        else if (chainsawsActive) trailCol = {255, 86, 188, 255};

        auto recordLimbTrail = [&](int limbSlot, bool active, Vector3 jointA, Vector3 jointB, float tipExtend) {
            int slot = pIdx * 4 + limbSlot;
            if (!active) {
                prevTrailValid_[slot] = false;
                return;
            }
            Vector3 dir = Norm3(Sub3(jointB, jointA), fwdFlat);
            Vector3 tip = Add3(jointB, Scale3(dir, tipExtend));
            Vector3 base = Add3(Scale3(jointA, 0.45f), Scale3(jointB, 0.55f));
            if (prevTrailValid_[slot] && Len3(Sub3(tip, prevTrailTips_[slot])) > 0.03f) {
                MotionTrailQuad q{};
                q.tipA = prevTrailTips_[slot];
                q.baseA = prevTrailBases_[slot];
                q.tipB = tip;
                q.baseB = base;
                q.color = trailCol;
                q.maxLife = 0.14f;
                q.life = q.maxLife;
                trails3d_.push_back(q);
                if (trails3d_.size() > 72) {
                    trails3d_.erase(trails3d_.begin());
                }
            }
            prevTrailTips_[slot] = tip;
            prevTrailBases_[slot] = base;
            prevTrailValid_[slot] = true;
        };

        float rHandExt = chainsawsActive ? 0.46f : (prof.hasKatana ? 0.68f : 0.16f);
        float lHandExt = chainsawsActive ? 0.46f : 0.16f;
        recordLimbTrail(0, pose.trailRightHand, rElb, rHand, rHandExt);
        recordLimbTrail(1, pose.trailLeftHand,  lElb, lHand, lHandExt);
        recordLimbTrail(2, pose.trailRightFoot, rKnee, rFoot, 0.16f);
        recordLimbTrail(3, pose.trailLeftFoot,  lKnee, lFoot, 0.16f);
    }

    // Stylized Plush Fur PBR (velvet peach-fuzz silhouette rim + soft micro-fur grain, zero grid!)
    const PBRMaterialParams plushFur = DuelPBRRenderer::PresetPlushFur(0.76f, 0.62f);
    const PBRMaterialParams softCotton = DuelPBRRenderer::PresetPatternedCloth(ClothPattern::CottonKnit, 0.80f, 0.36f);
    const PBRMaterialParams pleatedCloth = DuelPBRRenderer::PresetPatternedCloth(ClothPattern::PleatedFolds, 0.78f, 0.40f);
    const PBRMaterialParams denimCloth = DuelPBRRenderer::PresetPatternedCloth(ClothPattern::DenimCanvas, 0.84f, 0.28f);

    // Helper for computing a right-handed orthonormal basis aligned with an arbitrary bone axis (eUp)
    auto makeAlignedBasis = [&](Vector3 dir, Vector3 fallbackFwd, Vector3& outFwd, Vector3& outRgt, Vector3& outUp) {
        outUp = Norm3(dir, torsoUp);
        outRgt = Norm3(Cross3(fallbackFwd, outUp), chestRgt);
        outFwd = Norm3(Cross3(outUp, outRgt), fallbackFwd);
    };

    // Pass 1: Full PBR Chibi 3D Tupi / Rara!
    pbr_.SetShadowPass(false);
    {
        auto setMat = [&](const PBRMaterialParams& mat) {
            pbr_.SetMaterial(mat);
        };

        // Helper for mathematically C1-seamless plush limb capsules (matching cylinder + end-cap radii = zero pinch or seam!)
        auto drawSeamlessLimb = [&](Vector3 a, Vector3 b, float r, Color col) {
            DrawLitLimb(a, b, r, col);
            DrawLitSphere(a, r, col);
            DrawLitSphere(b, r, col);
        };

        // Resolve active 3D Outfit: 14 Bespoke Fighting Style Uniforms (default) OR Rumah Tupi & Rara Wardrobe (R/U toggle)!
        const int playerIdx = isTupi ? 0 : 1;
        const bool useStyleUniform = !forceWardrobeMode && !useWardrobeCostume_[playerIdx];
        OutfitType activeOutfit = loadout.outfit;

        // 1. Soft Plush Chibi Torso + 14 Bespoke Fighting Style Uniforms / 10 Rumah Wardrobe Outfits!
        setMat(plushFur);
        Vector3 torsoMid = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.14f);
        DrawLitEllipsoid(torsoMid, chestFwd, chestRgt, torsoUp, 0.215f, 0.242f, 0.255f, furMain);

        auto drawFlatFlowingCape = [&](Color capeCol, Color collarCol) {
            setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
            Vector3 cCollar = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.02f, 0.0f, 0.125f);
            DrawLitEllipsoid(cCollar, chestFwd, chestRgt, torsoUp, 0.205f, 0.238f, 0.040f, collarCol);
            // Ornate golden shoulder clasps anchoring the 3D pleated cape!
            for (int side = -1; side <= 1; side += 2) {
                DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.115f, side * 0.165f, 0.105f),
                              0.032f, Palette::UI_GOLD);
            }
            setMat(DuelPBRRenderer::PresetFabric(0.74f, 0.36f));
            Vector3 capeTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.17f, 0.0f, 0.125f);
            Vector3 capeUpAxis = Norm3(Sub3(torsoUp, Scale3(pose.clothSway, 1.45f)), torsoUp);
            Vector3 cRgt = Norm3(Cross3(chestFwd, capeUpAxis), chestRgt);
            Vector3 cFwd = Norm3(Cross3(capeUpAxis, cRgt), chestFwd);
            DrawSculptedModel(gear_.pleatedCape, capeTop, cFwd, cRgt, capeUpAxis, 1.04f, capeCol);
        };

        auto drawShorts = [&](Color shortsCol, bool goldButtons) {
            setMat(denimCloth);
            Vector3 shortsPos = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.02f);
            DrawLitEllipsoid(shortsPos, pelvisFwd, pelvisRgt, torsoUp, 0.232f, 0.258f, 0.135f, shortsCol);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 hipPos = (side < 0) ? lHip : rHip;
                Vector3 knPos  = (side < 0) ? lKnee : rKnee;
                Vector3 cuff   = Add3(Scale3(hipPos, 0.56f), Scale3(knPos, 0.44f));
                drawSeamlessLimb(hipPos, cuff, 0.114f, shortsCol);
            }
            if (goldButtons) {
                setMat(DuelPBRRenderer::PresetMetal(0.22f, 0.92f));
                DrawLitSphere(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.225f, -0.052f, 0.035f), 0.022f, Palette::UI_GOLD);
                DrawLitSphere(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.225f,  0.052f, 0.035f), 0.022f, Palette::UI_GOLD);
            }
        };

        auto drawShortSleeves = [&](Color sleeveCol, Color cuffCol) {
            for (int side = -1; side <= 1; side += 2) {
                Vector3 shPos = (side < 0) ? lSh : rSh;
                Vector3 elbPos = (side < 0) ? lElb : rElb;
                Vector3 slvEnd = Add3(Scale3(shPos, 0.62f), Scale3(elbPos, 0.38f));
                drawSeamlessLimb(shPos, slvEnd, 0.104f, sleeveCol);
                DrawLitSphere(slvEnd, 0.100f, cuffCol);
            }
        };

        // Helper for athletic/martial full trousers down to upper shin
        auto drawMartialTrousers = [&](Color pantCol, Color stripeCol, bool hasStripe) {
            setMat(pleatedCloth);
            Vector3 pelvCol = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.02f);
            DrawLitEllipsoid(pelvCol, pelvisFwd, pelvisRgt, torsoUp, 0.234f, 0.260f, 0.138f, pantCol);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 hipPos = (side < 0) ? lHip : rHip;
                Vector3 knPos  = (side < 0) ? lKnee : rKnee;
                Vector3 ftPos  = (side < 0) ? lFoot : rFoot;
                Vector3 shinCuff = Add3(Scale3(knPos, 0.52f), Scale3(ftPos, 0.48f));
                drawSeamlessLimb(hipPos, knPos, 0.118f, pantCol);
                drawSeamlessLimb(knPos, shinCuff, 0.106f, pantCol);
                if (hasStripe) {
                    setMat(softCotton);
                    Vector3 sMid = Add3(Scale3(hipPos, 0.50f), Scale3(knPos, 0.50f));
                    DrawLitSphere(Add3(sMid, Scale3(pelvisRgt, side * 0.095f)), 0.032f, stripeCol);
                    Vector3 sLow = Add3(Scale3(knPos, 0.72f), Scale3(ftPos, 0.28f));
                    DrawLitSphere(Add3(sLow, Scale3(pelvisRgt, side * 0.088f)), 0.028f, stripeCol);
                    setMat(pleatedCloth);
                }
            }
        };

        if (useStyleUniform) {
            switch (f.fighter) {
                case FighterId::Ryuji: {
                    // 1. KARATE PETIR: Sleeveless torn-cuff white Mishima Gi + thick charcoal V-lapel + flowing gi hem!
                    Color giWhite = {246, 244, 238, 255};
                    Color lapelDark = {34, 38, 48, 255};
                    setMat(pleatedCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.165f),
                                     chestFwd, chestRgt, torsoUp, 0.238f, 0.264f, 0.206f, giWhite);
                    // Torn sleeveless shoulder fringe rings (classic Mishima/Karate sleeveless silhouette!)
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 shPos = (side < 0) ? lSh : rSh;
                        Vector3 shAxis = Norm3(Sub3((side < 0) ? lElb : rElb, shPos), chestRgt);
                        DrawSlimRing3D(Add3(shPos, Scale3(shAxis, 0.03f)), shAxis, 0.106f, 0.024f, giWhite, 14);
                    }
                    // Thick overlapping V-collar martial lapel
                    setMat(softCotton);
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 lTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.10f, side * 0.125f, 0.122f);
                        Vector3 lBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.228f, -side * 0.022f, 0.082f);
                        DrawOrganicBone(lTop, lBot, 0.030f, lapelDark);
                    }
                    setMat(pleatedCloth);
                    Vector3 giHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.095f), Scale3(pose.clothSway, 0.28f));
                    DrawLitCone(giHem, pelvisFwd, pelvisRgt, torsoUp, 0.288f, 0.258f, ColorBrightness(giWhite, -0.06f));
                    break;
                }
                case FighterId::Alina: {
                    // 2. SAYAP JET: Segmented White-Pink-Cyan Cyber-Valkyrie Bodysuit + Chest Core + Pleated Cyber Skirt!
                    Color pearlWhite = {246, 248, 255, 255};
                    Color cyberPink  = {224, 52, 134, 255};
                    Color cyberCyan  = {72, 238, 255, 255};
                    setMat(DuelPBRRenderer::PresetMetal(0.24f, 0.72f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.172f),
                                     chestFwd, chestRgt, torsoUp, 0.232f, 0.258f, 0.198f, pearlWhite);
                    // Sculpted magenta cyber-armor shoulder pauldrons & chest yoke
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, 0.0f, 0.112f),
                                     chestFwd, chestRgt, torsoUp, 0.192f, 0.228f, 0.044f, cyberPink);
                    for (int side = -1; side <= 1; side += 2) {
                        DrawLitEllipsoid((side < 0) ? lSh : rSh, chestFwd, chestRgt, torsoUp, 0.118f, 0.122f, 0.096f, cyberPink);
                    }
                    // Glowing cyan chest core emblem
                    setMat(DuelPBRRenderer::PresetEmissive(2.4f));
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.232f, 0.0f, 0.025f),
                                     chestFwd, chestRgt, torsoUp, 0.022f, 0.056f, 0.052f, cyberCyan);
                    // Pleated magenta cyber-skirt with glowing cyan energy hem!
                    setMat(pleatedCloth);
                    Vector3 skHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.105f), Scale3(pose.clothSway, 0.34f));
                    DrawLitCone(skHem, pelvisFwd, pelvisRgt, torsoUp, 0.304f, 0.338f, cyberPink);
                    setMat(DuelPBRRenderer::PresetEmissive(1.9f));
                    DrawSlimRing3D(Add3(skHem, Scale3(torsoUp, 0.020f)), torsoUp, 0.292f, 0.016f, cyberCyan, 24);
                    // Sleek metallic waist band
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.90f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.075f),
                                     pelvisFwd, pelvisRgt, torsoUp, 0.246f, 0.268f, 0.036f, pearlWhite);
                    break;
                }
                case FighterId::Taiga: {
                    // 3. TAEKWONDO: Crisp Pleated White Dobok with Thick Black V-Neck Collar & Pleated Skirt Hem!
                    Color dobokWhite = {246, 248, 255, 255};
                    setMat(pleatedCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.204f, dobokWhite);
                    drawShortSleeves(dobokWhite, {36, 62, 138, 255});
                    // Iconic Taekwondo black V-neck trim
                    setMat(softCotton);
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 vTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.08f, side * 0.132f, 0.125f);
                        Vector3 vTip = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.236f, 0.0f, -0.025f);
                        DrawOrganicBone(vTop, vTip, 0.028f, darkInk);
                    }
                    setMat(pleatedCloth);
                    Vector3 dobHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.092f), Scale3(pose.clothSway, 0.28f));
                    DrawLitCone(dobHem, pelvisFwd, pelvisRgt, torsoUp, 0.282f, 0.252f, ColorBrightness(dobokWhite, -0.05f));
                    break;
                }
                case FighterId::Bara: {
                    // 4. TINJU API: Crimson Leather Judo-Biker Vest + High Collar + Gold Shoulder Studs + Heavy Gold Chain Belt!
                    Color bikerRed = {188, 34, 42, 255};
                    Color charDark = {42, 46, 56, 255};
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.226f, 0.252f, 0.195f, charDark);
                    setMat(DuelPBRRenderer::PresetLeather(0.30f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, -0.004f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.242f, 0.268f, 0.198f, bikerRed);
                    // High upturned leather biker collar
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.02f, 0.0f, 0.132f),
                                     chestFwd, chestRgt, torsoUp, 0.206f, 0.236f, 0.062f, ColorBrightness(bikerRed, -0.14f));
                    // Open golden zipper lapel strips & golden shoulder studs
                    setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.96f));
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 lTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.13f, side * 0.105f, 0.118f);
                        Vector3 lBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.232f, side * 0.065f, 0.088f);
                        DrawOrganicBone(lTop, lBot, 0.018f, Palette::UI_GOLD);
                        DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.05f, side * 0.215f, 0.108f), 0.026f, Palette::UI_GOLD);
                    }
                    drawMartialTrousers(charDark, bikerRed, true);
                    // Heavy linked Golden Chain Belt around pelvis!
                    setMat(DuelPBRRenderer::PresetMetal(0.15f, 0.96f));
                    Vector3 chBase = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.078f);
                    for (int k = 0; k < 14; ++k) {
                        float a = static_cast<float>(k) * (2.0f * PI / 14.0f);
                        Vector3 linkPos = LocalBasisToWorld(chBase, pelvisFwd, pelvisRgt, torsoUp,
                                                            std::cos(a) * 0.248f, std::sin(a) * 0.270f, 0.0f);
                        DrawLitSphere(linkPos, 0.032f, Palette::UI_GOLD);
                    }
                    break;
                }
                case FighterId::Leon: {
                    // 5. BOXING: Satin Royal-Blue & Gold Trunks + Wide Gold Championship Waistband + Mini Shoulder Robe!
                    Color boxBlue = {40, 98, 212, 255};
                    Color satinGold = {248, 202, 56, 255};
                    // Athletic jersey undershirt + open mini boxing shoulder cape/shrug!
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.172f),
                                     chestFwd, chestRgt, torsoUp, 0.228f, 0.254f, 0.194f, {246, 248, 254, 255});
                    setMat(DuelPBRRenderer::PresetFabric(0.55f, 0.48f));
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.015f, 0.0f, 0.102f),
                                     chestFwd, chestRgt, torsoUp, 0.232f, 0.278f, 0.078f, boxBlue);
                    setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
                    DrawSlimRing3D(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.01f, 0.0f, 0.068f),
                                   torsoUp, 0.256f, 0.018f, satinGold, 22);
                    // Satin boxing shorts with vertical gold stripes
                    drawShorts(boxBlue, false);
                    setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.94f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.080f),
                                     pelvisFwd, pelvisRgt, torsoUp, 0.246f, 0.270f, 0.048f, satinGold);
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 hipPos = (side < 0) ? lHip : rHip;
                        Vector3 knPos  = (side < 0) ? lKnee : rKnee;
                        Vector3 mid = Add3(Scale3(hipPos, 0.65f), Scale3(knPos, 0.35f));
                        DrawLitSphere(Add3(mid, Scale3(pelvisRgt, side * 0.095f)), 0.034f, satinGold);
                    }
                    break;
                }
                case FighterId::Kael: {
                    // 6. CAPOEIRA: Brazilian Athletic Tank + Loose White Abada Trousers (Green-Yellow Stripes) + Braided Corda!
                    Color capGreen = {44, 168, 84, 255};
                    Color capGold  = {250, 212, 48, 255};
                    Color capWhite = {248, 246, 236, 255};
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.170f),
                                     chestFwd, chestRgt, torsoUp, 0.228f, 0.254f, 0.194f, capGreen);
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.115f),
                                     chestFwd, chestRgt, torsoUp, 0.184f, 0.208f, 0.036f, capGold);
                    drawMartialTrousers(capWhite, capGreen, true);
                    // Braided Tricolor Corda Belt (green/gold/blue beads around pelvis!)
                    const Color cordCols[3] = {capGreen, capGold, {44, 118, 224, 255}};
                    Vector3 cordBase = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.075f);
                    for (int k = 0; k < 15; ++k) {
                        float a = static_cast<float>(k) * (2.0f * PI / 15.0f);
                        setMat(softCotton);
                        DrawLitSphere(LocalBasisToWorld(cordBase, pelvisFwd, pelvisRgt, torsoUp,
                                                        std::cos(a) * 0.246f, std::sin(a) * 0.268f, 0.0f),
                                      0.028f, cordCols[k % 3]);
                    }
                    break;
                }
                case FighterId::Tariq: {
                    // 7. GURUN ELANG: Sand-Tan Tunic + Layered Brown Leather Tactical Vest & Triple Brass Buckles!
                    Color desertSand = {236, 222, 192, 255};
                    Color vestBrown  = {124, 78, 44, 255};
                    Color desertRed  = {186, 38, 48, 255};
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.172f),
                                     chestFwd, chestRgt, torsoUp, 0.226f, 0.252f, 0.192f, desertSand);
                    drawShortSleeves(desertSand, desertRed);
                    setMat(DuelPBRRenderer::PresetLeather(0.36f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, -0.005f, 0.0f, 0.164f),
                                     chestFwd, chestRgt, torsoUp, 0.240f, 0.266f, 0.188f, vestBrown);
                    // Diagonal leather chest bandolier + 3 metallic brass buckles!
                    Vector3 bandTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.14f, -0.14f, 0.11f);
                    Vector3 bandBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.22f,  0.14f, 0.08f);
                    DrawOrganicBone(bandTop, bandBot, 0.026f, ColorBrightness(vestBrown, -0.20f));
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    for (int b = 0; b < 3; ++b) {
                        float u = 0.22f + b * 0.28f;
                        Vector3 bp = Add3(Scale3(bandTop, 1.0f - u), Scale3(bandBot, u));
                        DrawLitBox(Add3(bp, Scale3(chestFwd, 0.018f)), chestFwd, chestRgt, torsoUp, 0.016f, 0.036f, 0.030f, Palette::UI_GOLD);
                    }
                    drawMartialTrousers({154, 126, 86, 255}, desertRed, false);
                    break;
                }
                case FighterId::Zara: {
                    // 8. MISTIS: Deep Plum-Violet Mystic Tunic + Crimson-Gold Chest Panel + Shoulder Shawl + Hip Sash!
                    Color mysticPlum = {92, 34, 134, 255};
                    Color mysticCrim = {164, 34, 76, 255};
                    setMat(pleatedCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.164f),
                                     chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.214f, mysticPlum);
                    drawShortSleeves(mysticCrim, Palette::UI_GOLD);
                    // Draped gold-trimmed shoulder shawl
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.0f, 0.0f, 0.116f),
                                     chestFwd, chestRgt, torsoUp, 0.218f, 0.252f, 0.056f, mysticCrim);
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.232f, 0.0f, 0.018f),
                                     chestFwd, chestRgt, torsoUp, 0.022f, 0.044f, 0.135f, Palette::UI_GOLD);
                    setMat(DuelPBRRenderer::PresetEmissive(2.2f));
                    DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.244f, 0.0f, 0.078f), 0.030f, {216, 88, 255, 255});
                    // Flowing mystic skirt/sash
                    setMat(pleatedCloth);
                    Vector3 mHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.105f), Scale3(pose.clothSway, 0.34f));
                    DrawLitCone(mHem, pelvisFwd, pelvisRgt, torsoUp, 0.295f, 0.315f, mysticPlum);
                    break;
                }
                case FighterId::Kenshin: {
                    // 9. SAMURAI: Lacquered Indigo-Crimson Cuirass (Do) + Gold Lacing Bands + Pleated Hakama!
                    Color samIndigo = {38, 42, 62, 255};
                    Color samRed    = {196, 40, 52, 255};
                    setMat(DuelPBRRenderer::PresetMetal(0.28f, 0.80f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.240f, 0.266f, 0.205f, samIndigo);
                    // 3 horizontal golden samurai armor lacing bands (Odoshi) across chest
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    for (int band = 0; band < 3; ++band) {
                        float bz = 0.115f + band * 0.055f;
                        DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.01f, 0.0f, bz),
                                         chestFwd, chestRgt, torsoUp, 0.242f, 0.268f, 0.014f, Palette::UI_GOLD);
                    }
                    setMat(softCotton);
                    drawShortSleeves(samIndigo, samRed);
                    // Deep pleated samurai Hakama skirt
                    setMat(pleatedCloth);
                    Vector3 hakHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.108f), Scale3(pose.clothSway, 0.28f));
                    DrawLitCone(hakHem, pelvisFwd, pelvisRgt, torsoUp, 0.302f, 0.278f, ColorBrightness(samIndigo, -0.08f));
                    break;
                }
                case FighterId::Meilin: {
                    // 10. KUNG FU: Crimson Silk Changshan + Mandarin Collar + 3 Gold Frog Buttons (Pankou) + Pleated Skirt!
                    Color silkRed  = {216, 40, 58, 255};
                    Color silkGold = {248, 202, 58, 255};
                    setMat(pleatedCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.234f, 0.260f, 0.200f, silkRed);
                    drawShortSleeves(silkRed, silkGold);
                    // High golden-trimmed Mandarin stand collar
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.125f),
                                     chestFwd, chestRgt, torsoUp, 0.188f, 0.214f, 0.048f, silkGold);
                    // 3 Traditional Horizontal Gold Frog Buttons (Pankou) down chest center!
                    setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
                    for (int fb = 0; fb < 3; ++fb) {
                        float fz = 0.068f - fb * 0.056f;
                        DrawLitBox(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.232f, 0.0f, fz),
                                   chestFwd, chestRgt, torsoUp, 0.016f, 0.082f, 0.016f, silkGold);
                        DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.240f, 0.0f, fz), 0.016f, silkGold);
                    }
                    // Gold-trimmed pleated kung fu skirt
                    setMat(pleatedCloth);
                    Vector3 kfHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.098f), Scale3(pose.clothSway, 0.34f));
                    DrawLitCone(kfHem, pelvisFwd, pelvisRgt, torsoUp, 0.296f, 0.312f, silkRed);
                    setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
                    DrawSlimRing3D(Add3(kfHem, Scale3(torsoUp, 0.020f)), torsoUp, 0.286f, 0.016f, silkGold, 22);
                    break;
                }
                case FighterId::Drago: {
                    // 11. NAGA: Iconic Canary-Yellow & Black Sleeveless Dragon Vest + Gold Dragon Chevrons + Black Trousers!
                    Color dragYel = {246, 202, 44, 255};
                    Color dragBlk = {30, 32, 38, 255};
                    setMat(pleatedCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.204f, dragYel);
                    // Black side piping & golden metallic dragon-scale chest chevrons!
                    setMat(DuelPBRRenderer::PresetLeather(0.32f));
                    for (int side = -1; side <= 1; side += 2) {
                        DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, side * 0.215f, -0.02f),
                                         chestFwd, chestRgt, torsoUp, 0.075f, 0.044f, 0.165f, dragBlk);
                    }
                    setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
                    for (int c = 0; c < 3; ++c) {
                        float cz = 0.065f - c * 0.052f;
                        for (int side = -1; side <= 1; side += 2) {
                            Vector3 pA = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.228f, 0.0f, cz - 0.018f);
                            Vector3 pB = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.208f, side * 0.088f, cz + 0.022f);
                            DrawOrganicBone(pA, pB, 0.014f, {255, 118, 36, 255});
                        }
                    }
                    drawMartialTrousers(dragBlk, dragYel, true);
                    break;
                }
                case FighterId::Sergei: {
                    // 12. SAMBO: Heavy Navy Canvas Kurtka Jacket + Crimson Lapels & Gold Epaulets + Sambo Shorts!
                    Color kurtNavy = {42, 58, 92, 255};
                    Color kurtRed  = {186, 38, 48, 255};
                    setMat(denimCloth);
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.240f, 0.266f, 0.206f, kurtNavy);
                    drawShortSleeves(kurtNavy, kurtRed);
                    // Reinforced crimson sambo jacket lapels
                    setMat(softCotton);
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 lTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.10f, side * 0.125f, 0.122f);
                        Vector3 lBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.230f, -side * 0.022f, 0.082f);
                        DrawOrganicBone(lTop, lBot, 0.030f, kurtRed);
                        // Commando gold shoulder epaulets
                        setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                        DrawLitBox(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, side * 0.195f, 0.115f),
                                   chestFwd, chestRgt, torsoUp, 0.048f, 0.082f, 0.020f, Palette::UI_GOLD);
                        setMat(softCotton);
                    }
                    drawShorts(ColorBrightness(kurtNavy, -0.14f), false);
                    break;
                }
                case FighterId::Titan: {
                    // 13. GULAT: Emerald-Gold Lucha Champion Singlet + Diagonal Gold Strap + Flowing Crimson Cape!
                    Color luchaGrn = {36, 154, 92, 255};
                    Color luchaRed = {206, 34, 48, 255};
                    setMat(DuelPBRRenderer::PresetLeather(0.32f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.160f),
                                     chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.218f, luchaGrn);
                    // Golden diagonal wrestler singlet strap across chest!
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    Vector3 sTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.12f, -0.15f, 0.118f);
                    Vector3 sBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.228f,  0.14f, 0.075f);
                    DrawOrganicBone(sTop, sBot, 0.032f, Palette::UI_GOLD);
                    drawFlatFlowingCape(luchaRed, Palette::UI_GOLD);
                    drawShorts(ColorBrightness(luchaGrn, -0.12f), false);
                    // Massive Golden Championship Belt (central plate + dual side plates!)
                    Vector3 bPos = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.068f);
                    setMat(DuelPBRRenderer::PresetLeather(0.30f));
                    DrawLitEllipsoid(bPos, pelvisFwd, pelvisRgt, torsoUp, 0.246f, 0.270f, 0.048f, darkInk);
                    setMat(DuelPBRRenderer::PresetMetal(0.15f, 0.96f));
                    for (int side = -1; side <= 1; side += 2) {
                        DrawLitBox(LocalBasisToWorld(bPos, pelvisFwd, pelvisRgt, torsoUp, 0.175f, side * 0.165f, 0.0f),
                                   pelvisFwd, pelvisRgt, torsoUp, 0.024f, 0.058f, 0.048f, Palette::UI_GOLD);
                    }
                    break;
                }
                case FighterId::Claire: {
                    // 14. SAVATE: Sleek Pearl-White & Rose-Crimson Integrale + Diagonal Silver Sash + Rose Waist Ruffle!
                    Color savWhite  = {248, 246, 254, 255};
                    Color savRose   = {206, 42, 78, 255};
                    Color savSilver = {212, 222, 238, 255};
                    setMat(DuelPBRRenderer::PresetLeather(0.28f));
                    DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.168f),
                                     chestFwd, chestRgt, torsoUp, 0.230f, 0.256f, 0.205f, savWhite);
                    drawShortSleeves(savWhite, savRose);
                    // High rose-gold collar
                    setMat(softCotton);
                    DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.122f),
                                     chestFwd, chestRgt, torsoUp, 0.184f, 0.210f, 0.042f, savRose);
                    // Diagonal metallic silver Savate chest sash!
                    setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.95f));
                    Vector3 svTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.13f,  0.145f, 0.115f);
                    Vector3 svBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.228f, -0.135f, 0.072f);
                    DrawOrganicBone(svTop, svBot, 0.026f, savSilver);
                    // Elegant rose-crimson pleated waist ruffle & white athletic shorts
                    drawShorts(savWhite, false);
                    setMat(pleatedCloth);
                    Vector3 rfHem = Add3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, -0.035f), Scale3(pose.clothSway, 0.30f));
                    DrawLitCone(rfHem, pelvisFwd, pelvisRgt, torsoUp, 0.286f, 0.185f, savRose);
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    DrawSlimRing3D(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.072f),
                                   torsoUp, 0.252f, 0.018f, savSilver, 22);
                    break;
                }
            }
        } else if (activeOutfit == OutfitType::Default) {
            if (isTupi) {
                Color teeCol    = {56, 152, 232, 255};
                Color teeTrim   = {252, 244, 224, 255};
                setMat(softCotton);
                Vector3 shirtPos = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.175f);
                DrawLitEllipsoid(shirtPos, chestFwd, chestRgt, torsoUp, 0.228f, 0.255f, 0.195f, teeCol);
                Vector3 collarPos = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.115f);
                DrawLitEllipsoid(collarPos, chestFwd, chestRgt, torsoUp, 0.178f, 0.202f, 0.042f, teeTrim);
                // Tailored stitched chest pocket with cream trim flap & golden button!
                Vector3 pocketPos = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.214f, 0.092f, -0.012f);
                DrawLitBox(pocketPos, chestFwd, chestRgt, torsoUp, 0.016f, 0.050f, 0.048f, ColorBrightness(teeCol, -0.14f));
                DrawLitBox(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.220f, 0.092f, 0.012f),
                           chestFwd, chestRgt, torsoUp, 0.014f, 0.054f, 0.016f, teeTrim);
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.88f));
                DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.230f, 0.092f, 0.008f), 0.012f, Palette::UI_GOLD);
                setMat(softCotton);
                drawShortSleeves(teeCol, teeTrim);
                drawShorts({124, 78, 46, 255}, true);
            } else {
                Color dressCol = {236, 92, 156, 255};
                Color puffCol  = {248, 134, 186, 255};
                Vector3 dressSway = Scale3(pose.clothSway, 0.35f);
                setMat(softCotton);
                Vector3 bodicePos = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.165f);
                DrawLitEllipsoid(bodicePos, chestFwd, chestRgt, torsoUp, 0.228f, 0.254f, 0.185f, dressCol);
                for (int side = -1; side <= 1; side += 2) {
                    DrawLitSphere((side < 0) ? lSh : rSh, 0.114f, puffCol);
                }
                setMat(pleatedCloth);
                Vector3 skirtHem = Add3(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.105f), dressSway);
                DrawLitCone(skirtHem, chestFwd, chestRgt, torsoUp, 0.305f, 0.345f, dressCol);
                setMat(softCotton);
                DrawLitEllipsoid(Add3(skirtHem, Scale3(torsoUp, 0.018f)), chestFwd, chestRgt, torsoUp, 0.285f, 0.295f, 0.024f, {255, 246, 250, 255});
                Vector3 collarCenter = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.115f);
                DrawLitEllipsoid(collarCenter, chestFwd, chestRgt, torsoUp, 0.175f, 0.205f, 0.036f, WHITE);
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 petal = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.145f, side * 0.075f, 0.095f);
                    DrawLitEllipsoid(petal, chestFwd, chestRgt, torsoUp, 0.055f, 0.078f, 0.026f, WHITE);
                }
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.85f));
                DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.218f, 0.0f, 0.078f), 0.026f, Palette::UI_GOLD);
                setMat(DuelPBRRenderer::PresetLeather(0.32f));
                Vector3 backBow = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, -0.235f, 0.0f, 0.075f);
                DrawLitSphere(backBow, 0.036f, bowCol);
                for (int side = -1; side <= 1; side += 2) {
                    DrawLitEllipsoid(LocalBasisToWorld(backBow, chestFwd, chestRgt, torsoUp, -0.02f, side * 0.068f, 0.012f),
                                     chestFwd, chestRgt, torsoUp, 0.028f, 0.062f, 0.044f, bowCol);
                }
            }
        } else if (activeOutfit == OutfitType::Sailor) {
            // Crisp Horizontal Navy-White Sailor Shirt (PatternedCloth::SailorStripes) + Red Sailor Knot + Navy Bottom!
            setMat(DuelPBRRenderer::PresetPatternedCloth(ClothPattern::SailorStripes, 0.80f, 0.35f));
            Vector3 shirtPos = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.175f);
            DrawLitEllipsoid(shirtPos, chestFwd, chestRgt, torsoUp, 0.232f, 0.258f, 0.200f, WHITE);
            drawShortSleeves(WHITE, {34, 92, 184, 255});
            setMat(softCotton);
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.02f, 0.0f, 0.112f),
                             chestFwd, chestRgt, torsoUp, 0.205f, 0.235f, 0.044f, {28, 76, 164, 255});
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.222f, 0.0f, 0.072f), 0.044f, Palette::UI_RED);
            if (isTupi) {
                drawShorts({28, 66, 142, 255}, false);
            } else {
                setMat(pleatedCloth);
                Vector3 skirtHem = Add3(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.105f), Scale3(pose.clothSway, 0.35f));
                DrawLitCone(skirtHem, chestFwd, chestRgt, torsoUp, 0.305f, 0.335f, {30, 74, 158, 255});
                setMat(softCotton);
                DrawLitEllipsoid(Add3(skirtHem, Scale3(torsoUp, 0.018f)), chestFwd, chestRgt, torsoUp, 0.285f, 0.295f, 0.024f, WHITE);
            }
        } else if (activeOutfit == OutfitType::WinterCoat) {
            // Cozy Quilted Winter Parka (PatternedCloth::QuiltedParka) + Fluffy White Fur Trim + Gold Buttons!
            Color parkaCol = isTupi ? Color{68, 146, 224, 255} : Color{108, 182, 240, 255};
            setMat(DuelPBRRenderer::PresetPatternedCloth(ClothPattern::QuiltedParka, 0.72f, 0.42f));
            Vector3 coatPos = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.145f);
            DrawLitEllipsoid(coatPos, chestFwd, chestRgt, torsoUp, 0.248f, 0.275f, 0.255f, parkaCol);
            // Full warm sleeves with white fur wrist cuffs
            for (int side = -1; side <= 1; side += 2) {
                Vector3 shPos = (side < 0) ? lSh : rSh;
                Vector3 elbPos = (side < 0) ? lElb : rElb;
                drawSeamlessLimb(shPos, elbPos, 0.092f, parkaCol);
            }
            // Fluffy plush white fur collar & bottom hem trim!
            setMat(plushFur);
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.125f),
                             chestFwd, chestRgt, torsoUp, 0.215f, 0.245f, 0.068f, {252, 252, 255, 255});
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.055f),
                             chestFwd, chestRgt, torsoUp, 0.242f, 0.268f, 0.054f, {252, 252, 255, 255});
            setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.248f, 0.0f, 0.025f), 0.025f, Palette::UI_GOLD);
            DrawLitSphere(LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.248f, 0.0f, 0.065f), 0.025f, Palette::UI_GOLD);
        } else if (activeOutfit == OutfitType::Explorer) {
            // Safari Explorer Khaki Canvas Vest (DenimCanvas) over cream shirt + dual pockets & cargo shorts!
            Color khaki = {196, 162, 108, 255};
            Color khakiDark = {144, 114, 68, 255};
            setMat(softCotton);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.175f),
                             chestFwd, chestRgt, torsoUp, 0.222f, 0.248f, 0.190f, {248, 240, 222, 255});
            drawShortSleeves({248, 240, 222, 255}, khaki);
            setMat(denimCloth);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, -0.005f, 0.0f, 0.165f),
                             chestFwd, chestRgt, torsoUp, 0.236f, 0.264f, 0.188f, khaki);
            for (int side = -1; side <= 1; side += 2) {
                DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.222f, side * 0.095f, -0.025f),
                                 chestFwd, chestRgt, torsoUp, 0.028f, 0.062f, 0.056f, khakiDark);
            }
            drawShorts(khakiDark, true);
        } else if (activeOutfit == OutfitType::HeroCape) {
            // Superhero Tunic with Golden Star Emblem + Sleek Flat Flowing Cape!
            Color suitCol = isTupi ? Color{46, 128, 236, 255} : Color{148, 86, 238, 255};
            Color capeCol = isTupi ? Color{224, 46, 54, 255} : Color{236, 68, 134, 255};
            setMat(softCotton);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.155f),
                             chestFwd, chestRgt, torsoUp, 0.234f, 0.260f, 0.225f, suitCol);
            drawShortSleeves(suitCol, Palette::UI_GOLD);
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.232f, 0.0f, 0.025f), 0.058f, Palette::UI_GOLD);
            drawFlatFlowingCape(capeCol, Palette::UI_GOLD);
            drawShorts(ColorBrightness(suitCol, -0.18f), false);
        } else if (activeOutfit == OutfitType::CaptainJersey) {
            // Champion Vertical-Striped Captain Jersey (PatternedCloth::JerseyStripes) + Gold V-Collar!
            Color teamCol = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
            setMat(DuelPBRRenderer::PresetPatternedCloth(ClothPattern::JerseyStripes, 0.78f, 0.36f));
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.170f),
                             chestFwd, chestRgt, torsoUp, 0.232f, 0.258f, 0.200f, teamCol);
            drawShortSleeves(WHITE, teamCol);
            setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, 0.0f, 0.116f),
                             chestFwd, chestRgt, torsoUp, 0.185f, 0.212f, 0.036f, Palette::UI_GOLD);
            drawShorts({36, 44, 62, 255}, false);
        } else if (activeOutfit == OutfitType::MartialGi) {
            // Tailored Martial Arts Dojo Gi (PleatedFolds Cotton + Contrast V-Lapel + Hakama Skirt/Pants!)
            const bool styleMode = !forceWardrobeMode && !useWardrobeCostume_[playerIdx];
            Color giCol = styleMode ? prof.outfitPrimary : Color{246, 244, 236, 255};
            Color lapelCol = styleMode ? prof.outfitSecondary : (isTupi ? Color{216, 74, 34, 255} : Color{226, 76, 144, 255});
            setMat(pleatedCloth);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.165f),
                             chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.205f, giCol);
            drawShortSleeves(giCol, lapelCol);
            // Overlapping V-Collar Martial Lapel!
            setMat(softCotton);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 lTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.11f, side * 0.12f, 0.12f);
                Vector3 lBot = LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.22f, -side * 0.02f, 0.08f);
                DrawOrganicBone(lTop, lBot, 0.028f, lapelCol);
            }
            // Flowing Gi lower skirt / hakama flap
            setMat(pleatedCloth);
            Vector3 giHem = Add3(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.095f), Scale3(pose.clothSway, 0.30f));
            DrawLitCone(giHem, chestFwd, chestRgt, torsoUp, 0.285f, 0.260f, styleMode ? ColorBrightness(giCol, -0.10f) : giCol);
        } else if (activeOutfit == OutfitType::ParkHoodie) {
            // Cozy Pastel Park Hoodie with rolled hood on back, kangaroo pocket & white drawstrings!
            Color hoodCol   = isTupi ? Color{252, 134, 86, 255} : Color{144, 222, 194, 255};
            Color pocketCol = ColorBrightness(hoodCol, -0.14f);
            setMat(softCotton);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.155f),
                             chestFwd, chestRgt, torsoUp, 0.242f, 0.268f, 0.220f, hoodCol);
            drawShortSleeves(hoodCol, WHITE);
            // Kangaroo front pocket
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, chestFwd, chestRgt, torsoUp, 0.224f, 0.0f, 0.095f),
                             chestFwd, chestRgt, torsoUp, 0.042f, 0.135f, 0.072f, pocketCol);
            // Cozy rolled hood collar resting behind neck + twin white drawstrings!
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.05f, 0.0f, 0.125f),
                             chestFwd, chestRgt, torsoUp, 0.225f, 0.245f, 0.068f, ColorBrightness(hoodCol, 0.10f));
            for (int side = -1; side <= 1; side += 2) {
                Vector3 sTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.205f, side * 0.052f, 0.115f);
                Vector3 sBot = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.228f, side * 0.058f, -0.015f);
                DrawOrganicBone(sTop, sBot, 0.013f, WHITE);
            }
            drawShorts({56, 68, 92, 255}, false);
        } else if (activeOutfit == OutfitType::RoyalTunic) {
            // Velvet Royal Tunic with golden trim, fluffy white ermine collar, ruby gem & sleek royal cape!
            Color royalCol = isTupi ? Color{44, 68, 162, 255} : Color{128, 44, 168, 255};
            Color capeCol  = isTupi ? Color{156, 28, 48, 255} : Color{106, 26, 148, 255};
            setMat(pleatedCloth);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.155f),
                             chestFwd, chestRgt, torsoUp, 0.236f, 0.262f, 0.225f, royalCol);
            drawShortSleeves(royalCol, Palette::UI_GOLD);
            // Fluffy white ermine collar + golden shoulder epaulettes + ruby brooch!
            setMat(plushFur);
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.122f),
                             chestFwd, chestRgt, torsoUp, 0.212f, 0.242f, 0.056f, {252, 248, 244, 255});
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.234f, 0.0f, 0.015f),
                             chestFwd, chestRgt, torsoUp, 0.022f, 0.036f, 0.145f, Palette::UI_GOLD);
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.228f, 0.0f, 0.095f), 0.036f, Palette::UI_RED);
            drawFlatFlowingCape(capeCol, Palette::UI_GOLD);
            drawShorts(ColorBrightness(royalCol, -0.22f), true);
        } else if (activeOutfit == OutfitType::GardenerOveralls) {
            // Trophy Unlockable (Kebun Zombie): Indigo Denim Overalls over fresh garden shirt + brass buttons + leaf sprout!
            Color shirtCol = isTupi ? Color{182, 232, 136, 255} : Color{255, 224, 146, 255};
            Color denimCol = {54, 102, 174, 255};
            setMat(softCotton);
            DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.175f),
                             chestFwd, chestRgt, torsoUp, 0.225f, 0.252f, 0.195f, shirtCol);
            drawShortSleeves(shirtCol, WHITE);
            // Indigo Denim Bib & Straps + Shorts
            drawShorts(denimCol, false);
            setMat(denimCloth);
            DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.185f, 0.0f, -0.025f),
                             chestFwd, chestRgt, torsoUp, 0.068f, 0.145f, 0.125f, denimCol);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 stTop = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.06f, side * 0.105f, 0.125f);
                Vector3 stBot = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.21f, side * 0.105f, 0.035f);
                DrawOrganicBone(stTop, stBot, 0.026f, denimCol);
                setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.94f));
                DrawLitSphere(stBot, 0.024f, Palette::UI_GOLD);
                setMat(denimCloth);
            }
            // Cute green garden sprout badge on chest pocket!
            setMat(DuelPBRRenderer::PresetFoliage(0.60f));
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.255f, -0.025f, -0.015f), 0.024f, {92, 206, 86, 255});
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.255f,  0.025f, -0.010f), 0.024f, {126, 228, 98, 255});
        }

        // Fixed-length hinged secondary helper: rotates a ribbon/ear/tail by clamped angular inertia (ZERO rubber stretch!)
        auto hingedTip = [](Vector3 root, Vector3 restOffset, Vector3 swayVec, float swayWeight) -> Vector3 {
            float fixedLen = Len3(restOffset);
            if (fixedLen < 0.0001f) return root;
            Vector3 restDir = Scale3(restOffset, 1.0f / fixedLen);
            Vector3 bentDir = Norm3(Add3(restDir, Scale3(swayVec, swayWeight)), restDir);
            return Add3(root, Scale3(bentDir, fixedLen));
        };

        // Fighting Style Waist Belt / Martial Sash! (Rotates authentically with pelvis hipYaw!)
        const bool hasCustomStyleBelt = useStyleUniform &&
            (f.fighter == FighterId::Alina || f.fighter == FighterId::Bara ||
             f.fighter == FighterId::Leon  || f.fighter == FighterId::Kael ||
             f.fighter == FighterId::Titan || f.fighter == FighterId::Claire);
        if ((!forceWardrobeMode || activeOutfit == OutfitType::MartialGi) &&
            !hasCustomStyleBelt && activeOutfit != OutfitType::WinterCoat && activeOutfit != OutfitType::GardenerOveralls) {
            setMat(DuelPBRRenderer::PresetLeather(0.42f));
            Vector3 beltPos = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.0f, 0.0f, 0.075f);
            DrawLitEllipsoid(beltPos, pelvisFwd, pelvisRgt, torsoUp, 0.244f, 0.266f, 0.044f, styleSec);
            Vector3 knotPos = LocalBasisToWorld(beltPos, pelvisFwd, pelvisRgt, torsoUp, 0.228f, 0.0f, -0.008f);
            DrawLitSphere(knotPos, 0.046f, styleSec);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 restOff = Sub3(LocalBasisToWorld(knotPos, pelvisFwd, pelvisRgt, torsoUp, 0.04f, side * 0.068f, -0.17f), knotPos);
                Vector3 tailTip = hingedTip(knotPos, restOff, pose.ribbonSway, 1.85f);
                DrawOrganicBone(knotPos, tailTip, 0.026f, styleSec);
            }
        }

        // 2. Smooth Tapered Plush Chibi Legs + Pivoting Detailed Sneakers (Tupi) / Mary-Jane Shoes (Rara)!
        setMat(plushFur);
        // Fuller tapered chibi thighs & shins matched to exact 0.87 seamless frustum tangency!
        DrawHumanLimb(lHip, lKnee, 0.106f, 0.092f, furMain);
        DrawHumanLimb(rHip, rKnee, 0.106f, 0.092f, furMain);
        Color shinCol = (f.fighter == FighterId::Taiga) ? Color{242, 246, 255, 255} : furMain;
        if (f.fighter == FighterId::Taiga) setMat(softCotton);
        DrawHumanLimb(lKnee, lFoot, 0.092f, 0.080f, shinCol);
        DrawHumanLimb(rKnee, rFoot, 0.092f, 0.080f, shinCol);

        auto drawDetailedFootwear = [&](Vector3 footPos, Vector3 kneePos, float footYaw, float heelLift) {
            // Rotate shoe horizontally by planted foot pivot yaw + pitch forward onto toe ball during rear heel lift!
            float cf = std::cos(footYaw), sfY = std::sin(footYaw);
            Vector3 fFwd0 = Norm3(Add3(Scale3(fwdFlat, cf), Scale3(rgtFlat, sfY)), fwdFlat);
            Vector3 fRgt  = Norm3(Add3(Scale3(rgtFlat, cf), Scale3(fwdFlat, -sfY)), rgtFlat);
            float hPitch = std::clamp(heelLift * 4.5f, 0.0f, 0.42f);
            float chP = std::cos(hPitch), shP = std::sin(hPitch);
            Vector3 fUp  = Norm3(Add3(Scale3(upWorld, chP), Scale3(fFwd0, shP)), upWorld);
            // When foot is lifted into a kick or airborne dropkick, orient shoe naturally along shin axis!
            float airLift = std::clamp((footPos.y - origin.y - 0.16f) / 0.26f, 0.0f, 1.0f);
            if (airLift > 0.01f) {
                Vector3 upShin = Norm3(Sub3(kneePos, footPos), upWorld);
                if (std::fabs(pose.hipYaw) > 0.65f && pose.supportFoot != 0) {
                    // Roundhouse / spinning kick: point toes outward (plantarflexion) so the instep strikes cleanly!
                    Vector3 kickOut = Norm3(Sub3(footPos, kneePos), fFwd0);
                    Vector3 fFwdKick = Norm3(Add3(Scale3(fFwd0, 1.0f - airLift * 0.72f), Scale3(kickOut, airLift * 0.72f)), fFwd0);
                    fRgt = Norm3(Cross3(fFwdKick, upWorld), fRgt);
                    fUp  = Norm3(Cross3(fRgt, fFwdKick), upWorld);
                    fFwd0 = fFwdKick;
                } else {
                    // Front kick / Hopkick / Dropkick: align ankle along shin so the sole drives forward into opponent!
                    fUp = Norm3(Add3(Scale3(fUp, 1.0f - airLift * 0.85f), Scale3(upShin, airLift * 0.85f)), upWorld);
                }
            }
            Vector3 fFwd = Norm3(Cross3(fUp, fRgt), fFwd0);
            Vector3 shoeCenter = Add3(footPos, Add3(Scale3(fFwd, 0.048f), Scale3(upWorld, heelLift * 0.45f * (1.0f - airLift))));
            // Bespoke Fighting Style Footwear Accents (Boxing high-tops, Desert boots, Sambo straps, Capoeira ribbons, Savate!)
            if (useStyleUniform && f.fighter == FighterId::Leon) {
                // High-top laced royal-blue & white boxing boots
                Vector3 bootTop = Add3(Scale3(footPos, 0.48f), Scale3(kneePos, 0.52f));
                setMat(DuelPBRRenderer::PresetLeather(0.32f));
                drawSeamlessLimb(footPos, bootTop, 0.092f, {42, 100, 214, 255});
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawLitEllipsoid(bootTop, fFwd, fRgt, fUp, 0.098f, 0.098f, 0.022f, Palette::UI_GOLD);
            } else if (useStyleUniform && f.fighter == FighterId::Tariq) {
                // Cuffed saddle-brown leather desert boots with brass ankle buckle
                Vector3 bootTop = Add3(Scale3(footPos, 0.55f), Scale3(kneePos, 0.45f));
                setMat(DuelPBRRenderer::PresetLeather(0.38f));
                drawSeamlessLimb(footPos, bootTop, 0.094f, {118, 72, 42, 255});
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawLitEllipsoid(bootTop, fFwd, fRgt, fUp, 0.099f, 0.099f, 0.020f, Palette::UI_GOLD);
            } else if (useStyleUniform && f.fighter == FighterId::Sergei) {
                // Navy-crimson strapped Sambo wrestling boots
                Vector3 bootTop = Add3(Scale3(footPos, 0.58f), Scale3(kneePos, 0.42f));
                setMat(DuelPBRRenderer::PresetLeather(0.36f));
                drawSeamlessLimb(footPos, bootTop, 0.093f, {42, 58, 92, 255});
                DrawLitEllipsoid(Add3(Scale3(footPos, 0.72f), Scale3(kneePos, 0.28f)), fFwd, fRgt, fUp, 0.098f, 0.098f, 0.022f, {186, 38, 48, 255});
            } else if (useStyleUniform && f.fighter == FighterId::Kael) {
                // Festive green-gold Capoeira ankle ribbons
                Vector3 ankPos = Add3(Scale3(footPos, 0.75f), Scale3(kneePos, 0.25f));
                setMat(softCotton);
                DrawLitEllipsoid(ankPos, fFwd, fRgt, fUp, 0.096f, 0.096f, 0.026f, {44, 168, 84, 255});
                DrawLitEllipsoid(Add3(ankPos, Scale3(fUp, 0.026f)), fFwd, fRgt, fUp, 0.094f, 0.094f, 0.018f, {250, 212, 48, 255});
            }
            if (isTupi) {
                // Sporty Chunky Chibi Sneakers: rubber outsole tread + curved midsole + sculpted tongue + 3D cross-laces + gold eyelets!
                Color upperCol = (useStyleUniform && f.fighter == FighterId::Tariq) ? Color{118, 72, 42, 255}
                               : (useStyleUniform && f.fighter == FighterId::Leon)  ? Color{42, 100, 214, 255}
                               : (useStyleUniform && f.fighter == FighterId::Claire)? Color{246, 244, 252, 255}
                               : ((f.fighter == FighterId::Ryuji || f.fighter == FighterId::Kael) ? Color{236, 98, 44, 255} : styleSec);
                Vector3 cuffPos = Add3(Scale3(footPos, 0.76f), Scale3(kneePos, 0.24f));
                setMat(softCotton);
                DrawLitEllipsoid(cuffPos, fFwd, fRgt, fUp, 0.092f, 0.092f, 0.044f, WHITE);
                setMat(DuelPBRRenderer::PresetLeather(0.36f));
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, 0.014f)), fFwd, fRgt, fUp, 0.148f, 0.106f, 0.074f, upperCol);
                // Sculpted sneaker tongue & textured dark rubber outsole tread rim!
                DrawLitEllipsoid(Add3(shoeCenter, Add3(Scale3(fFwd, -0.012f), Scale3(fUp, 0.074f))),
                                 fFwd, fRgt, fUp, 0.044f, 0.056f, 0.030f, ColorBrightness(upperCol, 0.14f));
                setMat(DuelPBRRenderer::PresetLeather(0.62f));
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, -0.056f)), fFwd, fRgt, fUp, 0.160f, 0.114f, 0.016f, {48, 52, 64, 255});
                // Crisp curved white rubber midsole
                setMat(softCotton);
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, -0.036f)), fFwd, fRgt, fUp, 0.156f, 0.110f, 0.026f, {248, 250, 255, 255});
                // Bright white sneaker toe cap & side speed stripes
                DrawLitEllipsoid(Add3(shoeCenter, Add3(Scale3(fFwd, 0.104f), Scale3(fUp, -0.008f))),
                                 fFwd, fRgt, fUp, 0.062f, 0.086f, 0.050f, WHITE);
                for (int side = -1; side <= 1; side += 2) {
                    DrawLitEllipsoid(Add3(shoeCenter, Add3(Scale3(fRgt, side * 0.102f), Scale3(fUp, 0.008f))),
                                     fFwd, fRgt, fUp, 0.068f, 0.012f, 0.020f, Palette::UI_GOLD);
                }
                // 3D cross-laces + metallic gold eyelet studs
                for (int l = 0; l < 2; ++l) {
                    Vector3 lPos = Add3(shoeCenter, Add3(Scale3(fFwd, 0.024f + l * 0.038f), Scale3(fUp, 0.068f - l * 0.010f)));
                    setMat(softCotton);
                    DrawLitEllipsoid(lPos, fFwd, fRgt, fUp, 0.015f, 0.058f, 0.013f, WHITE);
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    DrawLitSphere(Add3(lPos, Scale3(fRgt, -0.052f)), 0.011f, Palette::UI_GOLD);
                    DrawLitSphere(Add3(lPos, Scale3(fRgt,  0.052f)), 0.011f, Palette::UI_GOLD);
                }
            } else {
                // Cute Ruffled White Ankle Socks + Glossy Sculpted Mary-Jane / Savate Shoes with tread sole, strap & gold buckle!
                Vector3 sockPos = Add3(Scale3(footPos, 0.72f), Scale3(kneePos, 0.28f));
                setMat(softCotton);
                DrawLitEllipsoid(sockPos, fFwd, fRgt, fUp, 0.094f, 0.094f, 0.052f, WHITE);
                DrawLitEllipsoid(Add3(sockPos, Scale3(fUp, 0.034f)), fFwd, fRgt, fUp, 0.106f, 0.106f, 0.024f, {255, 242, 248, 255});
                Color mjCol = (useStyleUniform && f.fighter == FighterId::Claire) ? Color{206, 42, 78, 255}
                            : (useStyleUniform && f.fighter == FighterId::Leon)   ? Color{42, 100, 214, 255}
                            : (useStyleUniform && f.fighter == FighterId::Tariq)  ? Color{118, 72, 42, 255}
                            : Color{224, 62, 132, 255};
                float toeScale = (useStyleUniform && f.fighter == FighterId::Claire) ? 0.158f : 0.140f;
                setMat(DuelPBRRenderer::PresetLeather(0.24f));
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, 0.010f)), fFwd, fRgt, fUp, toeScale, 0.100f, 0.068f, mjCol);
                setMat(DuelPBRRenderer::PresetLeather(0.56f));
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, -0.052f)), fFwd, fRgt, fUp, toeScale + 0.006f, 0.106f, 0.014f, {74, 48, 66, 255});
                setMat(softCotton);
                DrawLitEllipsoid(Add3(shoeCenter, Scale3(fUp, -0.036f)), fFwd, fRgt, fUp, toeScale + 0.004f, 0.104f, 0.020f, {252, 240, 246, 255});
                setMat(DuelPBRRenderer::PresetLeather(0.28f));
                DrawLitEllipsoid(Add3(shoeCenter, Add3(Scale3(fFwd, 0.016f), Scale3(fUp, 0.058f))),
                                 fFwd, fRgt, fUp, 0.024f, 0.098f, 0.020f, {255, 198, 224, 255});
                setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
                DrawLitBox(Add3(shoeCenter, Add3(Scale3(fFwd, 0.020f), Scale3(fUp, 0.064f))),
                           fFwd, fRgt, fUp, 0.016f, 0.024f, 0.016f, Palette::UI_GOLD);
                DrawLitSphere(Add3(shoeCenter, Add3(Scale3(fFwd, 0.022f), Scale3(fUp, 0.066f))), 0.013f, WHITE);
            }
        };
        drawDetailedFootwear(lFoot, lKnee, pose.lFootYaw, pose.lFootHeelLift);
        drawDetailedFootwear(rFoot, rKnee, pose.rFootYaw, pose.rFootHeelLift);

        // 3. Smooth Tapered Plush Chibi Arms & Sculpted Fighting Gloves (Fingerless Martial Wraps OR Padded Pro Mitts!)
        setMat(plushFur);
        DrawHumanLimb(lSh, lElb, 0.090f, 0.078f, furMain);
        DrawHumanLimb(rSh, rElb, 0.090f, 0.078f, furMain);
        DrawHumanLimb(lElb, lHand, 0.078f, 0.068f, furMain);
        DrawHumanLimb(rElb, rHand, 0.078f, 0.068f, furMain);

        const bool fingerlessMartial = (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Kenshin ||
                                        f.fighter == FighterId::Taiga || f.fighter == FighterId::Meilin ||
                                        f.fighter == FighterId::Zara  || f.fighter == FighterId::Drago ||
                                        f.fighter == FighterId::Kael);
        float gloveR = (f.fighter == FighterId::Bara || f.fighter == FighterId::Leon) ? 0.120f : 0.098f;
        auto drawSculptedGlove = [&](Vector3 elb, Vector3 hand, float sideSign) {
            Vector3 gDir = Norm3(Sub3(hand, elb), chestFwd);
            Vector3 gFwd, gRgt, gUp;
            makeAlignedBasis(gDir, torsoUp, gFwd, gRgt, gUp);
            if (forceWardrobeMode) {
                // Cute bare plush squirrel / bunny paws in Rumah Wardrobe (zero fighting gloves!)
                setMat(plushFur);
                DrawLitEllipsoid(hand, gFwd, gRgt, gUp, gloveR * 0.88f, gloveR * 0.94f, gloveR * 0.98f, furMain);
                for (int fi = -1; fi <= 1; ++fi) {
                    Vector3 fPos = Add3(hand, Add3(Scale3(gUp, gloveR * 0.68f), Scale3(gRgt, static_cast<float>(fi) * gloveR * 0.38f)));
                    DrawLitSphere(fPos, gloveR * 0.32f, furMain);
                }
                Vector3 thumbPos = Add3(hand, Add3(Scale3(chestRgt, -sideSign * gloveR * 0.58f), Scale3(torsoUp, gloveR * 0.28f)));
                DrawLitEllipsoid(thumbPos, gFwd, gRgt, gUp, gloveR * 0.38f, gloveR * 0.42f, gloveR * 0.50f, furMain);
                return;
            }
            if (fingerlessMartial) {
                // Fingerless Martial Arts Knuckle Guard: exposed cute furry paw tips + cushioned leather dorsal guard + taped wrist!
                setMat(plushFur);
                DrawLitEllipsoid(hand, gFwd, gRgt, gUp, gloveR * 0.90f, gloveR * 0.96f, gloveR * 1.02f, furMain);
                // Sculpted paw fingertips curling slightly forward
                for (int fi = -1; fi <= 1; ++fi) {
                    Vector3 fPos = Add3(hand, Add3(Scale3(gUp, gloveR * 0.72f), Scale3(gRgt, static_cast<float>(fi) * gloveR * 0.42f)));
                    DrawLitSphere(fPos, gloveR * 0.34f, furMain);
                }
                Vector3 thumbPos = Add3(hand, Add3(Scale3(chestRgt, -sideSign * gloveR * 0.62f), Scale3(torsoUp, gloveR * 0.30f)));
                DrawLitEllipsoid(thumbPos, gFwd, gRgt, gUp, gloveR * 0.40f, gloveR * 0.44f, gloveR * 0.52f, furMain);
                // Padded leather dorsal knuckle guard strapped over the back of the paw!
                setMat(DuelPBRRenderer::PresetLeather(0.28f));
                DrawLitEllipsoid(Add3(hand, Add3(Scale3(gFwd, gloveR * 0.24f), Scale3(gUp, gloveR * 0.16f))),
                                 gFwd, gRgt, gUp, gloveR * 0.86f, gloveR * 1.04f, gloveR * 0.66f, gloveCol);
                DrawLitEllipsoid(Add3(hand, Add3(Scale3(gFwd, gloveR * 0.40f), Scale3(gUp, gloveR * 0.42f))),
                                 gFwd, gRgt, gUp, gloveR * 0.60f, gloveR * 0.88f, gloveR * 0.30f, ColorBrightness(gloveCol, 0.14f));
            } else {
                // Full Cushioned Pro Fighting Mitts (Boxing / Power / Cyber-Jet / Wrestling!)
                setMat(DuelPBRRenderer::PresetLeather(0.28f));
                DrawLitEllipsoid(hand, gFwd, gRgt, gUp, gloveR * 0.98f, gloveR * 1.04f, gloveR * 1.10f, gloveCol);
                DrawLitEllipsoid(Add3(hand, Scale3(gUp, gloveR * 0.42f)), gFwd, gRgt, gUp, gloveR * 0.72f, gloveR * 0.88f, gloveR * 0.44f, ColorBrightness(gloveCol, 0.12f));
                Vector3 thumbPos = Add3(hand, Add3(Scale3(chestRgt, -sideSign * gloveR * 0.64f), Scale3(torsoUp, gloveR * 0.34f)));
                DrawLitEllipsoid(thumbPos, gFwd, gRgt, gUp, gloveR * 0.44f, gloveR * 0.50f, gloveR * 0.58f, gloveCol);
            }
            // Layered stitched wrist wrap cuff + accent tape
            Vector3 cuffPos = Add3(Scale3(hand, 0.72f), Scale3(elb, 0.28f));
            setMat(softCotton);
            DrawLitEllipsoid(cuffPos, gFwd, gRgt, gUp, gloveR * 0.84f, gloveR * 0.84f, gloveR * 0.46f, accent);
            DrawLitEllipsoid(Add3(Scale3(hand, 0.64f), Scale3(elb, 0.36f)), gFwd, gRgt, gUp, gloveR * 0.78f, gloveR * 0.78f, gloveR * 0.22f, WHITE);
        };
        drawSculptedGlove(lElb, lHand, -1.0f);
        drawSculptedGlove(rElb, rHand,  1.0f);

        // 4. Sculpted 2D-to-3D SDF Storybook Squirrel Tail (Tupi) OR Multi-Puff Fluffy Cotton Bunny Tail (Rara)!
        setMat(plushFur);
        Color sculptTint = (f.hitFlashTimer > 0.04f) ? Color{255, 255, 255, 255} : WHITE;
        if (isTupi) {
            // Critically-damped angular yaw + pitch inertia anchored to rotated pelvisFwd/Rgt (ZERO stretching!)
            float swayRgt = pose.tailSway.x * pelvisRgt.x + pose.tailSway.z * pelvisRgt.z;
            float swayUp  = pose.tailSway.y;
            float wagYaw   = std::clamp(std::sin(t * 4.5f) * 0.14f + swayRgt * 1.45f, -0.34f, 0.34f);
            float wagPitch = std::clamp(swayUp * 1.15f, -0.22f, 0.22f);
            float cw = std::cos(wagYaw), sw = std::sin(wagYaw);
            Vector3 tailFwd0 = Norm3(Add3(Scale3(pelvisFwd, cw), Scale3(pelvisRgt, sw)), pelvisFwd);
            Vector3 tailRgt  = Norm3(Add3(Scale3(pelvisRgt, cw), Scale3(pelvisFwd, -sw)), pelvisRgt);
            float cpT = std::cos(wagPitch), spT = std::sin(wagPitch);
            Vector3 tailUp  = Norm3(Add3(Scale3(torsoUp, cpT), Scale3(tailFwd0, spT)), torsoUp);
            Vector3 tailFwd = Norm3(Cross3(tailUp, tailRgt), tailFwd0);
            Vector3 tailBase = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, -0.17f, 0.0f, 0.04f);
            DrawSculptedModel(tupiTailModel_, tailBase, tailFwd, tailRgt, tailUp, 1.06f, sculptTint);
        } else {
            Vector3 pomRest = Sub3(LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, -0.26f, 0.0f, 0.05f), pelvis);
            Vector3 pomPos = hingedTip(pelvis, pomRest, pose.tailSway, 0.65f);
            DrawLitSphere(pomPos, 0.125f, WHITE);
            DrawLitSphere(LocalBasisToWorld(pomPos, pelvisFwd, pelvisRgt, torsoUp, -0.045f,  0.058f,  0.032f), 0.072f, {255, 248, 252, 255});
            DrawLitSphere(LocalBasisToWorld(pomPos, pelvisFwd, pelvisRgt, torsoUp, -0.045f, -0.058f,  0.032f), 0.072f, {255, 248, 252, 255});
            DrawLitSphere(LocalBasisToWorld(pomPos, pelvisFwd, pelvisRgt, torsoUp, -0.052f,  0.000f, -0.048f), 0.074f, WHITE);
        }

        // 5. Sculpted 2D-to-3D SDF Organic Head (Oriented via headFwd/headRgt for natural ~50% shoulder follow!)
        setMat(plushFur);
        Vector3 neckPos = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.01f, 0.0f, 0.405f);
        DrawLitSphere(neckPos, 0.130f, furMain);

        constexpr float kHeadScale = 1.08f;
        if (isTupi) {
            DrawSculptedModel(tupiHeadModel_, head, headFwd, headRgt, torsoUp, kHeadScale, sculptTint);
        } else {
            DrawSculptedModel(raraHeadModel_, head, headFwd, headRgt, torsoUp, kHeadScale, sculptTint);

            // Rara Articulated Sculpted Concave Bunny Ears (rigid fixed-length angular tilt via pose.earSway — ZERO stretch!)
            for (int side = -1; side <= 1; side += 2) {
                float s = static_cast<float>(side);
                float earBounce = std::sin(t * 4.2f + s * 0.6f) * 0.032f;
                Vector3 eBase = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, -0.015f, s * 0.132f, 0.252f);
                Vector3 restAxis = Norm3(Add3(Scale3(torsoUp, 0.94f),
                                              Add3(Scale3(headRgt, s * 0.28f + earBounce), Scale3(headFwd, -0.06f))), torsoUp);
                Vector3 earAxis = Norm3(Add3(restAxis, Scale3(pose.earSway, 1.35f)), restAxis);
                Vector3 eFwd, eRgt, eUp;
                makeAlignedBasis(earAxis, headFwd, eFwd, eRgt, eUp);
                DrawSculptedModel(raraEarModel_, eBase, eFwd, eRgt, eUp, 1.06f, sculptTint);
            }

            // Signature Centered Mint Ribbon Bow nestled cleanly above Rara's forehead curls (fixed-length hinged tails!)
            setMat(DuelPBRRenderer::PresetLeather(0.32f));
            Vector3 bowCen = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.128f, 0.0f, 0.300f);
            DrawLitSphere(bowCen, 0.044f, bowCol);
            DrawLitEllipsoid(LocalBasisToWorld(bowCen, headFwd, headRgt, torsoUp, -0.008f, -0.076f, 0.022f),
                             headFwd, headRgt, torsoUp, 0.038f, 0.082f, 0.058f, bowCol);
            DrawLitEllipsoid(LocalBasisToWorld(bowCen, headFwd, headRgt, torsoUp, -0.008f,  0.076f, 0.022f),
                             headFwd, headRgt, torsoUp, 0.038f, 0.082f, 0.058f, bowCol);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 rRest = Sub3(LocalBasisToWorld(bowCen, headFwd, headRgt, torsoUp, -0.015f, side * 0.052f, -0.085f), bowCen);
                Vector3 rTail = hingedTip(bowCen, rRest, pose.ribbonSway, 1.45f);
                DrawOrganicBone(bowCen, rTail, 0.018f, bowCol);
            }
        }

        // 6. Seated Facial Features on Sculpted SDF Clay (Full 6-State Reactive FaceMood + Rage Glow!)
        {
            enum class FaceMood { Neutral, AttackFocus, HitShock, Knockout, Victory };
            FaceMood mood = FaceMood::Neutral;
            if (f.state == FighterActionState::Victory) {
                mood = FaceMood::Victory;
            } else if (f.state == FighterActionState::Knockdown || f.hp <= 0) {
                mood = FaceMood::Knockout;
            } else if (f.state == FighterActionState::HitStun || f.state == FighterActionState::Airborne) {
                mood = FaceMood::HitShock;
            } else if (f.state == FighterActionState::Attacking || f.state == FighterActionState::BlockStun) {
                mood = FaceMood::AttackFocus;
            }
            const bool fierce = (mood == FaceMood::AttackFocus);
            const bool shock  = (mood == FaceMood::HitShock);
            const bool koFace = (mood == FaceMood::Knockout);
            const bool happy  = (mood == FaceMood::Victory);
            const bool rageEyes = f.IsInRage() && !koFace;
            const bool heavyMove = fierce && (f.currentMove.damage >= 16.0f || f.currentMove.launchVelY > 0.1f ||
                                              f.currentMove.id == MoveId::RageArt || f.currentMove.id == MoveId::ForwardPunch);
            float blinkPhase = std::fmod(t + (isTupi ? 0.4f : 2.1f), 3.6f);
            bool blinking = (mood == FaceMood::Neutral && blinkPhase > 3.48f);

            // Cute tiny Anime Chibi button nose seated cleanly on the smooth rounded muzzle (accounting for kHeadScale=1.08!)
            setMat(DuelPBRRenderer::PresetEye());
            float noseFwd = isTupi ? 0.354f : 0.340f;
            float noseUp  = isTupi ? -0.056f : -0.060f;
            Vector3 nosePos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, noseFwd, 0.0f, noseUp);
            Color noseCol = isTupi ? Color{64, 30, 16, 255} : Color{242, 104, 152, 255};
            DrawLitEllipsoid(nosePos, headFwd, headRgt, torsoUp,
                             0.020f, isTupi ? 0.032f : 0.027f, 0.020f, noseCol);
            setMat(DuelPBRRenderer::PresetEmissive(1.4f));
            DrawLitSphere(LocalBasisToWorld(nosePos, headFwd, headRgt, torsoUp, 0.016f, 0.009f, 0.008f), 0.006f, WHITE);

            // Adorable Closed ':3' Anime Chibi Smile (ZERO creepy gaping mouth hole or bucktooth!)
            float mouthFwd = isTupi ? 0.348f : 0.334f;
            float mouthUp  = isTupi ? -0.102f : -0.104f;
            Color mouthInk = isTupi ? Color{72, 32, 18, 255} : Color{112, 42, 72, 255};
            if (fierce) {
                // Focused small anime shout mouth during Duel attacks only
                setMat(plushFur);
                Vector3 mPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd, 0.0f, mouthUp - 0.004f);
                float shoutW = heavyMove ? 0.044f : 0.034f;
                float shoutH = heavyMove ? 0.030f : 0.022f;
                DrawLitEllipsoid(mPos, headFwd, headRgt, torsoUp, 0.016f, shoutW, shoutH, {118, 40, 56, 255});
                DrawLitEllipsoid(LocalBasisToWorld(mPos, headFwd, headRgt, torsoUp, 0.011f, 0.0f, -shoutH * 0.35f),
                                 headFwd, headRgt, torsoUp, 0.010f, shoutW * 0.65f, shoutH * 0.45f, {248, 132, 152, 255});
            } else if (shock || koFace) {
                // Cute small surprised 'o' mouth when hit/KO
                setMat(plushFur);
                Vector3 mPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd, 0.0f, mouthUp - 0.004f);
                DrawLitEllipsoid(mPos, headFwd, headRgt, torsoUp, 0.016f, 0.026f, 0.030f, {118, 40, 56, 255});
            } else {
                // Sweet closed ':3' anime squirrel/bunny smile (2 crisp curved arcs hugging the rounded muzzle!)
                setMat(DuelPBRRenderer::PresetEye());
                Vector3 mCenter  = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd + 0.008f, 0.0f, mouthUp + 0.012f);
                Vector3 mStemTop = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, noseFwd + 0.004f,  0.0f, noseUp - 0.012f);
                DrawOrganicBone(mStemTop, mCenter, 0.0052f, mouthInk);
                for (int side = -1; side <= 1; side += 2) {
                    float s = static_cast<float>(side);
                    Vector3 mDip = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd + 0.004f, s * 0.026f, mouthUp - 0.006f);
                    Vector3 mTip = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd - 0.008f, s * (happy ? 0.056f : 0.048f), mouthUp + (happy ? 0.014f : 0.007f));
                    DrawOrganicBone(mCenter, mDip, 0.0068f, mouthInk);
                    DrawOrganicBone(mDip, mTip, 0.0064f, mouthInk);
                }
                // Tiny rosy happy crescent tucked gently beneath ':3' ONLY when celebrating Victory!
                if (happy) {
                    setMat(plushFur);
                    Vector3 hPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, mouthFwd + 0.002f, 0.0f, mouthUp - 0.014f);
                    DrawLitEllipsoid(hPos, headFwd, headRgt, torsoUp, 0.012f, 0.026f, 0.018f, {246, 128, 150, 255});
                }
            }

            // Big Sparkling Anime Chibi Oval Eyes (ZERO creepy wide white sclera! Flush curvature-hugging!)
            Color eyeDark  = isTupi ? Color{44, 20, 12, 255}  : Color{52, 18, 38, 255};
            Color irisGlow = isTupi ? Color{212, 118, 38, 255} : Color{236, 76, 146, 255};
            Color rageCol  = isTupi ? Color{255, 196, 54, 255} : Color{88, 236, 255, 255};
            Color lashInk  = isTupi ? Color{54, 24, 14, 255}  : Color{64, 22, 44, 255};
            Color browCol  = isTupi ? Color{128, 62, 24, 255} : Color{188, 86, 126, 255};
            float lookRgt = 0.0f;
            float lookUp  = 0.0f;
            if (phase_ == DuelPhase::Fighting) {
                const auto& opp = sim_.GetFighter(isTupi ? PlayerId::Rara : PlayerId::Tupi);
                Vector3 toOpp = Norm3(Sub3({opp.pos.x, opp.pos.y + 0.95f, opp.pos.z}, head), headFwd);
                float dotR = toOpp.x * headRgt.x + toOpp.y * headRgt.y + toOpp.z * headRgt.z;
                float dotU = toOpp.x * torsoUp.x + toOpp.y * torsoUp.y + toOpp.z * torsoUp.z;
                lookRgt = std::clamp(dotR * 0.016f, -0.014f, 0.014f);
                lookUp  = std::clamp(dotU * 0.012f, -0.010f, 0.010f);
            }
            // Exact 1.08x-scaled mochi face surface coordinates for flush sparkling anime eyes!
            float eyeFwd = isTupi ? 0.308f : 0.298f;
            float eyeRgt = isTupi ? 0.118f : 0.116f;
            float eyeUp  = isTupi ? 0.008f : 0.006f;
            for (int side = -1; side <= 1; side += 2) {
                float s = static_cast<float>(side);
                Vector3 eyePos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, eyeFwd, s * eyeRgt, eyeUp);
                // Tilt each eye slightly outward (~17 deg) to hug the rounded chibi cheek curvature seamlessly!
                float eyYaw = s * 0.30f;
                float ce = std::cos(eyYaw), se = std::sin(eyYaw);
                Vector3 eFwd = Norm3(Add3(Scale3(headFwd, ce), Scale3(headRgt, se)), headFwd);
                Vector3 eRgt = Norm3(Add3(Scale3(headRgt, ce), Scale3(headFwd, -se)), headRgt);

                setMat(DuelPBRRenderer::PresetEye());
                if (happy) {
                    // Sweet joyful anime (^_^) smiling eyes!
                    Vector3 eIn  = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f, -s * 0.044f, -0.012f);
                    Vector3 eTop = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.024f,  0.000f,     0.024f);
                    Vector3 eOut = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f,  s * 0.044f, -0.012f);
                    DrawOrganicBone(eIn, eTop, 0.011f, lashInk);
                    DrawOrganicBone(eTop, eOut, 0.011f, lashInk);
                } else if (blinking) {
                    Vector3 eIn  = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f, -s * 0.044f,  0.002f);
                    Vector3 eMid = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.022f,  0.000f,    -0.008f);
                    Vector3 eOut = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f,  s * 0.044f,  0.002f);
                    DrawOrganicBone(eIn, eMid, 0.010f, lashInk);
                    DrawOrganicBone(eMid, eOut, 0.010f, lashInk);
                } else if (koFace) {
                    // Squeezed cute >_< dizzy eyes on Knockdown / KO!
                    Vector3 eIn  = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.024f, -s * 0.036f,  0.000f);
                    Vector3 eTop = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f,  s * 0.042f,  0.032f);
                    Vector3 eBot = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.018f,  s * 0.042f, -0.032f);
                    DrawOrganicBone(eIn, eTop, 0.011f, lashInk);
                    DrawOrganicBone(eIn, eBot, 0.011f, lashInk);
                } else if (shock) {
                    // Cute anime surprised O_O eyes
                    DrawLitEllipsoid(eyePos, eFwd, eRgt, torsoUp, 0.022f, 0.056f, 0.068f, WHITE);
                    Vector3 pinPos = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.016f, lookRgt, lookUp);
                    DrawLitEllipsoid(pinPos, eFwd, eRgt, torsoUp, 0.014f, 0.024f, 0.030f, eyeDark);
                    setMat(DuelPBRRenderer::PresetEmissive(1.8f));
                    DrawLitSphere(LocalBasisToWorld(pinPos, eFwd, eRgt, torsoUp, 0.014f, s * 0.008f, 0.010f), 0.010f, WHITE);
                } else {
                    // Rich Dark Velvet Oval Anime Chibi Eye (NO wide white sclera!) + Luminous Lower Iris Crescent + Twin Sparkles!
                    float eyeH = fierce ? 0.064f : 0.074f;
                    Vector3 baseEye = LocalBasisToWorld(eyePos, eFwd, eRgt, torsoUp, 0.006f, lookRgt * 0.4f, lookUp * 0.4f);
                    // Main deep espresso/berry oval eye hugging the smooth cheek
                    DrawLitEllipsoid(baseEye, eFwd, eRgt, torsoUp, 0.022f, 0.054f, eyeH, eyeDark);

                    // Warm glowing lower iris crescent (gives unmistakable anime chibi warmth & soul!)
                    Vector3 glowPos = LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.009f, lookRgt * 0.3f, -0.022f + lookUp * 0.3f);
                    if (rageEyes) setMat(DuelPBRRenderer::PresetEmissive(2.2f));
                    DrawLitEllipsoid(glowPos, eFwd, eRgt, torsoUp, 0.015f, 0.038f, 0.034f, rageEyes ? rageCol : irisGlow);

                    // Soft dark upper pupil depth center
                    setMat(DuelPBRRenderer::PresetEye());
                    Vector3 pupPos = LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.013f, lookRgt * 0.4f, 0.006f + lookUp * 0.4f);
                    DrawLitEllipsoid(pupPos, eFwd, eRgt, torsoUp, 0.013f, 0.032f, 0.036f, eyeDark);

                    // Twin crisp white anime star catchlights (big upper highlight + tiny lower sparkle dot!)
                    setMat(DuelPBRRenderer::PresetEmissive(1.9f));
                    DrawLitEllipsoid(LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.020f, -0.016f + lookRgt * 0.25f, 0.026f + lookUp * 0.25f),
                                     eFwd, eRgt, torsoUp, 0.008f, 0.019f, 0.023f, WHITE);
                    DrawLitSphere(LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.021f, 0.017f + lookRgt * 0.25f, -0.020f + lookUp * 0.25f),
                                  0.0095f, WHITE);

                    // Focused upper eyelid slant ONLY during Duel fierce attacks
                    if (fierce) {
                        setMat(plushFur);
                        Color lidCol = isTupi ? Color{252, 238, 214, 255} : furMain;
                        Vector3 lidPos = LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.010f, -s * 0.004f, 0.050f);
                        DrawLitEllipsoid(lidPos, eFwd, eRgt, torsoUp, 0.024f, 0.056f, 0.022f, lidCol);
                    }

                    // Delicate single curved anime eyelash flick hugging Rara's outer eye corner
                    if (!isTupi) {
                        setMat(DuelPBRRenderer::PresetEye());
                        Vector3 lashBase = LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.012f, s * 0.042f, 0.032f);
                        Vector3 lashTip  = LocalBasisToWorld(baseEye, eFwd, eRgt, torsoUp, 0.004f, s * 0.068f, 0.050f);
                        DrawOrganicBone(lashBase, lashTip, 0.0072f, lashInk);
                    }
                }
                // Soft, thin, warm fur-matched anime chibi eyebrows hugging the brow contour!
                setMat(plushFur);
                float browInUp  = fierce ? 0.090f : (shock ? 0.132f : (happy ? 0.124f : 0.114f));
                float browOutUp = fierce ? 0.122f : (shock ? 0.124f : (happy ? 0.116f : 0.106f));
                Vector3 browIn  = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, eyeFwd + 0.004f, s * 0.078f, browInUp);
                Vector3 browOut = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, eyeFwd - 0.016f, s * 0.150f, browOutUp);
                DrawOrganicBone(browIn, browOut, 0.0068f, browCol);
            }

            // 7. Premium Rumah Tupi & Rara 3D Accessories (Metallic Rim Frames, Strapped Backpack, 3D Scarf & Goggles!)
            if (loadout.accessory == AccessoryType::RoundGlasses || loadout.accessory == AccessoryType::StarShades) {
                bool isStar = (loadout.accessory == AccessoryType::StarShades);
                Color frameCol = isStar ? Palette::UI_GOLD : Color{54, 62, 78, 255};
                Color lensCol  = isStar ? Color{255, 86, 152, 220} : Color{176, 232, 255, 145};
                for (int side = -1; side <= 1; side += 2) {
                    float s = static_cast<float>(side);
                    Vector3 lensPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.342f, s * 0.124f, 0.020f);
                    // Metallic rim ring + glossy lens + temple arm wrapping to ear!
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    DrawSlimRing3D(lensPos, headFwd, isStar ? 0.080f : 0.074f, 0.014f, frameCol, isStar ? 10 : 20);
                    Vector3 templeEnd = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.04f, s * 0.285f, 0.044f);
                    DrawOrganicBone(Add3(lensPos, Scale3(headRgt, s * 0.072f)), templeEnd, 0.008f, frameCol);
                    setMat(DuelPBRRenderer::PresetEye());
                    DrawLitEllipsoid(Sub3(lensPos, Scale3(headFwd, 0.004f)), headFwd, headRgt, torsoUp,
                                     0.008f, 0.066f, 0.064f, lensCol);
                }
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawOrganicBone(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.346f, -0.052f, 0.026f),
                                LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.346f,  0.052f, 0.026f),
                                0.010f, frameCol);
            } else if (loadout.accessory == AccessoryType::Scarf) {
                setMat(softCotton);
                Color scarfCol = isTupi ? Color{234, 64, 68, 255} : Color{242, 74, 128, 255};
                Vector3 scNeck = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.140f);
                DrawLitEllipsoid(scNeck, chestFwd, chestRgt, torsoUp, 0.215f, 0.238f, 0.062f, scarfCol);
                DrawLitEllipsoid(Add3(scNeck, Scale3(torsoUp, 0.032f)), chestFwd, chestRgt, torsoUp, 0.200f, 0.222f, 0.024f, Palette::UI_GOLD);
                // 3D wavy multi-fold draped scarf tail!
                Vector3 scTop = LocalBasisToWorld(scNeck, chestFwd, chestRgt, torsoUp, -0.14f, 0.08f, 0.01f);
                Vector3 scUp = Norm3(Sub3(torsoUp, Scale3(pose.clothSway, 1.35f)), torsoUp);
                Vector3 scRgt = Norm3(Cross3(chestFwd, scUp), chestRgt);
                Vector3 scFwd = Norm3(Cross3(scUp, scRgt), chestFwd);
                DrawSculptedModelEx(gear_.pleatedCape, scTop, scFwd, scRgt, scUp, {0.75f, 0.52f, 0.36f}, scarfCol);
            } else if (loadout.accessory == AccessoryType::MiniBackpack && !wingsFlared) {
                // Detailed 3D Adventurer Backpack with front zipped pocket, gold clasp & dual shoulder straps!
                Color packCol  = isTupi ? Color{198, 114, 48, 255} : Color{102, 202, 174, 255};
                Color flapCol  = isTupi ? Color{248, 202, 82, 255} : Color{246, 152, 198, 255};
                Color strapCol = isTupi ? Color{112, 66, 34, 255}  : Color{226, 98, 154, 255};
                Vector3 bpPos = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.245f, 0.0f, -0.015f);
                setMat(denimCloth);
                DrawLitBox(bpPos, chestFwd, chestRgt, torsoUp, 0.105f, 0.148f, 0.160f, packCol);
                DrawLitEllipsoid(Add3(bpPos, Scale3(torsoUp, 0.088f)), chestFwd, chestRgt, torsoUp, 0.108f, 0.152f, 0.068f, flapCol);
                // Lower front zipped utility pocket
                DrawLitBox(LocalBasisToWorld(bpPos, chestFwd, chestRgt, torsoUp, -0.085f, 0.0f, -0.065f),
                           chestFwd, chestRgt, torsoUp, 0.042f, 0.112f, 0.062f, ColorBrightness(packCol, -0.14f));
                // Dual shoulder straps wrapping cleanly over shoulders!
                setMat(DuelPBRRenderer::PresetLeather(0.42f));
                for (int side = -1; side <= 1; side += 2) {
                    float s = static_cast<float>(side);
                    Vector3 stBack = LocalBasisToWorld(bpPos, chestFwd, chestRgt, torsoUp, 0.04f, s * 0.115f, 0.115f);
                    Vector3 stTop  = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.04f, s * 0.165f, 0.135f);
                    Vector3 stFrt  = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.195f, s * 0.145f, -0.035f);
                    DrawOrganicBone(stBack, stTop, 0.024f, strapCol);
                    DrawOrganicBone(stTop, stFrt, 0.022f, strapCol);
                }
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawLitBox(LocalBasisToWorld(bpPos, chestFwd, chestRgt, torsoUp, -0.112f, 0.0f, 0.025f),
                           chestFwd, chestRgt, torsoUp, 0.016f, 0.030f, 0.032f, Palette::UI_GOLD);
            } else if (loadout.accessory == AccessoryType::Bowtie) {
                Color bCol = isTupi ? Palette::UI_RED : Color{68, 206, 174, 255};
                setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
                Vector3 bCen = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.232f, 0.0f, 0.095f);
                DrawLitSphere(bCen, 0.030f, Palette::UI_GOLD);
                setMat(DuelPBRRenderer::PresetLeather(0.28f));
                for (int side = -1; side <= 1; side += 2) {
                    DrawLitEllipsoid(LocalBasisToWorld(bCen, chestFwd, chestRgt, torsoUp, -0.008f, side * 0.060f, 0.0f),
                                     chestFwd, chestRgt, torsoUp, 0.024f, 0.062f, 0.042f, bCol);
                }
            } else if (loadout.accessory == AccessoryType::PilotGoggles) {
                // Brass Aviator Goggles with true metallic rim rings, riveted bridge & cyan glass domes!
                setMat(DuelPBRRenderer::PresetLeather(0.45f));
                Vector3 gBand = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.158f);
                DrawLitEllipsoid(gBand, headFwd, headRgt, torsoUp, 0.292f, 0.322f, 0.034f, {104, 62, 34, 255});
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 gPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.272f, side * 0.105f, 0.168f);
                    setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                    DrawSlimRing3D(Add3(gPos, Scale3(headFwd, 0.022f)), headFwd, 0.066f, 0.020f, Palette::UI_GOLD, 20);
                    setMat(DuelPBRRenderer::PresetEye());
                    DrawLitEllipsoid(Add3(gPos, Scale3(headFwd, 0.018f)), headFwd, headRgt, torsoUp,
                                     0.022f, 0.054f, 0.052f, {118, 228, 255, 235});
                }
                setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
                DrawOrganicBone(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.292f, -0.042f, 0.168f),
                                LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.292f,  0.042f, 0.168f),
                                0.012f, Palette::UI_GOLD);
            }
        }

        // 8. Premium 3D Rumah Headwear OR Bespoke Fighting Style Headgear, Armor & Belts!
        bool hasCustomHat = (forceWardrobeMode || useWardrobeCostume_[playerIdx]) && (loadout.headwear != HeadwearType::Default);
        if (hasCustomHat) {
            Vector3 hatBase = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.0f, 0.0f, 0.238f);
            if (loadout.headwear == HeadwearType::Hat || loadout.headwear == HeadwearType::IndyFedora) {
                // Sculpted Creased-Crown Curved-Brim Adventurer / Cowboy Hat (custom DuelGearMesh!)
                bool isIndy = (loadout.headwear == HeadwearType::IndyFedora);
                Color hatCol = isIndy
                    ? (isTupi ? Color{154, 102, 58, 255} : Color{234, 198, 148, 255})
                    : (isTupi ? Color{176, 108, 58, 255} : Color{252, 214, 112, 255});
                setMat(denimCloth);
                DrawSculptedModel(gear_.sculptedHat, hatBase, headFwd, headRgt, torsoUp, 1.05f, hatCol);
            } else if (loadout.headwear == HeadwearType::Crown) {
                // Scalloped 6-Point Royal Crown with Crimson Velvet Dome & Multi-Gem Inlay!
                setMat(DuelPBRRenderer::PresetFabric(0.80f, 0.35f));
                DrawLitEllipsoid(Add3(hatBase, Scale3(torsoUp, 0.042f)), headFwd, headRgt, torsoUp, 0.162f, 0.172f, 0.088f, {178, 26, 46, 255});
                setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.96f));
                DrawSlimRing3D(Add3(hatBase, Scale3(torsoUp, 0.025f)), torsoUp, 0.185f, 0.036f, Palette::UI_GOLD, 24);
                for (int k = 0; k < 6; ++k) {
                    float a = k * (2.0f * PI / 6.0f);
                    Vector3 spPos = LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, std::cos(a) * 0.175f, std::sin(a) * 0.175f, 0.042f);
                    DrawLitCone(spPos, headFwd, headRgt, torsoUp, 0.040f, 0.125f, Palette::UI_GOLD);
                    DrawLitSphere(Add3(spPos, Scale3(torsoUp, 0.128f)), 0.018f, WHITE);
                }
                setMat(DuelPBRRenderer::PresetEye());
                DrawLitSphere(LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.198f,  0.000f, 0.028f), 0.028f, Palette::UI_RED);
                DrawLitSphere(LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.145f,  0.135f, 0.028f), 0.022f, {58, 178, 255, 255});
                DrawLitSphere(LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.145f, -0.135f, 0.028f), 0.022f, {72, 234, 146, 255});
            } else if (loadout.headwear == HeadwearType::PartyHat) {
                setMat(softCotton);
                Color pCol = isTupi ? Color{56, 198, 186, 255} : Color{176, 92, 246, 255};
                DrawLitCone(hatBase, headFwd, headRgt, torsoUp, 0.185f, 0.34f, pCol);
                setMat(plushFur);
                DrawLitSphere(Add3(hatBase, Scale3(torsoUp, 0.345f)), 0.056f, Palette::UI_GOLD);
            } else if (loadout.headwear == HeadwearType::WizardHat) {
                Color wiz = {112, 62, 184, 255};
                setMat(pleatedCloth);
                DrawLitEllipsoid(hatBase, headFwd, headRgt, torsoUp, 0.37f, 0.38f, 0.034f, wiz);
                Vector3 wFwd, wRgt, wUp;
                makeAlignedBasis(Add3(torsoUp, Scale3(headRgt, 0.22f)), headFwd, wFwd, wRgt, wUp);
                DrawLitCone(Add3(hatBase, Scale3(torsoUp, 0.015f)), wFwd, wRgt, wUp, 0.21f, 0.38f, wiz);
                setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
                DrawLitEllipsoid(Add3(hatBase, Scale3(torsoUp, 0.045f)), headFwd, headRgt, torsoUp, 0.22f, 0.225f, 0.030f, Palette::UI_GOLD);
            } else if (loadout.headwear == HeadwearType::Bandana) {
                if (isTupi) {
                    setMat(softCotton);
                    Vector3 hbPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.155f);
                    DrawLitEllipsoid(hbPos, headFwd, headRgt, torsoUp, 0.292f, 0.322f, 0.046f, Palette::UI_RED);
                    Vector3 hbBack = LocalBasisToWorld(hbPos, headFwd, headRgt, torsoUp, -0.27f, 0.0f, 0.0f);
                    DrawLitSphere(hbBack, 0.042f, Palette::UI_RED);
                    for (int side = -1; side <= 1; side += 2) {
                        Vector3 hbRest = Sub3(LocalBasisToWorld(hbBack, headFwd, headRgt, torsoUp, -0.26f, side * 0.12f, -0.09f), hbBack);
                        Vector3 tip = hingedTip(hbBack, hbRest, pose.ribbonSway, 1.85f);
                        DrawOrganicBone(hbBack, tip, 0.028f, Palette::UI_RED);
                    }
                } else {
                    const Color flCols[5] = {Palette::UI_RED, Palette::UI_GOLD, WHITE, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
                    setMat(softCotton);
                    for (int k = 0; k < 5; ++k) {
                        float a = -0.85f + k * 0.425f;
                        Vector3 fp = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, std::cos(a) * 0.255f, std::sin(a) * 0.275f, 0.195f);
                        DrawLitSphere(fp, 0.056f, flCols[k]);
                        DrawLitSphere(Add3(fp, Scale3(headFwd, 0.032f)), 0.024f, Palette::UI_GOLD);
                    }
                }
            } else if (loadout.headwear == HeadwearType::CowHorns) {
                setMat(plushFur);
                DrawLitEllipsoid(hatBase, headFwd, headRgt, torsoUp, 0.24f, 0.26f, 0.095f, WHITE);
                DrawLitSphere(LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.12f, -0.10f, 0.04f), 0.064f, darkInk);
                setMat(DuelPBRRenderer::PresetLeather(0.28f));
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 hBase = LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.02f, side * 0.18f, 0.02f);
                    Vector3 hFwd, hRgt, hUp;
                    makeAlignedBasis(Add3(Scale3(torsoUp, 0.85f), Scale3(headRgt, side * 0.65f)), headFwd, hFwd, hRgt, hUp);
                    DrawLitCone(hBase, hFwd, hRgt, hUp, 0.054f, 0.19f, {252, 218, 128, 255});
                }
            } else if (loadout.headwear == HeadwearType::KnightHelm) {
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.95f));
                DrawLitEllipsoid(Add3(hatBase, Scale3(torsoUp, -0.02f)), headFwd, headRgt, torsoUp, 0.28f, 0.30f, 0.145f, {194, 206, 224, 255});
                DrawLitEllipsoid(LocalBasisToWorld(hatBase, headFwd, headRgt, torsoUp, 0.18f, 0.0f, -0.04f),
                                 headFwd, headRgt, torsoUp, 0.12f, 0.22f, 0.045f, Palette::UI_GOLD);
                setMat(plushFur);
                DrawLitEllipsoid(Add3(hatBase, Scale3(torsoUp, 0.165f)), headFwd, headRgt, torsoUp, 0.18f, 0.055f, 0.088f, isTupi ? Palette::UI_RED : Palette::RARA_PRIMARY);
            } else if (loadout.headwear == HeadwearType::DetectiveHat) {
                setMat(denimCloth);
                Color detCol = {142, 108, 74, 255};
                DrawLitEllipsoid(hatBase, headFwd, headRgt, torsoUp, 0.36f, 0.28f, 0.036f, detCol);
                DrawLitEllipsoid(Add3(hatBase, Scale3(torsoUp, 0.075f)), headFwd, headRgt, torsoUp, 0.24f, 0.25f, 0.105f, detCol);
                DrawLitSphere(Add3(hatBase, Scale3(torsoUp, 0.175f)), 0.032f, darkInk);
            } else if (loadout.headwear == HeadwearType::DojoHeadband) {
                setMat(softCotton);
                Vector3 hbPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.155f);
                DrawLitEllipsoid(hbPos, headFwd, headRgt, torsoUp, 0.302f, 0.328f, 0.046f, WHITE);
                setMat(DuelPBRRenderer::PresetEmissive(1.4f));
                DrawLitSphere(LocalBasisToWorld(hbPos, headFwd, headRgt, torsoUp, 0.296f, 0.0f, 0.0f), 0.038f, Palette::UI_RED);
                setMat(softCotton);
                Vector3 hbBack = LocalBasisToWorld(hbPos, headFwd, headRgt, torsoUp, -0.27f, 0.0f, 0.0f);
                DrawLitSphere(hbBack, 0.040f, WHITE);
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 hbRest = Sub3(LocalBasisToWorld(hbBack, headFwd, headRgt, torsoUp, -0.26f, side * 0.11f, -0.09f), hbBack);
                    Vector3 tip = hingedTip(hbBack, hbRest, pose.ribbonSway, 1.85f);
                    DrawOrganicBone(hbBack, tip, 0.028f, WHITE);
                }
            }
        } else if (forceWardrobeMode) {
            // Pure Rumah Tupi & Rara mode: keep clean ears / Rara's mint bow when HeadwearType::Default!
        } else if (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Taiga ||
                   f.fighter == FighterId::Leon  || f.fighter == FighterId::Drago ||
                   f.fighter == FighterId::Bara) {
            Color hbCol = (f.fighter == FighterId::Ryuji) ? WHITE
                        : (f.fighter == FighterId::Taiga ? Color{226, 48, 52, 255}
                        : (f.fighter == FighterId::Leon ? Color{54, 128, 242, 255}
                        : (f.fighter == FighterId::Bara ? Color{188, 34, 42, 255} : Color{248, 206, 48, 255})));
            setMat(f.fighter == FighterId::Bara ? DuelPBRRenderer::PresetLeather(0.32f) : softCotton);
            Vector3 hbPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.155f);
            DrawLitEllipsoid(hbPos, headFwd, headRgt, torsoUp, 0.300f, 0.326f, 0.044f, hbCol);
            if (f.fighter == FighterId::Bara) {
                // Street Brawler golden metallic brow stud plate!
                setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.96f));
                DrawLitBox(LocalBasisToWorld(hbPos, headFwd, headRgt, torsoUp, 0.296f, 0.0f, 0.0f),
                           headFwd, headRgt, torsoUp, 0.020f, 0.068f, 0.032f, Palette::UI_GOLD);
            } else {
                Vector3 hbBack = LocalBasisToWorld(hbPos, headFwd, headRgt, torsoUp, -0.265f, 0.0f, 0.0f);
                DrawLitSphere(hbBack, 0.042f, hbCol);
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 hbRest = Sub3(LocalBasisToWorld(hbBack, headFwd, headRgt, torsoUp, -0.26f, side * 0.12f, -0.09f), hbBack);
                    Vector3 tip = hingedTip(hbBack, hbRest, pose.ribbonSway, 1.85f);
                    DrawOrganicBone(hbBack, tip, 0.028f, hbCol);
                }
            }
            // Taekwondo (Taiga): Contoured white shin & forearm guards with dual black Velcro straps!
            if (f.fighter == FighterId::Taiga) {
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 kn = (side < 0) ? lKnee : rKnee;
                    Vector3 ft = (side < 0) ? lFoot : rFoot;
                    for (int sIdx = 0; sIdx < 2; ++sIdx) {
                        float u = 0.28f + sIdx * 0.42f;
                        Vector3 sp = Add3(Scale3(kn, 1.0f - u), Scale3(ft, u));
                        setMat(DuelPBRRenderer::PresetLeather(0.34f));
                        DrawLitEllipsoid(sp, fwdFlat, rgtFlat, upWorld, 0.095f, 0.095f, 0.020f, darkInk);
                    }
                    // Contoured white Taekwondo forearm guard + black Velcro strap!
                    Vector3 el = (side < 0) ? lElb : rElb;
                    Vector3 hn = (side < 0) ? lHand : rHand;
                    Vector3 fgA = Add3(Scale3(el, 0.72f), Scale3(hn, 0.28f));
                    Vector3 fgB = Add3(Scale3(el, 0.26f), Scale3(hn, 0.74f));
                    setMat(softCotton);
                    drawSeamlessLimb(fgA, fgB, 0.084f, {246, 248, 255, 255});
                    setMat(DuelPBRRenderer::PresetLeather(0.34f));
                    Vector3 fgDir = Norm3(Sub3(hn, el), chestFwd);
                    DrawSlimRing3D(Add3(Scale3(el, 0.50f), Scale3(hn, 0.50f)), fgDir, 0.086f, 0.014f, darkInk, 12);
                }
            }
            // Dragon (Drago): Spiked metallic dragon wrist bracers!
            if (f.fighter == FighterId::Drago) {
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                for (int side = -1; side <= 1; side += 2) {
                    Vector3 el = (side < 0) ? lElb : rElb;
                    Vector3 hn = (side < 0) ? lHand : rHand;
                    Vector3 brPos = Add3(Scale3(hn, 0.65f), Scale3(el, 0.35f));
                    Vector3 brDir = Norm3(Sub3(hn, el), chestFwd);
                    DrawSlimRing3D(brPos, brDir, 0.092f, 0.022f, Palette::UI_GOLD, 12);
                }
            }
        } else if (f.fighter == FighterId::Alina) {
            // Sayap Jet (Alina): Sleek Cyber-Valkyrie Holographic Cyan Brow Visor & Temple Sensors!
            Vector3 visPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.296f, 0.0f, 0.132f);
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
            for (int side = -1; side <= 1; side += 2) {
                DrawLitSphere(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.145f, side * 0.265f, 0.130f),
                              0.036f, {238, 242, 252, 255});
            }
            setMat(DuelPBRRenderer::PresetEmissive(2.2f));
            DrawLitEllipsoid(visPos, headFwd, headRgt, torsoUp, 0.064f, 0.215f, 0.042f, {88, 244, 255, 215});
            DrawSlimRing3D(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.155f),
                           torsoUp, 0.304f, 0.014f, {236, 76, 152, 255}, 24);
        } else if (f.fighter == FighterId::Tariq) {
            // Desert Eagle (Tariq): Draped Shemagh Headscarf + Double-Ring Black Agal + Wavy Shoulder Drape!
            Color shemCol = {206, 40, 52, 255};
            setMat(DuelPBRRenderer::PresetFabric(0.76f, 0.32f));
            Vector3 scNeck = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.145f);
            DrawLitEllipsoid(scNeck, chestFwd, chestRgt, torsoUp, 0.218f, 0.242f, 0.072f, shemCol);
            // Draped 3D pleated cloth over shoulder
            Vector3 drTop = LocalBasisToWorld(scNeck, chestFwd, chestRgt, torsoUp, -0.10f, 0.12f, 0.02f);
            Vector3 drUp = Norm3(Sub3(torsoUp, Scale3(pose.clothSway, 1.3f)), torsoUp);
            Vector3 drRgt = Norm3(Cross3(chestFwd, drUp), chestRgt);
            Vector3 drFwd = Norm3(Cross3(drUp, drRgt), chestFwd);
            DrawSculptedModelEx(gear_.pleatedCape, drTop, drFwd, drRgt, drUp, {0.82f, 0.62f, 0.44f}, shemCol);
            // Black braided double-ring Agal cord around crown (sized cleanly outside 1.08x SDF head)
            setMat(DuelPBRRenderer::PresetLeather(0.45f));
            Vector3 agPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.0f, 0.0f, 0.175f);
            DrawSlimRing3D(agPos, torsoUp, 0.308f, 0.026f, darkInk, 24);
            DrawSlimRing3D(Add3(agPos, Scale3(torsoUp, 0.032f)), torsoUp, 0.298f, 0.022f, Palette::UI_GOLD, 24);
        } else if (f.fighter == FighterId::Zara) {
            // Mystic (Zara): Ornate Violet-Gold Diadem Circlet + Glowing Crystal Forehead Jewel + Rune Ankle Cuffs!
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
            Vector3 bandPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.01f, 0.0f, 0.155f);
            DrawSlimRing3D(bandPos, torsoUp, 0.310f, 0.024f, Palette::UI_GOLD, 24);
            DrawLitBox(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.302f, 0.0f, 0.165f),
                       headFwd, headRgt, torsoUp, 0.028f, 0.044f, 0.054f, Palette::UI_GOLD);
            setMat(DuelPBRRenderer::PresetEmissive(2.4f));
            DrawLitSphere(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.316f, 0.0f, 0.165f), 0.032f, {222, 92, 255, 255});
            for (int side = -1; side <= 1; side += 2) {
                Vector3 kn = (side < 0) ? lKnee : rKnee;
                Vector3 ft = (side < 0) ? lFoot : rFoot;
                Vector3 ankPos = Add3(Scale3(ft, 0.78f), Scale3(kn, 0.22f));
                Vector3 ankDir = Norm3(Sub3(kn, ft), upWorld);
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawSlimRing3D(ankPos, ankDir, 0.094f, 0.016f, Palette::UI_GOLD, 12);
                setMat(DuelPBRRenderer::PresetEmissive(2.2f));
                DrawSlimRing3D(Add3(ankPos, Scale3(ankDir, 0.022f)), ankDir, 0.096f, 0.012f, {212, 88, 255, 255}, 12);
            }
        } else if (f.fighter == FighterId::Kenshin) {
            // Samurai (Kenshin): Golden Crescent-Moon Kabuto Crest (Kuwagata) + Tiered Crimson-Gold Sode Shoulder Armor!
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.96f));
            Vector3 crestRoot = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.235f, 0.0f, 0.175f);
            DrawLitEllipsoid(crestRoot, headFwd, headRgt, torsoUp, 0.026f, 0.068f, 0.056f, Palette::UI_GOLD);
            setMat(DuelPBRRenderer::PresetEmissive(1.9f));
            DrawLitSphere(Add3(crestRoot, Scale3(headFwd, 0.022f)), 0.026f, {236, 48, 56, 255});
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.96f));
            for (int side = -1; side <= 1; side += 2) {
                float s = static_cast<float>(side);
                Vector3 hBase = LocalBasisToWorld(crestRoot, headFwd, headRgt, torsoUp, 0.0f, s * 0.045f, 0.015f);
                Vector3 hMid  = LocalBasisToWorld(crestRoot, headFwd, headRgt, torsoUp, 0.025f, s * 0.185f, 0.115f);
                Vector3 hTip  = LocalBasisToWorld(crestRoot, headFwd, headRgt, torsoUp, 0.042f, s * 0.245f, 0.255f);
                Vector3 hf, hr, hu;
                makeAlignedBasis(Sub3(hMid, hBase), headFwd, hf, hr, hu);
                DrawLitBox(Scale3(Add3(hBase, hMid), 0.5f), hf, hr, hu, 0.016f, 0.032f, Len3(Sub3(hMid, hBase)) * 0.52f, Palette::UI_GOLD);
                makeAlignedBasis(Sub3(hTip, hMid), headFwd, hf, hr, hu);
                DrawLitCone(hMid, hf, hr, hu, 0.030f, Len3(Sub3(hTip, hMid)), Palette::UI_GOLD);
            }
            // Tiered Lacquered Sode Shoulder Armor Plates on BOTH shoulders!
            setMat(DuelPBRRenderer::PresetMetal(0.24f, 0.86f));
            DrawSculptedModelEx(gear_.samuraiSode, rSh, chestFwd, chestRgt, torsoUp, {1.0f, 1.0f, 1.0f}, WHITE);
            DrawSculptedModelEx(gear_.samuraiSode, lSh, Scale3(chestFwd, -1.0f), Scale3(chestRgt, -1.0f), torsoUp, {1.0f, 1.0f, 1.0f}, WHITE);
        } else if (f.fighter == FighterId::Sergei) {
            setMat(DuelPBRRenderer::PresetFabric(0.80f, 0.12f));
            Vector3 beretPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, -0.02f, 0.06f, 0.25f);
            DrawLitEllipsoid(beretPos, headFwd, headRgt, torsoUp, 0.26f, 0.28f, 0.085f, {44, 62, 102, 255});
            setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.92f));
            DrawLitSphere(LocalBasisToWorld(beretPos, headFwd, headRgt, torsoUp, 0.22f, 0.06f, 0.01f), 0.032f, Palette::UI_GOLD);
        } else if (f.fighter == FighterId::Titan) {
            // Champion Wrestler (Titan): Golden Forehead Crown + Championship Belt Plate + Padded Knee & Elbow Pads!
            setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
            DrawLitEllipsoid(LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.20f, 0.0f, 0.17f),
                             headFwd, headRgt, torsoUp, 0.10f, 0.16f, 0.062f, Palette::UI_GOLD);
            if (!useStyleUniform && activeOutfit != OutfitType::HeroCape && activeOutfit != OutfitType::RoyalTunic) {
                drawFlatFlowingCape({206, 32, 46, 255}, Palette::UI_GOLD);
            }
            // Ornate Golden Wrestling Championship Belt Plate at waist (rotates with pelvis!)
            Vector3 beltPlate = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, 0.248f, 0.0f, 0.068f);
            setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.96f));
            DrawLitBox(beltPlate, pelvisFwd, pelvisRgt, torsoUp, 0.024f, 0.105f, 0.068f, Palette::UI_GOLD);
            setMat(DuelPBRRenderer::PresetEye());
            DrawLitSphere(Add3(beltPlate, Scale3(pelvisFwd, 0.020f)), 0.028f, Palette::UI_RED);
            // Padded golden-black wrestler knee pads & elbow pads!
            for (int side = -1; side <= 1; side += 2) {
                Vector3 kn = (side < 0) ? lKnee : rKnee;
                Vector3 el = (side < 0) ? lElb : rElb;
                setMat(DuelPBRRenderer::PresetLeather(0.32f));
                DrawLitSphere(kn, 0.106f, darkInk);
                DrawLitSphere(el, 0.088f, darkInk);
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
                DrawLitSphere(Add3(kn, Scale3(pelvisFwd, 0.048f)), 0.064f, Palette::UI_GOLD);
                DrawLitSphere(Add3(el, Scale3(chestFwd, -0.036f)), 0.050f, Palette::UI_GOLD);
            }
        } else if (f.fighter == FighterId::Meilin) {
            // Kung Fu (Meilin): Crimson-Gold Hair Crest + Dual Fluttering Silk Hair Ribbons!
            setMat(DuelPBRRenderer::PresetLeather(0.32f));
            Vector3 crestPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.02f, 0.0f, 0.24f);
            DrawLitEllipsoid(crestPos, headFwd, headRgt, torsoUp, 0.14f, 0.22f, 0.048f, {216, 40, 58, 255});
            setMat(softCotton);
            for (int side = -1; side <= 1; side += 2) {
                Vector3 ribRoot = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, -0.14f, side * 0.21f, 0.21f);
                DrawLitSphere(ribRoot, 0.042f, Palette::UI_GOLD);
                Vector3 ribRest = Sub3(LocalBasisToWorld(ribRoot, headFwd, headRgt, torsoUp, -0.24f, side * 0.14f, -0.14f), ribRoot);
                Vector3 ribTip = hingedTip(ribRoot, ribRest, pose.ribbonSway, 1.95f);
                DrawOrganicBone(ribRoot, ribTip, 0.026f, {216, 40, 58, 255});
            }
        } else if (f.fighter == FighterId::Claire || f.fighter == FighterId::Kael) {
            setMat(DuelPBRRenderer::PresetLeather(0.32f));
            Vector3 crestPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp, 0.02f, 0.0f, 0.24f);
            DrawLitEllipsoid(crestPos, headFwd, headRgt, torsoUp, 0.14f, 0.22f, 0.048f, accent);
        }

        // 9. Armored Twin-Turbine Jetpack + 5-Feather Layered Cyber-Jet Wings (Gaya Sayap Jet!)
        if (wingsFlared) {
            Vector3 backPack = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.225f, 0.0f, 0.045f);
            bool jetBoost = (f.state == FighterActionState::Attacking || f.state == FighterActionState::Sidestep ||
                             pose.wingFlapBoost > 0.05f || demoActionFreeze_);
            // Armored sculpted white-titanium jetpack housing + glowing cyan reactor core ring!
            setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
            DrawLitBox(backPack, chestFwd, chestRgt, torsoUp, 0.088f, 0.142f, 0.135f, {236, 242, 252, 255});
            DrawLitBox(LocalBasisToWorld(backPack, chestFwd, chestRgt, torsoUp, -0.055f, 0.0f, 0.045f),
                       chestFwd, chestRgt, torsoUp, 0.045f, 0.115f, 0.075f, {236, 76, 152, 255});
            // Central reactor ring on jetpack back
            setMat(DuelPBRRenderer::PresetEmissive(2.3f));
            DrawSlimRing3D(LocalBasisToWorld(backPack, chestFwd, chestRgt, torsoUp, -0.095f, 0.0f, 0.02f),
                           chestFwd, 0.052f, 0.015f, {92, 240, 255, 255}, 16);

            // Twin Cylindrical Thruster Nozzles + Animated Flickering Plasma Jet Exhaust!
            for (int side = -1; side <= 1; side += 2) {
                float s = static_cast<float>(side);
                Vector3 nozTop = LocalBasisToWorld(backPack, chestFwd, chestRgt, torsoUp, -0.045f, s * 0.092f, -0.045f);
                Vector3 nozBot = LocalBasisToWorld(backPack, chestFwd, chestRgt, torsoUp, -0.105f, s * 0.112f, -0.155f);
                Vector3 nf, nr, nu;
                makeAlignedBasis(Sub3(nozTop, nozBot), chestFwd, nf, nr, nu);
                setMat(DuelPBRRenderer::PresetMetal(0.22f, 0.92f));
                DrawLitCone(nozBot, nf, nr, nu, 0.044f, Len3(Sub3(nozTop, nozBot)), {78, 86, 108, 255});
                // Animated flickering plasma exhaust flame (boosts brightly on attacks & kicks!)
                float flicker = 0.85f + 0.30f * std::sin(visualTime_ * 38.0f + s * 1.7f);
                float flameLen = (jetBoost ? 0.28f : 0.14f) * flicker;
                Vector3 flameDir = Norm3(Sub3(nozBot, nozTop), Scale3(torsoUp, -1.0f));
                makeAlignedBasis(flameDir, chestFwd, nf, nr, nu);
                setMat(DuelPBRRenderer::PresetEmissive(2.6f));
                DrawLitCone(nozBot, nf, nr, nu, jetBoost ? 0.040f : 0.028f, flameLen, {88, 236, 255, 255});
                DrawLitCone(nozBot, nf, nr, nu, jetBoost ? 0.022f : 0.016f, flameLen * 0.65f, {255, 250, 236, 255});
            }

            // 5 Layered Swept Aerodynamic Feathered Energy Wing Blades per side!
            float flap = std::sin(t * 7.5f) * 0.075f + pose.wingFlapBoost;
            float spread = pose.wingSpread * (jetBoost ? 1.18f : 1.0f);
            for (int side = -1; side <= 1; side += 2) {
                float s = static_cast<float>(side);
                Vector3 wHinge = LocalBasisToWorld(backPack, chestFwd, chestRgt, torsoUp, -0.035f, s * 0.135f, 0.055f);
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawLitSphere(wHinge, 0.036f, {228, 234, 246, 255});
                // Articulated metallic upper wing spar
                Vector3 sparEnd = LocalBasisToWorld(wHinge, chestFwd, chestRgt, torsoUp,
                                                    -0.14f, s * (0.24f * spread), 0.16f + flap * 0.6f);
                DrawOrganicBone(wHinge, sparEnd, 0.022f, {210, 220, 238, 255});

                // 5 feathered airfoil blades fanned broadside in front/back views with slight 3D dihedral pitch!
                constexpr int kFeathers = 5;
                static constexpr float kLens[kFeathers] = {0.78f, 0.69f, 0.59f, 0.48f, 0.37f};
                static constexpr float kElev[kFeathers] = {0.50f, 0.30f, 0.10f, -0.08f, -0.26f};
                static constexpr float kBack[kFeathers] = {-0.38f, -0.34f, -0.30f, -0.26f, -0.22f};
                setMat(DuelPBRRenderer::PresetEmissive(2.25f));
                Vector3 wingNormalRef = Norm3(Add3(chestFwd, Scale3(chestRgt, s * 0.24f)), chestFwd);
                for (int k = 0; k < kFeathers; ++k) {
                    Vector3 fRoot = Add3(Scale3(wHinge, 1.0f - k * 0.14f), Scale3(sparEnd, k * 0.14f));
                    Vector3 fDir = LocalBasisToWorld({0, 0, 0}, chestFwd, chestRgt, torsoUp,
                                                     kBack[k], s * (0.68f * spread), kElev[k] + flap * (1.0f - k * 0.22f));
                    // Right-handed frame: wu along feather (+Y), wr in wing-fan plane (+Z=broad width), wf=Cross(wu,wr) (+X=thin)!
                    Vector3 wu = Norm3(fDir, torsoUp);
                    Vector3 wr = Norm3(Cross3(wingNormalRef, wu), chestRgt);
                    Vector3 wf = Norm3(Cross3(wu, wr), chestFwd);
                    float fScale = kLens[k];
                    Color fTint = (k < 3) ? Color{255, 255, 255, 255} : Color{255, 195, 236, 255};
                    DrawSculptedModelEx(gear_.wingFeather, fRoot, wf, wr, wu, {fScale, fScale, fScale}, fTint);
                }
            }
        }

        // 10. Dynamic Active Weapons (Curved Samurai Katana + Hip Saya, Spinning Cyber Chainsaws, Crystal Mystic Claws!)
        if (prof.hasKatana) {
            // Curved Lacquered Saya (Scabbard) ALWAYS worn diagonally across left hip (turns with hipYaw!)
            Vector3 sayaHip = LocalBasisToWorld(pelvis, pelvisFwd, pelvisRgt, torsoUp, -0.02f, -0.255f, 0.045f);
            Vector3 sayaDir = Norm3(LocalBasisToWorld({0, 0, 0}, pelvisFwd, pelvisRgt, torsoUp, -0.78f, -0.22f, -0.52f),
                                    Scale3(pelvisFwd, -1.0f));
            Vector3 sf, sr, su;
            makeAlignedBasis(sayaDir, torsoUp, sf, sr, su);
            setMat(DuelPBRRenderer::PresetMetal(0.24f, 0.72f));
            DrawSculptedModel(gear_.katanaSaya, sayaHip, sf, sr, su, 1.02f, WHITE);

            // Dynamic Draw/Sheath: Katana flashes into right hand on Attack / Sidestep / Victory (or Showcase)!
            bool katanaDrawn = (f.state == FighterActionState::Attacking || f.state == FighterActionState::Sidestep ||
                                f.state == FighterActionState::Victory || demoActionFreeze_ || phase_ == DuelPhase::Inspection);

            auto drawKatanaHilt = [&](Vector3 guardPos, Vector3 bFwd, Vector3 bRgt, Vector3 bUp) {
                Vector3 pommel = Sub3(guardPos, Scale3(bUp, 0.235f));
                // Diamond-wrapped crimson tsuka hilt + golden kashira end-cap
                setMat(DuelPBRRenderer::PresetLeather(0.42f));
                DrawOrganicBone(pommel, guardPos, 0.025f, {158, 28, 42, 255});
                setMat(DuelPBRRenderer::PresetMetal(0.16f, 0.96f));
                DrawLitSphere(pommel, 0.030f, Palette::UI_GOLD);
                // Ornate round golden tsuba handguard + habaki blade collar!
                DrawLitEllipsoid(guardPos, bFwd, bRgt, bUp, 0.074f, 0.074f, 0.017f, Palette::UI_GOLD);
                DrawLitBox(Add3(guardPos, Scale3(bUp, 0.024f)), bFwd, bRgt, bUp, 0.030f, 0.020f, 0.025f, Palette::UI_GOLD);
            };

            if (katanaDrawn) {
                // Heroic Chudan Samurai Guard: blade rises UP & FORWARD, cutting edge (+X=bf) facing opponent, sori curving back!
                Vector3 bladeDir;
                if (f.state == FighterActionState::Attacking) {
                    Vector3 swing = Norm3(Sub3(rHand, rElb), chestFwd);
                    bladeDir = Norm3(Add3(Scale3(swing, 0.55f),
                                          Add3(Scale3(torsoUp, 0.58f), Scale3(chestFwd, 0.62f))), torsoUp);
                } else {
                    bladeDir = Norm3(Add3(Scale3(torsoUp, 0.78f),
                                          Add3(Scale3(chestFwd, 0.58f), Scale3(chestRgt, 0.22f))), torsoUp);
                }
                Vector3 bf, br, bu;
                makeAlignedBasis(bladeDir, chestFwd, bf, br, bu);
                // Seat tsuba cleanly above top of fist so wrapped tsuka hilt passes through grip!
                Vector3 guardPos = Add3(rHand, Scale3(bu, 0.092f));
                drawKatanaHilt(guardPos, bf, br, bu);
                // Curved shinogi-zukuri beveled steel blade with jade spirit-hamon edge facing forward!
                setMat(DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
                DrawSculptedModel(gear_.katanaBlade, Add3(guardPos, Scale3(bu, 0.024f)), bf, br, bu, 1.20f, WHITE);
            } else {
                // Sheathed cleanly inside hip Saya: tsuba flush at mouth, hilt protrudes FORWARD-UP (-su) ready for iaijutsu draw!
                drawKatanaHilt(sayaHip, sf, sr, su);
            }
        }

        if (chainsawsActive) {
            auto drawSaw = [&](Vector3 elb, Vector3 hnd) {
                Vector3 dir = Norm3(Sub3(hnd, elb), chestFwd);
                Vector3 sf, sr, su;
                makeAlignedBasis(dir, torsoUp, sf, sr, su);
                constexpr float kSawScale = 1.12f;
                // Armored pink-chrome beveled chainsaw guide bar & wrist shroud!
                setMat(DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
                DrawSculptedModel(gear_.chainsawBar, hnd, sf, sr, su, kSawScale, WHITE);
                // Animated spinning glowing plasma chainsaw teeth cycling around the guide bar!
                setMat(DuelPBRRenderer::PresetEmissive(2.6f));
                constexpr int kTeeth = 10;
                float cycle = std::fmod(visualTime_ * 4.8f, 1.0f);
                for (int ti = 0; ti < kTeeth; ++ti) {
                    float u = std::fmod(static_cast<float>(ti) / static_cast<float>(kTeeth) + cycle, 1.0f);
                    // Perimeter loop: 0..0.44 top edge, 0.44..0.56 rounded nose, 0.56..1.0 bottom edge
                    float lx = 0.0f, ly = 0.0f;
                    if (u < 0.44f) {
                        float k = u / 0.44f;
                        lx = +0.056f;
                        ly = 0.11f + k * 0.34f;
                    } else if (u < 0.56f) {
                        float ang = ((u - 0.44f) / 0.12f) * PI;
                        lx = std::cos(ang) * 0.054f;
                        ly = 0.45f + std::sin(ang) * 0.058f;
                    } else {
                        float k = (u - 0.56f) / 0.44f;
                        lx = -0.056f;
                        ly = 0.45f - k * 0.34f;
                    }
                    Vector3 toothPos = Add3(hnd, Add3(Scale3(sf, lx * kSawScale), Scale3(su, ly * kSawScale)));
                    DrawLitBox(toothPos, sf, sr, su, 0.019f, 0.017f, 0.017f,
                               (ti % 2 == 0) ? Color{122, 246, 255, 255} : Color{255, 134, 214, 255});
                }
            };
            drawSaw(rElb, rHand);
            drawSaw(lElb, lHand);
        }

        if (prof.hasMysticClaw) {
            // Faceted 3-Prong Crystal Mystic Gauntlet Claws + Golden Rune Wrist Cuffs!
            float clawScale = (f.state == FighterActionState::Attacking || demoActionFreeze_) ? 1.18f : 0.86f;
            auto drawMysticHand = [&](Vector3 elb, Vector3 hnd) {
                Vector3 dir = Norm3(Sub3(hnd, elb), chestFwd);
                Vector3 mf, mr, mu;
                makeAlignedBasis(dir, torsoUp, mf, mr, mu);
                setMat(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
                DrawSlimRing3D(Add3(Scale3(hnd, 0.72f), Scale3(elb, 0.28f)), mu, 0.092f, 0.020f, Palette::UI_GOLD, 12);
                setMat(DuelPBRRenderer::PresetEmissive(2.3f));
                DrawSculptedModel(gear_.mysticClaw, Add3(hnd, Scale3(mu, 0.06f)), mf, mr, mu, clawScale, WHITE);
            };
            drawMysticHand(rElb, rHand);
            drawMysticHand(lElb, lHand);
        }
    }

    // Pass 2: Clean, Silky-Smooth Non-Blotchy Directional Ground Shadow on Arena Floor!
    if (phase_ == DuelPhase::Fighting) {
        StageLightingRig stageRig = DuelPBRRenderer::GetArenaRig(sim_.GetArena());
        float heightFade = std::clamp(1.0f - f.pos.y * 0.22f, 0.32f, 1.0f);
        Vector3 shFwd = Norm3({-stageRig.keyDir.x, 0.0f, -stageRig.keyDir.z}, {1.0f, 0.0f, 0.0f});
        Vector3 shRgt{-shFwd.z, 0.0f, shFwd.x};
        Vector3 shUp{0.0f, 1.0f, 0.0f};
        float shiftDist = 0.18f + f.pos.y * 0.22f;
        Vector3 shadowCenter{
            f.pos.x + shFwd.x * shiftDist,
            0.044f,
            f.pos.z + shFwd.z * shiftDist
        };

        rlDisableDepthMask();
        pbr_.SetShadowPass(true);
        // Single uniform directional cast shadow oval (ZERO overlapping limb dots!)
        DrawLitEllipsoid(shadowCenter, shFwd, shRgt, shUp,
                         0.62f * heightFade, 0.44f * heightFade, 0.002f, {18, 16, 26, 255});
        // Subtle grounded contact anchor directly under the fighter
        if (f.pos.y < 1.2f) {
            DrawLitEllipsoid({f.pos.x, 0.046f, f.pos.z}, fwdFlat, rgtFlat, upWorld,
                             0.36f * heightFade, 0.32f * heightFade, 0.002f, {12, 10, 18, 255});
        }
        pbr_.SetShadowPass(false);
        rlEnableDepthMask();
    }

    // Pass 3: Emissive Combat Auras (Electric Fist, Fire Fist, Mystic Claw, Hex Guard Shield, Air Tech Invuln!)
    if (electricFist) {
        DrawSphere(rHand, 0.13f, ColorAlpha({180, 248, 255, 255}, 0.68f));
        DrawSphere(rHand, 0.19f, ColorAlpha({64, 212, 255, 255}, 0.34f));
        Vector3 ringN = Norm3({std::cos(visualTime_ * 9.0f), 0.55f, std::sin(visualTime_ * 9.0f)}, {0.0f, 1.0f, 0.0f});
        DrawSlimRing3D(rHand, ringN, 0.22f, 0.018f, ColorAlpha({118, 238, 255, 255}, 0.84f), 16);
        for (int arc = 0; arc < 6; ++arc) {
            float a = visualTime_ * 24.0f + arc * (2.0f * PI / 6.0f);
            Vector3 pMid = Add3(rHand, {std::cos(a) * 0.14f, std::sin(a * 1.7f) * 0.13f, std::sin(a) * 0.14f});
            Vector3 pTip = Add3(rHand, {std::cos(a + 0.35f) * 0.28f, std::sin(a * 1.3f - 0.5f) * 0.24f, std::sin(a + 0.35f) * 0.28f});
            DrawLine3D(rHand, pMid, {220, 252, 255, 255});
            DrawLine3D(pMid, pTip, {98, 232, 255, 255});
        }
    }
    if (fireFist) {
        DrawSphere(rHand, 0.17f, ColorAlpha({255, 118, 32, 255}, 0.48f));
        DrawSphere(rHand, 0.11f, ColorAlpha({255, 244, 158, 255}, 0.80f));
        for (int fl = 0; fl < 4; ++fl) {
            float ang = visualTime_ * 15.0f + fl * (PI * 0.5f);
            Vector3 fBase = Add3(rHand, {std::cos(ang) * 0.08f, 0.02f, std::sin(ang) * 0.08f});
            Vector3 fTip = Add3(fBase, {std::cos(ang + 0.4f) * 0.06f, 0.22f + 0.05f * std::sin(visualTime_ * 22.0f + fl), std::sin(ang + 0.4f) * 0.06f});
            DrawCylinderEx(fBase, fTip, 0.065f, 0.008f, 8, (fl % 2 == 0) ? ColorAlpha({255, 148, 40, 255}, 0.72f) : ColorAlpha({255, 224, 92, 255}, 0.76f));
        }
    }
    if (prof.hasMysticClaw && f.state == FighterActionState::Attacking) {
        DrawSphere(rHand, 0.13f, ColorAlpha({224, 128, 255, 255}, 0.62f));
        DrawSphere(lHand, 0.11f, ColorAlpha({224, 128, 255, 255}, 0.52f));
        Vector3 nA = Norm3({std::sin(visualTime_ * 8.0f), 0.7f, std::cos(visualTime_ * 8.0f)}, {0.0f, 1.0f, 0.0f});
        DrawSlimRing3D(rHand, nA, 0.21f, 0.016f, ColorAlpha({212, 92, 255, 255}, 0.82f), 14);
        DrawSlimRing3D(lHand, nA, 0.18f, 0.014f, ColorAlpha({186, 76, 255, 255}, 0.72f), 14);
    }
    if (f.state == FighterActionState::BlockStun) {
        Vector3 shieldPos = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.40f, 0.0f, 0.06f);
        DrawSlimRing3D(shieldPos, chestFwd, 0.44f, 0.030f, ColorAlpha({108, 228, 255, 255}, 0.90f), 6);
        DrawSlimRing3D(shieldPos, chestFwd, 0.29f, 0.020f, ColorAlpha({255, 232, 132, 255}, 0.78f), 6);
        DrawSphere(shieldPos, 0.26f, ColorAlpha({118, 224, 255, 255}, 0.24f));
    }
    if (f.invulnTimer > 0.0f) {
        float pulse = 0.58f + 0.42f * std::sin(visualTime_ * 26.0f);
        float alpha = std::clamp(f.invulnTimer * 2.4f, 0.25f, 0.92f) * pulse;
        Vector3 invAxis = Norm3({std::cos(visualTime_ * 7.5f) * 0.35f, 1.0f, std::sin(visualTime_ * 7.5f) * 0.35f}, {0.0f, 1.0f, 0.0f});
        DrawSlimRing3D(Add3(pelvis, {0.0f, 0.16f, 0.0f}), invAxis, 0.56f, 0.024f,
                       ColorAlpha({104, 248, 230, 255}, alpha), 18);
        DrawSlimRing3D(chest, {0.0f, 1.0f, 0.0f}, 0.46f, 0.018f,
                       ColorAlpha({228, 255, 250, 255}, alpha * 0.85f), 16);
    }

    // Fase 3.2: Low-HP Fatigue Feedback (HP < 35%) — 3D Cartoon Sweat Droplets & Spirit Breath Puffs!
    const float hpRatio = (f.maxHp > 0.0f) ? (f.hp / f.maxHp) : 1.0f;
    if (phase_ == DuelPhase::Fighting && f.hp > 0.0f && hpRatio < 0.35f) {
        for (int sw = 0; sw < 3; ++sw) {
            float u = std::fmod(visualTime_ * 1.15f + static_cast<float>(sw) * 0.333f, 1.0f);
            float sideS = (sw % 2 == 0) ? 1.0f : -1.0f;
            float fade = std::sin(u * PI);
            if (fade < 0.08f) continue;
            float arcOut = 0.28f + u * 0.24f;
            float arcUp  = 0.16f + std::sin(u * PI) * 0.14f - u * 0.22f;
            Vector3 dropPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp,
                                                0.06f + (sw == 1 ? 0.08f : -0.02f), sideS * arcOut, arcUp);
            float dropR = 0.024f * (0.75f + 0.35f * fade);
            DrawSphere(dropPos, dropR, ColorAlpha({142, 232, 255, 255}, 0.88f * fade));
            Vector3 tailPos = Add3(dropPos, Add3(Scale3(torsoUp, dropR * 1.55f), Scale3(headRgt, -sideS * dropR * 0.65f)));
            DrawCylinderEx(dropPos, tailPos, dropR * 0.85f, 0.002f, 8, ColorAlpha({188, 244, 255, 255}, 0.80f * fade));
            DrawSphere(Add3(dropPos, Scale3(headFwd, dropR * 0.55f)), dropR * 0.34f, ColorAlpha(WHITE, 0.92f * fade));
        }
        // Periodic warm-white fighting-spirit breath steam puff from muzzle
        for (int bp = 0; bp < 2; ++bp) {
            float bu = std::fmod(visualTime_ * 0.82f + static_cast<float>(bp) * 0.50f, 1.0f);
            float bFade = std::sin(bu * PI);
            if (bFade < 0.10f) continue;
            Vector3 puffPos = LocalBasisToWorld(head, headFwd, headRgt, torsoUp,
                                                0.29f + bu * 0.24f, (bp == 0 ? 0.03f : -0.03f), -0.04f + bu * 0.16f);
            float puffR = 0.034f + bu * 0.046f;
            DrawSphere(puffPos, puffR, ColorAlpha({244, 250, 255, 255}, 0.42f * bFade));
        }
    }

    // Fase 3.2: High-Combo (>= 3 Hits) & Rage Mode (HP <= 30%) Style-Matched Elemental Body Aura!
    const bool inRageAura  = (phase_ == DuelPhase::Fighting && f.hp > 0.0f && hpRatio <= 0.30f);
    const bool inComboAura = (phase_ == DuelPhase::Fighting && f.comboHits >= 3 && f.comboDisplayTimer > 0.0f);
    if (inRageAura || inComboAura) {
        Color auraCol = accent;
        Color auraCore = {255, 248, 214, 255};
        switch (f.fighter) {
            case FighterId::Ryuji:
            case FighterId::Sergei:  auraCol = {72, 208, 255, 255}; break; // Electric Blue
            case FighterId::Bara:
            case FighterId::Drago:
            case FighterId::Taiga:   auraCol = {255, 132, 38, 255}; break; // Blazing Fire Orange
            case FighterId::Alina:   auraCol = {88, 244, 255, 255}; auraCore = {255, 112, 204, 255}; break; // Cyber Plasma
            case FighterId::Zara:    auraCol = {206, 78, 255, 255}; break; // Mystic Rune Violet
            case FighterId::Kenshin:
            case FighterId::Kael:    auraCol = {68, 244, 162, 255}; break; // Jade / Emerald Energy
            case FighterId::Titan:
            case FighterId::Leon:
            case FighterId::Tariq:   auraCol = {255, 208, 54, 255}; break; // Champion Gold
            case FighterId::Meilin:
            case FighterId::Claire:  auraCol = {255, 118, 174, 255}; break; // Phoenix / Rose Spark
        }
        float intensity = inRageAura ? 1.0f : 0.68f;
        float pulse = 0.78f + 0.22f * std::sin(visualTime_ * (inRageAura ? 11.0f : 7.5f));
        Vector3 groundCenter = {f.pos.x, 0.068f, f.pos.z};
        // Dual concentric spinning elemental rings around the fighter's stance!
        DrawSlimRing3D(groundCenter, {0.0f, 1.0f, 0.0f}, 0.56f + 0.04f * pulse, 0.022f,
                       ColorAlpha(auraCol, 0.74f * intensity * pulse), 24);
        DrawSlimRing3D(Add3(groundCenter, {0.0f, 0.035f, 0.0f}), {0.0f, 1.0f, 0.0f}, 0.42f, 0.015f,
                       ColorAlpha(auraCore, 0.62f * intensity * pulse), 20);
        // Rising spiraling elemental energy sparks & sleek vertical streaks (keeps face completely clear!)
        int sparkCount = inRageAura ? 10 : 6;
        for (int sp = 0; sp < sparkCount; ++sp) {
            float su = std::fmod(visualTime_ * (inRageAura ? 1.65f : 1.25f) + static_cast<float>(sp) / static_cast<float>(sparkCount), 1.0f);
            float sFade = std::sin(su * PI);
            float ang = visualTime_ * 3.8f + static_cast<float>(sp) * (2.0f * PI / static_cast<float>(sparkCount)) + su * 1.4f;
            float rad = 0.46f - su * 0.10f;
            Vector3 spPos{
                f.pos.x + std::cos(ang) * rad,
                f.pos.y + 0.10f + su * 1.38f,
                f.pos.z + std::sin(ang) * rad
            };
            Color spCol = (sp % 2 == 0) ? auraCol : auraCore;
            DrawSphere(spPos, (inRageAura ? 0.030f : 0.023f) * sFade, ColorAlpha(spCol, 0.84f * intensity * sFade));
            DrawCylinderEx(spPos, Add3(spPos, {0.0f, 0.14f * sFade, 0.0f}),
                           0.014f * sFade, 0.002f, 6, ColorAlpha(spCol, 0.62f * intensity * sFade));
        }
    }
}

// ============================================================================
// 2D FIGHTING HUD, 6-FIGHTER CHARACTER SELECT & VICTORY OVERLAY
// ============================================================================

void DuelScene::Draw(const InputManager& input) const {
    if (phase_ == DuelPhase::Inspection) {
        DrawInspectUI();
        return;
    }
    if (phase_ == DuelPhase::CharacterSelect) {
        DrawCharacterSelectUI(input);
        return;
    }

    particles_.Draw();

    for (const auto& c : callouts_) {
        float alpha = std::clamp(c.life / c.maxLife, 0.0f, 1.0f);
        float rise = (1.0f - alpha) * 28.0f;
        int x = (c.side < 0) ? 260 : (c.side > 0 ? SCREEN_WIDTH - 260 : SCREEN_WIDTH / 2);
        UIHelper::DrawCenteredOutlinedText(c.text.c_str(), x, static_cast<int>(196.0f - rise),
                                           28, ColorAlpha(c.color, alpha), ColorAlpha(Palette::INK, alpha), 3);
    }

    if (sim_.IsRoundOver() && !sim_.IsMatchOver()) {
        const char* bigTxt = sim_.WasPerfectRound() ? "PERFECT!!" : "K.O.!!";
        const char* subTxt = (sim_.GetRoundWinner() == PlayerId::Tupi) ? "RONDE UNTUK TUPI!" : "RONDE UNTUK RARA!";
        Color winCol = (sim_.GetRoundWinner() == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 290.0f}, 86.0f, 134.0f, 12, visualTime_ * 28.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.36f), ColorAlpha(winCol, 0.36f));
        UIHelper::DrawCenteredOutlinedText(bigTxt, SCREEN_WIDTH / 2, 244, 62, Palette::UI_GOLD, Palette::INK, 4);
        UIHelper::DrawCenteredOutlinedText(subTxt, SCREEN_WIDTH / 2, 316, 26, WHITE, Palette::INK, 2);
    } else if (sim_.GetRoundBannerTimer() > 0.01f && !sim_.IsMatchOver() && !demoActionFreeze_) {
        float t = sim_.GetRoundBannerTimer();
        char rBuf[32];
        std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
        const char* msg = (t > 0.55f) ? rBuf : "FIGHT!!";
        UIHelper::DrawCenteredOutlinedText(msg, SCREEN_WIDTH / 2, 256, (t > 0.55f) ? 54 : 66,
                                           (t > 0.55f) ? WHITE : Palette::UI_GOLD, Palette::INK, 4);
    }

    DrawFightingHUD(input);

    if (sim_.IsMatchOver()) {
        DrawMatchOverOverlay();
    }
}

void DuelScene::DrawCharacterSelectUI(const InputManager& input) const {
    Rectangle header{200.0f, 10.0f, 880.0f, 72.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("DUEL TAMAN 3D - GAYA BERTARUNG TUPI & RARA", SCREEN_WIDTH / 2, 18, 26, Palette::UI_GOLD, {62, 30, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Pilih 14 Gaya Bela Diri untuk Chibi Tupi & Rara, atau aktifkan MODE MOKUJIN (Acak Tiap Ronde)!",
                                       SCREEN_WIDTH / 2, 53, 13, {255, 240, 206, 255}, Palette::INK, 1);

    UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 248.0f}, 34.0f, 54.0f, 10, visualTime_ * 30.0f,
                                 Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawCenteredOutlinedText("VS", SCREEN_WIDTH / 2, 228, 38, WHITE, Palette::INK, 3);

    auto drawInfoCard = [&](int idx, Rectangle r) {
        const bool isTupi = (idx == 0);
        const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const bool moku = mokujinMode_[idx];
        FighterId activeStyle = moku
            ? static_cast<FighterId>((static_cast<int>(visualTime_ / 1.6f) + idx * 5) % FIGHTER_COUNT)
            : static_cast<FighterId>(selectIndex_[idx]);
        const auto& prof = DuelSimulation::GetProfile(activeStyle);
        const auto& meta = GetStyleMeta(activeStyle);
        bool ready = selectReady_[idx];

        UIHelper::DrawPanel(r, ColorAlpha(Palette::UI_PANEL, 0.93f),
                            ready ? Palette::UI_GREEN : (moku ? Palette::UI_GOLD : accent), 0.14f, 3.0f);

        CharacterRenderer::DrawPortrait(static_cast<PlayerId>(idx), {r.x + 30.0f, r.y + 30.0f}, 17.0f);
        std::string title = std::string(isTupi ? "TUPI" : "RARA") + " - " + (moku ? "MODE MOKUJIN" : meta.shortName);
        UIHelper::DrawOutlinedText(title.c_str(), static_cast<int>(r.x + 54.0f), static_cast<int>(r.y + 11.0f),
                                   17, moku ? Palette::UI_GOLD : accent, Palette::INK, 1);

        // Clickable Mode Mokujin Toggle Pill on Top-Right of Card!
        Rectangle mokuBtn{r.x + r.width - 126.0f, r.y + 10.0f, 114.0f, 24.0f};
        bool mokuHov = input.IsMouseHovered(mokuBtn);
        Color mBg = moku ? Color{226, 152, 26, 255} : (mokuHov ? Color{68, 80, 112, 245} : Color{40, 50, 74, 235});
        DrawRectangleRounded(mokuBtn, 0.45f, 6, mBg);
        DrawRectangleRoundedLinesEx(mokuBtn, 0.45f, 6, 1.6f, moku ? WHITE : Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText(moku ? "MOKUJIN: ON" : "MOKUJIN: OFF",
                                           static_cast<int>(mokuBtn.x + mokuBtn.width * 0.5f),
                                           static_cast<int>(mokuBtn.y + 5.0f), 10, WHITE, Palette::INK, 1);

        const char* subDesc = moku ? "Gaya bertarung acak otomatis setiap ronde!" : meta.summary;
        UIHelper::DrawTextSmooth(subDesc, static_cast<int>(r.x + 54.0f), static_cast<int>(r.y + 38.0f), 11, Palette::UI_TEXT);

        auto drawStatRow = [&](const char* lbl, int val, float y, Color col) {
            UIHelper::DrawTextSmooth(lbl, static_cast<int>(r.x + 16.0f), static_cast<int>(y), 12, Palette::UI_MUTED);
            for (int b = 0; b < 5; ++b) {
                Rectangle seg{r.x + 88.0f + b * 32.0f, y + 1.0f, 26.0f, 12.0f};
                DrawRectangleRounded(seg, 0.4f, 4, (b < val) ? col : Color{42, 52, 72, 255});
                DrawRectangleRoundedLinesEx(seg, 0.4f, 4, 1.4f, Palette::INK);
            }
        };
        drawStatRow("POWER",   prof.statPower,   r.y + 66.0f, {252, 112, 74, 255});
        drawStatRow("SPEED",   prof.statSpeed,   r.y + 88.0f, {74, 206, 252, 255});
        drawStatRow("DEFENSE", prof.statDefense, r.y + 110.0f, {92, 224, 126, 255});

        // Clickable Rumah Tupi & Rara vs Seragam Gaya 3D Costume Toggle Pill!
        const bool useHouse = useWardrobeCostume_[idx];
        Rectangle cosBtn{r.x + 250.0f, r.y + 66.0f, 90.0f, 54.0f};
        bool cosHov = input.IsMouseHovered(cosBtn);
        Color cBg = useHouse ? Color{48, 128, 108, 240} : Color{118, 72, 148, 240};
        if (cosHov) cBg = ColorBrightness(cBg, 0.14f);
        DrawRectangleRounded(cosBtn, 0.28f, 6, cBg);
        DrawRectangleRoundedLinesEx(cosBtn, 0.28f, 6, 1.6f, useHouse ? Palette::UI_GREEN : Palette::UI_GOLD);
        UIHelper::DrawCenteredText("KOSTUM 3D", static_cast<int>(cosBtn.x + cosBtn.width * 0.5f),
                                   static_cast<int>(cosBtn.y + 5.0f), 9, {236, 242, 252, 255});
        UIHelper::DrawCenteredOutlinedText(useHouse ? "RUMAH" : "GAYA",
                                           static_cast<int>(cosBtn.x + cosBtn.width * 0.5f),
                                           static_cast<int>(cosBtn.y + 18.0f), 13, WHITE, Palette::INK, 1);
        const char* cosKey = input.GetState(static_cast<PlayerId>(idx)).gamepadConnected
                           ? "[Segitiga]" : (isTupi ? "(R / Klik)" : "(U / Klik)");
        UIHelper::DrawCenteredText(cosKey, static_cast<int>(cosBtn.x + cosBtn.width * 0.5f),
                                   static_cast<int>(cosBtn.y + 37.0f), 9, Palette::UI_GOLD);

        Rectangle sigBox{r.x + 12.0f, r.y + 136.0f, r.width - 24.0f, 36.0f};
        DrawRectangleRounded(sigBox, 0.35f, 6, ColorAlpha(prof.accentColor, 0.22f));
        DrawRectangleRoundedLinesEx(sigBox, 0.35f, 6, 1.6f, prof.accentColor);
        const char* sigTxt = moku ? "Kejutan Gaya Acak Tiap Ronde ala Mokujin!" : prof.signatureMove;
        UIHelper::DrawCenteredOutlinedText(sigTxt, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(sigBox.y + 11.0f), 11, WHITE, Palette::INK, 1);

        Rectangle readyBar{r.x + 12.0f, r.y + r.height - 40.0f, r.width - 24.0f, 28.0f};
        const auto& st = input.GetState(static_cast<PlayerId>(idx));
        if (ready) {
            UIHelper::DrawGlossyRect(readyBar, {88, 224, 112, 255}, {46, 162, 68, 255}, WHITE, 0.5f, 1.8f);
            const char* cancelHint = st.gamepadConnected
                ? "SIAP BERTARUNG! ([Bulat]/[Kotak]: Batal)"
                : (isTupi ? "SIAP BERTARUNG! (G: Batal)" : "SIAP BERTARUNG! (L: Batal)");
            UIHelper::DrawCenteredOutlinedText(cancelHint, static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(readyBar.y + 6.0f), 12, WHITE, Palette::INK, 1);
        } else {
            const char* hint = st.gamepadConnected
                ? "D-Pad: Gaya | [Kotak]: Mokujin | [X]: SIAP"
                : (isTupi ? "WASD: Gaya | G: Mokujin | F: SIAP" : "Panah: Gaya | L: Mokujin | K: SIAP");
            UIHelper::DrawCenteredText(hint, static_cast<int>(r.x + r.width * 0.5f),
                                       static_cast<int>(readyBar.y + 6.0f), 11, Palette::UI_GOLD);
        }
    };

    drawInfoCard(0, {22.0f, 434.0f, 352.0f, 232.0f});
    drawInfoCard(1, {SCREEN_WIDTH - 374.0f, 434.0f, 352.0f, 232.0f});

    // 3-Arena Picker Strip cleanly centered above the 14-Style 7x2 Grid!
    UIHelper::DrawCenteredText("PILIH ARENA 3D (L1/R1 / Tab / Klik):", SCREEN_WIDTH / 2, 432, 11, Palette::UI_GOLD);
    const char* arenaShort[ARENA_COUNT] = {"DOJO TAMAN", "ATAP KASTIL", "PANTAI SUNSET"};
    const Color arenaCols[ARENA_COUNT] = {{88, 188, 82, 255}, {116, 134, 212, 255}, {252, 146, 64, 255}};
    for (int a = 0; a < ARENA_COUNT; ++a) {
        Rectangle aBtn{390.0f + a * 168.0f, 448.0f, 162.0f, 34.0f};
        bool sel = (static_cast<int>(selectedArena_) == a);
        bool hov = input.IsMouseHovered(aBtn);
        Color bg = sel ? ColorBrightness(arenaCols[a], -0.15f) : (hov ? Color{54, 68, 96, 240} : Color{32, 42, 62, 235});
        UIHelper::DrawPanel(aBtn, bg, sel ? Palette::UI_GOLD : ColorAlpha(arenaCols[a], 0.55f), 0.30f, sel ? 2.8f : 1.5f);
        UIHelper::DrawCenteredOutlinedText(arenaShort[a], static_cast<int>(aBtn.x + aBtn.width * 0.5f),
                                           static_cast<int>(aBtn.y + 10.0f), 11, WHITE, Palette::INK, 1);
    }

    // Center 14-Fighting-Style 7x2 Mokujin Grid!
    float slotW = 68.0f;
    float slotH = 82.0f;
    float gapX = 5.0f;
    float gapY = 8.0f;
    float gridW = 7.0f * slotW + 6.0f * gapX;
    float gridX = (SCREEN_WIDTH - gridW) * 0.5f;
    float gridY = 492.0f;
    for (int m = 0; m < FIGHTER_COUNT; ++m) {
        int col = m % 7;
        int row = m / 7;
        FighterId fid = static_cast<FighterId>(m);
        const auto& prof = DuelSimulation::GetProfile(fid);
        const auto& meta = GetStyleMeta(fid);
        Rectangle slot{gridX + col * (slotW + gapX), gridY + row * (slotH + gapY), slotW, slotH};
        bool p1On = !mokujinMode_[0] && (selectIndex_[0] == m);
        bool p2On = !mokujinMode_[1] && (selectIndex_[1] == m);
        bool hov = input.IsMouseHovered(slot);
        Color rim = (p1On && p2On) ? Palette::UI_GOLD : (p1On ? Palette::TUPI_PRIMARY : (p2On ? Palette::RARA_PRIMARY : (hov ? WHITE : Palette::UI_BORDER)));
        Color bg = ColorAlpha(prof.outfitSecondary, 0.38f);
        if (fid == FighterId::Alina) bg = ColorAlpha({212, 62, 138, 255}, 0.44f);
        else if (fid == FighterId::Zara) bg = ColorAlpha({142, 42, 186, 255}, 0.44f);
        else if (fid == FighterId::Tariq) bg = ColorAlpha({194, 54, 58, 255}, 0.42f);
        UIHelper::DrawPanel(slot, bg, rim, 0.18f, (p1On || p2On) ? 2.8f : 1.4f);

        // Clean Iconic Fighting Style Emblem Badge (Belt/Wing/Lightning/Katana/Glove!)
        Vector2 pCen{slot.x + slot.width * 0.5f, slot.y + 27.0f};
        DrawCircleV(pCen, 17.0f, Palette::INK);
        DrawCircleV(pCen, 14.5f, ColorBrightness(prof.accentColor, -0.25f));
        DrawCircleLinesV(pCen, 14.5f, prof.accentColor);

        if (fid == FighterId::Ryuji) {
            // Lightning bolt icon
            DrawLineEx({pCen.x + 3.0f, pCen.y - 10.0f}, {pCen.x - 4.0f, pCen.y + 1.0f}, 3.2f, WHITE);
            DrawLineEx({pCen.x - 4.0f, pCen.y + 1.0f}, {pCen.x + 4.0f, pCen.y + 1.0f}, 3.2f, WHITE);
            DrawLineEx({pCen.x + 4.0f, pCen.y + 1.0f}, {pCen.x - 3.0f, pCen.y + 10.0f}, 3.2f, {120, 236, 255, 255});
        } else if (fid == FighterId::Alina) {
            // Twin cyber jet wings icon
            DrawLineEx({pCen.x, pCen.y + 3.0f}, {pCen.x - 11.0f, pCen.y - 7.0f}, 3.0f, {104, 240, 255, 255});
            DrawLineEx({pCen.x, pCen.y + 3.0f}, {pCen.x + 11.0f, pCen.y - 7.0f}, 3.0f, {104, 240, 255, 255});
            DrawLineEx({pCen.x, pCen.y + 5.0f}, {pCen.x - 9.0f, pCen.y + 4.0f}, 2.4f, {255, 130, 210, 255});
            DrawLineEx({pCen.x, pCen.y + 5.0f}, {pCen.x + 9.0f, pCen.y + 4.0f}, 2.4f, {255, 130, 210, 255});
            DrawCircleV({pCen.x, pCen.y + 3.0f}, 3.2f, WHITE);
        } else if (fid == FighterId::Kenshin) {
            // Glowing Katana slash icon
            DrawLineEx({pCen.x - 9.0f, pCen.y + 9.0f}, {pCen.x + 9.0f, pCen.y - 9.0f}, 3.4f, {92, 255, 192, 255});
            DrawLineEx({pCen.x - 6.0f, pCen.y + 2.0f}, {pCen.x - 1.0f, pCen.y + 7.0f}, 2.5f, Palette::UI_GOLD);
        } else if (fid == FighterId::Bara || fid == FighterId::Leon) {
            // Boxing / Power glove icon
            DrawCircleV({pCen.x, pCen.y - 1.0f}, 8.5f, (fid == FighterId::Bara) ? Color{255, 118, 42, 255} : Color{72, 168, 255, 255});
            DrawRectangleRounded({pCen.x - 6.0f, pCen.y + 5.0f, 12.0f, 5.0f}, 0.5f, 4, Palette::UI_GOLD);
        } else if (fid == FighterId::Titan) {
            // Golden Lucha Crown/Mask icon
            DrawCircleV({pCen.x, pCen.y + 1.0f}, 8.0f, Palette::UI_GOLD);
            DrawCircleV({pCen.x - 3.0f, pCen.y}, 1.8f, Palette::INK);
            DrawCircleV({pCen.x + 3.0f, pCen.y}, 1.8f, Palette::INK);
        } else if (fid == FighterId::Zara) {
            // Glowing Mystic Gem icon
            DrawPoly(pCen, 4, 9.0f, 0.0f, {218, 86, 255, 255});
            DrawPoly(pCen, 4, 4.5f, 0.0f, WHITE);
        } else {
            // Clean Stylized Martial Star / Belt Emblem
            DrawPoly(pCen, 5, 9.5f, -18.0f, WHITE);
            DrawCircleV(pCen, 4.5f, prof.accentColor);
        }

        UIHelper::DrawCenteredOutlinedText(meta.shortName, static_cast<int>(slot.x + slot.width * 0.5f),
                                           static_cast<int>(slot.y + 49.0f), 10, WHITE, Palette::INK, 1);
        UIHelper::DrawCenteredText(meta.tag, static_cast<int>(slot.x + slot.width * 0.5f),
                                   static_cast<int>(slot.y + 64.0f), 9, prof.accentColor);

        if (p1On) {
            DrawCircleV({slot.x + 11.0f, slot.y + 11.0f}, 8.0f, Palette::TUPI_PRIMARY);
            UIHelper::DrawCenteredText("1", static_cast<int>(slot.x + 11.0f), static_cast<int>(slot.y + 6.0f), 10, WHITE);
        }
        if (p2On) {
            DrawCircleV({slot.x + slot.width - 11.0f, slot.y + 11.0f}, 8.0f, Palette::RARA_PRIMARY);
            UIHelper::DrawCenteredText("2", static_cast<int>(slot.x + slot.width - 11.0f), static_cast<int>(slot.y + 6.0f), 10, WHITE);
        }
    }

    DrawRectangle(0, SCREEN_HEIGHT - 38, SCREEN_WIDTH, 38, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Chibi Tupi & Rara: Pilih Gaya (D-Pad+[X] / WASD+F / Panah+K)  |  G/L/[Kotak]: Mode Mokujin  |  L1/R1/Tab: Arena  |  [Bulat]/Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 25, 12, Palette::UI_TEXT);
}

// ============================================================================
// AAA METALLIC BEVELED SLANTED HEALTH BAR (OPSI A VISUAL POLISH!)
// ============================================================================
void DuelScene::DrawBeveledHealthBar(Rectangle rect, float hpFrac, float trailFrac,
                                     bool drainRightToLeft, bool lowRage, Color accent) const {
    float hp = std::clamp(hpFrac, 0.0f, 1.0f);
    float tr = std::clamp(trailFrac, hp, 1.0f);
    const float slant = 16.0f; // Classic angled fighting-game bezel leaning toward center!

    auto makeBarQuad = [&](float x0, float x1, float yTop, float yBot,
                           Vector2& tl, Vector2& trP, Vector2& br, Vector2& bl) {
        if (drainRightToLeft) {
            // Left player bar: slants inward (\ on right edge, \ on left edge)
            tl  = {x0 - slant * 0.35f, yTop};
            trP = {x1 - slant,         yTop};
            br  = {x1,                 yBot};
            bl  = {x0 + slant * 0.65f, yBot};
        } else {
            // Right player bar: symmetric mirror (/ on left edge, / on right edge)
            tl  = {x0 + slant,         yTop};
            trP = {x1 + slant * 0.35f, yTop};
            br  = {x1 - slant * 0.65f, yBot};
            bl  = {x0,                 yBot};
        }
    };

    // 1. Dark Gunmetal Outer Chassis + Metallic Bevel Rim
    Vector2 oTL, oTR, oBR, oBL;
    makeBarQuad(rect.x - 5.0f, rect.x + rect.width + 5.0f, rect.y - 5.0f, rect.y + rect.height + 5.0f, oTL, oTR, oBR, oBL);
    DrawSlantedQuad(oTL, oTR, oBR, oBL, {26, 30, 40, 255}, {12, 14, 20, 255});

    Vector2 bTL, bTR, bBR, bBL;
    makeBarQuad(rect.x - 2.5f, rect.x + rect.width + 2.5f, rect.y - 2.5f, rect.y + rect.height + 2.5f, bTL, bTR, bBR, bBL);
    Color rimTop = lowRage ? Color{255, 168, 72, 255} : Color{236, 224, 198, 255};
    Color rimBot = lowRage ? Color{212, 42, 42, 255}  : Color{118, 128, 148, 255};
    DrawSlantedQuad(bTL, bTR, bBR, bBL, rimTop, rimBot);

    // 2. Dark Recessed Inner Track
    Vector2 iTL, iTR, iBR, iBL;
    makeBarQuad(rect.x, rect.x + rect.width, rect.y, rect.y + rect.height, iTL, iTR, iBR, iBL);
    DrawSlantedQuad(iTL, iTR, iBR, iBL, {24, 22, 32, 255}, {44, 38, 52, 255});

    // Helper for proportional slanted fill from outer edge toward center (or center outward)
    auto fillSubQuad = [&](float frac, float padY, Vector2& qTL, Vector2& qTR, Vector2& qBR, Vector2& qBL) {
        float yT = rect.y + padY;
        float yB = rect.y + rect.height - padY;
        float tNorm = (yT - rect.y) / rect.height;
        float bNorm = (yB - rect.y) / rect.height;
        auto lerpV = [](Vector2 a, Vector2 b, float u) {
            return Vector2{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u};
        };
        Vector2 rowTL = lerpV(iTL, iBL, tNorm);
        Vector2 rowTR = lerpV(iTR, iBR, tNorm);
        Vector2 rowBL = lerpV(iTL, iBL, bNorm);
        Vector2 rowBR = lerpV(iTR, iBR, bNorm);
        if (drainRightToLeft) {
            // P1 bar anchors to center (right side) and drains inward from left!
            qTL = lerpV(rowTR, rowTL, frac);
            qTR = rowTR;
            qBR = rowBR;
            qBL = lerpV(rowBR, rowBL, frac);
        } else {
            // P2 bar anchors to center (left side) and drains inward from right!
            qTL = rowTL;
            qTR = lerpV(rowTL, rowTR, frac);
            qBR = lerpV(rowBL, rowBR, frac);
            qBL = rowBL;
        }
    };

    // 3. Red Damage Trail Bar (smoothly chases current HP!)
    if (tr > 0.004f) {
        Vector2 tTL, tTR, tBR, tBL;
        fillSubQuad(tr, 2.5f, tTL, tTR, tBR, tBL);
        DrawSlantedQuad(tTL, tTR, tBR, tBL, {236, 56, 62, 255}, {152, 22, 32, 255});
    }

    // 4. Rich Golden-Amber -> Fiery-Orange Horizontal Gradient Health Fill + Glossy Specular Strip!
    if (hp > 0.004f) {
        Vector2 hTL, hTR, hBR, hBL;
        fillSubQuad(hp, 2.5f, hTL, hTR, hBR, hBL);
        Color cOuter = {252, 214, 62, 255};  // Radiant sunlit gold
        Color cInner = {244, 118, 34, 255};  // Warm amber-orange near center crest
        if (hp < 0.28f) {
            float flash = 0.5f + 0.5f * std::sin(visualTime_ * 14.0f);
            cOuter = ColorLerp({255, 94, 54, 255}, Palette::UI_GOLD, flash * 0.55f);
            cInner = {218, 34, 42, 255};
        }
        if (drainRightToLeft) {
            DrawSlantedQuadH(hTL, hTR, hBR, hBL, cOuter, cInner);
        } else {
            DrawSlantedQuadH(hTL, hTR, hBR, hBL, cInner, cOuter);
        }

        // Top glossy highlight band (glassy arcade sheen!)
        Vector2 sTL = hTL, sTR = hTR;
        Vector2 sBL{hTL.x + (hBL.x - hTL.x) * 0.42f, hTL.y + (hBL.y - hTL.y) * 0.42f};
        Vector2 sBR{hTR.x + (hBR.x - hTR.x) * 0.42f, hTR.y + (hBR.y - hTR.y) * 0.42f};
        DrawSlantedQuad(sTL, sTR, sBR, sBL, ColorAlpha(WHITE, 0.42f), ColorAlpha(WHITE, 0.05f));
    }

    // 5. Crisp Metallic Accent Line under the Bezel
    DrawLineEx({oBL.x + 6.0f, oBL.y + 3.0f}, {oBR.x - 6.0f, oBR.y + 3.0f}, 2.4f, ColorAlpha(accent, 0.90f));
}

void DuelScene::DrawFightingHUD(const InputManager& input) const {
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    const auto& m0 = GetStyleMeta(f0.fighter);
    const auto& m1 = GetStyleMeta(f1.fighter);
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);

    // Soft cinematic top vignette so metallic HUD pops crisply over any sky!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 118, ColorAlpha({12, 16, 26, 255}, 0.72f), ColorAlpha(BLACK, 0.0f));

    // P1 & P2 Angled Metallic Health Bars flanking the Center Gold Crest!
    const float barY = 34.0f;
    const float barH = 26.0f;
    const float barW = 466.0f;
    DrawBeveledHealthBar({94.0f, barY, barW, barH}, f0.hp / f0.maxHp, f0.trailHp / f0.maxHp,
                         true, f0.IsInRage(), Palette::TUPI_PRIMARY);
    DrawBeveledHealthBar({SCREEN_WIDTH - 94.0f - barW, barY, barW, barH}, f1.hp / f1.maxHp, f1.trailHp / f1.maxHp,
                         false, f1.IsInRage(), Palette::RARA_PRIMARY);

    // Center Octagonal Metallic Gold Timer Emblem (inspired by AAA fighting HUD!)
    Vector2 crestCen{SCREEN_WIDTH * 0.5f, 48.0f};
    DrawPoly(crestCen, 8, 48.0f, 22.5f, Palette::INK);
    DrawPoly(crestCen, 8, 44.5f, 22.5f, {226, 186, 98, 255}); // Brushed Gold Bevel
    DrawPoly(crestCen, 8, 39.5f, 22.5f, {32, 30, 42, 255});   // Deep Gunmetal Face
    DrawPolyLinesEx(crestCen, 8, 41.0f, 22.5f, 1.8f, ColorAlpha(WHITE, 0.45f));

    char rBuf[20], tBuf[16];
    std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
    std::snprintf(tBuf, sizeof(tBuf), "%02d", static_cast<int>(std::ceil(sim_.GetRoundTimer())));
    UIHelper::DrawCenteredOutlinedText(rBuf, SCREEN_WIDTH / 2, 18, 12, {255, 226, 132, 255}, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(tBuf, SCREEN_WIDTH / 2, 34, 34, WHITE, Palette::INK, 2);

    // Sleek Engraved Arena Nameplate under Timer Crest
    Rectangle arenaTag{SCREEN_WIDTH * 0.5f - 66.0f, 88.0f, 132.0f, 20.0f};
    DrawRectangleRounded(arenaTag, 0.45f, 6, ColorAlpha({18, 22, 32, 255}, 0.82f));
    DrawRectangleRoundedLinesEx(arenaTag, 0.45f, 6, 1.2f, ColorAlpha({232, 194, 108, 255}, 0.72f));
    UIHelper::DrawCenteredOutlinedText(GetArenaName(sim_.GetArena()), SCREEN_WIDTH / 2, 92, 10, Palette::UI_GOLD, Palette::INK, 1);

    // P1 Circular Metallic Portrait Medallion + Style Label + Round Orbs
    Vector2 p1Med{50.0f, 48.0f};
    DrawCircleV(p1Med, 34.0f, Palette::INK);
    DrawCircleV(p1Med, 31.0f, Palette::TUPI_PRIMARY);
    DrawCircleV(p1Med, 27.5f, {42, 34, 46, 255});
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, p1Med, 25.0f);
    DrawCircleLinesV(p1Med, 31.0f, ColorAlpha(WHITE, 0.55f));

    std::string p1Title = std::string("TUPI") + (sim_.IsMokujinMode(PlayerId::Tupi) ? " [MOKUJIN] > " : "  |  ") + m0.fullName;
    UIHelper::DrawOutlinedText(p1Title.c_str(), 96, 10, 16, {255, 214, 138, 255}, Palette::INK, 2);

    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Tupi);
        Vector2 c{554.0f - r * 28.0f, 76.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.5f, won ? Color{255, 212, 68, 255} : Color{54, 60, 74, 255});
        if (won) DrawCircleV({c.x - 2.0f, c.y - 2.0f}, 3.0f, WHITE);
    }
    if (f0.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{94.0f, 69.0f, 232.0f, 24.0f};
        DrawRectangleRounded({rPill.x - 3.0f, rPill.y - 3.0f, rPill.width + 6.0f, rPill.height + 6.0f},
                             0.45f, 6, ColorAlpha({255, 92, 32, 255}, 0.45f * pulse));
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 36, 245}, {244, 138, 28, 248}, pulse * 0.48f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        const char* p1RageTxt = s1.gamepadConnected ? "RAGE ART SIAP! (R1 / Kotak+X)" : "RAGE ART SIAP! (F+G)";
        UIHelper::DrawCenteredOutlinedText(p1RageTxt, static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 6.0f), 11, WHITE, Palette::INK, 1);
    }

    // P2 Circular Metallic Portrait Medallion + Style Label + Round Orbs
    Vector2 p2Med{SCREEN_WIDTH - 50.0f, 48.0f};
    DrawCircleV(p2Med, 34.0f, Palette::INK);
    DrawCircleV(p2Med, 31.0f, Palette::RARA_PRIMARY);
    DrawCircleV(p2Med, 27.5f, {42, 34, 46, 255});
    CharacterRenderer::DrawPortrait(PlayerId::Rara, p2Med, 25.0f);
    DrawCircleLinesV(p2Med, 31.0f, ColorAlpha(WHITE, 0.55f));

    std::string p2Title = std::string(m1.fullName) + (sim_.IsMokujinMode(PlayerId::Rara) ? " < [MOKUJIN] RARA" : "  |  RARA");
    int p2W = UIHelper::MeasureTextSmooth(p2Title.c_str(), 16);
    UIHelper::DrawOutlinedText(p2Title.c_str(), SCREEN_WIDTH - 96 - p2W, 10, 16, {255, 178, 224, 255}, Palette::INK, 2);

    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Rara);
        Vector2 c{SCREEN_WIDTH - 554.0f + r * 28.0f, 76.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.5f, won ? Color{255, 212, 68, 255} : Color{54, 60, 74, 255});
        if (won) DrawCircleV({c.x - 2.0f, c.y - 2.0f}, 3.0f, WHITE);
    }
    if (f1.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{SCREEN_WIDTH - 326.0f, 69.0f, 232.0f, 24.0f};
        DrawRectangleRounded({rPill.x - 3.0f, rPill.y - 3.0f, rPill.width + 6.0f, rPill.height + 6.0f},
                             0.45f, 6, ColorAlpha({72, 218, 255, 255}, 0.45f * pulse));
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 72, 245}, {238, 72, 162, 248}, pulse * 0.48f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, {126, 236, 255, 255});
        const char* p2RageTxt = s2.gamepadConnected ? "RAGE ART SIAP! (R1 / Kotak+X)" : "RAGE ART SIAP! (K+L)";
        UIHelper::DrawCenteredOutlinedText(p2RageTxt, static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 6.0f), 11, WHITE, Palette::INK, 1);
    }

    // Bold Fighting Arcade Combo Counter!
    auto drawComboCounter = [&](const FighterState& f, int x, Color accent) {
        if (f.comboHits >= 2 && f.comboDisplayTimer > 0.01f) {
            char hitBuf[24], dmgBuf[32];
            std::snprintf(hitBuf, sizeof(hitBuf), "%d HITS!", f.comboHits);
            std::snprintf(dmgBuf, sizeof(dmgBuf), "%d DAMAGE", f.comboDamage);
            UIHelper::DrawCenteredOutlinedText(hitBuf, x, 114, 38, Palette::UI_GOLD, Palette::INK, 3);
            UIHelper::DrawCenteredOutlinedText(dmgBuf, x, 154, 17, WHITE, Palette::INK, 2);
            DrawLineEx({static_cast<float>(x - 56), 174.0f}, {static_cast<float>(x + 56), 174.0f}, 2.4f, accent);
        }
    };
    drawComboCounter(f0, 168, Palette::TUPI_PRIMARY);
    drawComboCounter(f1, SCREEN_WIDTH - 168, Palette::RARA_PRIMARY);

    // Sleek Bottom Control Strip
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha({14, 18, 28, 255}, 0.88f));
    DrawLine(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, SCREEN_HEIGHT - 44, ColorAlpha({226, 188, 102, 255}, 0.35f));
    std::string h1 = s1.gamepadConnected
        ? ("P1 " + s1.controllerTag + ": Guard | L1: Sidestep | [Kotak]/[Segitiga]: Pukul | [X]/[Bulat]: Tendang | R1: Banting")
        : "P1 [KB]: A/D Jalan(Guard) | W: 3D Sidestep | S: Jongkok | F: Pukul | G: Tendang | F+G: Banting";
    std::string h2 = s2.gamepadConnected
        ? ("P2 " + s2.controllerTag + ": Guard | L1: Sidestep | [Kotak]/[Segitiga]: Pukul | [X]/[Bulat]: Tendang | R1: Banting")
        : "P2 [KB]: Panah Jalan | Atas: 3D Sidestep | Bawah: Jongkok | K: Pukul | L: Tendang | K+L: Banting";
    UIHelper::DrawTextSmooth(h1.c_str(), 16, SCREEN_HEIGHT - 38, 11, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 11);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 16 - w2, SCREEN_HEIGHT - 38, 11, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Kombo: P-P-P / K-K-K-K  |  Maju+P/K (Jurus Khas)  |  Saat Terbang + W/Atas/Serang: AIR TECH (Lepas Kombo!)  |  START/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 18, 11, Palette::UI_GOLD);
}

void DuelScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetMatchWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const auto& winFighter = sim_.GetFighter(sim_.GetMatchWinner());
    const auto& winMeta = GetStyleMeta(winFighter.fighter);

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);

    std::string winHead = std::string(tupiWon ? "TUPI (" : "RARA (") + winMeta.shortName + ") JUARA!";
    UIHelper::DrawCenteredOutlinedText(winHead.c_str(), SCREEN_WIDTH / 2, 114, 28, Palette::UI_GOLD, Palette::INK, 3);
    char scoreSub[64];
    std::snprintf(scoreSub, sizeof(scoreSub), "Skor Ronde: Tupi %d - %d Rara",
                  sim_.GetRoundsWon(PlayerId::Tupi), sim_.GetRoundsWon(PlayerId::Rara));
    UIHelper::DrawCenteredText(scoreSub, SCREEN_WIDTH / 2, 154, 18, winColor);

    CharacterVisualState winVS;
    winVS.pos = {SCREEN_WIDTH * 0.5f, 272.0f};
    winVS.facing = {0.0f, 1.0f};
    winVS.walkPhase = visualTime_;
    winVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 16.0f;
    winVS.emoteTimer = 1.0f;
    winVS.scale = 1.32f;
    winVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(sim_.GetMatchWinner(), winVS);

    char tCmb[16], rCmb[16];
    std::snprintf(tCmb, sizeof(tCmb), "%d Hit", sim_.GetFighter(PlayerId::Tupi).maxCombo);
    std::snprintf(rCmb, sizeof(rCmb), "%d Hit", sim_.GetFighter(PlayerId::Rara).maxCombo);
    UIHelper::DrawStatPill({modal.x + 100.0f, 304.0f, 200.0f, 48.0f}, "MAX KOMBO TUPI", tCmb, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + modal.width - 300.0f, 304.0f, 200.0f, 48.0f}, "MAX KOMBO RARA", rCmb, Palette::RARA_PRIMARY);

    const char* opts[3] = {"Tanding Ulang", "Ganti Gaya Bertarung", "Kembali ke Playground"};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 64.0f, modal.width - 230.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, winColor, visualTime_);
    }

    UIHelper::DrawCenteredText("D-Pad/Atas-Bawah: Pilih   |   [X] / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

void DuelScene::DrawInspectUI() const {
    const float cellW = static_cast<float>(SCREEN_WIDTH) / 3.0f;
    const float cellH = static_cast<float>(SCREEN_HEIGHT - 38) / 2.0f;
    const char* labels[6] = {
        "FRONT VIEW (0 deg)",
        "THREE-QUARTER (38 deg)",
        "SIDE PROFILE (90 deg)",
        "BACK VIEW (180 deg)",
        "CHIBI FACE CLOSE-UP",
        "MOKUJIN STYLE GEAR CLOSE-UP"
    };

    for (int i = 0; i < 6; ++i) {
        int col = i % 3;
        int row = i / 3;
        float x = col * cellW;
        float y = row * cellH;
        DrawRectangleLinesEx({x, y, cellW, cellH}, 1.5f, ColorAlpha(WHITE, 0.22f));
        DrawRectangle(static_cast<int>(x + 8), static_cast<int>(y + 8), 232, 22, ColorAlpha(BLACK, 0.58f));
        UIHelper::DrawTextSmooth(labels[i], static_cast<int>(x + 14), static_cast<int>(y + 12), 12, {236, 240, 248, 255});
    }

    DrawRectangle(0, SCREEN_HEIGHT - 38, SCREEN_WIDTH, 38, {20, 24, 32, 248});
    DrawLine(0, SCREEN_HEIGHT - 38, SCREEN_WIDTH, SCREEN_HEIGHT - 38, ColorAlpha(WHITE, 0.25f));
    const auto& meta = GetStyleMeta(inspectFighter_);
    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "CHIBI 3D STUDIO INSPECT  |  %s  |  %s (%s)  |  PBR Uniforms: %d/%d",
                  (inspectFighter_ == FighterId::Alina) ? "CHIBI RARA" : "CHIBI TUPI",
                  meta.fullName, meta.summary,
                  pbr_.CountBoundUniforms(), DuelPBRRenderer::TOTAL_CUSTOM_UNIFORMS);
    UIHelper::DrawCenteredText(buf, SCREEN_WIDTH / 2, SCREEN_HEIGHT - 26, 14, {220, 232, 248, 255});
}

} // namespace trp
