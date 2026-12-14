#include "games/zombie/ZombieLogic.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace zombie {

namespace {

constexpr PlantSpec PLANT_SPECS[PLANT_COUNT] = {
    {
        PlantType::Sunflower,
        "Bunga Matahari", "Matahari",
        "Menghasilkan +25 Matahari berkala!",
        50, 5.0f, 80.0f, 11.0f, {255, 212, 54, 255}
    },
    {
        PlantType::Peashooter,
        "Penembak Kacang", "Kacang",
        "Menembak kacang hijau ke zombie di jalur!",
        100, 4.5f, 85.0f, 1.45f, {98, 216, 78, 255}
    },
    {
        PlantType::SnowPea,
        "Kacang Es", "Kacang Es",
        "Kacang es melambatkan zombie 50%!",
        175, 6.0f, 85.0f, 1.50f, {86, 212, 255, 255}
    },
    {
        PlantType::WallNut,
        "Kacang Dinding", "Dinding",
        "Perisai keras 360 HP penghadang zombie!",
        50, 10.0f, 360.0f, 99.0f, {206, 152, 86, 255}
    },
    {
        PlantType::CherryBomb,
        "Bom Ceri", "Bom Ceri",
        "Ledakan instan 3x3 menyapu semua zombie!",
        150, 16.0f, 120.0f, 0.85f, {244, 66, 86, 255}
    },
    {
        PlantType::Repeater,
        "Penembak Ganda", "Ganda x2",
        "Menembakkan 2 kacang sekaligus tiap serang!",
        200, 6.5f, 90.0f, 1.50f, {58, 186, 98, 255}
    }
};

constexpr float FLAG1_TIME = 50.0f;
constexpr float FINAL_WAVE_TIME = 104.0f;
constexpr float ENDLESS_CYCLE_TIME = 46.0f;
constexpr float ENDLESS_BREATHER_TIME = 4.5f;

float VecDistSq(Vector2 a, Vector2 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

} // namespace

const PlantSpec& GetPlantSpec(PlantType type) {
    int idx = std::clamp(static_cast<int>(type), 0, PLANT_COUNT - 1);
    return PLANT_SPECS[idx];
}

Vector2 ZombieSimulation::GetCellCenter(int row, int col) {
    row = std::clamp(row, 0, ROWS - 1);
    col = std::clamp(col, 0, COLS - 1);
    return {
        LAWN_LEFT + (static_cast<float>(col) + 0.5f) * CELL_W,
        LAWN_TOP + (static_cast<float>(row) + 0.5f) * CELL_H
    };
}

bool ZombieSimulation::WorldToCell(Vector2 pos, int& outRow, int& outCol) {
    if (pos.x < LAWN_LEFT || pos.x >= LAWN_RIGHT || pos.y < LAWN_TOP || pos.y >= LAWN_BOTTOM) {
        outCol = std::clamp(static_cast<int>((pos.x - LAWN_LEFT) / CELL_W), 0, COLS - 1);
        outRow = std::clamp(static_cast<int>((pos.y - LAWN_TOP) / CELL_H), 0, ROWS - 1);
        return false;
    }
    outCol = std::clamp(static_cast<int>((pos.x - LAWN_LEFT) / CELL_W), 0, COLS - 1);
    outRow = std::clamp(static_cast<int>((pos.y - LAWN_TOP) / CELL_H), 0, ROWS - 1);
    return true;
}

ZombieSimulation::ZombieSimulation(uint32_t rngSeed, GameMode mode) {
    Reset(rngSeed, mode);
}

uint32_t ZombieSimulation::NextRand() {
    if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

void ZombieSimulation::Reset(uint32_t rngSeed, GameMode mode) {
    if (rngSeed == 0) {
        rngState_ = static_cast<uint32_t>(std::time(nullptr)) ^ 0x9F2B7C11u;
    } else {
        rngState_ = rngSeed;
    }

    mode_ = mode;
    phase_ = MatchPhase::Playing;
    sun_ = (mode_ == GameMode::Endless) ? 200 : STARTING_SUN;
    elapsedTime_ = 0.0f;
    skySunTimer_ = 4.2f;
    zombieSpawnTimer_ = (mode_ == GameMode::Endless) ? 4.2f : 5.0f;
    flagsTriggered_ = 0;
    finalWaveSpawned_ = false;
    autoSpawnEnabled_ = true;

    endlessFlag_ = 1;
    flagsSurvived_ = 0;
    endlessCycleTimer_ = 0.0f;
    endlessHugeSpawned_ = false;
    endlessBreatherTimer_ = 0.0f;

    totalZombiesKilled_ = 0;
    totalPlantsPlanted_ = 0;
    totalSunCollected_ = 0;
    nextId_ = 1;

    plants_.clear();
    zombies_.clear();
    projectiles_.clear();
    suns_.clear();
    slashArcs_.clear();
    frameEvents_.clear();

    for (int r = 0; r < ROWS; ++r) {
        mowers_[static_cast<size_t>(r)] = LawnMower{r, LAWN_LEFT - 34.0f, MowerState::Ready};
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[static_cast<size_t>(i)];
        h = HeroGardener{};
        h.id = static_cast<PlayerId>(i);
        h.selectedPlant = (i == 0) ? static_cast<int>(PlantType::Sunflower)
                                   : static_cast<int>(PlantType::Peashooter);
        h.pos = GetCellCenter((i == 0) ? 1 : 3, 1);
        h.facing = {1.0f, 0.0f};
        h.onLawn = WorldToCell(h.pos, h.hoverRow, h.hoverCol);
    }
}

void ZombieSimulation::ContinueToEndless() {
    mode_ = GameMode::Endless;
    phase_ = MatchPhase::Playing;
    finalWaveSpawned_ = false;
    flagsSurvived_ = 2;
    endlessFlag_ = 3;
    endlessCycleTimer_ = 0.0f;
    endlessHugeSpawned_ = false;
    endlessBreatherTimer_ = ENDLESS_BREATHER_TIME;
    zombieSpawnTimer_ = 3.0f;
    sun_ += 100;
    // Restore heroes to full HP as a bonus entering Endless!
    for (auto& h : heroes_) {
        h.hp = h.maxHp;
        h.dizzyTimer = 0.0f;
    }
}

void ZombieSimulation::AdvanceEndlessToHugeWave() {
    if (mode_ == GameMode::Endless) {
        endlessBreatherTimer_ = 0.0f;
        endlessCycleTimer_ = ENDLESS_CYCLE_TIME;
    }
}

float ZombieSimulation::GetWaveProgress() const {
    if (mode_ == GameMode::Endless) {
        if (endlessBreatherTimer_ > 0.0f) return 0.0f;
        return std::clamp(endlessCycleTimer_ / ENDLESS_CYCLE_TIME, 0.0f, 1.0f);
    }
    return std::clamp(elapsedTime_ / FINAL_WAVE_TIME, 0.0f, 1.0f);
}

PlantEntity* ZombieSimulation::FindPlantAt(int row, int col) {
    for (auto& pl : plants_) {
        if (pl.row == row && pl.col == col && !pl.exploded && pl.hp > 0.0f) {
            return &pl;
        }
    }
    return nullptr;
}

bool ZombieSimulation::HasZombieAheadInRow(int row, float fromX) const {
    for (const auto& z : zombies_) {
        if (z.row == row && z.hp > 0.0f && z.x >= fromX - 18.0f && z.x <= LAWN_RIGHT + 36.0f) {
            return true;
        }
    }
    return false;
}

bool ZombieSimulation::TryPlantAt(PlayerId actor, PlantType type, int row, int col) {
    if (phase_ != MatchPhase::Playing) return false;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return false;

    auto& hero = heroes_[static_cast<int>(actor)];
    const auto& spec = GetPlantSpec(type);
    int pIdx = static_cast<int>(type);

    if (sun_ < spec.sunCost || hero.seedCooldowns[static_cast<size_t>(pIdx)] > 0.0f) {
        return false;
    }

    PlantEntity* existing = FindPlantAt(row, col);
    if (existing != nullptr) {
        // Wall-Nut first-aid repair! Planting Wall-Nut over a damaged Wall-Nut heals it to full!
        if (type == PlantType::WallNut && existing->type == PlantType::WallNut && existing->hp < existing->maxHp * 0.85f) {
            sun_ -= spec.sunCost;
            existing->hp = existing->maxHp;
            hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
            hero.plantAnimTimer = 0.25f;
            ZombieEvent ev;
            ev.type = ZombieEventType::PlantPlaced;
            ev.pos = GetCellCenter(row, col);
            ev.actor = actor;
            ev.value = pIdx;
            frameEvents_.push_back(ev);
            return true;
        }
        return false;
    }

    sun_ -= spec.sunCost;
    hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
    hero.plantAnimTimer = 0.28f;
    hero.plantsPlanted++;
    totalPlantsPlanted_++;

    PlantEntity pl;
    pl.id = nextId_++;
    pl.type = type;
    pl.row = row;
    pl.col = col;
    pl.hp = spec.maxHp;
    pl.maxHp = spec.maxHp;
    pl.actionTimer = (type == PlantType::Sunflower) ? 5.5f
                   : (type == PlantType::CherryBomb ? spec.actionInterval : 0.45f);
    pl.animPhase = static_cast<float>(pl.id) * 0.9f;
    plants_.push_back(pl);

    ZombieEvent ev;
    ev.type = ZombieEventType::PlantPlaced;
    ev.pos = GetCellCenter(row, col);
    ev.actor = actor;
    ev.value = pIdx;
    frameEvents_.push_back(ev);
    return true;
}

bool ZombieSimulation::CollectSunAtPoint(Vector2 pt, float radius) {
    bool any = false;
    float rSq = radius * radius;
    for (auto it = suns_.begin(); it != suns_.end();) {
        if (VecDistSq(pt, it->pos) <= rSq) {
            sun_ += it->value;
            totalSunCollected_ += it->value;
            ZombieEvent ev;
            ev.type = ZombieEventType::SunCollected;
            ev.pos = it->pos;
            ev.value = it->value;
            frameEvents_.push_back(ev);
            it = suns_.erase(it);
            any = true;
        } else {
            ++it;
        }
    }
    return any;
}

int ZombieSimulation::SpawnZombieDirect(ZombieType type, int row, float x) {
    row = std::clamp(row, 0, ROWS - 1);
    ZombieEntity z;
    z.id = nextId_++;
    z.type = type;
    z.row = row;
    z.x = x;
    z.y = GetCellCenter(row, 0).y;
    z.animPhase = static_cast<float>(z.id) * 0.7f;

    switch (type) {
        case ZombieType::Basic:
            z.maxHp = 95.0f;
            z.baseSpeed = 24.0f;
            z.biteDps = 22.0f;
            z.radius = 20.0f;
            break;
        case ZombieType::Conehead:
            z.maxHp = 215.0f;
            z.baseSpeed = 24.0f;
            z.biteDps = 22.0f;
            z.radius = 21.0f;
            break;
        case ZombieType::Buckethead:
            z.maxHp = 370.0f;
            z.baseSpeed = 22.0f;
            z.biteDps = 26.0f;
            z.radius = 22.0f;
            break;
        case ZombieType::Football:
            z.maxHp = 195.0f;
            z.baseSpeed = 44.0f;
            z.biteDps = 30.0f;
            z.radius = 22.0f;
            break;
    }
    if (mode_ == GameMode::Endless && endlessFlag_ > 1) {
        float hpScale = 1.0f + std::min(1.8f, static_cast<float>(endlessFlag_ - 1) * 0.12f);
        z.maxHp *= hpScale;
    }
    z.hp = z.maxHp;
    zombies_.push_back(z);
    return z.id;
}

void ZombieSimulation::SpawnSunDirect(Vector2 pos, float targetY, int value, bool fromSky) {
    SunOrb s;
    s.id = nextId_++;
    s.pos = pos;
    s.targetY = std::clamp(targetY, LAWN_TOP + 26.0f, LAWN_BOTTOM - 26.0f);
    s.vel = fromSky ? Vector2{0.0f, 52.0f}
                    : Vector2{static_cast<float>(static_cast<int>(NextRand() % 44) - 22), -55.0f};
    s.value = value;
    s.fromSky = fromSky;
    s.life = 13.0f;
    suns_.push_back(s);
}

void ZombieSimulation::Update(float dt, const GardenerCommand& p1Cmd, const GardenerCommand& p2Cmd) {
    frameEvents_.clear();
    if (phase_ != MatchPhase::Playing) return;

    elapsedTime_ += dt;

    for (auto& arc : slashArcs_) {
        arc.life -= dt;
    }
    slashArcs_.erase(
        std::remove_if(slashArcs_.begin(), slashArcs_.end(),
                       [](const SlashArc& s) { return s.life <= 0.0f; }),
        slashArcs_.end());

    UpdateHero(heroes_[0], p1Cmd, dt);
    UpdateHero(heroes_[1], p2Cmd, dt);

    // Partner standing near dizzy hero accelerates recovery 3x!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& target = heroes_[static_cast<size_t>(i)];
        const auto& helper = heroes_[static_cast<size_t>(1 - i)];
        if (target.dizzyTimer > 0.0f && helper.dizzyTimer <= 0.0f &&
            VecDistSq(target.pos, helper.pos) <= HERO_REVIVE_RADIUS * HERO_REVIVE_RADIUS) {
            target.dizzyTimer = std::max(0.0f, target.dizzyTimer - dt * 2.2f);
        }
    }

    if (autoSpawnEnabled_) {
        if (mode_ == GameMode::Endless) {
            UpdateEndlessWaveDirector(dt);
        } else {
            UpdateWaveDirector(dt);
        }
    }

    UpdatePlants(dt);
    UpdateProjectiles(dt);
    UpdateZombies(dt);
    UpdateMowers(dt);
    UpdateSuns(dt);

    if (mode_ == GameMode::Classic && phase_ == MatchPhase::Playing && finalWaveSpawned_ && zombies_.empty()) {
        flagsSurvived_ = 2;
        phase_ = MatchPhase::Victory;
    }
}

void ZombieSimulation::UpdateHero(HeroGardener& h, const GardenerCommand& cmd, float dt) {
    for (auto& cd : h.seedCooldowns) {
        cd = std::max(0.0f, cd - dt);
    }
    h.attackCooldown = std::max(0.0f, h.attackCooldown - dt);
    h.swingTimer = std::max(0.0f, h.swingTimer - dt);
    h.plantAnimTimer = std::max(0.0f, h.plantAnimTimer - dt);
    h.invulnTimer = std::max(0.0f, h.invulnTimer - dt);
    h.hurtFlash = std::max(0.0f, h.hurtFlash - dt * 3.0f);

    // Seed selection works even while briefly dizzy
    if (cmd.directSelectSeed >= 0 && cmd.directSelectSeed < PLANT_COUNT) {
        h.selectedPlant = cmd.directSelectSeed;
    } else {
        if (cmd.prevSeedPressed) h.selectedPlant = (h.selectedPlant + PLANT_COUNT - 1) % PLANT_COUNT;
        if (cmd.nextSeedPressed) h.selectedPlant = (h.selectedPlant + 1) % PLANT_COUNT;
    }

    if (h.dizzyTimer > 0.0f) {
        h.dizzyTimer = std::max(0.0f, h.dizzyTimer - dt);
        h.isMoving = false;
        if (h.dizzyTimer <= 0.0f) {
            h.hp = h.maxHp * 0.75f;
            h.invulnTimer = 1.6f;
            ZombieEvent ev;
            ev.type = ZombieEventType::HeroRecovered;
            ev.pos = h.pos;
            ev.actor = h.id;
            frameEvents_.push_back(ev);
        }
        return;
    }

    // Gentle HP regen when safe
    if (h.hp < h.maxHp && h.invulnTimer <= 0.0f) {
        h.hp = std::min(h.maxHp, h.hp + dt * 3.5f);
    }

    float len = std::sqrt(cmd.move.x * cmd.move.x + cmd.move.y * cmd.move.y);
    if (len > 0.08f) {
        float mag = std::min(1.0f, len);
        Vector2 dir{cmd.move.x / len, cmd.move.y / len};
        h.facing = dir;
        h.pos.x += dir.x * HERO_SPEED * mag * dt;
        h.pos.y += dir.y * HERO_SPEED * mag * dt;
        h.isMoving = true;
        h.walkPhase += dt * (1.2f + 0.5f * mag);
    } else {
        h.isMoving = false;
        h.walkPhase += dt * 0.5f;
    }

    // Clamp freely across porch & full 5x9 lawn + slight east edge
    h.pos.x = std::clamp(h.pos.x, LAWN_LEFT - 14.0f, LAWN_RIGHT + 14.0f);
    h.pos.y = std::clamp(h.pos.y, LAWN_TOP + 16.0f, LAWN_BOTTOM - 16.0f);
    h.onLawn = WorldToCell(h.pos, h.hoverRow, h.hoverCol);

    // Action 1: Plant selected seed on current tile!
    if (cmd.plantPressed) {
        TryPlantAt(h.id, static_cast<PlantType>(h.selectedPlant), h.hoverRow, h.hoverCol);
    }

    // Action 2: Direct Active Combat against Zombies!
    if (cmd.attackPressed && h.attackCooldown <= 0.0f) {
        PerformHeroAttack(h);
    }
}

void ZombieSimulation::PerformHeroAttack(HeroGardener& h) {
    bool isTupi = (h.id == PlayerId::Tupi);
    h.attackCooldown = isTupi ? 0.36f : 0.38f;
    h.swingTimer = 0.22f;

    // Aim toward nearest zombie in range or hero's facing direction
    float aimAngle = std::atan2(h.facing.y, h.facing.x);
    float bestDistSq = 180.0f * 180.0f;
    for (const auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        float dSq = VecDistSq(h.pos, {z.x, z.y});
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            aimAngle = std::atan2(z.y - h.pos.y, z.x - h.pos.x);
        }
    }

    // Visible cartoon shovel / carrot slash arc
    SlashArc arc;
    arc.pos = h.pos;
    arc.angle = aimAngle;
    arc.radius = isTupi ? 92.0f : 78.0f;
    arc.color = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    arc.maxLife = 0.20f;
    arc.life = arc.maxLife;
    slashArcs_.push_back(arc);

    // Melee hit check against nearby zombies (Tupi's Shovel packs strong knockback!)
    float meleeRange = isTupi ? 98.0f : 84.0f;
    float meleeDmg = isTupi ? 26.0f : 18.0f;
    float kbImpulse = isTupi ? 170.0f : 95.0f;

    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        float dx = z.x - h.pos.x;
        float dy = z.y - h.pos.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= meleeRange + z.radius) {
            z.hp -= meleeDmg;
            z.hitFlash = 1.0f;
            z.knockbackVelX = std::max(z.knockbackVelX, kbImpulse);
            if (!isTupi) {
                z.chillTimer = std::max(z.chillTimer, 1.8f);
            }

            ZombieEvent hev;
            hev.type = ZombieEventType::ZombieHit;
            hev.pos = {z.x, z.y};
            hev.actor = h.id;
            hev.value = static_cast<int>(meleeDmg);
            frameEvents_.push_back(hev);

            if (z.hp <= 0.0f) {
                h.zombieKills++;
                totalZombiesKilled_++;
                ZombieEvent kev;
                kev.type = ZombieEventType::ZombieKilled;
                kev.pos = {z.x, z.y};
                kev.actor = h.id;
                frameEvents_.push_back(kev);
            }
        }
    }

    // Also launch a quick garden projectile down the lane (Acorn for Tupi, Carrot for Rara!)
    LawnProjectile proj;
    proj.kind = isTupi ? ProjKind::Acorn : ProjKind::Carrot;
    proj.row = h.hoverRow;
    proj.pos = {h.pos.x + 18.0f, h.pos.y - 6.0f};
    proj.vel = {isTupi ? 500.0f : 540.0f, 0.0f};
    proj.damage = isTupi ? 15.0f : 20.0f;
    proj.radius = 7.5f;
    proj.chillDuration = isTupi ? 0.0f : 1.8f;
    proj.life = isTupi ? 0.85f : 1.45f;
    projectiles_.push_back(proj);

    ZombieEvent aev;
    aev.type = ZombieEventType::HeroAttacked;
    aev.pos = h.pos;
    aev.actor = h.id;
    frameEvents_.push_back(aev);
}

void ZombieSimulation::DetonateCherryBomb(const PlantEntity& bomb) {
    Vector2 center = GetCellCenter(bomb.row, bomb.col);
    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        int zCol = std::clamp(static_cast<int>((z.x - LAWN_LEFT) / CELL_W), 0, COLS);
        if (std::abs(z.row - bomb.row) <= 1 && std::abs(zCol - bomb.col) <= 1) {
            z.hp -= 260.0f;
            z.hitFlash = 1.0f;
            if (z.hp <= 0.0f) {
                totalZombiesKilled_++;
                ZombieEvent kev;
                kev.type = ZombieEventType::ZombieKilled;
                kev.pos = {z.x, z.y};
                frameEvents_.push_back(kev);
            }
        }
    }

    ZombieEvent ev;
    ev.type = ZombieEventType::CherryExploded;
    ev.pos = center;
    frameEvents_.push_back(ev);
}

void ZombieSimulation::UpdatePlants(float dt) {
    for (auto& pl : plants_) {
        pl.animPhase += dt * 3.8f;
        pl.hurtFlash = std::max(0.0f, pl.hurtFlash - dt * 3.0f);
        if (pl.hp <= 0.0f || pl.exploded) continue;

        const auto& spec = GetPlantSpec(pl.type);
        Vector2 cellPos = GetCellCenter(pl.row, pl.col);

        if (pl.type == PlantType::CherryBomb) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f) {
                pl.exploded = true;
                DetonateCherryBomb(pl);
            }
            continue;
        }

        if (pl.type == PlantType::Sunflower) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f) {
                SpawnSunDirect({cellPos.x, cellPos.y - 16.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                pl.actionTimer = spec.actionInterval;
            }
            continue;
        }

        // Repeater 2nd pea burst
        if (pl.burstRemaining > 0) {
            pl.burstTimer -= dt;
            if (pl.burstTimer <= 0.0f) {
                LawnProjectile p;
                p.kind = ProjKind::Pea;
                p.row = pl.row;
                p.pos = {cellPos.x + 24.0f, cellPos.y - 8.0f};
                p.vel = {460.0f, 0.0f};
                p.damage = 22.0f;
                projectiles_.push_back(p);
                pl.burstRemaining--;
                ZombieEvent ev;
                ev.type = ZombieEventType::PeaFired;
                ev.pos = p.pos;
                frameEvents_.push_back(ev);
            }
        }

        if (pl.type == PlantType::Peashooter || pl.type == PlantType::SnowPea || pl.type == PlantType::Repeater) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f && HasZombieAheadInRow(pl.row, cellPos.x)) {
                LawnProjectile p;
                p.kind = (pl.type == PlantType::SnowPea) ? ProjKind::FrostPea : ProjKind::Pea;
                p.row = pl.row;
                p.pos = {cellPos.x + 24.0f, cellPos.y - 8.0f};
                p.vel = {460.0f, 0.0f};
                p.damage = 22.0f;
                p.chillDuration = (pl.type == PlantType::SnowPea) ? 4.5f : 0.0f;
                projectiles_.push_back(p);

                if (pl.type == PlantType::Repeater) {
                    pl.burstRemaining = 1;
                    pl.burstTimer = 0.16f;
                }
                pl.actionTimer = spec.actionInterval;

                ZombieEvent ev;
                ev.type = ZombieEventType::PeaFired;
                ev.pos = p.pos;
                frameEvents_.push_back(ev);
            }
        }
    }

    plants_.erase(
        std::remove_if(plants_.begin(), plants_.end(),
                       [](const PlantEntity& p) { return p.hp <= 0.0f || p.exploded; }),
        plants_.end());
}

void ZombieSimulation::UpdateProjectiles(float dt) {
    for (auto it = projectiles_.begin(); it != projectiles_.end();) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool hit = false;
        if (it->life <= 0.0f || it->pos.x > LAWN_RIGHT + 64.0f) {
            it = projectiles_.erase(it);
            continue;
        }

        for (auto& z : zombies_) {
            if (z.hp <= 0.0f) continue;
            if (z.row != it->row && std::fabs(z.y - it->pos.y) > CELL_H * 0.42f) continue;
            float dx = z.x - it->pos.x;
            float dy = z.y - it->pos.y;
            float hitR = z.radius + it->radius;
            if (dx * dx + dy * dy <= hitR * hitR) {
                z.hp -= it->damage;
                z.hitFlash = 1.0f;
                if (it->chillDuration > 0.0f) {
                    z.chillTimer = std::max(z.chillTimer, it->chillDuration);
                }

                ZombieEvent hev;
                hev.type = ZombieEventType::ZombieHit;
                hev.pos = it->pos;
                hev.value = static_cast<int>(it->damage);
                frameEvents_.push_back(hev);

                if (z.hp <= 0.0f) {
                    totalZombiesKilled_++;
                    ZombieEvent kev;
                    kev.type = ZombieEventType::ZombieKilled;
                    kev.pos = {z.x, z.y};
                    frameEvents_.push_back(kev);
                }
                hit = true;
                break;
            }
        }

        if (hit) {
            it = projectiles_.erase(it);
        } else {
            ++it;
        }
    }
}

void ZombieSimulation::UpdateZombies(float dt) {
    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        z.chillTimer = std::max(0.0f, z.chillTimer - dt);
        z.hitFlash = std::max(0.0f, z.hitFlash - dt * 3.5f);

        float chillMult = (z.chillTimer > 0.0f) ? 0.50f : 1.0f;
        z.animPhase += dt * (4.5f * chillMult);
        z.isBiting = false;

        // Smooth knockback pushback from Tupi's Shovel!
        if (z.knockbackVelX > 1.0f) {
            z.x = std::min(LAWN_RIGHT + 36.0f, z.x + z.knockbackVelX * dt);
            z.knockbackVelX *= std::max(0.0f, 1.0f - dt * 8.0f);
        }

        // Check if blocked by a plant in the same row
        PlantEntity* targetPlant = nullptr;
        for (auto& pl : plants_) {
            if (pl.hp <= 0.0f || pl.exploded || pl.row != z.row) continue;
            float px = GetCellCenter(pl.row, pl.col).x;
            if (z.x >= px - 12.0f && z.x <= px + 36.0f) {
                targetPlant = &pl;
                break;
            }
        }

        if (targetPlant != nullptr) {
            z.isBiting = true;
            targetPlant->hp -= z.biteDps * chillMult * dt;
            targetPlant->hurtFlash = 0.65f;
            if (targetPlant->hp <= 0.0f) {
                ZombieEvent ev;
                ev.type = ZombieEventType::PlantEaten;
                ev.pos = GetCellCenter(targetPlant->row, targetPlant->col);
                frameEvents_.push_back(ev);
            }
        } else {
            z.x -= z.baseSpeed * chillMult * dt;
        }

        // Bite nearby active heroes if they stand right on top of a zombie
        for (auto& h : heroes_) {
            if (h.dizzyTimer > 0.0f || h.invulnTimer > 0.0f) continue;
            float dSq = VecDistSq(h.pos, {z.x, z.y});
            float biteR = HERO_RADIUS + z.radius - 4.0f;
            if (dSq <= biteR * biteR) {
                h.hp = std::max(0.0f, h.hp - 18.0f);
                h.hurtFlash = 1.0f;
                h.invulnTimer = 0.85f;
                if (h.hp <= 0.0f) {
                    h.dizzyTimer = 3.5f;
                    ZombieEvent dev;
                    dev.type = ZombieEventType::HeroDizzy;
                    dev.pos = h.pos;
                    dev.actor = h.id;
                    frameEvents_.push_back(dev);
                }
            }
        }

        // House porch breach check -> triggers Lawn Mower or Defeat!
        if (z.x <= LAWN_LEFT - 12.0f) {
            auto& mower = mowers_[static_cast<size_t>(z.row)];
            if (mower.state == MowerState::Ready) {
                mower.state = MowerState::Running;
                ZombieEvent mev;
                mev.type = ZombieEventType::MowerTriggered;
                mev.pos = {mower.x, z.y};
                mev.value = z.row;
                frameEvents_.push_back(mev);
            } else if (mower.state == MowerState::Spent) {
                phase_ = MatchPhase::Defeat;
                return;
            }
        }
    }

    zombies_.erase(
        std::remove_if(zombies_.begin(), zombies_.end(),
                       [](const ZombieEntity& z) { return z.hp <= 0.0f; }),
        zombies_.end());
}

void ZombieSimulation::UpdateMowers(float dt) {
    for (auto& m : mowers_) {
        if (m.state != MowerState::Running) continue;
        m.x += 540.0f * dt;
        for (auto& z : zombies_) {
            if (z.row == m.row && z.hp > 0.0f && std::fabs(z.x - m.x) <= 44.0f) {
                z.hp = 0.0f;
                totalZombiesKilled_++;
                ZombieEvent kev;
                kev.type = ZombieEventType::ZombieKilled;
                kev.pos = {z.x, z.y};
                frameEvents_.push_back(kev);
            }
        }
        if (m.x > LAWN_RIGHT + 80.0f) {
            m.state = MowerState::Spent;
        }
    }

    zombies_.erase(
        std::remove_if(zombies_.begin(), zombies_.end(),
                       [](const ZombieEntity& z) { return z.hp <= 0.0f; }),
        zombies_.end());
}

void ZombieSimulation::UpdateSuns(float dt) {
    if (autoSpawnEnabled_) {
        skySunTimer_ -= dt;
        if (skySunTimer_ <= 0.0f) {
            float sx = LAWN_LEFT + 60.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(COLS * CELL_W - 120.0f));
            float ty = LAWN_TOP + 50.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(ROWS * CELL_H - 100.0f));
            SpawnSunDirect({sx, LAWN_TOP - 20.0f}, ty, SUN_ORB_VALUE, true);
            skySunTimer_ = 7.2f;
        }
    }

    for (auto it = suns_.begin(); it != suns_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = suns_.erase(it);
            continue;
        }

        if (it->fromSky) {
            if (it->pos.y < it->targetY) {
                it->pos.y = std::min(it->targetY, it->pos.y + it->vel.y * dt);
            }
        } else {
            // Sunflower arc pop!
            if (it->pos.y < it->targetY || it->vel.y < 0.0f) {
                it->vel.y += 180.0f * dt;
                it->pos.x = std::clamp(it->pos.x + it->vel.x * dt, LAWN_LEFT + 20.0f, LAWN_RIGHT - 20.0f);
                it->pos.y += it->vel.y * dt;
                if (it->pos.y >= it->targetY && it->vel.y > 0.0f) {
                    it->pos.y = it->targetY;
                    it->vel = {0.0f, 0.0f};
                }
            }
        }

        // Physical proximity magnet by Tupi or Rara!
        bool collected = false;
        for (const auto& h : heroes_) {
            if (h.dizzyTimer > 0.0f) continue;
            float dx = h.pos.x - it->pos.x;
            float dy = h.pos.y - it->pos.y;
            float dSq = dx * dx + dy * dy;
            if (dSq <= SUN_MAGNET_RADIUS * SUN_MAGNET_RADIUS) {
                float d = std::sqrt(dSq);
                if (d < 28.0f) {
                    sun_ += it->value;
                    totalSunCollected_ += it->value;
                    ZombieEvent ev;
                    ev.type = ZombieEventType::SunCollected;
                    ev.pos = it->pos;
                    ev.actor = h.id;
                    ev.value = it->value;
                    frameEvents_.push_back(ev);
                    collected = true;
                    break;
                } else {
                    it->pos.x += (dx / d) * 340.0f * dt;
                    it->pos.y += (dy / d) * 340.0f * dt;
                }
            }
        }

        if (collected) {
            it = suns_.erase(it);
        } else {
            ++it;
        }
    }
}

void ZombieSimulation::SpawnHugeWave(int flagNumber) {
    int count = (mode_ == GameMode::Endless)
        ? std::min(28, 7 + flagNumber * 3)
        : ((flagNumber == 1) ? 7 : 11);
    for (int i = 0; i < count; ++i) {
        int row = (i + static_cast<int>(NextRand() % ROWS)) % ROWS;
        if (i < ROWS) row = i; // Always pressure all 5 lanes evenly first!
        float stagger = static_cast<float>(i) * 24.0f + static_cast<float>(NextRand() % 28);
        uint32_t r = NextRand() % 100;
        ZombieType t = ZombieType::Basic;
        if (flagNumber <= 1) {
            if (r < 42) t = ZombieType::Basic;
            else if (r < 78) t = ZombieType::Conehead;
            else t = ZombieType::Football;
        } else if (flagNumber == 2) {
            if (r < 20) t = ZombieType::Basic;
            else if (r < 52) t = ZombieType::Conehead;
            else if (r < 80) t = ZombieType::Buckethead;
            else t = ZombieType::Football;
        } else {
            // Escalating Endless Flag 3+: heavy armor & sprinters!
            if (r < 12) t = ZombieType::Basic;
            else if (r < 38) t = ZombieType::Conehead;
            else if (r < 72) t = ZombieType::Buckethead;
            else t = ZombieType::Football;
        }
        SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f + stagger);
    }

    ZombieEvent ev;
    ev.type = ZombieEventType::HugeWaveStarted;
    ev.pos = {LAWN_LEFT + COLS * CELL_W * 0.5f, LAWN_TOP + ROWS * CELL_H * 0.5f};
    ev.value = flagNumber;
    frameEvents_.push_back(ev);
}

void ZombieSimulation::UpdateWaveDirector(float dt) {
    if (flagsTriggered_ == 0 && elapsedTime_ >= FLAG1_TIME) {
        flagsTriggered_ = 1;
        SpawnHugeWave(1);
    }
    if (!finalWaveSpawned_ && elapsedTime_ >= FINAL_WAVE_TIME) {
        flagsTriggered_ = 2;
        finalWaveSpawned_ = true;
        SpawnHugeWave(2);
        return;
    }
    if (finalWaveSpawned_) return;

    zombieSpawnTimer_ -= dt;
    if (zombieSpawnTimer_ > 0.0f) return;

    int row = static_cast<int>(NextRand() % ROWS);
    uint32_t roll = NextRand() % 100;
    ZombieType t = ZombieType::Basic;
    if (elapsedTime_ < 24.0f) {
        t = ZombieType::Basic;
        zombieSpawnTimer_ = 6.2f;
    } else if (elapsedTime_ < FLAG1_TIME) {
        t = (roll < 62) ? ZombieType::Basic : ZombieType::Conehead;
        zombieSpawnTimer_ = 4.6f;
    } else if (elapsedTime_ < 78.0f) {
        if (roll < 36) t = ZombieType::Basic;
        else if (roll < 72) t = ZombieType::Conehead;
        else if (roll < 88) t = ZombieType::Football;
        else t = ZombieType::Buckethead;
        zombieSpawnTimer_ = 3.8f;
    } else {
        if (roll < 24) t = ZombieType::Basic;
        else if (roll < 56) t = ZombieType::Conehead;
        else if (roll < 80) t = ZombieType::Buckethead;
        else t = ZombieType::Football;
        zombieSpawnTimer_ = 3.1f;
    }

    SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f);
}

void ZombieSimulation::UpdateEndlessWaveDirector(float dt) {
    // 1. Brief peaceful breather between Endless Flag waves to plant & harvest Sun!
    if (endlessBreatherTimer_ > 0.0f) {
        endlessBreatherTimer_ = std::max(0.0f, endlessBreatherTimer_ - dt);
        return;
    }

    // 2. If Huge Wave for this Flag has spawned, wait until all zombies are cleared!
    if (endlessHugeSpawned_) {
        if (zombies_.empty()) {
            flagsSurvived_ = endlessFlag_;
            flagsTriggered_ = endlessFlag_;
            sun_ += 100;
            totalSunCollected_ += 100;

            ZombieEvent cev;
            cev.type = ZombieEventType::EndlessFlagCleared;
            cev.pos = {LAWN_LEFT + COLS * CELL_W * 0.5f, LAWN_TOP + ROWS * CELL_H * 0.5f};
            cev.value = endlessFlag_;
            frameEvents_.push_back(cev);

            // Every 2nd Endless Flag cleared: repair all Spent Lawn Mowers!
            if (endlessFlag_ % 2 == 0) {
                bool restoredAny = false;
                for (int r = 0; r < ROWS; ++r) {
                    auto& mw = mowers_[static_cast<size_t>(r)];
                    if (mw.state == MowerState::Spent) {
                        mw.state = MowerState::Ready;
                        mw.x = LAWN_LEFT - 34.0f;
                        restoredAny = true;
                    }
                }
                if (restoredAny) {
                    ZombieEvent rev;
                    rev.type = ZombieEventType::MowerRestored;
                    rev.pos = {LAWN_LEFT - 34.0f, LAWN_TOP + ROWS * CELL_H * 0.5f};
                    rev.value = endlessFlag_;
                    frameEvents_.push_back(rev);
                }
            }

            endlessFlag_++;
            endlessCycleTimer_ = 0.0f;
            endlessHugeSpawned_ = false;
            endlessBreatherTimer_ = ENDLESS_BREATHER_TIME;
            zombieSpawnTimer_ = 2.6f;
        }
        return;
    }

    // 3. Advance cycle clock toward this Flag's Huge Wave!
    endlessCycleTimer_ += dt;
    if (endlessCycleTimer_ >= ENDLESS_CYCLE_TIME) {
        endlessHugeSpawned_ = true;
        flagsTriggered_ = endlessFlag_;
        SpawnHugeWave(endlessFlag_);
        return;
    }

    // 4. Steady escalating stream of zombies during the Flag build-up
    zombieSpawnTimer_ -= dt;
    if (zombieSpawnTimer_ > 0.0f) return;

    int row = static_cast<int>(NextRand() % ROWS);
    uint32_t roll = NextRand() % 100;
    ZombieType t = ZombieType::Basic;
    if (endlessFlag_ == 1) {
        if (roll < 55) t = ZombieType::Basic;
        else if (roll < 86) t = ZombieType::Conehead;
        else t = ZombieType::Football;
    } else if (endlessFlag_ == 2) {
        if (roll < 30) t = ZombieType::Basic;
        else if (roll < 64) t = ZombieType::Conehead;
        else if (roll < 84) t = ZombieType::Buckethead;
        else t = ZombieType::Football;
    } else {
        if (roll < 16) t = ZombieType::Basic;
        else if (roll < 44) t = ZombieType::Conehead;
        else if (roll < 74) t = ZombieType::Buckethead;
        else t = ZombieType::Football;
    }

    SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f);
    // Double-spawn occasional partner zombie on Flag 4+ for real PvZ Endless intensity!
    if (endlessFlag_ >= 4 && (NextRand() % 100) < static_cast<uint32_t>(std::min(65, (endlessFlag_ - 3) * 15))) {
        int row2 = (row + 1 + static_cast<int>(NextRand() % (ROWS - 1))) % ROWS;
        ZombieType t2 = (roll < 50) ? ZombieType::Conehead : ZombieType::Buckethead;
        SpawnZombieDirect(t2, row2, LAWN_RIGHT + 54.0f);
    }

    zombieSpawnTimer_ = std::max(0.95f, 3.8f - static_cast<float>(endlessFlag_ - 1) * 0.28f);
}

} // namespace zombie

} // namespace trp
