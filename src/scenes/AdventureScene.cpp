#include "scenes/AdventureScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace {

constexpr float kPi = 3.14159265358979323846f;

Vector3 ToRayVec(adventure::Vec3 v) {
    return {v.x, v.y, v.z};
}

float WrapAngleDeltaDeg(float target, float current) {
    float d = std::fmod(target - current + 540.0f, 360.0f) - 180.0f;
    return d;
}

Color BiomeDustColor(adventure::StageId st) {
    switch (st) {
        case adventure::StageId::JungleTemple:  return {196, 184, 142, 220};
        case adventure::StageId::BoulderTrap:   return {214, 178, 128, 220};
        case adventure::StageId::ChasmRuins:    return {196, 168, 162, 220};
        case adventure::StageId::TreasureVault: return {244, 214, 138, 220};
        case adventure::StageId::BossAltar:     return {172, 142, 128, 220};
    }
    return {210, 198, 174, 220};
}

} // namespace

AdventureScene::AdventureScene() {
    cam_.up = {0.0f, 1.0f, 0.0f};
    cam_.fovy = 36.0f;
    cam_.projection = CAMERA_PERSPECTIVE;
}

AdventureScene::~AdventureScene() {
    Unload3DAssets();
}

void AdventureScene::Ensure3DAssetsLoaded() {
    if (assetsLoaded_) return;
    pbr_.Init();
    unitCube_   = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCyl_    = LoadModelFromMesh(GenMeshCylinder(0.5f, 1.0f, 20));
    unitSphere_ = LoadModelFromMesh(GenMeshSphere(0.5f, 20, 14));
    unitCone_   = LoadModelFromMesh(GenMeshCone(0.5f, 1.0f, 16));
    unitTorus_  = LoadModelFromMesh(GenMeshTorus(0.16f, 1.0f, 14, 28));
    unitHemi_   = LoadModelFromMesh(GenMeshSphere(0.5f, 16, 10));
    if (pbr_.IsReady()) {
        Shader sh = pbr_.GetShader();
        unitCube_.materials[0].shader = sh;
        unitCyl_.materials[0].shader = sh;
        unitSphere_.materials[0].shader = sh;
        unitCone_.materials[0].shader = sh;
        unitTorus_.materials[0].shader = sh;
        unitHemi_.materials[0].shader = sh;
    }
    assetsLoaded_ = true;
}

void AdventureScene::Unload3DAssets() {
    if (!assetsLoaded_) return;
    UnloadModel(unitCube_);
    UnloadModel(unitCyl_);
    UnloadModel(unitSphere_);
    UnloadModel(unitCone_);
    UnloadModel(unitTorus_);
    UnloadModel(unitHemi_);
    pbr_.Unload();
    assetsLoaded_ = false;
}

void AdventureScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Ensure3DAssetsLoaded();
    const auto& save = SaveManager::Get();
    mapSelection_ = std::clamp(save.adventureUnlockedStage - 1, 0, adventure::kStageCount - 1);
    phase_ = AdventurePhase::StageMap;
    inputGuard_ = 0.25f;
    bannerTimer_ = 0.0f;
    activeBanner_.clear();
    particles_.Clear();
    vfxParticles_.clear();
    vfxRings_.clear();
    popups_.clear();
}

void AdventureScene::Reset() {
    if (phase_ == AdventurePhase::Playing || phase_ == AdventurePhase::StageComplete) {
        StartStage(world_.GetStage());
    } else {
        phase_ = AdventurePhase::StageMap;
        inputGuard_ = 0.25f;
    }
}

void AdventureScene::QuickStartStage(adventure::StageId stage, bool bossShowcase) {
    Ensure3DAssetsLoaded();
    StartStage(stage);
    if (bossShowcase && stage == adventure::StageId::BossAltar) {
        world_.SetupBossDemoShowcase();
        activeBanner_ = "BOSS FIGHT FASE 1: RAKIT KATAPEL BALOK SAMBIL HINDAR!";
        bannerTimer_ = 2.0f;
        SeedStageShowcaseVfx();
    } else if (stage == adventure::StageId::BoulderTrap) {
        // Trigger boulder rolling live for dramatic visual showcase!
        adventure::AdventureCommand p1{}, p2{};
        std::vector<adventure::AdventureEvent> evs;
        for (int f = 0; f < 95; ++f) {
            p1.moveX = 1.0f;
            p2.moveX = 1.0f;
            world_.Step(1.0f / 60.0f, p1, p2, evs);
            UpdateAnimationsAndVfx(1.0f / 60.0f);
        }
        activeBanner_ = "AWAS! BATU RAKSASA GELINDING! LARI & RAKIT PENAHAN!";
        bannerTimer_ = 2.0f;
        SeedStageShowcaseVfx();
    } else {
        // Step a handful of frames so characters face forward nicely with lively ambient VFX!
        adventure::AdventureCommand p1{}, p2{};
        std::vector<adventure::AdventureEvent> evs;
        for (int f = 0; f < 22; ++f) {
            p1.moveX = (f < 14) ? 0.85f : 0.0f;
            p2.moveX = (f < 16) ? 0.75f : 0.0f;
            world_.Step(1.0f / 60.0f, p1, p2, evs);
            UpdateAnimationsAndVfx(1.0f / 60.0f);
        }
        SeedStageShowcaseVfx();
    }
    UpdateCamera(0.5f);
}

void AdventureScene::QuickOpenMap() {
    Ensure3DAssetsLoaded();
    phase_ = AdventurePhase::StageMap;
    mapSelection_ = 0;
}

void AdventureScene::StartStage(adventure::StageId stage) {
    Ensure3DAssetsLoaded();
    world_.LoadStage(stage);
    phase_ = AdventurePhase::Playing;
    stageProgressSaved_ = false;
    completeSelection_ = 0;
    inputGuard_ = 0.25f;
    bannerTimer_ = 2.6f;
    activeBanner_ = adventure::AdventureWorld::GetStageName(stage);
    studHudPop_ = 0.0f;
    lastStudCount_ = world_.GetStudsTotal();
    particles_.Clear();
    vfxParticles_.clear();
    vfxRings_.clear();
    popups_.clear();
    for (int i = 0; i < 2; ++i) {
        playerAnim_[i] = adventure::PlayerAnimState{};
        const auto& pl = world_.GetPlayers()[i];
        playerAnim_[i].prevPos = ToRayVec(pl.pos);
        playerAnim_[i].smoothYawDeg = std::atan2(pl.facingX, pl.facingZ) * RAD2DEG;
        playerAnim_[i].blinkTimer = 1.6f + static_cast<float>(i) * 1.1f;
        playerAnim_[i].initialized = true;
    }

    const auto& pls = world_.GetPlayers();
    camFocus_ = {(pls[0].pos.x + pls[1].pos.x) * 0.5f, 0.7f, (pls[0].pos.z + pls[1].pos.z) * 0.5f};
    UpdateCamera(1.0f);
}

adventure::AdventureCommand AdventureScene::BuildCommand(int pIdx, const PlayerInputState& st) const {
    adventure::AdventureCommand cmd;
    cmd.moveX = st.move.x;
    cmd.moveZ = st.move.y;
    cmd.attackPressed = st.action1Pressed;
    cmd.buildHeld = st.action2Down;
    cmd.buildPressed = st.action2Pressed;
    bool kbJump = (pIdx == 0) ? IsKeyPressed(KEY_SPACE) : (IsKeyPressed(KEY_RIGHT_SHIFT) || IsKeyPressed(KEY_ENTER));
    cmd.jumpPressed = kbJump || st.psTrianglePressed;
    return cmd;
}

void AdventureScene::RecordStageProgress() {
    if (stageProgressSaved_) return;
    stageProgressSaved_ = true;

    auto& save = SaveManager::GetMutable();
    int stageIdx = static_cast<int>(world_.GetStage());
    save.adventureClearedMask |= (1u << stageIdx);
    save.adventureUnlockedStage = std::max(save.adventureUnlockedStage, std::min(adventure::kStageCount, stageIdx + 2));
    if (world_.GetArtifact().collected) {
        save.adventureArtifactsMask |= (1u << stageIdx);
    }
    if (world_.GetStudsTotal() > save.adventureBestStuds) {
        save.adventureBestStuds = world_.GetStudsTotal();
    }
    if (world_.GetStage() == adventure::StageId::BossAltar) {
        save.introAdventureCleared = true;
    }
    SaveManager::EvaluateTrophies();
    SaveManager::Save();
}

// ============================================================================
// 3D VFX SPAWNERS & EXPRESSIVE CHARACTER ANIMATION UPDATE
// ============================================================================
float AdventureScene::NextVfxRand01() {
    vfxRng_ ^= (vfxRng_ << 13);
    vfxRng_ ^= (vfxRng_ >> 17);
    vfxRng_ ^= (vfxRng_ << 5);
    return static_cast<float>(vfxRng_ & 0xFFFFu) / 65535.0f;
}

void AdventureScene::SpawnVfxBurst(Vector3 origin, Color col, int count, float minSpd, float maxSpd,
                                   float minSize, float maxSize, float life, adventure::VfxShape shape,
                                   bool emissive, float gravity) {
    if (vfxParticles_.size() > 260) return;
    for (int i = 0; i < count; ++i) {
        float ang = NextVfxRand01() * 2.0f * kPi;
        float spd = minSpd + NextVfxRand01() * (maxSpd - minSpd);
        adventure::VfxParticle3D p;
        p.pos = origin;
        p.vel = {
            std::cos(ang) * spd,
            (gravity > 0.0f ? (2.2f + NextVfxRand01() * 3.8f) : (0.5f + NextVfxRand01() * 1.8f)),
            std::sin(ang) * spd
        };
        p.color = col;
        p.size = minSize + NextVfxRand01() * (maxSize - minSize);
        p.life = life * (0.72f + NextVfxRand01() * 0.45f);
        p.maxLife = p.life;
        p.gravity = gravity;
        p.rotDeg = NextVfxRand01() * 360.0f;
        p.rotSpeed = (NextVfxRand01() - 0.5f) * 380.0f;
        p.shape = shape;
        p.emissive = emissive;
        vfxParticles_.push_back(p);
    }
}

void AdventureScene::SpawnVfxRing(Vector3 origin, Color col, float startR, float maxR, float thickness, float life) {
    if (vfxRings_.size() > 24) return;
    adventure::VfxRing3D r;
    r.pos = origin;
    r.color = col;
    r.radius = startR;
    r.maxRadius = maxR;
    r.thickness = thickness;
    r.life = life;
    r.maxLife = life;
    vfxRings_.push_back(r);
}

void AdventureScene::SpawnWorldPopup(Vector3 pos, const std::string& text, Color col, float scale) {
    if (popups_.size() > 18) return;
    adventure::WorldPopup wp;
    wp.pos = pos;
    wp.text = text;
    wp.color = col;
    wp.life = 0.95f;
    wp.maxLife = 0.95f;
    wp.scale = scale;
    popups_.push_back(wp);
}

void AdventureScene::SeedStageShowcaseVfx() {
    auto st = world_.GetStage();
    if (st == adventure::StageId::JungleTemple) {
        SpawnVfxBurst({-3.0f, 1.4f, -1.0f}, {255, 242, 138, 255}, 12, 0.4f, 1.4f, 0.06f, 0.12f, 1.4f,
                      adventure::VfxShape::Ember, true, -0.4f);
    } else if (st == adventure::StageId::BoulderTrap) {
        const auto& bld = world_.GetBoulder();
        SpawnVfxBurst({bld.pos.x - 1.2f, 0.35f, bld.pos.z}, BiomeDustColor(st), 14, 1.2f, 3.6f, 0.18f, 0.36f, 0.85f,
                      adventure::VfxShape::Dust, false, 2.5f);
        SpawnVfxBurst({bld.pos.x, 0.5f, bld.pos.z}, {255, 206, 92, 255}, 8, 1.8f, 4.2f, 0.08f, 0.16f, 0.65f,
                      adventure::VfxShape::Spark, true, 10.0f);
    } else if (st == adventure::StageId::ChasmRuins) {
        SpawnVfxBurst({5.8f, 1.8f, 1.6f}, {86, 224, 255, 255}, 12, 0.5f, 1.8f, 0.08f, 0.14f, 1.2f,
                      adventure::VfxShape::Spark, true, -0.6f);
    } else if (st == adventure::StageId::TreasureVault) {
        SpawnVfxBurst({1.5f, 1.2f, -2.5f}, Palette::UI_GOLD, 14, 0.6f, 1.8f, 0.07f, 0.14f, 1.2f,
                      adventure::VfxShape::Star, true, -0.4f);
    } else if (st == adventure::StageId::BossAltar) {
        SpawnVfxRing({-4.8f, 0.25f, 1.4f}, Palette::UI_GOLD, 0.5f, 2.6f, 0.14f, 0.65f);
        SpawnVfxBurst({-4.8f, 1.1f, 1.4f}, Palette::UI_GOLD, 12, 1.2f, 3.2f, 0.08f, 0.15f, 0.85f,
                      adventure::VfxShape::Star, true, 5.0f);
        SpawnVfxBurst({0.0f, 1.2f, -2.6f}, {255, 134, 42, 255}, 16, 1.5f, 4.2f, 0.09f, 0.18f, 1.1f,
                      adventure::VfxShape::Ember, true, -1.2f);
    }
}

void AdventureScene::ProcessEvents(const std::vector<adventure::AdventureEvent>& events) {
    auto st = world_.GetStage();
    for (const auto& ev : events) {
        Vector3 p = ToRayVec(ev.pos);
        switch (ev.sfx) {
            case adventure::AdventureSfx::BrickBreak:
                AudioManager::PlaySfx(SfxType::BrickBreak);
                screenShake_ = 4.5f;
                SpawnVfxBurst({p.x, p.y + 0.6f, p.z}, {255, 232, 138, 255}, 10, 2.0f, 5.2f, 0.08f, 0.16f, 0.55f,
                              adventure::VfxShape::BrickChip, false, 14.0f);
                SpawnVfxBurst({p.x, p.y + 0.5f, p.z}, BiomeDustColor(st), 7, 0.8f, 2.5f, 0.18f, 0.34f, 0.55f,
                              adventure::VfxShape::Dust, false, 2.0f);
                SpawnVfxRing({p.x, p.y + 0.15f, p.z}, {255, 214, 72, 255}, 0.25f, 1.6f, 0.10f, 0.32f);
                break;
            case adventure::AdventureSfx::BrickClick:
                AudioManager::PlaySfx(SfxType::BrickClick);
                SpawnVfxBurst({p.x, p.y + 0.85f, p.z}, Palette::UI_GOLD, 5, 1.4f, 3.2f, 0.06f, 0.12f, 0.42f,
                              adventure::VfxShape::Star, true, 5.0f);
                break;
            case adventure::AdventureSfx::BuildComplete:
                AudioManager::PlaySfx(SfxType::BuildComplete);
                screenShake_ = 3.8f;
                SpawnVfxBurst({p.x, p.y + 1.0f, p.z}, Palette::UI_GOLD, 18, 2.4f, 5.8f, 0.09f, 0.18f, 0.85f,
                              adventure::VfxShape::Star, true, 8.0f);
                SpawnVfxRing({p.x, p.y + 0.15f, p.z}, Palette::UI_GREEN, 0.35f, 3.4f, 0.16f, 0.55f);
                SpawnWorldPopup({p.x, p.y + 2.2f, p.z}, "SELESAI! +250", Palette::UI_GREEN, 1.15f);
                break;
            case adventure::AdventureSfx::StudPickup:
                AudioManager::PlaySfx(SfxType::StudPickup);
                studHudPop_ = 1.0f;
                SpawnVfxBurst({p.x, p.y + 0.4f, p.z},
                              (ev.value >= 1000) ? Color{86, 206, 255, 255} : Palette::UI_GOLD,
                              6, 1.0f, 2.6f, 0.06f, 0.12f, 0.42f, adventure::VfxShape::Spark, true, 3.0f);
                if (ev.value >= 100) {
                    char buf[24];
                    std::snprintf(buf, sizeof(buf), "+%d", ev.value);
                    SpawnWorldPopup({p.x, p.y + 1.1f, p.z}, buf,
                                    (ev.value >= 1000) ? Color{86, 212, 255, 255} : Palette::UI_GOLD,
                                    (ev.value >= 1000) ? 1.25f : 0.95f);
                }
                break;
            case adventure::AdventureSfx::WhipCrack:
                AudioManager::PlaySfx(SfxType::WhipCrack);
                screenShake_ = 2.8f;
                SpawnVfxBurst({p.x, p.y + 0.8f, p.z}, {255, 236, 128, 255}, 12, 2.2f, 5.5f, 0.07f, 0.14f, 0.45f,
                              adventure::VfxShape::Star, true, 6.0f);
                SpawnVfxRing({p.x, p.y + 0.8f, p.z}, Palette::UI_GOLD, 0.2f, 1.8f, 0.12f, 0.35f);
                SpawnWorldPopup({p.x, p.y + 1.8f, p.z}, "KRAK!!", Palette::UI_GOLD, 1.1f);
                break;
            case adventure::AdventureSfx::Jump:
                AudioManager::PlaySfx(SfxType::Hop);
                if (ev.player >= 0 && ev.player < 2) {
                    playerAnim_[ev.player].squashY = 1.26f;
                    playerAnim_[ev.player].squashVel = 0.0f;
                }
                SpawnVfxBurst({p.x, p.y + 0.12f, p.z}, BiomeDustColor(st), 6, 0.8f, 2.2f, 0.14f, 0.24f, 0.42f,
                              adventure::VfxShape::Dust, false, 1.5f);
                SpawnVfxRing({p.x, p.y + 0.06f, p.z}, ColorAlpha(WHITE, 0.7f), 0.15f, 1.05f, 0.08f, 0.28f);
                break;
            case adventure::AdventureSfx::EnemyHit:
                AudioManager::PlaySfx(SfxType::FightHitLight);
                screenShake_ = 3.2f;
                SpawnVfxBurst({p.x, p.y + 0.8f, p.z}, {255, 198, 72, 255}, 10, 2.0f, 4.8f, 0.07f, 0.15f, 0.45f,
                              adventure::VfxShape::Star, true, 9.0f);
                break;
            case adventure::AdventureSfx::PlayerHurt:
                AudioManager::PlaySfx(SfxType::HeroHurt);
                screenShake_ = 5.5f;
                if (ev.player >= 0 && ev.player < 2) {
                    playerAnim_[ev.player].hurtRecoil = 1.0f;
                }
                SpawnVfxBurst({p.x, p.y + 0.8f, p.z}, {255, 92, 82, 255}, 12, 2.0f, 4.8f, 0.08f, 0.16f, 0.55f,
                              adventure::VfxShape::Spark, true, 10.0f);
                break;
            case adventure::AdventureSfx::BoulderRumble:
                AudioManager::PlaySfx(SfxType::BarnImpact);
                screenShake_ = 8.5f;
                SpawnVfxBurst({p.x, p.y + 0.6f, p.z}, BiomeDustColor(st), 18, 2.2f, 6.0f, 0.22f, 0.44f, 0.85f,
                              adventure::VfxShape::Dust, false, 4.0f);
                break;
            case adventure::AdventureSfx::BossRoar:
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                screenShake_ = 6.5f;
                SpawnVfxBurst({p.x, p.y + 1.2f, p.z}, {255, 128, 42, 255}, 18, 2.4f, 6.2f, 0.10f, 0.20f, 0.75f,
                              adventure::VfxShape::Ember, true, 4.0f);
                break;
            case adventure::AdventureSfx::BossStun:
                AudioManager::PlaySfx(SfxType::FightWallSplat);
                screenShake_ = 9.5f;
                SpawnVfxBurst({p.x, p.y + 2.2f, p.z}, {86, 224, 255, 255}, 22, 2.5f, 6.5f, 0.10f, 0.22f, 0.90f,
                              adventure::VfxShape::Star, true, 6.0f);
                SpawnVfxRing({p.x, p.y + 0.25f, p.z}, {86, 224, 255, 255}, 0.8f, 5.2f, 0.22f, 0.65f);
                SpawnWorldPopup({p.x, p.y + 4.4f, p.z}, "GOLEM STUN!!", {86, 224, 255, 255}, 1.35f);
                break;
            case adventure::AdventureSfx::ArtifactFound:
                AudioManager::PlaySfx(SfxType::KeyChime);
                SpawnVfxBurst({p.x, p.y + 0.8f, p.z}, Palette::UI_GOLD, 22, 2.2f, 5.6f, 0.10f, 0.20f, 1.0f,
                              adventure::VfxShape::Star, true, 5.0f);
                SpawnWorldPopup({p.x, p.y + 2.0f, p.z}, "ARTEFAK +500!", Palette::UI_GOLD, 1.3f);
                break;
            case adventure::AdventureSfx::StageClear:
            case adventure::AdventureSfx::GateOpened:
                AudioManager::PlaySfx(SfxType::MatchVictory);
                screenShake_ = 6.5f;
                particles_.EmitBurst({SCREEN_WIDTH * 0.5f, 220.0f}, Palette::UI_GOLD, 42, 80.0f, 290.0f, 4.5f, 9.5f, 0.95f, ParticleShape::Star);
                break;
            default: break;
        }
        if (!ev.banner.empty()) {
            activeBanner_ = ev.banner;
            bannerTimer_ = 2.6f;
        }
    }
}

void AdventureScene::UpdateAnimationsAndVfx(float dt) {
    if (studHudPop_ > 0.0f) studHudPop_ = std::max(0.0f, studHudPop_ - dt * 3.8f);
    if (world_.GetStudsTotal() > lastStudCount_) {
        studHudPop_ = 1.0f;
    }
    lastStudCount_ = world_.GetStudsTotal();

    const auto st = world_.GetStage();
    const auto& pls = world_.GetPlayers();

    // 1. Update expressive per-player minifigure animation states
    for (int i = 0; i < 2; ++i) {
        const auto& pl = pls[i];
        auto& anim = playerAnim_[i];
        Vector3 curPos = ToRayVec(pl.pos);
        if (!anim.initialized) {
            anim.prevPos = curPos;
            anim.smoothYawDeg = std::atan2(pl.facingX, pl.facingZ) * RAD2DEG;
            anim.initialized = true;
        }

        float dx = curPos.x - anim.prevPos.x;
        float dz = curPos.z - anim.prevPos.z;
        float horizSpd = std::sqrt(dx * dx + dz * dz) / std::max(0.001f, dt);
        float targetNormSpd = std::clamp(horizSpd / 6.4f, 0.0f, 1.0f);
        anim.smoothSpeed += (targetNormSpd - anim.smoothSpeed) * std::min(1.0f, dt * 12.0f);

        // Smooth shortest-arc facing rotation
        float targetYaw = std::atan2(pl.facingX, pl.facingZ) * RAD2DEG;
        anim.smoothYawDeg += WrapAngleDeltaDeg(targetYaw, anim.smoothYawDeg) * std::min(1.0f, dt * 16.0f);

        // Dynamic forward lean while running
        float targetLean = anim.smoothSpeed * 13.5f;
        anim.runLeanDeg += (targetLean - anim.runLeanDeg) * std::min(1.0f, dt * 10.0f);

        // Landing impact squash & dust burst!
        if (!anim.wasOnGround && pl.onGround && pl.respawnTimer <= 0.0f) {
            anim.squashY = 0.76f;
            anim.squashVel = 0.0f;
            SpawnVfxBurst({curPos.x, curPos.y + 0.10f, curPos.z}, BiomeDustColor(st), 6, 0.8f, 2.1f, 0.14f, 0.24f, 0.42f,
                          adventure::VfxShape::Dust, false, 1.2f);
        }
        anim.wasOnGround = pl.onGround;

        // Spring-damped squash/stretch recovery toward 1.0
        float force = (1.0f - anim.squashY) * 140.0f - anim.squashVel * 14.0f;
        anim.squashVel += force * dt;
        anim.squashY = std::clamp(anim.squashY + anim.squashVel * dt, 0.68f, 1.32f);

        // Tail wag (Tupi Tupai) & Bunny ear bounce (Rara Kelinci)
        anim.tailWagPhase += dt * (3.8f + anim.smoothSpeed * 8.5f);
        if (anim.hurtRecoil > 0.0f) anim.hurtRecoil = std::max(0.0f, anim.hurtRecoil - dt * 3.5f);

        // Periodic minifigure eye blinking
        if (anim.blinkDuration > 0.0f) {
            anim.blinkDuration = std::max(0.0f, anim.blinkDuration - dt);
        } else {
            anim.blinkTimer -= dt;
            if (anim.blinkTimer <= 0.0f) {
                anim.blinkDuration = 0.13f;
                anim.blinkTimer = 2.4f + NextVfxRand01() * 2.6f;
            }
        }

        // Biome footstep dust puffs while sprinting on ground
        if (pl.onGround && anim.smoothSpeed > 0.35f && pl.respawnTimer <= 0.0f) {
            anim.footstepTimer -= dt;
            if (anim.footstepTimer <= 0.0f) {
                anim.footstepTimer = 0.22f;
                SpawnVfxBurst({curPos.x, curPos.y + 0.08f, curPos.z}, BiomeDustColor(st), 2, 0.3f, 1.1f, 0.11f, 0.19f, 0.36f,
                              adventure::VfxShape::Dust, false, 0.6f);
            }
        }

        // Master-Builder sparkling dust while actively building!
        if (pl.buildingProjectId >= 0) {
            anim.buildSparkTimer -= dt;
            if (anim.buildSparkTimer <= 0.0f) {
                anim.buildSparkTimer = 0.14f;
                SpawnVfxBurst({curPos.x + pl.facingX * 0.7f, curPos.y + 0.9f, curPos.z + pl.facingZ * 0.7f},
                              Palette::UI_GOLD, 3, 0.9f, 2.4f, 0.06f, 0.12f, 0.42f,
                              adventure::VfxShape::Star, true, 3.0f);
            }
        }

        anim.prevPos = curPos;
    }

    // 2. Stage 2 Giant Rolling Boulder continuous dust & gravel spray!
    const auto& bld = world_.GetBoulder();
    if (bld.enabled && bld.active && !bld.destroyed) {
        boulderDustTimer_ -= dt;
        if (boulderDustTimer_ <= 0.0f) {
            boulderDustTimer_ = 0.065f;
            SpawnVfxBurst({bld.pos.x - 1.1f, 0.28f, bld.pos.z + (NextVfxRand01() - 0.5f) * 1.8f},
                          BiomeDustColor(st), 2, 0.6f, 2.2f, 0.20f, 0.38f, 0.62f,
                          adventure::VfxShape::Dust, false, 1.5f);
            SpawnVfxBurst({bld.pos.x - 0.6f, 0.35f, bld.pos.z}, {162, 138, 102, 255}, 1, 1.8f, 4.2f, 0.08f, 0.14f, 0.55f,
                          adventure::VfxShape::BrickChip, false, 12.0f);
        }
    }

    // 3. Ambient Biome 3D Particles (Fireflies, Torch Embers, Treasure Glints, Volcanic Ash!)
    ambientVfxTimer_ -= dt;
    if (ambientVfxTimer_ <= 0.0f && vfxParticles_.size() < 180) {
        ambientVfxTimer_ = (st == adventure::StageId::BossAltar) ? 0.07f : 0.13f;
        float rx = camFocus_.x + (NextVfxRand01() - 0.5f) * 18.0f;
        float rz = camFocus_.z + (NextVfxRand01() - 0.5f) * 10.0f;
        if (st == adventure::StageId::JungleTemple) {
            SpawnVfxBurst({rx, 0.6f + NextVfxRand01() * 2.6f, rz}, {242, 255, 148, 220}, 1, 0.15f, 0.55f, 0.05f, 0.10f, 1.6f,
                          adventure::VfxShape::Ember, true, -0.35f);
        } else if (st == adventure::StageId::BoulderTrap) {
            SpawnVfxBurst({rx, 2.4f + NextVfxRand01() * 1.4f, -4.6f}, {255, 168, 56, 220}, 1, 0.2f, 0.7f, 0.05f, 0.09f, 1.3f,
                          adventure::VfxShape::Ember, true, -0.7f);
        } else if (st == adventure::StageId::ChasmRuins) {
            SpawnVfxBurst({rx, 0.4f + NextVfxRand01() * 2.5f, rz}, {86, 224, 255, 220}, 1, 0.2f, 0.65f, 0.05f, 0.10f, 1.4f,
                          adventure::VfxShape::Spark, true, -0.55f);
        } else if (st == adventure::StageId::TreasureVault) {
            SpawnVfxBurst({rx, 0.4f + NextVfxRand01() * 2.2f, rz}, Palette::UI_GOLD, 1, 0.15f, 0.55f, 0.05f, 0.10f, 1.2f,
                          adventure::VfxShape::Star, true, -0.30f);
        } else {
            // Stage 5: Glowing Volcanic Lava Embers rising from the surrounding magma moat!
            SpawnVfxBurst({rx, -0.6f, (NextVfxRand01() > 0.5f) ? -6.8f : 6.4f}, {255, 134, 42, 255}, 1, 0.3f, 1.1f, 0.06f, 0.13f, 1.8f,
                          adventure::VfxShape::Ember, true, -1.6f);
        }
    }

    // 4. Update Dynamic PBR Impact Point Light (Boss molten core / Whip / Build / Torch glow!)
    if (st == adventure::StageId::BossAltar && world_.GetBoss().enabled && world_.GetBoss().state != adventure::BossState::Defeated) {
        const auto& b = world_.GetBoss();
        dynamicLightPos_ = {b.pos.x, 3.2f, b.pos.z + 1.4f};
        dynamicLightCol_ = (b.state == adventure::BossState::Stunned) ? Color{86, 224, 255, 255} : Color{255, 134, 42, 255};
        dynamicLightIntensity_ = b.shockwaveActive ? 3.8f : (2.1f + std::sin(elapsedTime_ * 6.0f) * 0.4f);
    } else if (pls[0].whipTimer > 0.0f) {
        dynamicLightPos_ = {pls[0].whipTip.x, pls[0].whipTip.y + 1.1f, pls[0].whipTip.z};
        dynamicLightCol_ = {255, 224, 92, 255};
        dynamicLightIntensity_ = 2.8f * (pls[0].whipTimer / 0.35f);
    } else {
        dynamicLightPos_ = {camFocus_.x, 3.2f, -4.4f};
        dynamicLightCol_ = (st == adventure::StageId::TreasureVault) ? Color{102, 212, 255, 255} : Color{255, 176, 68, 255};
        dynamicLightIntensity_ = 1.4f + std::sin(elapsedTime_ * 9.0f) * 0.25f;
    }

    // 5. Integrate 3D VFX Particles, Rings & Floating World Popups
    for (auto& pt : vfxParticles_) {
        pt.life -= dt;
        pt.vel.y -= pt.gravity * dt;
        pt.pos.x += pt.vel.x * dt;
        pt.pos.y += pt.vel.y * dt;
        pt.pos.z += pt.vel.z * dt;
        pt.rotDeg += pt.rotSpeed * dt;
        if (pt.gravity > 0.0f && pt.pos.y < 0.08f) {
            pt.pos.y = 0.08f;
            pt.vel.y = std::fabs(pt.vel.y) * 0.35f;
            pt.vel.x *= 0.72f;
            pt.vel.z *= 0.72f;
        }
    }
    vfxParticles_.erase(std::remove_if(vfxParticles_.begin(), vfxParticles_.end(),
                                       [](const adventure::VfxParticle3D& p) { return p.life <= 0.0f; }),
                        vfxParticles_.end());

    for (auto& r : vfxRings_) {
        r.life -= dt;
    }
    vfxRings_.erase(std::remove_if(vfxRings_.begin(), vfxRings_.end(),
                                   [](const adventure::VfxRing3D& r) { return r.life <= 0.0f; }),
                    vfxRings_.end());

    for (auto& wp : popups_) {
        wp.life -= dt;
        wp.pos.y += dt * 1.45f;
    }
    popups_.erase(std::remove_if(popups_.begin(), popups_.end(),
                                 [](const adventure::WorldPopup& w) { return w.life <= 0.0f; }),
                  popups_.end());
}

void AdventureScene::UpdateCamera(float dt) {
    const auto& pls = world_.GetPlayers();
    float targetX = (pls[0].pos.x + pls[1].pos.x) * 0.5f;
    float targetZ = (pls[0].pos.z + pls[1].pos.z) * 0.5f;
    float dist = std::sqrt((pls[0].pos.x - pls[1].pos.x) * (pls[0].pos.x - pls[1].pos.x) +
                           (pls[0].pos.z - pls[1].pos.z) * (pls[0].pos.z - pls[1].pos.z));

    if (world_.GetStage() == adventure::StageId::BossAltar) {
        // Frame both heroes, the lava moat edges, AND the entire towering Boss Idol Golem cleanly below top HUD!
        targetX = targetX * 0.32f;
        targetZ = targetZ * 0.22f - 0.15f;
    } else {
        targetX = std::clamp(targetX, world_.GetWorldMinX() + 4.8f, world_.GetWorldMaxX() - 4.8f);
        targetZ = std::clamp(targetZ, -1.6f, 1.6f);
    }

    float lerp = std::min(1.0f, dt * 5.2f);
    camFocus_.x += (targetX - camFocus_.x) * lerp;
    camFocus_.y = (world_.GetStage() == adventure::StageId::BossAltar) ? 2.15f : 0.85f;
    camFocus_.z += (targetZ - camFocus_.z) * lerp;

    float zoomOut = std::clamp((dist - 5.5f) * 0.48f, 0.0f, 4.2f);
    if (world_.GetStage() == adventure::StageId::BossAltar) zoomOut = 6.2f;

    float shakeX = (screenShake_ > 0.05f) ? std::sin(elapsedTime_ * 64.0f) * screenShake_ * 0.032f : 0.0f;
    float shakeY = (screenShake_ > 0.05f) ? std::cos(elapsedTime_ * 52.0f) * screenShake_ * 0.026f : 0.0f;

    cam_.target = {camFocus_.x + shakeX, camFocus_.y + shakeY, camFocus_.z};
    cam_.position = {camFocus_.x + shakeX, 9.8f + zoomOut * 0.56f + shakeY, camFocus_.z + 13.4f + zoomOut};
}

void AdventureScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    particles_.Update(dt);
    if (inputGuard_ > 0.0f) inputGuard_ = std::max(0.0f, inputGuard_ - dt);
    if (bannerTimer_ > 0.0f) bannerTimer_ = std::max(0.0f, bannerTimer_ - dt);
    if (screenShake_ > 0.0f) screenShake_ = std::max(0.0f, screenShake_ - dt * 22.0f);

    if (phase_ == AdventurePhase::StageMap) {
        if (inputGuard_ > 0.0f) return;

        Rectangle backHub{20.0f, 16.0f, 168.0f, 40.0f};
        if (input.IsAnyCancelPressed() || input.IsMouseClicked(backHub)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            manager.RequestSceneChange(SceneType::Hub);
            return;
        }

        const auto& save = SaveManager::Get();
        int maxIdx = std::clamp(save.adventureUnlockedStage - 1, 0, adventure::kStageCount - 1);
        int prev = mapSelection_;
        if (input.IsAnyLeftPressed() || input.IsAnyUpPressed()) {
            mapSelection_ = (mapSelection_ + adventure::kStageCount - 1) % adventure::kStageCount;
        }
        if (input.IsAnyRightPressed() || input.IsAnyDownPressed()) {
            mapSelection_ = (mapSelection_ + 1) % adventure::kStageCount;
        }

        const float cardW = 224.0f;
        const float cardH = 332.0f;
        const float gap = 20.0f;
        const float startX = SCREEN_WIDTH * 0.5f - (cardW * 5.0f + gap * 4.0f) * 0.5f;
        const float startY = 172.0f;
        bool clicked = false;
        for (int i = 0; i < adventure::kStageCount; ++i) {
            Rectangle r{startX + static_cast<float>(i) * (cardW + gap), startY, cardW, cardH};
            if (input.IsMouseMoved() && input.IsMouseHovered(r)) {
                mapSelection_ = i;
            }
            if (input.IsMouseClicked(r)) {
                mapSelection_ = i;
                clicked = true;
            }
        }
        if (mapSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

        if (input.IsAnyConfirmPressed() || clicked) {
            if (mapSelection_ <= maxIdx || save.introAdventureCleared) {
                AudioManager::PlaySfx(SfxType::AttractionEnter);
                StartStage(static_cast<adventure::StageId>(mapSelection_));
            } else {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
            }
        }
        return;
    }

    if (phase_ == AdventurePhase::Playing) {
        Rectangle mapBtn{18.0f, 14.0f, 152.0f, 34.0f};
        if (inputGuard_ <= 0.0f && input.IsMouseClicked(mapBtn)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            phase_ = AdventurePhase::StageMap;
            inputGuard_ = 0.25f;
            return;
        }

        auto c1 = BuildCommand(0, input.GetState(PlayerId::Tupi));
        auto c2 = BuildCommand(1, input.GetState(PlayerId::Rara));

        std::vector<adventure::AdventureEvent> events;
        world_.Step(dt, c1, c2, events);
        ProcessEvents(events);
        UpdateAnimationsAndVfx(dt);
        UpdateCamera(dt);

        if (world_.IsStageCleared()) {
            RecordStageProgress();
            phase_ = AdventurePhase::StageComplete;
            completeSelection_ = 0;
            inputGuard_ = 0.45f;
        }
        return;
    }

    // Stage Complete modal
    if (inputGuard_ > 0.0f) return;
    int prev = completeSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) completeSelection_ = (completeSelection_ + 2) % 3;
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) completeSelection_ = (completeSelection_ + 1) % 3;

    Rectangle modal{SCREEN_WIDTH * 0.5f - 295.0f, 136.0f, 590.0f, 448.0f};
    bool clicked = false;
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 68.0f, modal.y + 236.0f + static_cast<float>(i) * 64.0f, modal.width - 136.0f, 52.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) completeSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            completeSelection_ = i;
            clicked = true;
        }
    }
    if (completeSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (completeSelection_ == 0) {
            if (world_.GetStage() == adventure::StageId::BossAltar) {
                manager.RequestSceneChange(SceneType::Hub);
            } else {
                auto nextSt = static_cast<adventure::StageId>(static_cast<int>(world_.GetStage()) + 1);
                StartStage(nextSt);
            }
        } else if (completeSelection_ == 1) {
            phase_ = AdventurePhase::StageMap;
            mapSelection_ = std::min(adventure::kStageCount - 1, static_cast<int>(world_.GetStage()) + 1);
            inputGuard_ = 0.25f;
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    }
}

// ============================================================================
// 2D ILLUSTRATED INDIANA JONES EXPEDITION MAP & POLISHED LEGO HUD
// ============================================================================
void AdventureScene::Draw(const InputManager& input) const {
    if (phase_ == AdventurePhase::StageMap) {
        DrawStageMap(input);
        return;
    }

    DrawWorldPopups2D();
    DrawPlayingHUD(input);
    particles_.Draw();

    if (phase_ == AdventurePhase::StageComplete) {
        DrawStageCompleteOverlay(input);
    }
}

void AdventureScene::DrawCompassRose(Vector2 c, float r) const {
    // Antique brass Indiana Jones Compass Rose (strict CCW screen-space triangles!)
    DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), r + 4.0f, ColorAlpha({92, 58, 28, 255}, 0.50f));
    DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), r, {132, 86, 42, 210});
    DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), r * 0.74f, ColorAlpha({148, 98, 48, 255}, 0.65f));

    Color darkBrass = {112, 68, 32, 220};
    Color goldBrass = {224, 172, 62, 235};
    // North needle (red/gold)
    DrawTriangle({c.x, c.y - r * 1.12f}, {c.x - r * 0.20f, c.y}, {c.x + r * 0.20f, c.y}, {198, 56, 46, 235});
    // South needle
    DrawTriangle({c.x, c.y + r * 1.05f}, {c.x + r * 0.20f, c.y}, {c.x - r * 0.20f, c.y}, darkBrass);
    // East needle
    DrawTriangle({c.x + r * 1.05f, c.y}, {c.x, c.y - r * 0.18f}, {c.x, c.y + r * 0.18f}, goldBrass);
    // West needle
    DrawTriangle({c.x - r * 1.05f, c.y}, {c.x, c.y + r * 0.18f}, {c.x, c.y - r * 0.18f}, darkBrass);

    DrawCircle(static_cast<int>(c.x), static_cast<int>(c.y), r * 0.18f, Palette::UI_GOLD);
    UIHelper::DrawCenteredText("U", static_cast<int>(c.x), static_cast<int>(c.y - r - 15.0f), 11, {98, 52, 24, 235});
}

void AdventureScene::DrawStageCardDiorama(int stageIdx, Rectangle box, bool unlocked) const {
    float x = box.x;
    float y = box.y;
    float w = box.width;
    float h = box.height;

    if (stageIdx == 0) {
        // STAGE 1: Sunlit Mayan Jungle Pyramid, Palm Tree & Sparkling Blue LEGO River!
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h),
                               {46, 162, 242, 255}, {214, 242, 198, 255});
        DrawCircle(static_cast<int>(x + w * 0.80f), static_cast<int>(y + 24.0f), 14.0f, {255, 240, 148, 255});
        // Stepped Mayan Temple Pyramid
        Color pyr = {138, 132, 112, 255};
        DrawRectangle(static_cast<int>(x + 56), static_cast<int>(y + 72), 88, 22, pyr);
        DrawRectangle(static_cast<int>(x + 68), static_cast<int>(y + 54), 64, 20, {154, 148, 124, 255});
        DrawRectangle(static_cast<int>(x + 82), static_cast<int>(y + 38), 36, 18, {168, 162, 138, 255});
        // Green jungle banks & blue river + wooden LEGO bridge
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + h - 34), static_cast<int>(w), 34, {72, 178, 76, 255});
        DrawRectangle(static_cast<int>(x + w * 0.36f), static_cast<int>(y + h - 34), static_cast<int>(w * 0.28f), 34, {42, 168, 242, 255});
        DrawRectangle(static_cast<int>(x + w * 0.33f), static_cast<int>(y + h - 26), static_cast<int>(w * 0.34f), 11, {178, 112, 54, 255});
        // Palm Tree silhouette on left
        DrawRectangle(static_cast<int>(x + 24), static_cast<int>(y + 42), 8, 52, {126, 78, 40, 255});
        DrawCircle(static_cast<int>(x + 28), static_cast<int>(y + 38), 16.0f, {52, 168, 66, 255});
        DrawCircle(static_cast<int>(x + 16), static_cast<int>(y + 42), 11.0f, {76, 198, 74, 255});
        DrawCircle(static_cast<int>(x + 40), static_cast<int>(y + 42), 11.0f, {76, 198, 74, 255});
    } else if (stageIdx == 1) {
        // STAGE 2: Torchlit Sandstone Temple Corridor + Giant Rolling LEGO Boulder!
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h),
                               {46, 28, 22, 255}, {148, 92, 46, 255});
        // Sandstone arch pillars & glowing torches
        DrawRectangle(static_cast<int>(x + 12), static_cast<int>(y + 12), 20, static_cast<int>(h - 24), {128, 92, 56, 255});
        DrawRectangle(static_cast<int>(x + w - 32), static_cast<int>(y + 12), 20, static_cast<int>(h - 24), {128, 92, 56, 255});
        DrawCircle(static_cast<int>(x + 22), static_cast<int>(y + 38), 11.0f, ColorAlpha({255, 168, 52, 255}, 0.55f));
        DrawCircle(static_cast<int>(x + w - 22), static_cast<int>(y + 38), 11.0f, ColorAlpha({255, 168, 52, 255}, 0.55f));
        // Floor
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + h - 28), static_cast<int>(w), 28, {178, 136, 82, 255});
        // Giant Rolling LEGO Boulder with speed streaks!
        float bx = x + w * 0.44f;
        float by = y + h * 0.58f;
        DrawCircle(static_cast<int>(bx), static_cast<int>(by), 34.0f, {92, 84, 74, 255});
        DrawCircle(static_cast<int>(bx - 2), static_cast<int>(by - 2), 30.0f, {146, 134, 118, 255});
        DrawRectangle(static_cast<int>(bx - 14), static_cast<int>(by - 14), 12, 12, {104, 128, 76, 255});
        DrawRectangle(static_cast<int>(bx + 6), static_cast<int>(by + 4), 12, 10, {118, 108, 94, 255});
        // Golden Idol gleaming on right!
        DrawRectangle(static_cast<int>(x + w * 0.72f), static_cast<int>(y + h - 54), 18, 26, Palette::UI_GOLD);
        DrawCircle(static_cast<int>(x + w * 0.72f + 9), static_cast<int>(y + h - 58), 9.0f, {255, 224, 72, 255});
    } else if (stageIdx == 2) {
        // STAGE 3: Dramatic Sunset Gorge, Glowing Cyan Rune Tablet & Golden Whip Arc!
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h),
                               {46, 36, 94, 255}, {238, 132, 74, 255});
        DrawCircle(static_cast<int>(x + w * 0.5f), static_cast<int>(y + 42), 20.0f, {255, 226, 136, 255});
        // Left & Right Chasm Cliffs + Center Island
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + h - 42), 48, 42, {96, 86, 98, 255});
        DrawRectangle(static_cast<int>(x + w - 48), static_cast<int>(y + h - 42), 48, 42, {96, 86, 98, 255});
        DrawRectangle(static_cast<int>(x + w * 0.38f), static_cast<int>(y + h - 38), 46, 38, {126, 118, 124, 255});
        // Glowing Cyan Rune Tablet on island!
        DrawRectangle(static_cast<int>(x + w * 0.44f), static_cast<int>(y + h - 74), 22, 36, {158, 148, 132, 255});
        DrawRectangle(static_cast<int>(x + w * 0.47f), static_cast<int>(y + h - 66), 12, 8, {86, 228, 255, 255});
        DrawRectangle(static_cast<int>(x + w * 0.47f), static_cast<int>(y + h - 54), 12, 6, Palette::UI_GOLD);
        // Golden whip arc
        DrawRing({x + 56.0f, y + 48.0f}, 24.0f, 28.0f, 10.0f, 150.0f, 16, Palette::UI_GOLD);
    } else if (stageIdx == 3) {
        // STAGE 4: Royal Sapphire & Gold Treasure Vault + Ruby/Emerald Gems + Giant Golden Key!
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h),
                               {22, 34, 68, 255}, {118, 86, 34, 255});
        // Stepped Gold Pyramid Pile
        DrawRectangle(static_cast<int>(x + 26), static_cast<int>(y + h - 30), static_cast<int>(w - 52), 30, {226, 178, 46, 255});
        DrawRectangle(static_cast<int>(x + 48), static_cast<int>(y + h - 50), static_cast<int>(w - 96), 22, {248, 206, 56, 255});
        // Sparkling Gems (CCW screen-space triangles!)
        DrawTriangle({x + 36, y + h - 30}, {x + 56, y + h - 30}, {x + 46, y + h - 58}, {248, 56, 86, 255});
        DrawTriangle({x + w - 56, y + h - 30}, {x + w - 36, y + h - 30}, {x + w - 46, y + h - 60}, {56, 232, 142, 255});
        // Giant Golden Key gleaming in center!
        DrawCircle(static_cast<int>(x + 62), static_cast<int>(y + 42), 14.0f, Palette::UI_GOLD);
        DrawCircle(static_cast<int>(x + 62), static_cast<int>(y + 42), 6.0f, {248, 56, 86, 255});
        DrawRectangle(static_cast<int>(x + 74), static_cast<int>(y + 37), 62, 10, Palette::UI_GOLD);
        DrawRectangle(static_cast<int>(x + 114), static_cast<int>(y + 47), 8, 12, Palette::UI_GOLD);
        DrawRectangle(static_cast<int>(x + 126), static_cast<int>(y + 47), 8, 14, Palette::UI_GOLD);
    } else {
        // STAGE 5: Volcanic Molten Lava Moat + Towering Glowing-Eyed Mayan Idol Golem Boss!
        DrawRectangleGradientV(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h),
                               {34, 16, 54, 255}, {214, 72, 36, 255});
        // Glowing lava moat bottom
        DrawRectangle(static_cast<int>(x), static_cast<int>(y + h - 22), static_cast<int>(w), 22, {255, 112, 32, 255});
        DrawRectangle(static_cast<int>(x + 18), static_cast<int>(y + h - 14), static_cast<int>(w - 36), 6, {255, 214, 68, 255});
        // Towering Mayan Idol Golem silhouette!
        float gx = x + w * 0.5f;
        DrawRectangle(static_cast<int>(gx - 38), static_cast<int>(y + 48), 76, 48, {118, 104, 88, 255}); // Shoulders
        DrawRectangle(static_cast<int>(gx - 24), static_cast<int>(y + 24), 48, 30, {136, 120, 98, 255}); // Head
        DrawRectangle(static_cast<int>(gx - 30), static_cast<int>(y + 14), 60, 12, Palette::UI_GOLD);    // Crown!
        // Glowing Ruby Boss Eyes & Molten Chest Core!
        DrawRectangle(static_cast<int>(gx - 15), static_cast<int>(y + 34), 10, 6, {255, 58, 48, 255});
        DrawRectangle(static_cast<int>(gx + 5),  static_cast<int>(y + 34), 10, 6, {255, 58, 48, 255});
        DrawCircle(static_cast<int>(gx), static_cast<int>(y + 72), 11.0f, {255, 152, 42, 255});
        DrawCircle(static_cast<int>(gx), static_cast<int>(y + 72), 6.0f, {255, 234, 122, 255});
    }

    if (!unlocked) {
        DrawRectangle(static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h), ColorAlpha({18, 22, 32, 255}, 0.56f));
        float lx = x + w * 0.5f;
        float ly = y + h * 0.54f;
        DrawCircle(static_cast<int>(lx), static_cast<int>(ly - 2.0f), 20.0f, ColorAlpha(Palette::INK, 0.72f));
        DrawCircleLines(static_cast<int>(lx), static_cast<int>(ly - 10.0f), 9.0f, Palette::UI_GOLD);
        DrawRectangleRounded({lx - 12.0f, ly - 8.0f, 24.0f, 20.0f}, 0.25f, 6, Palette::UI_GOLD);
        DrawCircle(static_cast<int>(lx), static_cast<int>(ly + 1.0f), 3.0f, Palette::INK);
    }

    // Crisp glossy vignette frame border
    DrawRectangleRoundedLinesEx(box, 0.14f, 8, 2.2f, Palette::INK);
}

void AdventureScene::DrawStageMap(const InputManager& input) const {
    // Rich Aged Parchment Indiana Jones Treasure Expedition Map!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {242, 220, 170, 255}, {198, 160, 102, 255});
    // Subtle aged parchment corner vignette
    DrawRectangleGradientH(0, 0, 160, SCREEN_HEIGHT, ColorAlpha({118, 76, 36, 255}, 0.24f), ColorAlpha({118, 76, 36, 255}, 0.0f));
    DrawRectangleGradientH(SCREEN_WIDTH - 160, 0, 160, SCREEN_HEIGHT, ColorAlpha({118, 76, 36, 255}, 0.0f), ColorAlpha({118, 76, 36, 255}, 0.24f));

    // Double-line antique map border + Brass Corner Stud Rivets
    DrawRectangleLinesEx({12.0f, 12.0f, SCREEN_WIDTH - 24.0f, SCREEN_HEIGHT - 24.0f}, 4.0f, {118, 76, 36, 255});
    DrawRectangleLinesEx({20.0f, 20.0f, SCREEN_WIDTH - 40.0f, SCREEN_HEIGHT - 40.0f}, 1.5f, ColorAlpha({146, 98, 48, 255}, 0.72f));
    const Vector2 rivets[4] = {{26, 26}, {SCREEN_WIDTH - 26, 26}, {26, SCREEN_HEIGHT - 26}, {SCREEN_WIDTH - 26, SCREEN_HEIGHT - 26}};
    for (Vector2 rv : rivets) {
        DrawCircle(static_cast<int>(rv.x), static_cast<int>(rv.y), 6.5f, {96, 58, 26, 255});
        DrawCircle(static_cast<int>(rv.x), static_cast<int>(rv.y), 4.2f, Palette::UI_GOLD);
    }

    // Ornate Compass Rose in top-right corner of the parchment!
    DrawCompassRose({SCREEN_WIDTH - 86.0f, 78.0f}, 34.0f);

    // Animated Classic Indy Red Dotted Expedition Route connecting all 5 Stages!
    float routePulse = std::fmod(elapsedTime_ * 14.0f, 26.0f);
    for (int i = 0; i < 42; ++i) {
        float x = 104.0f + static_cast<float>(i) * 26.0f + routePulse * 0.25f;
        float y = 338.0f + std::sin(static_cast<float>(i) * 0.42f) * 34.0f;
        DrawCircle(static_cast<int>(x), static_cast<int>(y), 4.5f, ColorAlpha({188, 46, 38, 255}, 0.62f));
    }

    // Top Navigation Button back to Playground Hub
    Rectangle backHub{20.0f, 16.0f, 168.0f, 40.0f};
    UIHelper::DrawGlossyRect(backHub, input.IsMouseHovered(backHub) ? Color{198, 126, 68, 255} : Color{148, 92, 48, 255},
                             {96, 56, 26, 255}, {250, 214, 152, 240}, 0.42f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backHub.x + backHub.width * 0.5f),
                                       static_cast<int>(backHub.y + 11.0f), 14, WHITE, Palette::INK, 1);

    // Header Wood Title Plaque
    Rectangle header{SCREEN_WIDTH * 0.5f - 356.0f, 14.0f, 712.0f, 120.0f};
    UIHelper::DrawWoodBanner(header, 0.20f);
    UIHelper::DrawCenteredOutlinedText("EKSPEDISI GERBANG LEGO (3D BRICKS)", SCREEN_WIDTH / 2, 26, 28, Palette::UI_GOLD, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText("Petualangan 5 Stage ala Indiana Jones - Tupi (Tupai) & Rara (Kelinci)!",
                                       SCREEN_WIDTH / 2, 64, 14, {255, 240, 206, 255}, Palette::INK, 1);

    const auto& save = SaveManager::Get();
    int artCount = 0;
    for (int i = 0; i < adventure::kStageCount; ++i) {
        if ((save.adventureArtifactsMask & (1u << i)) != 0u) ++artCount;
    }
    char progBuf[96];
    std::snprintf(progBuf, sizeof(progBuf), "Stage Terbuka: %d / 5   |   Artefak Harta: %d / 5   |   Rekor Studs: %d",
                  save.adventureUnlockedStage, artCount, save.adventureBestStuds);
    UIHelper::DrawCenteredOutlinedText(progBuf, SCREEN_WIDTH / 2, 96, 14, Palette::UI_GREEN, Palette::INK, 1);

    // 5 Illustrated Expedition Stage Cards with Custom Mini-Diorama Artwork!
    const float cardW = 224.0f;
    const float cardH = 332.0f;
    const float gap = 20.0f;
    const float startX = SCREEN_WIDTH * 0.5f - (cardW * 5.0f + gap * 4.0f) * 0.5f;
    const float startY = 172.0f;

    const Color stageColors[5] = {
        {68, 178, 86, 255},
        {216, 134, 52, 255},
        {68, 152, 218, 255},
        {218, 174, 48, 255},
        {214, 68, 76, 255}
    };
    const char* shortNames[5] = {
        "HUTAN KUIL", "BATU GELINDING", "JURANG PRASASTI", "RUANG HARTA", "ALTAR BOSS GOLEM"
    };
    const char* roleTips[5] = {
        "Rakit Jembatan + Cambuk", "Lari dari Batu Raksasa!", "Whip Swing + Prasasti", "Penjaga + Kunci Emas", "BOSS + RAKIT 3 SENJATA!"
    };

    for (int i = 0; i < adventure::kStageCount; ++i) {
        bool sel = (mapSelection_ == i);
        bool unlocked = (i < save.adventureUnlockedStage) || save.introAdventureCleared;
        bool cleared = (save.adventureClearedMask & (1u << i)) != 0u;
        bool hasArt = (save.adventureArtifactsMask & (1u << i)) != 0u;

        float lift = sel ? (-10.0f + std::sin(elapsedTime_ * 5.0f) * 2.5f) : 0.0f;
        Rectangle r{startX + static_cast<float>(i) * (cardW + gap), startY + lift, cardW, cardH};

        DrawRectangleRounded({r.x + 5.0f, startY + 10.0f, r.width, r.height}, 0.14f, 8, ColorAlpha(Palette::INK, 0.28f));
        UIHelper::DrawPanel(r, unlocked ? Color{40, 48, 64, 248} : Color{36, 38, 46, 232},
                            sel ? Palette::UI_GOLD : (unlocked ? stageColors[i] : Color{96, 98, 108, 255}), 0.14f, sel ? 3.8f : 2.2f);

        // Top Stage Mini-Diorama Illustration!
        Rectangle artBox{r.x + 12.0f, r.y + 12.0f, r.width - 24.0f, 122.0f};
        DrawStageCardDiorama(i, artBox, unlocked);

        // Crisp Stage Number Pill badge on top-left of diorama
        Rectangle stPill{artBox.x + 6.0f, artBox.y + 6.0f, 74.0f, 22.0f};
        DrawRectangleRounded(stPill, 0.45f, 6, ColorAlpha(Palette::INK, 0.80f));
        char stNum[16];
        std::snprintf(stNum, sizeof(stNum), "STAGE %d", i + 1);
        UIHelper::DrawCenteredOutlinedText(stNum, static_cast<int>(stPill.x + stPill.width * 0.5f),
                                           static_cast<int>(stPill.y + 4.0f), 11, Palette::UI_GOLD, Palette::INK, 1);

        // Status badge on top-right of diorama
        Rectangle stStat{artBox.x + artBox.width - 74.0f, artBox.y + 6.0f, 68.0f, 22.0f};
        DrawRectangleRounded(stStat, 0.45f, 6, unlocked ? (cleared ? Color{42, 168, 86, 235} : Color{48, 128, 212, 235}) : Color{72, 76, 86, 235});
        UIHelper::DrawCenteredOutlinedText(unlocked ? (cleared ? "TAMAT!" : "SIAP") : "KUNCI",
                                           static_cast<int>(stStat.x + stStat.width * 0.5f),
                                           static_cast<int>(stStat.y + 4.0f), 11, WHITE, Palette::INK, 1);

        UIHelper::DrawCenteredOutlinedText(shortNames[i], static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 148.0f), 17, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
        UIHelper::DrawCenteredText(roleTips[i], static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 176.0f), 12, {206, 224, 242, 255});

        // Artifact badge pill
        Rectangle artPill{r.x + 28.0f, r.y + 204.0f, r.width - 56.0f, 24.0f};
        DrawRectangleRounded(artPill, 0.45f, 6, hasArt ? ColorAlpha({246, 198, 48, 255}, 0.24f) : ColorAlpha(BLACK, 0.30f));
        UIHelper::DrawCenteredText(hasArt ? "Artefak Emas: ADA!" : "Artefak Harta: 0/1",
                                   static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(artPill.y + 5.0f),
                                   11, hasArt ? Palette::UI_GOLD : Color{186, 198, 214, 230});

        if (i == 4) {
            UIHelper::DrawCenteredOutlinedText("HADIAH: TOPI FEDORA INDY!", static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(r.y + 236.0f), 11, Palette::UI_AMBER, Palette::INK, 1);
        }

        Rectangle playBtn{r.x + 18.0f, r.y + r.height - 54.0f, r.width - 36.0f, 40.0f};
        UIHelper::DrawMenuButton(playBtn, unlocked ? (sel ? "MAIN!" : "PILIH") : "TERKUNCI",
                                 sel && unlocked, unlocked ? stageColors[i] : Color{86, 92, 104, 255}, elapsedTime_);
    }

    // Bottom Role Legend for Tupi "Indy" (Tupai) & Rara "Explorer" (Kelinci)
    Rectangle roleBar{SCREEN_WIDTH * 0.5f - 548.0f, SCREEN_HEIGHT - 132.0f, 1096.0f, 104.0f};
    UIHelper::DrawPanel(roleBar, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.22f, 2.4f);

    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {roleBar.x + 56.0f, roleBar.y + 52.0f}, 30.0f);
    UIHelper::DrawOutlinedText("TUPI SI TUPAI 'INDY' (P1)", static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 15.0f), 17, Palette::TUPI_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("WASD | F/[X] Pukul | G/[Kotak] Rakit & CAMBUK | Space Lompat",
                             static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 42.0f), 12, WHITE);
    UIHelper::DrawTextSmooth("Peran: Tarik kait emas, ayun jurang, & lucuti perisai penjaga!",
                             static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 66.0f), 12, Palette::UI_GOLD);

    CharacterRenderer::DrawPortrait(PlayerId::Rara, {roleBar.x + 576.0f, roleBar.y + 52.0f}, 30.0f);
    UIHelper::DrawOutlinedText("RARA SI KELINCI 'EXPLORER' (P2)", static_cast<int>(roleBar.x + 618.0f), static_cast<int>(roleBar.y + 15.0f), 17, Palette::RARA_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("Panah | K/[X] Pukul/Ketapel | L/[Kotak] Rakit & KUNCI PAS | RShift Lompat",
                             static_cast<int>(roleBar.x + 618.0f), static_cast<int>(roleBar.y + 42.0f), 12, WHITE);
    UIHelper::DrawTextSmooth("Peran: Perbaiki mesin, baca prasasti, tembak target & lompat tinggi!",
                             static_cast<int>(roleBar.x + 618.0f), static_cast<int>(roleBar.y + 66.0f), 12, Palette::UI_GREEN);
}

void AdventureScene::DrawWorldPopups2D() const {
    float scaleX = static_cast<float>(SCREEN_WIDTH) / static_cast<float>(std::max(1, GetScreenWidth()));
    float scaleY = static_cast<float>(SCREEN_HEIGHT) / static_cast<float>(std::max(1, GetScreenHeight()));

    for (const auto& wp : popups_) {
        Vector2 sp = GetWorldToScreen(wp.pos, cam_);
        float vx = sp.x * scaleX;
        float vy = sp.y * scaleY;
        if (vx < 30.0f || vx > SCREEN_WIDTH - 30.0f || vy < 50.0f || vy > SCREEN_HEIGHT - 50.0f) continue;
        float alpha = std::clamp(wp.life / std::max(0.01f, wp.maxLife) * 1.4f, 0.0f, 1.0f);
        int fontSize = static_cast<int>(16.0f * wp.scale);
        UIHelper::DrawCenteredOutlinedText(wp.text.c_str(), static_cast<int>(vx), static_cast<int>(vy),
                                           fontSize, ColorAlpha(wp.color, alpha), ColorAlpha(Palette::INK, alpha), 2);
    }
}

void AdventureScene::DrawPlayingHUD(const InputManager& input) const {
    // Top-Left Back to Stage Map pill
    Rectangle mapBtn{18.0f, 14.0f, 152.0f, 34.0f};
    UIHelper::DrawGlossyRect(mapBtn, input.IsMouseHovered(mapBtn) ? Color{198, 126, 68, 255} : Color{148, 92, 48, 255},
                             {96, 56, 26, 255}, {250, 214, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Peta 5 Stage", static_cast<int>(mapBtn.x + mapBtn.width * 0.5f),
                                       static_cast<int>(mapBtn.y + 8.0f), 13, WHITE, Palette::INK, 1);

    // Classic LEGO Top-Left (P1 Tupi) & Top-Right (P2 Rara) Glossy Heart + Portrait HUD!
    const auto& pls = world_.GetPlayers();
    for (int i = 0; i < 2; ++i) {
        const auto& pl = pls[i];
        Color pCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float px = (i == 0) ? 182.0f : (SCREEN_WIDTH - 282.0f);
        Rectangle card{px, 10.0f, 264.0f, 64.0f};
        UIHelper::DrawPanel(card, ColorAlpha(Palette::UI_PANEL, 0.92f), pCol, 0.28f, 2.5f);
        CharacterRenderer::DrawPortrait((i == 0) ? PlayerId::Tupi : PlayerId::Rara, {card.x + 34.0f, card.y + 32.0f}, 21.0f);
        UIHelper::DrawOutlinedText((i == 0) ? "TUPI INDY" : "RARA EXPLORER",
                                   static_cast<int>(card.x + 64.0f), static_cast<int>(card.y + 8.0f), 15, pCol, Palette::INK, 1);

        // 4 Glossy Crisp LEGO Hearts with subtle heartbeat pulse on active heart!
        for (int h = 0; h < pl.maxHearts; ++h) {
            float hx = card.x + 76.0f + static_cast<float>(h) * 30.0f;
            float hy = card.y + 41.0f;
            bool full = (h < pl.hearts);
            float pulse = (full && h == pl.hearts - 1) ? (1.0f + std::sin(elapsedTime_ * 6.0f) * 0.06f) : 1.0f;
            Color hc = full ? Color{244, 52, 68, 255} : Color{64, 68, 82, 255};
            DrawCircle(static_cast<int>(hx - 5.0f * pulse), static_cast<int>(hy - 2.0f * pulse), 7.2f * pulse, Palette::INK);
            DrawCircle(static_cast<int>(hx + 5.0f * pulse), static_cast<int>(hy - 2.0f * pulse), 7.2f * pulse, Palette::INK);
            DrawTriangle({hx - 12.0f * pulse, hy - 1.0f * pulse}, {hx, hy + 12.5f * pulse}, {hx + 12.0f * pulse, hy - 1.0f * pulse}, Palette::INK);
            DrawCircle(static_cast<int>(hx - 5.0f * pulse), static_cast<int>(hy - 2.0f * pulse), 5.3f * pulse, hc);
            DrawCircle(static_cast<int>(hx + 5.0f * pulse), static_cast<int>(hy - 2.0f * pulse), 5.3f * pulse, hc);
            DrawTriangle({hx - 9.8f * pulse, hy - 0.5f * pulse}, {hx, hy + 10.2f * pulse}, {hx + 9.8f * pulse, hy - 0.5f * pulse}, hc);
            if (full) {
                DrawCircle(static_cast<int>(hx - 5.5f), static_cast<int>(hy - 4.0f), 2.0f, ColorAlpha(WHITE, 0.72f));
            }
        }
    }

    // Center Studs Counter + Spinning Metallic LEGO Stud Coin + True Adventurer Progress Bar!
    Rectangle centerHud{SCREEN_WIDTH * 0.5f - 188.0f, 10.0f, 376.0f, 68.0f};
    UIHelper::DrawPanel(centerHud, ColorAlpha(Palette::UI_PANEL, 0.93f), Palette::UI_GOLD, 0.26f, 2.5f);

    float coinScale = 1.0f + studHudPop_ * 0.24f;
    float spinX = std::max(0.32f, std::fabs(std::cos(elapsedTime_ * 3.4f)));
    int cx = static_cast<int>(centerHud.x + 32.0f);
    int cy = static_cast<int>(centerHud.y + 24.0f);
    DrawEllipse(cx, cy, 13.5f * coinScale * spinX, 13.5f * coinScale, Palette::INK);
    DrawEllipse(cx, cy, 10.8f * coinScale * spinX, 10.8f * coinScale, Palette::UI_GOLD);
    DrawEllipse(cx, cy, 5.5f * coinScale * spinX, 5.5f * coinScale, {255, 244, 168, 255});

    char studTxt[64];
    std::snprintf(studTxt, sizeof(studTxt), "%d STUDS", world_.GetStudsTotal());
    UIHelper::DrawOutlinedText(studTxt, static_cast<int>(centerHud.x + 54.0f), static_cast<int>(centerHud.y + 12.0f),
                               20, Palette::UI_GOLD, Palette::INK, 2);

    const char* artTxt = world_.GetArtifact().collected ? "ARTEFAK: 1/1!" : "ARTEFAK: 0/1";
    UIHelper::DrawOutlinedText(artTxt, static_cast<int>(centerHud.x + centerHud.width - 118.0f),
                               static_cast<int>(centerHud.y + 16.0f), 13,
                               world_.GetArtifact().collected ? Palette::UI_GREEN : Palette::UI_MUTED, Palette::INK, 1);

    float advFrac = std::clamp(static_cast<float>(world_.GetStudsTotal()) / static_cast<float>(world_.GetTrueAdventurerTarget()), 0.0f, 1.0f);
    UIHelper::DrawProgressBar({centerHud.x + 16.0f, centerHud.y + 42.0f, centerHud.width - 32.0f, 18.0f},
                              advFrac, world_.IsTrueAdventurer() ? Palette::UI_GOLD : Color{62, 188, 248, 255},
                              {26, 34, 48, 255}, Palette::UI_GOLD,
                              world_.IsTrueAdventurer() ? "PETUALANG SEJATI 100%!" : "PETUALANG SEJATI");

    // Stage 5 Boss HP Bar!
    const auto& boss = world_.GetBoss();
    if (boss.enabled && boss.state != adventure::BossState::Defeated) {
        Rectangle bossBar{SCREEN_WIDTH * 0.5f - 224.0f, 82.0f, 448.0f, 38.0f};
        UIHelper::DrawPanel(bossBar, ColorAlpha({46, 18, 26, 255}, 0.94f), {252, 124, 62, 255}, 0.36f, 2.5f);
        UIHelper::DrawOutlinedText("BOSS: GOLEM BERHALA LEGO", static_cast<int>(bossBar.x + 18.0f),
                                   static_cast<int>(bossBar.y + 10.0f), 15, Palette::UI_GOLD, Palette::INK, 1);
        for (int h = 0; h < boss.maxHp; ++h) {
            float hx = bossBar.x + bossBar.width - 114.0f + static_cast<float>(h) * 36.0f;
            float hy = bossBar.y + 19.0f;
            bool alive = (h < boss.hp);
            Color hc = alive ? Color{252, 62, 72, 255} : Color{64, 52, 58, 255};
            DrawCircle(static_cast<int>(hx), static_cast<int>(hy), 11.5f, Palette::INK);
            DrawCircle(static_cast<int>(hx), static_cast<int>(hy), 9.0f, hc);
            if (alive) {
                DrawCircle(static_cast<int>(hx - 2.5f), static_cast<int>(hy - 2.5f), 2.8f, ColorAlpha(WHITE, 0.7f));
            }
        }
    }

    // Floating 3D->2D Build Progress Bars above active unlocked BuildProjects!
    float scaleX = static_cast<float>(SCREEN_WIDTH) / static_cast<float>(std::max(1, GetScreenWidth()));
    float scaleY = static_cast<float>(SCREEN_HEIGHT) / static_cast<float>(std::max(1, GetScreenHeight()));
    for (const auto& b : world_.GetBuilds()) {
        if (!b.unlocked || b.completed) continue;
        Vector2 sp = GetWorldToScreen({b.pos.x, b.pos.y + 2.25f, b.pos.z}, cam_);
        float vx = sp.x * scaleX;
        float vy = sp.y * scaleY;
        if (vx > 40.0f && vx < SCREEN_WIDTH - 40.0f && vy > 70.0f && vy < SCREEN_HEIGHT - 80.0f) {
            Rectangle pr{vx - 112.0f, vy - 26.0f, 224.0f, 44.0f};
            bool coop2x = b.beingBuiltByP1 && b.beingBuiltByP2;
            UIHelper::DrawPanel(pr, ColorAlpha(Palette::UI_PANEL, 0.92f),
                                coop2x ? Palette::UI_GREEN : Palette::UI_GOLD, 0.35f, 2.2f);
            UIHelper::DrawCenteredOutlinedText(b.label.c_str(), static_cast<int>(vx), static_cast<int>(pr.y + 4.0f),
                                               11, Palette::UI_GOLD, Palette::INK, 1);
            UIHelper::DrawProgressBar({pr.x + 10.0f, pr.y + 20.0f, pr.width - 20.0f, 16.0f},
                                      b.progress, coop2x ? Palette::UI_GREEN : Color{76, 198, 252, 255},
                                      {26, 34, 48, 255}, WHITE,
                                      coop2x ? "RAKIT 2x CEPAT!" : "TAHAN G / L / [Kotak]");
        }
    }

    // Contextual World-Space Action Prompt Pills when near Mechanisms!
    for (const auto& m : world_.GetMechanisms()) {
        if (!m.active || m.activated) continue;
        bool nearPlayer = false;
        for (int i = 0; i < 2; ++i) {
            float dx = pls[i].pos.x - m.pos.x;
            float dz = pls[i].pos.z - m.pos.z;
            if (std::sqrt(dx * dx + dz * dz) <= m.radius + 1.8f) nearPlayer = true;
        }
        if (!nearPlayer) continue;
        Vector2 sp = GetWorldToScreen({m.pos.x, m.pos.y + 2.75f, m.pos.z}, cam_);
        float vx = sp.x * scaleX;
        float vy = sp.y * scaleY;
        if (vx > 60.0f && vx < SCREEN_WIDTH - 60.0f && vy > 76.0f && vy < SCREEN_HEIGHT - 84.0f) {
            Rectangle pill{vx - 96.0f, vy - 16.0f, 192.0f, 28.0f};
            UIHelper::DrawPanel(pill, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.45f, 1.8f);
            UIHelper::DrawCenteredOutlinedText(m.label.c_str(), static_cast<int>(vx), static_cast<int>(pill.y + 7.0f),
                                               11, Palette::UI_GOLD, Palette::INK, 1);
        }
    }

    // Dynamic Event Callout Banner (kept clear of Boss Golem head in Stage 5)
    if (bannerTimer_ > 0.0f && !activeBanner_.empty() && (!boss.enabled || boss.state == adventure::BossState::Defeated)) {
        Rectangle ban{SCREEN_WIDTH * 0.5f - 310.0f, 88.0f, 620.0f, 44.0f};
        UIHelper::DrawPanel(ban, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.42f, 2.6f);
        UIHelper::DrawCenteredOutlinedText(activeBanner_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(ban.y + 11.0f),
                                           18, Palette::UI_GOLD, Palette::INK, 2);
    }

    // Bottom Objective & Controls Strip
    Rectangle foot{SCREEN_WIDTH * 0.5f - 516.0f, SCREEN_HEIGHT - 64.0f, 1032.0f, 52.0f};
    UIHelper::DrawPanel(foot, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.35f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(world_.GetObjectiveText().c_str(), SCREEN_WIDTH / 2, SCREEN_HEIGHT - 56,
                                       15, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText("Aksi 1 (F/K/[X]): Pukul/Ketapel  |  Tahan Aksi 2 (G/L/[Kotak]): Rakit Bricks / Cambuk / Kunci Pas  |  Lompat: Space/RShift/[Segitiga]",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 33, 12, {214, 230, 246, 255});
}

void AdventureScene::DrawStageCompleteOverlay(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 295.0f, 136.0f, 590.0f, 448.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.10f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GOLD, 0.10f, 3.2f);

    bool isFinal = (world_.GetStage() == adventure::StageId::BossAltar);
    UIHelper::DrawTrophyIcon({modal.x + 56.0f, modal.y + 44.0f}, 1.0f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, modal.y + 44.0f}, 1.0f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText(isFinal ? "EKSPEDISI LEGO 5 STAGE TAMAT!!" : "STAGE EKSPEDISI SELESAI!!",
                                       SCREEN_WIDTH / 2, static_cast<int>(modal.y + 24.0f), 26, Palette::UI_GOLD, Palette::INK, 2);

    UIHelper::DrawCenteredText(adventure::AdventureWorld::GetStageName(world_.GetStage()),
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + 66.0f), 17, Palette::UI_GREEN);

    char sumBuf[128];
    std::snprintf(sumBuf, sizeof(sumBuf), "Total Studs: %d  |  Artefak Harta: %s  |  %s",
                  world_.GetStudsTotal(),
                  world_.GetArtifact().collected ? "TERKUMPUL!" : "Belum",
                  world_.IsTrueAdventurer() ? "TRUE ADVENTURER!" : "Selesai!");
    UIHelper::DrawCenteredOutlinedText(sumBuf, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 112.0f),
                                       16, WHITE, Palette::INK, 1);

    if (isFinal) {
        UIHelper::DrawCenteredOutlinedText("TROFI #7 TERBUKA! Hadiah: Topi Fedora Indy & Safari Pita!",
                                           SCREEN_WIDTH / 2, static_cast<int>(modal.y + 152.0f), 15, Palette::UI_AMBER, Palette::INK, 1);
    } else {
        UIHelper::DrawCenteredText("Stage berikutnya sudah terbuka & progres otomatis tersimpan!",
                                   SCREEN_WIDTH / 2, static_cast<int>(modal.y + 152.0f), 14, Palette::UI_MUTED);
    }

    const char* labels[3] = {
        isFinal ? "KEMBALI KE TAMAN BERMAIN" : "LANJUT STAGE BERIKUTNYA",
        "BUKA PETA 5 STAGE",
        "KEMBALI KE TAMAN BERMAIN"
    };
    const Color accents[3] = {Palette::UI_GREEN, {68, 178, 248, 255}, Palette::TUPI_PRIMARY};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 68.0f, modal.y + 236.0f + static_cast<float>(i) * 64.0f, modal.width - 136.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, labels[i], completeSelection_ == i, accents[i], elapsedTime_);
    }
}

} // namespace trp
