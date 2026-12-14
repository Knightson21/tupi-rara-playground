#pragma once

#include "core/Constants.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/zombie/ZombieLogic.hpp"
#include "raylib.h"
#include <string>
#include <vector>

namespace trp {

class ZombieScene : public Scene {
public:
    ZombieScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return true; }
    bool CanPauseNow() const override { return sim_.GetPhase() == zombie::MatchPhase::Playing; }

    // Visual QA helper
    void QuickShowcaseDemo();

private:
    struct FloatingText {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, -48.0f};
        std::string text;
        Color color = WHITE;
        int fontSize = 18;
        float life = 0.0f;
        float maxLife = 0.85f;
    };

    void ProcessSimEvents();
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawBackyard() const;
    void DrawMowers() const;
    void DrawTileCursors() const;
    void DrawPlants() const;
    void DrawZombies() const;
    void DrawZombie(const zombie::ZombieEntity& z) const;
    void DrawProjectiles() const;
    void DrawSlashArcs() const;
    void DrawHeroes() const;
    void DrawSunOrbs() const;
    void DrawFloatingTexts() const;
    void DrawHUD(const InputManager& input) const;
    void DrawEndOverlay() const;

    static void DrawPlantArt(zombie::PlantType type, Vector2 center, float scale, float animPhase, float hpRatio);

    zombie::ZombieSimulation sim_;
    ParticleSystem particles_;
    std::vector<FloatingText> floatingTexts_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float waveBannerTimer_ = 0.0f;
    std::string waveBannerText_;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0; // 0 = Main Lagi, 1 = Kembali ke Playground
};

} // namespace trp
