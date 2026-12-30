#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <vector>

namespace trp {

namespace bola {

constexpr float FIELD_LEFT = 98.0f;
constexpr float FIELD_RIGHT = 1182.0f;
constexpr float FIELD_TOP = 104.0f;
constexpr float FIELD_BOTTOM = 640.0f;
constexpr float FIELD_CENTER_X = (FIELD_LEFT + FIELD_RIGHT) * 0.5f;
constexpr float FIELD_CENTER_Y = (FIELD_TOP + FIELD_BOTTOM) * 0.5f;

constexpr float GOAL_HALF_HEIGHT = 96.0f;
constexpr float GOAL_TOP = FIELD_CENTER_Y - GOAL_HALF_HEIGHT;
constexpr float GOAL_BOTTOM = FIELD_CENTER_Y + GOAL_HALF_HEIGHT;
constexpr float GOAL_DEPTH = 54.0f;

constexpr float PLAYER_RADIUS = 22.0f;
constexpr float BALL_RADIUS = 18.0f;
constexpr float MOVE_SPEED = 295.0f;
constexpr float DASH_SPEED = 640.0f;
constexpr float DASH_DURATION = 0.22f;
constexpr float DASH_COOLDOWN = 1.6f;
constexpr float KICK_RANGE = 76.0f;
constexpr float KICK_SPEED = 740.0f;
constexpr float SUPER_KICK_SPEED = 1040.0f;
constexpr float KICK_COOLDOWN = 0.35f;
constexpr float SHIELD_HALF_HEIGHT = 38.0f;
constexpr float SHIELD_HALF_WIDTH = 9.0f;

constexpr float MATCH_DURATION = 90.0f;
constexpr int GOALS_TO_WIN = 5;
constexpr float POWERUP_RADIUS = 24.0f;

enum class PowerUpType : int {
    GiantBall = 0,  // Bola Raksasa (1.8x radius for 8s!)
    TurboBoots = 1, // Sepatu Turbo (+45% speed & 2x dash recharge for 7s!)
    IceFreeze = 2,  // Beku Es (Freezes opponent in ice cube for 3.2s!)
    MagnetBall = 3, // Magnet Bola (Gently pulls ball toward player for 5.5s!)
    GoalShield = 4  // Perisai Gawang (Moving mini shield protecting own goal for 7.5s!)
};

const char* GetPowerUpName(PowerUpType type);

struct FieldPowerUp {
    bool active = false;
    PowerUpType type = PowerUpType::GiantBall;
    Vector2 pos{FIELD_CENTER_X, FIELD_CENTER_Y};
    float pulse = 0.0f;
};

struct BolaCommand {
    Vector2 move{0.0f, 0.0f};
    bool kickPressed = false; // Action 1: Power Kick (or Super Shot when meter == 100%)
    bool dashPressed = false; // Action 2: Sprint Dash / Tackle
};

struct SoccerPlayer {
    PlayerId id = PlayerId::Tupi;
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    Vector2 facing{1.0f, 0.0f};

    float kickCooldown = 0.0f;
    float kickFlash = 0.0f;
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    Vector2 dashDir{1.0f, 0.0f};

    float turboTimer = 0.0f;
    float freezeTimer = 0.0f;
    float magnetTimer = 0.0f;
    float shieldTimer = 0.0f;
    float shieldPhase = 0.0f;

    float superMeter = 0.0f;       // 0..100: at 100%, next Kick launches flaming curved Super Shot!
    float touchChargeCd = 0.0f;

    float walkPhase = 0.0f;
    bool isMoving = false;
    int kicks = 0;
    int superShotsUsed = 0;
};

struct SoccerBall {
    Vector2 pos{FIELD_CENTER_X, FIELD_CENTER_Y};
    Vector2 vel{0.0f, 0.0f};
    float spinAngle = 0.0f;
    float powerGlow = 0.0f;
    float superShotTimer = 0.0f;
    float curveAccelY = 0.0f;
    PlayerId lastTouch = PlayerId::Tupi;
};

enum class BolaEventType {
    BallKicked,
    SuperShotFired,
    PlayerDashed,
    GoalScored,
    MatchEnded,
    PowerUpSpawned,
    PowerUpCollected,
    ShieldBlocked
};

struct BolaEvent {
    BolaEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    PowerUpType powerUp = PowerUpType::GiantBall;
};

class BolaSimulation {
public:
    BolaSimulation();

    void ResetMatch();
    void ResetKickoff();
    void Update(float dt, const BolaCommand& p1Cmd, const BolaCommand& p2Cmd);

    void SpawnPowerUpDirect(PowerUpType type, Vector2 pos);
    Vector2 GetGoalShieldPos(PlayerId id) const;

    const SoccerPlayer& GetPlayer(PlayerId id) const;
    SoccerPlayer& GetPlayerMutable(PlayerId id);
    const SoccerBall& GetBall() const { return ball_; }
    SoccerBall& GetBallMutable() { return ball_; }
    const FieldPowerUp& GetFieldPowerUp() const { return fieldPowerUp_; }

    float GetCurrentBallRadius() const { return (giantBallTimer_ > 0.0f) ? (BALL_RADIUS * 1.80f) : BALL_RADIUS; }
    float GetGiantBallTimer() const { return giantBallTimer_; }

    int GetScore(PlayerId id) const { return scores_[static_cast<int>(id)]; }
    float GetTimeRemaining() const { return timeRemaining_; }
    bool IsGoldenGoal() const { return goldenGoal_; }
    bool IsGoalCelebration() const { return goalCelebrationTimer_ > 0.0f; }
    PlayerId GetLastScorer() const { return lastScorer_; }
    bool IsMatchOver() const { return matchOver_; }
    PlayerId GetWinner() const { return winner_; }
    const std::vector<BolaEvent>& GetFrameEvents() const { return frameEvents_; }

private:
    void UpdatePlayer(int idx, float dt, const BolaCommand& cmd);
    void ResolvePlayerSeparation();
    void UpdateBall(float dt);
    void UpdatePowerUps(float dt);
    void ScoreGoal(PlayerId scorer);
    unsigned int NextRand();

    std::array<SoccerPlayer, PLAYER_COUNT> players_{};
    std::array<int, PLAYER_COUNT> scores_{0, 0};
    SoccerBall ball_{};
    FieldPowerUp fieldPowerUp_{};

    float timeRemaining_ = MATCH_DURATION;
    float goalCelebrationTimer_ = 0.0f;
    float giantBallTimer_ = 0.0f;
    float powerUpSpawnTimer_ = 8.0f;
    unsigned int rngState_ = 0xB01A2026u;
    bool goldenGoal_ = false;
    bool matchOver_ = false;
    PlayerId lastScorer_ = PlayerId::Tupi;
    PlayerId winner_ = PlayerId::Tupi;

    std::vector<BolaEvent> frameEvents_;
};

} // namespace bola

} // namespace trp
