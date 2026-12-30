#pragma once

#include "core/Constants.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/mostwanted/MostWantedLogic.hpp"
#include "raylib.h"
#include <string>
#include <vector>

namespace trp {

class MostWantedScene : public Scene {
public:
    MostWantedScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return true; }
    bool CanPauseNow() const override { return sim_.GetPhase() == mostwanted::MatchPhase::Playing; }

    // Visual QA helpers (used by CLI flags)
    void QuickShowLobbyWithGold(long long bonusGold = 450);
    void QuickStartWave(int wave, bool triggerHighNoon = false);
    void QuickOpenDraft();

private:
    struct FloatingText {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, -46.0f};
        std::string text;
        Color color = WHITE;
        int fontSize = 18;
        float life = 0.0f;
        float maxLife = 0.85f;
    };

    void ProcessSimEvents();
    void UpdateSaloonLobby(const InputManager& input, SceneManager& manager);
    void UpdateRelicDraft(const InputManager& input);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);
    void RecordRunResults(SceneManager& manager, bool victory);

    void DrawArena() const;
    void DrawDynamiteAndFire() const;
    void DrawPickups() const;
    void DrawEnemies() const;
    void DrawEnemy(const mostwanted::EnemyEntity& e) const;
    void DrawProjectiles() const;
    void DrawLightningArcs() const;
    void DrawHeroes() const;
    void DrawCowboyHat(Vector2 headTop, bool isTupi, float scale, float tiltDeg) const;
    void DrawFloatingTexts() const;
    void DrawHighNoonOverlay() const;
    void DrawHUD(const InputManager& input) const;
    void DrawBossBar() const;
    void DrawWaveBanner() const;

    void DrawSaloonLobbyOverlay(const InputManager& input) const;
    void DrawRelicDraftOverlay(const InputManager& input) const;
    void DrawEndOverlay(const InputManager& input) const;

    static void DrawWeaponIcon(mostwanted::CowboyWeapon type, Vector2 center, float scale, float angleRad, Color accent);
    static void DrawRelicIcon(mostwanted::RelicType type, Vector2 center, float scale, Color accent);
    static void DrawMetaUpgradeIcon(mostwanted::MetaUpgradeId id, Vector2 center, float scale, Color accent);
    static void DrawWrappedText(const char* text, float x, float y, float maxWidth, int fontSize, Color color);

    mostwanted::MostWantedSimulation sim_;
    ParticleSystem particles_;
    std::vector<FloatingText> floatingTexts_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float bossSlowMoTimer_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float menuInputGuard_ = 0.0f;
    float endInputGuard_ = 0.0f;

    float waveBannerTimer_ = 0.0f;
    std::string waveBannerTitle_;
    std::string waveBannerSub_;
    Color waveBannerColor_ = Palette::UI_GOLD;

    bool resultRecorded_ = false;
    bool newBountyRecord_ = false;
    int lastStarsEarned_ = 0;
    mostwanted::MatchPhase prevPhase_ = mostwanted::MatchPhase::SaloonLobby;
    int saloonUpgradeCursor_ = 0;
    int endSelection_ = 0;
};

} // namespace trp
