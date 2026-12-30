#include "games/adusapi/AduSapiLogic.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace adusapi {

namespace {
    constexpr CowSpec COW_SPECS[5] = {
        {CowType::Small,  "Sapi Kecil",  175.0f, 23.0f, 1, 10},
        {CowType::Medium, "Sapi Sedang", 122.0f, 31.0f, 2, 20},
        {CowType::Large,  "Sapi Besar",   80.0f, 41.0f, 4, 35},
        {CowType::Rocket, "Sapi Roket",  315.0f, 27.0f, 2, 18},
        {CowType::Golden, "Sapi Emas",   112.0f, 40.0f, 5, 30}
    };

    constexpr float CONTACT_EPS = 2.5f;
    constexpr float BASE_PUSH_SPEED = 46.0f;
    constexpr float PUSH_SPEED_PER_WEIGHT = 22.0f;
    constexpr float MAX_PUSH_SPEED = 165.0f;

    uint32_t XorShift32(uint32_t& state) {
        if (state == 0) state = 0x9E3779B9u;
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
}

const CowSpec& GetCowSpec(CowType type) {
    int idx = std::clamp(static_cast<int>(type), 0, 4);
    return COW_SPECS[idx];
}

float AduSapiSimulation::GetLaneCenterY(int lane) {
    return LANE_TOP_Y + (static_cast<float>(lane) + 0.5f) * LANE_HEIGHT;
}

AduSapiSimulation::AduSapiSimulation(uint32_t rngSeed) {
    Reset(rngSeed);
}

void AduSapiSimulation::Reset(uint32_t rngSeed) {
    if (rngSeed == 0) {
        rngState_ = static_cast<uint32_t>(std::time(nullptr)) ^ 0xA5A51234u;
    } else {
        rngState_ = rngSeed;
    }

    cows_.clear();
    activeClashes_.clear();
    frameEvents_.clear();
    mudPatch_ = MudPatch{};
    mudSpawnTimer_ = 14.0f;
    nextCowId_ = 1;
    matchTime_ = 0.0f;
    suddenDeath_ = false;
    gameOver_ = false;
    winner_ = PlayerId::Tupi;

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = PlayerMatchState{};
        players_[i].hp = MAX_HP;
        players_[i].selectedLane = 2;
        players_[i].currentCow = RollRandomCow();
        players_[i].nextCow = RollRandomCow();
    }
}

CowType AduSapiSimulation::RollRandomCow() {
    // Weighted random: 34% Small, 31% Medium, 16% Large, 11% Rocket, 8% Golden
    uint32_t r = XorShift32(rngState_) % 100;
    if (r < 34) return CowType::Small;
    if (r < 65) return CowType::Medium;
    if (r < 81) return CowType::Large;
    if (r < 92) return CowType::Rocket;
    return CowType::Golden;
}

void AduSapiSimulation::MoveLaneSelection(PlayerId player, int delta) {
    if (gameOver_) return;
    auto& p = players_[static_cast<int>(player)];
    p.selectedLane = std::clamp(p.selectedLane + delta, 0, LANE_COUNT - 1);
}

bool AduSapiSimulation::TrySpawnCow(PlayerId player) {
    if (gameOver_) return false;
    auto& p = players_[static_cast<int>(player)];
    if (p.spawnCooldown > 0.0f) return false;

    const CowSpec& spec = GetCowSpec(p.currentCow);
    int lane = p.selectedLane;
    bool isTupi = (player == PlayerId::Tupi);
    float spawnX = isTupi ? (LANE_LEFT_X + spec.halfWidth + 4.0f)
                          : (LANE_RIGHT_X - spec.halfWidth - 4.0f);

    // Prevent stacking on top of own cow still sitting on the spawn pad
    for (const auto& c : cows_) {
        if (c.lane != lane) continue;
        float minDist = c.halfWidth + spec.halfWidth - 2.0f;
        if (c.owner == player && std::fabs(c.x - spawnX) < minDist) {
            return false;
        }
        // If an enemy cow is already right at the gate, spawn snugly against it
        if (c.owner != player) {
            if (isTupi && (c.x - c.halfWidth) < (spawnX + spec.halfWidth)) {
                spawnX = std::max(LANE_LEFT_X + 6.0f, (c.x - c.halfWidth) - spec.halfWidth);
            } else if (!isTupi && (c.x + c.halfWidth) > (spawnX - spec.halfWidth)) {
                spawnX = std::min(LANE_RIGHT_X - 6.0f, (c.x + c.halfWidth) + spec.halfWidth);
            }
        }
    }

    SpawnCowDirect(player, p.currentCow, lane, spawnX);
    p.cowsSent++;
    p.spawnCooldown = GetCurrentSpawnCooldownMax();
    p.stampedeCharge = std::min(100.0f, p.stampedeCharge + 14.0f);

    // Advance queue
    p.currentCow = p.nextCow;
    p.nextCow = RollRandomCow();
    return true;
}

int AduSapiSimulation::SpawnCowDirect(PlayerId owner, CowType type, int lane, float x) {
    const CowSpec& spec = GetCowSpec(type);
    CowEntity cow;
    cow.id = nextCowId_++;
    cow.owner = owner;
    cow.type = type;
    cow.lane = std::clamp(lane, 0, LANE_COUNT - 1);
    cow.x = x;
    cow.halfWidth = spec.halfWidth;
    cow.baseSpeed = spec.baseSpeed;
    cow.weight = spec.weight;
    cow.damage = spec.damage;
    cow.animPhase = static_cast<float>(cow.id) * 0.7f;
    cows_.push_back(cow);

    SimEvent ev;
    ev.type = SimEventType::CowSpawned;
    ev.actor = owner;
    ev.lane = cow.lane;
    ev.x = cow.x;
    ev.cowType = type;
    frameEvents_.push_back(ev);

    return cow.id;
}

void AduSapiSimulation::SpawnMudDirect(int lane, float x, float duration) {
    mudPatch_.active = true;
    mudPatch_.lane = std::clamp(lane, 0, LANE_COUNT - 1);
    mudPatch_.x = std::clamp(x, LANE_LEFT_X + 160.0f, LANE_RIGHT_X - 160.0f);
    mudPatch_.halfWidth = 68.0f;
    mudPatch_.timer = duration;

    SimEvent ev;
    ev.type = SimEventType::MudSpawned;
    ev.lane = mudPatch_.lane;
    ev.x = mudPatch_.x;
    frameEvents_.push_back(ev);
}

bool AduSapiSimulation::IsCowSlowedByMud(const CowEntity& cow) const {
    if (!mudPatch_.active || cow.lane != mudPatch_.lane) return false;
    if (cow.type == CowType::Large || cow.type == CowType::Rocket || cow.type == CowType::Golden) {
        return false; // Heavy, Rocket & Golden cows power straight through rodeo mud!
    }
    return std::fabs(cow.x - mudPatch_.x) <= (mudPatch_.halfWidth + cow.halfWidth * 0.45f);
}

bool AduSapiSimulation::TryActivateBoost(PlayerId player) {
    if (gameOver_) return false;
    auto& p = players_[static_cast<int>(player)];

    // SUPER STAMPEDE ULTI: when Stampede meter is 100%, unleash 3 cows across 3 lanes + Boost!
    if (p.stampedeCharge >= 100.0f) {
        p.stampedeCharge = 0.0f;
        p.boostTimer = BOOST_DURATION;
        p.boostCooldown = BOOST_COOLDOWN;
        p.stampedesUsed++;

        bool isTupi = (player == PlayerId::Tupi);
        int centerLane = std::clamp(p.selectedLane, 1, LANE_COUNT - 2);
        const CowType waveTypes[3] = {CowType::Medium, CowType::Large, CowType::Medium};
        for (int k = 0; k < 3; ++k) {
            int ln = centerLane - 1 + k;
            const CowSpec& sp = GetCowSpec(waveTypes[k]);
            float sx = isTupi ? (LANE_LEFT_X + sp.halfWidth + 6.0f)
                              : (LANE_RIGHT_X - sp.halfWidth - 6.0f);
            SpawnCowDirect(player, waveTypes[k], ln, sx);
            p.cowsSent++;
        }

        SimEvent ev;
        ev.type = SimEventType::StampedeTriggered;
        ev.actor = player;
        ev.lane = centerLane;
        ev.x = isTupi ? (LANE_LEFT_X + 20.0f) : (LANE_RIGHT_X - 20.0f);
        frameEvents_.push_back(ev);
        return true;
    }

    if (p.boostCooldown > 0.0f) return false;

    p.boostTimer = BOOST_DURATION;
    p.boostCooldown = BOOST_COOLDOWN;

    SimEvent ev;
    ev.type = SimEventType::BoostActivated;
    ev.actor = player;
    ev.lane = p.selectedLane;
    ev.x = (player == PlayerId::Tupi) ? (LANE_LEFT_X - 40.0f) : (LANE_RIGHT_X + 40.0f);
    frameEvents_.push_back(ev);
    return true;
}

void AduSapiSimulation::Update(float dt) {
    frameEvents_.clear();

    for (auto& p : players_) {
        p.hurtFlash = std::max(0.0f, p.hurtFlash - dt * 2.8f);
    }

    if (gameOver_) {
        return;
    }

    matchTime_ += dt;
    if (!suddenDeath_ && matchTime_ >= SUDDEN_DEATH_TIME) {
        suddenDeath_ = true;
        SimEvent sd;
        sd.type = SimEventType::SuddenDeathStarted;
        sd.x = (LANE_LEFT_X + LANE_RIGHT_X) * 0.5f;
        sd.lane = 2;
        frameEvents_.push_back(sd);
    }

    // Dynamic Rodeo Mud Hazard lifecycle (keeps 5-lane strategy fresh!)
    if (mudPatch_.active) {
        mudPatch_.timer -= dt;
        if (mudPatch_.timer <= 0.0f) {
            mudPatch_.active = false;
            mudSpawnTimer_ = 16.0f;
        }
    } else {
        mudSpawnTimer_ -= dt;
        if (mudSpawnTimer_ <= 0.0f) {
            int lane = static_cast<int>(XorShift32(rngState_) % static_cast<uint32_t>(LANE_COUNT));
            float t = static_cast<float>(XorShift32(rngState_) % 100u) / 100.0f;
            float mx = (LANE_LEFT_X + 230.0f) + t * ((LANE_RIGHT_X - LANE_LEFT_X) - 460.0f);
            SpawnMudDirect(lane, mx, 14.0f);
        }
    }

    float boostCdRate = suddenDeath_ ? 1.5f : 1.0f;
    for (auto& p : players_) {
        p.spawnCooldown = std::max(0.0f, p.spawnCooldown - dt);
        p.boostTimer = std::max(0.0f, p.boostTimer - dt);
        p.boostCooldown = std::max(0.0f, p.boostCooldown - dt * boostCdRate);
    }

    // Use 2 sub-steps per frame for rock-solid contact detection and zero tunneling
    constexpr int subSteps = 2;
    float subDt = dt / static_cast<float>(subSteps);
    for (int s = 0; s < subSteps; ++s) {
        activeClashes_.clear();
        StepPhysics(subDt);
        CheckLaneBoundaries();
        if (gameOver_) {
            break;
        }
    }

    // Active clashes charge both players' Stampede Ulti meter!
    if (!activeClashes_.empty()) {
        float gain = 12.0f * dt * static_cast<float>(std::min<size_t>(activeClashes_.size(), 2));
        players_[0].stampedeCharge = std::min(100.0f, players_[0].stampedeCharge + gain);
        players_[1].stampedeCharge = std::min(100.0f, players_[1].stampedeCharge + gain);
    }
}

void AduSapiSimulation::StepPhysics(float subDt) {
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        SimulateLane(lane, subDt);
    }
}

void AduSapiSimulation::SimulateLane(int lane, float subDt) {
    // Collect indices of cows in this lane and sort left-to-right by X
    std::vector<size_t> idx;
    idx.reserve(16);
    for (size_t i = 0; i < cows_.size(); ++i) {
        if (cows_[i].lane == lane) {
            idx.push_back(i);
        }
    }
    if (idx.empty()) return;

    std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) {
        return cows_[a].x < cows_[b].x;
    });

    const bool tupiBoosted = players_[0].boostTimer > 0.0f;
    const bool raraBoosted = players_[1].boostTimer > 0.0f;

    // Reset per-step flags
    for (size_t ci : idx) {
        cows_[ci].isClashing = false;
        cows_[ci].isBeingPushed = false;
    }

    // Partition sorted cows into contiguous contact clusters
    size_t start = 0;
    while (start < idx.size()) {
        size_t end = start;
        while (end + 1 < idx.size()) {
            const CowEntity& left = cows_[idx[end]];
            const CowEntity& right = cows_[idx[end + 1]];
            float gap = (right.x - right.halfWidth) - (left.x + left.halfWidth);
            if (gap <= CONTACT_EPS) {
                ++end;
            } else {
                break;
            }
        }

        // Analyze cluster [start .. end]
        int tupiCount = 0;
        int raraCount = 0;
        int tupiWeight = 0;
        int raraWeight = 0;

        for (size_t k = start; k <= end; ++k) {
            const CowEntity& c = cows_[idx[k]];
            if (c.owner == PlayerId::Tupi) {
                tupiCount++;
                tupiWeight += c.weight;
            } else {
                raraCount++;
                raraWeight += c.weight;
            }
        }

        float clusterVel = 0.0f;

        if (tupiCount > 0 && raraCount == 0) {
            // Friendly Tupi convoy moving right: frontmost cow runs freely; trailing cows cannot overtake
            float mult = tupiBoosted ? BOOST_SPEED_MULT : 1.0f;
            float limitSpeed = 10000.0f;
            for (size_t k = end + 1; k-- > start; ) {
                CowEntity& c = cows_[idx[k]];
                float mudMult = IsCowSlowedByMud(c) ? 0.56f : 1.0f;
                float speed = std::min(c.baseSpeed * mult * mudMult, limitSpeed);
                limitSpeed = speed;
                c.velX = +speed;
                c.x += c.velX * subDt;
                c.animPhase += subDt * (speed / 22.0f + 2.5f);
            }
            start = end + 1;
            continue;
        } else if (raraCount > 0 && tupiCount == 0) {
            // Friendly Rara convoy moving left: frontmost cow runs freely; trailing cows cannot overtake
            float mult = raraBoosted ? BOOST_SPEED_MULT : 1.0f;
            float limitSpeed = 10000.0f;
            for (size_t k = start; k <= end; ++k) {
                CowEntity& c = cows_[idx[k]];
                float mudMult = IsCowSlowedByMud(c) ? 0.56f : 1.0f;
                float speed = std::min(c.baseSpeed * mult * mudMult, limitSpeed);
                limitSpeed = speed;
                c.velX = -speed;
                c.x += c.velX * subDt;
                c.animPhase += subDt * (speed / 22.0f + 2.5f);
            }
            start = end + 1;
            continue;
        } else {
            // Contested cluster: Tupi cows vs Rara cows pushing against each other!
            int tupiEff = tupiWeight + (tupiBoosted ? BOOST_WEIGHT_BONUS : 0);
            int raraEff = raraWeight + (raraBoosted ? BOOST_WEIGHT_BONUS : 0);
            int diff = tupiEff - raraEff;

            if (diff > 0) {
                float pushSpeed = std::min(MAX_PUSH_SPEED, BASE_PUSH_SPEED + PUSH_SPEED_PER_WEIGHT * static_cast<float>(diff));
                clusterVel = +pushSpeed;
            } else if (diff < 0) {
                float pushSpeed = std::min(MAX_PUSH_SPEED, BASE_PUSH_SPEED + PUSH_SPEED_PER_WEIGHT * static_cast<float>(-diff));
                clusterVel = -pushSpeed;
            } else {
                clusterVel = 0.0f;
            }

            // Locate primary contact seam between opposing cows for UI badge & particles
            float seamX = 0.0f;
            int seamCount = 0;
            for (size_t k = start; k < end; ++k) {
                const CowEntity& a = cows_[idx[k]];
                const CowEntity& b = cows_[idx[k + 1]];
                if (a.owner != b.owner) {
                    seamX += (a.x + a.halfWidth + b.x - b.halfWidth) * 0.5f;
                    seamCount++;
                }
            }
            if (seamCount > 0) {
                seamX /= static_cast<float>(seamCount);
            } else {
                seamX = (cows_[idx[start]].x + cows_[idx[end]].x) * 0.5f;
            }

            ClashInfo ci;
            ci.lane = lane;
            ci.seamX = seamX;
            ci.tupiBaseWeight = tupiWeight;
            ci.raraBaseWeight = raraWeight;
            ci.tupiEffectiveWeight = tupiEff;
            ci.raraEffectiveWeight = raraEff;
            ci.tupiBoosted = tupiBoosted;
            ci.raraBoosted = raraBoosted;
            ci.pushDir = (diff > 0) ? 1 : (diff < 0 ? -1 : 0);
            activeClashes_.push_back(ci);

            for (size_t k = start; k <= end; ++k) {
                CowEntity& c = cows_[idx[k]];
                c.isClashing = true;
                if ((c.owner == PlayerId::Tupi && diff < 0) ||
                    (c.owner == PlayerId::Rara && diff > 0)) {
                    c.isBeingPushed = true;
                }
            }
        }

        // Apply cluster velocity
        for (size_t k = start; k <= end; ++k) {
            CowEntity& c = cows_[idx[k]];
            c.velX = clusterVel;
            c.x += clusterVel * subDt;
            float animRate = c.isClashing ? 11.0f : (std::fabs(clusterVel) / 22.0f + 2.5f);
            c.animPhase += subDt * animRate;
        }

        start = end + 1;
    }

    // Post-move overlap resolution pass (prevents any interpenetration between clusters)
    for (int pass = 0; pass < 3; ++pass) {
        bool anyAdjusted = false;
        for (size_t i = 0; i + 1 < idx.size(); ++i) {
            CowEntity& left = cows_[idx[i]];
            CowEntity& right = cows_[idx[i + 1]];
            float minDist = left.halfWidth + right.halfWidth;
            float dist = right.x - left.x;
            if (dist < minDist) {
                float overlap = minDist - dist;
                if (left.owner == right.owner) {
                    // Keep leading cow steady and hold trailing cow behind it
                    if (left.owner == PlayerId::Tupi) {
                        left.x -= overlap;
                    } else {
                        right.x += overlap;
                    }
                } else {
                    // Opposing cows meet cleanly at contact seam
                    left.x -= overlap * 0.5f;
                    right.x += overlap * 0.5f;
                }
                anyAdjusted = true;
            }
        }
        if (!anyAdjusted) break;
    }
}

void AduSapiSimulation::CheckLaneBoundaries() {
    for (auto it = cows_.begin(); it != cows_.end(); ) {
        const CowEntity& c = *it;

        if (c.owner == PlayerId::Tupi) {
            // Reached Rara's right goal line -> deals damage to Rara!
            if (c.x + c.halfWidth >= LANE_RIGHT_X) {
                auto& tupi = players_[0];
                auto& rara = players_[1];
                rara.hp = std::max(0, rara.hp - c.damage);
                rara.hurtFlash = 1.0f;
                rara.stampedeCharge = std::min(100.0f, rara.stampedeCharge + 18.0f);
                tupi.damageDealt += c.damage;

                SimEvent ev;
                ev.type = SimEventType::GoalBreached;
                ev.actor = PlayerId::Tupi;
                ev.victim = PlayerId::Rara;
                ev.lane = c.lane;
                ev.x = LANE_RIGHT_X;
                ev.value = c.damage;
                ev.cowType = c.type;
                frameEvents_.push_back(ev);

                it = cows_.erase(it);
                if (rara.hp <= 0) {
                    gameOver_ = true;
                    winner_ = PlayerId::Tupi;
                    return;
                }
                continue;
            }
            // Pushed all the way out past own left edge -> ejected without harming own HP
            if (c.x + c.halfWidth <= LANE_LEFT_X + 2.0f) {
                SimEvent ev;
                ev.type = SimEventType::CowEjected;
                ev.actor = PlayerId::Tupi;
                ev.lane = c.lane;
                ev.x = LANE_LEFT_X;
                ev.cowType = c.type;
                frameEvents_.push_back(ev);

                it = cows_.erase(it);
                continue;
            }
        } else {
            // Rara's cow reached Tupi's left goal line -> deals damage to Tupi!
            if (c.x - c.halfWidth <= LANE_LEFT_X) {
                auto& tupi = players_[0];
                auto& rara = players_[1];
                tupi.hp = std::max(0, tupi.hp - c.damage);
                tupi.hurtFlash = 1.0f;
                tupi.stampedeCharge = std::min(100.0f, tupi.stampedeCharge + 18.0f);
                rara.damageDealt += c.damage;

                SimEvent ev;
                ev.type = SimEventType::GoalBreached;
                ev.actor = PlayerId::Rara;
                ev.victim = PlayerId::Tupi;
                ev.lane = c.lane;
                ev.x = LANE_LEFT_X;
                ev.value = c.damage;
                ev.cowType = c.type;
                frameEvents_.push_back(ev);

                it = cows_.erase(it);
                if (tupi.hp <= 0) {
                    gameOver_ = true;
                    winner_ = PlayerId::Rara;
                    return;
                }
                continue;
            }
            // Pushed all the way out past own right edge -> ejected cleanly
            if (c.x - c.halfWidth >= LANE_RIGHT_X - 2.0f) {
                SimEvent ev;
                ev.type = SimEventType::CowEjected;
                ev.actor = PlayerId::Rara;
                ev.lane = c.lane;
                ev.x = LANE_RIGHT_X;
                ev.cowType = c.type;
                frameEvents_.push_back(ev);

                it = cows_.erase(it);
                continue;
            }
        }

        ++it;
    }
}

const PlayerMatchState& AduSapiSimulation::GetPlayer(PlayerId player) const {
    return players_[static_cast<int>(player)];
}

PlayerMatchState& AduSapiSimulation::GetPlayerMutable(PlayerId player) {
    return players_[static_cast<int>(player)];
}

} // namespace adusapi

} // namespace trp
