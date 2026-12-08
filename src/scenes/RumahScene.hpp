#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include <array>

namespace trp {

class RumahScene : public Scene {
public:
    RumahScene();

    void OnEnter(SceneManager& manager) override;
    void OnExit(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    // Pressing Pause/Esc exits straight back to Playground cleanly
    bool SupportsPause() const override { return false; }

private:
    struct WardrobePlayer {
        int selectedRow = 0; // 0 = Headwear, 1 = Outfit, 2 = Accessory, 3 = Trail, 4 = Ready
        bool ready = false;
        float hopHeight = 0.0f;
        float hopVel = 0.0f;
        float emoteTimer = 0.0f;
    };

    void UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                              const InputManager& globalInput, Rectangle panel);
    void TriggerCelebrate(int idx, Vector2 burstPos);

    void DrawCozyInterior() const;
    void DrawWardrobePanel(int idx, Rectangle panel, const PlayerInputState& input) const;

    std::array<WardrobePlayer, PLAYER_COUNT> players_{};
    ParticleSystem particles_;
    float visualTime_ = 0.0f;
    float trailPreviewTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    bool exiting_ = false;
};

} // namespace trp
