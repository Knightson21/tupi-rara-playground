#pragma once

#include "core/Constants.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/labirin/LabirinLogic.hpp"
#include "raylib.h"
#include <string>
#include <vector>

namespace trp {

class LabirinScene : public Scene {
public:
    LabirinScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return true; }
    bool CanPauseNow() const override { return phase_ == LabirinPhase::Playing && !sim_.IsAllCleared(); }

    void QuickStartLevel(int levelIndex);

private:
    enum class LabirinPhase {
        LevelSelect,
        Playing
    };

    void StartLevel(int levelIndex);
    void UpdateLevelSelect(const InputManager& input, SceneManager& manager);
    void ProcessEvents();
    void UpdateVictoryMenu(const InputManager& input, SceneManager& manager);

    void DrawLevelSelect(const InputManager& input) const;
    void DrawDungeonBackground() const;
    void DrawConduitWires() const;
    void DrawSolids() const;
    void DrawMovingPlatforms() const;
    void DrawMechanismsAndButtons() const;
    void DrawSpringsAndLevers() const;
    void DrawSpikes() const;
    void DrawCrates() const;
    void DrawKeyStarAndExit() const;
    void DrawPlayers() const;
    void DrawHUD(const InputManager& input) const;
    void DrawVictoryOverlay() const;

    LabirinPhase phase_ = LabirinPhase::LevelSelect;
    int selectedLevel_ = 0;
    float selectGuard_ = 0.0f;

    labirin::LabirinSimulation sim_;
    ParticleSystem particles_;

    float visualTime_ = 0.0f;
    float restartFlash_ = 0.0f;
    float bannerTimer_ = 0.0f;
    std::string bannerText_;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int victorySelection_ = 0; // 0 = Pilih Level, 1 = Main Dari Level 1, 2 = Kembali ke Playground
};

} // namespace trp
