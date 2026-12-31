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
    bool CanPauseNow() const override {
        return uiState_ == UiState::Playing && sim_.GetPhase() == zombie::MatchPhase::Playing;
    }

    // Visual QA helpers
    void QuickShowcaseDemo(bool endless = false);
    void QuickOpenPvzMenu();
    void QuickOpenAdventureSelect(int worldIdx = 0);
    void QuickOpenSurvivalSelect();
    void QuickStartAdventureShowcase(int level1To50);
    void QuickOpenAlmanac(int tab = 0);
    void QuickShowcaseAllPlants(bool fusionShowcase = false);
    void QuickShowcaseAllZombies();
    void QuickShowcaseVfx();

private:
    enum class UiState {
        PvzMainMenu,      // Classic PvZ 1 Tombstone Menu (Adventure, Survival, Level Select, Almanac)
        AdventureSelect,  // 50-Level Adventure Map (5 Worlds x 10 Levels: 1-1 .. 5-10)
        SurvivalSelect,   // 11 Classic PvZ Survival Modes (5 Normal + 5 Hard + 1 Pool Endless)
        Almanac,          // Classic PvZ Almanac (8 Plants + 20 PvZ Fusion + 7 Zombies)
        Playing
    };

    struct FloatingText {
        Vector2 pos{0.0f, 0.0f};
        Vector2 vel{0.0f, -48.0f};
        std::string text;
        Color color = WHITE;
        int fontSize = 18;
        float life = 0.0f;
        float maxLife = 0.85f;
    };

    struct ExplosionVfx {
        Vector2 pos{0.0f, 0.0f};
        bool isPotato = false; // false = Cherry KABOOM!!, true = Potato SPUDOW!!
        float life = 0.0f;
        float maxLife = 0.95f;
    };

    void StartAdventure(int level1To50);
    void StartSurvival(int survivalId0To10);
    void StartCurrentReplay();

    void UpdatePvzMainMenu(const InputManager& input, SceneManager& manager);
    void UpdateAdventureSelect(const InputManager& input);
    void UpdateSurvivalSelect(const InputManager& input);
    void UpdateAlmanac(const InputManager& input);
    void ProcessSimEvents(SceneManager& manager);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    void DrawPvzMainMenu(const InputManager& input) const;
    void DrawAdventureSelect(const InputManager& input) const;
    void DrawSurvivalSelect(const InputManager& input) const;
    void DrawAlmanac(const InputManager& input) const;

    void DrawBackyard() const;
    void DrawGraves() const;
    void DrawMowers() const;
    void DrawTileCursors() const;
    void DrawPlants() const;
    void DrawZombies() const;
    void DrawZombie(const zombie::ZombieEntity& z) const;
    void DrawFlameRows() const;
    void DrawExplosionVfxs() const;
    void DrawProjectiles() const;
    void DrawSlashArcs() const;
    void DrawHeroes() const;
    void DrawFogOverlay() const;
    void DrawBiomeAtmosphere() const;
    void DrawSunOrbs() const;
    void DrawFloatingTexts() const;
    void DrawHUD(const InputManager& input) const;
    void DrawEndOverlay() const;

    static void DrawPlantArt(zombie::PlantType type, Vector2 center, float scale, float animPhase, float hpRatio, bool armed = true);
    static void DrawZombiePreviewArt(zombie::ZombieType type, Vector2 center, float scale, float animPhase);
    static void DrawBiomeThumb(zombie::LawnBiome biome, Rectangle r, float time);

    UiState uiState_ = UiState::PvzMainMenu;
    int pvzMenuSel_ = 0;         // 0: Adventure, 1: Survival (11), 2: Select Level (50), 3: Almanac
    int advWorldTab_ = 0;        // 0..4 (Day, Night, Pool, Fog, Roof)
    int advStageSel_ = 0;        // 0..9 within active world
    bool advUnlockAll_ = false;  // Optional couch co-op free-play unlock toggle
    int survivalSel_ = 0;        // 0..10 (11 Classic PvZ Survival modes)
    int almanacTab_ = 0;         // 0: Plants (8), 1: PvZ Fusion (20), 2: Zombies (7)
    int almanacSel_ = 0;
    float menuGuard_ = 0.0f;

    int lastAdventureLevel_ = 1;
    int lastSurvivalId_ = 0;
    bool lastWasSurvival_ = false;

    zombie::ZombieSimulation sim_;
    ParticleSystem particles_;
    std::vector<FloatingText> floatingTexts_;
    std::vector<ExplosionVfx> explosions_;

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float waveBannerTimer_ = 0.0f;
    std::string waveBannerText_;
    float confettiTimer_ = 0.0f;
    float endInputGuard_ = 0.0f;
    bool resultRecorded_ = false;
    int endSelection_ = 0;
    bool shovelMouseMode_ = false;
    int lastSunAmount_ = 0;
    float sunPopTimer_ = 0.0f;
    float iceFlashTimer_ = 0.0f;
};

} // namespace trp
