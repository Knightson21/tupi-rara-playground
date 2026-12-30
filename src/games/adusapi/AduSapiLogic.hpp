#pragma once

#include "core/Constants.hpp"
#include <array>
#include <cstdint>
#include <vector>

namespace trp {

namespace adusapi {

constexpr int LANE_COUNT = 5;
constexpr int MAX_HP = 100;

constexpr float LANE_LEFT_X = 188.0f;
constexpr float LANE_RIGHT_X = 1092.0f;
constexpr float LANE_TOP_Y = 166.0f;
constexpr float LANE_HEIGHT = 96.0f;

constexpr float SPAWN_COOLDOWN = 0.70f;
constexpr float SUDDEN_DEATH_TIME = 75.0f;
constexpr float BOOST_COOLDOWN = 8.0f;
constexpr float BOOST_DURATION = 3.0f;
constexpr int BOOST_WEIGHT_BONUS = 3;
constexpr float BOOST_SPEED_MULT = 1.35f;

enum class CowType : int {
    Small = 0,
    Medium = 1,
    Large = 2,
    Rocket = 3,
    Golden = 4
};

struct CowSpec {
    CowType type;
    const char* name;
    float baseSpeed;
    float halfWidth;
    int weight;
    int damage;
};

const CowSpec& GetCowSpec(CowType type);

struct CowEntity {
    int id = 0;
    PlayerId owner = PlayerId::Tupi;
    CowType type = CowType::Small;
    int lane = 0;
    float x = 0.0f;
    float velX = 0.0f;
    float halfWidth = 24.0f;
    float baseSpeed = 175.0f;
    int weight = 1;
    int damage = 10;
    float animPhase = 0.0f;
    bool isClashing = false;
    bool isBeingPushed = false;
};

struct ClashInfo {
    int lane = 0;
    float seamX = 0.0f;
    int tupiBaseWeight = 0;
    int raraBaseWeight = 0;
    int tupiEffectiveWeight = 0;
    int raraEffectiveWeight = 0;
    bool tupiBoosted = false;
    bool raraBoosted = false;
    int pushDir = 0; // +1 Tupi pushing right, -1 Rara pushing left, 0 stalemate
};

struct PlayerMatchState {
    int hp = MAX_HP;
    int selectedLane = 2; // Center lane (0..4)
    CowType currentCow = CowType::Small;
    CowType nextCow = CowType::Medium;
    float spawnCooldown = 0.0f;
    float boostTimer = 0.0f;
    float boostCooldown = 0.0f;
    float stampedeCharge = 0.0f; // 0..100: at 100%, Action 2 unleashes 3-Lane Super Stampede!
    float hurtFlash = 0.0f;
    int cowsSent = 0;
    int damageDealt = 0;
    int stampedesUsed = 0;
};

struct MudPatch {
    bool active = false;
    int lane = 2;
    float x = (LANE_LEFT_X + LANE_RIGHT_X) * 0.5f;
    float halfWidth = 68.0f;
    float timer = 0.0f;
};

enum class SimEventType {
    CowSpawned,
    GoalBreached,
    CowEjected,
    BoostActivated,
    StampedeTriggered,
    MudSpawned,
    SuddenDeathStarted
};

struct SimEvent {
    SimEventType type;
    PlayerId actor = PlayerId::Tupi; // Owner of cow or booster
    PlayerId victim = PlayerId::Rara;
    int lane = 0;
    float x = 0.0f;
    int value = 0; // Damage or weight
    CowType cowType = CowType::Small;
};

class AduSapiSimulation {
public:
    explicit AduSapiSimulation(uint32_t rngSeed = 0);

    void Reset(uint32_t rngSeed = 0);

    // Player actions
    void MoveLaneSelection(PlayerId player, int delta);
    bool TrySpawnCow(PlayerId player);
    bool TryActivateBoost(PlayerId player);

    // Direct cow & hazard injection helpers (also useful for deterministic physics tests)
    int SpawnCowDirect(PlayerId owner, CowType type, int lane, float x);
    void SpawnMudDirect(int lane, float x, float duration = 14.0f);
    bool IsCowSlowedByMud(const CowEntity& cow) const;

    // Advance simulation by dt seconds
    void Update(float dt);

    // State accessors
    const PlayerMatchState& GetPlayer(PlayerId player) const;
    PlayerMatchState& GetPlayerMutable(PlayerId player);
    const std::vector<CowEntity>& GetCows() const { return cows_; }
    const std::vector<ClashInfo>& GetActiveClashes() const { return activeClashes_; }
    const std::vector<SimEvent>& GetFrameEvents() const { return frameEvents_; }
    const MudPatch& GetMudPatch() const { return mudPatch_; }

    bool IsGameOver() const { return gameOver_; }
    PlayerId GetWinner() const { return winner_; }
    float GetMatchTime() const { return matchTime_; }
    bool IsSuddenDeath() const { return suddenDeath_; }
    float GetCurrentSpawnCooldownMax() const { return suddenDeath_ ? (SPAWN_COOLDOWN * 0.5f) : SPAWN_COOLDOWN; }
    void SetMatchTime(float sec) { matchTime_ = sec; }

    static float GetLaneCenterY(int lane);

private:
    CowType RollRandomCow();
    void StepPhysics(float subDt);
    void SimulateLane(int lane, float subDt);
    void CheckLaneBoundaries();

    std::array<PlayerMatchState, PLAYER_COUNT> players_{};
    std::vector<CowEntity> cows_;
    std::vector<ClashInfo> activeClashes_;
    std::vector<SimEvent> frameEvents_;
    MudPatch mudPatch_{};
    float mudSpawnTimer_ = 14.0f;

    int nextCowId_ = 1;
    uint32_t rngState_ = 0x12345678u;
    float matchTime_ = 0.0f;
    bool suddenDeath_ = false;
    bool gameOver_ = false;
    PlayerId winner_ = PlayerId::Tupi;
};

} // namespace adusapi

} // namespace trp
