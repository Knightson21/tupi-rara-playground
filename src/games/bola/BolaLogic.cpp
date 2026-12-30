#include "games/bola/BolaLogic.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace bola {

const char* GetPowerUpName(PowerUpType type) {
    switch (type) {
        case PowerUpType::GiantBall:  return "BOLA RAKSASA!";
        case PowerUpType::TurboBoots: return "SEPATU TURBO!";
        case PowerUpType::IceFreeze:  return "BEKU ES!";
        case PowerUpType::MagnetBall: return "MAGNET BOLA!";
        case PowerUpType::GoalShield: return "PERISAI GAWANG!";
    }
    return "POWER UP!";
}

BolaSimulation::BolaSimulation() {
    ResetMatch();
}

unsigned int BolaSimulation::NextRand() {
    if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

void BolaSimulation::ResetMatch() {
    scores_ = {0, 0};
    timeRemaining_ = MATCH_DURATION;
    goldenGoal_ = false;
    matchOver_ = false;
    winner_ = PlayerId::Tupi;
    lastScorer_ = PlayerId::Tupi;
    goalCelebrationTimer_ = 0.0f;
    giantBallTimer_ = 0.0f;
    powerUpSpawnTimer_ = 8.0f;
    fieldPowerUp_ = FieldPowerUp{};
    rngState_ = static_cast<unsigned int>(std::time(nullptr)) ^ 0xB01A2026u;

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
    players_[0].freezeTimer = 0.0f;

    players_[1].pos = {FIELD_RIGHT - 200.0f, FIELD_CENTER_Y};
    players_[1].vel = {0.0f, 0.0f};
    players_[1].facing = {-1.0f, 0.0f};
    players_[1].dashTimer = 0.0f;
    players_[1].freezeTimer = 0.0f;

    ball_ = SoccerBall{};
    ball_.pos = {FIELD_CENTER_X, FIELD_CENTER_Y};
    ball_.vel = {0.0f, 0.0f};
}

void BolaSimulation::SpawnPowerUpDirect(PowerUpType type, Vector2 pos) {
    fieldPowerUp_.active = true;
    fieldPowerUp_.type = type;
    fieldPowerUp_.pos = pos;
    fieldPowerUp_.pulse = 0.0f;
    BolaEvent ev;
    ev.type = BolaEventType::PowerUpSpawned;
    ev.pos = pos;
    ev.powerUp = type;
    frameEvents_.push_back(ev);
}

Vector2 BolaSimulation::GetGoalShieldPos(PlayerId id) const {
    const auto& p = players_[static_cast<int>(id)];
    float x = (id == PlayerId::Tupi) ? (FIELD_LEFT + 18.0f) : (FIELD_RIGHT - 18.0f);
    float travel = GOAL_HALF_HEIGHT - SHIELD_HALF_HEIGHT - 6.0f;
    float y = FIELD_CENTER_Y + std::sin(p.shieldPhase) * travel;
    return {x, y};
}

void BolaSimulation::Update(float dt, const BolaCommand& p1Cmd, const BolaCommand& p2Cmd) {
    frameEvents_.clear();

    if (matchOver_) {
        return;
    }

    if (goalCelebrationTimer_ > 0.0f) {
        goalCelebrationTimer_ -= dt;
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
                goldenGoal_ = true;
            }
        }
    }

    giantBallTimer_ = std::max(0.0f, giantBallTimer_ - dt);

    UpdatePlayer(0, dt, p1Cmd);
    UpdatePlayer(1, dt, p2Cmd);
    ResolvePlayerSeparation();
    UpdatePowerUps(dt);
    UpdateBall(dt);
}

void BolaSimulation::UpdatePowerUps(float dt) {
    if (!fieldPowerUp_.active) {
        powerUpSpawnTimer_ -= dt;
        if (powerUpSpawnTimer_ <= 0.0f) {
            PowerUpType t = static_cast<PowerUpType>(NextRand() % 5);
            float yOff = static_cast<float>(static_cast<int>(NextRand() % 260) - 130);
            float xOff = static_cast<float>(static_cast<int>(NextRand() % 180) - 90);
            SpawnPowerUpDirect(t, {FIELD_CENTER_X + xOff, FIELD_CENTER_Y + yOff});
            powerUpSpawnTimer_ = 11.5f;
        }
        return;
    }

    fieldPowerUp_.pulse += dt;

    float pickupDist = PLAYER_RADIUS + POWERUP_RADIUS;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        float dx = p.pos.x - fieldPowerUp_.pos.x;
        float dy = p.pos.y - fieldPowerUp_.pos.y;
        if (dx * dx + dy * dy <= pickupDist * pickupDist) {
            PowerUpType collected = fieldPowerUp_.type;
            fieldPowerUp_.active = false;
            powerUpSpawnTimer_ = 11.5f;

            if (collected == PowerUpType::GiantBall) {
                giantBallTimer_ = 8.0f;
            } else if (collected == PowerUpType::TurboBoots) {
                p.turboTimer = 7.0f;
            } else if (collected == PowerUpType::IceFreeze) {
                players_[1 - i].freezeTimer = 3.2f;
                players_[1 - i].dashTimer = 0.0f;
            } else if (collected == PowerUpType::MagnetBall) {
                p.magnetTimer = 5.5f;
            } else if (collected == PowerUpType::GoalShield) {
                p.shieldTimer = 7.5f;
                p.shieldPhase = 0.0f;
            }

            p.superMeter = std::min(100.0f, p.superMeter + 12.0f);

            BolaEvent ev;
            ev.type = BolaEventType::PowerUpCollected;
            ev.pos = fieldPowerUp_.pos;
            ev.actor = p.id;
            ev.powerUp = collected;
            frameEvents_.push_back(ev);
            break;
        }
    }
}

void BolaSimulation::UpdatePlayer(int idx, float dt, const BolaCommand& cmd) {
    auto& p = players_[idx];
    p.kickCooldown = std::max(0.0f, p.kickCooldown - dt);
    p.kickFlash = std::max(0.0f, p.kickFlash - dt);
    p.turboTimer = std::max(0.0f, p.turboTimer - dt);
    p.freezeTimer = std::max(0.0f, p.freezeTimer - dt);
    p.magnetTimer = std::max(0.0f, p.magnetTimer - dt);
    p.touchChargeCd = std::max(0.0f, p.touchChargeCd - dt);
    if (p.shieldTimer > 0.0f) {
        p.shieldTimer = std::max(0.0f, p.shieldTimer - dt);
        p.shieldPhase += dt * 3.1f;
    }

    float dashRate = (p.turboTimer > 0.0f) ? 2.0f : 1.0f;
    p.dashCooldown = std::max(0.0f, p.dashCooldown - dt * dashRate);

    float speedMult = 1.0f;
    if (p.turboTimer > 0.0f) speedMult *= 1.45f;
    if (p.freezeTimer > 0.0f) speedMult *= 0.22f;

    float mag = std::sqrt(cmd.move.x * cmd.move.x + cmd.move.y * cmd.move.y);
    Vector2 moveDir{0.0f, 0.0f};
    if (mag > 0.08f) {
        moveDir = {cmd.move.x / mag, cmd.move.y / mag};
        p.facing = moveDir;
    }

    // Action 2: Sprint Dash / Tackle (blocked while frozen!)
    if (cmd.dashPressed && p.dashCooldown <= 0.0f && p.dashTimer <= 0.0f && p.freezeTimer <= 0.0f) {
        p.dashTimer = DASH_DURATION;
        p.dashCooldown = DASH_COOLDOWN;
        p.dashDir = (mag > 0.08f) ? moveDir : p.facing;
        p.superMeter = std::min(100.0f, p.superMeter + 10.0f);
        BolaEvent ev;
        ev.type = BolaEventType::PlayerDashed;
        ev.pos = p.pos;
        ev.actor = p.id;
        frameEvents_.push_back(ev);
    }

    if (p.dashTimer > 0.0f) {
        p.dashTimer = std::max(0.0f, p.dashTimer - dt);
        float dSpd = DASH_SPEED * (p.turboTimer > 0.0f ? 1.18f : 1.0f);
        p.vel = {p.dashDir.x * dSpd, p.dashDir.y * dSpd};
        p.isMoving = true;
        p.walkPhase += dt * 1.8f;
    } else if (mag > 0.08f) {
        float clampedMag = std::min(1.0f, mag);
        p.vel = {moveDir.x * MOVE_SPEED * speedMult * clampedMag,
                 moveDir.y * MOVE_SPEED * speedMult * clampedMag};
        p.isMoving = true;
        p.walkPhase += dt * (0.9f + 0.4f * clampedMag) * speedMult;
    } else {
        p.vel = {0.0f, 0.0f};
        p.isMoving = false;
        p.walkPhase += dt;
    }

    p.pos.x += p.vel.x * dt;
    p.pos.y += p.vel.y * dt;

    p.pos.x = std::clamp(p.pos.x, FIELD_LEFT + PLAYER_RADIUS, FIELD_RIGHT - PLAYER_RADIUS);
    p.pos.y = std::clamp(p.pos.y, FIELD_TOP + PLAYER_RADIUS, FIELD_BOTTOM - PLAYER_RADIUS);

    // Action 1: Power Kick (or blazing curved MEGA TENDANGAN when Super Meter == 100%!)
    float ballR = GetCurrentBallRadius();
    float kickReach = KICK_RANGE + (ballR - BALL_RADIUS);
    if (cmd.kickPressed && p.kickCooldown <= 0.0f && p.freezeTimer <= 0.0f) {
        float dx = ball_.pos.x - p.pos.x;
        float dy = ball_.pos.y - p.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= kickReach) {
            p.kickCooldown = KICK_COOLDOWN;
            p.kickFlash = 0.22f;
            p.kicks++;

            Vector2 dir = (dist > 1.0f) ? Vector2{dx / dist, dy / dist} : p.facing;
            if (mag > 0.15f) {
                dir.x = dir.x * 0.65f + moveDir.x * 0.35f;
                dir.y = dir.y * 0.65f + moveDir.y * 0.35f;
                float dLen = std::sqrt(dir.x * dir.x + dir.y * dir.y);
                if (dLen > 0.01f) {
                    dir.x /= dLen;
                    dir.y /= dLen;
                }
            }

            bool isSuper = (p.superMeter >= 100.0f);
            if (isSuper) {
                p.superMeter = 0.0f;
                p.superShotsUsed++;
                ball_.vel = {dir.x * SUPER_KICK_SPEED, dir.y * SUPER_KICK_SPEED};
                ball_.powerGlow = 1.15f;
                ball_.superShotTimer = 0.95f;
                // Gentle banana-kick curve bending toward center goal mouth!
                float targetCurve = (FIELD_CENTER_Y - ball_.pos.y) * 1.45f;
                if (std::fabs(moveDir.y) > 0.2f) {
                    targetCurve = moveDir.y * 360.0f;
                }
                ball_.curveAccelY = std::clamp(targetCurve, -380.0f, 380.0f);
                ball_.lastTouch = p.id;

                BolaEvent ev;
                ev.type = BolaEventType::SuperShotFired;
                ev.pos = ball_.pos;
                ev.actor = p.id;
                frameEvents_.push_back(ev);
            } else {
                p.superMeter = std::min(100.0f, p.superMeter + 14.0f);
                ball_.vel = {dir.x * KICK_SPEED, dir.y * KICK_SPEED};
                ball_.powerGlow = 0.65f;
                ball_.superShotTimer = 0.0f;
                ball_.curveAccelY = 0.0f;
                ball_.lastTouch = p.id;

                BolaEvent ev;
                ev.type = BolaEventType::BallKicked;
                ev.pos = ball_.pos;
                ev.actor = p.id;
                frameEvents_.push_back(ev);
            }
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
    ball_.powerGlow = std::max(0.0f, ball_.powerGlow - dt * 1.35f);
    if (ball_.superShotTimer > 0.0f) {
        ball_.superShotTimer = std::max(0.0f, ball_.superShotTimer - dt);
        ball_.vel.y += ball_.curveAccelY * dt;
        ball_.curveAccelY *= std::max(0.0f, 1.0f - dt * 1.8f);
    }

    float ballR = GetCurrentBallRadius();

    // Magnet Ball power-up smoothly attracts ball toward carrier's front dribbling zone
    if (ball_.superShotTimer <= 0.0f) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            const auto& p = players_[i];
            if (p.magnetTimer <= 0.0f || p.freezeTimer > 0.0f) continue;
            Vector2 target{p.pos.x + p.facing.x * 26.0f, p.pos.y + p.facing.y * 26.0f};
            float dx = target.x - ball_.pos.x;
            float dy = target.y - ball_.pos.y;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist > 8.0f && dist < 245.0f) {
                float pull = (1.0f - dist / 245.0f) * 860.0f + 260.0f;
                ball_.vel.x += (dx / dist) * pull * dt;
                ball_.vel.y += (dy / dist) * pull * dt;
            }
        }
    }

    float minDist = PLAYER_RADIUS + ballR;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        // Do not let the kicker's own body cancel/intercept the ball during the instant of kick release!
        if (p.kickFlash > 0.12f && ball_.lastTouch == p.id) continue;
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
            if (ball_.lastTouch != p.id) {
                ball_.superShotTimer = 0.0f;
            }
            ball_.lastTouch = p.id;
            if (p.touchChargeCd <= 0.0f) {
                p.superMeter = std::min(100.0f, p.superMeter + (p.dashTimer > 0.0f ? 10.0f : 6.0f));
                p.touchChargeCd = 0.35f;
            }
            if (p.dashTimer > 0.0f) {
                ball_.powerGlow = 0.45f;
            }
        }
    }

    ball_.pos.x += ball_.vel.x * dt;
    ball_.pos.y += ball_.vel.y * dt;

    float speed = std::sqrt(ball_.vel.x * ball_.vel.x + ball_.vel.y * ball_.vel.y);
    ball_.spinAngle += speed * dt * (ball_.superShotTimer > 0.0f ? 1.45f : 0.8f);

    float drag = std::pow(ball_.superShotTimer > 0.0f ? 0.62f : 0.42f, dt);
    ball_.vel.x *= drag;
    ball_.vel.y *= drag;

    if (ball_.pos.y - ballR < FIELD_TOP) {
        ball_.pos.y = FIELD_TOP + ballR;
        ball_.vel.y = std::fabs(ball_.vel.y) * 0.85f;
    } else if (ball_.pos.y + ballR > FIELD_BOTTOM) {
        ball_.pos.y = FIELD_BOTTOM - ballR;
        ball_.vel.y = -std::fabs(ball_.vel.y) * 0.85f;
    }

    // Perisai Gawang (Goal Shield) active blocker bounces incoming shots back into field!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& p = players_[i];
        if (p.shieldTimer <= 0.0f) continue;
        Vector2 sp = GetGoalShieldPos(p.id);
        float nearX = std::clamp(ball_.pos.x, sp.x - SHIELD_HALF_WIDTH, sp.x + SHIELD_HALF_WIDTH);
        float nearY = std::clamp(ball_.pos.y, sp.y - SHIELD_HALF_HEIGHT, sp.y + SHIELD_HALF_HEIGHT);
        float dx = ball_.pos.x - nearX;
        float dy = ball_.pos.y - nearY;
        if (dx * dx + dy * dy < ballR * ballR) {
            float pushDir = (p.id == PlayerId::Tupi) ? 1.0f : -1.0f;
            ball_.pos.x = sp.x + pushDir * (SHIELD_HALF_WIDTH + ballR + 2.0f);
            float reboundSpd = std::max(440.0f, std::fabs(ball_.vel.x) * 1.05f);
            ball_.vel.x = pushDir * reboundSpd;
            ball_.vel.y += (ball_.pos.y - sp.y) * 3.5f;
            ball_.superShotTimer = 0.0f;
            ball_.powerGlow = 0.55f;

            BolaEvent ev;
            ev.type = BolaEventType::ShieldBlocked;
            ev.pos = {sp.x, ball_.pos.y};
            ev.actor = p.id;
            frameEvents_.push_back(ev);
        }
    }

    bool inGoalMouthY = (ball_.pos.y > GOAL_TOP + ballR * 0.25f) &&
                        (ball_.pos.y < GOAL_BOTTOM - ballR * 0.25f);

    if (ball_.pos.x - ballR < FIELD_LEFT) {
        if (inGoalMouthY) {
            if (ball_.pos.x < FIELD_LEFT - ballR * 0.65f) {
                ScoreGoal(PlayerId::Rara);
                return;
            }
        } else {
            ball_.pos.x = FIELD_LEFT + ballR;
            ball_.vel.x = std::fabs(ball_.vel.x) * 0.85f;
        }
    }

    if (ball_.pos.x + ballR > FIELD_RIGHT) {
        if (inGoalMouthY) {
            if (ball_.pos.x > FIELD_RIGHT + ballR * 0.65f) {
                ScoreGoal(PlayerId::Tupi);
                return;
            }
        } else {
            ball_.pos.x = FIELD_RIGHT - ballR;
            ball_.vel.x = -std::fabs(ball_.vel.x) * 0.85f;
        }
    }
}

void BolaSimulation::ScoreGoal(PlayerId scorer) {
    scores_[static_cast<int>(scorer)]++;
    lastScorer_ = scorer;

    // Comeback Super Meter charge for the player who conceded!
    int concededIdx = 1 - static_cast<int>(scorer);
    players_[concededIdx].superMeter = std::min(100.0f, players_[concededIdx].superMeter + 25.0f);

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
