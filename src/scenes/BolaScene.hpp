#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/bola/BolaLogic.hpp"
#include <array>
#include <string>

namespace trp {

class BolaScene : public Scene {
public:
    BolaScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool CanPauseNow() const override { return !sim_.IsMatchOver(); }
    void QuickShowcaseDemo();

private:
    void ProcessEvents();
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawStadiumField() const;
    void DrawStadiumCrowd() const;
    void DrawFloodlights() const;
    void DrawGoals() const;
    void DrawFieldPowerUp() const;
    void DrawBall() const;
    void DrawPlayers() const;
    void DrawHUD(const InputManager& input) const;
    void DrawMatchOverOverlay() const;

    bola::BolaSimulation sim_;
    ParticleSystem particles_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float hitStopTimer_ = 0.0f;
    float goalSlowMoTimer_ = 0.0f;
    float crowdWaveTimer_ = 0.0f;
    float superBannerTimer_ = 0.0f;
    PlayerId superBannerActor_ = PlayerId::Tupi;
    std::array<float, 2> netShakeTimer_{0.0f, 0.0f};
    std::array<float, 2> netImpactY_{bola::FIELD_CENTER_Y, bola::FIELD_CENTER_Y};

    static constexpr int kTrailLen = 10;
    std::array<Vector2, kTrailLen> ballTrail_{};
    int ballTrailCount_ = 0;

    float powerUpBannerTimer_ = 0.0f;
    std::string powerUpBannerText_;
    Color powerUpBannerColor_ = Palette::UI_GOLD;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0;
};

} // namespace trp
