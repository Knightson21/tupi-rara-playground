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
constexpr float FORTRESS_MAX_HP = 220.0f;
constexpr float FORTRESS_BASE_REPAIR_RATE = 20.0f;

constexpr int TARGET_WAVES = 6;
constexpr int WEAPON_COUNT = 6;
constexpr int MAX_WEAPON_SLOTS = 4;
constexpr int MAX_WEAPON_TIER = 4;
constexpr int SHOP_OFFER_COUNT = 4;

constexpr float REVIVE_RADIUS = 86.0f;
constexpr float REVIVE_DURATION = 1.9f;
constexpr float BUDDY_LINK_RADIUS = 240.0f;
constexpr float BUDDY_COMBO_MAX = 100.0f;
constexpr float BUDDY_NOVA_RADIUS = 330.0f;
constexpr float BUDDY_NOVA_DAMAGE = 115.0f;

constexpr float PLAYER_RADIUS = 17.0f;
constexpr float PLAYER_BASE_MAX_HP = 100.0f;
constexpr float PLAYER_BASE_SPEED = 240.0f;
constexpr float PLAYER_BASE_MAGNET = 135.0f;

constexpr float DASH_SPEED = 650.0f;
constexpr float DASH_DURATION = 0.18f;
constexpr float DASH_BASE_COOLDOWN = 2.0f;

enum class WeaponType : int {
    Slingshot = 0,     // Ketapel Biji (Ranged, Bounce!)
    StarSMG = 1,       // Pistol Bintang (Ranged, Super Fast!)
    BubbleShotgun = 2, // Shotgun Gelembung (Ranged, 5-Pellet Spread!)
    WoodSword = 3,     // Pedang Kayu (Melee, Wide Slash + Knockback!)
    ZapWand = 4,       // Tongkat Petir (Elemental, Piercing Bolt!)
    FortHammer = 5     // Palu Benteng (Melee, Heavy Shockwave + Repair Bonus!)
};

struct WeaponProfile {
    WeaponType type = WeaponType::Slingshot;
    const char* name = "";
    const char* tag = "";
    const char* desc = "";
    bool isMelee = false;
    float baseDamage = 18.0f;
    float baseCooldown = 0.55f;
    float range = 400.0f;
    float projSpeed = 540.0f;
    int pellets = 1;
    float spreadAngle = 0.0f;
    int basePierce = 0;
    int baseBounce = 0;
    float knockback = 12.0f;
    float meleeArcHalf = 1.1f;
    float shockwaveRadius = 0.0f;
    int baseCost = 14;
    int statDmg = 3;   // 1..5 UI bars
    int statSpd = 3;   // 1..5 UI bars
    int statRng = 3;   // 1..5 UI bars
    Color accentColor = WHITE;
};

struct WeaponSlot {
    WeaponType type = WeaponType::Slingshot;
    int tier = 1; // 1 (Putih) .. 4 (Emas)
    float cooldown = 0.0f;
    float swingAnim = 0.0f; // 1 -> 0 attack animation decay
    float aimAngle = 0.0f;
    Vector2 worldPos{0.0f, 0.0f};
};

enum class ShopOfferKind : int {
    Weapon = 0,
    TurboBoots = 1,
    PowerGlove = 2,
    RapidCog = 3,
    CritGlasses = 4,
    MagnetCharm = 5,
    FortressPlate = 6,
    BerryHeart = 7
};

struct ShopOffer {
    ShopOfferKind kind = ShopOfferKind::Weapon;
    WeaponType weaponType = WeaponType::Slingshot;
    int weaponTier = 1;
    const char* title = "";
    const char* desc = "";
    int cost = 12;
    bool purchased = false;
    Color accentColor = WHITE;
};

enum class EnemyType : int {
    Swarm = 0,   // Fast green slime/goblin
    Raider = 1,  // Agile crimson hero-hunter
    Brute = 2,   // Heavy armored siege brute
    Spitter = 3, // Ranged shooter imp (fires crimson orbs!)
    Boss = 4     // Wave 6+ Siege King Boss!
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

    // Brotato-style stats
    float moveSpeed = PLAYER_BASE_SPEED;
    float damageMult = 1.0f;
    float attackSpeedMult = 1.0f;
    float critChance = 0.08f;
    float magnetRadius = PLAYER_BASE_MAGNET;
    float materialBonusMult = 1.0f;
    float repairRate = FORTRESS_BASE_REPAIR_RATE;
    float dashCooldownMax = DASH_BASE_COOLDOWN;

    // Orbiting weapons (up to 4 slots, Tier 1-4 auto-merge!)
    std::vector<WeaponSlot> weapons;
    float weaponOrbitAngle = 0.0f;

    // Economy
    int materials = 0;
    int kills = 0;

    // Action timers
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    float invulnTimer = 0.0f;
    float hurtFlash = 0.0f;
    bool isRepairing = false;
    bool nearFortress = false;
    float walkPhase = 0.0f;
    bool isMoving = false;

    // Pre-run Weapon Select state
    int weaponSelectCursor = 0;
    bool weaponSelectReady = false;

    // Inter-wave Shop state (cursor: 0..3 = offer cards, 4 = Reroll, 5 = Ready Next Wave)
    std::array<ShopOffer, SHOP_OFFER_COUNT> shopOffers{};
    int shopCursor = 0;
    bool shopReady = false;
    int rerollCost = 5;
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
    float shootCooldown = 1.6f;
    float specialTimer = 3.5f;
    float hitFlash = 0.0f;
    float animPhase = 0.0f;
    int materialValue = 2;
};

struct ProjectileEntity {
    PlayerId owner = PlayerId::Tupi;
    WeaponType weaponType = WeaponType::Slingshot;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 6.0f;
    float damage = 18.0f;
    float knockback = 10.0f;
    float life = 1.25f;
    int pierceLeft = 0;
    int bounceLeft = 0;
    int lastHitEnemyId = -1;
    bool isCrit = false;
    Color color = WHITE;
};

struct EnemyProjectile {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float radius = 7.5f;
    float damage = 12.0f;
    float life = 3.2f;
};

struct MeleeSlashEffect {
    Vector2 pos{0.0f, 0.0f};
    float angle = 0.0f;
    float range = 130.0f;
    float arcHalfAngle = 1.1f;
    float shockwaveRadius = 0.0f;
    Color color = WHITE;
    float life = 0.18f;
    float maxLife = 0.18f;
};

struct MaterialGem {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    int value = 2;
    float age = 0.0f;
};

enum class MatchPhase {
    WeaponSelect,
    Playing,
    Shop,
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
    MeleeSwung,
    EnemyHit,
    EnemyCrit,
    EnemyKilled,
    PlayerHurt,
    PlayerDowned,
    PlayerRevived,
    PlayerDashed,
    FortressHit,
    FortressRepaired,
    MaterialCollected,
    LevelUp,
    WaveCleared,
    BossSpawned,
    ItemPurchased,
    WeaponMerged,
    BuddyComboTriggered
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
    bool dashPressed = false;    // Action 1 in combat
    bool repairHeld = false;     // Action 2 held in combat (also boosts Revive speed!)
    bool comboPressed = false;   // Action 2 pressed when Buddy Combo meter == 100% -> Kombo Berdua!
    bool leftPressed = false;
    bool rightPressed = false;
    bool upPressed = false;
    bool downPressed = false;
    bool confirmPressed = false; // Action 1 in menus
    bool cancelPressed = false;  // Action 2 in menus (unready / reroll)
};

const WeaponProfile& GetWeaponProfile(WeaponType type);
Color GetTierColor(int tier);
const char* GetTierName(int tier);

class BentengSimulation {
public:
    explicit BentengSimulation(uint32_t rngSeed = 0);

    // Resets straight into Playing wave 1 with specified starter weapons (great for tests/quick-start)
    void Reset(uint32_t rngSeed = 0,
               WeaponType p1Start = WeaponType::Slingshot,
               WeaponType p2Start = WeaponType::StarSMG);

    // Resets into Pre-Run Weapon Select screen (default flow when entering Benteng from Hub)
    void ResetToWeaponSelect(uint32_t rngSeed = 0);

    // Advance one simulation frame
    void Update(float dt, const HeroCommand& p1Cmd, const HeroCommand& p2Cmd);

    // Explicit transitions & shop actions (also callable directly from Mouse UI or tests!)
    void StartWaveFromSelectedWeapons();
    void ContinueEndlessMode();
    bool BuyShopOffer(PlayerId id, int offerIndex);
    bool RerollShop(PlayerId id);
    void SetShopReady(PlayerId id, bool ready);
    bool AddOrMergeWeapon(HeroState& hero, WeaponType type, int tier);
    bool CanAcquireWeapon(const HeroState& hero, WeaponType type, int tier) const;

    // Direct test/debug spawners
    int SpawnEnemyDirect(EnemyType type, Vector2 pos);
    void SpawnMaterialGemDirect(Vector2 pos, int value);

    // Accessors
    MatchPhase GetPhase() const { return phase_; }
    DefeatReason GetDefeatReason() const { return defeatReason_; }
    int GetCurrentWave() const { return currentWave_; }
    bool IsEndlessMode() const { return endlessMode_; }
    float GetWaveTimeRemaining() const { return waveTimeRemaining_; }
    float GetWaveDuration() const { return waveDuration_; }
    float GetTotalElapsedTime() const { return totalElapsedTime_; }

    float GetFortressHp() const { return fortressHp_; }
    float GetFortressMaxHp() const { return fortressMaxHp_; }
    float GetFortressHurtFlash() const { return fortressHurtFlash_; }

    int GetTeamLevel() const { return teamLevel_; }
    int GetTeamExp() const { return teamExp_; }
    int GetExpToNextLevel() const { return expToNextLevel_; }
    int GetTotalKills() const { return totalKills_; }

    float GetBuddyComboMeter() const { return buddyComboMeter_; }
    bool IsBuddyLinkActive() const { return buddyLinkActive_; }
    bool IsBuddyComboReady() const { return buddyComboMeter_ >= BUDDY_COMBO_MAX && !heroes_[0].downed && !heroes_[1].downed; }
    float GetBuddyNovaFlash() const { return buddyNovaFlash_; }
    Vector2 GetBuddyNovaPos() const { return buddyNovaPos_; }
    void SetBuddyComboMeter(float value);

    const HeroState& GetHero(PlayerId id) const;
    HeroState& GetHeroMutable(PlayerId id);
    const std::vector<EnemyEntity>& GetEnemies() const { return enemies_; }
    const std::vector<ProjectileEntity>& GetProjectiles() const { return projectiles_; }
    const std::vector<EnemyProjectile>& GetEnemyProjectiles() const { return enemyProjectiles_; }
    const std::vector<MeleeSlashEffect>& GetMeleeSlashes() const { return meleeSlashes_; }
    const std::vector<MaterialGem>& GetMaterialGems() const { return materialGems_; }
    const std::vector<SimEvent>& GetFrameEvents() const { return frameEvents_; }

    const EnemyEntity* GetActiveBoss() const;

    // Deterministic test helpers
    void SetFortressHp(float hp);
    void SetWaveTimeRemaining(float sec) { waveTimeRemaining_ = sec; }
    void SetAutoSpawnEnabled(bool enabled) { autoSpawnEnabled_ = enabled; }
    void JumpToWave(int wave);

private:
    void InitWave(int wave);
    void EnterShopPhase();
    void GenerateShopOffersFor(HeroState& hero);

    void UpdateWeaponSelect(const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void UpdateShop(const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void UpdatePlaying(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void UpdateHero(HeroState& hero, const HeroCommand& cmd, float dt);
    void UpdateHeroWeapons(HeroState& hero, float dt);
    void FireWeaponSlot(HeroState& hero, WeaponSlot& slot, const EnemyEntity& target);
    void UpdateRevives(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds);
    void TriggerBuddyCombo(PlayerId actor);
    void UpdateWaveSpawner(float dt);
    void UpdateEnemies(float dt);
    void UpdateProjectiles(float dt);
    void UpdateEnemyProjectiles(float dt);
    void UpdateMaterialGems(float dt);
    void DamageHero(HeroState& hero, float amount);
    void HandleEnemyKilled(const EnemyEntity& e, PlayerId killer);

    void SpawnEnemyAtEdge(EnemyType type);
    uint32_t NextRand();

    MatchPhase phase_ = MatchPhase::WeaponSelect;
    DefeatReason defeatReason_ = DefeatReason::None;

    int currentWave_ = 1;
    bool endlessMode_ = false;
    bool bossSpawnedThisWave_ = false;
    float waveDuration_ = 22.0f;
    float waveTimeRemaining_ = 22.0f;
    float totalElapsedTime_ = 0.0f;

    float fortressHp_ = FORTRESS_MAX_HP;
    float fortressMaxHp_ = FORTRESS_MAX_HP;
    float fortressHurtFlash_ = 0.0f;
    float repairEventTimer_ = 0.0f;

    float buddyComboMeter_ = 0.0f;
    bool buddyLinkActive_ = false;
    float buddyNovaFlash_ = 0.0f;
    Vector2 buddyNovaPos_ = FORTRESS_POS;

    int teamLevel_ = 1;
    int teamExp_ = 0;
    int expToNextLevel_ = 10;
    int totalKills_ = 0;

    float spawnTimer_ = 0.8f;
    bool autoSpawnEnabled_ = true;
    int nextEnemyId_ = 1;
    uint32_t rngState_ = 0x51A7C0DEu;

    std::array<HeroState, PLAYER_COUNT> heroes_{};
    std::vector<EnemyEntity> enemies_;
    std::vector<ProjectileEntity> projectiles_;
    std::vector<EnemyProjectile> enemyProjectiles_;
    std::vector<MeleeSlashEffect> meleeSlashes_;
    std::vector<MaterialGem> materialGems_;
    std::vector<SimEvent> frameEvents_;
};

} // namespace benteng

} // namespace trp
