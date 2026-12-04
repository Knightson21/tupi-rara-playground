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
    bool CanPauseNow() const override { return !sim_.IsAllCleared(); }

private:
    void ProcessEvents();
    void UpdateVictoryMenu(const InputManager& input, SceneManager& manager);

    void DrawDungeonBackground() const;
    void DrawConduitWires() const;
    void DrawSolids() const;
    void DrawMechanismsAndButtons() const;
    void DrawSpikes() const;
    void DrawCrates() const;
    void DrawKeyAndExit() const;
    void DrawPlayers() const;
    void DrawHUD(const InputManager& input) const;
    void DrawVictoryOverlay() const;

    labirin::LabirinSimulation sim_;
    ParticleSystem particles_;

    float visualTime_ = 0.0f;
    float restartFlash_ = 0.0f;
    float bannerTimer_ = 0.0f;
    std::string bannerText_;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int victorySelection_ = 0; // 0 = Main Lagi, 1 = Kembali ke Playground
};

} // namespace trp
