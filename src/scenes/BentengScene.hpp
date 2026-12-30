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

    // Visual QA helpers (used by CLI flags)
    void QuickStartWave(int wave);
    void QuickOpenShop();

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
    void UpdateWeaponSelectMouse(const InputManager& input, SceneManager& manager);
    void UpdateShopMouse(const InputManager& input);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawArena() const;
    void DrawFortress() const;
    void DrawMaterialGems() const;
    void DrawEnemies() const;
    void DrawEnemy(const benteng::EnemyEntity& e) const;
    void DrawMeleeSlashes() const;
    void DrawProjectiles() const;
    void DrawHeroes() const;
    void DrawHeroWeapons(const benteng::HeroState& h) const;
    void DrawFloatingTexts() const;
    void DrawHUD(const InputManager& input) const;
    void DrawBossBar() const;
    void DrawWaveBanner() const;

    void DrawWeaponSelectOverlay(const InputManager& input) const;
    void DrawShopOverlay(const InputManager& input) const;
    void DrawEndOverlay(const InputManager& input) const;

    static void DrawWeaponIcon(benteng::WeaponType type, Vector2 center, float scale, float angleRad, Color accent);
    static void DrawPassiveIcon(benteng::ShopOfferKind kind, Vector2 center, float scale, Color accent);
    static void DrawWrappedText(const char* text, float x, float y, float maxWidth, int fontSize, Color color);

    benteng::BentengSimulation sim_;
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
    int lastStarsEarned_ = 0;
    benteng::MatchPhase prevPhase_ = benteng::MatchPhase::WeaponSelect;
    int endSelection_ = 0;
};

} // namespace trp
