#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "core/SceneManager.hpp"
#include "core/WorldEnvironment.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/PlaygroundMapRenderer.hpp"
#include "raylib.h"
#include <array>
#include <string>

namespace trp {

class HubScene : public Scene {
public:
    HubScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return false; }

    // Visual QA helpers
    void QuickSetGoldenHour();
    void QuickSetEnvironment(SeasonType season, DayPeriod period, WeatherType weather);
    void QuickOpenTrophyModal();

private:
    struct HubPlayer {
        PlayerId id = PlayerId::Tupi;
        Vector2 pos{0.0f, 0.0f};
        Vector2 facing{0.0f, 1.0f};
        float walkPhase = 0.0f;
        bool isMoving = false;
        float hopHeight = 0.0f;
        float hopVel = 0.0f;
        float emoteTimer = 0.0f;
        float dustTimer = 0.0f;
        int nearAttractionIdx = -1;
    };

    struct PhysicalAttraction {
        SceneType targetScene;
        std::string title;
        std::string description;
        Vector2 center{0.0f, 0.0f};
        Vector2 signPos{0.0f, 0.0f};
        float sortY = 0.0f;
        float interactionRadius = 104.0f;
        Color accentColor{WHITE};

        float reactAmount = 0.0f;     // Smooth 0..1 proximity reaction animation
        float activationTimer = 0.0f; // 1.5s dual-player auto-launch timer
        bool p1Near = false;
        bool p2Near = false;
        bool wasAnyNear = false;
        float sparkleTimer = 0.0f;
    };

    void InitEnvironment();
    void UpdatePlayer(HubPlayer& player, const PlayerInputState& input, float dt);
    void ResolvePlayerSeparation();
    void UpdateAttractions(float dt, const InputManager& input, SceneManager& manager);
    void LaunchAttraction(const PhysicalAttraction& attr, SceneManager& manager);
    std::string FormatAttractionStatBadge(SceneType scene) const;

    void DrawHeaderAndHUD(const InputManager& input) const;
    void DrawTrophyMonument(const InputManager& input) const;
    void DrawTrophyModal(const InputManager& input) const;

    Rectangle playBounds_{68.0f, 96.0f, 1144.0f, 518.0f};
    PlaygroundMapRenderer mapRenderer_{};
    WorldEnvironment worldEnv_{};
    std::array<HubPlayer, PLAYER_COUNT> players_{};
    std::array<PhysicalAttraction, HUB_ATTRACTION_COUNT> attractions_{};
    ParticleSystem particles_;

    Vector2 trophyMonumentPos_{818.0f, 216.0f};
    bool nearTrophyMonument_ = false;
    bool trophyModalOpen_ = false;
    float trophyReact_ = 0.0f;

    float elapsedTime_ = 0.0f;
    float ambientTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    bool zoneTriggered_ = false;
    PlaygroundStats sessionStats_{};
};

} // namespace trp
