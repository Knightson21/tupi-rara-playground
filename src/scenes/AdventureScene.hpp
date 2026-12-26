#pragma once

#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/adventure/AdventureLogic.hpp"
#include "games/adventure/AdventureVfx.hpp"
#include "games/duel/DuelPBR.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp {

class AdventureScene : public Scene {
public:
    AdventureScene();
    ~AdventureScene() override;

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;

    bool Uses3D() const override { return phase_ != AdventurePhase::StageMap; }
    void Draw3D(const InputManager& input) const override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return phase_ == AdventurePhase::Playing; }

    // Automated showcase / CLI visual QA helpers
    void QuickStartStage(adventure::StageId stage, bool bossShowcase = false);
    void QuickOpenMap();

private:
    enum class AdventurePhase {
        StageMap = 0,
        Playing,
        StageComplete
    };

    void Ensure3DAssetsLoaded();
    void Unload3DAssets();

    adventure::AdventureCommand BuildCommand(int pIdx, const PlayerInputState& st) const;
    void StartStage(adventure::StageId stage);
    void RecordStageProgress();
    void ProcessEvents(const std::vector<adventure::AdventureEvent>& events);
    void UpdateCamera(float dt);
    void UpdateAnimationsAndVfx(float dt);

    // 3D VFX spawners
    float NextVfxRand01();
    void SpawnVfxBurst(Vector3 origin, Color col, int count, float minSpd, float maxSpd,
                       float minSize, float maxSize, float life, adventure::VfxShape shape,
                       bool emissive = true, float gravity = 11.0f);
    void SpawnVfxRing(Vector3 origin, Color col, float startR, float maxR, float thickness, float life);
    void SpawnWorldPopup(Vector3 pos, const std::string& text, Color col, float scale = 1.0f);
    void SeedStageShowcaseVfx();

    // 3D LEGO Bricks PBR primitive helpers (implemented in AdventureRender3D.cpp)
    void DrawBrick(Vector3 center, float sx, float sy, float sz, Color col, int studsX = 2, int studsZ = 2, float rotYDeg = 0.0f) const;
    void DrawBoxLit(Vector3 center, Vector3 size, Color col, float rotYDeg = 0.0f) const;
    void DrawCylLit(Vector3 baseCenter, float radius, float height, Color col) const;
    void DrawSphereLit(Vector3 center, float radius, Color col) const;
    void DrawConeLit(Vector3 baseCenter, float radius, float height, Color col) const;
    void DrawTorusLit(Vector3 center, float scale, Color col, float pitchDeg = 90.0f, float yawDeg = 0.0f) const;
    void DrawSlimRing3D(Vector3 center, float radius, float tubeWidth, float height, Color col, int segments = 32, float pitchDeg = 0.0f, float yawDeg = 0.0f) const;
    void DrawHemiLit(Vector3 baseCenter, float radius, float heightScale, Color col) const;
    void DrawContactShadow(Vector3 pos, float rx, float rz, float alpha = 0.36f) const;
    void DrawTorchBrazier3D(Vector3 basePos, float scale, Color innerCol, Color outerCol, float phase) const;
    void DrawPalmTree3D(Vector3 basePos, float height, float leanDeg, float phase) const;
    void DrawCrystalCluster3D(Vector3 basePos, Color col, float scale, float phase) const;

    // 3D Scene passes (implemented in AdventureRender3D.cpp)
    void DrawSkyBackdrop2D() const;
    duel::StageLightingRig BuildStageLightingRig() const;
    void DrawMinifig(const adventure::LegoPlayer& pl, const adventure::PlayerAnimState& anim) const;
    void DrawEnvironment3D() const;
    void DrawPropsAndMechanisms3D() const;
    void DrawBuilds3D() const;
    void DrawEnemiesAndBoss3D() const;
    void DrawStudsAndDebris3D() const;
    void DrawVfx3D() const;

    // 2D UI & Overlays (implemented in AdventureScene.cpp)
    void DrawStageCardDiorama(int stageIdx, Rectangle box, bool unlocked) const;
    void DrawCompassRose(Vector2 center, float radius) const;
    void DrawStageMap(const InputManager& input) const;
    void DrawPlayingHUD(const InputManager& input) const;
    void DrawWorldPopups2D() const;
    void DrawStageCompleteOverlay(const InputManager& input) const;

    AdventurePhase phase_ = AdventurePhase::StageMap;
    adventure::AdventureWorld world_{};
    duel::DuelPBRRenderer pbr_{};

    bool assetsLoaded_ = false;
    Model unitCube_{};
    Model unitCyl_{};
    Model unitSphere_{};
    Model unitCone_{};
    Model unitTorus_{};
    Model unitHemi_{};

    Camera3D cam_{};
    Vector3 camFocus_{0.0f, 0.5f, 0.0f};
    float screenShake_ = 0.0f;
    float elapsedTime_ = 0.0f;
    float inputGuard_ = 0.0f;

    int mapSelection_ = 0;
    int completeSelection_ = 0;
    bool stageProgressSaved_ = false;

    std::string activeBanner_;
    float bannerTimer_ = 0.0f;
    float studHudPop_ = 0.0f;
    int lastStudCount_ = 0;
    ParticleSystem particles_{};

    // Expressive animation & 3D VFX state
    std::array<adventure::PlayerAnimState, 2> playerAnim_{};
    std::vector<adventure::VfxParticle3D> vfxParticles_;
    std::vector<adventure::VfxRing3D> vfxRings_;
    std::vector<adventure::WorldPopup> popups_;
    uint32_t vfxRng_ = 0x91A7C3D5u;
    float ambientVfxTimer_ = 0.0f;
    float boulderDustTimer_ = 0.0f;
    Vector3 dynamicLightPos_{0.0f, 2.5f, 0.0f};
    Color dynamicLightCol_{255, 198, 86, 255};
    float dynamicLightIntensity_ = 0.0f;
};

} // namespace trp
