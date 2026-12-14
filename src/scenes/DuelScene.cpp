#include "scenes/DuelScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace duel;

namespace {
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

    // Analytical 2-bone IK solver so knees & elbows bend naturally like real human limbs!
    Vector3 SolveTwoBoneIK(Vector3 root, Vector3 target, Vector3 poleDir, float len1, float len2) {
        Vector3 toT = Sub3(target, root);
        float rawDist = Len3(toT);
        Vector3 dir = Norm3(toT, {0.0f, -1.0f, 0.0f});
        float maxReach = (len1 + len2) * 0.992f;
        float minReach = std::fabs(len1 - len2) + 0.04f;
        float d = std::clamp(rawDist, minReach, maxReach);

        float cosA = std::clamp((len1 * len1 + d * d - len2 * len2) / (2.0f * len1 * d), -1.0f, 1.0f);
        float along = cosA * len1;
        float perpDist = std::sqrt(std::max(0.0f, len1 * len1 - along * along));

        // Orthogonalize poleDir against dir
        Vector3 bend = Sub3(poleDir, Scale3(dir, Dot3(poleDir, dir)));
        bend = Norm3(bend, {0.0f, 0.0f, 1.0f});
        return Add3(Add3(root, Scale3(dir, along)), Scale3(bend, perpDist));
    }

    Color AltColor(Color c, bool alt) {
        if (!alt) return c;
        return Color{
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.b) * 7 / 10 + 48, 0, 255)),
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.g) * 8 / 10 + 28, 0, 255)),
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.r) * 9 / 10 + 30, 0, 255)),
            c.a
        };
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

}

DuelScene::DuelScene() {
    Init3DResources();
    Reset();
}

DuelScene::~DuelScene() {
    Unload3DResources();
}

void DuelScene::Init3DResources() {
    if (resourcesReady_) return;
    pbr_.Init();
    hdModels_.Init();
    sphereModel_ = LoadModelFromMesh(GenMeshSphere(1.0f, 24, 24));
    cylModel_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 24));
    boxModel_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    coneModel_ = LoadModelFromMesh(GenMeshCone(1.0f, 1.0f, 28));
    defaultShader_ = sphereModel_.materials[0].shader;
    if (pbr_.IsReady()) {
        Shader pbrSh = pbr_.GetShader();
        sphereModel_.materials[0].shader = pbrSh;
        cylModel_.materials[0].shader = pbrSh;
        boxModel_.materials[0].shader = pbrSh;
        coneModel_.materials[0].shader = pbrSh;
    }
    resourcesReady_ = true;
}

void DuelScene::Unload3DResources() {
    if (!resourcesReady_) return;
    if (IsWindowReady()) {
        sphereModel_.materials[0].shader = defaultShader_;
        cylModel_.materials[0].shader = defaultShader_;
        boxModel_.materials[0].shader = defaultShader_;
        coneModel_.materials[0].shader = defaultShader_;
        UnloadModel(sphereModel_);
        UnloadModel(cylModel_);
        UnloadModel(boxModel_);
        UnloadModel(coneModel_);
        hdModels_.Unload();
        pbr_.Unload();
    }
    resourcesReady_ = false;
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
    // Seamless smooth capsule limb with organic muscle taper & zero pinched gaps!
    float rAvg = (rA + rB) * 0.5f;
    DrawLitLimb(a, b, rAvg, col);
    DrawLitSphere(a, rA, col);
    DrawLitSphere(b, rB, col);
    if (std::fabs(rA - rB) > 0.006f) {
        // Subtle anatomical muscle fullness near the upper third of thigh/calf/bicep
        Vector3 upperMid = Add3(Scale3(a, 0.65f), Scale3(b, 0.35f));
        DrawLitSphere(upperMid, std::max(rA, rB) * 0.96f, col);
    }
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
    callouts_.clear();
    particles_.Clear();
}

void DuelScene::Reset() {
    if (phase_ == DuelPhase::Fighting) {
        StartFightWithSelectedFighters();
    } else {
        selectIndex_ = {0, 1}; // Ryuji vs Alina!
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
    animControllers_[0].Reset(sim_.GetFighter(PlayerId::Tupi));
    animControllers_[1].Reset(sim_.GetFighter(PlayerId::Rara));
    particles_.Clear();
    sparks3d_.clear();
    dust3d_.clear();
    trails3d_.clear();
    prevTrailValid_.fill(false);
    callouts_.clear();
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    confettiTimer_ = 0.0f;
    inputGuard_ = 0.35f;
    demoActionFreeze_ = false;
    resultRecorded_ = false;
    endSelection_ = 0;
    camPos_ = {0.0f, 2.55f, 7.2f};
    camTarget_ = {0.0f, 1.15f, 0.0f};
}

void DuelScene::QuickStartFight(duel::ArenaTheme arena, bool demoRage,
                                duel::FighterId p1, duel::FighterId p2, bool demoAction,
                                duel::MoveId p1DemoMove, duel::MoveId p2DemoMove) {
    selectedArena_ = arena;
    selectIndex_[0] = static_cast<int>(p1);
    selectIndex_[1] = static_cast<int>(p2);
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
        f0.pos = {-1.15f, 0.0f, 0.0f};
        f1.pos = {+1.15f, 0.0f, 0.0f};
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

        // Seed expressive Phase 3 Combat VFX (swept 3D motion arc, directional hit sparks & ground dust!)
        for (int k = 0; k < 6; ++k) {
            float u0 = static_cast<float>(k) / 6.0f;
            float u1 = static_cast<float>(k + 1) / 6.0f;
            float a0 = -0.95f + u0 * 1.45f;
            float a1 = -0.95f + u1 * 1.45f;
            MotionTrailQuad q{};
            q.tipA  = {-0.62f + std::cos(a0) * 0.62f, 1.38f + std::sin(a0) * 0.56f, 0.06f};
            q.baseA = {-0.62f + std::cos(a0) * 0.34f, 1.32f + std::sin(a0) * 0.30f, 0.06f};
            q.tipB  = {-0.62f + std::cos(a1) * 0.62f, 1.38f + std::sin(a1) * 0.56f, 0.06f};
            q.baseB = {-0.62f + std::cos(a1) * 0.34f, 1.32f + std::sin(a1) * 0.30f, 0.06f};
            q.color = {92, 224, 255, 255};
            q.maxLife = 0.22f;
            q.life = q.maxLife * (0.35f + 0.65f * u1);
            trails3d_.push_back(q);
        }
        for (int k = 0; k < 10; ++k) {
            float ang = static_cast<float>(k) * (2.0f * PI / 10.0f) + 0.3f;
            Spark3D sp{};
            sp.pos = {-0.08f, 1.44f, 0.08f};
            sp.vel = {std::cos(ang) * 5.2f, std::sin(ang) * 4.4f, std::sin(ang * 2.0f) * 2.2f};
            sp.color = (k % 2 == 0) ? Color{255, 232, 128, 255} : Color{98, 230, 255, 255};
            sp.radius = 0.055f;
            sp.streakLen = 0.32f;
            sp.maxLife = 0.32f;
            sp.life = 0.26f;
            sparks3d_.push_back(sp);
        }
        SpawnGroundDust({-1.15f, 0.05f, 0.0f}, 6, 1.8f, 0.14f, {236, 214, 178, 255});
        SpawnGroundDust({+1.15f, 0.05f, 0.0f}, 5, 1.6f, 0.13f, {236, 214, 178, 255});

        camPos_ = {0.0f, 2.25f, 6.05f};
        camTarget_ = {0.0f, 1.14f, 0.0f};
    }
}

void DuelScene::QuickStartInspect(FighterId fighter) {
    Reset();
    phase_ = DuelPhase::Inspection;
    inspectFighter_ = fighter;
    inspectLogged_ = false;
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
        cmd.sidestepUp = s.upPressed;
        cmd.crouchHeld = (s.move.y > 0.48f);
        bool bothPressed = (s.action1Pressed && s.action2Down) || (s.action2Pressed && s.action1Down);
        if (bothPressed) {
            cmd.throwPressed = true;
        } else {
            cmd.punchPressed = s.action1Pressed;
            cmd.kickPressed = s.action2Pressed;
        }
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Update Phase 3 modular Animation Controllers (layered crossfading, hit-stop sync, spring secondary motion!)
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
                SpawnGroundDust({f.pos.x, 0.35f, f.pos.z}, 6, 2.2f, 0.10f, {118, 232, 255, 255});
            }
        }
    }

    // Smooth Tekken dynamic 3D side-orbiting camera!
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    Vector3 mid{
        (f0.pos.x + f1.pos.x) * 0.5f,
        1.14f + (f0.pos.y + f1.pos.y) * 0.35f,
        (f0.pos.z + f1.pos.z) * 0.5f
    };
    float sep = std::sqrt((f1.pos.x - f0.pos.x) * (f1.pos.x - f0.pos.x) +
                          (f1.pos.z - f0.pos.z) * (f1.pos.z - f0.pos.z));
    float camDist = std::clamp(5.1f + sep * 0.68f, 5.7f, 9.2f);
    float camYaw = sim_.GetArenaCameraYaw();
    Vector3 sideDir{-std::sin(camYaw), 0.0f, std::cos(camYaw)};

    Vector3 desiredPos{
        mid.x + sideDir.x * camDist,
        2.35f + sep * 0.11f,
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
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed()) {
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
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.rightPressed) {
                col = (col + 1) % 7;
                selectIndex_[i] = row * 7 + col;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.upPressed || s.downPressed) {
                row = 1 - row;
                selectIndex_[i] = row * 7 + col;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.action1Pressed) {
                selectReady_[i] = true;
                AudioManager::PlaySfx(SfxType::UiConfirm);
            }
        } else if (s.action2Pressed) {
            selectReady_[i] = false;
            selectLockDelay_ = 0.0f;
            AudioManager::PlaySfx(SfxType::UiBack);
        }
    }

    // Mouse click support on 14-fighter 7x2 roster grid!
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
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
    }

    const Rectangle cardRects[2] = {
        {22.0f, 434.0f, 352.0f, 232.0f},
        {SCREEN_WIDTH - 374.0f, 434.0f, 352.0f, 232.0f}
    };
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        Rectangle readyBar{cardRects[i].x + 14.0f, cardRects[i].y + cardRects[i].height - 42.0f, cardRects[i].width - 28.0f, 32.0f};
        if (input.IsMouseClicked(readyBar)) {
            selectReady_[i] = !selectReady_[i];
            if (!selectReady_[i]) selectLockDelay_ = 0.0f;
            AudioManager::PlaySfx(selectReady_[i] ? SfxType::UiConfirm : SfxType::UiBack);
        }
    }

    // 3-Arena selector buttons cleanly centered above the 7x2 roster grid
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_E)) {
        selectedArena_ = static_cast<ArenaTheme>((static_cast<int>(selectedArena_) + 1) % ARENA_COUNT);
        AudioManager::PlaySfx(SfxType::UiMove);
    } else if (IsKeyPressed(KEY_Q)) {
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
                spawnSparks(ev.pos, Palette::UI_GOLD, 12, 5.2f, knockDir, 0.32f);
                animControllers_[victimIdx].OnHitReceived(false, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.10f;
                shakeIntensity_ = 0.14f;
                break;

            case DuelEventType::ChainsawHit:
                spawnSparks(ev.pos, {255, 86, 188, 255}, 16, 6.6f, knockDir, 0.44f);
                spawnSparks(ev.pos, {68, 240, 255, 255}, 12, 5.8f, knockDir, 0.38f);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.16f;
                shakeIntensity_ = 0.22f;
                callouts_.push_back({ev.label, {255, 118, 206, 255}, side, 0.85f, 0.85f});
                break;

            case DuelEventType::CounterHit:
                spawnSparks(ev.pos, {255, 86, 62, 255}, 20, 6.8f, knockDir, 0.48f);
                SpawnGroundDust(vicGround, 7, 2.2f, 0.12f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.22f;
                shakeIntensity_ = 0.28f;
                callouts_.push_back({"COUNTER HIT!", {255, 96, 64, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::LauncherHit:
                spawnSparks(ev.pos, {76, 224, 255, 255}, 20, 7.0f, {knockDir.x * 0.4f, 1.0f, knockDir.z * 0.4f}, 0.46f);
                SpawnGroundDust(vicGround, 10, 2.8f, 0.14f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, true, {knockDir.x, 1.1f, knockDir.z});
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.20f;
                shakeIntensity_ = 0.26f;
                callouts_.push_back({"LAUNCHER!", {96, 230, 255, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::JuggleHit:
                spawnSparks(ev.pos, {255, 214, 88, 255}, 15, 6.0f, {knockDir.x, 0.6f, knockDir.z}, 0.36f);
                animControllers_[victimIdx].OnHitReceived(false, true, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.12f;
                shakeIntensity_ = 0.16f;
                callouts_.push_back({"AIR JUGGLE!", Palette::UI_GOLD, side, 0.80f, 0.80f});
                break;

            case DuelEventType::LowHit:
                spawnSparks(ev.pos, Palette::UI_AMBER, 13, 4.8f, knockDir, 0.30f);
                SpawnGroundDust(vicGround, 7, 2.1f, 0.11f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(false, false, knockDir);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.12f;
                shakeIntensity_ = 0.16f;
                callouts_.push_back({"LOW!", Palette::UI_AMBER, side, 0.75f, 0.75f});
                break;

            case DuelEventType::ThrowLanded:
                spawnSparks(ev.pos, Palette::RARA_PRIMARY, 22, 6.4f, {knockDir.x, -0.5f, knockDir.z}, 0.42f);
                SpawnGroundDust(vicGround, 14, 3.4f, 0.16f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, knockDir);
                animControllers_[victimIdx].OnGroundSlam();
                AudioManager::PlaySfx(SfxType::FightThrow);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 0.30f;
                callouts_.push_back({ev.label, Palette::UI_GOLD, side, 1.05f, 1.05f});
                break;

            case DuelEventType::RageArtUsed:
                spawnSparks(ev.pos, Palette::UI_RED, 24, 8.0f, knockDir, 0.56f);
                spawnSparks(ev.pos, Palette::UI_GOLD, 18, 6.8f, knockDir, 0.46f);
                SpawnGroundDust({actorF.pos.x, 0.06f, actorF.pos.z}, 14, 3.6f, 0.18f, stageDustCol);
                AudioManager::PlaySfx(SfxType::FightBell);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.34f;
                shakeIntensity_ = 0.38f;
                callouts_.push_back({ev.label, Palette::UI_RED, 0, 1.35f, 1.35f});
                break;

            case DuelEventType::HitBlocked:
                spawnSparks(ev.pos, {112, 212, 255, 255}, 10, 4.0f, Scale3(knockDir, -1.0f), 0.24f);
                animControllers_[actorIdx].OnGuardHit(false, Scale3(knockDir, -1.0f));
                AudioManager::PlaySfx(SfxType::FightBlock);
                break;

            case DuelEventType::WallSplat:
                spawnSparks(ev.pos, {255, 130, 48, 255}, 24, 7.0f, Scale3(knockDir, -0.6f), 0.48f);
                SpawnGroundDust(vicGround, 12, 3.0f, 0.15f, stageDustCol);
                animControllers_[victimIdx].OnHitReceived(true, false, Scale3(knockDir, -1.0f));
                AudioManager::PlaySfx(SfxType::FightWallSplat);
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 0.34f;
                callouts_.push_back({"WALL SPLAT!", {255, 168, 56, 255}, side, 1.15f, 1.15f});
                break;

            case DuelEventType::SidestepEvade:
                spawnSparks(ev.pos, Palette::UI_GREEN, 8, 3.6f, {0.0f, 0.4f, 0.0f}, 0.22f);
                SpawnGroundDust({actorF.pos.x, 0.05f, actorF.pos.z}, 5, 1.6f, 0.09f, stageDustCol);
                AudioManager::PlaySfx(SfxType::FightSidestep);
                callouts_.push_back({"3D SIDESTEP!", Palette::UI_GREEN, side, 0.75f, 0.75f});
                break;

            case DuelEventType::RoundEnded:
                spawnSparks(ev.pos, Palette::UI_GOLD, 28, 7.5f, {0.0f, 0.8f, 0.0f}, 0.52f);
                SpawnGroundDust(vicGround, 14, 3.2f, 0.17f, stageDustCol);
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
        ArenaTheme arena = sim_.GetArena();
        if (arena == ArenaTheme::AtapKastil) {
            DrawRectangleGradientV(0, 0, w, h, {24, 28, 66, 255}, {92, 64, 128, 255});
            DrawCircle(static_cast<int>(w * 0.78f), static_cast<int>(h * 0.24f), static_cast<float>(h) * 0.085f,
                       ColorAlpha({255, 246, 206, 255}, 0.25f));
            DrawCircle(static_cast<int>(w * 0.78f), static_cast<int>(h * 0.24f), static_cast<float>(h) * 0.055f,
                       {255, 248, 214, 255});
        } else if (arena == ArenaTheme::PantaiSunset) {
            DrawRectangleGradientV(0, 0, w, h, {128, 52, 118, 255}, {255, 152, 66, 255});
            DrawCircle(w / 2, static_cast<int>(h * 0.36f), static_cast<float>(h) * 0.145f,
                       ColorAlpha({255, 214, 88, 255}, 0.35f));
            DrawCircle(w / 2, static_cast<int>(h * 0.36f), static_cast<float>(h) * 0.095f,
                       {255, 224, 104, 255});
        } else {
            DrawRectangleGradientV(0, 0, w, h, {86, 178, 252, 255}, {255, 220, 168, 255});
        }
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
    // 6 Neutral Studio Audit Views:
    // Row 0: Front (0 deg), Three-Quarter (38 deg), Side Profile (90 deg)
    // Row 1: Back (180 deg), Facial & Hair Close-Up, Torso/Hands/Materials Close-Up
    const ViewSpec views[6] = {
        {3.75f, 1.08f, 0.96f, 34.0f, PI * 0.5f,          false}, // 0: Front
        {3.75f, 1.08f, 0.96f, 34.0f, PI * 0.5f - 0.66f,  false}, // 1: Three-Quarter
        {3.75f, 1.08f, 0.96f, 34.0f, 0.0f,               false}, // 2: Side Profile
        {3.75f, 1.08f, 0.96f, 34.0f, -PI * 0.5f,         false}, // 3: Back View
        {1.05f, 1.62f, 1.58f, 28.0f, PI * 0.5f - 0.24f,  false}, // 4: Facial & Hair Close-Up
        {1.85f, 1.24f, 1.10f, 30.0f, PI * 0.5f - 0.42f,  true}   // 5: Torso/Hands/Materials Close-Up
    };

    int cellW = w / 3;
    int cellH = (h - 56) / 2; // Leave crisp 56px bottom telemetry bar
    StageLightingRig studioRig = DuelPBRRenderer::GetNeutralStudioRig();

    for (int idx = 0; idx < 6; ++idx) {
        int col = idx % 3;
        int row = idx / 3;
        int vx = col * cellW;
        int vyTop = row * cellH;
        // OpenGL viewport Y is bottom-up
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
        // Clean neutral matte studio floor disc + subtle grid lines
        pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.90f, 0.05f));
        DrawLitCylinder({0.0f, -0.06f, 0.0f}, 1.35f, 0.06f, {92, 96, 104, 255});
        DrawGrid(10, 0.5f);

        FighterState f{};
        f.fighter = inspectFighter_;
        f.pos = {0.0f, 0.0f, 0.0f};
        f.facingYaw = views[idx].fighterYaw;
        f.animTime = 0.45f; // Stable neutral breathing phase for clean inspection
        f.state = FighterActionState::Idle;
        DrawHumanFighter3D(f, false, views[idx].showChainsaws && (inspectFighter_ == FighterId::Alina));
        EndMode3D();

        EndScissorMode();
    }

    // Restore full window viewport for 2D overlay labels!
    rlDrawRenderBatchActive();
    rlViewport(0, 0, w, h);

    // Log exact telemetry once to stdout for Phase 2.5 audit report
    if (!inspectLogged_) {
        inspectLogged_ = true;
        if (const HDFighterRig* rig = hdModels_.GetModel(inspectFighter_)) {
            HDModelStats st = rig->GetStats();
            std::printf("[AUDIT_TELEMETRY] Fighter=%s Verts=%d Tris=%d SubMeshes=%d SkinMs=%.3f PBRUniforms=%d/%d\n",
                        DuelSimulation::GetProfile(inspectFighter_).name,
                        st.vertexCount, st.triangleCount, st.subMeshCount, st.lastSkinMs,
                        pbr_.CountBoundUniforms(), DuelPBRRenderer::TOTAL_CUSTOM_UNIFORMS);
            std::fflush(stdout);
        }
    }
}

void DuelScene::Draw3DSelectStage() const {
    Camera3D cam{};
    cam.position = {0.0f, 2.20f, 8.55f};
    cam.target = {0.0f, 1.32f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 35.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    pbr_.BeginStage(cam, DuelPBRRenderer::GetSelectStageRig());
    pbr_.SetImpactLight({0.0f, 2.6f, -1.8f}, {255, 198, 120, 255}, 2.4f);

    BeginMode3D(cam);

    // 1. Tiered Obsidian-Slate Tournament Hall Floor + Brushed Gold Center Inlay Ring!
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.72f, 0.08f));
    DrawLitCylinder({0.0f, 0.24f, 0.0f}, 14.0f, 0.22f, {20, 25, 42, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.32f, 0.85f));
    DrawLitCylinder({0.0f, 0.46f, -0.4f}, 5.2f, 0.025f, {168, 134, 62, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.76f, 0.08f));
    DrawLitCylinder({0.0f, 0.485f, -0.4f}, 4.88f, 0.020f, {26, 33, 54, 255});

    // 2. Background Architectural Tournament Hall Columns, Crossbeams & Warm Glowing Lanterns!
    const float colX[4] = {-6.2f, -3.5f, 3.5f, 6.2f};
    const float colZ[4] = {-3.6f, -4.8f, -4.8f, -3.6f};
    for (int i = 0; i < 4; ++i) {
        // Stone plinth base
        pbr_.SetMaterial(DuelPBRRenderer::PresetFabric(0.86f, 0.06f));
        DrawLitCylinder({colX[i], 0.45f, colZ[i]}, 0.56f, 0.55f, {48, 56, 78, 255});
        // Tall dark-lacquer architectural dojo pillar
        pbr_.SetMaterial(DuelPBRRenderer::PresetLeather(0.38f));
        DrawLitCylinder({colX[i], 0.98f, colZ[i]}, 0.36f, 5.4f, {42, 34, 48, 255});
        // Brushed gold collar band
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.24f, 0.92f));
        DrawLitCylinder({colX[i], 1.15f, colZ[i]}, 0.40f, 0.14f, {218, 174, 76, 255});
        DrawLitCylinder({colX[i], 4.05f, colZ[i]}, 0.40f, 0.14f, {218, 174, 76, 255});
        // Warm glowing paper tournament lantern suspended in front of each column!
        Vector3 lPos{colX[i] * 0.88f, 3.25f + std::sin(visualTime_ * 1.8f + i) * 0.04f, colZ[i] + 0.65f};
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.25f, 0.88f));
        DrawLitCylinder({lPos.x, lPos.y + 0.30f, lPos.z}, 0.14f, 0.08f, {36, 38, 48, 255});
        DrawLitCylinder({lPos.x, lPos.y - 0.34f, lPos.z}, 0.14f, 0.08f, {36, 38, 48, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.9f));
        DrawLitSphere(lPos, 0.24f, {255, 188, 92, 255});
    }
    // Grand Tournament Torii/Archway lintel spanning behind the fighters!
    pbr_.SetMaterial(DuelPBRRenderer::PresetLeather(0.42f));
    DrawLitBox({0.0f, 4.45f, -4.8f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f},
               8.4f, 0.36f, 0.38f, {136, 32, 42, 255});
    pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.26f, 0.90f));
    DrawLitBox({0.0f, 4.72f, -4.8f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {0.0f, 1.0f, 0.0f},
               9.0f, 0.48f, 0.16f, {36, 42, 62, 255});

    // 3. Sculpted Multi-Tier Metallic Character Presentation Pedestals + Glowing Energy Trim!
    auto drawPedestal = [&](Vector3 c, Color accent, bool locked) {
        Color rimGlow = locked ? Palette::UI_GOLD : accent;
        pbr_.SetMaterial(DuelPBRRenderer::PresetMetal(0.26f, 0.88f));
        DrawLitCylinder({c.x, c.y - 0.24f, c.z}, 1.44f, 0.16f, {42, 52, 78, 255});
        pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(locked ? 2.1f : 1.5f));
        DrawLitCylinder({c.x, c.y - 0.08f, c.z}, 1.28f, 0.055f, rimGlow);
        pbr_.SetMaterial(DuelPBRRenderer::PresetLeather(0.38f));
        DrawLitCylinder({c.x, c.y - 0.02f, c.z}, 1.20f, 0.08f, {36, 44, 68, 255});
        // Grounded soft contact shadow under fighter
        DrawCylinder({c.x, c.y + 0.065f, c.z}, 0.56f, 0.56f, 0.006f, 20, ColorAlpha(BLACK, 0.42f));
    };
    drawPedestal({-2.35f, 0.68f, 0.45f}, Palette::TUPI_PRIMARY, selectReady_[0]);
    drawPedestal({+2.35f, 0.68f, 0.45f}, Palette::RARA_PRIMARY, selectReady_[1]);

    // 4. Subtle Floating Golden Tournament Dust Motes / Embers
    pbr_.SetMaterial(DuelPBRRenderer::PresetEmissive(1.8f));
    for (int m = 0; m < 14; ++m) {
        float fm = static_cast<float>(m);
        float mx = std::sin(fm * 2.3f + visualTime_ * 0.35f) * 4.8f;
        float my = 0.9f + std::fmod(fm * 0.47f + visualTime_ * 0.28f, 3.2f);
        float mz = -1.6f + std::cos(fm * 1.7f) * 2.2f;
        DrawSphere({mx, my, mz}, 0.024f, ColorAlpha({255, 212, 128, 255}, 0.68f));
    }

    bool mirror = (selectIndex_[0] == selectIndex_[1]);
    DrawFighterPreview3D(static_cast<FighterId>(selectIndex_[0]), {-2.35f, 0.74f, 0.45f},
                         0.82f + std::sin(visualTime_ * 0.85f) * 0.28f, visualTime_, false, selectReady_[0]);
    DrawFighterPreview3D(static_cast<FighterId>(selectIndex_[1]), {+2.35f, 0.74f, 0.45f},
                         PI - 0.82f - std::sin(visualTime_ * 0.85f) * 0.28f, visualTime_ + 0.7f, mirror, selectReady_[1]);

    EndMode3D();
}

void DuelScene::Draw3DFightStage() const {
    Camera3D cam{};
    cam.position = camPos_;
    cam.target = camTarget_;
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 40.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    if (shakeTimer_ > 0.0f) {
        float s = shakeIntensity_ * (shakeTimer_ / 0.28f);
        cam.position.x += std::sin(visualTime_ * 78.0f) * s;
        cam.position.y += std::cos(visualTime_ * 92.0f) * s;
    }

    pbr_.BeginStage(cam, DuelPBRRenderer::GetArenaRig(sim_.GetArena()));

    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);

    // Dynamic real-time PBR combat impact point light (illuminates fighters & arena during special attacks!)
    Vector3 midPos{(f0.pos.x + f1.pos.x) * 0.5f, 1.35f, (f0.pos.z + f1.pos.z) * 0.5f};
    Color impactCol{108, 224, 255, 255};
    float impactInt = 0.0f;
    for (const auto* f : {&f0, &f1}) {
        if (f->state == FighterActionState::Attacking) {
            if (f->currentMove.anim == MoveAnimStyle::ElectricUppercut) {
                impactCol = {88, 214, 255, 255};
                impactInt = 4.2f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.7f, 1.55f, f->pos.z + std::sin(f->facingYaw) * 0.7f};
            } else if (f->currentMove.anim == MoveAnimStyle::ChainsawRush || f->currentMove.id == MoveId::RageArt) {
                impactCol = {255, 92, 198, 255};
                impactInt = 4.6f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.75f, 1.25f, f->pos.z + std::sin(f->facingYaw) * 0.75f};
            } else if (f->currentMove.anim == MoveAnimStyle::MysticClaw) {
                impactCol = {192, 68, 255, 255};
                impactInt = 4.0f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.65f, 1.25f, f->pos.z + std::sin(f->facingYaw) * 0.65f};
            } else if (f->currentMove.anim == MoveAnimStyle::KatanaSlash || f->currentMove.anim == MoveAnimStyle::BladeSpin) {
                impactCol = {72, 255, 192, 255};
                impactInt = 3.8f;
                midPos = {f->pos.x + std::cos(f->facingYaw) * 0.75f, 1.30f, f->pos.z + std::sin(f->facingYaw) * 0.75f};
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

    bool mirror = (f0.fighter == f1.fighter);

    DrawHumanFighter3D(f0, false, false, &animControllers_[0].GetCurrentPose());
    DrawHumanFighter3D(f1, mirror, false, &animControllers_[1].GetCurrentPose());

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
            unsigned char aTip  = static_cast<unsigned char>(std::clamp(alpha * 205.0f, 0.0f, 255.0f));
            unsigned char aBase = static_cast<unsigned char>(std::clamp(alpha * 78.0f, 0.0f, 255.0f));
            unsigned char coreR = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.r) + 60));
            unsigned char coreG = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.g) + 60));
            unsigned char coreB = static_cast<unsigned char>(std::min(255, static_cast<int>(q.color.b) + 60));

            // Triangle 1: baseA -> tipA -> tipB
            rlColor4ub(q.color.r, q.color.g, q.color.b, aBase);
            rlVertex3f(q.baseA.x, q.baseA.y, q.baseA.z);
            rlColor4ub(coreR, coreG, coreB, aTip);
            rlVertex3f(q.tipA.x, q.tipA.y, q.tipA.z);
            rlColor4ub(coreR, coreG, coreB, aTip);
            rlVertex3f(q.tipB.x, q.tipB.y, q.tipB.z);

            // Triangle 2: baseA -> tipB -> baseB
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

    // 3. Directional Elongated Tekken Impact Spark Streaks + Bright Core Flash!
    for (const auto& sp : sparks3d_) {
        float alpha = std::clamp(sp.life / std::max(0.01f, sp.maxLife), 0.0f, 1.0f);
        Vector3 dir = Norm3(sp.vel, {0.0f, 1.0f, 0.0f});
        float len = sp.streakLen * (0.45f + 0.55f * alpha);
        Vector3 tail = Sub3(sp.pos, Scale3(dir, len));
        DrawCylinderEx(sp.pos, tail, sp.radius * 0.42f * alpha, 0.004f, 6, ColorAlpha(sp.color, alpha * 0.92f));
        DrawSphere(sp.pos, sp.radius * 0.65f * alpha, ColorAlpha(WHITE, alpha * 0.95f));
    }
}

void DuelScene::Draw3DArenaEnvironment() const {
    ArenaTheme arena = sim_.GetArena();

    Color outerGround = {96, 184, 72, 255};
    Color rimCol      = Palette::WOOD_DARK;
    Color floorOuter  = {226, 192, 140, 255};
    Color floorInner  = {242, 214, 166, 255};
    Color centerRing  = {218, 168, 96, 255};
    Color centerCore  = {246, 224, 180, 255};
    Color pillarCol   = Palette::WOOD_MID;
    Color orbCol      = Palette::UI_GOLD;
    Color railCol     = Palette::WOOD_LIGHT;

    if (arena == ArenaTheme::AtapKastil) {
        outerGround = {44, 52, 78, 255};
        rimCol      = {74, 82, 102, 255};
        floorOuter  = {122, 134, 158, 255};
        floorInner  = {148, 160, 184, 255};
        centerRing  = {84, 118, 196, 255};
        centerCore  = {174, 188, 212, 255};
        pillarCol   = {96, 106, 128, 255};
        orbCol      = {92, 218, 255, 255};
        railCol     = {134, 144, 166, 255};
    } else if (arena == ArenaTheme::PantaiSunset) {
        outerGround = {46, 162, 206, 255};
        rimCol      = {146, 86, 42, 255};
        floorOuter  = {222, 164, 96, 255};
        floorInner  = {248, 208, 138, 255};
        centerRing  = {242, 114, 68, 255};
        centerCore  = {255, 224, 154, 255};
        pillarCol   = {168, 114, 56, 255};
        orbCol      = {255, 138, 44, 255};
        railCol     = {208, 156, 86, 255};
    }

    DrawLitCylinder({0.0f, -0.35f, 0.0f}, 24.0f, 0.30f, outerGround);
    if (arena == ArenaTheme::PantaiSunset) {
        DrawCylinder({0.0f, -0.22f, 0.0f}, 8.8f, 9.2f, 0.14f, 36, {244, 210, 146, 255});
    }

    DrawLitCylinder({0.0f, -0.18f, 0.0f}, ARENA_RADIUS + 0.38f, 0.20f, rimCol);
    DrawCylinder({0.0f, -0.02f, 0.0f}, ARENA_RADIUS, ARENA_RADIUS, 0.04f, 36, floorOuter);
    DrawCylinder({0.0f, 0.022f, 0.0f}, ARENA_RADIUS - 0.35f, ARENA_RADIUS - 0.35f, 0.01f, 36, floorInner);
    DrawCylinder({0.0f, 0.032f, 0.0f}, 1.35f, 1.35f, 0.01f, 28, centerRing);
    DrawCylinder({0.0f, 0.038f, 0.0f}, 0.92f, 0.92f, 0.01f, 28, centerCore);

    Vector3 camDir{camPos_.x - camTarget_.x, 0.0f, camPos_.z - camTarget_.z};
    float camLen = std::sqrt(camDir.x * camDir.x + camDir.z * camDir.z);
    if (camLen > 0.001f) {
        camDir.x /= camLen;
        camDir.z /= camLen;
    }

    constexpr int sides = 8;
    for (int i = 0; i < sides; ++i) {
        float a0 = (static_cast<float>(i) / sides) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / sides) * 2.0f * PI;
        Vector3 p0{std::cos(a0) * ARENA_RADIUS, 0.0f, std::sin(a0) * ARENA_RADIUS};
        Vector3 p1{std::cos(a1) * ARENA_RADIUS, 0.0f, std::sin(a1) * ARENA_RADIUS};
        Vector3 midWall{(p0.x + p1.x) * 0.5f, 0.0f, (p0.z + p1.z) * 0.5f};

        float p0Dot = (p0.x * camDir.x + p0.z * camDir.z) / ARENA_RADIUS;
        float segDot = (midWall.x * camDir.x + midWall.z * camDir.z) / ARENA_RADIUS;

        if (p0Dot < 0.52f) {
            DrawLitCylinder({p0.x, 0.0f, p0.z}, arena == ArenaTheme::AtapKastil ? 0.30f : 0.22f,
                            arena == ArenaTheme::AtapKastil ? 2.05f : 1.85f, pillarCol);
            float flicker = (arena == ArenaTheme::PantaiSunset) ? (0.26f + 0.04f * std::sin(visualTime_ * 14.0f + i)) : 0.26f;
            DrawLitSphere({p0.x, arena == ArenaTheme::AtapKastil ? 2.18f : 1.92f, p0.z}, flicker, orbCol);
        } else {
            DrawLitCylinder({p0.x, 0.0f, p0.z}, 0.20f, 0.26f, pillarCol);
        }

        if (segDot < 0.42f) {
            DrawLitLimb({p0.x, 0.45f, p0.z}, {p1.x, 0.45f, p1.z}, 0.08f, railCol);
            DrawLitLimb({p0.x, 1.05f, p0.z}, {p1.x, 1.05f, p1.z}, 0.08f, railCol);
            Color bannerRail = (arena == ArenaTheme::AtapKastil)
                ? ((i % 2 == 0) ? Palette::UI_GOLD : Color{216, 52, 74, 255})
                : ((i % 2 == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY);
            DrawLitLimb({p0.x, 1.48f, p0.z}, {p1.x, 1.48f, p1.z}, 0.06f, bannerRail);
        }
    }

    for (int i = 0; i < 10; ++i) {
        float ang = (static_cast<float>(i) / 10.0f) * 2.0f * PI + 0.25f;
        float dist = 9.4f + (i % 2) * 1.6f;
        Vector3 base{std::cos(ang) * dist, -0.05f, std::sin(ang) * dist};
        float treeDot = (base.x * camDir.x + base.z * camDir.z) / dist;
        if (treeDot > 0.55f) continue;

        if (arena == ArenaTheme::AtapKastil) {
            DrawLitCylinder(base, 0.85f, 3.6f + (i % 3) * 0.7f, {78, 86, 112, 255});
            DrawLitSphere({base.x, 3.7f + (i % 3) * 0.7f, base.z}, 0.98f,
                          (i % 2 == 0) ? Color{64, 124, 212, 255} : Color{186, 54, 88, 255});
        } else if (arena == ArenaTheme::PantaiSunset) {
            Vector3 top{base.x * 0.94f, 3.2f, base.z * 0.94f};
            DrawLitLimb(base, top, 0.24f, {168, 112, 62, 255});
            for (int fr = 0; fr < 4; ++fr) {
                float fa = fr * PI * 0.5f + ang;
                DrawLitSphere({top.x + std::cos(fa) * 0.95f, top.y - 0.12f, top.z + std::sin(fa) * 0.95f},
                              0.68f, {58, 168, 72, 255});
            }
            DrawLitSphere({top.x, top.y + 0.25f, top.z}, 0.52f, {82, 188, 78, 255});
        } else {
            DrawLitCylinder(base, 0.40f, 2.3f, Palette::WOOD_MID);
            DrawLitSphere({base.x, 2.75f, base.z}, 1.45f, {74, 166, 68, 255});
            DrawLitSphere({base.x + 0.65f, 2.35f, base.z + 0.4f}, 1.05f, {88, 184, 76, 255});
            DrawLitSphere({base.x - 0.65f, 2.40f, base.z - 0.35f}, 1.00f, {64, 152, 64, 255});
        }
    }
}

void DuelScene::DrawFighterPreview3D(FighterId fighter, Vector3 pos, float yaw, float time, bool altPalette, bool locked) const {
    FighterState preview{};
    preview.fighter = fighter;
    preview.pos = pos;
    preview.facingYaw = yaw;
    preview.animTime = time;
    preview.state = locked ? FighterActionState::Victory : FighterActionState::Idle;
    // Preview Alina's signature glowing chainsaws subtly when locked or periodically!
    bool showSaws = (fighter == FighterId::Alina) && (locked || std::fmod(time, 5.5f) > 3.2f);
    DrawHumanFighter3D(preview, altPalette, showSaws);
}

// ============================================================================
// REALISTIC 3D HUMAN FIGHTER RENDERER (POWERED BY PHASE 3 MODULAR ANIMATION)
// ============================================================================
void DuelScene::DrawHumanFighter3D(const FighterState& f, bool altPalette, bool showPreviewChainsaws,
                                   const FighterPoseParams* poseOverride) const {
    const auto& prof = DuelSimulation::GetProfile(f.fighter);
    Color skinCol   = prof.skinColor;
    Color hairCol   = prof.hairColor;
    Color outfit1   = AltColor(prof.outfitPrimary, altPalette);
    Color outfit2   = AltColor(prof.outfitSecondary, altPalette);
    Color accent    = AltColor(prof.accentColor, altPalette);
    Color darkCol   = {32, 30, 38, 255};
    Color shoeCol   = (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Kael) ? skinCol : darkCol;
    if (f.fighter == FighterId::Alina) shoeCol = outfit2;
    if (f.fighter == FighterId::Leon) shoeCol = {216, 48, 56, 255};

    if (f.hitFlashTimer > 0.04f) {
        outfit1 = WHITE;
        outfit2 = WHITE;
        skinCol = {255, 246, 240, 255};
    }

    // Pulsing 3D Crimson-Gold Rage Aura when HP <= 30%!
    if (f.IsInRage()) {
        float pulse = 0.88f + 0.18f * std::sin(visualTime_ * 14.0f);
        DrawCylinder({f.pos.x, 0.05f, f.pos.z}, 0.88f * pulse, 0.88f * pulse, 0.03f, 24,
                     ColorAlpha(Palette::UI_RED, 0.55f));
        DrawCylinder({f.pos.x, 0.07f, f.pos.z}, 0.68f * pulse, 0.68f * pulse, 0.04f, 24,
                     ColorAlpha(Palette::UI_GOLD, 0.65f));
    }

    // Ground contact shadow (HD models cast full directional planar shadows + soft foot AO!)
    if (!HDModelRegistry::HasHDModel(f.fighter)) {
        float shadowScale = std::clamp(1.0f - f.pos.y * 0.16f, 0.42f, 1.0f);
        DrawCylinder({f.pos.x, 0.042f, f.pos.z}, 0.54f * shadowScale, 0.54f * shadowScale, 0.008f, 20,
                     ColorAlpha(BLACK, 0.36f * shadowScale));
    }

    // Resolve Phase 3 modular pose (blended crossfade pose during fight, or direct clip eval for Select/Inspect!)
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
    const float heightScale = pose.heightScale;
    const float shoulderHalf = pose.shoulderHalf;
    const float hipHalf = pose.hipHalf;
    const float waistR = pose.waistR;
    const float chestR = pose.chestR;
    const float limbScale = pose.limbScale;
    const bool isFemale = pose.isFemale;

    const float extraYaw = pose.extraYaw;
    const float bodyPitch = pose.bodyPitch;
    const float bodyRoll = pose.bodyRoll;
    const float torsoTwist = pose.torsoTwist;
    const float hipY = pose.hipY;
    const float hipShiftF = pose.hipShiftF;
    const float hipShiftR = pose.hipShiftR;

    const Vector3 lHandOff = pose.lHandOff;
    const Vector3 rHandOff = pose.rHandOff;
    const Vector3 lFootOff = pose.lFootOff;
    const Vector3 rFootOff = pose.rFootOff;

    const bool chainsawsActive = pose.chainsawsActive || showPreviewChainsaws;
    const bool wingsFlared = pose.wingsFlared;
    const bool electricFist = pose.electricFist;
    const bool fireFist = pose.fireFist;

    // Build rotated local 3D frame (right-handed: Cross(up, rgt) = +fwd, Cross(fwd, up) = +rgt!)
    float yaw = f.facingYaw + extraYaw;
    Vector3 fwdFlat{std::cos(yaw), 0.0f, std::sin(yaw)};
    Vector3 rgtFlat{-fwdFlat.z, 0.0f, fwdFlat.x};
    Vector3 upWorld{0.0f, 1.0f, 0.0f};

    float cp = std::cos(bodyPitch), sp = std::sin(bodyPitch);
    Vector3 tUp = Add3(Scale3(upWorld, cp), Scale3(fwdFlat, sp));
    Vector3 tFwd = Add3(Scale3(fwdFlat, cp), Scale3(upWorld, -sp));
    float cr = std::cos(bodyRoll), sr = std::sin(bodyRoll);
    Vector3 torsoUp  = Norm3(Add3(Scale3(tUp, cr), Scale3(rgtFlat, sr)), upWorld);
    Vector3 torsoRgt = Norm3(Add3(Scale3(rgtFlat, cr), Scale3(tUp, -sr)), rgtFlat);
    Vector3 torsoFwd = Norm3(Cross3(torsoUp, torsoRgt), tFwd);

    float ct = std::cos(torsoTwist), st = std::sin(torsoTwist);
    Vector3 chestFwd = Norm3(Add3(Scale3(torsoFwd, ct), Scale3(torsoRgt, st)), torsoFwd);
    Vector3 chestRgt = Norm3(Add3(Scale3(torsoRgt, ct), Scale3(torsoFwd, -st)), torsoRgt);

    Vector3 origin = f.pos;
    Vector3 pelvis = LocalToWorld(origin, fwdFlat, rgtFlat, hipShiftF, hipShiftR, hipY);
    Vector3 waist  = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.17f * heightScale);
    Vector3 chest  = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.01f, 0.0f, 0.42f * heightScale);
    Vector3 head   = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.02f, 0.0f, 0.74f * heightScale);

    // Clamp limb effector targets to exact human anatomical reach (NEVER rubber-stretches!)
    auto clampReach = [&](Vector3 root, Vector3 target, float maxLen) {
        Vector3 d = Sub3(target, root);
        float len = Len3(d);
        if (len > maxLen && len > 0.0001f) {
            return Add3(root, Scale3(d, maxLen / len));
        }
        return target;
    };

    // =========================================================================
    // 3. SEAMLESS ANATOMICAL 2-BONE IK (LEGS + ARMS SHARED BY HD & CLASSIC RIGS)
    // =========================================================================
    float thighLen = 0.46f * heightScale;
    float shinLen  = 0.45f * heightScale;
    Vector3 lHip = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, -hipHalf, -0.04f);
    Vector3 rHip = LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f,  hipHalf, -0.04f);
    Vector3 lFoot = clampReach(lHip, LocalToWorld(origin, fwdFlat, rgtFlat, lFootOff.x, lFootOff.y, lFootOff.z), (thighLen + shinLen) * 0.97f);
    Vector3 rFoot = clampReach(rHip, LocalToWorld(origin, fwdFlat, rgtFlat, rFootOff.x, rFootOff.y, rFootOff.z), (thighLen + shinLen) * 0.97f);

    Vector3 lKnee = SolveTwoBoneIK(lHip, lFoot, Add3(fwdFlat, Scale3(rgtFlat, -0.16f)), thighLen, shinLen);
    Vector3 rKnee = SolveTwoBoneIK(rHip, rFoot, Add3(fwdFlat, Scale3(rgtFlat,  0.16f)), thighLen, shinLen);

    Vector3 lSh = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.0f, -shoulderHalf, 0.10f * heightScale);
    Vector3 rSh = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.0f,  shoulderHalf, 0.10f * heightScale);
    float uArmLen = 0.30f * heightScale;
    float fArmLen = 0.28f * heightScale;
    float maxArmReach = (uArmLen + fArmLen) * 0.96f;
    Vector3 lHand = clampReach(lSh, LocalToWorld(origin, fwdFlat, rgtFlat, lHandOff.x, lHandOff.y, lHandOff.z * heightScale), maxArmReach);
    Vector3 rHand = clampReach(rSh, LocalToWorld(origin, fwdFlat, rgtFlat, rHandOff.x, rHandOff.y, rHandOff.z * heightScale), maxArmReach);
    Vector3 lElb = SolveTwoBoneIK(lSh, lHand, Add3(Scale3(chestRgt, -0.75f), Scale3(chestFwd, -0.55f)), uArmLen, fArmLen);
    Vector3 rElb = SolveTwoBoneIK(rSh, rHand, Add3(Scale3(chestRgt,  0.75f), Scale3(chestFwd, -0.55f)), uArmLen, fArmLen);

    // Record live 3D Swept Ribbon Motion Trails during active attack phases!
    if (phase_ == DuelPhase::Fighting && poseOverride != nullptr && !demoActionFreeze_ && sim_.GetHitstopTimer() <= 0.0f) {
        int pIdx = (f.player == PlayerId::Tupi) ? 0 : 1;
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
            if (prevTrailValid_[slot] && Len3(Sub3(tip, prevTrailTips_[slot])) > 0.035f) {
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

        float rHandExt = chainsawsActive ? 0.54f : (prof.hasKatana ? 0.84f : 0.16f);
        float lHandExt = chainsawsActive ? 0.54f : 0.16f;
        recordLimbTrail(0, pose.trailRightHand, rElb, rHand, rHandExt);
        recordLimbTrail(1, pose.trailLeftHand,  lElb, lHand, lHandExt);
        recordLimbTrail(2, pose.trailRightFoot, rKnee, rFoot, 0.18f);
        recordLimbTrail(3, pose.trailLeftFoot,  lKnee, lFoot, 0.18f);
    }

    // =========================================================================
    // AAA SEAMLESS HIGH-POLY SKINNED PBR HUMANOID PATH (PHASE 2 & 3)
    // =========================================================================
    if (const HDFighterRig* hdRig = hdModels_.GetModel(f.fighter); hdRig != nullptr) {
        HumanRigPose rigPose = HDModelRegistry::BuildRigPoseFromJoints(
            pelvis, waist, chest, head,
            torsoFwd, torsoRgt, torsoUp,
            chestFwd, chestRgt,
            lSh, lElb, lHand,
            rSh, rElb, rHand,
            lHip, lKnee, lFoot,
            rHip, rKnee, rFoot,
            fwdFlat, rgtFlat,
            visualTime_, wingsFlared, chainsawsActive,
            electricFist, fireFist, (f.hitFlashTimer > 0.04f));

        // Forward Phase 3 critically-damped secondary motion springs (cloth, hair, wings)!
        rigPose.clothSway = pose.clothSway;
        rigPose.hairSway = pose.hairSway;
        rigPose.wingSpread = pose.wingSpread;
        rigPose.wingFlapBoost = pose.wingFlapBoost;

        HDFighterPalette pal{};
        pal.skin = prof.skinColor;
        pal.hair = prof.hairColor;
        pal.outfitPrimary = outfit1;
        pal.outfitSecondary = outfit2;
        pal.accent = accent;
        pal.gloveLeather = (f.fighter == FighterId::Ryuji) ? Color{186, 32, 38, 255} : outfit2;
        pal.eyeIris = (f.fighter == FighterId::Alina) ? Color{56, 198, 118, 255} : Color{86, 54, 34, 255};
        pal.lipTone = (f.fighter == FighterId::Alina) ? Color{226, 128, 140, 255} : Color{198, 136, 120, 255};

        // 1. Draw full Seamless High-Poly Skinned PBR Fighter!
        pbr_.SetShadowPass(false);
        hdRig->DrawPBR(rigPose, pal, pbr_, false);

        // 2. Real-time Directional Projected Ground Shadow on Fight Arena Floor (Zero Z-fighting!)
        if (phase_ == DuelPhase::Fighting && f.pos.y < 1.8f) {
            if (lFoot.y < 0.25f) {
                DrawCylinder({lFoot.x, 0.045f, lFoot.z}, 0.20f, 0.20f, 0.004f, 16, ColorAlpha(BLACK, 0.22f));
            }
            if (rFoot.y < 0.25f) {
                DrawCylinder({rFoot.x, 0.045f, rFoot.z}, 0.20f, 0.20f, 0.004f, 16, ColorAlpha(BLACK, 0.22f));
            }
            StageLightingRig stageRig = DuelPBRRenderer::GetArenaRig(sim_.GetArena());
            float shadowMat[16];
            DuelPBRRenderer::BuildPlanarShadowMatrix(stageRig.keyDir, 0.052f, shadowMat);
            rlDisableDepthMask();
            pbr_.SetShadowPass(true);
            rlPushMatrix();
            rlMultMatrixf(shadowMat);
            hdRig->DrawPBR(rigPose, pal, pbr_, true);
            rlPopMatrix();
            pbr_.SetShadowPass(false);
            rlEnableDepthMask();
        }

        // 3. Signature Ryuji Electric Wind Fist crackling 3D lightning arcs!
        if (electricFist) {
            DrawSphere(rHand, 0.16f, ColorAlpha({92, 224, 255, 255}, 0.50f));
            for (int arc = 0; arc < 5; ++arc) {
                float a = visualTime_ * 22.0f + arc * (2.0f * PI / 5.0f);
                Vector3 p1 = Add3(rHand, {std::cos(a) * 0.25f, std::sin(a * 1.4f) * 0.24f, std::sin(a) * 0.25f});
                Vector3 p2 = Add3(rHand, {std::cos(a + 1.0f) * 0.30f, std::cos(a * 1.2f) * 0.22f, std::sin(a + 1.0f) * 0.30f});
                DrawCylinderEx(rHand, p1, 0.015f, 0.008f, 6, {126, 238, 255, 255});
                DrawCylinderEx(p1, p2, 0.011f, 0.005f, 6, WHITE);
                DrawSphere(p2, 0.022f, WHITE);
            }
        }
        return;
    }

    Color pantsCol = outfit1;
    if (f.fighter == FighterId::Bara) pantsCol = outfit2;
    else if (f.fighter == FighterId::Kael) pantsCol = outfit2;
    else if (f.fighter == FighterId::Alina) pantsCol = skinCol;
    else if (f.fighter == FighterId::Leon) pantsCol = outfit1;
    else if (f.fighter == FighterId::Tariq) pantsCol = darkCol;          // Black tactical desert trousers
    else if (f.fighter == FighterId::Zara) pantsCol = outfit2;           // Flowing purple mystic harem pants
    else if (f.fighter == FighterId::Kenshin) pantsCol = outfit1;        // Dark samurai hakama
    else if (f.fighter == FighterId::Meilin) pantsCol = {38, 34, 44, 255}; // Dark kung-fu leggings
    else if (f.fighter == FighterId::Drago) pantsCol = outfit1;          // Iconic yellow JKD jumpsuit
    else if (f.fighter == FighterId::Sergei) pantsCol = {34, 42, 62, 255}; // Dark commando trousers
    else if (f.fighter == FighterId::Titan) pantsCol = skinCol;          // Bare muscular wrestler thighs!
    else if (f.fighter == FighterId::Claire) pantsCol = skinCol;         // Elegant legs above white boots

    Color shinCol = pantsCol;
    if (f.fighter == FighterId::Alina) shinCol = outfit2;
    else if (f.fighter == FighterId::Leon) shinCol = skinCol;
    else if (f.fighter == FighterId::Taiga) shinCol = outfit2;
    else if (f.fighter == FighterId::Titan) shinCol = {196, 42, 46, 255}; // Red-gold Lucha wrestling boots
    else if (f.fighter == FighterId::Claire) shinCol = outfit1;           // Tall ivory-white Savate boots
    else if (f.fighter == FighterId::Kenshin) shinCol = outfit2;          // Crimson samurai greaves

    float thighR = 0.080f * limbScale;
    float kneeR  = 0.064f * limbScale;
    float ankleR = 0.052f * limbScale;
    if (f.fighter == FighterId::Kael || f.fighter == FighterId::Zara) {
        thighR *= 1.12f; kneeR *= 1.18f; ankleR *= 1.14f; // Loose flowing Capoeira / Harem trousers
    }

    DrawHumanLimb(lHip, lKnee, thighR, kneeR, pantsCol);
    DrawHumanLimb(lKnee, lFoot, kneeR * 0.96f, ankleR, shinCol);
    if (f.fighter == FighterId::Alina || f.fighter == FighterId::Claire) {
        DrawLitSphere(lKnee, kneeR * 1.08f, (f.fighter == FighterId::Alina) ? outfit1 : outfit2);
    } else if (f.fighter == FighterId::Titan) {
        DrawLitSphere(lKnee, kneeR * 1.15f, outfit2); // Gold wrestler knee pads!
    }

    DrawHumanLimb(rHip, rKnee, thighR, kneeR, pantsCol);
    DrawHumanLimb(rKnee, rFoot, kneeR * 0.96f, ankleR, shinCol);
    if (f.fighter == FighterId::Alina || f.fighter == FighterId::Claire) {
        DrawLitSphere(rKnee, kneeR * 1.08f, (f.fighter == FighterId::Alina) ? outfit1 : outfit2);
    } else if (f.fighter == FighterId::Titan) {
        DrawLitSphere(rKnee, kneeR * 1.15f, outfit2);
    }

    Color actualShoeCol = shoeCol;
    if (f.fighter == FighterId::Claire) actualShoeCol = outfit1;
    else if (f.fighter == FighterId::Titan) actualShoeCol = {196, 42, 46, 255};
    else if (f.fighter == FighterId::Zara) actualShoeCol = Palette::UI_GOLD;
    DrawLitEllipsoid(LocalToWorld(lFoot, fwdFlat, rgtFlat, 0.055f, 0.0f, -0.01f),
                     fwdFlat, rgtFlat, upWorld, 0.132f, 0.064f * limbScale, 0.050f, actualShoeCol);
    DrawLitEllipsoid(LocalToWorld(rFoot, fwdFlat, rgtFlat, 0.055f, 0.0f, -0.01f),
                     fwdFlat, rgtFlat, upWorld, 0.132f, 0.064f * limbScale, 0.050f, actualShoeCol);

    // =========================================================================
    // 4. CONTINUOUS SCULPTED HUMAN TORSO, V-TAPER / HOURGLASS & COSTUMES!
    // =========================================================================
    Color hipCol = (f.fighter == FighterId::Alina || f.fighter == FighterId::Claire) ? outfit2 : pantsCol;
    if (f.fighter == FighterId::Titan) hipCol = outfit1; // Emerald wrestler trunks!
    Color torsoCol = (f.fighter == FighterId::Titan) ? skinCol : outfit1; // Titan fights bare-chested like King!
    DrawLitEllipsoid(pelvis, torsoFwd, torsoRgt, torsoUp, 0.120f * limbScale, hipHalf + 0.058f, 0.115f, hipCol);
    DrawHumanLimb(pelvis, waist, waistR + 0.018f, waistR + 0.008f,
                  (f.fighter == FighterId::Alina) ? outfit2 : ((f.fighter == FighterId::Zara) ? skinCol : torsoCol));
    DrawHumanLimb(waist, chest, waistR + 0.015f, chestR * 0.92f, torsoCol);
    DrawLitEllipsoid(chest, chestFwd, chestRgt, torsoUp, 0.138f * limbScale, chestR + 0.052f, 0.175f * heightScale, torsoCol);

    Color shoulderBridgeCol = (f.fighter == FighterId::Bara) ? outfit1 : torsoCol;
    DrawHumanLimb(lSh, rSh, 0.068f * limbScale, 0.068f * limbScale, shoulderBridgeCol);

    if (f.fighter == FighterId::Ryuji) {
        DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.108f, 0.0f, 0.065f),
                         chestFwd, chestRgt, torsoUp, 0.048f, 0.072f, 0.098f, skinCol);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.140f, waistR + 0.058f, 0.038f, outfit2);
        float beltSway = std::sin(t * 6.0f) * 0.04f;
        DrawHumanLimb(LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.135f, -0.025f, 0.0f),
                      LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.165f, -0.075f + beltSway, -0.25f),
                      0.022f, 0.018f, outfit2);
        DrawHumanLimb(LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.135f,  0.025f, 0.0f),
                      LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.160f,  0.080f - beltSway, -0.23f),
                      0.022f, 0.018f, outfit2);
    } else if (f.fighter == FighterId::Alina) {
        // ALISA-STYLE ROSE-MAGENTA BATTLE DRESS + WHITE LACE PETTICOAT + SLEEK FEATHERED WINGS!
        DrawLitEllipsoid(waist, chestFwd, chestRgt, torsoUp, 0.115f, waistR + 0.048f, 0.074f, outfit2);
        DrawSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.138f, 0.0f, 0.02f), 0.034f, accent);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.255f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.278f, 0.36f * heightScale, outfit1);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.205f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.270f, 0.54f * heightScale, outfit2);

        float wingFlap = std::sin(t * (wingsFlared ? 18.0f : 4.8f)) * (wingsFlared ? 0.12f : 0.04f);
        float wingSpread = wingsFlared ? 1.05f : 0.76f;
        Vector3 wingHub = LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.14f, 0.0f, 0.06f);
        DrawLitSphere(wingHub, 0.070f, outfit1);
        DrawSphere(LocalBasisToWorld(wingHub, chestFwd, chestRgt, torsoUp, -0.05f, 0.0f, 0.0f), 0.042f, accent);

        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            const float bladeAngles[3] = {0.42f, 0.14f, -0.18f};
            const float bladeLengths[3] = {0.72f, 0.56f, 0.40f};
            const float bladeWidths[3] = {0.11f, 0.095f, 0.080f};
            const Color bladeCols[3] = {
                ColorAlpha(accent, 0.88f),
                outfit1,
                ColorAlpha({255, 108, 194, 255}, 0.90f)
            };
            for (int b = 0; b < 3; ++b) {
                float len = bladeLengths[b] * (0.85f + wingSpread * 0.25f);
                Vector3 bTip = LocalBasisToWorld(wingHub, chestFwd, chestRgt, torsoUp,
                                                 -0.28f - len * 0.42f - wingFlap * (1.0f - b * 0.25f),
                                                 s * (0.14f + len * 0.88f * wingSpread),
                                                 bladeAngles[b] * len + wingFlap * 0.35f);
                Vector3 bMid = Scale3(Add3(wingHub, bTip), 0.5f);
                Vector3 bAxis = Norm3(Sub3(bTip, wingHub), chestRgt);
                Vector3 bNorm = Norm3(Cross3(bAxis, torsoUp), chestFwd);
                Vector3 bFlatUp = Norm3(Cross3(bNorm, bAxis), torsoUp);
                DrawLitEllipsoid(bMid, bAxis, bNorm, bFlatUp, len * 0.52f, 0.018f, bladeWidths[b], bladeCols[b]);
            }
            if (wingsFlared) {
                Vector3 jetBase = LocalBasisToWorld(wingHub, chestFwd, chestRgt, torsoUp, -0.18f, s * 0.26f, -0.06f);
                Vector3 jetEnd  = LocalBasisToWorld(wingHub, chestFwd, chestRgt, torsoUp, -0.68f, s * 0.46f, -0.20f);
                DrawCylinderEx(jetBase, jetEnd, 0.044f, 0.005f, 10, ColorAlpha(accent, 0.78f));
            }
        }
    } else if (f.fighter == FighterId::Taiga) {
        DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.112f, 0.0f, 0.06f),
                         chestFwd, chestRgt, torsoUp, 0.046f, 0.078f, 0.105f, outfit2);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.138f, waistR + 0.056f, 0.038f, darkCol);
    } else if (f.fighter == FighterId::Bara) {
        DrawLitEllipsoid(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.115f, 0.0f, 0.02f),
                         chestFwd, chestRgt, torsoUp, 0.062f, 0.082f, 0.145f, skinCol);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.168f, waistR + 0.064f, 0.045f, darkCol);
        DrawLitBox(LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.168f, 0.0f, 0.0f),
                   torsoFwd, torsoRgt, torsoUp, 0.040f, 0.092f, 0.068f, Palette::UI_GOLD);
    } else if (f.fighter == FighterId::Leon) {
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.142f, waistR + 0.058f, 0.050f, outfit2);
    } else if (f.fighter == FighterId::Kael) {
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.142f, waistR + 0.058f, 0.044f, accent);
    } else if (f.fighter == FighterId::Tariq) {
        // SHAHEEN-STYLE DESERT TUNIC + BURGUNDY DIAGONAL SHOULDER SASH + GOLD BELT!
        DrawHumanLimb(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.06f, -shoulderHalf * 0.75f, 0.10f),
                      LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.10f,  waistR * 0.85f, -0.02f),
                      0.042f, 0.042f, outfit2);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.148f, waistR + 0.060f, 0.046f, outfit2);
        DrawLitBox(LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.148f, 0.0f, 0.0f),
                   torsoFwd, torsoRgt, torsoUp, 0.032f, 0.074f, 0.052f, accent);
        // Draped desert scarf tail flowing down his left back shoulder!
        float scarfSway = std::sin(t * 5.0f) * 0.06f;
        DrawHumanLimb(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, -0.10f, -0.12f, 0.12f),
                      LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, -0.26f, -0.18f + scarfSway, -0.06f),
                      0.056f, 0.040f, outfit2);
    } else if (f.fighter == FighterId::Zara) {
        // ZAFINA-STYLE MYSTIC CRIMSON-GOLD TOP + GOLD WAIST COINS + PURPLE SASH!
        DrawLitEllipsoid(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, 0.04f),
                         torsoFwd, torsoRgt, torsoUp, 0.132f, hipHalf + 0.064f, 0.036f, Palette::UI_GOLD);
        DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.134f, 0.0f, 0.02f), 0.036f, Palette::UI_GOLD);
        DrawSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.155f, 0.0f, 0.02f), 0.020f, accent);
    } else if (f.fighter == FighterId::Kenshin) {
        // YOSHIMITSU-STYLE CYBER-SAMURAI CHEST ARMOR PLATES + CRIMSON SASH + SHOULDER PAULDRONS!
        DrawLitBox(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.10f, 0.0f, 0.02f),
                   chestFwd, chestRgt, torsoUp, 0.10f, 0.24f, 0.22f, outfit2);
        DrawSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.16f, 0.0f, 0.02f), 0.040f, accent);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.145f, waistR + 0.062f, 0.048f, outfit2);
        DrawLitBox(LocalBasisToWorld(lSh, chestFwd, chestRgt, torsoUp, 0.0f, -0.04f, 0.04f),
                   chestFwd, chestRgt, torsoUp, 0.14f, 0.13f, 0.06f, outfit2);
        DrawLitBox(LocalBasisToWorld(rSh, chestFwd, chestRgt, torsoUp, 0.0f,  0.04f, 0.04f),
                   chestFwd, chestRgt, torsoUp, 0.14f, 0.13f, 0.06f, outfit2);
    } else if (f.fighter == FighterId::Meilin) {
        // XIAOYU-STYLE CRIMSON & GOLD QIPAO KUNG-FU TUNIC + FLARED GOLD-TRIMMED SKIRT!
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.118f, waistR + 0.048f, 0.038f, outfit2);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.22f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.255f, 0.36f * heightScale, outfit2);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.18f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.245f, 0.48f * heightScale, outfit1);
    } else if (f.fighter == FighterId::Drago) {
        // MARSHALL LAW / BRUCE LEE ICONIC YELLOW-AND-BLACK JUMPSUIT STRIPES & BLACK WAIST SASH!
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.140f, waistR + 0.056f, 0.036f, outfit2);
        DrawHumanLimb(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f, -chestR, 0.08f),
                      LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.02f, -hipHalf, -0.04f),
                      0.026f, 0.026f, outfit2);
        DrawHumanLimb(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.02f,  chestR, 0.08f),
                      LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.02f,  hipHalf, -0.04f),
                      0.026f, 0.026f, outfit2);
    } else if (f.fighter == FighterId::Sergei) {
        // DRAGUNOV-STYLE DARK NAVY MILITARY TRENCH COAT + RED EPAULETTES + SILVER BUTTONS!
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.34f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.265f, 0.62f * heightScale, outfit1);
        DrawLitBox(LocalBasisToWorld(lSh, chestFwd, chestRgt, torsoUp, 0.0f, 0.0f, 0.06f),
                   chestFwd, chestRgt, torsoUp, 0.08f, 0.11f, 0.03f, outfit2);
        DrawLitBox(LocalBasisToWorld(rSh, chestFwd, chestRgt, torsoUp, 0.0f, 0.0f, 0.06f),
                   chestFwd, chestRgt, torsoUp, 0.08f, 0.11f, 0.03f, outfit2);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.150f, waistR + 0.062f, 0.044f, darkCol);
        for (int b = 0; b < 3; ++b) {
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.135f, -0.045f, 0.06f - b * 0.09f), 0.014f, {220, 228, 240, 255});
            DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.135f,  0.045f, 0.06f - b * 0.09f), 0.014f, {220, 228, 240, 255});
        }
    } else if (f.fighter == FighterId::Titan) {
        // KING-STYLE CHAMPIONSHIP GOLD WRESTLING BELT + EMERALD-GOLD TRUNKS!
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.174f, waistR + 0.068f, 0.056f, outfit2);
        DrawLitBox(LocalBasisToWorld(waist, torsoFwd, torsoRgt, torsoUp, 0.178f, 0.0f, 0.0f),
                   torsoFwd, torsoRgt, torsoUp, 0.045f, 0.125f, 0.085f, Palette::UI_GOLD);
    } else if (f.fighter == FighterId::Claire) {
        // LILI-STYLE ARISTOCRATIC IVORY JACKET + CRIMSON BOW + LAYERED FLARED SAVATE SKIRT!
        DrawLitSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.134f, 0.0f, 0.04f), 0.042f, outfit2);
        DrawLitEllipsoid(waist, torsoFwd, torsoRgt, torsoUp, 0.118f, waistR + 0.048f, 0.045f, outfit2);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.26f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.285f, 0.40f * heightScale, outfit2);
        DrawLitCone(LocalBasisToWorld(pelvis, torsoFwd, torsoRgt, torsoUp, 0.0f, 0.0f, -0.21f * heightScale),
                    torsoFwd, torsoRgt, torsoUp, 0.270f, 0.54f * heightScale, outfit1);
    }

    // =========================================================================
    // 5. SEAMLESS 2-BONE IK ARMS, GLOVES, CHAINSAWS, ENERGY KATANA & AZAZEL CLAW!
    // =========================================================================
    Color sleeveCol = skinCol;
    Color foreArmCol = skinCol;
    if (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Taiga || f.fighter == FighterId::Tariq ||
        f.fighter == FighterId::Meilin || f.fighter == FighterId::Drago || f.fighter == FighterId::Sergei ||
        f.fighter == FighterId::Claire || f.fighter == FighterId::Kenshin) {
        sleeveCol = outfit1;
        if (f.fighter == FighterId::Drago || f.fighter == FighterId::Sergei ||
            f.fighter == FighterId::Claire || f.fighter == FighterId::Kenshin || f.fighter == FighterId::Tariq) {
            foreArmCol = outfit1;
        }
    }
    if (f.fighter == FighterId::Alina) {
        sleeveCol = outfit1;
        foreArmCol = outfit1;
    }

    Color handCol = skinCol;
    if (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Bara || f.fighter == FighterId::Leon ||
        f.fighter == FighterId::Claire) handCol = {216, 44, 52, 255};
    else if (f.fighter == FighterId::Alina) handCol = outfit2;
    else if (f.fighter == FighterId::Tariq || f.fighter == FighterId::Sergei || f.fighter == FighterId::Kenshin) handCol = darkCol;
    else if (f.fighter == FighterId::Zara) handCol = {148, 36, 206, 255}; // Cursed violet Azazel right hand!
    else if (f.fighter == FighterId::Titan) handCol = outfit2;

    float shR  = 0.064f * limbScale;
    float elbR = 0.050f * limbScale;
    float wrR  = 0.042f * limbScale;
    DrawHumanLimb(lSh, lElb, shR, elbR, sleeveCol);
    DrawHumanLimb(lElb, lHand, elbR * 0.96f, wrR, foreArmCol);
    DrawHumanLimb(rSh, rElb, shR, elbR, sleeveCol);
    DrawHumanLimb(rElb, rHand, elbR * 0.96f, wrR, (f.fighter == FighterId::Zara) ? Color{138, 38, 198, 255} : foreArmCol);

    float fistR = prof.hasBoxingGloves ? 0.112f : (0.062f * limbScale);
    DrawLitSphere(lHand, fistR, (f.fighter == FighterId::Zara) ? skinCol : handCol);
    DrawLitSphere(rHand, fistR, handCol);
    if (prof.hasBoxingGloves) {
        DrawLitSphere(Add3(Scale3(lHand, 0.78f), Scale3(lElb, 0.22f)), 0.078f, outfit2);
        DrawLitSphere(Add3(Scale3(rHand, 0.78f), Scale3(rElb, 0.22f)), 0.078f, outfit2);
    }

    // ZARA'S (ZAFINA-STYLE) CURSED GLOWING AZAZEL MYSTIC CLAW AURA!
    if (prof.hasMysticClaw) {
        bool clawSurging = (f.state == FighterActionState::Attacking &&
                            (f.currentMove.anim == MoveAnimStyle::MysticClaw || f.currentMove.anim == MoveAnimStyle::SpiderCrawl));
        float clawScale = clawSurging ? 1.55f : 0.92f;
        Vector3 cDir = Norm3(Sub3(rHand, rElb), fwdFlat);
        Vector3 cRgt = Norm3(Cross3(cDir, upWorld), rgtFlat);
        Vector3 cUp  = Norm3(Cross3(cRgt, cDir), upWorld);
        DrawSphere(rHand, 0.115f * clawScale, ColorAlpha({186, 46, 255, 255}, clawSurging ? 0.68f : 0.40f));
        for (int cl = -1; cl <= 1; ++cl) {
            Vector3 clBase = Add3(rHand, Scale3(cRgt, cl * 0.042f * clawScale));
            Vector3 clTip  = Add3(Add3(clBase, Scale3(cDir, 0.26f * clawScale)), Scale3(cUp, (cl == 0 ? 0.04f : -0.02f)));
            DrawCylinderEx(clBase, clTip, 0.022f * clawScale, 0.004f, 8, ColorAlpha({226, 78, 255, 255}, 0.92f));
        }
    }

    // KENSHIN'S (YOSHIMITSU-STYLE) HELD GLOWING ENERGY KATANA!
    if (prof.hasKatana) {
        Vector3 kDir = Norm3(Sub3(rHand, rElb), fwdFlat);
        if (f.state != FighterActionState::Attacking) {
            // Angled dramatic ready katana pose!
            kDir = Norm3(Add3(Scale3(chestFwd, 0.72f), Add3(Scale3(torsoUp, 0.56f), Scale3(chestRgt, 0.40f))), chestFwd);
        }
        Vector3 kRgt = Norm3(Cross3(kDir, upWorld), rgtFlat);
        Vector3 kUp  = Norm3(Cross3(kRgt, kDir), upWorld);
        Vector3 hilt = Add3(rHand, Scale3(kDir, -0.14f));
        Vector3 guard = Add3(rHand, Scale3(kDir, 0.06f));
        Vector3 bladeMid = Add3(guard, Scale3(kDir, 0.46f));
        Vector3 bladeTip = Add3(guard, Scale3(kDir, 0.90f));
        DrawHumanLimb(hilt, guard, 0.024f, 0.024f, darkCol);
        DrawLitSphere(guard, 0.052f, Palette::UI_GOLD);
        DrawLitBox(bladeMid, kDir, kRgt, kUp, 0.86f, 0.016f, 0.044f, WHITE);
        DrawLitBox(bladeMid, kDir, kRgt, kUp, 0.92f, 0.028f, 0.072f, ColorAlpha(accent, 0.65f));
        DrawSphere(bladeTip, 0.036f, ColorAlpha(accent, 0.88f));
    }

    // ALINA'S DEPLOYABLE TWIN FOREARM ENERGY CHAINSAWS (ALISA DESTRUCTIVE FORM!)
    if (prof.hasWingsAndChainsaws && chainsawsActive) {
        auto drawForearmChainsaw = [&](Vector3 elb, Vector3 hand) {
            Vector3 sawDir = Norm3(Sub3(hand, elb), fwdFlat);
            Vector3 sawRgt = Norm3(Cross3(sawDir, upWorld), rgtFlat);
            Vector3 sawUp  = Norm3(Cross3(sawRgt, sawDir), upWorld);
            Vector3 sawBase = Add3(hand, Scale3(sawDir, 0.04f));
            Vector3 sawMid  = Add3(sawBase, Scale3(sawDir, 0.30f));
            Vector3 sawTip  = Add3(sawBase, Scale3(sawDir, 0.58f));
            DrawLitBox(Add3(sawBase, Scale3(sawDir, 0.06f)), sawDir, sawRgt, sawUp, 0.20f, 0.070f, 0.088f, outfit1);
            DrawLitBox(sawMid, sawDir, sawRgt, sawUp, 0.52f, 0.024f, 0.090f, {255, 72, 174, 255});
            DrawLitBox(sawMid, sawDir, sawRgt, sawUp, 0.56f, 0.012f, 0.124f, ColorAlpha(accent, 0.78f));
            float spinPhase = std::fmod(visualTime_ * 26.0f, 1.0f);
            for (int k = 0; k < 4; ++k) {
                float u = std::fmod(spinPhase + k * 0.25f, 1.0f);
                Vector3 toothTop = Add3(Add3(sawBase, Scale3(sawDir, 0.12f + u * 0.42f)), Scale3(sawUp,  0.070f));
                Vector3 toothBot = Add3(Add3(sawBase, Scale3(sawDir, 0.54f - u * 0.42f)), Scale3(sawUp, -0.070f));
                DrawSphere(toothTop, 0.020f, WHITE);
                DrawSphere(toothBot, 0.020f, WHITE);
            }
            DrawSphere(sawTip, 0.048f, ColorAlpha(accent, 0.88f));
        };
        drawForearmChainsaw(lElb, lHand);
        drawForearmChainsaw(rElb, rHand);
    }

    if (electricFist) {
        DrawSphere(rHand, 0.21f, ColorAlpha({72, 212, 255, 255}, 0.64f));
        for (int b = 0; b < 4; ++b) {
            float a = visualTime_ * 22.0f + b * 1.57f;
            Vector3 boltMid = Add3(rHand, {std::cos(a) * 0.18f, std::sin(a * 1.4f) * 0.20f, std::sin(a) * 0.18f});
            Vector3 boltTip = Add3(rHand, {std::cos(a + 0.4f) * 0.36f, std::sin(a * 1.1f) * 0.34f, std::sin(a + 0.4f) * 0.36f});
            DrawLitLimb(rHand, boltMid, 0.014f, WHITE);
            DrawLitLimb(boltMid, boltTip, 0.012f, {88, 232, 255, 255});
            DrawSphere(boltTip, 0.032f, WHITE);
        }
    } else if (fireFist) {
        DrawSphere(rHand, 0.25f, ColorAlpha({255, 118, 36, 255}, 0.68f));
        DrawSphere(rHand, 0.15f, ColorAlpha(Palette::UI_GOLD, 0.86f));
    } else if (f.state == FighterActionState::Attacking &&
               f.moveTimer >= f.currentMove.startup &&
               f.moveTimer <= f.currentMove.startup + f.currentMove.active + 0.05f) {
        bool isKickAnim = (f.currentMove.anim == MoveAnimStyle::FrontKick ||
                           f.currentMove.anim == MoveAnimStyle::HighKick ||
                           f.currentMove.anim == MoveAnimStyle::SpinHeelKick ||
                           f.currentMove.anim == MoveAnimStyle::LowSweepKick ||
                           f.currentMove.anim == MoveAnimStyle::FlyingWingKick ||
                           f.currentMove.anim == MoveAnimStyle::ThrusterSlide ||
                           f.currentMove.anim == MoveAnimStyle::GingaCartwheel ||
                           f.currentMove.anim == MoveAnimStyle::BackflipKick ||
                           f.currentMove.anim == MoveAnimStyle::DesertSlide ||
                           f.currentMove.anim == MoveAnimStyle::HopkickLaunch ||
                           f.currentMove.anim == MoveAnimStyle::DropKick ||
                           f.currentMove.anim == MoveAnimStyle::MatterhornKick);
        Vector3 auraPos = isKickAnim ? rFoot : ((f.currentMove.anim == MoveAnimStyle::LeftJab) ? lHand : rHand);
        DrawSphere(auraPos, 0.20f, ColorAlpha(accent, 0.50f));
    }

    // =========================================================================
    // 6. REALISTIC SCULPTED 3D HUMAN HEAD, EXPRESSIVE EYES & 14 HAIRSTYLES/HEADGEARS!
    // =========================================================================
    float headScale = isFemale ? 0.96f : 1.0f;
    DrawHumanLimb(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.14f * heightScale),
                  LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.01f, 0.0f, -0.08f),
                  0.054f * (isFemale ? 0.84f : 1.0f), 0.048f * (isFemale ? 0.84f : 1.0f), skinCol);

    Color headSkinCol = (f.fighter == FighterId::Titan) ? hairCol
                        : ((f.fighter == FighterId::Kenshin) ? outfit1 : skinCol);
    DrawLitEllipsoid(head, chestFwd, chestRgt, torsoUp,
                     0.130f * headScale, 0.118f * headScale, 0.150f * headScale, headSkinCol);
    DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.036f, 0.0f, -0.086f),
                     chestFwd, chestRgt, torsoUp, 0.078f * headScale, 0.068f * headScale, 0.062f * headScale,
                     (f.fighter == FighterId::Tariq) ? hairCol : headSkinCol); // Tariq groomed desert beard!
    if (f.fighter != FighterId::Kenshin) {
        DrawLitSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.01f, -0.114f * headScale, -0.01f), 0.025f, headSkinCol);
        DrawLitSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.01f,  0.114f * headScale, -0.01f), 0.025f, headSkinCol);
        DrawLitSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.128f * headScale, 0.0f, -0.018f), 0.016f,
                      (f.fighter == FighterId::Titan) ? darkCol : headSkinCol);
    }

    if (f.fighter != FighterId::Kenshin && f.fighter != FighterId::Titan) {
        Color lipCol = isFemale ? Color{226, 118, 134, 255} : Color{178, 116, 98, 255};
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.116f * headScale, 0.0f, -0.064f * headScale),
                         chestFwd, chestRgt, torsoUp, 0.012f, 0.030f * headScale, 0.009f, lipCol);
    }

    // Flush Stylized Human Eyes (or glowing Samurai Visor for Kenshin!)
    if (f.fighter == FighterId::Kenshin) {
        // Futuristic glowing emerald Yoshimitsu cyber-samurai visor!
        DrawLitBox(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.116f, 0.0f, 0.015f),
                   chestFwd, chestRgt, torsoUp, 0.030f, 0.175f, 0.044f, accent);
    } else {
        Color irisCol = {46, 86, 158, 255};
        if (f.fighter == FighterId::Alina) irisCol = {54, 206, 132, 255};
        else if (f.fighter == FighterId::Taiga) irisCol = {152, 72, 42, 255};
        else if (f.fighter == FighterId::Zara) irisCol = {182, 58, 224, 255};
        else if (f.fighter == FighterId::Titan) irisCol = {246, 198, 42, 255};
        else if (f.fighter == FighterId::Tariq || f.fighter == FighterId::Kael || f.fighter == FighterId::Meilin || f.fighter == FighterId::Drago)
            irisCol = {68, 44, 28, 255};

        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 eyePos = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.114f * headScale, s * 0.044f * headScale, 0.012f);
            DrawLitEllipsoid(eyePos, chestFwd, chestRgt, torsoUp, 0.012f * headScale, 0.022f * headScale, 0.021f * headScale, WHITE);
            DrawLitEllipsoid(LocalBasisToWorld(eyePos, chestFwd, chestRgt, torsoUp, 0.006f, 0.0f, 0.0f),
                             chestFwd, chestRgt, torsoUp, 0.009f * headScale, 0.014f * headScale, 0.015f * headScale, irisCol);
            DrawLitEllipsoid(LocalBasisToWorld(eyePos, chestFwd, chestRgt, torsoUp, 0.011f, 0.0f, 0.0f),
                             chestFwd, chestRgt, torsoUp, 0.006f * headScale, 0.008f * headScale, 0.009f * headScale, darkCol);
            Vector3 browA = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.120f * headScale, s * 0.020f, 0.042f);
            Vector3 browB = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.112f * headScale, s * 0.066f, isFemale ? 0.046f : 0.052f);
            DrawLitLimb(browA, browB, 0.007f, (f.fighter == FighterId::Titan) ? darkCol : hairCol);
        }
    }

    // Character-specific Sculpted 3D Hairstyles & Iconic Headgear!
    if (f.fighter != FighterId::Tariq && f.fighter != FighterId::Titan && f.fighter != FighterId::Kenshin) {
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.036f, 0.0f, 0.036f),
                         chestFwd, chestRgt, torsoUp, 0.128f * headScale, 0.126f * headScale, 0.132f * headScale, hairCol);
    }

    if (f.fighter == FighterId::Ryuji) {
        for (int sp = 0; sp < 5; ++sp) {
            float offR = (sp - 2) * 0.044f;
            Vector3 baseH = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.01f, offR, 0.105f);
            Vector3 tipH  = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.18f - (sp % 2) * 0.04f, offR * 1.3f, 0.25f - std::fabs(offR) * 0.35f);
            Vector3 spUp  = Norm3(Sub3(tipH, baseH), torsoUp);
            Vector3 spRgt = Norm3(Cross3(chestFwd, spUp), chestRgt);
            Vector3 spFwd = Norm3(Cross3(spUp, spRgt), chestFwd);
            DrawLitCone(baseH, spFwd, spRgt, spUp, 0.048f, Len3(Sub3(tipH, baseH)), hairCol);
        }
    } else if (f.fighter == FighterId::Alina) {
        float hSway = std::sin(t * 4.5f) * 0.028f;
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.056f, 0.0f, 0.102f),
                         chestFwd, chestRgt, torsoUp, 0.086f, 0.112f, 0.044f, hairCol);
        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 lTop = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.01f, s * 0.112f, 0.04f);
            Vector3 lBot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.02f, s * 0.126f + hSway * 0.4f, -0.18f);
            DrawHumanLimb(lTop, lBot, 0.036f, 0.022f, hairCol);
            DrawLitSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.02f, s * 0.128f, 0.095f), 0.034f, outfit2);
        }
        for (int k = -1; k <= 1; ++k) {
            Vector3 bTop = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.095f, k * 0.062f, 0.03f);
            Vector3 bBot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.145f, k * 0.078f + hSway, -0.24f);
            DrawHumanLimb(bTop, bBot, 0.048f, 0.032f, hairCol);
        }
    } else if (f.fighter == FighterId::Taiga) {
        for (int sp = 0; sp < 4; ++sp) {
            float offR = (sp - 1.5f) * 0.048f;
            Vector3 bH = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.01f, offR, 0.115f);
            Vector3 tH = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.06f, offR * 1.15f, 0.23f);
            Vector3 spUp  = Norm3(Sub3(tH, bH), torsoUp);
            Vector3 spRgt = Norm3(Cross3(chestFwd, spUp), chestRgt);
            Vector3 spFwd = Norm3(Cross3(spUp, spRgt), chestFwd);
            DrawLitCone(bH, spFwd, spRgt, spUp, 0.042f, Len3(Sub3(tH, bH)), hairCol);
        }
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.002f, 0.0f, 0.078f),
                         chestFwd, chestRgt, torsoUp, 0.132f, 0.126f, 0.024f, WHITE);
        float hbFlap = std::sin(t * 9.0f) * 0.055f;
        Vector3 knot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.13f, 0.0f, 0.072f);
        DrawHumanLimb(knot, LocalBasisToWorld(knot, chestFwd, chestRgt, torsoUp, -0.22f, -0.05f + hbFlap, -0.14f), 0.018f, 0.012f, WHITE);
        DrawHumanLimb(knot, LocalBasisToWorld(knot, chestFwd, chestRgt, torsoUp, -0.20f,  0.06f - hbFlap, -0.18f), 0.018f, 0.012f, WHITE);
    } else if (f.fighter == FighterId::Bara) {
        DrawLitBox(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.008f, 0.0f, 0.185f),
                   chestFwd, chestRgt, torsoUp, 0.148f, 0.148f, 0.205f, hairCol);
    } else if (f.fighter == FighterId::Leon || f.fighter == FighterId::Drago || f.fighter == FighterId::Sergei) {
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.008f, 0.0f, 0.115f),
                         chestFwd, chestRgt, torsoUp, 0.132f, 0.122f, 0.062f, hairCol);
    } else if (f.fighter == FighterId::Kael) {
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.002f, 0.0f, 0.076f),
                         chestFwd, chestRgt, torsoUp, 0.132f, 0.126f, 0.026f, accent);
        float locSway = std::sin(t * 5.2f) * 0.055f;
        for (int k = -2; k <= 2; ++k) {
            Vector3 lTop = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.08f, k * 0.046f, 0.04f);
            Vector3 lBot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.18f, k * 0.060f + locSway, -0.22f);
            DrawHumanLimb(lTop, lBot, 0.024f, 0.018f, hairCol);
        }
    } else if (f.fighter == FighterId::Tariq) {
        // SHAHEEN ICONIC RED-AND-WHITE KEFFIYEH HEADSCARF + BLACK AGAL RING + FLOWING DRAPE!
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.024f, 0.0f, 0.068f),
                         chestFwd, chestRgt, torsoUp, 0.142f, 0.138f, 0.118f, WHITE);
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.010f, 0.0f, 0.095f),
                         chestFwd, chestRgt, torsoUp, 0.134f, 0.132f, 0.065f, outfit2); // Red pattern crown
        // Black Agal ring sitting cleanly around the crown!
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.0f, 0.0f, 0.112f),
                         chestFwd, chestRgt, torsoUp, 0.146f, 0.142f, 0.026f, darkCol);
        // Side & back draping keffiyeh cloth panels
        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            DrawHumanLimb(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.04f, s * 0.118f, 0.05f),
                          LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.08f, s * 0.136f, -0.16f),
                          0.046f, 0.036f, WHITE);
        }
        DrawHumanLimb(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.11f, 0.0f, 0.04f),
                      LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.16f, 0.0f, -0.22f),
                      0.075f, 0.056f, outfit2);
    } else if (f.fighter == FighterId::Zara) {
        // ZAFINA-STYLE LONG FLOWING MIDNIGHT HAIR + GOLDEN FOREHEAD CIRCLET & JEWEL!
        float hSway = std::sin(t * 4.0f) * 0.04f;
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.01f, 0.0f, 0.072f),
                         chestFwd, chestRgt, torsoUp, 0.132f, 0.124f, 0.018f, Palette::UI_GOLD);
        DrawSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.134f, 0.0f, 0.068f), 0.022f, accent);
        for (int k = -1; k <= 1; ++k) {
            Vector3 bTop = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.08f, k * 0.068f, 0.02f);
            Vector3 bBot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.15f, k * 0.088f + hSway, -0.34f);
            DrawHumanLimb(bTop, bBot, 0.048f, 0.028f, hairCol);
        }
    } else if (f.fighter == FighterId::Kenshin) {
        // YOSHIMITSU-STYLE HORNED SAMURAI KABUTO HELMET + GOLDEN CREST!
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.02f, 0.0f, 0.07f),
                         chestFwd, chestRgt, torsoUp, 0.148f, 0.148f, 0.115f, outfit2);
        // Twin curved golden Samurai Kabuto horns!
        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 hBase = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.08f, s * 0.04f, 0.12f);
            Vector3 hTip  = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.12f, s * 0.24f, 0.30f);
            DrawHumanLimb(hBase, hTip, 0.024f, 0.008f, Palette::UI_GOLD);
        }
    } else if (f.fighter == FighterId::Meilin) {
        // XIAOYU-STYLE ICONIC TWIN CHINESE ODANGO HAIR BUNS WITH GOLDEN RIBBONS!
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.052f, 0.0f, 0.098f),
                         chestFwd, chestRgt, torsoUp, 0.084f, 0.108f, 0.042f, hairCol);
        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 bunPos = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.02f, s * 0.135f, 0.125f);
            DrawLitSphere(bunPos, 0.062f, hairCol);
            DrawLitSphere(LocalBasisToWorld(bunPos, chestFwd, chestRgt, torsoUp, 0.02f, -s * 0.032f, -0.02f), 0.034f, outfit2);
        }
    } else if (f.fighter == FighterId::Titan) {
        // KING-STYLE GOLDEN JAGUAR LUCHA MASK WITH SCULPTED JAGUAR EARS & SNOUT!
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.105f, 0.0f, -0.040f),
                         chestFwd, chestRgt, torsoUp, 0.072f, 0.066f, 0.056f, {248, 224, 152, 255}); // Jaguar muzzle!
        DrawLitSphere(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.165f, 0.0f, -0.024f), 0.024f, darkCol);
        for (int side = -1; side <= 1; side += 2) {
            float s = static_cast<float>(side);
            Vector3 eBase = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.0f, s * 0.085f, 0.11f);
            Vector3 eTip  = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.02f, s * 0.135f, 0.22f);
            DrawHumanLimb(eBase, eTip, 0.042f, 0.018f, hairCol);
        }
    } else if (f.fighter == FighterId::Claire) {
        // LILI-STYLE LONG FLOWING GOLDEN BLONDE HAIR + CRIMSON RIBBON!
        float hSway = std::sin(t * 4.2f) * 0.036f;
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.054f, 0.0f, 0.104f),
                         chestFwd, chestRgt, torsoUp, 0.086f, 0.114f, 0.046f, hairCol);
        DrawLitEllipsoid(LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, 0.005f, 0.0f, 0.098f),
                         chestFwd, chestRgt, torsoUp, 0.128f, 0.124f, 0.024f, outfit2); // Crimson headband!
        for (int k = -1; k <= 1; ++k) {
            Vector3 bTop = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.085f, k * 0.064f, 0.03f);
            Vector3 bBot = LocalBasisToWorld(head, chestFwd, chestRgt, torsoUp, -0.140f, k * 0.085f + hSway, -0.38f);
            DrawHumanLimb(bTop, bBot, 0.052f, 0.034f, hairCol);
        }
    }

    if (f.state == FighterActionState::BlockStun) {
        DrawSphere(LocalBasisToWorld(chest, chestFwd, chestRgt, torsoUp, 0.44f, 0.0f, 0.05f),
                   0.48f, ColorAlpha({104, 214, 255, 255}, 0.40f));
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
    Rectangle header{220.0f, 10.0f, 840.0f, 72.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("DUEL TAMAN 3D - 14 PETARUNG TEKKEN", SCREEN_WIDTH / 2, 18, 28, Palette::UI_GOLD, {62, 30, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Tupi & Rara memilih jagoan bela diri 3D mereka! A/D/W/S atau Panah: Pilih  |  Aksi 1 (F / K / A): Siap.",
                                       SCREEN_WIDTH / 2, 54, 13, {255, 240, 206, 255}, Palette::INK, 1);

    UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 248.0f}, 34.0f, 54.0f, 10, visualTime_ * 30.0f,
                                 Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawCenteredOutlinedText("VS", SCREEN_WIDTH / 2, 228, 38, WHITE, Palette::INK, 3);

    auto drawInfoCard = [&](int idx, Rectangle r) {
        const bool isTupi = (idx == 0);
        const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const auto& prof = DuelSimulation::GetProfile(static_cast<FighterId>(selectIndex_[idx]));
        bool ready = selectReady_[idx];

        UIHelper::DrawPanel(r, ColorAlpha(Palette::UI_PANEL, 0.93f), ready ? Palette::UI_GREEN : accent, 0.14f, 3.0f);

        CharacterRenderer::DrawPortrait(static_cast<PlayerId>(idx), {r.x + 30.0f, r.y + 30.0f}, 17.0f);
        std::string title = std::string(isTupi ? "TUPI > " : "RARA > ") + prof.name;
        UIHelper::DrawOutlinedText(title.c_str(), static_cast<int>(r.x + 54.0f), static_cast<int>(r.y + 11.0f),
                                   19, accent, Palette::INK, 1);

        Rectangle badgeR{r.x + r.width - 104.0f, r.y + 11.0f, 92.0f, 22.0f};
        DrawRectangleRounded(badgeR, 0.45f, 6, ColorAlpha(prof.accentColor, 0.28f));
        DrawRectangleRoundedLinesEx(badgeR, 0.45f, 6, 1.4f, prof.accentColor);
        UIHelper::DrawCenteredOutlinedText(prof.badge, static_cast<int>(badgeR.x + badgeR.width * 0.5f),
                                           static_cast<int>(badgeR.y + 4.0f), 10, WHITE, Palette::INK, 1);

        UIHelper::DrawTextSmooth(prof.style, static_cast<int>(r.x + 54.0f), static_cast<int>(r.y + 38.0f), 11, Palette::UI_TEXT);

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

        Rectangle sigBox{r.x + 12.0f, r.y + 136.0f, r.width - 24.0f, 36.0f};
        DrawRectangleRounded(sigBox, 0.35f, 6, ColorAlpha(prof.accentColor, 0.22f));
        DrawRectangleRoundedLinesEx(sigBox, 0.35f, 6, 1.6f, prof.accentColor);
        UIHelper::DrawCenteredOutlinedText(prof.signatureMove, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(sigBox.y + 11.0f), 11, WHITE, Palette::INK, 1);

        Rectangle readyBar{r.x + 12.0f, r.y + r.height - 40.0f, r.width - 24.0f, 28.0f};
        if (ready) {
            UIHelper::DrawGlossyRect(readyBar, {88, 224, 112, 255}, {46, 162, 68, 255}, WHITE, 0.5f, 1.8f);
            UIHelper::DrawCenteredOutlinedText("SIAP BERTARUNG! (Aksi 2: Batal)", static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(readyBar.y + 6.0f), 12, WHITE, Palette::INK, 1);
        } else {
            const auto& st = input.GetState(static_cast<PlayerId>(idx));
            const char* hint = st.gamepadConnected
                ? "D-Pad: Pilih 14 Petarung  |  A: SIAP"
                : (isTupi ? "WASD: Pilih Petarung  |  F: SIAP" : "Panah: Pilih Petarung  |  K: SIAP");
            UIHelper::DrawCenteredText(hint, static_cast<int>(r.x + r.width * 0.5f),
                                       static_cast<int>(readyBar.y + 6.0f), 12, Palette::UI_GOLD);
        }
    };

    drawInfoCard(0, {22.0f, 434.0f, 352.0f, 232.0f});
    drawInfoCard(1, {SCREEN_WIDTH - 374.0f, 434.0f, 352.0f, 232.0f});

    // 3-Arena Picker Strip cleanly centered above the 14-Fighter 7x2 Roster Grid!
    UIHelper::DrawCenteredText("PILIH ARENA 3D (Tab / Klik):", SCREEN_WIDTH / 2, 432, 11, Palette::UI_GOLD);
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

    // Center 14-Fighter 7x2 Tekken Roster Grid!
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
        Rectangle slot{gridX + col * (slotW + gapX), gridY + row * (slotH + gapY), slotW, slotH};
        bool p1On = (selectIndex_[0] == m);
        bool p2On = (selectIndex_[1] == m);
        bool hov = input.IsMouseHovered(slot);
        Color rim = (p1On && p2On) ? Palette::UI_GOLD : (p1On ? Palette::TUPI_PRIMARY : (p2On ? Palette::RARA_PRIMARY : (hov ? WHITE : Palette::UI_BORDER)));
        Color bg = ColorAlpha(prof.outfitSecondary, 0.36f);
        if (fid == FighterId::Alina) bg = ColorAlpha({212, 62, 138, 255}, 0.42f);
        else if (fid == FighterId::Zara) bg = ColorAlpha({142, 42, 186, 255}, 0.42f);
        else if (fid == FighterId::Tariq) bg = ColorAlpha({194, 54, 58, 255}, 0.40f);
        UIHelper::DrawPanel(slot, bg, rim, 0.18f, (p1On || p2On) ? 2.8f : 1.4f);

        // Stylized Human Fighter Mini Portrait with iconic headgear!
        Vector2 pCen{slot.x + slot.width * 0.5f, slot.y + 27.0f};
        DrawCircleV(pCen, 17.5f, Palette::INK);
        DrawCircleV(pCen, 15.0f, prof.outfitPrimary);
        if (fid == FighterId::Kenshin) {
            // Horned Samurai Visor icon
            DrawCircleV({pCen.x, pCen.y + 1.0f}, 11.0f, prof.outfitSecondary);
            DrawRectangleRounded({pCen.x - 8.5f, pCen.y - 2.0f, 17.0f, 5.0f}, 0.5f, 4, prof.accentColor);
            DrawLineEx({pCen.x - 4.0f, pCen.y - 9.0f}, {pCen.x - 11.0f, pCen.y - 16.0f}, 2.4f, Palette::UI_GOLD);
            DrawLineEx({pCen.x + 4.0f, pCen.y - 9.0f}, {pCen.x + 11.0f, pCen.y - 16.0f}, 2.4f, Palette::UI_GOLD);
        } else if (fid == FighterId::Titan) {
            // Golden Jaguar Lucha Mask icon
            DrawCircleV({pCen.x - 8.0f, pCen.y - 9.0f}, 4.0f, prof.hairColor);
            DrawCircleV({pCen.x + 8.0f, pCen.y - 9.0f}, 4.0f, prof.hairColor);
            DrawCircleV({pCen.x, pCen.y + 1.0f}, 10.5f, prof.hairColor);
            DrawCircleV({pCen.x, pCen.y + 4.5f}, 5.0f, {248, 224, 152, 255});
            DrawCircleV({pCen.x - 3.5f, pCen.y}, 1.8f, Palette::INK);
            DrawCircleV({pCen.x + 3.5f, pCen.y}, 1.8f, Palette::INK);
        } else {
            DrawCircleV({pCen.x, pCen.y + 2.0f}, 10.0f, prof.skinColor);
            if (fid == FighterId::Tariq) {
                // Red-white Keffiyeh + Black Agal ring + beard!
                DrawCircleSector({pCen.x, pCen.y - 1.0f}, 11.5f, 175.0f, 365.0f, 12, WHITE);
                DrawCircleSector({pCen.x, pCen.y - 2.0f}, 10.5f, 195.0f, 345.0f, 12, prof.outfitSecondary);
                DrawLineEx({pCen.x - 9.0f, pCen.y - 7.5f}, {pCen.x + 9.0f, pCen.y - 7.5f}, 2.6f, Palette::INK);
                DrawCircleSector({pCen.x, pCen.y + 4.5f}, 7.5f, 15.0f, 165.0f, 10, prof.hairColor);
            } else {
                DrawCircleSector({pCen.x, pCen.y - 1.0f}, 11.0f, 185.0f, 355.0f, 12, prof.hairColor);
                if (fid == FighterId::Meilin) {
                    DrawCircleV({pCen.x - 9.5f, pCen.y - 8.5f}, 4.2f, prof.hairColor);
                    DrawCircleV({pCen.x + 9.5f, pCen.y - 8.5f}, 4.2f, prof.hairColor);
                } else if (fid == FighterId::Zara) {
                    DrawCircleV({pCen.x, pCen.y - 4.0f}, 2.2f, prof.accentColor);
                }
            }
            DrawCircleV({pCen.x - 3.4f, pCen.y + 1.0f}, 1.7f, Palette::INK);
            DrawCircleV({pCen.x + 3.4f, pCen.y + 1.0f}, 1.7f, Palette::INK);
        }

        UIHelper::DrawCenteredOutlinedText(prof.name, static_cast<int>(slot.x + slot.width * 0.5f),
                                           static_cast<int>(slot.y + 49.0f), 11, WHITE, Palette::INK, 1);
        UIHelper::DrawCenteredText(prof.title, static_cast<int>(slot.x + slot.width * 0.5f),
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
    UIHelper::DrawCenteredText("14 Petarung Tekken 3D (WASD+F / Panah+K / Klik)  |  Tab: Ganti Arena  |  Enter: Mulai  |  Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 25, 13, Palette::UI_TEXT);
}

void DuelScene::DrawTekkenHealthBar(Rectangle rect, float hpFrac, float trailFrac,
                                    bool drainRightToLeft, bool lowRage, Color accent) const {
    float hp = std::clamp(hpFrac, 0.0f, 1.0f);
    float tr = std::clamp(trailFrac, hp, 1.0f);

    DrawRectangleRounded({rect.x - 4.0f, rect.y - 4.0f, rect.width + 8.0f, rect.height + 8.0f}, 0.28f, 10, Palette::INK);
    DrawRectangleRounded({rect.x - 2.0f, rect.y - 2.0f, rect.width + 4.0f, rect.height + 4.0f}, 0.28f, 10,
                         lowRage ? Palette::UI_RED : Color{216, 224, 238, 255});
    DrawRectangleRounded(rect, 0.24f, 10, {28, 24, 34, 255});

    auto subRect = [&](float frac) {
        float w = (rect.width - 6.0f) * frac;
        float x = drainRightToLeft ? (rect.x + rect.width - 3.0f - w) : (rect.x + 3.0f);
        return Rectangle{x, rect.y + 3.0f, std::max(0.0f, w), rect.height - 6.0f};
    };

    if (tr > 0.004f) {
        Rectangle trR = subRect(tr);
        DrawRectangleRounded(trR, 0.22f, 8, {226, 46, 56, 255});
    }

    if (hp > 0.004f) {
        Rectangle hpR = subRect(hp);
        Color topCol = {98, 234, 92, 255};
        Color botCol = {42, 176, 62, 255};
        if (hp < 0.25f) {
            float flash = 0.5f + 0.5f * std::sin(visualTime_ * 14.0f);
            topCol = ColorLerp({255, 86, 66, 255}, Palette::UI_GOLD, flash * 0.45f);
            botCol = {196, 36, 42, 255};
        } else if (hp < 0.50f) {
            topCol = {255, 214, 62, 255};
            botCol = {232, 138, 28, 255};
        }
        DrawRectangleRounded(hpR, 0.22f, 8, botCol);
        DrawRectangleRounded({hpR.x, hpR.y, hpR.width, hpR.height * 0.52f}, 0.22f, 8, topCol);
        if (hpR.width > 12.0f) {
            DrawRectangleRounded({hpR.x + 4.0f, hpR.y + 2.0f, hpR.width - 8.0f, 5.0f}, 0.6f, 6, ColorAlpha(WHITE, 0.42f));
        }
    }

    for (int t = 1; t <= 3; ++t) {
        float tx = rect.x + rect.width * (static_cast<float>(t) * 0.25f);
        DrawLineEx({tx, rect.y + 3.0f}, {tx, rect.y + rect.height - 3.0f}, 1.5f, ColorAlpha(Palette::INK, 0.35f));
    }

    DrawLineEx({rect.x + 6.0f, rect.y + rect.height + 5.0f}, {rect.x + rect.width - 6.0f, rect.y + rect.height + 5.0f},
               3.0f, accent);
}

void DuelScene::DrawFightingHUD(const InputManager& input) const {
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    const auto& p0 = DuelSimulation::GetProfile(f0.fighter);
    const auto& p1 = DuelSimulation::GetProfile(f1.fighter);

    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 118, ColorAlpha({14, 18, 28, 255}, 0.78f), ColorAlpha(BLACK, 0.0f));

    Rectangle timerBox{SCREEN_WIDTH * 0.5f - 52.0f, 12.0f, 104.0f, 76.0f};
    UIHelper::DrawWoodBanner(timerBox, 0.30f);
    char rBuf[20], tBuf[16];
    std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
    std::snprintf(tBuf, sizeof(tBuf), "%02d", static_cast<int>(std::ceil(sim_.GetRoundTimer())));
    UIHelper::DrawCenteredOutlinedText(rBuf, SCREEN_WIDTH / 2, 18, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(tBuf, SCREEN_WIDTH / 2, 36, 36, WHITE, Palette::INK, 2);

    // P1 Tekken Health Bar (Coach Tupi -> Chosen Human Fighter!)
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {48.0f, 48.0f}, 26.0f);
    std::string p1Title = std::string("TUPI > ") + p0.name + " (" + p0.badge + ")";
    UIHelper::DrawOutlinedText(p1Title.c_str(), 88, 12, 17, Palette::TUPI_PRIMARY, Palette::INK, 2);
    DrawTekkenHealthBar({88.0f, 38.0f, 484.0f, 28.0f}, f0.hp / f0.maxHp, f0.trailHp / f0.maxHp,
                        true, f0.IsInRage(), Palette::TUPI_PRIMARY);
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Tupi);
        Vector2 c{554.0f - r * 30.0f, 80.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.0f, won ? Palette::UI_GOLD : Color{52, 60, 76, 255});
    }
    if (f0.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{88.0f, 74.0f, 216.0f, 24.0f};
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 42, 240}, {244, 152, 32, 245}, pulse * 0.45f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("RAGE ART SIAP! (F+G)", static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 5.0f), 12, WHITE, Palette::INK, 1);
    }

    // P2 Tekken Health Bar (Chosen Human Fighter < Coach Rara!)
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH - 48.0f, 48.0f}, 26.0f);
    std::string p2Title = std::string("(") + p1.badge + ") " + p1.name + " < RARA";
    int p2W = UIHelper::MeasureTextSmooth(p2Title.c_str(), 17);
    UIHelper::DrawOutlinedText(p2Title.c_str(), SCREEN_WIDTH - 88 - p2W, 12, 17, Palette::RARA_PRIMARY, Palette::INK, 2);
    DrawTekkenHealthBar({SCREEN_WIDTH - 572.0f, 38.0f, 484.0f, 28.0f}, f1.hp / f1.maxHp, f1.trailHp / f1.maxHp,
                        false, f1.IsInRage(), Palette::RARA_PRIMARY);
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Rara);
        Vector2 c{SCREEN_WIDTH - 554.0f + r * 30.0f, 80.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.0f, won ? Palette::UI_GOLD : Color{52, 60, 76, 255});
    }
    if (f1.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{SCREEN_WIDTH - 304.0f, 74.0f, 216.0f, 24.0f};
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 42, 240}, {244, 152, 32, 245}, pulse * 0.45f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("RAGE ART SIAP! (K+L)", static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 5.0f), 12, WHITE, Palette::INK, 1);
    }

    UIHelper::DrawCenteredOutlinedText(GetArenaName(sim_.GetArena()), SCREEN_WIDTH / 2, 92, 11, Palette::UI_GOLD, Palette::INK, 1);

    auto drawComboCounter = [&](const FighterState& f, int x, Color accent) {
        if (f.comboHits >= 2 && f.comboDisplayTimer > 0.01f) {
            char hitBuf[24], dmgBuf[32];
            std::snprintf(hitBuf, sizeof(hitBuf), "%d HITS!", f.comboHits);
            std::snprintf(dmgBuf, sizeof(dmgBuf), "%d DAMAGE", f.comboDamage);
            UIHelper::DrawCenteredOutlinedText(hitBuf, x, 118, 34, Palette::UI_GOLD, Palette::INK, 3);
            UIHelper::DrawCenteredOutlinedText(dmgBuf, x, 154, 16, accent, Palette::INK, 2);
        }
    };
    drawComboCounter(f0, 170, Palette::TUPI_SECONDARY);
    drawComboCounter(f1, SCREEN_WIDTH - 170, Palette::RARA_SECONDARY);

    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.90f));
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? "P1 [GP0]: Maju/Mundur(Guard) | Atas: 3D Sidestep | Bawah: Low Guard | A: Pukul | X: Tendang | A+X: Banting"
        : "P1 [KB]: A/D Jalan(Guard) | W: 3D Sidestep | S: Jongkok | F: Pukul | G: Tendang | F+G: Banting";
    std::string h2 = s2.gamepadConnected
        ? "P2 [GP1]: Maju/Mundur(Guard) | Atas: 3D Sidestep | Bawah: Low Guard | A: Pukul | X: Tendang | A+X: Banting"
        : "P2 [KB]: Panah Jalan | Atas: 3D Sidestep | Bawah: Jongkok | K: Pukul | L: Tendang | K+L: Banting";
    UIHelper::DrawTextSmooth(h1.c_str(), 18, SCREEN_HEIGHT - 38, 12, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 12);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 18 - w2, SCREEN_HEIGHT - 38, 12, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Kombo: P-P-P / K-K-K-K  |  Sidestep+P/K (Counter!)  |  Maju+P/K (Launcher/Chainsaw!)  |  Bawah+K (Low Slide/Sweep)",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 18, 12, Palette::UI_GOLD);
}

void DuelScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetMatchWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const auto& winFighter = sim_.GetFighter(sim_.GetMatchWinner());
    const auto& winProf = DuelSimulation::GetProfile(winFighter.fighter);

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);

    std::string winHead = std::string(tupiWon ? "TUPI (" : "RARA (") + winProf.name + ") JUARA!";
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

    const char* opts[3] = {"Tanding Ulang", "Ganti Petarung", "Kembali ke Playground"};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 64.0f, modal.width - 230.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, winColor, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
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
        "FACIAL & HAIR CLOSE-UP",
        "TORSO, HANDS & MATERIALS CLOSE-UP"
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

    // Bottom Neutral Studio Telemetry Bar
    DrawRectangle(0, SCREEN_HEIGHT - 38, SCREEN_WIDTH, 38, {20, 24, 32, 248});
    DrawLine(0, SCREEN_HEIGHT - 38, SCREEN_WIDTH, SCREEN_HEIGHT - 38, ColorAlpha(WHITE, 0.25f));
    const auto& prof = DuelSimulation::GetProfile(inspectFighter_);
    char buf[256];
    if (const HDFighterRig* rig = hdModels_.GetModel(inspectFighter_)) {
        HDModelStats st = rig->GetStats();
        std::snprintf(buf, sizeof(buf),
                      "PHASE 2.5 STUDIO AUDIT  |  %s (%s)  |  Verts: %d  |  Tris: %d  |  SubMeshes: %d  |  Skin: %.2f ms  |  PBR Uniforms: %d/%d",
                      prof.name, prof.style, st.vertexCount, st.triangleCount, st.subMeshCount,
                      st.lastSkinMs, pbr_.CountBoundUniforms(), DuelPBRRenderer::TOTAL_CUSTOM_UNIFORMS);
    } else {
        std::snprintf(buf, sizeof(buf), "PHASE 2.5 STUDIO AUDIT  |  %s (%s)  |  Legacy Primitive Fallback", prof.name, prof.style);
    }
    UIHelper::DrawCenteredText(buf, SCREEN_WIDTH / 2, SCREEN_HEIGHT - 26, 14, {220, 232, 248, 255});
}

} // namespace trp
