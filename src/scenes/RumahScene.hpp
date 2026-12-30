#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "core/WorldEnvironment.hpp"
#include "games/rumah/HomeDecorLogic.hpp"
#include "graphics/HomeInteriorRenderer.hpp"
#include <array>
#include <string>

namespace trp {

class DuelScene;

enum class RumahMode : int {
    LiveInterior = 0, // Animal Crossing 2.5D cozy free-roam + interact with furniture across 3 rooms
    Decorate = 1,     // Grid decorator mode (2P cursors + mouse) + Catalog Drawer (28 items, 6 walls, 6 floors)
    Wardrobe3D = 2    // Existing 3D PBR 360-degree Wardrobe Turntable & Star Shop
};

class RumahScene : public Scene {
public:
    RumahScene();

    void SetTurntableRenderer(const DuelScene* duel3d) { turntable3d_ = duel3d; }

    // CLI QA showcase helpers
    void QuickShowcaseDemo();                       // Opens 3D Wardrobe Showcase (preserved!)
    void QuickShowcaseInterior(home::RoomId room, bool decorateMode = false, bool nightMode = false);

    void OnEnter(SceneManager& manager) override;
    void OnExit(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    bool Uses3D() const override { return mode_ == RumahMode::Wardrobe3D && turntable3d_ != nullptr; }
    void Draw3D(const InputManager& input) const override;
    void Draw(const InputManager& input) const override;

    // Pressing Esc handles mode back-navigation cleanly inside RumahScene
    bool SupportsPause() const override { return false; }

private:
    struct WardrobePlayer {
        int selectedRow = 0; // 0 = Headwear, 1 = Outfit, 2 = Accessory, 3 = Trail, 4 = Ready
        bool ready = false;
        float hopHeight = 0.0f;
        float hopVel = 0.0f;
        float emoteTimer = 0.0f;
        float yawRad = 1.57f;
        bool userRotated = false;
    };

    struct InteriorAvatar {
        Vector2 pos{640.0f, 380.0f};
        Vector2 facing{0.0f, 1.0f};
        float walkPhase = 0.0f;
        bool isMoving = false;
        float hopHeight = 0.0f;
        float hopVel = 0.0f;
        float emoteTimer = 0.0f;
        bool sitting = false;
        bool sleeping = false;
        int seatedItemIdx = -1;
        int seatSlot = 0;
        int nearbyItemIdx = -1;
        std::string nearbyPrompt;
        float bubbleTimer = 0.0f;
        std::string bubbleText;
    };

    struct DecorPlayer {
        int gx = 4;
        int gy = 2;
        bool carrying = false;
        bool carryingFromRoom = false;
        int pickedItemOriginalX = 0;
        int pickedItemOriginalY = 0;
        int pickedItemOriginalRot = 0;
        bool pickedItemIsOn = true;
        home::FurnitureId carryId = home::FurnitureId::CozySofa;
        int carryRotation = 0;
        float moveRepeatTimer = 0.0f;
    };

    // --- Live Interior & Decorate Mode ---
    void EnterRoom(home::RoomId newRoom, int entrySide); // entrySide: 0=center/south, -1=from West, +1=from East
    void StandUpAvatar(int idx);
    void UpdateLiveInterior(float dt, const InputManager& input, SceneManager& manager);
    void UpdateDecorateMode(float dt, const InputManager& input, SceneManager& manager);
    void InteractWithFurniture(int playerIdx, int itemIdx, SceneManager& manager);
    bool PointHitsSolidFurniture(Vector2 pos, float radius) const;
    void SelectCatalogFurnitureForPlayer(int playerIdx, home::FurnitureId id);
    void DrawInteriorHud(const InputManager& input) const;
    void DrawDecorateDrawer(const InputManager& input) const;
    void ShowToast(const std::string& text, Color color, float duration = 2.4f);

    // --- Existing 3D Wardrobe Mode ---
    void UpdateWardrobeMode(float dt, const InputManager& input, SceneManager& manager);
    bool TryBuyCurrentLockedItem(int idx, Vector2 burstPos);
    void UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                              const InputManager& globalInput, Rectangle panel, Rectangle stageZone);
    void TriggerCelebrate(int idx, Vector2 burstPos, bool bigGold = false);
    void DrawCozyFallbackInterior() const;
    void DrawWardrobeOverlay(const InputManager& input) const;
    void DrawWardrobePanel(int idx, Rectangle panel, Rectangle stageZone,
                           const PlayerInputState& input, const InputManager& globalInput) const;

    const DuelScene* turntable3d_ = nullptr;
    RumahMode mode_ = RumahMode::LiveInterior;
    home::RoomId currentRoom_ = home::RoomId::RuangTamu;
    WorldEnvironment worldEnv_;
    float roomFadeAlpha_ = 0.0f;

    std::array<InteriorAvatar, PLAYER_COUNT> avatars_{};
    std::array<DecorPlayer, PLAYER_COUNT> decorCursors_{};
    int catalogTab_ = 0;   // 0 = Furnitur (28), 1 = Wallpaper (6), 2 = Lantai (6)
    int catalogPage_ = 0;  // 7 cards per page
    int activeCatalogOwner_ = 0; // Last player interacting with catalog drawer (0=P1, 1=P2)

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
