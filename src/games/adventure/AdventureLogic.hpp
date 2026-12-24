#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp::adventure {

constexpr int kStageCount = 5;

enum class StageId : int {
    JungleTemple = 0, // Stage 1: Hutan Pintu Kuil
    BoulderTrap = 1,  // Stage 2: Lorong Batu Gelinding
    ChasmRuins = 2,   // Stage 3: Jurang & Prasasti
    TreasureVault = 3,// Stage 4: Ruang Harta & Mesin Kuno
    BossAltar = 4     // Stage 5: Altar Boss Golem (Rakit Sambil Bertarung!)
};

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct AdventureCommand {
    float moveX = 0.0f;
    float moveZ = 0.0f;
    bool attackPressed = false; // Aksi 1 (F / K / [X])
    bool buildHeld = false;     // Aksi 2 hold (G / L / [Kotak])
    bool buildPressed = false;  // Aksi 2 edge
    bool jumpPressed = false;   // Space / RShift / [Segitiga]
};

enum class AdventureSfx : int {
    None = 0,
    BrickBreak,
    BrickClick,
    BuildComplete,
    StudPickup,
    WhipCrack,
    Jump,
    EnemyHit,
    PlayerHurt,
    BoulderRumble,
    BossRoar,
    BossStun,
    ArtifactFound,
    StageClear,
    GateOpened
};

struct AdventureEvent {
    AdventureSfx sfx = AdventureSfx::None;
    int player = -1;
    Vec3 pos{};
    int value = 0;
    std::string banner;
};

struct LegoPlayer {
    int id = 0; // 0 = Tupi (Indy Whip), 1 = Rara (Mechanic/Scholar/HighJump)
    Vec3 pos{0.0f, 0.0f, 0.0f};
    Vec3 vel{0.0f, 0.0f, 0.0f};
    float facingX = 1.0f;
    float facingZ = 0.0f;
    bool onGround = true;

    int hearts = 4;
    int maxHearts = 4;
    float invulnTimer = 0.0f;
    float respawnTimer = 0.0f;

    float attackTimer = 0.0f;
    float attackCooldown = 0.0f;
    float whipTimer = 0.0f;
    Vec3 whipTip{};
    int buildingProjectId = -1;
    float walkPhase = 0.0f;
};

enum class PropKind : int {
    Crate = 0,
    Bush,
    TempleUrn,
    CrackedPillar,
    TreasureChest
};

struct BrickProp {
    int id = 0;
    PropKind kind = PropKind::Crate;
    Vec3 pos{};
    float radius = 0.85f;
    int hp = 1;
    bool alive = true;
    int unlocksBuildId = -1;
    int studCount = 4;
    int colorIndex = 0;
};

enum class BuildKind : int {
    WoodenBridge = 0,
    StoneBarricade,
    GearLift,
    GoldenKey,
    BossCatapult,
    BossWhipCrane,
    BossSunCannon,
    PlaygroundGate
};

struct BuildProject {
    int id = 0;
    BuildKind kind = BuildKind::WoodenBridge;
    std::string label;
    Vec3 pos{};
    float radius = 2.2f;
    float progress = 0.0f;      // 0..1
    float buildDuration = 1.8f; // 0.9s when BOTH players hold build!
    bool unlocked = false;      // Bouncing bricks visible & buildable
    bool completed = false;
    bool beingBuiltByP1 = false;
    bool beingBuiltByP2 = false;
    float clickTimer = 0.0f;
    int bossPhase = -1;         // 0..2 for Boss weapons, 3 for Playground Gate
};

enum class MechKind : int {
    WhipRing = 0,       // Tupi pulls with Whip (or swings across chasm)
    WrenchPanel,        // Rara fixes with Wrench
    GlyphTablet,        // Rara solves ancient 3-symbol tablet
    SlingshotTarget,    // Rara shoots high red target
    GoldenIdol,         // Stage 2: triggers Giant Rolling Boulder!
    TwinPlateA,         // Co-op pressure plate A
    TwinPlateB          // Co-op pressure plate B
};

struct Mechanism {
    int id = 0;
    MechKind kind = MechKind::WhipRing;
    std::string label;
    Vec3 pos{};
    float radius = 1.8f;
    bool active = true;
    bool activated = false;
    float progress = 0.0f;
    int linkedBuildId = -1;
};

struct PlatformBox {
    Vec3 minPos{};
    Vec3 maxPos{};
    int colorIndex = 0;
    int requiredBuildId = -1; // -1 = always solid; >=0 = solid only when that BuildProject is completed
};

struct LegoStud {
    Vec3 pos{};
    Vec3 vel{};
    int value = 10; // 10 Silver, 100 Gold, 1000 Blue, 10000 Purple
    float life = 16.0f;
    bool collected = false;
};

struct BrickDebris {
    Vec3 pos{};
    Vec3 vel{};
    float rotY = 0.0f;
    float rotSpeed = 6.0f;
    float life = 1.6f;
    int colorIndex = 0;
};

struct Projectile {
    Vec3 pos{};
    Vec3 vel{};
    int owner = 1; // 1 = Rara slingshot, 2 = Boss Catapult/Sun beam, -1 = Boss rock
    float life = 2.0f;
    bool active = true;
};

struct RollingBoulder {
    bool enabled = false;
    bool active = false;
    bool destroyed = false;
    Vec3 pos{-10.0f, 1.9f, 0.0f};
    float speed = 4.4f;
    float radius = 1.85f;
    float rotAngle = 0.0f;
};

enum class EnemyKind : int {
    BrickSlime = 0,
    TempleGuard
};

struct LegoEnemy {
    int id = 0;
    EnemyKind kind = EnemyKind::BrickSlime;
    Vec3 pos{};
    Vec3 vel{};
    float patrolMinX = 0.0f;
    float patrolMaxX = 0.0f;
    float dir = 1.0f;
    int hp = 2;
    bool shielded = false; // Stripped by Tupi's Whip!
    bool alive = true;
    float hitFlash = 0.0f;
    float hopPhase = 0.0f;
};

enum class BossState : int {
    Inactive = 0,
    Patrol,
    TelegraphSmash,
    Shockwave,
    ThrowRocks,
    Stunned,
    Defeated
};

struct IdolGolemBoss {
    bool enabled = false;
    Vec3 pos{6.5f, 0.0f, 0.0f};
    int hp = 3;
    int maxHp = 3;
    int phase = 0; // 0 = Catapult, 1 = WhipCrane, 2 = SunCannon
    BossState state = BossState::Inactive;
    float stateTimer = 0.0f;
    float stunTimer = 0.0f;
    bool armorIntact = true;
    float hitFlash = 0.0f;

    bool shockwaveActive = false;
    float shockwaveRadius = 0.0f;
    float animTime = 0.0f;
};

struct SecretArtifact {
    Vec3 pos{};
    bool unlocked = true;
    bool collected = false;
    float bobPhase = 0.0f;
};

class AdventureWorld {
public:
    AdventureWorld();

    void LoadStage(StageId stage);
    void SetupBossDemoShowcase();
    void Step(float dt, const AdventureCommand& p1, const AdventureCommand& p2, std::vector<AdventureEvent>& events);

    // Queries
    StageId GetStage() const { return stage_; }
    static const char* GetStageName(StageId stage);
    static const char* GetStageSubtitle(StageId stage);

    const std::array<LegoPlayer, 2>& GetPlayers() const { return players_; }
    const std::vector<BrickProp>& GetProps() const { return props_; }
    const std::vector<BuildProject>& GetBuilds() const { return builds_; }
    const std::vector<Mechanism>& GetMechanisms() const { return mechanisms_; }
    const std::vector<PlatformBox>& GetPlatforms() const { return platforms_; }
    const std::vector<LegoStud>& GetStuds() const { return studs_; }
    const std::vector<BrickDebris>& GetDebris() const { return debris_; }
    const std::vector<Projectile>& GetProjectiles() const { return projectiles_; }
    const RollingBoulder& GetBoulder() const { return boulder_; }
    const std::vector<LegoEnemy>& GetEnemies() const { return enemies_; }
    const IdolGolemBoss& GetBoss() const { return boss_; }
    const SecretArtifact& GetArtifact() const { return artifact_; }

    Vec3 GetExitPos() const { return exitPos_; }
    bool IsExitOpen() const { return exitOpen_; }
    bool IsStageCleared() const { return stageCleared_; }
    int GetStudsTotal() const { return studsTotal_; }
    int GetTrueAdventurerTarget() const { return trueAdventurerTarget_; }
    bool IsTrueAdventurer() const { return studsTotal_ >= trueAdventurerTarget_; }
    const std::string& GetObjectiveText() const { return objectiveText_; }
    float GetWorldMinX() const { return worldMinX_; }
    float GetWorldMaxX() const { return worldMaxX_; }
    float GetChasmMinX() const { return chasmMinX_; }
    float GetChasmMaxX() const { return chasmMaxX_; }
    float GetElapsedTime() const { return elapsedTime_; }

private:
    void SpawnStudBurst(Vec3 origin, int count, bool includeBlue, bool includePurple = false);
    void SpawnDebrisBurst(Vec3 origin, int count, int colorIdx);
    void DamagePlayer(int pIdx, std::vector<AdventureEvent>& events);
    void UpdatePlayer(int pIdx, const AdventureCommand& cmd, float dt, std::vector<AdventureEvent>& events);
    void HandlePlayerAttack(int pIdx, std::vector<AdventureEvent>& events);
    void HandlePlayerSpecial(int pIdx, const AdventureCommand& cmd, float dt, std::vector<AdventureEvent>& events);
    void UpdateBuilds(float dt, std::vector<AdventureEvent>& events);
    void OnBuildCompleted(BuildProject& b, std::vector<AdventureEvent>& events);
    void UpdateBoulder(float dt, std::vector<AdventureEvent>& events);
    void UpdateEnemies(float dt, std::vector<AdventureEvent>& events);
    void UpdateBoss(float dt, std::vector<AdventureEvent>& events);
    void UpdateProjectiles(float dt, std::vector<AdventureEvent>& events);
    void UpdateStudsAndDebris(float dt, std::vector<AdventureEvent>& events);
    void EvaluateStageObjectives(std::vector<AdventureEvent>& events);
    bool IsOverSolidGround(float x, float z, float footY, float& outFloorY) const;
    BuildProject* FindBuildById(int id);
    const BuildProject* FindBuildById(int id) const;

    StageId stage_ = StageId::JungleTemple;
    std::array<LegoPlayer, 2> players_{};
    std::vector<BrickProp> props_;
    std::vector<BuildProject> builds_;
    std::vector<Mechanism> mechanisms_;
    std::vector<PlatformBox> platforms_;
    std::vector<LegoStud> studs_;
    std::vector<BrickDebris> debris_;
    std::vector<Projectile> projectiles_;
    RollingBoulder boulder_{};
    std::vector<LegoEnemy> enemies_;
    IdolGolemBoss boss_{};
    SecretArtifact artifact_{};

    Vec3 exitPos_{19.5f, 0.0f, 0.0f};
    bool exitOpen_ = false;
    bool stageCleared_ = false;
    int studsTotal_ = 0;
    int trueAdventurerTarget_ = 1500;
    bool trueAdventurerAnnounced_ = false;
    std::string objectiveText_;

    float worldMinX_ = -10.0f;
    float worldMaxX_ = 21.0f;
    float chasmMinX_ = 999.0f;
    float chasmMaxX_ = 999.0f;
    float elapsedTime_ = 0.0f;
    uint32_t rngState_ = 0x51A7BEEFu;

    float NextRand01();
};

} // namespace trp::adventure
