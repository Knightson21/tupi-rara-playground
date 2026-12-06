#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/bola/BolaLogic.hpp"

namespace trp {

class BolaScene : public Scene {
public:
    BolaScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool CanPauseNow() const override { return !sim_.IsMatchOver(); }

private:
    void ProcessEvents();
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawStadiumField() const;
    void DrawGoals() const;
    void DrawBall() const;
    void DrawPlayers() const;
    void DrawHUD(const InputManager& input) const;
    void DrawMatchOverOverlay() const;

    bola::BolaSimulation sim_;
    ParticleSystem particles_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0;
};

} // namespace trp
