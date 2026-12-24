#include "games/adventure/AdventureLogic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp::adventure {

namespace {

constexpr float kPi = 3.14159265358979323846f;

float ClampF(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

float DistXZ(Vec3 a, Vec3 b) {
    float dx = a.x - b.x;
    float dz = a.z - b.z;
    return std::sqrt(dx * dx + dz * dz);
}

float Dist3(Vec3 a, Vec3 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

AdventureWorld::AdventureWorld() {
    LoadStage(StageId::JungleTemple);
}

const char* AdventureWorld::GetStageName(StageId stage) {
    switch (stage) {
        case StageId::JungleTemple:  return "Stage 1: Hutan Pintu Kuil";
        case StageId::BoulderTrap:   return "Stage 2: Lorong Batu Gelinding";
        case StageId::ChasmRuins:    return "Stage 3: Jurang & Prasasti";
        case StageId::TreasureVault: return "Stage 4: Ruang Harta & Mesin";
        case StageId::BossAltar:     return "Stage 5: Altar Boss Golem";
    }
    return "Ekspedisi LEGO";
}

const char* AdventureWorld::GetStageSubtitle(StageId stage) {
    switch (stage) {
        case StageId::JungleTemple:  return "Rakit jembatan sungai, cambuk patung & perbaiki tuas!";
        case StageId::BoulderTrap:   return "Ambil berhala, hindari batu raksasa & bangun penahan!";
        case StageId::ChasmRuins:    return "Ayun cambuk Tupi, baca prasasti Rara & rakit lift!";
        case StageId::TreasureVault: return "Kalahkan penjaga kuil & rakit Kunci Emas raksasa!";
        case StageId::BossAltar:     return "BOSS FIGHT! Rakit 3 senjata LEGO sambil lawan Golem!";
    }
    return "";
}

float AdventureWorld::NextRand01() {
    rngState_ ^= (rngState_ << 13);
    rngState_ ^= (rngState_ >> 17);
    rngState_ ^= (rngState_ << 5);
    return static_cast<float>(rngState_ & 0xFFFFu) / 65535.0f;
}

BuildProject* AdventureWorld::FindBuildById(int id) {
    for (auto& b : builds_) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

const BuildProject* AdventureWorld::FindBuildById(int id) const {
    for (const auto& b : builds_) {
        if (b.id == id) return &b;
    }
    return nullptr;
}

void AdventureWorld::LoadStage(StageId stage) {
    stage_ = stage;
    props_.clear();
    builds_.clear();
    mechanisms_.clear();
    platforms_.clear();
    studs_.clear();
    debris_.clear();
    projectiles_.clear();
    enemies_.clear();
    boulder_ = RollingBoulder{};
    boss_ = IdolGolemBoss{};
    artifact_ = SecretArtifact{};

    exitOpen_ = false;
    stageCleared_ = false;
    studsTotal_ = 0;
    trueAdventurerTarget_ = 1200;
    trueAdventurerAnnounced_ = false;
    elapsedTime_ = 0.0f;
    rngState_ = 0x51A7BEEFu + static_cast<uint32_t>(stage) * 7919u;

    worldMinX_ = -10.0f;
    worldMaxX_ = 21.0f;
    chasmMinX_ = 999.0f;
    chasmMaxX_ = 999.0f;
    exitPos_ = {19.2f, 0.0f, 0.0f};

    for (int i = 0; i < 2; ++i) {
        players_[i] = LegoPlayer{};
        players_[i].id = i;
        players_[i].pos = {-7.6f + static_cast<float>(i) * 1.4f, 0.0f, (i == 0) ? -1.1f : 1.1f};
        players_[i].facingX = 1.0f;
    }

    int nextPropId = 0;
    auto addProp = [&](PropKind k, Vec3 p, int hp, int unlocksBuild, int studs, int colIdx) {
        props_.push_back(BrickProp{nextPropId++, k, p, 0.90f, hp, true, unlocksBuild, studs, colIdx});
    };

    if (stage == StageId::JungleTemple) {
        // STAGE 1: Jungle Temple Entrance — River chasm in center, bridge build, Tupi Whip + Rara Wrench!
        chasmMinX_ = 0.6f;
        chasmMaxX_ = 5.4f;
        trueAdventurerTarget_ = 1200;

        // Smashable crates & jungle bushes on left shore (crate 0 unlocks Wooden Bridge!)
        addProp(PropKind::Crate, {-3.0f, 0.0f, -1.6f}, 1, 0, 5, 0);
        addProp(PropKind::Crate, {-2.2f, 0.0f,  1.8f}, 1, 0, 5, 0);
        addProp(PropKind::Bush,  {-5.4f, 0.0f, -3.4f}, 1, -1, 4, 2);
        addProp(PropKind::Bush,  {-4.8f, 0.0f,  3.5f}, 1, -1, 4, 2);
        addProp(PropKind::TempleUrn, {9.2f, 0.0f, -3.0f}, 1, -1, 6, 3);
        addProp(PropKind::TempleUrn, {12.5f, 0.0f, 3.0f}, 1, -1, 6, 3);
        addProp(PropKind::TreasureChest, {14.2f, 0.0f, -3.4f}, 2, -1, 8, 4);

        // Build 0: Wooden Bridge spanning the jungle river!
        builds_.push_back(BuildProject{0, BuildKind::WoodenBridge, "JEMBATAN KAYU", {-0.6f, 0.0f, 0.0f}, 2.4f, 0.0f, 1.8f, false, false, false, false, 0.0f, -1});
        platforms_.push_back(PlatformBox{{0.2f, -0.4f, -2.5f}, {5.8f, 0.05f, 2.5f}, 0, 0});

        // High ledge on left shore for Artifact #1 (Rara High Jump!)
        platforms_.push_back(PlatformBox{{-6.8f, 0.0f, -4.6f}, {-3.2f, 1.55f, -2.6f}, 1, -1});
        artifact_ = SecretArtifact{{-5.0f, 2.25f, -3.6f}, true, false, 0.0f};

        // Right shore: Tupi Whip Ring + Rara Wrench Panel open the Temple Gate!
        mechanisms_.push_back(Mechanism{0, MechKind::WhipRing, "CAMBUK PATUNG (TUPI)", {10.5f, 0.0f, -2.1f}, 2.8f, true, false, 0.0f, -1});
        mechanisms_.push_back(Mechanism{1, MechKind::WrenchPanel, "PERBAIKI TUAS (RARA)", {13.6f, 0.0f, 2.1f}, 2.2f, true, false, 0.0f, -1});

        // One friendly Brick Slime guarding the right bank
        enemies_.push_back(LegoEnemy{0, EnemyKind::BrickSlime, {8.8f, 0.0f, 0.4f}, {}, 7.0f, 11.8f, 1.0f, 2, false, true, 0.0f, 0.0f});

        // Scattered trail studs
        for (int s = 0; s < 6; ++s) {
            studs_.push_back(LegoStud{{-5.2f + static_cast<float>(s) * 1.1f, 0.4f, 0.0f}, {}, (s % 2 == 0) ? 10 : 100, 999.0f, false});
        }
        objectiveText_ = "Hancurkan peti kayu & tahan Aksi 2 untuk rakit Jembatan Sungai!";
    } else if (stage == StageId::BoulderTrap) {
        // STAGE 2: Iconic LEGO Indiana Jones Giant Rolling Boulder Corridor!
        trueAdventurerTarget_ = 1500;
        boulder_.enabled = true;
        boulder_.pos = {-10.5f, 1.95f, 0.0f};
        boulder_.speed = 4.2f;

        // Golden Idol triggers the giant rolling LEGO boulder!
        mechanisms_.push_back(Mechanism{0, MechKind::GoldenIdol, "AMBIL BERHALA EMAS!", {-3.0f, 0.0f, 0.0f}, 1.9f, true, false, 0.0f, 0});

        // Corridor props along the chase path
        addProp(PropKind::TempleUrn,     {1.5f, 0.0f, -2.6f}, 1, -1, 5, 3);
        addProp(PropKind::TempleUrn,     {4.8f, 0.0f,  2.6f}, 1, -1, 5, 3);
        addProp(PropKind::CrackedPillar, {9.2f, 0.0f, -1.8f}, 1, 0,  6, 1);
        addProp(PropKind::CrackedPillar, {11.8f, 0.0f, 1.8f}, 1, 0,  6, 1);
        addProp(PropKind::Crate,         {13.4f, 0.0f, -2.5f}, 1, 0, 5, 0);

        // Build 0: Giant Stone Barricade at end of corridor to smash the boulder!
        builds_.push_back(BuildProject{0, BuildKind::StoneBarricade, "PENAHAN BATU RAKSASA", {14.2f, 0.0f, 0.0f}, 2.6f, 0.0f, 1.7f, false, false, false, false, 0.0f, -1});

        // Side alcove holds Artifact #2!
        artifact_ = SecretArtifact{{6.5f, 0.85f, -4.1f}, true, false, 0.0f};

        for (int s = 0; s < 10; ++s) {
            studs_.push_back(LegoStud{{-0.8f + static_cast<float>(s) * 1.4f, 0.4f, std::sin(static_cast<float>(s)) * 1.6f}, {}, (s % 3 == 0) ? 100 : 10, 999.0f, false});
        }
        objectiveText_ = "Ambil Patung Berhala Emas lalu lari & rakit Penahan Batu di ujung lorong!";
    } else if (stage == StageId::ChasmRuins) {
        // STAGE 3: Chasm & Hieroglyph Ruin — Tupi Whip Swing, Rara Glyph Tablet & Slingshot Targets, Gear Lift!
        chasmMinX_ = 1.5f;
        chasmMaxX_ = 10.5f;
        trueAdventurerTarget_ = 1600;

        // Center island in the chasm (x: 4.0..7.8)
        platforms_.push_back(PlatformBox{{4.0f, -0.4f, -3.4f}, {7.8f, 0.05f, 3.4f}, 1, -1});
        // Built Gear Lift bridges right half of chasm (7.4..11.0) & left bridge dropped by Tupi Whip (1.2..4.2)
        platforms_.push_back(PlatformBox{{1.1f, -0.4f, -2.1f}, {4.3f, 0.05f, 2.1f}, 0, 0});
        platforms_.push_back(PlatformBox{{7.4f, -0.4f, -2.4f}, {11.0f, 0.05f, 2.4f}, 4, 1});

        addProp(PropKind::Crate, {-2.2f, 0.0f, -1.8f}, 1, 0, 5, 0);
        addProp(PropKind::TempleUrn, {5.8f, 0.0f, -2.4f}, 1, -1, 6, 3);
        addProp(PropKind::TreasureChest, {13.6f, 0.0f, -2.8f}, 2, -1, 8, 4);

        // Build 0 (left bridge), Build 1 (Gear Lift unlocked by Rara Glyph Tablet!)
        builds_.push_back(BuildProject{0, BuildKind::WoodenBridge, "TANGGA JURANG", {0.4f, 0.0f, 0.0f}, 2.4f, 0.0f, 1.6f, true, false, false, false, 0.0f, -1});
        builds_.push_back(BuildProject{1, BuildKind::GearLift, "LIFT RODA GIGI", {6.8f, 0.0f, 0.0f}, 2.4f, 0.0f, 1.9f, false, false, false, false, 0.0f, -1});

        // Mechanisms: Tupi Whip Ring across chasm + Rara Hieroglyph Tablet on island + Slingshot target for Artifact #3!
        mechanisms_.push_back(Mechanism{0, MechKind::WhipRing, "AYUN CAMBUK (TUPI)", {1.2f, 0.0f, -2.2f}, 2.8f, true, false, 0.0f, 0});
        mechanisms_.push_back(Mechanism{1, MechKind::GlyphTablet, "PRASASTI KUIL (RARA)", {5.8f, 0.0f, 2.1f}, 2.2f, true, false, 0.0f, 1});
        mechanisms_.push_back(Mechanism{2, MechKind::SlingshotTarget, "TARGET MERAH (RARA)", {13.5f, 2.4f, -3.5f}, 1.4f, true, false, 0.0f, -1});

        artifact_ = SecretArtifact{{14.0f, 0.9f, -3.5f}, false, false, 0.0f}; // Unlocked by shooting Slingshot Target!

        enemies_.push_back(LegoEnemy{0, EnemyKind::BrickSlime, {13.2f, 0.0f, 1.0f}, {}, 11.8f, 16.5f, -1.0f, 2, false, true, 0.0f, 0.0f});
        objectiveText_ = "Rakit Tangga Jurang, lalu Rara baca Prasasti Kuil di pulau tengah!";
    } else if (stage == StageId::TreasureVault) {
        // STAGE 4: Treasure Vault & Clockwork — Shielded Temple Guards, Twin Co-op Plates, Golden Key Build!
        trueAdventurerTarget_ = 2000;

        addProp(PropKind::TreasureChest, {-2.5f, 0.0f, -3.2f}, 2, -1, 8, 4);
        addProp(PropKind::TreasureChest, { 3.5f, 0.0f,  3.2f}, 2, -1, 8, 4);
        addProp(PropKind::CrackedPillar, { 7.2f, 0.0f, -2.6f}, 2, 0,  6, 1);
        addProp(PropKind::Crate,         { 7.2f, 0.0f,  2.6f}, 1, 0,  6, 0);

        // 2 Shielded Temple Guards (Tupi's Whip strips shield!) + 1 Brick Slime
        enemies_.push_back(LegoEnemy{0, EnemyKind::TempleGuard, {1.2f, 0.0f, -1.2f}, {}, -2.0f, 5.5f, 1.0f, 3, true, true, 0.0f, 0.0f});
        enemies_.push_back(LegoEnemy{1, EnemyKind::TempleGuard, {6.5f, 0.0f,  1.2f}, {},  3.5f, 10.5f, -1.0f, 3, true, true, 0.0f, 0.5f});
        enemies_.push_back(LegoEnemy{2, EnemyKind::BrickSlime,  {11.0f, 0.0f, 0.0f}, {}, 8.0f, 14.5f, 1.0f, 2, false, true, 0.0f, 1.0f});

        // Twin Co-op Pressure Plates + Rara Wrench Generator + Golden Key Giant Build!
        mechanisms_.push_back(Mechanism{0, MechKind::TwinPlateA, "TOMBOL KIRI",  {10.5f, 0.0f, -2.4f}, 1.6f, true, false, 0.0f, 0});
        mechanisms_.push_back(Mechanism{1, MechKind::TwinPlateB, "TOMBOL KANAN", {10.5f, 0.0f,  2.4f}, 1.6f, true, false, 0.0f, 0});
        mechanisms_.push_back(Mechanism{2, MechKind::WrenchPanel, "GENERATOR RODA GIGI (RARA)", {14.6f, 0.0f, -2.4f}, 2.2f, true, false, 0.0f, 0});

        builds_.push_back(BuildProject{0, BuildKind::GoldenKey, "KUNCI EMAS RAKSASA", {14.4f, 0.0f, 1.2f}, 2.6f, 0.0f, 2.1f, false, false, false, false, 0.0f, -1});

        // Artifact #4 on high treasure balcony
        platforms_.push_back(PlatformBox{{1.2f, 0.0f, -4.8f}, {5.2f, 1.6f, -3.0f}, 4, -1});
        artifact_ = SecretArtifact{{3.2f, 2.3f, -3.9f}, true, false, 0.0f};

        objectiveText_ = "Kalahkan Penjaga Kuil, injak Tombol Kembar & rakit Kunci Emas Raksasa!";
    } else {
        // STAGE 5: ALTAR BOSS — GIANT IDOL GOLEM (3-Phase Boss Fight WHILE BUILDING BRICKS!)
        worldMinX_ = -11.0f;
        worldMaxX_ = 12.5f;
        exitPos_ = {0.0f, 0.0f, -6.2f};
        trueAdventurerTarget_ = 2400;

        players_[0].pos = {-4.2f, 0.0f, 3.8f};
        players_[1].pos = { 4.2f, 0.0f, 3.8f};
        players_[0].facingX = 0.0f; players_[0].facingZ = -1.0f;
        players_[1].facingX = 0.0f; players_[1].facingZ = -1.0f;

        boss_.enabled = true;
        boss_.pos = {0.0f, 0.0f, -2.6f};
        boss_.hp = 3;
        boss_.maxHp = 3;
        boss_.phase = 0;
        boss_.state = BossState::Patrol;
        boss_.stateTimer = 2.0f;
        boss_.armorIntact = true;

        // Corner supply crates for extra studs
        addProp(PropKind::TempleUrn, {-8.2f, 0.0f, -3.5f}, 1, -1, 6, 3);
        addProp(PropKind::TempleUrn, { 8.2f, 0.0f, -3.5f}, 1, -1, 6, 3);
        addProp(PropKind::Crate,     {-8.2f, 0.0f,  4.0f}, 1, -1, 5, 0);
        addProp(PropKind::Crate,     { 8.2f, 0.0f,  4.0f}, 1, -1, 5, 0);

        // 3 Phase Weapons built WHILE fighting Golem + Final Playground Grand Gate!
        builds_.push_back(BuildProject{0, BuildKind::BossCatapult,  "KATAPEL BALOK (FASE 1)",  {-4.8f, 0.0f, 1.4f}, 2.4f, 0.0f, 2.0f, true,  false, false, false, 0.0f, 0});
        builds_.push_back(BuildProject{1, BuildKind::BossWhipCrane, "DEREK CAMBUK (FASE 2)",   { 4.8f, 0.0f, 1.4f}, 2.4f, 0.0f, 2.0f, false, false, false, false, 0.0f, 1});
        builds_.push_back(BuildProject{2, BuildKind::BossSunCannon, "MERIAM MATAHARI (FASE 3)",{ 0.0f, 0.0f, 3.2f}, 2.5f, 0.0f, 2.2f, false, false, false, false, 0.0f, 2});
        builds_.push_back(BuildProject{3, BuildKind::PlaygroundGate,"GERBANG AGUNG PLAYGROUND",{ 0.0f, 0.0f,-5.2f}, 3.0f, 0.0f, 2.4f, false, false, false, false, 0.0f, 3});

        // Artifact #5 revealed behind altar once boss falls
        artifact_ = SecretArtifact{{-6.5f, 0.9f, -5.0f}, false, false, 0.0f};

        objectiveText_ = "BOSS FIGHT FASE 1: Hindari Golem & tahan Aksi 2 untuk rakit KATAPEL BALOK!";
    }
}

void AdventureWorld::SetupBossDemoShowcase() {
    LoadStage(StageId::BossAltar);
    studsTotal_ = 1480;
    players_[0].pos = {-4.0f, 0.0f, 1.8f};
    players_[0].buildingProjectId = 0;
    players_[1].pos = {2.4f, 0.0f, 2.2f};
    players_[1].attackTimer = 0.25f;
    builds_[0].unlocked = true;
    builds_[0].progress = 0.65f;
    builds_[0].beingBuiltByP1 = true;
    boss_.state = BossState::Shockwave;
    boss_.shockwaveActive = true;
    boss_.shockwaveRadius = 3.8f;
    SpawnStudBurst({-1.5f, 0.6f, 0.6f}, 8, true);
    SpawnDebrisBurst({1.8f, 0.8f, -0.5f}, 10, 4);
}

void AdventureWorld::SpawnStudBurst(Vec3 origin, int count, bool includeBlue, bool includePurple) {
    for (int i = 0; i < count; ++i) {
        float ang = NextRand01() * 2.0f * kPi;
        float spd = 1.8f + NextRand01() * 3.0f;
        LegoStud s;
        s.pos = {origin.x, origin.y + 0.5f, origin.z};
        s.vel = {std::cos(ang) * spd, 4.5f + NextRand01() * 3.8f, std::sin(ang) * spd};
        if (includePurple && i == 0) s.value = 10000;
        else if (includeBlue && i <= 1) s.value = 1000;
        else s.value = (i % 3 == 0) ? 100 : 10;
        studs_.push_back(s);
    }
}

void AdventureWorld::SpawnDebrisBurst(Vec3 origin, int count, int colorIdx) {
    for (int i = 0; i < count; ++i) {
        float ang = NextRand01() * 2.0f * kPi;
        float spd = 2.0f + NextRand01() * 4.5f;
        BrickDebris d;
        d.pos = {origin.x, origin.y + 0.55f, origin.z};
        d.vel = {std::cos(ang) * spd, 4.2f + NextRand01() * 4.6f, std::sin(ang) * spd};
        d.rotY = NextRand01() * 360.0f;
        d.rotSpeed = (NextRand01() - 0.5f) * 420.0f;
        d.life = 1.1f + NextRand01() * 0.7f;
        d.colorIndex = (colorIdx + i) % 6;
        debris_.push_back(d);
    }
}

void AdventureWorld::DamagePlayer(int pIdx, std::vector<AdventureEvent>& events) {
    auto& pl = players_[pIdx];
    if (pl.invulnTimer > 0.0f || pl.respawnTimer > 0.0f) return;

    pl.hearts--;
    pl.invulnTimer = 1.25f;
    pl.buildingProjectId = -1;

    AdventureEvent ev;
    ev.sfx = AdventureSfx::PlayerHurt;
    ev.player = pIdx;
    ev.pos = pl.pos;
    events.push_back(ev);

    if (pl.hearts <= 0) {
        // Authentic LEGO pop-apart + instant friend respawn (ZERO Game Over frustration!)
        int dropStuds = std::min(studsTotal_, 120);
        studsTotal_ -= dropStuds;
        SpawnStudBurst(pl.pos, 4, false);
        SpawnDebrisBurst(pl.pos, 8, pIdx == 0 ? 0 : 5);
        pl.respawnTimer = 0.65f;
    }
}

bool AdventureWorld::IsOverSolidGround(float x, float z, float footY, float& outFloorY) const {
    bool found = false;
    float bestY = -100.0f;

    // Main temple floor except inside chasm gap
    if (x < chasmMinX_ || x > chasmMaxX_) {
        if (footY >= -0.35f) {
            found = true;
            bestY = 0.0f;
        }
    }

    // Check elevated platforms & built bridges!
    for (const auto& plat : platforms_) {
        if (plat.requiredBuildId >= 0) {
            const auto* bp = FindBuildById(plat.requiredBuildId);
            if (!bp || !bp->completed) continue;
        }
        if (x >= plat.minPos.x && x <= plat.maxPos.x &&
            z >= plat.minPos.z && z <= plat.maxPos.z) {
            if (footY >= plat.maxPos.y - 0.45f && plat.maxPos.y > bestY) {
                found = true;
                bestY = plat.maxPos.y;
            }
        }
    }

    if (found) {
        outFloorY = bestY;
    }
    return found;
}

void AdventureWorld::Step(float dt, const AdventureCommand& p1, const AdventureCommand& p2, std::vector<AdventureEvent>& events) {
    elapsedTime_ += dt;
    if (stageCleared_) {
        UpdateStudsAndDebris(dt, events);
        return;
    }

    // Clear per-frame build flags before updating players
    for (auto& b : builds_) {
        b.beingBuiltByP1 = false;
        b.beingBuiltByP2 = false;
    }

    UpdatePlayer(0, p1, dt, events);
    UpdatePlayer(1, p2, dt, events);
    UpdateBuilds(dt, events);
    UpdateBoulder(dt, events);
    UpdateEnemies(dt, events);
    UpdateBoss(dt, events);
    UpdateProjectiles(dt, events);
    UpdateStudsAndDebris(dt, events);
    EvaluateStageObjectives(events);
}

void AdventureWorld::UpdatePlayer(int pIdx, const AdventureCommand& cmd, float dt, std::vector<AdventureEvent>& events) {
    auto& pl = players_[pIdx];
    const auto& ally = players_[1 - pIdx];

    if (pl.invulnTimer > 0.0f) pl.invulnTimer = std::max(0.0f, pl.invulnTimer - dt);
    if (pl.attackTimer > 0.0f) pl.attackTimer = std::max(0.0f, pl.attackTimer - dt);
    if (pl.attackCooldown > 0.0f) pl.attackCooldown = std::max(0.0f, pl.attackCooldown - dt);
    if (pl.whipTimer > 0.0f) pl.whipTimer = std::max(0.0f, pl.whipTimer - dt);

    if (pl.respawnTimer > 0.0f) {
        pl.respawnTimer -= dt;
        if (pl.respawnTimer <= 0.0f) {
            pl.hearts = pl.maxHearts;
            pl.invulnTimer = 1.6f;
            pl.vel = {0.0f, 0.0f, 0.0f};
            // Respawn safely beside ally (or stage start if ally is also falling)
            float safeX = (ally.respawnTimer <= 0.0f && ally.pos.y >= -0.2f) ? ally.pos.x : (worldMinX_ + 2.5f);
            float safeZ = (ally.respawnTimer <= 0.0f && ally.pos.y >= -0.2f) ? ClampF(ally.pos.z + (pIdx == 0 ? -0.9f : 0.9f), -4.0f, 4.0f) : 0.0f;
            if (safeX >= chasmMinX_ && safeX <= chasmMaxX_) safeX = chasmMinX_ - 1.4f;
            pl.pos = {safeX, 0.6f, safeZ};
        }
        return;
    }

    // Handle Hold-to-Build or Special Role (Whip / Wrench / Glyph)
    pl.buildingProjectId = -1;
    HandlePlayerSpecial(pIdx, cmd, dt, events);

    // Attack / Smash / Rara Slingshot
    if (cmd.attackPressed && pl.attackCooldown <= 0.0f) {
        HandlePlayerAttack(pIdx, events);
    }

    // Movement (slower while actively building)
    float speed = (pl.buildingProjectId >= 0) ? 1.5f : 6.4f;
    float mag = std::sqrt(cmd.moveX * cmd.moveX + cmd.moveZ * cmd.moveZ);
    if (mag > 0.08f) {
        float nx = cmd.moveX / std::max(1.0f, mag);
        float nz = cmd.moveZ / std::max(1.0f, mag);
        pl.pos.x += nx * speed * dt;
        pl.pos.z += nz * speed * dt;
        pl.facingX = nx;
        pl.facingZ = nz;
        pl.walkPhase += dt * 9.5f;
    }

    // Jump (Rara has LEGO High Jump!)
    if (cmd.jumpPressed && pl.onGround) {
        pl.vel.y = (pIdx == 1) ? 10.6f : 8.5f;
        pl.onGround = false;
        AdventureEvent ev;
        ev.sfx = AdventureSfx::Jump;
        ev.player = pIdx;
        ev.pos = pl.pos;
        events.push_back(ev);
    }

    // Gravity & Ground / Platform collision
    constexpr float kGravity = 24.0f;
    pl.vel.y -= kGravity * dt;
    pl.pos.y += pl.vel.y * dt;

    float floorY = 0.0f;
    if (pl.vel.y <= 0.0f && IsOverSolidGround(pl.pos.x, pl.pos.z, pl.pos.y, floorY) && pl.pos.y <= floorY + 0.05f) {
        pl.pos.y = floorY;
        pl.vel.y = 0.0f;
        pl.onGround = true;
    } else if (pl.pos.y > floorY + 0.08f || !IsOverSolidGround(pl.pos.x, pl.pos.z, pl.pos.y, floorY)) {
        pl.onGround = false;
    }

    // Fell into chasm -> instant LEGO pop & respawn!
    if (pl.pos.y < -3.2f) {
        pl.hearts = 1;
        DamagePlayer(pIdx, events);
        return;
    }

    // World & gentle LEGO co-op tether clamping
    float zLim = (stage_ == StageId::BossAltar) ? 6.4f : 4.6f;
    pl.pos.x = ClampF(pl.pos.x, worldMinX_, worldMaxX_);
    pl.pos.z = ClampF(pl.pos.z, -zLim, zLim);

    // Check Secret Artifact collection
    if (artifact_.unlocked && !artifact_.collected && Dist3(pl.pos, artifact_.pos) <= 1.45f) {
        artifact_.collected = true;
        studsTotal_ += 500;
        SpawnStudBurst(artifact_.pos, 8, true);
        AdventureEvent ev;
        ev.sfx = AdventureSfx::ArtifactFound;
        ev.player = pIdx;
        ev.pos = artifact_.pos;
        ev.banner = "ARTEFAK HARTA DITEMUKAN! (+500)";
        events.push_back(ev);
    }

    // Golden Idol touch trigger (Stage 2)
    for (auto& m : mechanisms_) {
        if (m.kind == MechKind::GoldenIdol && m.active && !m.activated && DistXZ(pl.pos, m.pos) <= m.radius) {
            m.activated = true;
            boulder_.active = true;
            if (auto* bp = FindBuildById(m.linkedBuildId)) bp->unlocked = true;
            studsTotal_ += 300;
            AdventureEvent ev;
            ev.sfx = AdventureSfx::BoulderRumble;
            ev.player = pIdx;
            ev.pos = m.pos;
            ev.banner = "AWAS! BATU RAKSASA GELINDING! LARI KE KANAN!";
            events.push_back(ev);
            objectiveText_ = "LARI KE KANAN! Rakit PENAHAN BATU RAKSASA di ujung lorong!";
        }
    }
}

void AdventureWorld::HandlePlayerAttack(int pIdx, std::vector<AdventureEvent>& events) {
    auto& pl = players_[pIdx];
    pl.attackTimer = 0.24f;
    pl.attackCooldown = 0.30f;

    Vec3 hitCenter{pl.pos.x + pl.facingX * 1.15f, pl.pos.y + 0.6f, pl.pos.z + pl.facingZ * 1.15f};
    bool hitSomething = false;

    // 1. Smashable Brick Props
    for (auto& prop : props_) {
        if (!prop.alive) continue;
        if (DistXZ(hitCenter, prop.pos) <= prop.radius + 1.05f && std::fabs(pl.pos.y - prop.pos.y) < 1.6f) {
            prop.hp--;
            hitSomething = true;
            SpawnDebrisBurst(prop.pos, 7, prop.colorIndex);
            if (prop.hp <= 0) {
                prop.alive = false;
                SpawnStudBurst(prop.pos, prop.studCount, prop.kind == PropKind::TreasureChest);
                if (prop.unlocksBuildId >= 0) {
                    if (auto* bp = FindBuildById(prop.unlocksBuildId)) {
                        bp->unlocked = true;
                    }
                }
            }
            AdventureEvent ev;
            ev.sfx = AdventureSfx::BrickBreak;
            ev.player = pIdx;
            ev.pos = prop.pos;
            events.push_back(ev);
        }
    }

    // 2. Enemies
    for (auto& en : enemies_) {
        if (!en.alive) continue;
        if (DistXZ(hitCenter, en.pos) <= 1.65f) {
            hitSomething = true;
            if (en.shielded && pIdx == 0) {
                // Tupi breaks shield on melee too if close, or faster with Whip!
                en.shielded = false;
                en.hitFlash = 0.25f;
            } else if (!en.shielded) {
                en.hp--;
                en.hitFlash = 0.25f;
                if (en.hp <= 0) {
                    en.alive = false;
                    SpawnStudBurst(en.pos, 6, true);
                    SpawnDebrisBurst(en.pos, 9, 2);
                }
            }
            AdventureEvent ev;
            ev.sfx = AdventureSfx::EnemyHit;
            ev.player = pIdx;
            ev.pos = en.pos;
            events.push_back(ev);
        }
    }

    // 3. Stunned Boss Golem melee strike!
    if (boss_.enabled && boss_.state == BossState::Stunned && DistXZ(hitCenter, boss_.pos) <= 3.1f) {
        hitSomething = true;
        boss_.hp = std::max(0, boss_.hp - 1);
        boss_.hitFlash = 0.45f;
        boss_.armorIntact = true;
        SpawnDebrisBurst(boss_.pos, 14, 4);
        SpawnStudBurst(boss_.pos, 10, true, boss_.hp == 0);

        AdventureEvent ev;
        ev.sfx = AdventureSfx::BrickBreak;
        ev.player = pIdx;
        ev.pos = boss_.pos;
        if (boss_.hp <= 0) {
            boss_.state = BossState::Defeated;
            artifact_.unlocked = true;
            if (auto* gateBuild = FindBuildById(3)) gateBuild->unlocked = true;
            ev.banner = "GOLEM HANCUR! RAKIT GERBANG AGUNG PLAYGROUND!";
            objectiveText_ = "TAHAN AKSI 2 BERSAMA untuk merakit GERBANG AGUNG PLAYGROUND!";
        } else {
            boss_.phase = 3 - boss_.hp; // 1 or 2
            boss_.state = BossState::Patrol;
            boss_.stateTimer = 1.6f;
            if (auto* nextWeapon = FindBuildById(boss_.phase)) {
                nextWeapon->unlocked = true;
            }
            if (boss_.phase == 1) {
                ev.banner = "FASE 2! RAKIT DEREK CAMBUK SAMBIL HINDAR!";
                objectiveText_ = "BOSS FASE 2: Hindari gelombang kejut & rakit DEREK CAMBUK!";
                // Spawn 2 Brick Slime minions for excitement!
                enemies_.push_back(LegoEnemy{10, EnemyKind::BrickSlime, {-5.5f, 0.0f, -1.0f}, {}, -8.0f, -1.5f, 1.0f, 2, false, true, 0.0f, 0.0f});
                enemies_.push_back(LegoEnemy{11, EnemyKind::BrickSlime, { 5.5f, 0.0f, -1.0f}, {},  1.5f,  8.0f, -1.0f, 2, false, true, 0.0f, 0.6f});
            } else {
                ev.banner = "FASE 3 TERAKHIR! RAKIT MERIAM MATAHARI!";
                objectiveText_ = "BOSS FASE 3: Rakit MERIAM KRISTAL MATAHARI untuk kalahkan Golem!";
            }
        }
        events.push_back(ev);
    }

    // 4. Rara's ranged Slingshot shot if nothing was hit at melee range!
    if (pIdx == 1 && !hitSomething) {
        Projectile proj;
        proj.owner = 1;
        proj.pos = {pl.pos.x, pl.pos.y + 1.05f, pl.pos.z};
        float dirX = (std::fabs(pl.facingX) + std::fabs(pl.facingZ) < 0.05f) ? 1.0f : pl.facingX;
        float dirZ = pl.facingZ;
        // Gentle auto-aim toward nearby SlingshotTarget or Boss/Enemy!
        for (const auto& m : mechanisms_) {
            if (m.kind == MechKind::SlingshotTarget && !m.activated && DistXZ(pl.pos, m.pos) <= 9.5f) {
                float dx = m.pos.x - proj.pos.x;
                float dy = m.pos.y - proj.pos.y;
                float dz = m.pos.z - proj.pos.z;
                float len = std::max(0.01f, std::sqrt(dx * dx + dy * dy + dz * dz));
                proj.vel = {dx / len * 15.0f, dy / len * 15.0f, dz / len * 15.0f};
                projectiles_.push_back(proj);
                return;
            }
        }
        proj.vel = {dirX * 14.0f, 0.8f, dirZ * 14.0f};
        projectiles_.push_back(proj);
    }
}

void AdventureWorld::HandlePlayerSpecial(int pIdx, const AdventureCommand& cmd, float dt, std::vector<AdventureEvent>& events) {
    auto& pl = players_[pIdx];
    if (!cmd.buildHeld && !cmd.buildPressed) return;

    // Priority 1: Hold-to-Build any unlocked nearby BuildProject!
    for (auto& b : builds_) {
        if (!b.unlocked || b.completed) continue;
        if (DistXZ(pl.pos, b.pos) <= b.radius + 0.65f) {
            pl.buildingProjectId = b.id;
            if (pIdx == 0) b.beingBuiltByP1 = true;
            else b.beingBuiltByP2 = true;
            return;
        }
    }

    // Priority 2: Tupi's Indy Whip (Pull WhipRing, Swing across Stage 3 chasm, or Strip Enemy Shield!)
    if (pIdx == 0 && cmd.buildPressed) {
        bool whipped = false;
        for (auto& m : mechanisms_) {
            if (m.kind == MechKind::WhipRing && m.active && !m.activated && DistXZ(pl.pos, m.pos) <= m.radius + 1.6f) {
                m.activated = true;
                pl.whipTimer = 0.35f;
                pl.whipTip = m.pos;
                whipped = true;
                SpawnStudBurst(m.pos, 5, false);

                if (stage_ == StageId::ChasmRuins && m.id == 0) {
                    // Whip Swing Tupi cleanly onto center island!
                    pl.pos = {4.8f, 0.6f, 0.0f};
                }
                if (auto* bp = FindBuildById(m.linkedBuildId)) bp->unlocked = true;

                AdventureEvent ev;
                ev.sfx = AdventureSfx::WhipCrack;
                ev.player = 0;
                ev.pos = m.pos;
                ev.banner = "CAMBUK INDY TUPI BERHASIL!";
                events.push_back(ev);
                break;
            }
        }
        if (!whipped) {
            for (auto& en : enemies_) {
                if (en.alive && en.shielded && DistXZ(pl.pos, en.pos) <= 4.5f) {
                    en.shielded = false;
                    en.hitFlash = 0.35f;
                    pl.whipTimer = 0.32f;
                    pl.whipTip = en.pos;
                    AdventureEvent ev;
                    ev.sfx = AdventureSfx::WhipCrack;
                    ev.player = 0;
                    ev.pos = en.pos;
                    ev.banner = "PERISAI PENJAGA TERLUCUTI!";
                    events.push_back(ev);
                    break;
                }
            }
        }
    }

    // Priority 3: Rara's Mechanic Wrench & Ancient Hieroglyph Scholar Tablet!
    if (pIdx == 1 && (cmd.buildHeld || cmd.buildPressed)) {
        for (auto& m : mechanisms_) {
            if (!m.active || m.activated) continue;
            if ((m.kind == MechKind::WrenchPanel || m.kind == MechKind::GlyphTablet) &&
                DistXZ(pl.pos, m.pos) <= m.radius + 0.5f) {
                m.progress = ClampF(m.progress + dt * 0.95f, 0.0f, 1.0f);
                if (m.progress >= 1.0f) {
                    m.activated = true;
                    SpawnStudBurst(m.pos, 6, true);
                    if (auto* bp = FindBuildById(m.linkedBuildId)) bp->unlocked = true;

                    AdventureEvent ev;
                    ev.sfx = AdventureSfx::BuildComplete;
                    ev.player = 1;
                    ev.pos = m.pos;
                    ev.banner = (m.kind == MechKind::GlyphTablet) ? "PRASASTI TERPECAHKAN! LIFT SIAP DIRAKIT!"
                                                                  : "MESIN KUNO DIPERBAIKI RARA!";
                    events.push_back(ev);
                }
                break;
            }
        }
    }
}

void AdventureWorld::UpdateBuilds(float dt, std::vector<AdventureEvent>& events) {
    for (auto& b : builds_) {
        if (!b.unlocked || b.completed) continue;
        int builders = (b.beingBuiltByP1 ? 1 : 0) + (b.beingBuiltByP2 ? 1 : 0);
        if (builders <= 0) continue;

        // Co-op LEGO Bonus: 2 players building simultaneously build 2x faster!
        float rate = (static_cast<float>(builders) / std::max(0.4f, b.buildDuration));
        b.progress = ClampF(b.progress + rate * dt, 0.0f, 1.0f);

        b.clickTimer -= dt * static_cast<float>(builders);
        if (b.clickTimer <= 0.0f) {
            b.clickTimer = 0.13f;
            AdventureEvent clickEv;
            clickEv.sfx = AdventureSfx::BrickClick;
            clickEv.pos = b.pos;
            events.push_back(clickEv);
        }

        if (b.progress >= 1.0f) {
            b.completed = true;
            OnBuildCompleted(b, events);
        }
    }
}

void AdventureWorld::OnBuildCompleted(BuildProject& b, std::vector<AdventureEvent>& events) {
    studsTotal_ += 250;
    SpawnStudBurst(b.pos, 6, true);

    AdventureEvent ev;
    ev.sfx = AdventureSfx::BuildComplete;
    ev.pos = b.pos;
    ev.banner = b.label + " SELESAI DIRAKIT!";
    events.push_back(ev);

    // Stage 5 Boss Weapons immediately blast Golem & stun him!
    if (stage_ == StageId::BossAltar && boss_.enabled) {
        if (b.kind == BuildKind::BossCatapult || b.kind == BuildKind::BossWhipCrane || b.kind == BuildKind::BossSunCannon) {
            boss_.armorIntact = false;
            boss_.state = BossState::Stunned;
            boss_.stunTimer = 6.5f;
            boss_.shockwaveActive = false;
            boss_.hitFlash = 0.5f;
            SpawnDebrisBurst(boss_.pos, 14, 1);

            AdventureEvent stunEv;
            stunEv.sfx = AdventureSfx::BossStun;
            stunEv.pos = boss_.pos;
            if (b.kind == BuildKind::BossCatapult) {
                stunEv.banner = "KATAPEL MENGHANTAM GOLEM! SERANG SEKARANG!";
            } else if (b.kind == BuildKind::BossWhipCrane) {
                stunEv.banner = "DEREK MENJATUHKAN BATU KE GOLEM! SERANG!";
            } else {
                stunEv.banner = "SINAR MATAHARI MELUMPUHKAN GOLEM! PUKUL AKHIR!";
            }
            events.push_back(stunEv);
            objectiveText_ = "GOLEM PUSING! Dekati & tekan Aksi 1 (F/K/[X]) untuk menghantamnya!";
        } else if (b.kind == BuildKind::PlaygroundGate) {
            exitOpen_ = true;
            stageCleared_ = true;
            studsTotal_ += 1000;
            SpawnStudBurst(b.pos, 16, true, true);
            AdventureEvent gateEv;
            gateEv.sfx = AdventureSfx::GateOpened;
            gateEv.pos = b.pos;
            gateEv.banner = "GERBANG TUPI & RARA PLAYGROUND TERBUKA!!";
            events.push_back(gateEv);
            objectiveText_ = "SELAMAT! Gerbang Playground terbuka lebar!";
        }
    }
}

void AdventureWorld::UpdateBoulder(float dt, std::vector<AdventureEvent>& events) {
    if (!boulder_.enabled || !boulder_.active || boulder_.destroyed) return;

    boulder_.pos.x += boulder_.speed * dt;
    boulder_.rotAngle += boulder_.speed * 62.0f * dt;

    // Smash props in path!
    for (auto& prop : props_) {
        if (prop.alive && DistXZ(boulder_.pos, prop.pos) <= boulder_.radius + prop.radius) {
            prop.alive = false;
            SpawnDebrisBurst(prop.pos, 6, prop.colorIndex);
            SpawnStudBurst(prop.pos, 3, false);
        }
    }

    // Hurt players if caught by boulder
    for (int i = 0; i < 2; ++i) {
        if (DistXZ(boulder_.pos, players_[i].pos) <= boulder_.radius + 0.55f && players_[i].pos.y < 2.2f) {
            DamagePlayer(i, events);
        }
    }

    // Check impact with completed Stone Barricade!
    if (auto* bar = FindBuildById(0)) {
        if (bar->completed && boulder_.pos.x + boulder_.radius >= bar->pos.x - 0.6f) {
            boulder_.destroyed = true;
            boulder_.active = false;
            exitOpen_ = true;
            SpawnDebrisBurst(boulder_.pos, 22, 1);
            SpawnStudBurst(boulder_.pos, 14, true);

            AdventureEvent ev;
            ev.sfx = AdventureSfx::BrickBreak;
            ev.pos = boulder_.pos;
            ev.banner = "BATU RAKSASA HANCUR! PINTU STAGE 3 TERBUKA!";
            events.push_back(ev);
            objectiveText_ = "Hebat! Masuk ke pintu kuil di kanan untuk menuju Stage 3!";
            return;
        }
    }

    // If boulder passed without barricade built, wrap back to give players another heroic chase!
    if (boulder_.pos.x > worldMaxX_ + 2.5f) {
        boulder_.pos.x = -10.5f;
    }
}

void AdventureWorld::UpdateEnemies(float dt, std::vector<AdventureEvent>& events) {
    for (auto& en : enemies_) {
        if (!en.alive) continue;
        if (en.hitFlash > 0.0f) en.hitFlash = std::max(0.0f, en.hitFlash - dt);
        en.hopPhase += dt * 5.2f;

        float spd = (en.kind == EnemyKind::BrickSlime) ? 2.4f : 2.1f;
        en.pos.x += en.dir * spd * dt;
        if (en.pos.x <= en.patrolMinX) {
            en.pos.x = en.patrolMinX;
            en.dir = 1.0f;
        } else if (en.pos.x >= en.patrolMaxX) {
            en.pos.x = en.patrolMaxX;
            en.dir = -1.0f;
        }

        for (int i = 0; i < 2; ++i) {
            if (DistXZ(en.pos, players_[i].pos) <= 1.05f && players_[i].pos.y < 1.1f) {
                DamagePlayer(i, events);
            }
        }
    }
}

void AdventureWorld::UpdateBoss(float dt, std::vector<AdventureEvent>& events) {
    if (!boss_.enabled || boss_.state == BossState::Defeated || boss_.state == BossState::Inactive) return;

    boss_.animTime += dt;
    if (boss_.hitFlash > 0.0f) boss_.hitFlash = std::max(0.0f, boss_.hitFlash - dt);

    if (boss_.shockwaveActive) {
        boss_.shockwaveRadius += (4.8f + static_cast<float>(boss_.phase) * 0.9f) * dt;
        // Ring hurts grounded players (jump over it!)
        for (int i = 0; i < 2; ++i) {
            float d = DistXZ(boss_.pos, players_[i].pos);
            if (std::fabs(d - boss_.shockwaveRadius) <= 0.62f && players_[i].pos.y < 0.75f) {
                DamagePlayer(i, events);
            }
        }
        if (boss_.shockwaveRadius >= 11.5f) {
            boss_.shockwaveActive = false;
        }
    }

    if (boss_.state == BossState::Stunned) {
        boss_.stunTimer -= dt;
        if (boss_.stunTimer <= 0.0f) {
            // Boss shakes off stun -> current weapon resets partially so players can rebuild & blast again!
            boss_.state = BossState::Patrol;
            boss_.stateTimer = 1.8f;
            boss_.armorIntact = true;
            if (auto* b = FindBuildById(boss_.phase)) {
                b->completed = false;
                b->progress = 0.25f;
            }
        }
        return;
    }

    // Gentle side-to-side stalk along north altar
    boss_.pos.x = std::sin(boss_.animTime * (0.65f + static_cast<float>(boss_.phase) * 0.2f)) * 3.6f;

    boss_.stateTimer -= dt;
    if (boss_.state == BossState::Patrol && boss_.stateTimer <= 0.0f) {
        boss_.state = BossState::TelegraphSmash;
        boss_.stateTimer = 0.95f;
        AdventureEvent ev;
        ev.sfx = AdventureSfx::BossRoar;
        ev.pos = boss_.pos;
        events.push_back(ev);
    } else if (boss_.state == BossState::TelegraphSmash && boss_.stateTimer <= 0.0f) {
        boss_.state = BossState::Shockwave;
        boss_.stateTimer = 2.0f;
        boss_.shockwaveActive = true;
        boss_.shockwaveRadius = 1.4f;

        // Also toss a brick boulder toward a random player!
        int targetIdx = (NextRand01() < 0.5f) ? 0 : 1;
        Vec3 tp = players_[targetIdx].pos;
        float dx = tp.x - boss_.pos.x;
        float dz = tp.z - boss_.pos.z;
        float len = std::max(0.1f, std::sqrt(dx * dx + dz * dz));
        Projectile rock;
        rock.owner = -1;
        rock.pos = {boss_.pos.x, 2.5f, boss_.pos.z};
        rock.vel = {dx / len * 6.5f, 3.2f, dz / len * 6.5f};
        rock.life = 2.5f;
        projectiles_.push_back(rock);
    } else if (boss_.state == BossState::Shockwave && boss_.stateTimer <= 0.0f) {
        boss_.state = BossState::Patrol;
        boss_.stateTimer = std::max(1.5f, 2.6f - static_cast<float>(boss_.phase) * 0.4f);
    }
}

void AdventureWorld::UpdateProjectiles(float dt, std::vector<AdventureEvent>& events) {
    for (auto& p : projectiles_) {
        if (!p.active) continue;
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.pos.z += p.vel.z * dt;
        if (p.owner == -1) {
            p.vel.y -= 10.0f * dt;
            if (p.pos.y <= 0.35f) {
                p.active = false;
                SpawnDebrisBurst(p.pos, 5, 1);
                for (int i = 0; i < 2; ++i) {
                    if (DistXZ(p.pos, players_[i].pos) <= 1.25f) {
                        DamagePlayer(i, events);
                    }
                }
            }
        } else if (p.owner == 1) {
            // Rara slingshot hits SlingshotTarget or Enemies!
            for (auto& m : mechanisms_) {
                if (m.kind == MechKind::SlingshotTarget && !m.activated && Dist3(p.pos, m.pos) <= 1.35f) {
                    m.activated = true;
                    p.active = false;
                    artifact_.unlocked = true;
                    SpawnStudBurst(m.pos, 6, true);
                    AdventureEvent ev;
                    ev.sfx = AdventureSfx::BrickBreak;
                    ev.player = 1;
                    ev.pos = m.pos;
                    ev.banner = "TARGET HANCUR! ARTEFAK HARTA MUNCUL!";
                    events.push_back(ev);
                    break;
                }
            }
            for (auto& en : enemies_) {
                if (en.alive && DistXZ(p.pos, en.pos) <= 1.15f) {
                    p.active = false;
                    if (!en.shielded) {
                        en.hp--;
                        en.hitFlash = 0.25f;
                        if (en.hp <= 0) {
                            en.alive = false;
                            SpawnStudBurst(en.pos, 5, false);
                            SpawnDebrisBurst(en.pos, 7, 2);
                        }
                    }
                    AdventureEvent ev;
                    ev.sfx = AdventureSfx::EnemyHit;
                    ev.player = 1;
                    ev.pos = en.pos;
                    events.push_back(ev);
                    break;
                }
            }
        }
        if (p.life <= 0.0f) p.active = false;
    }

    projectiles_.erase(std::remove_if(projectiles_.begin(), projectiles_.end(),
                                      [](const Projectile& p) { return !p.active; }),
                       projectiles_.end());
}

void AdventureWorld::UpdateStudsAndDebris(float dt, std::vector<AdventureEvent>& events) {
    for (auto& s : studs_) {
        if (s.collected) continue;
        s.life -= dt;
        if (s.pos.y > 0.36f || s.vel.y > 0.0f) {
            s.pos.x += s.vel.x * dt;
            s.pos.y += s.vel.y * dt;
            s.pos.z += s.vel.z * dt;
            s.vel.y -= 20.0f * dt;
            if (s.pos.y <= 0.36f) {
                s.pos.y = 0.36f;
                s.vel.y = std::fabs(s.vel.y) * 0.42f;
                if (s.vel.y < 0.7f) s.vel.y = 0.0f;
                s.vel.x *= 0.65f;
                s.vel.z *= 0.65f;
            }
        }

        // Gentle LEGO stud magnet & pickup
        for (int i = 0; i < 2; ++i) {
            if (players_[i].respawnTimer > 0.0f) continue;
            float d = DistXZ(s.pos, players_[i].pos);
            if (d <= 1.15f) {
                s.collected = true;
                studsTotal_ += s.value;
                AdventureEvent ev;
                ev.sfx = AdventureSfx::StudPickup;
                ev.player = i;
                ev.pos = s.pos;
                ev.value = s.value;
                if (!trueAdventurerAnnounced_ && studsTotal_ >= trueAdventurerTarget_) {
                    trueAdventurerAnnounced_ = true;
                    ev.banner = "PETUALANG SEJATI! (TRUE ADVENTURER 100%)";
                }
                events.push_back(ev);
                break;
            } else if (d <= 2.4f) {
                float dx = players_[i].pos.x - s.pos.x;
                float dz = players_[i].pos.z - s.pos.z;
                s.pos.x += (dx / std::max(0.01f, d)) * 6.5f * dt;
                s.pos.z += (dz / std::max(0.01f, d)) * 6.5f * dt;
            }
        }
    }
    studs_.erase(std::remove_if(studs_.begin(), studs_.end(),
                                [](const LegoStud& s) { return s.collected || s.life <= 0.0f; }),
                 studs_.end());

    for (auto& d : debris_) {
        d.life -= dt;
        d.pos.x += d.vel.x * dt;
        d.pos.y += d.vel.y * dt;
        d.pos.z += d.vel.z * dt;
        d.vel.y -= 22.0f * dt;
        d.rotY += d.rotSpeed * dt;
        if (d.pos.y <= 0.22f) {
            d.pos.y = 0.22f;
            d.vel.y = std::fabs(d.vel.y) * 0.45f;
            d.vel.x *= 0.72f;
            d.vel.z *= 0.72f;
        }
    }
    debris_.erase(std::remove_if(debris_.begin(), debris_.end(),
                                 [](const BrickDebris& d) { return d.life <= 0.0f; }),
                  debris_.end());
}

void AdventureWorld::EvaluateStageObjectives(std::vector<AdventureEvent>& events) {
    if (stage_ == StageId::JungleTemple) {
        bool bridgeDone = builds_[0].completed;
        bool whipDone = mechanisms_[0].activated;
        bool wrenchDone = mechanisms_[1].activated;
        if (bridgeDone && !whipDone && !wrenchDone) {
            objectiveText_ = "Seberangi jembatan! Tupi cambuk patung & Rara perbaiki tuas gerbang!";
        }
        if (bridgeDone && whipDone && wrenchDone && !exitOpen_) {
            exitOpen_ = true;
            AdventureEvent ev;
            ev.sfx = AdventureSfx::GateOpened;
            ev.pos = exitPos_;
            ev.banner = "PINTU KUIL TERBUKA! MASUK KE STAGE 2!";
            events.push_back(ev);
            objectiveText_ = "Pintu kuil terbuka! Jalan ke gerbang kanan bersama!";
        }
    } else if (stage_ == StageId::ChasmRuins) {
        if (builds_[1].completed && !exitOpen_) {
            exitOpen_ = true;
            AdventureEvent ev;
            ev.sfx = AdventureSfx::GateOpened;
            ev.pos = exitPos_;
            ev.banner = "LIFT RODA GIGI AKTIF! SEBERANGI KE STAGE 4!";
            events.push_back(ev);
            objectiveText_ = "Lift aktif! Seberangi jurang ke gerbang kuil kanan!";
        }
    } else if (stage_ == StageId::TreasureVault) {
        // Check twin co-op pressure plates
        bool pOnA = (DistXZ(players_[0].pos, mechanisms_[0].pos) <= 1.5f) ||
                    (DistXZ(players_[1].pos, mechanisms_[0].pos) <= 1.5f);
        bool pOnB = (DistXZ(players_[0].pos, mechanisms_[1].pos) <= 1.5f) ||
                    (DistXZ(players_[1].pos, mechanisms_[1].pos) <= 1.5f);
        if (pOnA && pOnB) {
            mechanisms_[0].activated = true;
            mechanisms_[1].activated = true;
        }
        bool platesDone = mechanisms_[0].activated && mechanisms_[1].activated;
        bool genDone = mechanisms_[2].activated;
        if (platesDone && genDone && !builds_[0].unlocked) {
            builds_[0].unlocked = true;
            objectiveText_ = "Rakit KUNCI EMAS RAKSASA bersama untuk membuka ruang Boss!";
        }
        if (builds_[0].completed && !exitOpen_) {
            exitOpen_ = true;
            AdventureEvent ev;
            ev.sfx = AdventureSfx::GateOpened;
            ev.pos = exitPos_;
            ev.banner = "BRANKAS TERBUKA! MENUJU ALTAR BOSS GOLEM!";
            events.push_back(ev);
            objectiveText_ = "Kunci Emas siap! Masuk ke gerbang kanan menuju Altar Boss!";
        }
    }

    // For Stages 1-4: either player walking into the open Temple Exit Gate completes the stage!
    if (stage_ != StageId::BossAltar && exitOpen_ && !stageCleared_) {
        if (DistXZ(players_[0].pos, exitPos_) <= 2.3f || DistXZ(players_[1].pos, exitPos_) <= 2.3f) {
            stageCleared_ = true;
            AdventureEvent ev;
            ev.sfx = AdventureSfx::StageClear;
            ev.pos = exitPos_;
            ev.banner = std::string(GetStageName(stage_)) + " SELESAI!!";
            events.push_back(ev);
        }
    }
}

} // namespace trp::adventure
