#include "games/duel/DuelLogic.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace duel {

namespace {
    bool Overlaps(Rectangle a, Rectangle b) {
        return (a.x < b.x + b.width) && (a.x + a.width > b.x) &&
               (a.y < b.y + b.height) && (a.y + a.height > b.y);
    }
}

DuelSimulation::DuelSimulation() {
    // 3 bouncy floating dojo platforms above the main floor (y = 602)
    platforms_ = {
        {170.0f, 462.0f, 230.0f, 20.0f},
        {880.0f, 462.0f, 230.0f, 20.0f},
        {515.0f, 344.0f, 250.0f, 20.0f}
    };
    ResetMatch();
}

void DuelSimulation::ResetMatch() {
    roundsWon_ = {0, 0};
    roundNumber_ = 1;
    matchOver_ = false;
    matchWinner_ = PlayerId::Tupi;
    StartRound();
}

void DuelSimulation::StartRound() {
    projectiles_.clear();
    powerups_.clear();
    roundTimer_ = ROUND_TIME_LIMIT;
    roundOver_ = false;
    roundTransitionTimer_ = 0.0f;
    roundBannerTimer_ = 1.4f;
    powerupSpawnTimer_ = 7.0f;

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        int prevHits = fighters_[i].hitsLanded;
        fighters_[i] = FighterState{};
        fighters_[i].id = static_cast<PlayerId>(i);
        fighters_[i].hitsLanded = (roundNumber_ == 1) ? 0 : prevHits;
        fighters_[i].rect = {
            (i == 0) ? 260.0f : (ARENA_RIGHT - 260.0f - FIGHTER_W),
            FLOOR_Y - FIGHTER_H,
            FIGHTER_W,
            FIGHTER_H
        };
        fighters_[i].facing = (i == 0) ? 1.0f : -1.0f;
        fighters_[i].onGround = true;
        fighters_[i].jumpsRemaining = 2;
    }
}

void DuelSimulation::Update(float dt, const DuelCommand& p1Cmd, const DuelCommand& p2Cmd) {
    frameEvents_.clear();
    roundBannerTimer_ = std::max(0.0f, roundBannerTimer_ - dt);

    if (matchOver_) {
        return;
    }

    if (roundOver_) {
        roundTransitionTimer_ -= dt;
        if (roundTransitionTimer_ <= 0.0f) {
            roundNumber_++;
            StartRound();
        }
        return;
    }

    roundTimer_ = std::max(0.0f, roundTimer_ - dt);

    UpdateFighter(0, dt, p1Cmd);
    UpdateFighter(1, dt, p2Cmd);
    ResolveMeleeAttacks();
    UpdateProjectiles(dt);
    UpdatePowerups(dt);

    // Check KO or time-up
    if (!roundOver_) {
        if (fighters_[0].hp <= 0.0f && fighters_[1].hp <= 0.0f) {
            FinishRound(PlayerId::Tupi);
        } else if (fighters_[0].hp <= 0.0f) {
            FinishRound(PlayerId::Rara);
        } else if (fighters_[1].hp <= 0.0f) {
            FinishRound(PlayerId::Tupi);
        } else if (roundTimer_ <= 0.0f) {
            FinishRound((fighters_[0].hp >= fighters_[1].hp) ? PlayerId::Tupi : PlayerId::Rara);
        }
    }
}

void DuelSimulation::UpdateFighter(int idx, float dt, const DuelCommand& cmd) {
    auto& f = fighters_[idx];
    f.attackTimer = std::max(0.0f, f.attackTimer - dt);
    f.attackCooldown = std::max(0.0f, f.attackCooldown - dt);
    f.comboWindow = std::max(0.0f, f.comboWindow - dt);
    if (f.comboWindow <= 0.0f && f.attackTimer <= 0.0f) {
        f.comboStep = 0;
    }
    f.specialCooldown = std::max(0.0f, f.specialCooldown - dt);
    f.hitstunTimer = std::max(0.0f, f.hitstunTimer - dt);
    f.hitFlashTimer = std::max(0.0f, f.hitFlashTimer - dt);

    const bool canAct = (f.hitstunTimer <= 0.0f && f.dashTimer <= 0.0f);
    f.blocking = canAct && cmd.blockHeld && f.onGround && (f.attackTimer <= 0.0f);

    if (f.dashTimer > 0.0f) {
        f.dashTimer = std::max(0.0f, f.dashTimer - dt);
        f.vel.x = f.facing * 690.0f;
        f.vel.y = 0.0f;
        f.isMoving = true;
    } else if (canAct) {
        float mx = std::clamp(cmd.moveX, -1.0f, 1.0f);
        if (f.blocking) {
            f.vel.x *= std::max(0.0f, 1.0f - dt * 14.0f);
            f.isMoving = false;
        } else if (std::fabs(mx) > 0.14f) {
            f.facing = (mx > 0.0f) ? 1.0f : -1.0f;
            float speedMul = (f.attackTimer > 0.0f) ? 0.45f : 1.0f;
            f.vel.x = mx * MOVE_SPEED * speedMul;
            f.isMoving = true;
            f.walkPhase += dt * 1.15f;
        } else {
            f.vel.x *= std::max(0.0f, 1.0f - dt * 16.0f);
            f.isMoving = false;
            f.walkPhase += dt;
            // Tekken-style neutral auto-face toward opponent
            if (f.onGround && f.attackTimer <= 0.0f) {
                const auto& opp = fighters_[1 - idx];
                float diffX = (opp.rect.x + opp.rect.width * 0.5f) - (f.rect.x + f.rect.width * 0.5f);
                if (std::fabs(diffX) > 12.0f) {
                    f.facing = (diffX >= 0.0f) ? 1.0f : -1.0f;
                }
            }
        }

        // Jump (with double-jump)
        if (cmd.jumpPressed && f.jumpsRemaining > 0 && !f.blocking) {
            f.vel.y = JUMP_VEL * (f.jumpsRemaining == 2 ? 1.0f : 0.90f);
            f.onGround = false;
            f.jumpsRemaining--;
        }

        // Action 1: Fast 3-hit Melee Combo
        if (cmd.attackPressed && f.attackCooldown <= 0.0f && !f.blocking) {
            f.comboStep = (f.comboWindow > 0.0f && f.comboStep < 3) ? (f.comboStep + 1) : 1;
            f.attackTimer = (f.comboStep == 3) ? 0.24f : 0.17f;
            f.attackCooldown = (f.comboStep == 3) ? 0.40f : 0.22f;
            f.comboWindow = 0.58f;
            f.currentSwingHit = false;
            // Small forward lunge on strike
            f.vel.x += f.facing * (f.comboStep == 3 ? 170.0f : 90.0f);
        }

        // Action 2: Character Signature Special Move
        if (cmd.specialPressed && f.specialCooldown <= 0.0f && !f.blocking) {
            f.specialCooldown = SPECIAL_COOLDOWN;
            DuelEvent ev;
            ev.type = DuelEventType::SpecialUsed;
            ev.pos = {f.rect.x + f.rect.width * 0.5f, f.rect.y + f.rect.height * 0.5f};
            ev.actor = f.id;
            frameEvents_.push_back(ev);

            if (f.id == PlayerId::Tupi) {
                // Tupi: Blazing Fox Dash!
                f.dashTimer = 0.28f;
                f.dashHit = false;
                f.vel.x = f.facing * 690.0f;
                f.vel.y = 0.0f;
            } else {
                // Rara: Star Ribbon Wave projectile!
                SpecialProjectile proj;
                proj.owner = PlayerId::Rara;
                proj.pos = {f.rect.x + f.rect.width * 0.5f + f.facing * 26.0f, f.rect.y + f.rect.height * 0.45f};
                proj.velX = f.facing * 590.0f;
                proj.radius = 20.0f;
                proj.damage = 20.0f;
                proj.life = 1.6f;
                projectiles_.push_back(proj);
            }
        }
    } else {
        // Hitstun friction
        f.vel.x *= std::max(0.0f, 1.0f - dt * 6.0f);
        f.isMoving = false;
    }

    // Physics integration
    float prevBottom = f.rect.y + f.rect.height;
    if (f.dashTimer <= 0.0f) {
        f.vel.y = std::min(MAX_FALL, f.vel.y + GRAVITY * dt);
    }

    f.rect.x += f.vel.x * dt;
    f.rect.x = std::clamp(f.rect.x, ARENA_LEFT, ARENA_RIGHT - f.rect.width);

    f.rect.y += f.vel.y * dt;
    f.onGround = false;

    // Main floor collision
    if (f.rect.y + f.rect.height >= FLOOR_Y) {
        f.rect.y = FLOOR_Y - f.rect.height;
        f.vel.y = 0.0f;
        f.onGround = true;
        f.jumpsRemaining = 2;
    }

    // One-way floating platforms (land from above unless holding Down)
    if (!f.onGround && f.vel.y >= 0.0f && !cmd.blockHeld) {
        float newBottom = f.rect.y + f.rect.height;
        for (const auto& plat : platforms_) {
            bool horiz = (f.rect.x + f.rect.width > plat.x + 6.0f) && (f.rect.x < plat.x + plat.width - 6.0f);
            if (horiz && prevBottom <= plat.y + 8.0f && newBottom >= plat.y) {
                f.rect.y = plat.y - f.rect.height;
                f.vel.y = 0.0f;
                f.onGround = true;
                f.jumpsRemaining = 2;
                break;
            }
        }
    }
}

void DuelSimulation::ResolveMeleeAttacks() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& atk = fighters_[i];
        int victimIdx = 1 - i;
        const auto& vic = fighters_[victimIdx];

        // Normal 3-hit melee hitbox
        if (atk.attackTimer > 0.0f && !atk.currentSwingHit) {
            float reach = (atk.comboStep == 3) ? 58.0f : 48.0f;
            Rectangle hitBox{
                (atk.facing > 0.0f) ? (atk.rect.x + atk.rect.width - 4.0f) : (atk.rect.x - reach + 4.0f),
                atk.rect.y + 4.0f,
                reach,
                atk.rect.height - 8.0f
            };
            if (Overlaps(hitBox, vic.rect)) {
                atk.currentSwingHit = true;
                float dmg = (atk.comboStep == 1) ? 10.0f : (atk.comboStep == 2 ? 12.0f : 16.0f);
                float kx = atk.facing * (atk.comboStep == 3 ? 420.0f : 230.0f);
                float ky = (atk.comboStep == 3) ? -290.0f : -130.0f;
                ApplyHit(i, victimIdx, dmg, kx, ky, atk.comboStep);
            }
        }

        // Tupi's Blazing Fox Dash contact hitbox
        if (atk.dashTimer > 0.0f && !atk.dashHit) {
            Rectangle dashBox{atk.rect.x - 8.0f, atk.rect.y - 4.0f, atk.rect.width + 16.0f, atk.rect.height + 8.0f};
            if (Overlaps(dashBox, vic.rect)) {
                atk.dashHit = true;
                ApplyHit(i, victimIdx, 22.0f, atk.facing * 480.0f, -310.0f, 4);
            }
        }
    }
}

void DuelSimulation::UpdateProjectiles(float dt) {
    for (auto& proj : projectiles_) {
        if (!proj.active) continue;
        proj.pos.x += proj.velX * dt;
        proj.life -= dt;
        if (proj.life <= 0.0f || proj.pos.x < ARENA_LEFT - 30.0f || proj.pos.x > ARENA_RIGHT + 30.0f) {
            proj.active = false;
            continue;
        }

        int attackerIdx = static_cast<int>(proj.owner);
        int victimIdx = 1 - attackerIdx;
        Rectangle pBox{proj.pos.x - proj.radius, proj.pos.y - proj.radius, proj.radius * 2.0f, proj.radius * 2.0f};
        if (Overlaps(pBox, fighters_[victimIdx].rect)) {
            proj.active = false;
            float dir = (proj.velX >= 0.0f) ? 1.0f : -1.0f;
            ApplyHit(attackerIdx, victimIdx, proj.damage, dir * 430.0f, -260.0f, 4);
        }
    }

    projectiles_.erase(
        std::remove_if(projectiles_.begin(), projectiles_.end(),
                       [](const SpecialProjectile& p) { return !p.active; }),
        projectiles_.end());
}

void DuelSimulation::UpdatePowerups(float dt) {
    powerupSpawnTimer_ -= dt;
    if (powerupSpawnTimer_ <= 0.0f && powerups_.size() < 2) {
        ArenaPowerup pu;
        int spot = (roundNumber_ + static_cast<int>(roundTimer_)) % 3;
        if (spot == 0) {
            pu.pos = {640.0f, 314.0f}; // Top center platform
        } else if (spot == 1) {
            pu.pos = {640.0f, FLOOR_Y - 26.0f}; // Center floor
        } else {
            pu.pos = {(fighters_[0].hp < fighters_[1].hp) ? 285.0f : 995.0f, 432.0f};
        }
        pu.kind = (static_cast<int>(roundTimer_) % 2 == 0) ? PowerupKind::Heal : PowerupKind::Energy;
        pu.life = 11.0f;
        powerups_.push_back(pu);
        powerupSpawnTimer_ = 8.5f;
    }

    for (auto it = powerups_.begin(); it != powerups_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = powerups_.erase(it);
            continue;
        }

        Rectangle box{it->pos.x - 18.0f, it->pos.y - 18.0f, 36.0f, 36.0f};
        bool picked = false;
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            if (Overlaps(fighters_[i].rect, box)) {
                if (it->kind == PowerupKind::Heal) {
                    fighters_[i].hp = std::min(MAX_HP, fighters_[i].hp + 18.0f);
                } else {
                    fighters_[i].specialCooldown = 0.0f;
                }
                DuelEvent ev;
                ev.type = DuelEventType::PowerupCollected;
                ev.pos = it->pos;
                ev.actor = fighters_[i].id;
                ev.value = (it->kind == PowerupKind::Heal) ? 1 : 2;
                frameEvents_.push_back(ev);
                picked = true;
                break;
            }
        }

        if (picked) {
            it = powerups_.erase(it);
        } else {
            ++it;
        }
    }
}

void DuelSimulation::ApplyHit(int attackerIdx, int victimIdx, float baseDamage, float knockX, float knockY, int comboTag) {
    auto& atk = fighters_[attackerIdx];
    auto& vic = fighters_[victimIdx];

    Vector2 hitPos{vic.rect.x + vic.rect.width * 0.5f, vic.rect.y + vic.rect.height * 0.45f};

    if (vic.blocking) {
        float chipDmg = std::max(2.0f, baseDamage * 0.25f);
        vic.hp = std::max(0.0f, vic.hp - chipDmg);
        vic.vel.x = knockX * 0.35f;
        vic.hitFlashTimer = 0.12f;

        DuelEvent ev;
        ev.type = DuelEventType::HitBlocked;
        ev.pos = hitPos;
        ev.actor = vic.id;
        ev.value = static_cast<int>(chipDmg);
        frameEvents_.push_back(ev);
        return;
    }

    vic.hp = std::max(0.0f, vic.hp - baseDamage);
    vic.vel.x = knockX;
    vic.vel.y = knockY;
    vic.onGround = false;
    vic.hitstunTimer = (comboTag >= 3) ? 0.30f : 0.18f;
    vic.hitFlashTimer = 0.22f;
    vic.attackTimer = 0.0f;
    atk.hitsLanded++;

    DuelEvent ev;
    ev.type = DuelEventType::HitLanded;
    ev.pos = hitPos;
    ev.actor = atk.id;
    ev.value = static_cast<int>(baseDamage);
    frameEvents_.push_back(ev);
}

void DuelSimulation::FinishRound(PlayerId winner) {
    roundOver_ = true;
    roundWinner_ = winner;
    roundsWon_[static_cast<int>(winner)]++;

    DuelEvent ev;
    ev.type = DuelEventType::RoundEnded;
    ev.pos = {640.0f, 320.0f};
    ev.actor = winner;
    ev.value = roundNumber_;
    frameEvents_.push_back(ev);

    if (roundsWon_[static_cast<int>(winner)] >= ROUNDS_TO_WIN) {
        matchOver_ = true;
        matchWinner_ = winner;
        DuelEvent mev;
        mev.type = DuelEventType::MatchEnded;
        mev.pos = {640.0f, 320.0f};
        mev.actor = winner;
        frameEvents_.push_back(mev);
    } else {
        roundTransitionTimer_ = 2.0f;
    }
}

const FighterState& DuelSimulation::GetFighter(PlayerId id) const {
    return fighters_[static_cast<int>(id)];
}

FighterState& DuelSimulation::GetFighterMutable(PlayerId id) {
    return fighters_[static_cast<int>(id)];
}

} // namespace duel

} // namespace trp
