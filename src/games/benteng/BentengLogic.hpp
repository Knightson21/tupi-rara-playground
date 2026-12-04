#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp {

namespace benteng {

constexpr float ARENA_LEFT   = 28.0f;
constexpr float ARENA_RIGHT  = 1252.0f;
constexpr float ARENA_TOP    = 80.0f;
constexpr float ARENA_BOTTOM = 654.0f;

constexpr Vector2 FORTRESS_POS = {640.0f, 368.0f};
constexpr float FORTRESS_RADIUS = 52.0f;
constexpr float REPAIR_RADIUS   = 118.0f;
constexpr float FORTRESS_MAX_HP = 200.0f;
constexpr float FORTRESS_BASE_REPAIR_RATE = 18.0f; // HP per second while holding Action 2

constexpr float SURVIVAL_TARGET_TIME = 120.0f; // 2 minutes to win
constexpr float REVIVE_RADIUS = 76.0f;
constexpr float REVIVE_DURATION = 2.5f;

constexpr float PLAYER_RADIUS = 17.0f;
constexpr float PLAYER_BASE_MAX_HP = 100.0f;
constexpr float PLAYER_BASE_SPEED = 235.0f;
constexpr float PLAYER_BASE_DAMAGE = 18.0f;
constexpr float PLAYER_BASE_FIRE_INTERVAL = 0.48f;
constexpr float PLAYER_ATTACK_RANGE = 470.0f;

constexpr float DASH_SPEED = 640.0f;
constexpr float DASH_DURATION = 0.18f;
constexpr float DASH_BASE_COOLDOWN = 2.2f;

enum class EnemyType : int {
    Swarm = 0,   // Fast green goblin/slime
    Raider = 1,  // Agile crimson chaser that hunts players
    Brute = 2    // Heavy armored siege brute targeting fortress
};

enum class UpgradeType : int {
    AttackSpeed = 0,
    Damage = 1,
    MoveSpeed = 2,
    MultiShot = 3,
    FortressReinforce = 4,
    TeamVitality = 5
};

struct UpgradeCard {
    UpgradeType type = UpgradeType::AttackSpeed;
    const char* title = "";
    const char* desc = "";
    Color accentColor = WHITE;
};

struct HeroState {
    PlayerId id = PlayerId::Tupi;
    Vector2 pos{0.0f, 0.0f};
    Vector2 facing{0.0f, 1.0f};
    Vector2 dashDir{1.0f, 0.0f};

    float hp = PLAYER_BASE_MAX_HP;
    float maxHp = PLAYER_BASE_MAX_HP;
    bool downed = false;
    float reviveProgress = 0.0f;
    bool beingRevived = false;

    float moveSpeed = PLAYER_BASE_SPEED;
    float damage = PLAYER_BASE_DAMAGE;
    float fireInterval = PLAYER_BASE_FIRE_INTERVAL;
    int projectileCount = 1;
    float repairRate = FORTRESS_BASE_REPAIR_RATE;
    float dashCooldownMax = DASH_BASE_COOLDOWN;

    float fireTimer = 0.0f;
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    float invulnTimer = 0.0f;
    float hurtFlash = 0.0f;
    bool isRepairing = false;
    bool nearFortress = false;

    float walkPhase = 0.0f;
    bool isMoving = false;
    int kills = 0;

    // Upgrade card selection state
    int cardCursor = 0;
    bool cardConfirmed = false;
};

struct EnemyEntity {
    int id = 0;
    EnemyType type = EnemyType::Swarm;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 16.0f;
    float hp = 30.0f;
    float maxHp = 30.0f;
    float speed = 90.0f;
    float contactDamage = 12.0f;
    float fortressDamage = 10.0f;
    float attackCooldown = 0.0f;
    float hitFlash = 0.0f;
    float animPhase = 0.0f;
    int expValue = 1;
};

struct ProjectileEntity {
    PlayerId owner = PlayerId::Tupi;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 6.0f;
    float damage = 18.0f;
    float life = 1.4f;
};

struct ExpGem {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    int value = 1;
    float age = 0.0f;
};

enum class MatchPhase {
    Playing,
    UpgradeSelection,
    Victory,
    Defeat
};

enum class DefeatReason {
    None,
    FortressDestroyed,
    BothPlayersDowned
};

enum class SimEventType {
    ShotFired,
    EnemyHit,
    EnemyKilled,
    PlayerHurt,
    PlayerDowned,
    PlayerRevived,
    PlayerDashed,
    FortressHit,
    FortressRepaired,
    ExpCollected,
    LevelUp
};

struct SimEvent {
    SimEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0;
    EnemyType enemyType = EnemyType::Swarm;
};

struct HeroCommand {
    Vector2 move{0.0f, 0.0f};
    bool dashPressed = false;
    bool repairHeld = false;
    bool leftPressed = false;
    bool rightPressed = false;
    bool confirmPressed = false;
};

const UpgradeCard& GetUpgradeCardSpec(UpgradeType type);

class BentengSimulation {
public:
    explicit BentengSimulation(uint32_t rngSeed = 0);

    void Reset(uint32_t rngSeed = 0);

    // Advance one simulation frame
    void Update(float dt, const HeroCommand& p1Cmd, const HeroCommand& p2Cmd);

    // Direct test/debug spawners
    int SpawnEnemyDirect(EnemyType type, Vector2 pos);
    void SpawnExpGemDirect(Vector2 pos, int value);

    // Accessors
    MatchPhase GetPhase() const { return phase_; }
    DefeatReason GetDefeatReason() const { return defeatReason_; }
    float GetElapsedTime() const { return elapsedTime_; }
    float GetRemainingTime() const;
    int GetCurrentWave() const;

    float GetFortressHp() const { return fortressHp_; }
    float GetFortressMaxHp() const { return fortressMaxHp_; }
    float GetFortressHurtFlash() const { return fortressHurtFlash_; }

    int GetTeamLevel() const { return teamLevel_; }
    int GetTeamExp() const { return teamExp_; }
    int GetExpToNextLevel() const { return expToNextLevel_; }
    int GetTotalKills() const { return totalKills_; }

    const HeroState& GetHero(PlayerId id) const;
    HeroState& GetHeroMutable(PlayerId id);
    const std::vector<EnemyEntity>& GetEnemies() const { return enemies_; }
    const std::vector<ProjectileEntity>& GetProjectiles() const { return projectiles_; }
    const std::vector<ExpGem>& GetExpGems() const { return expGems_; }
    const std::array<UpgradeCard, 3>& GetUpgradeChoices() const { return upgradeChoices_; }
    const std::vector<SimEvent>& GetFrameEvents() const { return frameEvents_; }

    // Setters for deterministic testing
    void SetFortressHp(float hp);
    void SetElapsedTime(float t) { elapsedTime_ = t; }
    void SetAutoSpawnEnabled(bool enabled) { autoSpawnEnabled_ = enabled; }

private:
    void UpdatePlaying(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void UpdateUpgradeSelection(const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void UpdateHero(HeroState& hero, const HeroCommand& cmd, float dt);
    void UpdateAutoAttack(HeroState& hero, float dt);
    void UpdateRevives(float dt);
    void UpdateWaveSpawner(float dt);
    void UpdateEnemies(float dt);
    void UpdateProjectiles(float dt);
    void UpdateExpGems(float dt);

    void SpawnEnemyAtEdge(EnemyType type);
    void TriggerLevelUp();
    void ApplyUpgrade(HeroState& hero, UpgradeType type);
    uint32_t NextRand();

    MatchPhase phase_ = MatchPhase::Playing;
    DefeatReason defeatReason_ = DefeatReason::None;

    float elapsedTime_ = 0.0f;
    float fortressHp_ = FORTRESS_MAX_HP;
    float fortressMaxHp_ = FORTRESS_MAX_HP;
    float fortressHurtFlash_ = 0.0f;
    float repairEventTimer_ = 0.0f;

    int teamLevel_ = 1;
    int teamExp_ = 0;
    int expToNextLevel_ = 8;
    int totalKills_ = 0;

    float spawnTimer_ = 1.0f;
    bool autoSpawnEnabled_ = true;
    int nextEnemyId_ = 1;
    uint32_t rngState_ = 0x51A7C0DEu;

    std::array<HeroState, PLAYER_COUNT> heroes_{};
    std::vector<EnemyEntity> enemies_;
    std::vector<ProjectileEntity> projectiles_;
    std::vector<ExpGem> expGems_;
    std::array<UpgradeCard, 3> upgradeChoices_{};
    std::vector<SimEvent> frameEvents_;
};

} // namespace benteng

} // namespace trp
