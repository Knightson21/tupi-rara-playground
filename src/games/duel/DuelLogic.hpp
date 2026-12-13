#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

namespace duel {

constexpr float ARENA_RADIUS = 5.4f;
constexpr float GRAVITY_3D = 18.5f;
constexpr int ROUNDS_TO_WIN = 2; // Best of 3
constexpr float ROUND_TIME_LIMIT = 99.0f;
constexpr int MECHA_COUNT = 4;
constexpr int ARENA_COUNT = 3;
constexpr float RAGE_HP_THRESHOLD = 0.30f;

enum class ArenaTheme : int {
    DojoTaman = 0,
    AtapKastil = 1,
    PantaiSunset = 2
};

const char* GetArenaName(ArenaTheme theme);

enum class MechaId : int {
    MechaTupi = 0,   // Kitsune-01: Mishima karate rushdown + Electric Launcher
    MechaRara = 1,   // Sakura-02: Fast acrobatic kick specialist (K-K-K)
    MechaSapi = 2,   // Rodeo-03: Heavy powerhouse + Deathfist Wall-Splat + Giant Swing Throw
    MechaKastil = 3  // Aegis-04: Shield-boxing knight (4-hit P-P-P-P rush)
};

enum class HitLevel {
    High,
    Mid,
    Low,
    Throw
};

enum class MoveAnimStyle {
    None,
    LeftJab,
    RightStraight,
    UppercutLaunch,
    SpinBackfist,
    FrontKick,
    HighKick,
    LowSweepKick,
    ShoulderRam,
    OverheadSlam,
    ShieldBash,
    ThrowSlam
};

enum class MoveId : int {
    None = 0,
    Jab1,
    Jab2,
    Jab3,
    Jab4,
    MixupKick,
    Kick1,
    Kick2,
    Kick3,
    ForwardPunch,
    ForwardKick,
    CrouchPunch,
    LowSweep,
    BackStrike,
    Throw,
    RageArt
};

struct MoveDef {
    MoveId id = MoveId::None;
    const char* name = "";
    HitLevel level = HitLevel::Mid;
    MoveAnimStyle anim = MoveAnimStyle::None;
    float startup = 0.12f;
    float active = 0.09f;
    float recovery = 0.22f;
    float damage = 10.0f;
    float range = 1.85f;
    float lungeSpeed = 2.2f;
    float pushback = 2.6f;
    float launchVelY = 0.0f;
    bool homing = false;
    bool wallSplat = false;
};

struct MechaProfile {
    MechaId id = MechaId::MechaTupi;
    const char* name = "";
    const char* codename = "";
    const char* style = "";
    const char* signatureMove = "";
    float maxHp = 100.0f;
    float walkSpeed = 4.0f;
    float sidestepSpeed = 5.6f;
    int statPower = 3;   // 1..5 for Character Select UI
    int statSpeed = 3;   // 1..5
    int statDefense = 3; // 1..5
    Color armorPrimary{WHITE};
    Color armorSecondary{WHITE};
    Color energyColor{WHITE};
};

struct DuelCommand {
    float moveX = 0.0f;         // Screen-space horizontal [-1, 1]
    bool sidestepUp = false;    // Up pressed -> 3D sidestep into background
    bool crouchHeld = false;    // Down held -> Crouch / Low Guard
    bool punchPressed = false;  // Action 1 (F / K / A)
    bool kickPressed = false;   // Action 2 (G / L / X)
    bool throwPressed = false;  // Simultaneous P + K (triggers Rage Art when HP <= 30%!)
};

enum class FighterActionState {
    Idle,
    WalkForward,
    WalkBack,
    Crouch,
    Sidestep,
    Attacking,
    BlockStun,
    HitStun,
    Airborne,
    WallSplat,
    Knockdown,
    Victory
};

struct FighterState {
    PlayerId player = PlayerId::Tupi;
    MechaId mecha = MechaId::MechaTupi;

    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    float facingYaw = 0.0f; // Radians on XZ plane, pointing toward opponent

    float hp = 100.0f;
    float maxHp = 100.0f;
    float trailHp = 100.0f;      // Classic fighting-game smooth red/yellow damage drain bar
    float trailHoldTimer = 0.0f;
    bool rageArtUsed = false;

    bool IsInRage() const {
        return !rageArtUsed && hp > 0.0f && (hp <= maxHp * RAGE_HP_THRESHOLD);
    }

    FighterActionState state = FighterActionState::Idle;

    // Active move tracking
    MoveDef currentMove{};
    float moveTimer = 0.0f;
    bool moveHitConnected = false;
    Vector3 attackDir{1.0f, 0.0f, 0.0f}; // Locked direction at startup (allows 3D sidestep whiffing!)
    MoveId bufferedMove = MoveId::None;

    // 3D Sidestep
    float sidestepTimer = 0.0f;
    Vector3 sidestepDir{0.0f, 0.0f, 1.0f};

    // Hit / Block / Wall / Knockdown timers
    float stunTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float wallSplatTimer = 0.0f;
    float knockdownTimer = 0.0f;
    bool isCrouching = false;
    bool isGuardActive = false;

    // Combo tracking (when attacking opponent)
    int comboHits = 0;
    int comboDamage = 0;
    float comboDisplayTimer = 0.0f;
    int totalHitsLanded = 0;
    int maxCombo = 0;

    // Smooth animation phase
    float animTime = 0.0f;
};

enum class DuelEventType {
    HitLanded,
    CounterHit,
    LauncherHit,
    LowHit,
    ThrowLanded,
    RageArtUsed,
    HitBlocked,
    WallSplat,
    SidestepEvade,
    RoundEnded,
    MatchEnded
};

struct DuelEvent {
    DuelEventType type;
    Vector3 pos{0.0f, 1.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0;
    const char* label = "";
};

class DuelSimulation {
public:
    DuelSimulation();

    static const MechaProfile& GetProfile(MechaId id);
    static MoveDef GetMove(MechaId mecha, MoveId move);

    void SetMechaSelection(MechaId p1Mecha, MechaId p2Mecha);
    void SetArena(ArenaTheme arena) { arenaTheme_ = arena; }
    ArenaTheme GetArena() const { return arenaTheme_; }
    void ResetMatch();
    void StartRound();
    void Update(float dt, const DuelCommand& p1Cmd, const DuelCommand& p2Cmd);

    const FighterState& GetFighter(PlayerId id) const;
    FighterState& GetFighterMutable(PlayerId id);

    int GetRoundNumber() const { return roundNumber_; }
    int GetRoundsWon(PlayerId id) const { return roundsWon_[static_cast<int>(id)]; }
    float GetRoundTimer() const { return roundTimer_; }
    float GetRoundBannerTimer() const { return roundBannerTimer_; }
    float GetHitstopTimer() const { return hitstopTimer_; }
    float GetArenaCameraYaw() const { return arenaCameraYaw_; }
    bool IsRoundOver() const { return roundOver_; }
    bool IsMatchOver() const { return matchOver_; }
    bool WasPerfectRound() const { return perfectRound_; }
    PlayerId GetRoundWinner() const { return roundWinner_; }
    PlayerId GetMatchWinner() const { return matchWinner_; }
    const std::vector<DuelEvent>& GetFrameEvents() const { return frameEvents_; }

private:
    void UpdateFighter(int idx, float dt, const DuelCommand& cmd, Vector3 toOpp, Vector3 sidestepAxis);
    MoveId ChooseMove(const FighterState& f, const DuelCommand& cmd, float forwardInput) const;
    void StartMove(FighterState& f, MoveId moveId, Vector3 dirToOpp);
    void ResolveAttacks();
    void ApplyCleanHit(int atkIdx, int vicIdx, const MoveDef& mv, bool counterHit, Vector3 hitPos);
    void FinishRound(PlayerId winner);

    ArenaTheme arenaTheme_ = ArenaTheme::DojoTaman;
    std::array<MechaId, PLAYER_COUNT> selectedMechas_{MechaId::MechaTupi, MechaId::MechaRara};
    std::array<FighterState, PLAYER_COUNT> fighters_{};
    std::array<int, PLAYER_COUNT> roundsWon_{0, 0};

    int roundNumber_ = 1;
    float roundTimer_ = ROUND_TIME_LIMIT;
    float roundBannerTimer_ = 0.0f;
    float roundTransitionTimer_ = 0.0f;
    float hitstopTimer_ = 0.0f;
    float arenaCameraYaw_ = 0.0f;

    bool roundOver_ = false;
    bool matchOver_ = false;
    bool perfectRound_ = false;
    PlayerId roundWinner_ = PlayerId::Tupi;
    PlayerId matchWinner_ = PlayerId::Tupi;

    std::vector<DuelEvent> frameEvents_;
};

} // namespace duel

} // namespace trp
