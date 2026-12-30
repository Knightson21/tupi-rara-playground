#pragma once

#include "core/Constants.hpp"
#include "core/ParticleSystem.hpp"
#include "core/PlayerBot.hpp"
#include "core/Scene.hpp"
#include "games/adusapi/AduSapiLogic.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

class AduSapiScene : public Scene {
public:
    AduSapiScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return true; }
    bool CanPauseNow() const override { return !sim_.IsGameOver(); }

    void QuickShowcaseDemo();

private:
    struct FloatingText {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, -55.0f};
        std::string text;
        Color color = WHITE;
        int fontSize = 24;
        float life = 0.0f;
        float maxLife = 0.9f;
    };

    void ProcessSimEvents();
    void UpdateVictoryMenu(const InputManager& input, SceneManager& manager);

    void DrawArena() const;
    void DrawStadiumCrowdRow(float yBase, int count, int seedOffset, bool upperRow) const;
    void DrawBarnInterior(bool isLeft, Color bgTint, float boostTimer) const;
    void DrawCow(const adusapi::CowEntity& cow, bool boosted) const;
    void DrawMiniCowIcon(Vector2 center, adusapi::CowType type, PlayerId owner, float scale) const;
    void DrawClashBadges() const;
    void DrawSideCharacters() const;
    void DrawHUD(const InputManager& input) const;
    void DrawPlayerHUD(PlayerId player, Rectangle area, bool alignRight) const;
    void DrawFloatingTexts() const;
    void DrawVictoryOverlay() const;

    adusapi::AduSapiSimulation sim_;
    bot::AduSapiBot p2Bot_;
    ParticleSystem particles_;
    std::vector<FloatingText> floatingTexts_;

    std::array<float, PLAYER_COUNT> charDisplayY_{0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> charAnimPhase_{0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> charEmoteTimer_{0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> charHop_{0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> displayHp_{100.0f, 100.0f};

    float elapsedTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float hitStopTimer_ = 0.0f;
    float finishSlowMoTimer_ = 0.0f;
    float stampedeBannerTimer_ = 0.0f;
    PlayerId stampedeBannerActor_ = PlayerId::Tupi;
    float crowdExcitementTimer_ = 0.0f;
    float hoofDustTimer_ = 0.0f;
    float clashSparkTimer_ = 0.0f;
    float suddenDeathBannerTimer_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.45f;
    bool resultRecorded_ = false;
    int victorySelection_ = 0; // 0 = Main Lagi, 1 = Kembali ke Playground
};

} // namespace trp
