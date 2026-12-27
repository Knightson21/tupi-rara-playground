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
constexpr int FIGHTER_COUNT = 14;
constexpr int ARENA_COUNT = 3;
constexpr float RAGE_HP_THRESHOLD = 0.30f;

enum class ArenaTheme : int {
    DojoTaman = 0,
    AtapKastil = 1,
    PantaiSunset = 2
};

const char* GetArenaName(ArenaTheme theme);

enum class FighterId : int {
    Ryuji   = 0,  // Karate Mishima (Kazuya/Jin style): Electric Wind Fist, Hell Sweep
    Alina   = 1,  // Cyber-Valkyrie (Alisa style): Thruster Wings, Twin Chainsaws, Jet Slide
    Taiga   = 2,  // Taekwondo Master (Hwoarang style): 4-Hit Flamingo Kicks, Sky Tornado
    Bara    = 3,  // Power Brawler (Paul style): Burning Deathfist, Giant Swing
    Leon    = 4,  // Championship Boxer (Steve Fox style): 4-Hit Flicker, Gazelle Weave
    Kael    = 5,  // Capoeira Acrobat (Eddy style): Ginga Sway, Handstand Cartwheel
    Tariq   = 6,  // Desert Falcon CQC (Shaheen style): Desert Slide, Falcon Hopkick
    Zara    = 7,  // Ancient Mystic (Zafina style): Tarantula Crawl, Azazel Mystic Claw
    Kenshin = 8,  // Cyber-Samurai Ninja (Yoshimitsu style): Energy Katana, Blade Spin
    Meilin  = 9,  // Baguazhang Kung Fu (Xiaoyu style): Phoenix Stance, Storming Flower
    Drago   = 10, // Jeet Kune Do Dragon (Marshall Law style): 4-Hit Dragon Rush, Somersault Flip
    Sergei  = 11, // Sambo Commando (Dragunov style): Running Wrath Superman Punch, Siberia Low
    Titan   = 12, // Lucha Jaguar Wrestler (King style): Rolling Death Cradle, Jaguar Dropkick
    Claire  = 13  // Elegant Savate Acrobat (Lili style): Matterhorn Ascension, Elite Sidestep
};

enum class FighterStance : int {
    KarateMishima,
    AlisaHover,
    TaekwondoFlamingo,
    PowerBrawler,
    BoxerPeekaboo,
    CapoeiraGinga,
    DesertFalcon,
    ZafinaTarantula,
    SamuraiSword,
    PhoenixKungFu,
    DragonJKD,
    SamboCommando,
    LuchaWrestler,
    ElegantSavate
};

enum class FighterBodyType : int {
    AthleticMale,
    AgileFemale,
    LeanMale,
    HeavyMuscular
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
    ElectricUppercut,
    UppercutLaunch,
    SpinBackfist,
    FrontKick,
    HighKick,
    SpinHeelKick,
    LowSweepKick,
    ShoulderRam,
    OverheadSlam,
    DoublePalmThrust,
    ThrowSlam,
    DualSawSlash,
    ChainsawRush,
    FlyingWingKick,
    ThrusterSlide,
    WeaveHook,
    GingaCartwheel,
    BackflipKick,
    DesertSlide,
    HopkickLaunch,
    MysticClaw,
    SpiderCrawl,
    KatanaSlash,
    BladeSpin,
    SupermanPunch,
    DropKick,
    MatterhornKick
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
    Kick4,
    ForwardPunch,
    ForwardKick,
    CrouchPunch,
    LowSweep,
    BackStrike,
    SidestepStrike,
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
    bool multiHit = false; // Lands 2 rapid hits during active window (Alina Chainsaw, Kenshin Blade Spin!)
};

struct FighterProfile {
    FighterId id = FighterId::Ryuji;
    const char* name = "";
    const char* title = "";
    const char* style = "";
    const char* signatureMove = "";
    const char* badge = "";
    FighterStance stance = FighterStance::KarateMishima;
    FighterBodyType bodyType = FighterBodyType::AthleticMale;
    bool hasWingsAndChainsaws = false; // Alina (Alisa-style)
    bool hasBoxingGloves = false;      // Leon (Steve-style)
    bool hasKatana = false;            // Kenshin (Yoshimitsu-style)
    bool hasMysticClaw = false;        // Zara (Zafina-style)
    float maxHp = 100.0f;
    float walkSpeed = 4.0f;
    float sidestepSpeed = 5.6f;
    int statPower = 3;   // 1..5
    int statSpeed = 3;   // 1..5
    int statDefense = 3; // 1..5
    Color skinColor{242, 202, 174, 255};
    Color hairColor{36, 32, 42, 255};
    Color outfitPrimary{WHITE};
    Color outfitSecondary{WHITE};
    Color accentColor{WHITE};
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
    FighterId fighter = FighterId::Ryuji;

    Vector3 pos{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};
    float facingYaw = 0.0f;

    float hp = 100.0f;
    float maxHp = 100.0f;
    float trailHp = 100.0f;
    float trailHoldTimer = 0.0f;
    bool rageArtUsed = false;

    bool IsInRage() const {
        return !rageArtUsed && hp > 0.0f && (hp <= maxHp * RAGE_HP_THRESHOLD);
    }

    FighterActionState state = FighterActionState::Idle;

    MoveDef currentMove{};
    float moveTimer = 0.0f;
    int moveHitsConnected = 0;
    Vector3 attackDir{1.0f, 0.0f, 0.0f};
    MoveId bufferedMove = MoveId::None;

    float sidestepTimer = 0.0f;
    Vector3 sidestepDir{0.0f, 0.0f, 1.0f};

    float stunTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float wallSplatTimer = 0.0f;
    float knockdownTimer = 0.0f;
    float invulnTimer = 0.0f;     // Invulnerability frames (Air Tech, Juggle Flip-Out, Wakeup!)
    float airborneTime = 0.0f;    // Time spent airborne since launch (unlocks Air Tech!)
    int juggleHitsTaken = 0;
    bool airTechUsed = false;
    bool forcedFlipOut = false;   // Anti-infinite juggle cap flip-out (untouchable until landing!)
    bool isCrouching = false;
    bool isGuardActive = false;

    int comboHits = 0;
    int comboDamage = 0;
    float comboDisplayTimer = 0.0f;
    int totalHitsLanded = 0;
    int maxCombo = 0;

    float animTime = 0.0f;
};

enum class DuelEventType {
    HitLanded,
    CounterHit,
    LauncherHit,
    JuggleHit,
    LowHit,
    ThrowLanded,
    RageArtUsed,
    HitBlocked,
    WallSplat,
    SidestepEvade,
    AirTechEscape,
    ChainsawHit,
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

    static const FighterProfile& GetProfile(FighterId id);
    static MoveDef GetMove(FighterId fighter, MoveId move);

    void SetFighterSelection(FighterId p1Fighter, FighterId p2Fighter);
    void SetMokujinMode(bool p1Mokujin, bool p2Mokujin, unsigned int seed = 1337u);
    bool IsMokujinMode(PlayerId id) const { return mokujinMode_[static_cast<int>(id)]; }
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
    std::array<FighterId, PLAYER_COUNT> selectedFighters_{FighterId::Ryuji, FighterId::Alina};
    std::array<bool, PLAYER_COUNT> mokujinMode_{false, false};
    unsigned int mokujinRng_ = 1337u;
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
