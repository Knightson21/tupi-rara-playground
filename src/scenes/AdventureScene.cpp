#include "scenes/AdventureScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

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

Vector3 ToRayVec(adventure::Vec3 v) {
    return {v.x, v.y, v.z};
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
    unitCube_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCyl_ = LoadModelFromMesh(GenMeshCylinder(0.5f, 1.0f, 18));
    unitSphere_ = LoadModelFromMesh(GenMeshSphere(0.5f, 18, 14));
    if (pbr_.IsReady()) {
        unitCube_.materials[0].shader = pbr_.GetShader();
        unitCyl_.materials[0].shader = pbr_.GetShader();
        unitSphere_.materials[0].shader = pbr_.GetShader();
    }
    assetsLoaded_ = true;
}

void AdventureScene::Unload3DAssets() {
    if (!assetsLoaded_) return;
    UnloadModel(unitCube_);
    UnloadModel(unitCyl_);
    UnloadModel(unitSphere_);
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
    } else if (stage == adventure::StageId::BoulderTrap) {
        // Trigger boulder rolling live for dramatic visual showcase!
        adventure::AdventureCommand p1{}, p2{};
        std::vector<adventure::AdventureEvent> evs;
        for (int f = 0; f < 95; ++f) {
            p1.moveX = 1.0f;
            p2.moveX = 1.0f;
            world_.Step(1.0f / 60.0f, p1, p2, evs);
        }
        activeBanner_ = "AWAS! BATU RAKSASA GELINDING! LARI & RAKIT PENAHAN!";
        bannerTimer_ = 2.0f;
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
    particles_.Clear();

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

void AdventureScene::ProcessEvents(const std::vector<adventure::AdventureEvent>& events) {
    for (const auto& ev : events) {
        switch (ev.sfx) {
            case adventure::AdventureSfx::BrickBreak:    AudioManager::PlaySfx(SfxType::BrickBreak); screenShake_ = 4.5f; break;
            case adventure::AdventureSfx::BrickClick:    AudioManager::PlaySfx(SfxType::BrickClick); break;
            case adventure::AdventureSfx::BuildComplete: AudioManager::PlaySfx(SfxType::BuildComplete); screenShake_ = 3.5f; break;
            case adventure::AdventureSfx::StudPickup:    AudioManager::PlaySfx(SfxType::StudPickup); break;
            case adventure::AdventureSfx::WhipCrack:     AudioManager::PlaySfx(SfxType::WhipCrack); break;
            case adventure::AdventureSfx::Jump:          AudioManager::PlaySfx(SfxType::Hop); break;
            case adventure::AdventureSfx::EnemyHit:      AudioManager::PlaySfx(SfxType::FightHitLight); break;
            case adventure::AdventureSfx::PlayerHurt:    AudioManager::PlaySfx(SfxType::HeroHurt); screenShake_ = 5.0f; break;
            case adventure::AdventureSfx::BoulderRumble: AudioManager::PlaySfx(SfxType::BarnImpact); screenShake_ = 8.0f; break;
            case adventure::AdventureSfx::BossRoar:      AudioManager::PlaySfx(SfxType::FightHitHeavy); screenShake_ = 6.0f; break;
            case adventure::AdventureSfx::BossStun:      AudioManager::PlaySfx(SfxType::FightWallSplat); screenShake_ = 9.0f; break;
            case adventure::AdventureSfx::ArtifactFound: AudioManager::PlaySfx(SfxType::KeyChime); break;
            case adventure::AdventureSfx::StageClear:
            case adventure::AdventureSfx::GateOpened:
                AudioManager::PlaySfx(SfxType::MatchVictory);
                screenShake_ = 6.0f;
                particles_.EmitBurst({SCREEN_WIDTH * 0.5f, 220.0f}, Palette::UI_GOLD, 36, 80.0f, 280.0f, 4.5f, 9.5f, 0.9f, ParticleShape::Star);
                break;
            default: break;
        }
        if (!ev.banner.empty()) {
            activeBanner_ = ev.banner;
            bannerTimer_ = 2.6f;
        }
    }
}

void AdventureScene::UpdateCamera(float dt) {
    const auto& pls = world_.GetPlayers();
    float targetX = (pls[0].pos.x + pls[1].pos.x) * 0.5f;
    float targetZ = (pls[0].pos.z + pls[1].pos.z) * 0.5f;
    float dist = std::sqrt((pls[0].pos.x - pls[1].pos.x) * (pls[0].pos.x - pls[1].pos.x) +
                           (pls[0].pos.z - pls[1].pos.z) * (pls[0].pos.z - pls[1].pos.z));

    if (world_.GetStage() == adventure::StageId::BossAltar) {
        // Frame both heroes AND the entire towering Boss Idol Golem cleanly below top HUD!
        targetX = targetX * 0.35f;
        targetZ = targetZ * 0.25f - 0.15f;
    } else {
        targetX = std::clamp(targetX, world_.GetWorldMinX() + 4.8f, world_.GetWorldMaxX() - 4.8f);
        targetZ = std::clamp(targetZ, -1.6f, 1.6f);
    }

    float lerp = std::min(1.0f, dt * 5.2f);
    camFocus_.x += (targetX - camFocus_.x) * lerp;
    camFocus_.y = (world_.GetStage() == adventure::StageId::BossAltar) ? 1.55f : 0.75f;
    camFocus_.z += (targetZ - camFocus_.z) * lerp;

    float zoomOut = std::clamp((dist - 5.5f) * 0.48f, 0.0f, 4.2f);
    if (world_.GetStage() == adventure::StageId::BossAltar) zoomOut = 4.6f;

    float shakeX = (screenShake_ > 0.05f) ? std::sin(elapsedTime_ * 64.0f) * screenShake_ * 0.03f : 0.0f;
    float shakeY = (screenShake_ > 0.05f) ? std::cos(elapsedTime_ * 52.0f) * screenShake_ * 0.025f : 0.0f;

    cam_.target = {camFocus_.x + shakeX, camFocus_.y + shakeY, camFocus_.z};
    cam_.position = {camFocus_.x + shakeX, 9.8f + zoomOut * 0.55f + shakeY, camFocus_.z + 13.4f + zoomOut};
}

void AdventureScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    particles_.Update(dt);
    if (inputGuard_ > 0.0f) inputGuard_ = std::max(0.0f, inputGuard_ - dt);
    if (bannerTimer_ > 0.0f) bannerTimer_ = std::max(0.0f, bannerTimer_ - dt);
    if (screenShake_ > 0.0f) screenShake_ = std::max(0.0f, screenShake_ - dt * 22.0f);

    if (phase_ == AdventurePhase::StageMap) {
        if (inputGuard_ > 0.0f) return;

        Rectangle backMenu{20.0f, 16.0f, 168.0f, 40.0f};
        Rectangle skipHub{SCREEN_WIDTH - 244.0f, 16.0f, 224.0f, 40.0f};
        if (input.IsAnyCancelPressed() || input.IsMouseClicked(backMenu)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            manager.RequestSceneChange(SceneType::MainMenu);
            return;
        }
        if (input.IsMouseClicked(skipHub)) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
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

        // 5 Expedition Stage Cards
        const float cardW = 224.0f;
        const float cardH = 326.0f;
        const float gap = 20.0f;
        const float startX = SCREEN_WIDTH * 0.5f - (cardW * 5.0f + gap * 4.0f) * 0.5f;
        const float startY = 178.0f;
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
            // Allow playing any unlocked stage (and always Stage 1!)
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
        // Clickable top-left "Peta Stage" button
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
// 3D LEGO BRICKS PBR RENDERING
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

void AdventureScene::DrawBrick(Vector3 center, float sx, float sy, float sz, Color col, int studsX, int studsZ, float rotYDeg) const {
    // Classic glossy ABS plastic LEGO brick body + embossed top cylinder studs!
    rlPushMatrix();
    rlTranslatef(center.x, center.y, center.z);
    if (std::fabs(rotYDeg) > 0.01f) rlRotatef(rotYDeg, 0.0f, 1.0f, 0.0f);

    DrawModelEx(unitCube_, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f, {sx, sy, sz}, col);

    if (studsX > 0 && studsZ > 0) {
        float stepX = sx / static_cast<float>(studsX);
        float stepZ = sz / static_cast<float>(studsZ);
        float studR = std::min(stepX, stepZ) * 0.28f;
        float studH = std::min(0.14f, sy * 0.25f);
        for (int ix = 0; ix < studsX; ++ix) {
            for (int iz = 0; iz < studsZ; ++iz) {
                float ox = -sx * 0.5f + stepX * (static_cast<float>(ix) + 0.5f);
                float oz = -sz * 0.5f + stepZ * (static_cast<float>(iz) + 0.5f);
                DrawModelEx(unitCyl_, {ox, sy * 0.5f, oz}, {0.0f, 1.0f, 0.0f}, 0.0f, {studR * 2.0f, studH, studR * 2.0f}, col);
            }
        }
    }
    rlPopMatrix();
}

void AdventureScene::DrawMinifig(const adventure::LegoPlayer& pl) const {
    if (pl.respawnTimer > 0.0f) return;
    if (pl.invulnTimer > 0.0f && static_cast<int>(elapsedTime_ * 18.0f) % 2 == 0) return;

    bool isTupi = (pl.id == 0);
    float yawDeg = std::atan2(pl.facingX, pl.facingZ) * RAD2DEG;
    bool moving = (pl.walkPhase > 0.0f);
    float stride = moving ? std::sin(pl.walkPhase) * 0.22f : 0.0f;
    float buildBounce = (pl.buildingProjectId >= 0) ? std::fabs(std::sin(elapsedTime_ * 14.0f)) * 0.14f : 0.0f;
    float armSwing = (pl.attackTimer > 0.0f) ? 1.15f : (pl.buildingProjectId >= 0 ? std::sin(elapsedTime_ * 16.0f) * 0.55f : stride);

    // Glossy LEGO ABS plastic material!
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.22f, 0.05f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    // Contact shadow disc
    DrawCylinder({pl.pos.x, 0.03f, pl.pos.z}, 0.52f, 0.52f, 0.02f, 16, ColorAlpha(Palette::INK, 0.35f));

    rlPushMatrix();
    rlTranslatef(pl.pos.x, pl.pos.y + buildBounce, pl.pos.z);
    rlRotatef(yawDeg, 0.0f, 1.0f, 0.0f);

    Color furCol = isTupi ? Color{242, 134, 42, 255} : Color{248, 136, 186, 255};
    Color torsoCol = isTupi ? Color{118, 72, 42, 255} : Color{236, 98, 152, 255}; // Indy leather jacket vs Explorer vest
    Color shirtCol = isTupi ? Color{236, 218, 184, 255} : Color{252, 242, 248, 255};
    Color legCol = isTupi ? Color{92, 68, 48, 255} : Color{68, 86, 128, 255};

    // Articulated LEGO Blocky Legs + Hip Brick
    DrawBoxLit({-0.19f, 0.24f, stride * 0.55f},  {0.26f, 0.48f, 0.30f}, legCol);
    DrawBoxLit({ 0.19f, 0.24f, -stride * 0.55f}, {0.26f, 0.48f, 0.30f}, legCol);
    DrawBoxLit({0.0f, 0.52f, 0.0f}, {0.62f, 0.14f, 0.34f}, {62, 44, 30, 255}); // Explorer belt

    // Classic LEGO Minifigure Torso Block + Satchel Strap / Explorer Scarf
    DrawBoxLit({0.0f, 0.88f, 0.0f}, {0.64f, 0.62f, 0.36f}, torsoCol);
    DrawBoxLit({0.0f, 0.88f, 0.185f}, {0.26f, 0.50f, 0.04f}, shirtCol);
    if (isTupi) {
        // Indy Satchel Strap & blocky LEGO Fox Tail behind!
        DrawBoxLit({0.0f, 0.88f, 0.195f}, {0.10f, 0.58f, 0.05f}, {68, 42, 24, 255}, 25.0f);
        DrawBrick({0.0f, 0.62f, -0.34f}, 0.26f, 0.26f, 0.44f, furCol, 1, 2);
        DrawBoxLit({0.0f, 0.66f, -0.54f}, {0.24f, 0.24f, 0.14f}, {252, 244, 224, 255});
    } else {
        // Explorer Mint Scarf & Brick Mini Backpack behind!
        DrawBoxLit({0.0f, 1.15f, 0.0f}, {0.58f, 0.12f, 0.40f}, {86, 218, 178, 255});
        DrawBrick({0.0f, 0.86f, -0.28f}, 0.46f, 0.44f, 0.22f, {196, 152, 92, 255}, 2, 1);
    }

    // Articulated LEGO Arms + C-Grip Hands + Indy Whip / Mechanic Wrench!
    DrawBoxLit({-0.44f, 0.88f, -armSwing * 0.25f}, {0.20f, 0.48f, 0.22f}, torsoCol);
    DrawSphereLit({-0.44f, 0.60f, -armSwing * 0.28f}, 0.12f, furCol);

    DrawBoxLit({ 0.44f, 0.88f + armSwing * 0.18f, armSwing * 0.35f}, {0.20f, 0.48f, 0.22f}, torsoCol);
    Vector3 rHand{0.44f, 0.62f + armSwing * 0.22f, 0.14f + armSwing * 0.42f};
    DrawSphereLit(rHand, 0.12f, furCol);

    if (isTupi) {
        // Coiled Indy Leather Whip in hand!
        DrawBoxLit({rHand.x, rHand.y, rHand.z + 0.18f}, {0.10f, 0.10f, 0.38f}, {98, 56, 28, 255});
    } else {
        // Gleaming Silver LEGO Wrench in Rara's hand!
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.20f, 0.90f));
        DrawBoxLit({rHand.x, rHand.y + 0.10f, rHand.z + 0.24f}, {0.10f, 0.10f, 0.52f}, {198, 210, 224, 255});
        DrawBoxLit({rHand.x, rHand.y + 0.10f, rHand.z + 0.48f}, {0.24f, 0.10f, 0.16f}, {198, 210, 224, 255});
        pbr_.SetMaterial(legoPlastic);
    }

    // Iconic Cylindrical LEGO Minifigure Head + Top Stud!
    DrawCylLit({0.0f, 1.22f, 0.0f}, 0.31f, 0.52f, furCol);
    DrawCylLit({0.0f, 1.74f, 0.0f}, 0.15f, 0.12f, furCol);
    // Expressive LEGO Printed Eyes & Snout
    DrawSphereLit({-0.12f, 1.50f, 0.28f}, 0.065f, {24, 28, 36, 255});
    DrawSphereLit({ 0.12f, 1.50f, 0.28f}, 0.065f, {24, 28, 36, 255});
    DrawSphereLit({-0.10f, 1.52f, 0.32f}, 0.025f, WHITE);
    DrawSphereLit({ 0.14f, 1.52f, 0.32f}, 0.025f, WHITE);
    DrawBoxLit({0.0f, 1.38f, 0.29f}, {0.18f, 0.09f, 0.08f}, {252, 238, 216, 255});

    // Character-specific LEGO Ears + Adventurer Hats!
    if (isTupi) {
        // Fox ears peeking out from iconic LEGO Indy Fedora!
        DrawBoxLit({-0.28f, 1.76f, 0.0f}, {0.16f, 0.26f, 0.12f}, furCol, -18.0f);
        DrawBoxLit({ 0.28f, 1.76f, 0.0f}, {0.16f, 0.26f, 0.12f}, furCol,  18.0f);
        // Classic LEGO Indy Fedora Hat!
        DrawCylLit({0.0f, 1.74f, 0.0f}, 0.50f, 0.07f, {118, 76, 42, 255});
        DrawCylLit({0.0f, 1.80f, 0.0f}, 0.32f, 0.24f, {138, 92, 54, 255});
        DrawCylLit({0.0f, 1.81f, 0.0f}, 0.33f, 0.07f, {58, 36, 22, 255});
    } else {
        // Tall LEGO Bunny Ears + Explorer Safari Hat & Mint Bow!
        DrawCylLit({0.0f, 1.73f, 0.0f}, 0.48f, 0.07f, {226, 192, 138, 255});
        DrawCylLit({0.0f, 1.79f, 0.0f}, 0.31f, 0.19f, {242, 212, 162, 255});
        DrawCylLit({0.0f, 1.80f, 0.0f}, 0.32f, 0.06f, Palette::RARA_PRIMARY);
        DrawBoxLit({-0.16f, 2.08f, 0.0f}, {0.13f, 0.38f, 0.12f}, furCol);
        DrawBoxLit({ 0.16f, 2.08f, 0.0f}, {0.13f, 0.38f, 0.12f}, furCol);
        DrawBoxLit({ 0.22f, 1.88f, 0.18f}, {0.18f, 0.12f, 0.10f}, {86, 224, 178, 255});
    }

    rlPopMatrix();

    // Extended Indy Whip Lash in world space when whipping!
    if (isTupi && pl.whipTimer > 0.0f) {
        Vector3 start{pl.pos.x, pl.pos.y + 0.9f, pl.pos.z};
        Vector3 end = ToRayVec(pl.whipTip);
        end.y += 0.6f;
        for (int s = 0; s <= 10; ++s) {
            float t = static_cast<float>(s) / 10.0f;
            Vector3 p{
                start.x + (end.x - start.x) * t,
                start.y + (end.y - start.y) * t + std::sin(t * kPi) * 0.55f,
                start.z + (end.z - start.z) * t
            };
            DrawSphereLit(p, 0.08f, {118, 68, 32, 255});
        }
    }
}

void AdventureScene::DrawEnvironment3D() const {
    auto st = world_.GetStage();
    float minX = world_.GetWorldMinX();
    float maxX = world_.GetWorldMaxX();
    float cMin = world_.GetChasmMinX();
    float cMax = world_.GetChasmMaxX();

    Color floorCol = {196, 172, 128, 255};
    Color wallCol  = {156, 138, 108, 255};
    if (st == adventure::StageId::JungleTemple) {
        floorCol = {112, 186, 86, 255};
        wallCol = {144, 146, 132, 255};
    } else if (st == adventure::StageId::BoulderTrap) {
        floorCol = {188, 148, 92, 255};
        wallCol = {138, 102, 64, 255};
    } else if (st == adventure::StageId::ChasmRuins) {
        floorCol = {154, 152, 146, 255};
        wallCol = {118, 122, 132, 255};
    } else if (st == adventure::StageId::TreasureVault) {
        floorCol = {206, 176, 108, 255};
        wallCol = {166, 126, 62, 255};
    } else {
        floorCol = {178, 162, 132, 255};
        wallCol = {146, 124, 96, 255};
    }

    pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.34f, 0.04f, 0.0f, 0.0f});

    // Main LEGO Baseplate Floor Tiles (with gap for chasm!)
    float zHalf = (st == adventure::StageId::BossAltar) ? 7.2f : 5.4f;
    for (float x = minX - 2.0f; x <= maxX + 2.0f; x += 2.0f) {
        if (x + 0.9f > cMin && x - 0.9f < cMax) {
            // Glossy studded LEGO water bricks!
            pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.14f, 0.12f, 0.0f, 0.0f});
            Color waterCol = (st == adventure::StageId::JungleTemple) ? Color{44, 168, 244, 255} : Color{62, 98, 152, 255};
            DrawBrick({x, -2.35f, 0.0f}, 2.0f, 0.50f, zHalf * 2.0f, waterCol, 2, 5);
            // Shimmering white LEGO foam tile accents
            float foamZ = std::sin(elapsedTime_ * 2.4f + x) * 2.4f;
            DrawBoxLit({x, -2.02f, foamZ}, {0.8f, 0.08f, 0.55f}, {228, 246, 255, 255});
            pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.34f, 0.04f, 0.0f, 0.0f});
            continue;
        }
        DrawBrick({x, -0.45f, 0.0f}, 2.0f, 0.90f, zHalf * 2.0f, floorCol, 2, 5);
    }

    // Solid elevated platforms & built LEGO bridges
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
        DrawBrick(c, s.x, s.y, s.z, BrickColorByIdx(plat.colorIndex), std::max(2, static_cast<int>(s.x)), std::max(2, static_cast<int>(s.z)));
    }

    // Back Temple Brick Wall + Torch Sconces + Jungle Trees!
    float wallZ = -zHalf - 0.8f;
    for (float x = minX - 2.0f; x <= maxX + 2.0f; x += 3.0f) {
        DrawBrick({x, 1.8f, wallZ}, 3.0f, 3.6f, 1.4f, wallCol, 2, 1);
        if (static_cast<int>(std::fabs(x)) % 6 == 0) {
            // LEGO Torch Brazier with flickering glowing brick flame!
            DrawBrick({x, 2.2f, wallZ + 0.9f}, 0.55f, 0.9f, 0.55f, {88, 72, 62, 255}, 1, 1);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
            float flicker = 0.28f + std::sin(elapsedTime_ * 14.0f + x) * 0.06f;
            DrawSphereLit({x, 2.9f, wallZ + 0.9f}, flicker, {255, 186, 48, 255});
            pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.34f, 0.04f, 0.0f, 0.0f});
        }
    }

    // Stage 1: LEGO Jungle Palm / Brick Trees along north border
    if (st == adventure::StageId::JungleTemple) {
        const float treeXs[5] = {-8.5f, -2.5f, 7.5f, 15.5f, 19.5f};
        for (float tx : treeXs) {
            DrawBrick({tx, 1.5f, wallZ + 1.2f}, 0.65f, 3.0f, 0.65f, {138, 86, 46, 255}, 1, 1);
            DrawBrick({tx, 3.4f, wallZ + 1.2f}, 2.4f, 0.7f, 2.4f, {64, 184, 72, 255}, 3, 3);
            DrawBrick({tx, 4.1f, wallZ + 1.2f}, 1.6f, 0.6f, 1.6f, {92, 206, 84, 255}, 2, 2);
        }
    }

    // Temple Exit Archway for Stages 1-4
    if (st != adventure::StageId::BossAltar) {
        Vector3 ep = ToRayVec(world_.GetExitPos());
        Color gateCol = world_.IsExitOpen() ? Color{246, 204, 62, 255} : Color{128, 122, 114, 255};
        DrawBrick({ep.x, 1.8f, ep.z - 2.0f}, 1.2f, 3.6f, 1.2f, gateCol, 2, 2);
        DrawBrick({ep.x, 1.8f, ep.z + 2.0f}, 1.2f, 3.6f, 1.2f, gateCol, 2, 2);
        DrawBrick({ep.x, 3.8f, ep.z}, 1.4f, 0.9f, 5.4f, gateCol, 2, 4);
        if (world_.IsExitOpen()) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.0f));
            DrawBoxLit({ep.x + 0.3f, 1.7f, ep.z}, {0.25f, 3.2f, 2.8f}, {116, 246, 178, 255});
        } else {
            DrawBrick({ep.x, 1.7f, ep.z}, 0.6f, 3.2f, 2.8f, {96, 86, 76, 255}, 1, 3);
        }
    }
}

void AdventureScene::DrawPropsAndMechanisms3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.24f, 0.05f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    for (const auto& prop : world_.GetProps()) {
        if (!prop.alive) continue;
        Vector3 p = ToRayVec(prop.pos);
        Color col = BrickColorByIdx(prop.colorIndex);
        if (prop.kind == adventure::PropKind::Crate) {
            DrawBrick({p.x, p.y + 0.60f, p.z}, 1.25f, 1.20f, 1.25f, col, 2, 2);
        } else if (prop.kind == adventure::PropKind::Bush) {
            DrawBrick({p.x, p.y + 0.45f, p.z}, 1.45f, 0.90f, 1.45f, {64, 186, 74, 255}, 2, 2);
            DrawBrick({p.x, p.y + 1.05f, p.z}, 0.95f, 0.50f, 0.95f, {98, 212, 86, 255}, 2, 2);
        } else if (prop.kind == adventure::PropKind::TempleUrn) {
            DrawCylLit({p.x, p.y, p.z}, 0.52f, 1.15f, col);
            DrawCylLit({p.x, p.y + 1.15f, p.z}, 0.38f, 0.22f, {246, 198, 62, 255});
        } else if (prop.kind == adventure::PropKind::CrackedPillar) {
            DrawBrick({p.x, p.y + 1.1f, p.z}, 1.2f, 2.2f, 1.2f, {164, 158, 148, 255}, 2, 2);
        } else {
            // Treasure Chest!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.22f, 0.85f));
            DrawBrick({p.x, p.y + 0.55f, p.z}, 1.45f, 1.10f, 1.05f, {246, 198, 52, 255}, 2, 2);
            pbr_.SetMaterial(legoPlastic);
        }
    }

    for (const auto& m : world_.GetMechanisms()) {
        if (!m.active) continue;
        Vector3 p = ToRayVec(m.pos);
        if (m.kind == adventure::MechKind::WhipRing) {
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
            DrawBrick({p.x, 1.1f, p.z}, 0.7f, 2.2f, 0.7f, m.activated ? Color{86, 224, 128, 255} : Color{252, 186, 42, 255}, 1, 1);
            DrawSphereLit({p.x, 2.4f, p.z}, 0.42f, m.activated ? Color{86, 224, 128, 255} : Color{255, 224, 62, 255});
        } else if (m.kind == adventure::MechKind::WrenchPanel) {
            pbr_.SetMaterial(legoPlastic);
            DrawBrick({p.x, 0.85f, p.z}, 1.3f, 1.7f, 0.8f, m.activated ? Color{72, 214, 126, 255} : Color{62, 168, 246, 255}, 2, 1);
            DrawCylLit({p.x, 1.7f, p.z}, 0.42f, 0.25f, Palette::UI_GOLD);
        } else if (m.kind == adventure::MechKind::GlyphTablet) {
            pbr_.SetMaterial(legoPlastic);
            DrawBrick({p.x, 1.25f, p.z}, 1.6f, 2.5f, 0.55f, {168, 152, 126, 255}, 2, 1);
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.8f));
            Color gCol = m.activated ? Color{88, 248, 148, 255} : Color{86, 206, 255, 255};
            DrawBoxLit({p.x - 0.35f, 1.55f, p.z + 0.30f}, {0.26f, 0.26f, 0.08f}, gCol);
            DrawBoxLit({p.x,         1.55f, p.z + 0.30f}, {0.26f, 0.26f, 0.08f}, Palette::UI_GOLD);
            DrawBoxLit({p.x + 0.35f, 1.55f, p.z + 0.30f}, {0.26f, 0.26f, 0.08f}, Palette::RARA_PRIMARY);
        } else if (m.kind == adventure::MechKind::SlingshotTarget) {
            if (!m.activated) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.9f));
                DrawSphereLit(p, 0.65f, {246, 56, 68, 255});
                DrawSphereLit({p.x, p.y, p.z + 0.25f}, 0.35f, WHITE);
            }
        } else if (m.kind == adventure::MechKind::GoldenIdol) {
            DrawBrick({p.x, 0.6f, p.z}, 1.3f, 1.2f, 1.3f, {146, 138, 126, 255}, 2, 2);
            if (!m.activated) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
                float bob = std::sin(elapsedTime_ * 4.5f) * 0.14f;
                DrawCylLit({p.x, 1.35f + bob, p.z}, 0.38f, 0.95f, {255, 214, 52, 255});
                DrawSphereLit({p.x, 2.45f + bob, p.z}, 0.36f, {255, 224, 72, 255});
            }
        } else if (m.kind == adventure::MechKind::TwinPlateA || m.kind == adventure::MechKind::TwinPlateB) {
            pbr_.SetMaterial(legoPlastic);
            Color c = m.activated ? Color{76, 226, 122, 255} : Color{242, 92, 76, 255};
            DrawBrick({p.x, 0.10f, p.z}, 1.7f, 0.20f, 1.7f, c, 2, 2);
        }
        pbr_.SetMaterial(legoPlastic);
    }

    // Secret Golden Artifact Relic
    const auto& art = world_.GetArtifact();
    if (art.unlocked && !art.collected) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
        Vector3 ap = ToRayVec(art.pos);
        ap.y += std::sin(elapsedTime_ * 4.2f) * 0.18f;
        DrawBrick(ap, 0.85f, 0.85f, 0.85f, {255, 216, 48, 255}, 2, 2, elapsedTime_ * 95.0f);
        pbr_.SetMaterial(legoPlastic);
    }
}

void AdventureScene::DrawBuilds3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.22f, 0.05f, 0.0f, 0.0f};

    for (const auto& b : world_.GetBuilds()) {
        if (!b.unlocked) continue;
        Vector3 p = ToRayVec(b.pos);

        if (!b.completed) {
            // Iconic Bouncing Bricks 3D pile + animated bricks flying into assembled silhouette!
            pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(1.6f));
            DrawCylinder({p.x, 0.05f, p.z}, b.radius * 0.85f, b.radius * 0.85f, 0.04f, 24,
                         ColorAlpha((b.beingBuiltByP1 || b.beingBuiltByP2) ? Palette::UI_GREEN : Palette::UI_GOLD, 0.42f));

            pbr_.SetMaterial(legoPlastic);
            int totalBricks = 7;
            int snappedBricks = static_cast<int>(b.progress * static_cast<float>(totalBricks));
            for (int k = 0; k < totalBricks; ++k) {
                float phase = elapsedTime_ * 7.5f + static_cast<float>(k) * 1.1f;
                float hop = std::fabs(std::sin(phase)) * ((b.beingBuiltByP1 || b.beingBuiltByP2) ? 0.65f : 0.34f);
                float ang = static_cast<float>(k) * (2.0f * kPi / static_cast<float>(totalBricks));
                Vector3 pilePos{p.x + std::cos(ang) * 0.95f, 0.24f + hop, p.z + std::sin(ang) * 0.85f};
                Vector3 builtPos{p.x + (static_cast<float>(k % 3) - 1.0f) * 0.65f, 0.35f + static_cast<float>(k / 3) * 0.55f, p.z};

                if (k < snappedBricks) {
                    DrawBrick(builtPos, 0.85f, 0.48f, 0.65f, BrickColorByIdx(k), 2, 1);
                } else {
                    DrawBrick(pilePos, 0.72f, 0.38f, 0.46f, BrickColorByIdx(k), 2, 1, elapsedTime_ * 45.0f + static_cast<float>(k) * 30.0f);
                }
            }
        } else {
            // Completed LEGO Structure!
            pbr_.SetMaterial(legoPlastic);
            if (b.kind == adventure::BuildKind::StoneBarricade) {
                DrawBrick({p.x, 1.3f, p.z}, 1.4f, 2.6f, 5.2f, {158, 152, 142, 255}, 2, 5);
                DrawBrick({p.x, 2.8f, p.z}, 1.6f, 0.55f, 5.4f, Palette::UI_GOLD, 2, 5);
            } else if (b.kind == adventure::BuildKind::GoldenKey) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
                DrawBrick({p.x, 1.1f, p.z}, 2.4f, 0.55f, 0.55f, {255, 212, 46, 255}, 3, 1);
                DrawCylLit({p.x - 1.2f, 0.85f, p.z}, 0.65f, 0.55f, {255, 212, 46, 255});
            } else if (b.kind == adventure::BuildKind::BossCatapult) {
                DrawBrick({p.x, 0.45f, p.z}, 2.2f, 0.90f, 1.8f, {154, 96, 48, 255}, 3, 2);
                DrawBrick({p.x, 1.35f, p.z - 0.3f}, 0.55f, 1.4f, 1.8f, {246, 178, 48, 255}, 1, 2);
            } else if (b.kind == adventure::BuildKind::BossWhipCrane) {
                DrawBrick({p.x, 1.8f, p.z}, 0.8f, 3.6f, 0.8f, {168, 112, 52, 255}, 1, 1);
                DrawBrick({p.x - 1.2f, 3.4f, p.z}, 2.8f, 0.55f, 0.7f, {246, 198, 48, 255}, 3, 1);
            } else if (b.kind == adventure::BuildKind::BossSunCannon) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
                DrawBrick({p.x, 0.65f, p.z}, 2.4f, 1.3f, 2.0f, {246, 198, 48, 255}, 3, 2);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
                DrawCylLit({p.x, 1.3f, p.z - 0.6f}, 0.55f, 1.2f, {255, 232, 86, 255});
            } else if (b.kind == adventure::BuildKind::PlaygroundGate) {
                // GRAND TUPI & RARA PLAYGROUND GATE!
                DrawBrick({p.x - 3.0f, 2.3f, p.z}, 1.4f, 4.6f, 1.4f, Palette::TUPI_PRIMARY, 2, 2);
                DrawBrick({p.x + 3.0f, 2.3f, p.z}, 1.4f, 4.6f, 1.4f, Palette::RARA_PRIMARY, 2, 2);
                DrawBrick({p.x, 4.9f, p.z}, 7.8f, 1.2f, 1.6f, Palette::UI_GOLD, 6, 2);
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.2f));
                DrawBoxLit({p.x, 2.2f, p.z}, {4.6f, 4.0f, 0.35f}, {116, 248, 198, 255});
            }
        }
    }
}

void AdventureScene::DrawEnemiesAndBoss3D() const {
    duel::PBRMaterialParams legoPlastic{duel::PBRMaterialType::Standard, 0.24f, 0.05f, 0.0f, 0.0f};
    pbr_.SetMaterial(legoPlastic);

    // Stage 2: Giant Rolling LEGO Boulder!
    const auto& bld = world_.GetBoulder();
    if (bld.enabled && !bld.destroyed) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetStone(0.75f));
        rlPushMatrix();
        rlTranslatef(bld.pos.x, bld.pos.y, bld.pos.z);
        rlRotatef(-bld.rotAngle, 0.0f, 0.0f, 1.0f);
        DrawSphereLit({0.0f, 0.0f, 0.0f}, bld.radius, {146, 136, 122, 255});
        // Embossed LEGO boulder brick studs!
        for (int a = 0; a < 6; ++a) {
            float rad = static_cast<float>(a) * (kPi / 3.0f);
            DrawBoxLit({std::cos(rad) * (bld.radius - 0.1f), std::sin(rad) * (bld.radius - 0.1f), 0.0f},
                       {0.7f, 0.7f, 1.2f}, {122, 114, 102, 255});
        }
        rlPopMatrix();
        pbr_.SetMaterial(legoPlastic);
    }

    // Brick Slimes & Shielded Temple Guards
    for (const auto& en : world_.GetEnemies()) {
        if (!en.alive) continue;
        Vector3 p = ToRayVec(en.pos);
        float hop = (en.kind == adventure::EnemyKind::BrickSlime) ? std::fabs(std::sin(en.hopPhase)) * 0.38f : 0.0f;
        Color c = (en.hitFlash > 0.0f) ? WHITE
                  : ((en.kind == adventure::EnemyKind::BrickSlime) ? Color{86, 212, 82, 255} : Color{186, 62, 54, 255});
        if (en.kind == adventure::EnemyKind::BrickSlime) {
            DrawBrick({p.x, p.y + 0.45f + hop, p.z}, 1.05f, 0.85f, 1.05f, c, 2, 2);
            DrawSphereLit({p.x - 0.22f, p.y + 0.62f + hop, p.z + 0.52f}, 0.10f, {24, 28, 36, 255});
            DrawSphereLit({p.x + 0.22f, p.y + 0.62f + hop, p.z + 0.52f}, 0.10f, {24, 28, 36, 255});
        } else {
            // LEGO Temple Guard Minifig with Golden Shield!
            DrawBrick({p.x, p.y + 0.9f, p.z}, 0.85f, 1.4f, 0.55f, c, 2, 1);
            DrawCylLit({p.x, p.y + 1.6f, p.z}, 0.34f, 0.50f, {236, 198, 72, 255});
            if (en.shielded) {
                pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.18f, 0.92f));
                DrawBrick({p.x + en.dir * 0.58f, p.y + 0.95f, p.z + 0.32f}, 0.28f, 1.25f, 0.95f, {252, 206, 54, 255}, 1, 2);
                pbr_.SetMaterial(legoPlastic);
            }
        }
    }

    // Stage 5: TOWERING 3D LEGO IDOL GOLEM BOSS!
    const auto& boss = world_.GetBoss();
    if (boss.enabled && boss.state != adventure::BossState::Defeated) {
        Vector3 bp = ToRayVec(boss.pos);
        float breathe = std::sin(elapsedTime_ * 3.8f) * 0.14f;
        float slamOffset = (boss.state == adventure::BossState::TelegraphSmash) ? 0.65f
                           : ((boss.state == adventure::BossState::Stunned) ? -0.55f : 0.0f);
        Color bodyCol = (boss.hitFlash > 0.0f) ? WHITE
                        : ((boss.state == adventure::BossState::Stunned) ? Color{152, 168, 192, 255} : Color{144, 128, 102, 255});
        Color goldCol = {252, 204, 48, 255};

        // Massive LEGO Stone Legs & Torso
        DrawBrick({bp.x - 1.15f, 0.85f, bp.z}, 1.3f, 1.7f, 1.4f, bodyCol, 2, 2);
        DrawBrick({bp.x + 1.15f, 0.85f, bp.z}, 1.3f, 1.7f, 1.4f, bodyCol, 2, 2);
        DrawBrick({bp.x, 2.55f + breathe + slamOffset * 0.4f, bp.z}, 3.6f, 2.2f, 2.2f, bodyCol, 4, 2);

        // Golden Chest Idol Crest
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.16f, 0.94f));
        DrawBrick({bp.x, 2.55f + breathe + slamOffset * 0.4f, bp.z + 1.18f}, 1.8f, 1.2f, 0.35f, goldCol, 2, 1);

        // Giant Articulated Stone Fists
        pbr_.SetMaterial(legoPlastic);
        float fistY = 1.65f + slamOffset * 1.4f + std::sin(elapsedTime_ * 4.5f) * 0.25f;
        DrawBrick({bp.x - 2.55f, fistY, bp.z + 0.55f}, 1.35f, 1.45f, 1.35f, bodyCol, 2, 2);
        DrawBrick({bp.x + 2.55f, fistY, bp.z + 0.55f}, 1.35f, 1.45f, 1.35f, bodyCol, 2, 2);

        // Towering Carved LEGO Idol Head + Glowing Eyes!
        DrawBrick({bp.x, 4.35f + breathe + slamOffset * 0.5f, bp.z}, 2.4f, 1.7f, 2.0f, bodyCol, 3, 2);
        DrawBrick({bp.x, 5.40f + breathe + slamOffset * 0.5f, bp.z}, 2.8f, 0.55f, 2.2f, goldCol, 4, 2);
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.4f));
        Color eyeCol = (boss.state == adventure::BossState::Stunned) ? Color{86, 224, 255, 255} : Color{255, 72, 56, 255};
        DrawBoxLit({bp.x - 0.55f, 4.45f + breathe + slamOffset * 0.5f, bp.z + 1.05f}, {0.48f, 0.32f, 0.14f}, eyeCol);
        DrawBoxLit({bp.x + 0.55f, 4.45f + breathe + slamOffset * 0.5f, bp.z + 1.05f}, {0.48f, 0.32f, 0.14f}, eyeCol);

        // Dizzy Golden LEGO Stars orbiting head when Stunned!
        if (boss.state == adventure::BossState::Stunned) {
            for (int s = 0; s < 4; ++s) {
                float ang = elapsedTime_ * 5.0f + static_cast<float>(s) * (kPi * 0.5f);
                DrawSphereLit({bp.x + std::cos(ang) * 1.8f, 5.95f, bp.z + std::sin(ang) * 1.4f}, 0.24f, Palette::UI_GOLD);
            }
        }

        // Expanding Golden Shockwave Ring!
        if (boss.shockwaveActive) {
            for (int seg = 0; seg < 28; ++seg) {
                float ang = static_cast<float>(seg) * (2.0f * kPi / 28.0f);
                DrawSphereLit({bp.x + std::cos(ang) * boss.shockwaveRadius, 0.25f, bp.z + std::sin(ang) * boss.shockwaveRadius},
                              0.26f, {255, 196, 52, 255});
            }
        }
    }

    // Active Projectiles (Rara slingshot & Boss thrown LEGO boulders)
    for (const auto& pr : world_.GetProjectiles()) {
        pbr_.SetMaterial(duel::DuelPBRRenderer::PresetEmissive(2.0f));
        DrawSphereLit(ToRayVec(pr.pos), (pr.owner == -1) ? 0.58f : 0.22f,
                      (pr.owner == -1) ? Color{198, 128, 62, 255} : Palette::RARA_PRIMARY);
    }
}

void AdventureScene::DrawStudsAndDebris3D() const {
    // Gleaming Metallic LEGO Studs!
    pbr_.SetMaterial(duel::DuelPBRRenderer::PresetMetal(0.14f, 0.96f));
    for (const auto& s : world_.GetStuds()) {
        if (s.collected) continue;
        Color c = {206, 214, 226, 255}; // Silver 10
        if (s.value >= 10000) c = {196, 86, 248, 255};      // Purple 10,000
        else if (s.value >= 1000) c = {56, 168, 252, 255};  // Blue 1,000
        else if (s.value >= 100) c = {255, 212, 48, 255};   // Gold 100

        rlPushMatrix();
        rlTranslatef(s.pos.x, s.pos.y + std::sin(elapsedTime_ * 5.0f + s.pos.x) * 0.08f, s.pos.z);
        rlRotatef(elapsedTime_ * 140.0f + s.pos.x * 30.0f, 0.0f, 1.0f, 0.0f);
        DrawModelEx(unitCyl_, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 90.0f, {0.42f, 0.16f, 0.42f}, c);
        rlPopMatrix();
    }

    // Bursting 3D LEGO Brick Debris
    pbr_.SetMaterial(duel::PBRMaterialParams{duel::PBRMaterialType::Standard, 0.24f, 0.05f, 0.0f, 0.0f});
    for (const auto& d : world_.GetDebris()) {
        DrawBrick(ToRayVec(d.pos), 0.36f, 0.24f, 0.24f, BrickColorByIdx(d.colorIndex), 2, 1, d.rotY);
    }
}

void AdventureScene::Draw3D(const InputManager& input) const {
    (void)input;
    if (!assetsLoaded_) return;

    // Warm Indiana Jones golden-adventure sky gradient backdrop
    auto st = world_.GetStage();
    Color skyTop = (st == adventure::StageId::JungleTemple) ? Color{68, 178, 246, 255}
                   : ((st == adventure::StageId::BossAltar) ? Color{88, 52, 118, 255} : Color{56, 48, 68, 255});
    Color skyBot = (st == adventure::StageId::JungleTemple) ? Color{212, 242, 255, 255}
                   : ((st == adventure::StageId::BossAltar) ? Color{236, 138, 72, 255} : Color{148, 108, 76, 255});
    DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(), skyTop, skyBot);

    duel::StageLightingRig rig = duel::DuelPBRRenderer::GetNeutralStudioRig();
    rig.keyDir = {0.42f, 0.82f, 0.38f};
    rig.keyColor = {2.55f, 2.36f, 2.02f};
    rig.rimColor = {0.95f, 1.30f, 1.75f};
    pbr_.BeginStage(cam_, rig);
    pbr_.SetTime(elapsedTime_);
    pbr_.SetShadowPass(false);

    BeginMode3D(cam_);
    DrawEnvironment3D();
    DrawPropsAndMechanisms3D();
    DrawBuilds3D();
    DrawEnemiesAndBoss3D();
    DrawMinifig(world_.GetPlayers()[0]);
    DrawMinifig(world_.GetPlayers()[1]);
    DrawStudsAndDebris3D();
    EndMode3D();
}

// ============================================================================
// 2D STAGE MAP, LEGO HUD & OVERLAYS
// ============================================================================
void AdventureScene::Draw(const InputManager& input) const {
    if (phase_ == AdventurePhase::StageMap) {
        DrawStageMap(input);
        return;
    }

    DrawPlayingHUD(input);
    particles_.Draw();

    if (phase_ == AdventurePhase::StageComplete) {
        DrawStageCompleteOverlay(input);
    }
}

void AdventureScene::DrawStageMap(const InputManager& input) const {
    // Parchment Indiana Jones Treasure Expedition Map backdrop!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {236, 212, 162, 255}, {198, 162, 108, 255});

    // Subtle antique map border & dotted expedition trail connecting the 5 Stages
    DrawRectangleLinesEx({14.0f, 14.0f, SCREEN_WIDTH - 28.0f, SCREEN_HEIGHT - 28.0f}, 4.0f, {126, 84, 42, 255});
    for (int i = 0; i < 42; ++i) {
        float x = 110.0f + static_cast<float>(i) * 26.0f;
        float y = 340.0f + std::sin(static_cast<float>(i) * 0.45f) * 32.0f;
        DrawCircle(static_cast<int>(x), static_cast<int>(y), 4.5f, ColorAlpha({188, 52, 42, 255}, 0.55f));
    }

    // Top Navigation Buttons
    Rectangle backMenu{20.0f, 16.0f, 168.0f, 40.0f};
    UIHelper::DrawGlossyRect(backMenu, input.IsMouseHovered(backMenu) ? Color{198, 126, 68, 255} : Color{148, 92, 48, 255},
                             {96, 56, 26, 255}, {250, 214, 152, 240}, 0.42f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< MENU UTAMA", static_cast<int>(backMenu.x + backMenu.width * 0.5f),
                                       static_cast<int>(backMenu.y + 11.0f), 14, WHITE, Palette::INK, 1);

    Rectangle skipHub{SCREEN_WIDTH - 244.0f, 16.0f, 224.0f, 40.0f};
    UIHelper::DrawGlossyRect(skipHub, input.IsMouseHovered(skipHub) ? Color{86, 198, 124, 255} : Color{56, 158, 94, 255},
                             {34, 108, 62, 255}, Palette::UI_GOLD, 0.42f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("LANGSUNG KE TAMAN >", static_cast<int>(skipHub.x + skipHub.width * 0.5f),
                                       static_cast<int>(skipHub.y + 11.0f), 14, WHITE, Palette::INK, 1);

    // Header Title Plaque
    Rectangle header{SCREEN_WIDTH * 0.5f - 344.0f, 16.0f, 688.0f, 118.0f};
    UIHelper::DrawWoodBanner(header, 0.20f);
    UIHelper::DrawCenteredOutlinedText("EKSPEDISI GERBANG LEGO (3D BRICKS)", SCREEN_WIDTH / 2, 28, 28, Palette::UI_GOLD, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText("Petualangan 5 Stage ala Indiana Jones untuk Membuka Tupi & Rara Playground!",
                                       SCREEN_WIDTH / 2, 66, 14, {255, 240, 206, 255}, Palette::INK, 1);

    const auto& save = SaveManager::Get();
    int artCount = 0;
    for (int i = 0; i < adventure::kStageCount; ++i) {
        if ((save.adventureArtifactsMask & (1u << i)) != 0u) ++artCount;
    }
    char progBuf[96];
    std::snprintf(progBuf, sizeof(progBuf), "Stage Terbuka: %d / 5   |   Artefak Harta: %d / 5   |   Rekor Studs: %d",
                  save.adventureUnlockedStage, artCount, save.adventureBestStuds);
    UIHelper::DrawCenteredOutlinedText(progBuf, SCREEN_WIDTH / 2, 96, 14, Palette::UI_GREEN, Palette::INK, 1);

    // 5 Illustrated Expedition Stage Cards
    const float cardW = 224.0f;
    const float cardH = 326.0f;
    const float gap = 20.0f;
    const float startX = SCREEN_WIDTH * 0.5f - (cardW * 5.0f + gap * 4.0f) * 0.5f;
    const float startY = 178.0f;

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

        DrawRectangleRounded({r.x + 5.0f, startY + 10.0f, r.width, r.height}, 0.14f, 8, ColorAlpha(Palette::INK, 0.26f));
        UIHelper::DrawPanel(r, unlocked ? Color{44, 52, 68, 245} : Color{36, 38, 46, 232},
                            sel ? Palette::UI_GOLD : (unlocked ? stageColors[i] : Color{96, 98, 108, 255}), 0.14f, sel ? 3.8f : 2.2f);

        // Top Stage Emblem
        Rectangle artBox{r.x + 12.0f, r.y + 12.0f, r.width - 24.0f, 118.0f};
        UIHelper::DrawGlossyRect(artBox, unlocked ? stageColors[i] : Color{72, 76, 86, 255},
                                 {32, 38, 48, 255}, Palette::INK, 0.16f, 2.0f);
        char stNum[16];
        std::snprintf(stNum, sizeof(stNum), "STAGE %d", i + 1);
        UIHelper::DrawCenteredOutlinedText(stNum, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(artBox.y + 18.0f),
                                           22, Palette::UI_GOLD, Palette::INK, 2);
        UIHelper::DrawCenteredOutlinedText(unlocked ? (cleared ? "TAMAT!" : "SIAP MAIN") : "TERKUNCI",
                                           static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(artBox.y + 56.0f),
                                           16, cleared ? Palette::UI_GREEN : (unlocked ? WHITE : Palette::UI_MUTED), Palette::INK, 1);
        UIHelper::DrawCenteredText(hasArt ? "Artefak Emas: ADA!" : "Artefak: Belum",
                                   static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(artBox.y + 88.0f),
                                   12, hasArt ? Palette::UI_GOLD : Color{216, 224, 236, 220});

        UIHelper::DrawCenteredOutlinedText(shortNames[i], static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 146.0f), 17, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
        UIHelper::DrawCenteredText(roleTips[i], static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 178.0f), 12, {206, 224, 242, 255});

        if (i == 4) {
            UIHelper::DrawCenteredOutlinedText("HADIAH: GERBANG TAMAN", static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(r.y + 206.0f), 11, Palette::UI_AMBER, Palette::INK, 1);
        }

        Rectangle playBtn{r.x + 18.0f, r.y + r.height - 56.0f, r.width - 36.0f, 40.0f};
        UIHelper::DrawMenuButton(playBtn, unlocked ? (sel ? "BERANGKAT!" : "PILIH") : "TERKUNCI",
                                 sel && unlocked, unlocked ? stageColors[i] : Color{86, 92, 104, 255}, elapsedTime_);
    }

    // Bottom Role Legend for Tupi "Indy" & Rara "Explorer"
    Rectangle roleBar{SCREEN_WIDTH * 0.5f - 540.0f, SCREEN_HEIGHT - 134.0f, 1080.0f, 106.0f};
    UIHelper::DrawPanel(roleBar, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.22f, 2.4f);

    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {roleBar.x + 56.0f, roleBar.y + 53.0f}, 30.0f);
    UIHelper::DrawOutlinedText("TUPI 'INDY' (P1)", static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 16.0f), 18, Palette::TUPI_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("WASD | F/[X] Pukul | G/[Kotak] Rakit & CAMBUK | Space Lompat",
                             static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 44.0f), 12, WHITE);
    UIHelper::DrawTextSmooth("Peran: Tarik kait emas, ayun jurang, & lucuti perisai penjaga!",
                             static_cast<int>(roleBar.x + 98.0f), static_cast<int>(roleBar.y + 68.0f), 12, Palette::UI_GOLD);

    CharacterRenderer::DrawPortrait(PlayerId::Rara, {roleBar.x + 566.0f, roleBar.y + 53.0f}, 30.0f);
    UIHelper::DrawOutlinedText("RARA 'EXPLORER' (P2)", static_cast<int>(roleBar.x + 608.0f), static_cast<int>(roleBar.y + 16.0f), 18, Palette::RARA_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("Panah | K/[X] Pukul/Ketapel | L/[Kotak] Rakit & KUNCI PAS | RShift Lompat",
                             static_cast<int>(roleBar.x + 608.0f), static_cast<int>(roleBar.y + 44.0f), 12, WHITE);
    UIHelper::DrawTextSmooth("Peran: Perbaiki mesin, baca prasasti, tembak target & lompat tinggi!",
                             static_cast<int>(roleBar.x + 608.0f), static_cast<int>(roleBar.y + 68.0f), 12, Palette::UI_GREEN);
}

void AdventureScene::DrawPlayingHUD(const InputManager& input) const {
    // Top-Left Back to Stage Map pill
    Rectangle mapBtn{18.0f, 14.0f, 152.0f, 34.0f};
    UIHelper::DrawGlossyRect(mapBtn, input.IsMouseHovered(mapBtn) ? Color{198, 126, 68, 255} : Color{148, 92, 48, 255},
                             {96, 56, 26, 255}, {250, 214, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Peta 5 Stage", static_cast<int>(mapBtn.x + mapBtn.width * 0.5f),
                                       static_cast<int>(mapBtn.y + 8.0f), 13, WHITE, Palette::INK, 1);

    // Classic LEGO Top-Left (P1 Tupi) & Top-Right (P2 Rara) Heart + Portrait HUD!
    const auto& pls = world_.GetPlayers();
    for (int i = 0; i < 2; ++i) {
        const auto& pl = pls[i];
        Color pCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float px = (i == 0) ? 182.0f : (SCREEN_WIDTH - 282.0f);
        Rectangle card{px, 10.0f, 264.0f, 64.0f};
        UIHelper::DrawPanel(card, ColorAlpha(Palette::UI_PANEL, 0.90f), pCol, 0.28f, 2.4f);
        CharacterRenderer::DrawPortrait((i == 0) ? PlayerId::Tupi : PlayerId::Rara, {card.x + 34.0f, card.y + 32.0f}, 21.0f);
        UIHelper::DrawOutlinedText((i == 0) ? "TUPI INDY" : "RARA EXPLORER",
                                   static_cast<int>(card.x + 64.0f), static_cast<int>(card.y + 8.0f), 15, pCol, Palette::INK, 1);
        // 4 Classic Crisp LEGO Hearts (CCW triangle winding!)
        for (int h = 0; h < pl.maxHearts; ++h) {
            float hx = card.x + 76.0f + static_cast<float>(h) * 30.0f;
            float hy = card.y + 40.0f;
            Color hc = (h < pl.hearts) ? Color{244, 54, 68, 255} : Color{68, 72, 86, 255};
            DrawCircle(static_cast<int>(hx - 5.0f), static_cast<int>(hy - 2.0f), 7.0f, Palette::INK);
            DrawCircle(static_cast<int>(hx + 5.0f), static_cast<int>(hy - 2.0f), 7.0f, Palette::INK);
            DrawTriangle({hx - 12.0f, hy - 1.0f}, {hx, hy + 12.5f}, {hx + 12.0f, hy - 1.0f}, Palette::INK);
            DrawCircle(static_cast<int>(hx - 5.0f), static_cast<int>(hy - 2.0f), 5.2f, hc);
            DrawCircle(static_cast<int>(hx + 5.0f), static_cast<int>(hy - 2.0f), 5.2f, hc);
            DrawTriangle({hx - 9.8f, hy - 0.5f}, {hx, hy + 10.2f}, {hx + 9.8f, hy - 0.5f}, hc);
        }
    }

    // Center Studs Counter + True Adventurer Progress Bar!
    Rectangle centerHud{SCREEN_WIDTH * 0.5f - 184.0f, 10.0f, 368.0f, 68.0f};
    UIHelper::DrawPanel(centerHud, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.26f, 2.4f);

    // Golden LEGO Stud Coin Icon
    DrawCircle(static_cast<int>(centerHud.x + 32.0f), static_cast<int>(centerHud.y + 24.0f), 13.0f, Palette::INK);
    DrawCircle(static_cast<int>(centerHud.x + 32.0f), static_cast<int>(centerHud.y + 24.0f), 10.5f, Palette::UI_GOLD);
    DrawCircle(static_cast<int>(centerHud.x + 32.0f), static_cast<int>(centerHud.y + 24.0f), 5.5f, {255, 240, 152, 255});

    char studTxt[64];
    std::snprintf(studTxt, sizeof(studTxt), "%d STUDS", world_.GetStudsTotal());
    UIHelper::DrawOutlinedText(studTxt, static_cast<int>(centerHud.x + 54.0f), static_cast<int>(centerHud.y + 13.0f),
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
        Rectangle bossBar{SCREEN_WIDTH * 0.5f - 216.0f, 82.0f, 432.0f, 36.0f};
        UIHelper::DrawPanel(bossBar, ColorAlpha({46, 22, 28, 255}, 0.92f), {252, 118, 72, 255}, 0.35f, 2.4f);
        UIHelper::DrawOutlinedText("BOSS: GOLEM BERHALA LEGO", static_cast<int>(bossBar.x + 16.0f),
                                   static_cast<int>(bossBar.y + 9.0f), 15, Palette::UI_GOLD, Palette::INK, 1);
        for (int h = 0; h < boss.maxHp; ++h) {
            float hx = bossBar.x + bossBar.width - 110.0f + static_cast<float>(h) * 34.0f;
            float hy = bossBar.y + 18.0f;
            Color hc = (h < boss.hp) ? Color{248, 62, 72, 255} : Color{64, 54, 58, 255};
            DrawCircle(static_cast<int>(hx), static_cast<int>(hy), 10.5f, Palette::INK);
            DrawCircle(static_cast<int>(hx), static_cast<int>(hy), 8.2f, hc);
        }
    }

    // Floating 3D->2D Build Progress Bars above active unlocked BuildProjects!
    for (const auto& b : world_.GetBuilds()) {
        if (!b.unlocked || b.completed) continue;
        Vector3 worldPos{b.pos.x, b.pos.y + 2.0f, b.pos.z};
        Vector2 sp = GetWorldToScreen(worldPos, cam_);
        // Convert backbuffer coords to virtual 1280x720 coords
        float vx = sp.x * (static_cast<float>(SCREEN_WIDTH) / static_cast<float>(std::max(1, GetScreenWidth())));
        float vy = sp.y * (static_cast<float>(SCREEN_HEIGHT) / static_cast<float>(std::max(1, GetScreenHeight())));
        if (vx > 40.0f && vx < SCREEN_WIDTH - 40.0f && vy > 70.0f && vy < SCREEN_HEIGHT - 80.0f) {
            Rectangle pr{vx - 110.0f, vy - 26.0f, 220.0f, 44.0f};
            bool coop2x = b.beingBuiltByP1 && b.beingBuiltByP2;
            UIHelper::DrawPanel(pr, ColorAlpha(Palette::UI_PANEL, 0.90f),
                                coop2x ? Palette::UI_GREEN : Palette::UI_GOLD, 0.35f, 2.0f);
            UIHelper::DrawCenteredOutlinedText(b.label.c_str(), static_cast<int>(vx), static_cast<int>(pr.y + 4.0f),
                                               11, Palette::UI_GOLD, Palette::INK, 1);
            UIHelper::DrawProgressBar({pr.x + 10.0f, pr.y + 20.0f, pr.width - 20.0f, 16.0f},
                                      b.progress, coop2x ? Palette::UI_GREEN : Color{76, 198, 252, 255},
                                      {26, 34, 48, 255}, WHITE,
                                      coop2x ? "RAKIT 2x CEPAT!" : "TAHAN G / L / [Kotak]");
        }
    }

    // Dynamic Event Callout Banner (kept clear of Boss Golem head in Stage 5)
    if (bannerTimer_ > 0.0f && !activeBanner_.empty() && (!boss.enabled || boss.state == adventure::BossState::Defeated)) {
        Rectangle ban{SCREEN_WIDTH * 0.5f - 310.0f, 90.0f, 620.0f, 44.0f};
        UIHelper::DrawPanel(ban, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.42f, 2.6f);
        UIHelper::DrawCenteredOutlinedText(activeBanner_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(ban.y + 11.0f),
                                           18, Palette::UI_GOLD, Palette::INK, 2);
    }

    // Bottom Objective & Controls Strip
    Rectangle foot{SCREEN_WIDTH * 0.5f - 510.0f, SCREEN_HEIGHT - 64.0f, 1020.0f, 52.0f};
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
    UIHelper::DrawCenteredOutlinedText(isFinal ? "GERBANG PLAYGROUND TERBUKA!!" : "STAGE EKSPEDISI SELESAI!!",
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
        isFinal ? "MASUK KE TUPI & RARA PLAYGROUND!" : "LANJUT STAGE BERIKUTNYA",
        "BUKA PETA 5 STAGE",
        "LANGSUNG KE TAMAN BERMAIN"
    };
    const Color accents[3] = {Palette::UI_GREEN, {68, 178, 248, 255}, Palette::TUPI_PRIMARY};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 68.0f, modal.y + 236.0f + static_cast<float>(i) * 64.0f, modal.width - 136.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, labels[i], completeSelection_ == i, accents[i], elapsedTime_);
    }
}

} // namespace trp
