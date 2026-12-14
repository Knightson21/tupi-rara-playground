#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

namespace labirin {

constexpr int LEVEL_COUNT = 15;

constexpr float ROOM_TOP = 66.0f;
constexpr float ROOM_BOTTOM = 674.0f;
constexpr float ROOM_LEFT = 0.0f;
constexpr float ROOM_RIGHT = 1280.0f;

constexpr float PLAYER_W = 32.0f;
constexpr float PLAYER_H = 46.0f;
constexpr float PLAYER_MOVE_SPEED = 240.0f;
constexpr float PLAYER_JUMP_VEL = -570.0f;
constexpr float SPRING_BOUNCE_VEL = -820.0f; // Launches ~249px high cleanly!
constexpr float GRAVITY = 1350.0f;
constexpr float MAX_FALL_SPEED = 760.0f;

constexpr float COYOTE_TIME = 0.09f;
constexpr float JUMP_BUFFER_TIME = 0.10f;

constexpr float CRATE_SIZE = 46.0f;
constexpr float CRATE_PUSH_SPEED = 150.0f;       // Cukup dorong dengan berjalan (tanpa tombol!)
constexpr float CRATE_PUSH_SPEED_TEAM = 195.0f;  // Dorong berdua lebih cepat

struct PlatformerCommand {
    float moveX = 0.0f;          // [-1, 1]
    bool jumpPressed = false;    // Action 1
    bool pushHeld = false;       // Action 2 held (grab/pull crate or flip lever)
    bool action2Pressed = false; // Action 2 edge press (flip lever)
};

struct LabirinPlayer {
    PlayerId id = PlayerId::Tupi;
    Rectangle rect{0.0f, 0.0f, PLAYER_W, PLAYER_H};
    Vector2 vel{0.0f, 0.0f};
    float facingX = 1.0f;
    bool onGround = false;
    bool standingOnPartner = false;
    bool pushingCrate = false;
    bool grabbingCrate = false; // Aksi 2: pegang kotak -> bisa DORONG & TARIK
    bool inExitDoor = false;
    float coyoteTimer = 0.0f;
    float jumpBufferTimer = 0.0f;
    float walkPhase = 0.0f;
    bool isMoving = false;
};

struct CrateEntity {
    int id = 0;
    Vector2 spawn{0.0f, 0.0f};
    Rectangle rect{0.0f, 0.0f, CRATE_SIZE, CRATE_SIZE};
    float velY = 0.0f;
    bool onGround = false;
    bool beingPushed = false;
    float nudgeShake = 0.0f;
    bool heavyTwoPlayer = false; // Pico Park "2P" heavy crate: requires BOTH Tupi & Rara pushing together!
};

struct FloorButton {
    int channel = 0; // Color-coded link to gates/bridges/lifts
    Rectangle rect{0.0f, 0.0f, 80.0f, 12.0f};
    bool pressed = false;
    float timedDuration = 0.0f;  // 0 = regular pressure plate; >0 = stays active for N seconds after release
    float timerRemaining = 0.0f;
    int requiredWeight = 1;      // 1 = standard; 2 = Pico Park 2-Player/2-Object sync button!
    int currentWeight = 0;
};

struct SpringPad {
    Rectangle rect{0.0f, 0.0f, 58.0f, 18.0f};
    float bounceVel = SPRING_BOUNCE_VEL;
    float compressTimer = 0.0f;
};

struct LeverSwitch {
    int channel = 0;
    Rectangle rect{0.0f, 0.0f, 36.0f, 36.0f};
    bool activated = false;
};

struct MovingPlatform {
    int channel = -1; // -1 = auto-oscillating; >=0 = moves to endPos when channel active
    Vector2 startPos{0.0f, 0.0f};
    Vector2 endPos{0.0f, 0.0f};
    Vector2 size{120.0f, 22.0f};
    float speed = 115.0f;
    float progress = 0.0f;
    float dir = 1.0f;
    float pauseTimer = 0.0f;
    Rectangle rect{0.0f, 0.0f, 120.0f, 22.0f};
    Vector2 delta{0.0f, 0.0f};
};

enum class MechanismKind {
    Gate,   // Solid when closed, opens upward when channel active
    Bridge  // Non-solid when inactive, solid platform when channel active
};

struct Mechanism {
    int channel = 0;
    MechanismKind kind = MechanismKind::Gate;
    Rectangle rect{0.0f, 0.0f, 28.0f, 130.0f};
    float openAmount = 0.0f; // 0 = default state, 1 = activated state
    bool active = false;
};

struct SpikeHazard {
    Rectangle rect{0.0f, 0.0f, 60.0f, 16.0f};
};

struct LevelDefinition {
    std::string name;
    std::string hint;
    std::array<Vector2, PLAYER_COUNT> spawns{};
    std::vector<Rectangle> solids;
    std::vector<Vector2> crateSpawns;
    std::vector<Vector2> heavyCrateSpawns; // Pico Park "2P" heavy crates
    std::vector<FloorButton> buttons;
    std::vector<SpringPad> springs;
    std::vector<LeverSwitch> levers;
    std::vector<MovingPlatform> movingPlatforms;
    std::vector<Mechanism> mechanisms;
    std::vector<SpikeHazard> spikes;
    Vector2 keyPos{0.0f, 0.0f};
    bool hasStar = false;
    Vector2 starPos{0.0f, 0.0f};
    Rectangle exitDoor{0.0f, 0.0f, 68.0f, 80.0f};
};

enum class LabirinEventType {
    PlayerJumped,
    SpringBounced,
    LeverFlipped,
    CrateRespawned,
    KeyCollected,
    StarCollected,
    ButtonToggled,
    LevelRestarted,
    LevelCleared,
    AllLevelsCleared
};

struct LabirinEvent {
    LabirinEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0;
};

class LabirinSimulation {
public:
    LabirinSimulation();

    void ResetAll();
    void LoadLevel(int levelIndex);
    void RestartCurrentLevel();

    void Update(float dt, const PlatformerCommand& p1Cmd, const PlatformerCommand& p2Cmd);

    // Accessors
    int GetCurrentLevelIndex() const { return currentLevel_; }
    const std::string& GetLevelName() const { return levelName_; }
    const std::string& GetLevelHint() const { return levelHint_; }
    static std::string GetLevelTitle(int index);
    static std::string GetLevelHintPreview(int index);

    const LabirinPlayer& GetPlayer(PlayerId id) const;
    LabirinPlayer& GetPlayerMutable(PlayerId id);
    const std::vector<Rectangle>& GetSolids() const { return solids_; }
    const std::vector<CrateEntity>& GetCrates() const { return crates_; }
    const std::vector<FloorButton>& GetButtons() const { return buttons_; }
    const std::vector<SpringPad>& GetSprings() const { return springs_; }
    const std::vector<LeverSwitch>& GetLevers() const { return levers_; }
    const std::vector<MovingPlatform>& GetMovingPlatforms() const { return movingPlatforms_; }
    const std::vector<Mechanism>& GetMechanisms() const { return mechanisms_; }
    const std::vector<SpikeHazard>& GetSpikes() const { return spikes_; }

    Vector2 GetKeyPos() const { return keyPos_; }
    bool IsKeyCollected() const { return keyCollected_; }
    bool HasStar() const { return hasStar_; }
    Vector2 GetStarPos() const { return starPos_; }
    bool IsStarCollected() const { return starCollected_; }
    Rectangle GetExitDoor() const { return exitDoor_; }

    bool IsAllCleared() const { return allCleared_; }
    int GetRestartCount() const { return restartCount_; }
    float GetTotalTime() const { return totalTime_; }
    float GetLevelClearFlash() const { return levelClearFlash_; }
    const std::vector<LabirinEvent>& GetFrameEvents() const { return frameEvents_; }

    static Color GetChannelColor(int channel);

private:
    static LevelDefinition BuildLevel(int index);

    void CollectSolidColliders(std::vector<Rectangle>& out) const;
    void UpdateButtonsLeversAndMechanisms(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds);
    void UpdateMovingPlatforms(float dt);
    void UpdateCrates(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds);
    void UpdatePlayers(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds);
    void CheckHazardsAndObjectives();

    bool RectOverlapsAny(Rectangle r, const std::vector<Rectangle>& list, int ignoreCrateIdx = -1) const;

    int currentLevel_ = 0;
    std::string levelName_;
    std::string levelHint_;

    std::array<LabirinPlayer, PLAYER_COUNT> players_{};
    std::vector<Rectangle> solids_;
    std::vector<CrateEntity> crates_;
    std::vector<FloorButton> buttons_;
    std::vector<SpringPad> springs_;
    std::vector<LeverSwitch> levers_;
    std::vector<MovingPlatform> movingPlatforms_;
    std::vector<Mechanism> mechanisms_;
    std::vector<SpikeHazard> spikes_;
    std::array<bool, 4> channelActive_{false, false, false, false};

    Vector2 keyPos_{0.0f, 0.0f};
    bool keyCollected_ = false;
    bool hasStar_ = false;
    Vector2 starPos_{0.0f, 0.0f};
    bool starCollected_ = false;
    Rectangle exitDoor_{0.0f, 0.0f, 68.0f, 80.0f};

    bool allCleared_ = false;
    int restartCount_ = 0;
    float totalTime_ = 0.0f;
    float levelClearFlash_ = 0.0f;
    std::vector<LabirinEvent> frameEvents_;
};

} // namespace labirin

} // namespace trp
