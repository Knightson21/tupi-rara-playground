#pragma once

#include "core/Constants.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/benteng/BentengLogic.hpp"
#include "raylib.h"
#include <string>
#include <vector>

namespace trp {

class BentengScene : public Scene {
public:
    BentengScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return true; }
    bool CanPauseNow() const override { return sim_.GetPhase() == benteng::MatchPhase::Playing; }

private:
    struct FloatingText {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, -45.0f};
        std::string text;
        Color color = WHITE;
        int fontSize = 18;
        float life = 0.0f;
        float maxLife = 0.8f;
    };

    void ProcessSimEvents();
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawArena() const;
    void DrawFortress() const;
    void DrawExpGems() const;
    void DrawEnemies() const;
    void DrawEnemy(const benteng::EnemyEntity& e) const;
    void DrawProjectiles() const;
    void DrawHeroes() const;
    void DrawFloatingTexts() const;
    void DrawHUD(const InputManager& input) const;
    void DrawUpgradeOverlay() const;
    void DrawUpgradeIcon(benteng::UpgradeType type, Vector2 center, Color accent) const;
    void DrawEndOverlay() const;

    benteng::BentengSimulation sim_;
    ParticleSystem particles_;
    std::vector<FloatingText> floatingTexts_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float upgradeInputGuard_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    benteng::MatchPhase prevPhase_ = benteng::MatchPhase::Playing;
    int endSelection_ = 0; // 0 = Main Lagi, 1 = Kembali ke Playground
};

} // namespace trp
