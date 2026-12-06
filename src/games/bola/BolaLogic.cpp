#include "games/bola/BolaLogic.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace bola {

BolaSimulation::BolaSimulation() {
    ResetMatch();
}

void BolaSimulation::ResetMatch() {
    scores_ = {0, 0};
    timeRemaining_ = MATCH_DURATION;
    goldenGoal_ = false;
    matchOver_ = false;
    winner_ = PlayerId::Tupi;
    lastScorer_ = PlayerId::Tupi;
    goalCelebrationTimer_ = 0.0f;

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = SoccerPlayer{};
        players_[i].id = static_cast<PlayerId>(i);
    }
    ResetKickoff();
}

void BolaSimulation::ResetKickoff() {
    players_[0].pos = {FIELD_LEFT + 200.0f, FIELD_CENTER_Y};
    players_[0].vel = {0.0f, 0.0f};
    players_[0].facing = {1.0f, 0.0f};
    players_[0].dashTimer = 0.0f;

    players_[1].pos = {FIELD_RIGHT - 200.0f, FIELD_CENTER_Y};
    players_[1].vel = {0.0f, 0.0f};
    players_[1].facing = {-1.0f, 0.0f};
    players_[1].dashTimer = 0.0f;

    ball_ = SoccerBall{};
    ball_.pos = {FIELD_CENTER_X, FIELD_CENTER_Y};
    ball_.vel = {0.0f, 0.0f};
}

void BolaSimulation::Update(float dt, const BolaCommand& p1Cmd, const BolaCommand& p2Cmd) {
    frameEvents_.clear();

    if (matchOver_) {
        return;
    }

    if (goalCelebrationTimer_ > 0.0f) {
        goalCelebrationTimer_ -= dt;
        // Let ball gently slow down inside the net during celebration
        ball_.pos.x += ball_.vel.x * dt * 0.25f;
        ball_.pos.y += ball_.vel.y * dt * 0.25f;
        ball_.vel.x *= std::max(0.0f, 1.0f - dt * 5.0f);
        ball_.vel.y *= std::max(0.0f, 1.0f - dt * 5.0f);
        if (goalCelebrationTimer_ <= 0.0f) {
            ResetKickoff();
        }
        return;
    }

    if (!goldenGoal_) {
        timeRemaining_ = std::max(0.0f, timeRemaining_ - dt);
        if (timeRemaining_ <= 0.0f) {
            if (scores_[0] != scores_[1]) {
                matchOver_ = true;
                winner_ = (scores_[0] > scores_[1]) ? PlayerId::Tupi : PlayerId::Rara;
                BolaEvent ev;
                ev.type = BolaEventType::MatchEnded;
                ev.pos = {FIELD_CENTER_X, FIELD_CENTER_Y};
                ev.actor = winner_;
                frameEvents_.push_back(ev);
                return;
            } else {
                // Tied when clock hits 0 -> sudden-death Golden Goal!
                goldenGoal_ = true;
            }
        }
    }

    UpdatePlayer(0, dt, p1Cmd);
    UpdatePlayer(1, dt, p2Cmd);
    ResolvePlayerSeparation();
    UpdateBall(dt);
}

void BolaSimulation::UpdatePlayer(int idx, float dt, const BolaCommand& cmd) {
    auto& p = players_[idx];
    p.kickCooldown = std::max(0.0f, p.kickCooldown - dt);
    p.kickFlash = std::max(0.0f, p.kickFlash - dt);
    p.dashCooldown = std::max(0.0f, p.dashCooldown - dt);

    float mag = std::sqrt(cmd.move.x * cmd.move.x + cmd.move.y * cmd.move.y);
    Vector2 moveDir{0.0f, 0.0f};
    if (mag > 0.08f) {
        moveDir = {cmd.move.x / mag, cmd.move.y / mag};
        p.facing = moveDir;
    }

    // Action 2: Sprint Dash / Tackle
    if (cmd.dashPressed && p.dashCooldown <= 0.0f && p.dashTimer <= 0.0f) {
        p.dashTimer = DASH_DURATION;
        p.dashCooldown = DASH_COOLDOWN;
        p.dashDir = (mag > 0.08f) ? moveDir : p.facing;
        BolaEvent ev;
        ev.type = BolaEventType::PlayerDashed;
        ev.pos = p.pos;
        ev.actor = p.id;
        frameEvents_.push_back(ev);
    }

    if (p.dashTimer > 0.0f) {
        p.dashTimer = std::max(0.0f, p.dashTimer - dt);
        p.vel = {p.dashDir.x * DASH_SPEED, p.dashDir.y * DASH_SPEED};
        p.isMoving = true;
        p.walkPhase += dt * 1.8f;
    } else if (mag > 0.08f) {
        float clampedMag = std::min(1.0f, mag);
        p.vel = {moveDir.x * MOVE_SPEED * clampedMag, moveDir.y * MOVE_SPEED * clampedMag};
        p.isMoving = true;
        p.walkPhase += dt * (0.9f + 0.4f * clampedMag);
    } else {
        p.vel = {0.0f, 0.0f};
        p.isMoving = false;
        p.walkPhase += dt;
    }

    p.pos.x += p.vel.x * dt;
    p.pos.y += p.vel.y * dt;

    p.pos.x = std::clamp(p.pos.x, FIELD_LEFT + PLAYER_RADIUS, FIELD_RIGHT - PLAYER_RADIUS);
    p.pos.y = std::clamp(p.pos.y, FIELD_TOP + PLAYER_RADIUS, FIELD_BOTTOM - PLAYER_RADIUS);

    // Action 1: Power Kick when close to ball
    if (cmd.kickPressed && p.kickCooldown <= 0.0f) {
        float dx = ball_.pos.x - p.pos.x;
        float dy = ball_.pos.y - p.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= KICK_RANGE) {
            p.kickCooldown = KICK_COOLDOWN;
            p.kickFlash = 0.22f;
            p.kicks++;

            Vector2 dir = (dist > 1.0f) ? Vector2{dx / dist, dy / dist} : p.facing;
            // Blend slight player aim so kicking toward corners feels great!
            if (mag > 0.15f) {
                dir.x = dir.x * 0.65f + moveDir.x * 0.35f;
                dir.y = dir.y * 0.65f + moveDir.y * 0.35f;
                float dLen = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                if (dLen > 0.01f) {
                    dir.x /= dLen;
                    dir.y /= dLen;
                }
            }

            ball_.vel = {dir.x * KICK_SPEED, dir.y * KICK_SPEED};
            ball_.powerGlow = 0.65f;
            ball_.lastTouch = p.id;

            BolaEvent ev;
            ev.type = BolaEventType::BallKicked;
            ev.pos = ball_.pos;
            ev.actor = p.id;
            frameEvents_.push_back(ev);
        }
    }
}

void BolaSimulation::ResolvePlayerSeparation() {
    float minDist = PLAYER_RADIUS * 2.0f;
    float dx = players_[1].pos.x - players_[0].pos.x;
    float dy = players_[1].pos.y - players_[0].pos.y;
    float dist = std::sqrt(dx * dx + dy * dy);
    if (dist > 0.001f && dist < minDist) {
        float overlap = (minDist - dist) * 0.5f;
        float nx = dx / dist;
        float ny = dy / dist;
        players_[0].pos.x = std::clamp(players_[0].pos.x - nx * overlap, FIELD_LEFT + PLAYER_RADIUS, FIELD_RIGHT - PLAYER_RADIUS);
        players_[0].pos.y = std::clamp(players_[0].pos.y - ny * overlap, FIELD_TOP + PLAYER_RADIUS, FIELD_BOTTOM - PLAYER_RADIUS);
        players_[1].pos.x = std::clamp(players_[1].pos.x + nx * overlap, FIELD_LEFT + PLAYER_RADIUS, FIELD_RIGHT - PLAYER_RADIUS);
        players_[1].pos.y = std::clamp(players_[1].pos.y + ny * overlap, FIELD_TOP + PLAYER_RADIUS, FIELD_BOTTOM - PLAYER_RADIUS);
    }
}

void BolaSimulation::UpdateBall(float dt) {
    ball_.powerGlow = std::max(0.0f, ball_.powerGlow - dt * 1.4f);

    // Player-Ball dribble & tackle collision
    float minDist = PLAYER_RADIUS + BALL_RADIUS;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& p = players_[i];
        float dx = ball_.pos.x - p.pos.x;
        float dy = ball_.pos.y - p.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist > 0.001f && dist < minDist) {
            float nx = dx / dist;
            float ny = dy / dist;
            ball_.pos.x = p.pos.x + nx * minDist;
            ball_.pos.y = p.pos.y + ny * minDist;

            float pushStrength = (p.dashTimer > 0.0f) ? 560.0f : 310.0f;
            float alongNormal = ball_.vel.x * nx + ball_.vel.y * ny;
            if (alongNormal < pushStrength) {
                ball_.vel.x = p.vel.x * 0.65f + nx * pushStrength;
                ball_.vel.y = p.vel.y * 0.65f + ny * pushStrength;
            }
            ball_.lastTouch = p.id;
            if (p.dashTimer > 0.0f) {
                ball_.powerGlow = 0.45f;
            }
        }
    }

    // Integrate ball movement + smooth grass rolling friction
    ball_.pos.x += ball_.vel.x * dt;
    ball_.pos.y += ball_.vel.y * dt;

    float speed = std::sqrt(ball_.vel.x * ball_.vel.x + ball_.vel.y * ball_.vel.y);
    ball_.spinAngle += speed * dt * 0.8f;

    float drag = std::pow(0.42f, dt); // smooth arcade grass rolling deceleration
    ball_.vel.x *= drag;
    ball_.vel.y *= drag;

    // Top & bottom field walls
    if (ball_.pos.y - BALL_RADIUS < FIELD_TOP) {
        ball_.pos.y = FIELD_TOP + BALL_RADIUS;
        ball_.vel.y = std::fabs(ball_.vel.y) * 0.85f;
    } else if (ball_.pos.y + BALL_RADIUS > FIELD_BOTTOM) {
        ball_.pos.y = FIELD_BOTTOM - BALL_RADIUS;
        ball_.vel.y = -std::fabs(ball_.vel.y) * 0.85f;
    }

    // Left wall & Left Goal (Tupi defends Left -> Rara scores!)
    bool inGoalMouthY = (ball_.pos.y > GOAL_TOP + BALL_RADIUS * 0.3f) &&
                        (ball_.pos.y < GOAL_BOTTOM - BALL_RADIUS * 0.3f);

    if (ball_.pos.x - BALL_RADIUS < FIELD_LEFT) {
        if (inGoalMouthY) {
            if (ball_.pos.x < FIELD_LEFT - BALL_RADIUS * 0.7f) {
                ScoreGoal(PlayerId::Rara);
                return;
            }
        } else {
            ball_.pos.x = FIELD_LEFT + BALL_RADIUS;
            ball_.vel.x = std::fabs(ball_.vel.x) * 0.85f;
        }
    }

    // Right wall & Right Goal (Rara defends Right -> Tupi scores!)
    if (ball_.pos.x + BALL_RADIUS > FIELD_RIGHT) {
        if (inGoalMouthY) {
            if (ball_.pos.x > FIELD_RIGHT + BALL_RADIUS * 0.7f) {
                ScoreGoal(PlayerId::Tupi);
                return;
            }
        } else {
            ball_.pos.x = FIELD_RIGHT - BALL_RADIUS;
            ball_.vel.x = -std::fabs(ball_.vel.x) * 0.85f;
        }
    }
}

void BolaSimulation::ScoreGoal(PlayerId scorer) {
    scores_[static_cast<int>(scorer)]++;
    lastScorer_ = scorer;

    BolaEvent ev;
    ev.type = BolaEventType::GoalScored;
    ev.pos = ball_.pos;
    ev.actor = scorer;
    frameEvents_.push_back(ev);

    if (goldenGoal_ || scores_[static_cast<int>(scorer)] >= GOALS_TO_WIN) {
        matchOver_ = true;
        winner_ = scorer;
        BolaEvent mev;
        mev.type = BolaEventType::MatchEnded;
        mev.pos = {FIELD_CENTER_X, FIELD_CENTER_Y};
        mev.actor = scorer;
        frameEvents_.push_back(mev);
    } else {
        goalCelebrationTimer_ = 1.75f;
    }
}

const SoccerPlayer& BolaSimulation::GetPlayer(PlayerId id) const {
    return players_[static_cast<int>(id)];
}

SoccerPlayer& BolaSimulation::GetPlayerMutable(PlayerId id) {
    return players_[static_cast<int>(id)];
}

} // namespace bola

} // namespace trp
