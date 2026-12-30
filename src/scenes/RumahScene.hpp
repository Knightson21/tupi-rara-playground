#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include <array>
#include <string>

namespace trp {

class DuelScene;

class RumahScene : public Scene {
public:
    RumahScene();

    void SetTurntableRenderer(const DuelScene* duel3d) { turntable3d_ = duel3d; }
    void QuickShowcaseDemo();

    void OnEnter(SceneManager& manager) override;
    void OnExit(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    bool Uses3D() const override { return turntable3d_ != nullptr; }
    void Draw3D(const InputManager& input) const override;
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
        float yawRad = 1.57f; // Facing camera (+Z) by default; rotatable 360 degrees!
        bool userRotated = false;
    };

    bool TryBuyCurrentLockedItem(int idx, Vector2 burstPos);
    void UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                              const InputManager& globalInput, Rectangle panel, Rectangle stageZone);
    void TriggerCelebrate(int idx, Vector2 burstPos, bool bigGold = false);

    void DrawCozyFallbackInterior() const;
    void DrawWardrobePanel(int idx, Rectangle panel, Rectangle stageZone,
                           const PlayerInputState& input, const InputManager& globalInput) const;

    const DuelScene* turntable3d_ = nullptr;
    std::array<WardrobePlayer, PLAYER_COUNT> players_{};
    ParticleSystem particles_;
    float visualTime_ = 0.0f;
    float trailPreviewTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    float toastTimer_ = 0.0f;
    std::string toastText_;
    Color toastColor_ = Palette::UI_GOLD;
    int draggingStage_ = -1;
    float lastDragX_ = 0.0f;
    bool exiting_ = false;
};

} // namespace trp
