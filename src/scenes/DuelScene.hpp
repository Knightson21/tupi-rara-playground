#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/duel/DuelLogic.hpp"
#include <string>
#include <vector>

namespace trp {

class DuelScene : public Scene {
public:
    DuelScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool CanPauseNow() const override { return !sim_.IsMatchOver(); }

private:
    struct ComicPop {
        Vector2 pos{0.0f, 0.0f};
        std::string text;
        Color color{WHITE};
        float life = 0.0f;
        float maxLife = 0.55f;
    };

    void ProcessEvents();
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawDojoBackground() const;
    void DrawPlatforms() const;
    void DrawPowerups() const;
    void DrawFighters() const;
    void DrawProjectiles() const;
    void DrawComicPops() const;
    void DrawHUD(const InputManager& input) const;
    void DrawMatchOverOverlay() const;

    duel::DuelSimulation sim_;
    ParticleSystem particles_;
    std::vector<ComicPop> pops_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0;
};

} // namespace trp
