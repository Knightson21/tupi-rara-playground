#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/duel/DuelLogic.hpp"
#include "graphics/Fighter3DRenderer.hpp"
#include <array>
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
        Vector3 worldPos{0.0f, 0.0f, 0.0f};
        std::string text;
        Color color{WHITE};
        float life = 0.0f;
        float maxLife = 0.58f;
    };

    void ProcessEvents();
    void UpdateTekkenCamera(float dt);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawSunsetSkyBackdrop() const;
    void DrawFighterIndicators3DProjected(const Camera3D& cam, int viewW, int viewH) const;
    void DrawComicPops(const Camera3D& cam, int viewW, int viewH) const;
    void DrawTekkenHUD(const InputManager& input) const;
    void DrawMatchOverOverlay() const;

    duel::DuelSimulation sim_;
    ParticleSystem particles_;
    std::vector<Spark3D> sparks3D_;
    std::vector<ComicPop> pops_;

    // Smooth Tekken-style 3D dynamic camera state
    Camera3D cam3D_{};
    Vector3 camTargetSmooth_{0.0f, 1.35f, 0.0f};
    float camDistSmooth_ = 15.8f;
    float camYawSmooth_ = 0.0f;

    // Delayed Tekken yellow-white HP damage drain trails & combo counters
    std::array<float, PLAYER_COUNT> trailHp_{duel::MAX_HP, duel::MAX_HP};
    std::array<int, PLAYER_COUNT> comboCount_{0, 0};
    std::array<float, PLAYER_COUNT> comboBannerTimer_{0.0f, 0.0f};

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float hitZoomKick_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0;
};

} // namespace trp
