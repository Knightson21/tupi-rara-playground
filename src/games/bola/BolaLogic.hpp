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
constexpr float KICK_COOLDOWN = 0.35f;

constexpr float MATCH_DURATION = 90.0f;
constexpr int GOALS_TO_WIN = 5;

struct BolaCommand {
    Vector2 move{0.0f, 0.0f};
    bool kickPressed = false; // Action 1: Power Kick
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

    float walkPhase = 0.0f;
    bool isMoving = false;
    int kicks = 0;
};

struct SoccerBall {
    Vector2 pos{FIELD_CENTER_X, FIELD_CENTER_Y};
    Vector2 vel{0.0f, 0.0f};
    float spinAngle = 0.0f;
    float powerGlow = 0.0f;
    PlayerId lastTouch = PlayerId::Tupi;
};

enum class BolaEventType {
    BallKicked,
    PlayerDashed,
    GoalScored,
    MatchEnded
};

struct BolaEvent {
    BolaEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
};

class BolaSimulation {
public:
    BolaSimulation();

    void ResetMatch();
    void ResetKickoff();
    void Update(float dt, const BolaCommand& p1Cmd, const BolaCommand& p2Cmd);

    const SoccerPlayer& GetPlayer(PlayerId id) const;
    SoccerPlayer& GetPlayerMutable(PlayerId id);
    const SoccerBall& GetBall() const { return ball_; }
    SoccerBall& GetBallMutable() { return ball_; }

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
    void ScoreGoal(PlayerId scorer);

    std::array<SoccerPlayer, PLAYER_COUNT> players_{};
    std::array<int, PLAYER_COUNT> scores_{0, 0};
    SoccerBall ball_{};

    float timeRemaining_ = MATCH_DURATION;
    float goalCelebrationTimer_ = 0.0f;
    bool goldenGoal_ = false;
    bool matchOver_ = false;
    PlayerId lastScorer_ = PlayerId::Tupi;
    PlayerId winner_ = PlayerId::Tupi;

    std::vector<BolaEvent> frameEvents_;
};

} // namespace bola

} // namespace trp
