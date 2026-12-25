#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp {

namespace zombie {

constexpr int ROWS = 5;
constexpr int COLS = 9;

constexpr float LAWN_LEFT   = 204.0f;
constexpr float LAWN_TOP    = 132.0f;
constexpr float CELL_W      = 104.0f;
constexpr float CELL_H      = 102.0f;
constexpr float LAWN_RIGHT  = LAWN_LEFT + COLS * CELL_W;  // 1140.0f
constexpr float LAWN_BOTTOM = LAWN_TOP + ROWS * CELL_H;   // 642.0f

constexpr int PLANT_COUNT = 8;
constexpr int ZOMBIE_TYPE_COUNT = 7;
constexpr int ADVENTURE_LEVEL_COUNT = 50; // 5 Worlds x 10 Levels (1-1 .. 5-10)
constexpr int SURVIVAL_MODE_COUNT = 11;   // 5 Normal + 5 Hard + 1 Pool Endless
constexpr int POOL_ROW = 2;
constexpr int LILYPAD_EXTRA_SUN = 25;

constexpr int STARTING_SUN = 150;
constexpr int SUN_ORB_VALUE = 25;
constexpr float HERO_SPEED = 248.0f;
constexpr float HERO_RADIUS = 18.0f;
constexpr float HERO_MAX_HP = 100.0f;
constexpr float SUN_MAGNET_RADIUS = 84.0f;
constexpr float HERO_REVIVE_RADIUS = 72.0f;

enum class LawnBiome : int {
    Day   = 0, // World 1: Halaman Siang
    Night = 1, // World 2: Halaman Malam (Batu Nisan, tanpa Sun langit)
    Pool  = 2, // World 3: Kolam Renang Siang (Jalur tengah kolam + Teratai)
    Fog   = 3, // World 4: Kolam Malam Berkabut (Kabut + Lentera Tupi/Rara)
    Roof  = 4  // World 5: Atap Rumah Sunset (Pot Bunga + Ambush + Dr. Zomboss 5-10)
};

const char* GetBiomeName(LawnBiome biome);

enum class PlantType : int {
    Sunflower  = 0, // 50 Sun  - Produces +25 Sun periodically
    Peashooter = 1, // 100 Sun - Fires green peas (22 dmg)
    SnowPea    = 2, // 175 Sun - Fires frost peas (22 dmg + 50% chill slow)
    WallNut    = 3, // 50 Sun  - Heavy barrier (380 HP, First-Aid repairable)
    CherryBomb = 4, // 150 Sun - 3x3 instant explosion (300 dmg)
    Repeater   = 5, // 200 Sun - Fires 2 peas per volley (44 dmg)
    PotatoMine = 6, // 25 Sun  - Arms in 5s, explodes on contact (360 dmg!)
    Jalapeno   = 7  // 125 Sun - Burns entire row (320 dmg) & melts Fog!
};

struct PlantSpec {
    PlantType type = PlantType::Sunflower;
    const char* name = "";
    const char* shortName = "";
    const char* desc = "";
    int sunCost = 50;
    float cooldown = 5.0f;
    float maxHp = 80.0f;
    float actionInterval = 1.5f;
    Color accentColor = WHITE;
};

const PlantSpec& GetPlantSpec(PlantType type);

enum class ZombieType : int {
    Basic      = 0, // Classic garden zombie
    Conehead   = 1, // Traffic-cone armor
    Buckethead = 2, // Iron-bucket heavy armor
    Football   = 3, // Fast sprinter with red helmet
    Newspaper  = 4, // Newspaper shield -> enrages & sprints when broken!
    Gargantuar = 5, // Towering giant zombie with heavy slam
    Zomboss    = 6  // Level 5-10 Rooftop Mecha Boss!
};

struct ZombieInfoSpec {
    ZombieType type = ZombieType::Basic;
    const char* name = "";
    const char* desc = "";
    float baseHp = 95.0f;
    float baseSpeed = 24.0f;
};

const ZombieInfoSpec& GetZombieInfoSpec(ZombieType type);

struct AdventureLevelSpec {
    int levelNumber = 1;       // 1..50
    int world = 1;             // 1..5
    int stage = 1;             // 1..10
    char code[8] = "1-1";
    const char* worldName = "Halaman Siang";
    const char* subtitle = "";
    LawnBiome biome = LawnBiome::Day;
    int totalFlags = 1;        // 1..4 Flags
    float secondsPerFlag = 62.0f;
    int startingSun = STARTING_SUN;
    bool hasSkySun = true;
    bool hasPoolLane = false;
    bool hasFog = false;
    bool hasGraves = false;
    bool isBossLevel = false;
    float hpMultiplier = 1.0f;
    float spawnInterval = 4.5f;
};

struct SurvivalModeSpec {
    int id = 0;                // 0..10
    const char* name = "";
    const char* shortName = "";
    const char* tierLabel = "";
    const char* desc = "";
    LawnBiome biome = LawnBiome::Day;
    int targetFlags = 5;       // 5 = Normal, 10 = Hard, 0 = Infinite Endless
    bool isHard = false;
    bool isEndless = false;
    int startingSun = 200;
    float secondsPerFlag = 54.0f;
    bool hasSkySun = true;
    bool hasPoolLane = false;
    bool hasFog = false;
    bool hasGraves = false;
};

const AdventureLevelSpec& GetAdventureLevelSpec(int level1To50);
const SurvivalModeSpec& GetSurvivalModeSpec(int survivalId0To10);

struct PlantEntity {
    int id = 0;
    PlantType type = PlantType::Sunflower;
    int row = 0;
    int col = 0;
    float hp = 80.0f;
    float maxHp = 80.0f;
    float actionTimer = 0.0f;
    float burstTimer = 0.0f; // Repeater 2nd pea delay
    int burstRemaining = 0;
    float hurtFlash = 0.0f;
    float animPhase = 0.0f;
    bool exploded = false;
    bool armed = true;       // PotatoMine starts false, arms after 5s!
    bool onLilyPad = false;  // Auto-placed Lily Pad on Pool row
    bool onFlowerPot = false; // Auto-placed Flower Pot on Roof biome
};

struct GraveStone {
    int row = 0;
    int col = 0;
    int style = 0;
};

struct FlameRow {
    int row = 0;
    float life = 0.75f;
    float maxLife = 0.75f;
};

struct ZombieEntity {
    int id = 0;
    ZombieType type = ZombieType::Basic;
    int row = 0;
    float x = 0.0f;
    float y = 0.0f;
    float hp = 95.0f;
    float maxHp = 95.0f;
    float baseSpeed = 24.0f;
    float biteDps = 22.0f;
    float radius = 20.0f;
    float chillTimer = 0.0f;
    float knockbackVelX = 0.0f;
    float hitFlash = 0.0f;
    float animPhase = 0.0f;
    bool isBiting = false;
    bool enraged = false;      // Newspaper zombie after paper breaks!
    bool inPool = false;       // Wearing yellow rubber ducky tube on Pool row!
    float bossActionTimer = 0.0f; // Zomboss summon / stomp cadence
};

enum class ProjKind {
    Pea,
    FrostPea,
    Acorn,   // Tupi active ranged bonus
    Carrot   // Rara active ranged shot (slight chill!)
};

struct LawnProjectile {
    ProjKind kind = ProjKind::Pea;
    int row = 0;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{460.0f, 0.0f};
    float damage = 22.0f;
    float radius = 8.0f;
    float chillDuration = 0.0f;
    float life = 3.0f;
};

struct SunOrb {
    int id = 0;
    Vector2 pos{0.0f, 0.0f};
    float targetY = 300.0f;
    Vector2 vel{0.0f, 0.0f};
    int value = SUN_ORB_VALUE;
    float life = 13.0f;
    bool fromSky = true;
};

enum class MowerState {
    Ready,
    Running,
    Spent
};

struct LawnMower {
    int row = 0;
    float x = LAWN_LEFT - 34.0f;
    MowerState state = MowerState::Ready;
};

struct SlashArc {
    Vector2 pos{0.0f, 0.0f};
    float angle = 0.0f;
    float radius = 82.0f;
    Color color = WHITE;
    float life = 0.20f;
    float maxLife = 0.20f;
};

struct HeroGardener {
    PlayerId id = PlayerId::Tupi;
    Vector2 pos{0.0f, 0.0f};
    Vector2 facing{1.0f, 0.0f};
    float hp = HERO_MAX_HP;
    float maxHp = HERO_MAX_HP;
    float dizzyTimer = 0.0f; // Brief KO stun (auto recovers or fast-revived by partner)
    float invulnTimer = 0.0f;
    float hurtFlash = 0.0f;

    int selectedPlant = 0; // 0..PLANT_COUNT-1
    std::array<float, PLANT_COUNT> seedCooldowns{};

    int hoverRow = 2;
    int hoverCol = 1;
    bool onLawn = true;

    float attackCooldown = 0.0f;
    float swingTimer = 0.0f;
    float plantAnimTimer = 0.0f;
    float walkPhase = 0.0f;
    bool isMoving = false;

    int plantsPlanted = 0;
    int zombieKills = 0;
};

struct GardenerCommand {
    Vector2 move{0.0f, 0.0f};
    bool plantPressed = false;      // Action 1: Plant selected seed at hero's tile
    bool attackPressed = false;     // Action 2: Direct melee/ranged hero attack vs zombies!
    bool prevSeedPressed = false;   // Cycle seed left (Q / U / LB)
    bool nextSeedPressed = false;   // Cycle seed right (E / O / RB)
    int directSelectSeed = -1;      // Optional direct 0..7 pick (number keys or Mouse click)
};

enum class GameMode {
    Classic,       // Legacy / Quick 2-Flag Day Classic (kept for test compatibility)
    Endless,       // Survival Endless (infinite escalating flags)
    Adventure,     // 50-Level Classic PvZ Adventure (1-1 .. 5-10)
    SurvivalFixed  // 10 Classic PvZ Survival Stages (5 Normal + 5 Hard)
};

enum class MatchPhase {
    Playing,
    Victory,
    Defeat
};

enum class ZombieEventType {
    PlantPlaced,
    PlantEaten,
    CherryExploded,
    PotatoExploded,
    JalapenoBurned,
    PeaFired,
    HeroAttacked,
    ZombieHit,
    ZombieKilled,
    SunCollected,
    MowerTriggered,
    MowerRestored,
    HugeWaveStarted,
    EndlessFlagCleared,
    BossSpawned,
    HeroDizzy,
    HeroRecovered
};

struct ZombieEvent {
    ZombieEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0;
};

class ZombieSimulation {
public:
    explicit ZombieSimulation(uint32_t rngSeed = 0, GameMode mode = GameMode::Classic);

    // Classic legacy reset (preserves 100% compatibility with existing tests!)
    void Reset(uint32_t rngSeed = 0, GameMode mode = GameMode::Classic);

    // New Classic PvZ 50-Level Adventure & 11-Mode Survival launchers!
    void StartAdventureLevel(int level1To50, uint32_t rngSeed = 0);
    void StartSurvivalMode(int survivalId0To10, uint32_t rngSeed = 0);

    void ContinueToEndless(); // Seamlessly keep Classic/Survival Victory lawn & enter Endless!
    void Update(float dt, const GardenerCommand& p1Cmd, const GardenerCommand& p2Cmd);

    // Direct actions (also callable from Mouse clicks or deterministic unit tests)
    bool TryPlantAt(PlayerId actor, PlantType type, int row, int col);
    bool CollectSunAtPoint(Vector2 pt, float radius = 38.0f);
    int SpawnZombieDirect(ZombieType type, int row, float x = LAWN_RIGHT + 26.0f);
    void SpawnSunDirect(Vector2 pos, float targetY, int value = SUN_ORB_VALUE, bool fromSky = false);

    // Coordinate & cost helpers
    static Vector2 GetCellCenter(int row, int col);
    static bool WorldToCell(Vector2 pos, int& outRow, int& outCol);
    int GetEffectivePlantCost(PlantType type, int row) const;
    bool HasGraveAt(int row, int col) const;

    // Accessors
    GameMode GetMode() const { return mode_; }
    bool IsEndless() const { return mode_ == GameMode::Endless; }
    bool IsAdventure() const { return mode_ == GameMode::Adventure; }
    bool IsSurvival() const { return mode_ == GameMode::SurvivalFixed || mode_ == GameMode::Endless; }
    int GetAdventureLevel() const { return adventureLevel_; }
    int GetSurvivalId() const { return survivalId_; }
    LawnBiome GetBiome() const { return biome_; }
    bool HasPoolLane() const { return hasPoolLane_; }
    bool HasFog() const { return hasFog_; }
    bool HasSkySun() const { return hasSkySun_; }
    float GetFogClearTimer() const { return fogClearTimer_; }
    bool IsBossLevel() const { return isBossLevel_; }
    int GetTotalFlags() const { return totalFlags_; }
    std::string GetModeHeaderTitle() const;

    MatchPhase GetPhase() const { return phase_; }
    int GetSun() const { return sun_; }
    void SetSun(int val) { sun_ = val; }
    float GetWaveProgress() const; // 0.0 .. 1.0
    int GetFlagsCompleted() const { return flagsTriggered_; }
    int GetEndlessFlag() const { return endlessFlag_; }
    int GetFlagsSurvived() const { return flagsSurvived_; }
    bool IsInEndlessBreather() const { return endlessBreatherTimer_ > 0.0f; }
    float GetEndlessBreatherTimer() const { return endlessBreatherTimer_; }
    bool IsFinalWaveSpawned() const { return finalWaveSpawned_; }
    float GetElapsedTime() const { return elapsedTime_; }
    int GetTotalZombiesKilled() const { return totalZombiesKilled_; }
    int GetTotalPlantsPlanted() const { return totalPlantsPlanted_; }
    int GetTotalSunCollected() const { return totalSunCollected_; }

    const HeroGardener& GetHero(PlayerId id) const { return heroes_[static_cast<int>(id)]; }
    HeroGardener& GetHeroMutable(PlayerId id) { return heroes_[static_cast<int>(id)]; }
    const std::vector<PlantEntity>& GetPlants() const { return plants_; }
    const std::vector<ZombieEntity>& GetZombies() const { return zombies_; }
    const std::vector<LawnProjectile>& GetProjectiles() const { return projectiles_; }
    const std::vector<SunOrb>& GetSunOrbs() const { return suns_; }
    const std::array<LawnMower, ROWS>& GetMowers() const { return mowers_; }
    const std::vector<SlashArc>& GetSlashArcs() const { return slashArcs_; }
    const std::vector<GraveStone>& GetGraves() const { return graves_; }
    const std::vector<FlameRow>& GetFlameRows() const { return flameRows_; }
    const std::vector<ZombieEvent>& GetFrameEvents() const { return frameEvents_; }

    // Test helpers
    void SetAutoSpawnEnabled(bool enabled) { autoSpawnEnabled_ = enabled; }
    void ForceFinalWaveClearedCheck() { finalWaveSpawned_ = true; elapsedTime_ = 600.0f; }
    void AdvanceEndlessToHugeWave();

private:
    void InitCommonState(uint32_t rngSeed);
    void SpawnBiomeGraves(int count);
    PlantEntity* FindPlantAt(int row, int col);
    bool HasZombieAheadInRow(int row, float fromX) const;
    void UpdateHero(HeroGardener& h, const GardenerCommand& cmd, float dt);
    void PerformHeroAttack(HeroGardener& h);
    void UpdatePlants(float dt);
    void DetonateCherryBomb(const PlantEntity& bomb);
    void DetonatePotatoMine(const PlantEntity& mine);
    void DetonateJalapeno(const PlantEntity& pepper);
    void UpdateZombies(float dt);
    void UpdateProjectiles(float dt);
    void UpdateSuns(float dt);
    void UpdateMowers(float dt);
    void UpdateWaveDirector(float dt);
    void UpdateEndlessWaveDirector(float dt);
    void SpawnHugeWave(int flagNumber);
    void RestoreSpentMowers(int flagNumber);
    ZombieType PickWaveZombie(int flagIndex, bool isHuge) ;
    uint32_t NextRand();

    GameMode mode_ = GameMode::Classic;
    int adventureLevel_ = 1;       // 1..50 when mode_ == Adventure
    int survivalId_ = 0;           // 0..10 when mode_ == SurvivalFixed / Endless
    LawnBiome biome_ = LawnBiome::Day;
    int totalFlags_ = 2;           // Target flags for Classic / Adventure / SurvivalFixed
    float secondsPerFlag_ = 52.0f;
    bool hasSkySun_ = true;
    bool hasPoolLane_ = false;
    bool hasFog_ = false;
    bool isBossLevel_ = false;
    bool bossSpawned_ = false;
    float hpMultiplier_ = 1.0f;
    float baseSpawnInterval_ = 4.6f;
    float fogClearTimer_ = 0.0f;

    MatchPhase phase_ = MatchPhase::Playing;
    int sun_ = STARTING_SUN;
    float elapsedTime_ = 0.0f;
    float skySunTimer_ = 4.5f;
    float zombieSpawnTimer_ = 4.2f;
    int flagsTriggered_ = 0;
    bool finalWaveSpawned_ = false;
    bool autoSpawnEnabled_ = true;

    // Flag-based cycle state (used by Endless AND SurvivalFixed!)
    int endlessFlag_ = 1;            // Active Flag wave number (1, 2, 3, ...)
    int flagsSurvived_ = 0;          // Total completed Flag waves!
    float endlessCycleTimer_ = 0.0f; // 0 .. secondsPerFlag_
    bool endlessHugeSpawned_ = false;
    float endlessBreatherTimer_ = 0.0f;

    int totalZombiesKilled_ = 0;
    int totalPlantsPlanted_ = 0;
    int totalSunCollected_ = 0;
    int nextId_ = 1;
    uint32_t rngState_ = 0x9F2B7C11u;

    std::array<HeroGardener, PLAYER_COUNT> heroes_{};
    std::array<LawnMower, ROWS> mowers_{};
    std::vector<PlantEntity> plants_;
    std::vector<ZombieEntity> zombies_;
    std::vector<LawnProjectile> projectiles_;
    std::vector<SunOrb> suns_;
    std::vector<SlashArc> slashArcs_;
    std::vector<GraveStone> graves_;
    std::vector<FlameRow> flameRows_;
    std::vector<ZombieEvent> frameEvents_;
};

} // namespace zombie

} // namespace trp
