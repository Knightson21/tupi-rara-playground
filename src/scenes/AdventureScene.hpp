#pragma once

#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/adventure/AdventureLogic.hpp"
#include "games/duel/DuelPBR.hpp"
#include "raylib.h"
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

    // 3D LEGO Bricks PBR helpers
    void DrawBrick(Vector3 center, float sx, float sy, float sz, Color col, int studsX = 2, int studsZ = 2, float rotYDeg = 0.0f) const;
    void DrawBoxLit(Vector3 center, Vector3 size, Color col, float rotYDeg = 0.0f) const;
    void DrawCylLit(Vector3 baseCenter, float radius, float height, Color col) const;
    void DrawSphereLit(Vector3 center, float radius, Color col) const;
    void DrawMinifig(const adventure::LegoPlayer& pl) const;
    void DrawEnvironment3D() const;
    void DrawPropsAndMechanisms3D() const;
    void DrawBuilds3D() const;
    void DrawEnemiesAndBoss3D() const;
    void DrawStudsAndDebris3D() const;

    // 2D UI & Overlays
    void DrawStageMap(const InputManager& input) const;
    void DrawPlayingHUD(const InputManager& input) const;
    void DrawStageCompleteOverlay(const InputManager& input) const;

    AdventurePhase phase_ = AdventurePhase::StageMap;
    adventure::AdventureWorld world_{};
    duel::DuelPBRRenderer pbr_{};

    bool assetsLoaded_ = false;
    Model unitCube_{};
    Model unitCyl_{};
    Model unitSphere_{};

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
    ParticleSystem particles_{};
};

} // namespace trp
