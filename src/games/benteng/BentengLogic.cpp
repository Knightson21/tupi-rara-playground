#include "games/benteng/BentengLogic.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace benteng {

namespace {
    constexpr UpgradeCard UPGRADE_SPECS[6] = {
        {UpgradeType::AttackSpeed,       "Attack Speed+", "+25% kecepatan tembak otomatis",           {255, 208, 66, 255}},
        {UpgradeType::Damage,            "Damage+",       "+35% damage setiap proyektil",             {245, 108, 86, 255}},
        {UpgradeType::MoveSpeed,         "Move Speed+",   "+15% gerak & cooldown Dash lebih cepat",   {78, 214, 126, 255}},
        {UpgradeType::MultiShot,         "Multi-Shot",    "+1 proyektil tambahan tiap tembakan!",     {172, 118, 255, 255}},
        {UpgradeType::FortressReinforce, "Benteng Kokoh", "Pulihkan +45 HP Benteng & Repair +35%",    {64, 168, 242, 255}},
        {UpgradeType::TeamVitality,      "Vitalitas",     "Max HP +20 & pulihkan +40 HP pemain",      {242, 118, 178, 255}}
    };

    float VecDistSq(Vector2 a, Vector2 b) {
        float dx = a.x - b.x;
        float dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    float VecLen(Vector2 v) {
        return std::sqrt(v.x * v.x + v.y * v.y);
    }

    Vector2 VecNormalize(Vector2 v) {
        float l = VecLen(v);
        if (l < 0.0001f) return {0.0f, 0.0f};
        return {v.x / l, v.y / l};
    }
}

const UpgradeCard& GetUpgradeCardSpec(UpgradeType type) {
    int idx = std::clamp(static_cast<int>(type), 0, 5);
    return UPGRADE_SPECS[idx];
}

BentengSimulation::BentengSimulation(uint32_t rngSeed) {
    Reset(rngSeed);
}

uint32_t BentengSimulation::NextRand() {
    if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

void BentengSimulation::Reset(uint32_t rngSeed) {
    if (rngSeed == 0) {
        rngState_ = static_cast<uint32_t>(std::time(nullptr)) ^ 0x5B3A91C7u;
    } else {
        rngState_ = rngSeed;
    }

    phase_ = MatchPhase::Playing;
    defeatReason_ = DefeatReason::None;
    elapsedTime_ = 0.0f;
    fortressMaxHp_ = FORTRESS_MAX_HP;
    fortressHp_ = FORTRESS_MAX_HP;
    fortressHurtFlash_ = 0.0f;
    repairEventTimer_ = 0.0f;

    teamLevel_ = 1;
    teamExp_ = 0;
    expToNextLevel_ = 8;
    totalKills_ = 0;
    spawnTimer_ = 0.9f;
    autoSpawnEnabled_ = true;
    nextEnemyId_ = 1;

    enemies_.clear();
    projectiles_.clear();
    expGems_.clear();
    frameEvents_.clear();

    heroes_[0] = HeroState{};
    heroes_[0].id = PlayerId::Tupi;
    heroes_[0].pos = {FORTRESS_POS.x - 104.0f, FORTRESS_POS.y};
    heroes_[0].facing = {-1.0f, 0.0f};

    heroes_[1] = HeroState{};
    heroes_[1].id = PlayerId::Rara;
    heroes_[1].pos = {FORTRESS_POS.x + 104.0f, FORTRESS_POS.y};
    heroes_[1].facing = {1.0f, 0.0f};

    upgradeChoices_ = {
        GetUpgradeCardSpec(UpgradeType::AttackSpeed),
        GetUpgradeCardSpec(UpgradeType::Damage),
        GetUpgradeCardSpec(UpgradeType::MultiShot)
    };
}

float BentengSimulation::GetRemainingTime() const {
    return std::max(0.0f, SURVIVAL_TARGET_TIME - elapsedTime_);
}

int BentengSimulation::GetCurrentWave() const {
    if (elapsedTime_ < 30.0f) return 1;
    if (elapsedTime_ < 60.0f) return 2;
    if (elapsedTime_ < 90.0f) return 3;
    return 4;
}

void BentengSimulation::SetFortressHp(float hp) {
    fortressHp_ = std::clamp(hp, 0.0f, fortressMaxHp_);
}

void BentengSimulation::Update(float dt, const HeroCommand& p1Cmd, const HeroCommand& p2Cmd) {
    frameEvents_.clear();
    std::array<HeroCommand, PLAYER_COUNT> cmds = {p1Cmd, p2Cmd};

    fortressHurtFlash_ = std::max(0.0f, fortressHurtFlash_ - dt * 3.0f);

    if (phase_ == MatchPhase::Playing) {
        UpdatePlaying(dt, cmds);
    } else if (phase_ == MatchPhase::UpgradeSelection) {
        UpdateUpgradeSelection(cmds);
    }
}

void BentengSimulation::UpdatePlaying(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    elapsedTime_ += dt;
    if (elapsedTime_ >= SURVIVAL_TARGET_TIME) {
        elapsedTime_ = SURVIVAL_TARGET_TIME;
        phase_ = MatchPhase::Victory;
        return;
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        UpdateHero(heroes_[i], cmds[i], dt);
    }

    UpdateRevives(dt);

    if (autoSpawnEnabled_) {
        UpdateWaveSpawner(dt);
    }

    UpdateEnemies(dt);
    UpdateProjectiles(dt);
    UpdateExpGems(dt);

    // Check defeat conditions
    if (fortressHp_ <= 0.0f) {
        fortressHp_ = 0.0f;
        phase_ = MatchPhase::Defeat;
        defeatReason_ = DefeatReason::FortressDestroyed;
        return;
    }
    if (heroes_[0].downed && heroes_[1].downed) {
        phase_ = MatchPhase::Defeat;
        defeatReason_ = DefeatReason::BothPlayersDowned;
        return;
    }
}

void BentengSimulation::UpdateHero(HeroState& hero, const HeroCommand& cmd, float dt) {
    hero.hurtFlash = std::max(0.0f, hero.hurtFlash - dt * 3.2f);
    hero.invulnTimer = std::max(0.0f, hero.invulnTimer - dt);
    hero.dashCooldown = std::max(0.0f, hero.dashCooldown - dt);
    hero.isRepairing = false;

    if (hero.downed) {
        hero.isMoving = false;
        hero.dashTimer = 0.0f;
        return;
    }

    // Determine proximity to Fortress for Repair
    float distFort = std::sqrt(VecDistSq(hero.pos, FORTRESS_POS));
    hero.nearFortress = (distFort <= REPAIR_RADIUS);

    // Dash trigger (Action 1)
    if (cmd.dashPressed && hero.dashCooldown <= 0.0f && hero.dashTimer <= 0.0f) {
        Vector2 dir = VecNormalize(cmd.move);
        if (VecLen(dir) < 0.1f) {
            dir = VecNormalize(hero.facing);
            if (VecLen(dir) < 0.1f) dir = {1.0f, 0.0f};
        }
        hero.dashDir = dir;
        hero.dashTimer = DASH_DURATION;
        hero.dashCooldown = hero.dashCooldownMax;
        hero.invulnTimer = std::max(hero.invulnTimer, DASH_DURATION + 0.08f);

        SimEvent ev;
        ev.type = SimEventType::PlayerDashed;
        ev.pos = hero.pos;
        ev.actor = hero.id;
        frameEvents_.push_back(ev);
    }

    // Repair Fortress when close and holding Action 2
    if (cmd.repairHeld && hero.nearFortress && fortressHp_ < fortressMaxHp_ && hero.dashTimer <= 0.0f) {
        hero.isRepairing = true;
        float heal = hero.repairRate * dt;
        fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + heal);
        repairEventTimer_ -= dt;
        if (repairEventTimer_ <= 0.0f) {
            SimEvent ev;
            ev.type = SimEventType::FortressRepaired;
            ev.pos = FORTRESS_POS;
            ev.actor = hero.id;
            ev.value = static_cast<int>(std::round(hero.repairRate * 0.25f));
            frameEvents_.push_back(ev);
            repairEventTimer_ = 0.22f;
        }
    }

    // Movement
    if (hero.dashTimer > 0.0f) {
        hero.dashTimer = std::max(0.0f, hero.dashTimer - dt);
        hero.pos.x += hero.dashDir.x * DASH_SPEED * dt;
        hero.pos.y += hero.dashDir.y * DASH_SPEED * dt;
        hero.isMoving = true;
        hero.walkPhase += dt * 2.5f;
    } else {
        float mag = VecLen(cmd.move);
        hero.isMoving = (mag > 0.08f);
        if (hero.isMoving) {
            float speedFactor = hero.isRepairing ? 0.55f : 1.0f;
            hero.pos.x += cmd.move.x * hero.moveSpeed * speedFactor * dt;
            hero.pos.y += cmd.move.y * hero.moveSpeed * speedFactor * dt;
            hero.facing = {cmd.move.x / mag, cmd.move.y / mag};
            hero.walkPhase += dt * (0.8f + 0.5f * mag);
        } else {
            hero.walkPhase += dt;
        }
    }

    // Keep hero outside solid Fortress wall
    Vector2 fromFort{hero.pos.x - FORTRESS_POS.x, hero.pos.y - FORTRESS_POS.y};
    float minDist = FORTRESS_RADIUS + PLAYER_RADIUS;
    float d = VecLen(fromFort);
    if (d < minDist) {
        Vector2 n = (d > 0.001f) ? Vector2{fromFort.x / d, fromFort.y / d} : Vector2{1.0f, 0.0f};
        hero.pos.x = FORTRESS_POS.x + n.x * minDist;
        hero.pos.y = FORTRESS_POS.y + n.y * minDist;
    }

    // Clamp to arena boundaries
    hero.pos.x = std::clamp(hero.pos.x, ARENA_LEFT + PLAYER_RADIUS, ARENA_RIGHT - PLAYER_RADIUS);
    hero.pos.y = std::clamp(hero.pos.y, ARENA_TOP + PLAYER_RADIUS, ARENA_BOTTOM - PLAYER_RADIUS);

    // Auto-attack nearest enemy
    UpdateAutoAttack(hero, dt);
}

void BentengSimulation::UpdateAutoAttack(HeroState& hero, float dt) {
    hero.fireTimer = std::max(0.0f, hero.fireTimer - dt);
    if (hero.fireTimer > 0.0f || enemies_.empty()) {
        return;
    }

    // Find nearest enemy within attack range
    const EnemyEntity* nearest = nullptr;
    float bestDistSq = PLAYER_ATTACK_RANGE * PLAYER_ATTACK_RANGE;
    for (const auto& e : enemies_) {
        float dSq = VecDistSq(hero.pos, e.pos);
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            nearest = &e;
        }
    }

    if (!nearest) return;

    Vector2 aim = VecNormalize({nearest->pos.x - hero.pos.x, nearest->pos.y - hero.pos.y});
    float baseAngle = std::atan2(aim.y, aim.x);
    int count = std::max(1, hero.projectileCount);
    constexpr float spreadStep = 0.16f; // ~9 degrees between multi-shot bolts
    constexpr float projSpeed = 540.0f;

    for (int i = 0; i < count; ++i) {
        float offset = (static_cast<float>(i) - static_cast<float>(count - 1) * 0.5f) * spreadStep;
        float angle = baseAngle + offset;

        ProjectileEntity proj;
        proj.owner = hero.id;
        proj.pos = {hero.pos.x + std::cos(angle) * 18.0f, hero.pos.y - 10.0f + std::sin(angle) * 18.0f};
        proj.vel = {std::cos(angle) * projSpeed, std::sin(angle) * projSpeed};
        proj.damage = hero.damage;
        proj.radius = (hero.damage >= 28.0f) ? 7.5f : 6.0f;
        proj.life = 1.25f;
        projectiles_.push_back(proj);
    }

    hero.fireTimer = hero.fireInterval;

    SimEvent ev;
    ev.type = SimEventType::ShotFired;
    ev.pos = hero.pos;
    ev.actor = hero.id;
    frameEvents_.push_back(ev);
}

void BentengSimulation::UpdateRevives(float dt) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        HeroState& target = heroes_[i];
        HeroState& helper = heroes_[1 - i];
        target.beingRevived = false;

        if (!target.downed) {
            target.reviveProgress = 0.0f;
            continue;
        }

        if (!helper.downed && VecDistSq(target.pos, helper.pos) <= REVIVE_RADIUS * REVIVE_RADIUS) {
            target.beingRevived = true;
            target.reviveProgress += dt;
            if (target.reviveProgress >= REVIVE_DURATION) {
                target.downed = false;
                target.reviveProgress = 0.0f;
                target.beingRevived = false;
                target.hp = target.maxHp * 0.65f;
                target.invulnTimer = 1.8f;

                SimEvent ev;
                ev.type = SimEventType::PlayerRevived;
                ev.pos = target.pos;
                ev.actor = target.id;
                frameEvents_.push_back(ev);
            }
        } else {
            // Gently decay progress if rescuer steps away
            target.reviveProgress = std::max(0.0f, target.reviveProgress - dt * 0.8f);
        }
    }
}

void BentengSimulation::UpdateWaveSpawner(float dt) {
    spawnTimer_ -= dt;
    if (spawnTimer_ > 0.0f) return;

    int wave = GetCurrentWave();
    // Escalating spawn cadence and batch size across the 4 waves (2 minutes total)
    float interval = (wave == 1) ? 1.45f : (wave == 2 ? 1.12f : (wave == 3 ? 0.90f : 0.72f));
    int batchSize = (wave == 1) ? 1 : (wave == 2 ? 2 : (wave == 3 ? 2 : 3));

    // Soft cap on simultaneous enemies to keep arena readable & fair
    if (enemies_.size() < 42) {
        for (int b = 0; b < batchSize; ++b) {
            uint32_t roll = NextRand() % 100;
            EnemyType type = EnemyType::Swarm;
            if (wave == 1) {
                type = (roll < 82) ? EnemyType::Swarm : EnemyType::Raider;
            } else if (wave == 2) {
                type = (roll < 55) ? EnemyType::Swarm : (roll < 85 ? EnemyType::Raider : EnemyType::Brute);
            } else if (wave == 3) {
                type = (roll < 42) ? EnemyType::Swarm : (roll < 74 ? EnemyType::Raider : EnemyType::Brute);
            } else {
                type = (roll < 34) ? EnemyType::Swarm : (roll < 66 ? EnemyType::Raider : EnemyType::Brute);
            }
            SpawnEnemyAtEdge(type);
        }
    }

    spawnTimer_ = interval;
}

void BentengSimulation::SpawnEnemyAtEdge(EnemyType type) {
    uint32_t side = NextRand() % 4;
    Vector2 pos{0.0f, 0.0f};
    float pad = 26.0f;

    auto randRange = [&](float lo, float hi) {
        return lo + (static_cast<float>(NextRand() % 10000) / 10000.0f) * (hi - lo);
    };

    switch (side) {
        case 0: // Top
            pos = {randRange(ARENA_LEFT, ARENA_RIGHT), ARENA_TOP - pad};
            break;
        case 1: // Bottom
            pos = {randRange(ARENA_LEFT, ARENA_RIGHT), ARENA_BOTTOM + pad};
            break;
        case 2: // Left
            pos = {ARENA_LEFT - pad, randRange(ARENA_TOP, ARENA_BOTTOM)};
            break;
        default: // Right
            pos = {ARENA_RIGHT + pad, randRange(ARENA_TOP, ARENA_BOTTOM)};
            break;
    }

    SpawnEnemyDirect(type, pos);
}

int BentengSimulation::SpawnEnemyDirect(EnemyType type, Vector2 pos) {
    EnemyEntity e;
    e.id = nextEnemyId_++;
    e.type = type;
    e.pos = pos;
    e.animPhase = static_cast<float>(e.id) * 0.65f;

    // Gentle HP scaling in later waves
    float waveMult = 1.0f + 0.14f * static_cast<float>(GetCurrentWave() - 1);

    switch (type) {
        case EnemyType::Swarm:
            e.radius = 15.0f;
            e.maxHp = std::round(30.0f * waveMult);
            e.speed = 92.0f;
            e.contactDamage = 12.0f;
            e.fortressDamage = 9.0f;
            e.expValue = 1;
            break;
        case EnemyType::Raider:
            e.radius = 16.0f;
            e.maxHp = std::round(44.0f * waveMult);
            e.speed = 126.0f;
            e.contactDamage = 16.0f;
            e.fortressDamage = 10.0f;
            e.expValue = 2;
            break;
        case EnemyType::Brute:
            e.radius = 24.0f;
            e.maxHp = std::round(115.0f * waveMult);
            e.speed = 58.0f;
            e.contactDamage = 24.0f;
            e.fortressDamage = 20.0f;
            e.expValue = 4;
            break;
    }
    e.hp = e.maxHp;
    enemies_.push_back(e);
    return e.id;
}

void BentengSimulation::SpawnExpGemDirect(Vector2 pos, int value) {
    ExpGem gem;
    gem.pos = pos;
    gem.value = std::max(1, value);
    expGems_.push_back(gem);
}

void BentengSimulation::UpdateEnemies(float dt) {
    for (auto& e : enemies_) {
        e.hitFlash = std::max(0.0f, e.hitFlash - dt * 5.0f);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.animPhase += dt * (e.speed / 16.0f);

        // Target selection:
        // - Brute always marches toward the Fortress
        // - Raider hunts nearest living hero (if within 420px), else Fortress
        // - Swarm marches toward Fortress, switching to a living hero if very close (< 150px)
        Vector2 target = FORTRESS_POS;
        if (e.type != EnemyType::Brute) {
            float aggroRange = (e.type == EnemyType::Raider) ? 440.0f : 155.0f;
            float bestDistSq = aggroRange * aggroRange;
            for (const auto& h : heroes_) {
                if (h.downed) continue;
                float dSq = VecDistSq(e.pos, h.pos);
                if (dSq < bestDistSq) {
                    bestDistSq = dSq;
                    target = h.pos;
                }
            }
        }

        Vector2 dir = VecNormalize({target.x - e.pos.x, target.y - e.pos.y});
        e.vel = {dir.x * e.speed, dir.y * e.speed};
        e.pos.x += e.vel.x * dt;
        e.pos.y += e.vel.y * dt;

        // Collision with Fortress -> deal periodic melee damage to Fortress
        Vector2 fromFort{e.pos.x - FORTRESS_POS.x, e.pos.y - FORTRESS_POS.y};
        float fortMinDist = FORTRESS_RADIUS + e.radius;
        float fortDist = VecLen(fromFort);
        if (fortDist < fortMinDist) {
            Vector2 n = (fortDist > 0.001f) ? Vector2{fromFort.x / fortDist, fromFort.y / fortDist} : Vector2{1.0f, 0.0f};
            e.pos.x = FORTRESS_POS.x + n.x * fortMinDist;
            e.pos.y = FORTRESS_POS.y + n.y * fortMinDist;

            if (e.attackCooldown <= 0.0f) {
                fortressHp_ = std::max(0.0f, fortressHp_ - e.fortressDamage);
                fortressHurtFlash_ = 1.0f;
                e.attackCooldown = 1.05f;

                SimEvent ev;
                ev.type = SimEventType::FortressHit;
                ev.pos = {FORTRESS_POS.x + n.x * FORTRESS_RADIUS, FORTRESS_POS.y + n.y * FORTRESS_RADIUS};
                ev.value = static_cast<int>(e.fortressDamage);
                frameEvents_.push_back(ev);
            }
        }

        // Collision with living heroes
        for (auto& h : heroes_) {
            if (h.downed) continue;
            float minDist = PLAYER_RADIUS + e.radius;
            float dSq = VecDistSq(h.pos, e.pos);
            if (dSq < minDist * minDist) {
                if (h.invulnTimer <= 0.0f) {
                    h.hp = std::max(0.0f, h.hp - e.contactDamage);
                    h.hurtFlash = 1.0f;
                    h.invulnTimer = 0.70f;

                    SimEvent ev;
                    ev.type = SimEventType::PlayerHurt;
                    ev.pos = h.pos;
                    ev.actor = h.id;
                    ev.value = static_cast<int>(e.contactDamage);
                    frameEvents_.push_back(ev);

                    if (h.hp <= 0.0f) {
                        h.downed = true;
                        h.reviveProgress = 0.0f;
                        SimEvent downEv;
                        downEv.type = SimEventType::PlayerDowned;
                        downEv.pos = h.pos;
                        downEv.actor = h.id;
                        frameEvents_.push_back(downEv);
                    }
                }
            }
        }
    }

    // Soft enemy-to-enemy separation so hordes spread cleanly instead of stacking onto 1 pixel
    for (size_t i = 0; i < enemies_.size(); ++i) {
        for (size_t j = i + 1; j < enemies_.size(); ++j) {
            Vector2 diff{enemies_[j].pos.x - enemies_[i].pos.x, enemies_[j].pos.y - enemies_[i].pos.y};
            float minDist = (enemies_[i].radius + enemies_[j].radius) * 0.85f;
            float dSq = diff.x * diff.x + diff.y * diff.y;
            if (dSq > 0.001f && dSq < minDist * minDist) {
                float d = std::sqrt(dSq);
                float push = (minDist - d) * 0.35f;
                float nx = diff.x / d;
                float ny = diff.y / d;
                enemies_[i].pos.x -= nx * push;
                enemies_[i].pos.y -= ny * push;
                enemies_[j].pos.x += nx * push;
                enemies_[j].pos.y += ny * push;
            }
        }
    }
}

void BentengSimulation::UpdateProjectiles(float dt) {
    for (auto it = projectiles_.begin(); it != projectiles_.end(); ) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool removeProj = (it->life <= 0.0f ||
                           it->pos.x < ARENA_LEFT - 40.0f || it->pos.x > ARENA_RIGHT + 40.0f ||
                           it->pos.y < ARENA_TOP - 40.0f || it->pos.y > ARENA_BOTTOM + 40.0f);

        if (!removeProj) {
            for (auto eIt = enemies_.begin(); eIt != enemies_.end(); ++eIt) {
                float hitR = it->radius + eIt->radius;
                if (VecDistSq(it->pos, eIt->pos) <= hitR * hitR) {
                    eIt->hp -= it->damage;
                    eIt->hitFlash = 1.0f;

                    // Light knockback
                    Vector2 kb = VecNormalize(it->vel);
                    float kbForce = (eIt->type == EnemyType::Brute) ? 4.0f : 11.0f;
                    eIt->pos.x += kb.x * kbForce;
                    eIt->pos.y += kb.y * kbForce;

                    SimEvent hitEv;
                    hitEv.type = SimEventType::EnemyHit;
                    hitEv.pos = it->pos;
                    hitEv.actor = it->owner;
                    hitEv.value = static_cast<int>(std::round(it->damage));
                    frameEvents_.push_back(hitEv);

                    if (eIt->hp <= 0.0f) {
                        totalKills_++;
                        heroes_[static_cast<int>(it->owner)].kills++;

                        // Drop EXP gem at enemy position
                        SpawnExpGemDirect(eIt->pos, eIt->expValue);

                        SimEvent killEv;
                        killEv.type = SimEventType::EnemyKilled;
                        killEv.pos = eIt->pos;
                        killEv.actor = it->owner;
                        killEv.enemyType = eIt->type;
                        frameEvents_.push_back(killEv);

                        enemies_.erase(eIt);
                    }

                    removeProj = true;
                    break;
                }
            }
        }

        if (removeProj) {
            it = projectiles_.erase(it);
        } else {
            ++it;
        }
    }
}

void BentengSimulation::UpdateExpGems(float dt) {
    constexpr float magnetRadius = 115.0f;
    constexpr float collectRadius = 24.0f;

    for (auto it = expGems_.begin(); it != expGems_.end(); ) {
        it->age += dt;

        // Attract toward nearest living hero
        const HeroState* targetHero = nullptr;
        float bestDistSq = magnetRadius * magnetRadius;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            float dSq = VecDistSq(it->pos, h.pos);
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                targetHero = &h;
            }
        }

        if (targetHero) {
            Vector2 dir = VecNormalize({targetHero->pos.x - it->pos.x, targetHero->pos.y - it->pos.y});
            float pullSpeed = 340.0f;
            it->pos.x += dir.x * pullSpeed * dt;
            it->pos.y += dir.y * pullSpeed * dt;

            if (VecDistSq(it->pos, targetHero->pos) <= collectRadius * collectRadius) {
                teamExp_ += it->value;

                SimEvent ev;
                ev.type = SimEventType::ExpCollected;
                ev.pos = targetHero->pos;
                ev.actor = targetHero->id;
                ev.value = it->value;
                frameEvents_.push_back(ev);

                it = expGems_.erase(it);

                if (teamExp_ >= expToNextLevel_) {
                    TriggerLevelUp();
                    return; // Pause immediately for upgrade card selection!
                }
                continue;
            }
        }

        ++it;
    }
}

void BentengSimulation::TriggerLevelUp() {
    teamExp_ -= expToNextLevel_;
    teamLevel_++;
    expToNextLevel_ = static_cast<int>(std::round(8.0f + static_cast<float>(teamLevel_ - 1) * 5.0f));

    // Pick 3 distinct random upgrade cards from the 6-card pool
    std::array<int, 6> pool = {0, 1, 2, 3, 4, 5};
    for (int i = 5; i > 0; --i) {
        int j = static_cast<int>(NextRand() % static_cast<uint32_t>(i + 1));
        std::swap(pool[i], pool[j]);
    }
    for (int i = 0; i < 3; ++i) {
        upgradeChoices_[i] = GetUpgradeCardSpec(static_cast<UpgradeType>(pool[i]));
    }

    // Reset independent player card cursors
    heroes_[0].cardCursor = 0;
    heroes_[0].cardConfirmed = false;
    heroes_[1].cardCursor = 2;
    heroes_[1].cardConfirmed = false;

    phase_ = MatchPhase::UpgradeSelection;

    SimEvent ev;
    ev.type = SimEventType::LevelUp;
    ev.pos = FORTRESS_POS;
    ev.value = teamLevel_;
    frameEvents_.push_back(ev);
}

void BentengSimulation::UpdateUpgradeSelection(const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        HeroState& h = heroes_[i];
        const HeroCommand& cmd = cmds[i];

        if (h.cardConfirmed) continue;

        if (cmd.leftPressed) {
            h.cardCursor = (h.cardCursor + 2) % 3;
        }
        if (cmd.rightPressed) {
            h.cardCursor = (h.cardCursor + 1) % 3;
        }
        if (cmd.confirmPressed) {
            h.cardConfirmed = true;
            ApplyUpgrade(h, upgradeChoices_[h.cardCursor].type);
        }
    }

    if (heroes_[0].cardConfirmed && heroes_[1].cardConfirmed) {
        phase_ = MatchPhase::Playing;
    }
}

void BentengSimulation::ApplyUpgrade(HeroState& hero, UpgradeType type) {
    switch (type) {
        case UpgradeType::AttackSpeed:
            hero.fireInterval = std::max(0.14f, hero.fireInterval * 0.80f); // +25% fire rate
            break;
        case UpgradeType::Damage:
            hero.damage *= 1.35f;
            break;
        case UpgradeType::MoveSpeed:
            hero.moveSpeed = std::min(390.0f, hero.moveSpeed * 1.15f);
            hero.dashCooldownMax = std::max(0.95f, hero.dashCooldownMax * 0.85f);
            break;
        case UpgradeType::MultiShot:
            hero.projectileCount = std::min(5, hero.projectileCount + 1);
            break;
        case UpgradeType::FortressReinforce:
            fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + 45.0f);
            hero.repairRate *= 1.35f;
            break;
        case UpgradeType::TeamVitality:
            hero.maxHp += 20.0f;
            if (!hero.downed) {
                hero.hp = std::min(hero.maxHp, hero.hp + 40.0f);
            }
            break;
    }
}

const HeroState& BentengSimulation::GetHero(PlayerId id) const {
    return heroes_[static_cast<int>(id)];
}

HeroState& BentengSimulation::GetHeroMutable(PlayerId id) {
    return heroes_[static_cast<int>(id)];
}

} // namespace benteng

} // namespace trp
