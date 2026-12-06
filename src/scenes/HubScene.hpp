#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

class HubScene : public Scene {
public:
    HubScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return false; }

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
        float interactionRadius = 104.0f;
        Color accentColor{WHITE};

        float reactAmount = 0.0f;     // Smooth 0..1 proximity reaction animation
        float activationTimer = 0.0f; // 1.5s dual-player auto-launch timer
        bool p1Near = false;
        bool p2Near = false;
        bool wasAnyNear = false;
        float sparkleTimer = 0.0f;
    };

    struct TreeDecor {
        Vector2 pos;
        float radius;
        Color tint;
    };

    struct FlowerDecor {
        Vector2 pos;
        Color petalColor;
    };

    void InitEnvironment();
    void UpdatePlayer(HubPlayer& player, const PlayerInputState& input, float dt);
    void ResolvePlayerSeparation();
    void UpdateAttractions(float dt, const InputManager& input, SceneManager& manager);
    void LaunchAttraction(const PhysicalAttraction& attr, SceneManager& manager);

    void DrawParkGroundAndScenery() const;
    void DrawPhysicalAttraction(const PhysicalAttraction& attr) const;
    void DrawAttractionPrompt(const PhysicalAttraction& attr) const;
    void DrawHeaderAndHUD(const InputManager& input) const;

    // Individual hand-drawn physical attraction renderers
    void DrawRodeoCowAttraction(Vector2 c, float react) const;
    void DrawFortressAttraction(Vector2 c, float react) const;
    void DrawHedgeMazeAttraction(Vector2 c, float react) const;
    void DrawFightingRingAttraction(Vector2 c, float react) const;
    void DrawCostumeHouseAttraction(Vector2 c, float react) const;
    void DrawMiniSoccerAttraction(Vector2 c, float react) const;

    Rectangle playBounds_{68.0f, 102.0f, 1144.0f, 512.0f};
    std::array<HubPlayer, PLAYER_COUNT> players_{};
    std::array<PhysicalAttraction, 6> attractions_{};
    std::vector<TreeDecor> trees_;
    std::vector<FlowerDecor> flowers_;
    ParticleSystem particles_;

    float elapsedTime_ = 0.0f;
    float ambientTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    bool zoneTriggered_ = false;
    PlaygroundStats sessionStats_{};
};

} // namespace trp
