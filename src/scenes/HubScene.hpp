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
    };

    struct AttractionZone {
        SceneType targetScene;
        std::string title;
        std::string subtitle;
        Rectangle bounds;
        Color accentColor;
        Color padColor;
        float activationTimer = 0.0f;
        bool p1Inside = false;
        bool p2Inside = false;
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
    void UpdateZones(float dt, SceneManager& manager);

    void DrawPlaygroundBackground() const;
    void DrawZone(const AttractionZone& zone) const;
    void DrawZoneIcon(SceneType type, Vector2 center) const;
    void DrawHeaderAndHUD(const InputManager& input) const;

    Rectangle playBounds_{74.0f, 118.0f, 1132.0f, 476.0f};
    std::array<HubPlayer, PLAYER_COUNT> players_{};
    std::array<AttractionZone, 3> zones_{};
    std::vector<TreeDecor> trees_;
    std::vector<FlowerDecor> flowers_;
    ParticleSystem particles_;

    float elapsedTime_ = 0.0f;
    float ambientTimer_ = 0.0f;
    bool zoneTriggered_ = false;
    PlaygroundStats sessionStats_{};
};

} // namespace trp
