#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp::sport {

enum class SportEventType : int {
    Tennis = 0,
    Bowling = 1,
    Archery = 2,
    Count = 3
};

struct SportCommand {
    float moveX = 0.0f;
    float moveY = 0.0f;
    bool action1Pressed = false;
    bool action1Down = false;
    bool action2Pressed = false;
};

enum class SportSfxEvent : int {
    None = 0,
    Hit,
    Smash,
    Bounce,
    Score,
    Throw,
    PinHit,
    Strike,
    Spare,
    Gutter,
    BowDraw,
    ArrowRelease,
    Bullseye,
    MatchWin
};

struct SportEvent {
    SportSfxEvent type = SportSfxEvent::None;
    int player = -1; // 0 = Tupi, 1 = Rara, -1 = neutral
    float x = 0.5f;
    float y = 0.5f;
    int value = 0;
    std::string callout;
};

// ============================================================================
// 1. TENIS TAMAN (Wii Tennis-style 2P Duel)
// ============================================================================
struct TennisPlayer {
    float x = 0.16f;
    float y = 0.50f;
    float swingTimer = 0.0f;
    float swingCooldown = 0.0f;
    bool swingIsLob = false;
    bool swingRightHand = true;
    int score = 0;
    float hitFlash = 0.0f;
};

struct TennisBall {
    float x = 0.20f;
    float y = 0.50f;
    float z = 0.18f;
    float vx = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    int lastHitter = 0;
    int bouncesOnSide = 0;
    bool isSmash = false;
    bool isLob = false;
    bool inPlay = false;
};

class TennisMatch {
public:
    static constexpr int kTargetScore = 7;
    static constexpr int kMaxCapScore = 11;

    TennisMatch();
    void Reset();
    void SetupDemoShowcase();
    void Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events);

    const std::array<TennisPlayer, 2>& GetPlayers() const { return players_; }
    const TennisBall& GetBall() const { return ball_; }
    bool IsServing() const { return serving_; }
    int GetServer() const { return server_; }
    int GetRallyCount() const { return rallyCount_; }
    int GetBestRally() const { return bestRally_; }
    float GetPointPauseTimer() const { return pointPauseTimer_; }
    const std::string& GetBannerText() const { return bannerText_; }
    bool IsFinished() const { return finished_; }
    int GetWinner() const { return winner_; } // 0 = Tupi, 1 = Rara, -1 = none

private:
    void PrepareServe(int serverIdx);
    void AwardPoint(int scorerIdx, const char* reason, std::vector<SportEvent>& events);

    std::array<TennisPlayer, 2> players_{};
    TennisBall ball_{};
    bool serving_ = true;
    int server_ = 0;
    float serveBobTime_ = 0.0f;
    int rallyCount_ = 0;
    int bestRally_ = 0;
    float pointPauseTimer_ = 0.0f;
    std::string bannerText_;
    bool finished_ = false;
    int winner_ = -1;
};

// ============================================================================
// 2. BOLING CERIA (Wii Bowling Dual-Lane Simultaneous 10-Pin, 5 Frames)
// ============================================================================
enum class BowlingPhase : int {
    Aim = 0,
    Power,
    Rolling,
    Settling,
    Done
};

struct BowlingPin {
    float x = 0.0f;
    float y = 0.80f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool standing = true;
    float fallAngle = 0.0f;
    float fallDir = 1.0f;
};

struct BowlingFrameRecord {
    int roll1 = -1;
    int roll2 = -1;
    int frameScore = 0;
    bool isStrike = false;
    bool isSpare = false;
    bool completed = false;
};

struct BowlingLane {
    static constexpr int kTotalFrames = 5;
    static constexpr int kPinCount = 10;

    BowlingPhase phase = BowlingPhase::Aim;
    int currentFrame = 0; // 0..4
    int rollInFrame = 0;  // 0 or 1

    float aimX = 0.0f;     // [-0.62, 0.62]
    float spin = 0.0f;     // [-1.0, 1.0]
    float power = 0.5f;    // [0.25, 1.0]
    float powerDir = 1.0f;

    float ballX = 0.0f;
    float ballY = 0.08f;
    float ballVx = 0.0f;
    float ballVy = 0.0f;
    float ballSpinAngle = 0.0f;
    bool inGutter = false;
    bool ballActive = false;

    float settleTimer = 0.0f;
    int pinsAtRollStart = 10;
    int totalScore = 0;
    std::string callout;
    float calloutTimer = 0.0f;

    std::array<BowlingPin, kPinCount> pins{};
    std::array<BowlingFrameRecord, kTotalFrames> frames{};
};

class BowlingMatch {
public:
    BowlingMatch();
    void Reset();
    void SetupDemoShowcase();
    void Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events);

    const std::array<BowlingLane, 2>& GetLanes() const { return lanes_; }
    bool IsFinished() const { return finished_; }
    int GetWinner() const { return winner_; } // 0 = Tupi, 1 = Rara, -1 = Tie / ongoing

private:
    void ResetPins(BowlingLane& lane);
    void UpdateLane(int idx, BowlingLane& lane, const SportCommand& cmd, float dt, std::vector<SportEvent>& events);
    int CountStandingPins(const BowlingLane& lane) const;

    std::array<BowlingLane, 2> lanes_{};
    bool finished_ = false;
    int winner_ = -1;
};

// ============================================================================
// 3. PANAHAN TARGET (Wii Sports Resort Simultaneous 2P Archery, 5 Rounds)
// ============================================================================
enum class ArcherState : int {
    Aiming = 0,
    Drawing,
    ArrowInFlight,
    Landed
};

struct StuckArrow {
    float x = 0.0f; // Relative to target center at impact
    float y = 0.0f;
    int score = 0;
    int round = 0;
};

struct ArcherSlot {
    ArcherState state = ArcherState::Aiming;
    float aimX = 0.0f;      // [-1.0, 1.0]
    float aimY = 0.0f;      // [-1.0, 1.0]
    float swayPhase = 0.0f;
    float drawProgress = 0.0f; // 0..1
    float holdTime = 0.0f;
    float steadyTimer = 0.0f;
    bool steadyUsedThisRound = false;

    // In-flight arrow interpolation
    float arrowStartX = 0.0f;
    float arrowStartY = 0.0f;
    float arrowTargetX = 0.0f;
    float arrowTargetY = 0.0f;
    float arrowFlightT = 0.0f;
    float arrowPower = 1.0f;

    int lastShotScore = 0;
    int totalScore = 0;
    std::string callout;
    float calloutTimer = 0.0f;
    std::vector<StuckArrow> stuckArrows;
};

class ArcheryMatch {
public:
    static constexpr int kTotalRounds = 5;

    ArcheryMatch();
    void Reset();
    void SetupDemoShowcase();
    void Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events);

    const std::array<ArcherSlot, 2>& GetArchers() const { return archers_; }
    int GetRound() const { return round_; } // 1..5
    float GetWindX() const { return windX_; }
    float GetWindY() const { return windY_; }
    float GetTargetX() const { return targetX_; }
    float GetTargetY() const { return targetY_; }
    float GetRoundPauseTimer() const { return roundPauseTimer_; }
    bool IsFinished() const { return finished_; }
    int GetWinner() const { return winner_; } // 0 = Tupi, 1 = Rara, -1 = Tie / ongoing

    // Public scoring helper for deterministic tests
    static int EvaluateTargetScore(float dx, float dy);

private:
    void SetupRound(int roundNumber);
    void UpdateArcher(int idx, ArcherSlot& a, const SportCommand& cmd, float dt, std::vector<SportEvent>& events);
    void ReleaseArrow(int idx, ArcherSlot& a, std::vector<SportEvent>& events);

    std::array<ArcherSlot, 2> archers_{};
    int round_ = 1;
    float windX_ = 0.0f;
    float windY_ = 0.0f;
    float targetX_ = 0.0f;
    float targetY_ = 0.0f;
    float targetMotionTime_ = 0.0f;
    float roundPauseTimer_ = 0.0f;
    bool finished_ = false;
    int winner_ = -1;
};

} // namespace trp::sport
