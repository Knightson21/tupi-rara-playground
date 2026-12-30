#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp {

namespace mostwanted {

constexpr float ARENA_LEFT   = 28.0f;
constexpr float ARENA_RIGHT  = 1252.0f;
constexpr float ARENA_TOP    = 84.0f;
constexpr float ARENA_BOTTOM = 654.0f;

constexpr int TARGET_WAVES = 7; // Bosses on Wave 3 (Kapten Kaktus), Wave 5 (Dinamit Bill), Wave 7 (Sheriff Banteng Besi) + Endless!
constexpr int WEAPON_COUNT = 4;
constexpr int RELIC_COUNT = 10;
constexpr int META_UPGRADE_COUNT = 8;
constexpr int META_MAX_LEVEL = 10;
constexpr int DRAFT_CHOICE_COUNT = 3;

constexpr float PLAYER_RADIUS = 17.0f;
constexpr float PLAYER_BASE_MAX_HP = 100.0f;
constexpr float PLAYER_BASE_SPEED = 248.0f;
constexpr float PLAYER_BASE_MAGNET = 132.0f;

constexpr float FOCUS_FIRE_RATE_MULT = 2.20f;
constexpr float FOCUS_CRIT_BONUS = 0.25f;

constexpr float DASH_SPEED = 690.0f;
constexpr float DASH_DURATION = 0.18f;
constexpr float DASH_BASE_COOLDOWN = 1.85f;

constexpr float REVIVE_RADIUS = 88.0f;
constexpr float REVIVE_DURATION = 1.80f;

constexpr float BUDDY_LINK_RADIUS = 240.0f;
constexpr float HIGH_NOON_MAX = 100.0f;
constexpr float HIGH_NOON_DURATION = 3.5f;

enum class CowboyWeapon : int {
    TwinRevolver = 0,  // Revolver Kembar: Cepat, akurat, bonus Crit tinggi saat Focus!
    CowboyShotgun = 1, // Shotgun Koboi: 5 peluru sebar + knockback keras!
    DynamiteToss = 2,  // Dinamit Lontar: Ledakan area besar + efek bakar!
    FrontierBow = 3    // Busur Panah Barat: Panah menembus 3 musuh + jangkauan jauh!
};

enum class RelicType : int {
    Ricochet = 0,      // Peluru Pantul (+2 pantulan musuh!)
    Multishot = 1,     // Tembakan Ganda (+1 proyektil tiap tembakan!)
    ExplosiveCrit = 2, // Peluru Meledak (Crit meledak area 88px!)
    FireDash = 3,      // Jejak Api Dash (Dash membakar & dorong musuh!)
    VampireFangs = 4,  // Lencana Vampir (Tiap kill pulihkan +3 HP!)
    AutoTurret = 5,    // Menara Koboi (Turret tembaga mini ikut menembak!)
    LuckyDice = 6,     // Dadu Emas (+12% Crit & +40% Emas Buronan!)
    ChainZap = 7,      // Petir Gurun (Tembakan menyambar 2 musuh terdekat!)
    GiantBullets = 8,  // Peluru Raksasa (+38% Damage & +25% Ukuran!)
    QuickdrawBoots = 9 // Sepatu Kilat (+15% Speed & +22% Focus Fire Rate!)
};

enum class MetaUpgradeId : int {
    GoldBullets = 0,    // +18% Base Damage / Lv
    QuickTrigger = 1,   // +14% Base Fire Rate / Lv
    Sharpshooter = 2,   // +6% Crit & +20% Crit DMG / Lv
    CowboyVest = 3,     // +22 Max HP & +0.9 HP/s Regen / Lv
    SpurBoots = 4,      // +7% Speed & -8% Dash CD / Lv
    GoldMagnet = 5,     // +38px Magnet / Lv
    WantedPoster = 6,   // +35% Gold & Bounty $ / Lv
    RelicSatchel = 7    // +12% Luck + Starting Relic at Lv 3 / 6 / 9
};

struct WeaponProfile {
    CowboyWeapon type = CowboyWeapon::TwinRevolver;
    const char* name = "";
    const char* tag = "";
    const char* desc = "";
    float baseDamage = 18.0f;
    float baseCooldown = 0.34f;
    float range = 470.0f;
    float projSpeed = 640.0f;
    int pellets = 1;
    float spreadAngle = 0.0f;
    int basePierce = 0;
    float explosionRadius = 0.0f;
    float knockback = 12.0f;
    int statDmg = 3;
    int statSpd = 4;
    int statRng = 4;
    Color accentColor = WHITE;
};

struct RelicProfile {
    RelicType type = RelicType::Ricochet;
    const char* name = "";
    const char* shortEffect = "";
    const char* desc = "";
    Color accentColor = WHITE;
};

struct MetaUpgradeProfile {
    MetaUpgradeId id = MetaUpgradeId::GoldBullets;
    const char* name = "";
    const char* bonusText = "";
    long long baseCost = 40;
    Color accentColor = WHITE;
};

enum class EnemyType : int {
    Bandit = 0,     // Fast desert cactus/bandit swarmer
    Gunslinger = 1, // Stops & fires telegraphed 3-bullet red western spread!
    Bomber = 2,     // Lobs red-telegraphed dynamite bombs on the ground!
    Marshal = 3,    // Armored sheriff elite -> drops Peti Relic Buronan chest!
    Boss = 4        // Iconic Wanted Poster Boss (Wave 3, 5, 7, & Endless!)
};

enum class BossKind : int {
    KaptenKaktus = 0,     // Wave 3 Boss: Spiral thorn bullet-hell!
    DinamitBill = 1,      // Wave 5 Boss: Dynamite rings + outlaw dash!
    SheriffBanteng = 2    // Wave 7 Final Boss: Starburst bullet-hell + shotgun volleys!
};

struct OutlawHero {
    PlayerId id = PlayerId::Tupi;
    Vector2 pos{0.0f, 0.0f};
    Vector2 facing{1.0f, 0.0f};
    Vector2 dashDir{1.0f, 0.0f};

    CowboyWeapon weapon = CowboyWeapon::TwinRevolver;
    float hp = PLAYER_BASE_MAX_HP;
    float maxHp = PLAYER_BASE_MAX_HP;
    float hpRegen = 0.0f;
    bool downed = false;
    float reviveProgress = 0.0f;
    bool beingRevived = false;

    // Hybrid Bounty-of-One Focus Rapid-Fire state!
    bool isFocused = false;
    float focusRamp = 0.0f; // 0..1 smooth focus aura ramp

    // Combat stats (base + Saloon Meta + Stacked Relics)
    float moveSpeed = PLAYER_BASE_SPEED;
    float damageMult = 1.0f;
    float fireRateMult = 1.0f;
    float focusFireRateBonus = 1.0f;
    float critChance = 0.10f;
    float critDamageMult = 1.85f;
    float magnetRadius = PLAYER_BASE_MAGNET;
    float goldMult = 1.0f;
    float bulletSizeMult = 1.0f;
    float dashCooldownMax = DASH_BASE_COOLDOWN;

    // Stackable Relic counts (infinitely stackable!)
    std::array<int, RELIC_COUNT> relicStacks{};
    int totalRelics = 0;

    // Action & firing timers
    float fireCooldown = 0.1f;
    float turretCooldown = 0.5f;
    float aimAngle = 0.0f;
    float muzzleFlash = 0.0f;
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    float invulnTimer = 0.0f;
    float hurtFlash = 0.0f;
    float walkPhase = 0.0f;
    bool isMoving = false;
    int kills = 0;

    // Lobby & Level-Up Draft cursors
    int weaponCursor = 0;
    bool lobbyReady = false;
    std::array<RelicType, DRAFT_CHOICE_COUNT> draftChoices{};
    int draftCursor = 0;
    bool draftPicked = false;
};

struct EnemyEntity {
    int id = 0;
    EnemyType type = EnemyType::Bandit;
    BossKind bossKind = BossKind::KaptenKaktus;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 16.0f;
    float hp = 30.0f;
    float maxHp = 30.0f;
    float speed = 95.0f;
    float contactDamage = 12.0f;
    float attackCooldown = 0.0f;
    float shootCooldown = 1.8f;
    float specialTimer = 3.2f;
    float hitFlash = 0.0f;
    float animPhase = 0.0f;
    long long goldValue = 4;
    long long bountyValue = 50;
};

struct PlayerBullet {
    PlayerId owner = PlayerId::Tupi;
    CowboyWeapon weapon = CowboyWeapon::TwinRevolver;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 6.0f;
    float damage = 18.0f;
    float knockback = 10.0f;
    float life = 1.2f;
    int pierceLeft = 0;
    int bounceLeft = 0;
    float explosionRadius = 0.0f;
    int lastHitEnemyId = -1;
    bool isCrit = false;
    bool isHighNoon = false;
    Color color = WHITE;
};

struct EnemyBullet {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 7.0f;
    float damage = 12.0f;
    float life = 3.5f;
    Color color = {244, 74, 88, 255};
};

struct DynamiteHazard {
    Vector2 pos{0.0f, 0.0f};
    float radius = 58.0f;
    float fuse = 1.35f;
    float maxFuse = 1.35f;
    float damage = 18.0f;
};

struct FirePool {
    Vector2 pos{0.0f, 0.0f};
    float radius = 38.0f;
    float dps = 28.0f;
    float life = 2.4f;
    PlayerId owner = PlayerId::Tupi;
};

struct BountyPickup {
    enum class Kind { Coin, ExpStar, RelicChest, HealthTonic };
    Kind kind = Kind::Coin;
    Vector2 pos{0.0f, 0.0f};
    long long value = 5;
    float age = 0.0f;
};

struct LightningArc {
    Vector2 a{0.0f, 0.0f};
    Vector2 b{0.0f, 0.0f};
    float life = 0.16f;
};

enum class MatchPhase {
    SaloonLobby,
    Playing,
    LevelUpDraft,
    Victory,
    Defeat
};

enum class SimEventType {
    ShotFired,
    EnemyHit,
    EnemyCrit,
    EnemyKilled,
    DynamiteExploded,
    PlayerHurt,
    PlayerDowned,
    PlayerRevived,
    PlayerDashed,
    CoinCollected,
    ChestCollected,
    LevelUp,
    WaveCleared,
    BossSpawned,
    HighNoonTriggered,
    RelicPicked
};

struct SimEvent {
    SimEventType type = SimEventType::ShotFired;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0;
    EnemyType enemyType = EnemyType::Bandit;
    BossKind bossKind = BossKind::KaptenKaktus;
};

struct OutlawCommand {
    Vector2 move{0.0f, 0.0f};
    bool dashPressed = false;     // Action 1 in combat
    bool specialPressed = false;  // Action 2 pressed -> triggers HIGH NOON at 100%!
    bool specialHeld = false;     // Action 2 held -> +55% fast Co-op Revive!
    bool leftPressed = false;
    bool rightPressed = false;
    bool upPressed = false;
    bool downPressed = false;
    bool confirmPressed = false;  // Action 1 in menus
    bool cancelPressed = false;   // Action 2 in menus
};

const WeaponProfile& GetWeaponProfile(CowboyWeapon type);
const RelicProfile& GetRelicProfile(RelicType type);
const MetaUpgradeProfile& GetMetaUpgradeProfile(MetaUpgradeId id);
long long GetMetaUpgradeCost(MetaUpgradeId id, int currentLevel);
const char* GetBossDisplayName(BossKind kind);
std::string FormatMoney(long long amount);

class MostWantedSimulation {
public:
    explicit MostWantedSimulation(uint32_t rngSeed = 0);

    // Resets straight into Wave 1 Playing with given weapons & persistent meta-upgrade levels (tests/quick-start)
    void Reset(uint32_t rngSeed = 0,
               CowboyWeapon p1Weapon = CowboyWeapon::TwinRevolver,
               CowboyWeapon p2Weapon = CowboyWeapon::CowboyShotgun,
               const std::array<int, META_UPGRADE_COUNT>& metaLevels = {});

    // Resets into Saloon Lobby (default flow when entering from Hub)
    void ResetToSaloonLobby(uint32_t rngSeed = 0,
                            const std::array<int, META_UPGRADE_COUNT>& metaLevels = {});

    void ApplyMetaUpgrades(const std::array<int, META_UPGRADE_COUNT>& metaLevels);
    void StartRunFromLobby();
    void ContinueEndlessMode();

    void Update(float dt, const OutlawCommand& p1Cmd, const OutlawCommand& p2Cmd);

    // Direct actions (also callable from Mouse UI or tests)
    bool PickDraftChoice(PlayerId id, int choiceIdx);
    void ApplyRelicToHero(OutlawHero& hero, RelicType relic);

    // Test & QA helpers
    int SpawnEnemyDirect(EnemyType type, Vector2 pos, BossKind bossKind = BossKind::KaptenKaktus);
    void SpawnPickupDirect(BountyPickup::Kind kind, Vector2 pos, long long value = 5);
    void JumpToWave(int wave);
    void SetAutoSpawnEnabled(bool enabled) { autoSpawnEnabled_ = enabled; }
    void SetWaveTimeRemaining(float sec) { waveTimeRemaining_ = sec; }
    void SetHighNoonMeter(float val);
    void OpenDraftForShowcase();

    // Accessors
    MatchPhase GetPhase() const { return phase_; }
    int GetCurrentWave() const { return currentWave_; }
    bool IsEndlessMode() const { return endlessMode_; }
    float GetWaveTimeRemaining() const { return waveTimeRemaining_; }
    float GetWaveDuration() const { return waveDuration_; }
    float GetTotalElapsedTime() const { return totalElapsedTime_; }

    long long GetRunGoldEarned() const { return runGoldEarned_; }
    long long GetRunBounty() const { return runBounty_; }
    int GetTeamLevel() const { return teamLevel_; }
    int GetTeamExp() const { return teamExp_; }
    int GetExpToNextLevel() const { return expToNextLevel_; }
    int GetTotalKills() const { return totalKills_; }

    float GetHighNoonMeter() const { return highNoonMeter_; }
    float GetHighNoonTimer() const { return highNoonTimer_; }
    bool IsHighNoonActive() const { return highNoonTimer_ > 0.0f; }
    bool IsHighNoonReady() const { return highNoonMeter_ >= HIGH_NOON_MAX && highNoonTimer_ <= 0.0f && !heroes_[0].downed && !heroes_[1].downed; }
    bool IsBuddyLinkActive() const { return buddyLinkActive_; }
    float GetEnemyTimeScale() const { return IsHighNoonActive() ? 0.35f : 1.0f; }

    const OutlawHero& GetHero(PlayerId id) const;
    OutlawHero& GetHeroMutable(PlayerId id);
    const std::array<int, META_UPGRADE_COUNT>& GetMetaLevels() const { return metaLevels_; }
    const std::vector<EnemyEntity>& GetEnemies() const { return enemies_; }
    const std::vector<PlayerBullet>& GetPlayerBullets() const { return playerBullets_; }
    const std::vector<EnemyBullet>& GetEnemyBullets() const { return enemyBullets_; }
    const std::vector<DynamiteHazard>& GetDynamiteHazards() const { return dynamiteHazards_; }
    const std::vector<FirePool>& GetFirePools() const { return firePools_; }
    const std::vector<BountyPickup>& GetPickups() const { return pickups_; }
    const std::vector<LightningArc>& GetLightningArcs() const { return lightningArcs_; }
    const std::vector<SimEvent>& GetFrameEvents() const { return frameEvents_; }
    void ClearFrameEvents() { frameEvents_.clear(); }
    const EnemyEntity* GetActiveBoss() const;

private:
    void InitWave(int wave);
    void InitHeroStats(OutlawHero& hero, CowboyWeapon weapon);
    void OpenRelicDraft();
    void RollDraftForHero(OutlawHero& hero);

    void UpdateLobby(const std::array<OutlawCommand, PLAYER_COUNT>& cmds);
    void UpdateDraft(const std::array<OutlawCommand, PLAYER_COUNT>& cmds);
    void UpdatePlaying(float dt, const std::array<OutlawCommand, PLAYER_COUNT>& cmds);
    void UpdateHero(OutlawHero& hero, const OutlawCommand& cmd, float dt);
    void FireHeroWeapon(OutlawHero& hero, const EnemyEntity& target);
    void UpdateRevives(float dt, const std::array<OutlawCommand, PLAYER_COUNT>& cmds);
    void TriggerHighNoon(PlayerId actor);
    void UpdateWaveSpawner(float dt);
    void UpdateEnemies(float dt);
    void UpdatePlayerBullets(float dt);
    void UpdateEnemyBullets(float dt);
    void UpdateDynamiteAndFire(float dt);
    void UpdatePickups(float dt);
    void DamageHero(OutlawHero& hero, float amount);
    void DamageEnemy(EnemyEntity& enemy, float dmg, PlayerId attacker, bool isCrit, Vector2 knockDir, float knockForce, bool allowChain);
    void HandleEnemyKilled(const EnemyEntity& e, PlayerId killer);

    void SpawnEnemyAtEdge(EnemyType type);
    uint32_t NextRand();

    MatchPhase phase_ = MatchPhase::SaloonLobby;
    std::array<int, META_UPGRADE_COUNT> metaLevels_{};

    int currentWave_ = 1;
    bool endlessMode_ = false;
    bool bossSpawnedThisWave_ = false;
    float waveDuration_ = 22.0f;
    float waveTimeRemaining_ = 22.0f;
    float totalElapsedTime_ = 0.0f;

    long long runGoldEarned_ = 0;
    long long runBounty_ = 500;
    int teamLevel_ = 1;
    int teamExp_ = 0;
    int expToNextLevel_ = 10;
    int totalKills_ = 0;
    int pendingDrafts_ = 0;

    float highNoonMeter_ = 0.0f;
    float highNoonTimer_ = 0.0f;
    bool buddyLinkActive_ = false;

    float spawnTimer_ = 0.7f;
    bool autoSpawnEnabled_ = true;
    int nextEnemyId_ = 1;
    uint32_t rngState_ = 0xB0077E57u;

    std::array<OutlawHero, PLAYER_COUNT> heroes_{};
    std::vector<EnemyEntity> enemies_;
    std::vector<PlayerBullet> playerBullets_;
    std::vector<EnemyBullet> enemyBullets_;
    std::vector<DynamiteHazard> dynamiteHazards_;
    std::vector<FirePool> firePools_;
    std::vector<BountyPickup> pickups_;
    std::vector<LightningArc> lightningArcs_;
    std::vector<SimEvent> frameEvents_;
};

} // namespace mostwanted

} // namespace trp
