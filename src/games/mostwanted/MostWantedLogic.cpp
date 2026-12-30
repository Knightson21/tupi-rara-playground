#include "games/mostwanted/MostWantedLogic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace mostwanted {

namespace {

float VecLen(Vector2 v) {
    return std::sqrt(v.x * v.x + v.y * v.y);
}

Vector2 VecNormalize(Vector2 v) {
    float len = VecLen(v);
    if (len < 0.0001f) return {0.0f, 0.0f};
    return {v.x / len, v.y / len};
}

float VecDistSq(Vector2 a, Vector2 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

float DurationForWave(int wave) {
    return std::min(38.0f, 18.0f + static_cast<float>(wave - 1) * 3.0f);
}

const std::array<WeaponProfile, WEAPON_COUNT> kWeapons = {{
    {
        CowboyWeapon::TwinRevolver,
        "Revolver Kembar",
        "CEPAT & CRIT",
        "Tembakan super cepat! Saat berhenti (Focus), peluru emas menghujani musuh!",
        18.0f, 0.30f, 470.0f, 700.0f, 1, 0.0f, 0, 0.0f, 12.0f,
        3, 5, 4, {255, 206, 62, 255}
    },
    {
        CowboyWeapon::CowboyShotgun,
        "Shotgun Koboi",
        "5 PELURU SEBAR",
        "Menembakkan 5 peluru lebar sekaligus! Dorong mundur kerumunan bandit!",
        11.0f, 0.62f, 360.0f, 610.0f, 5, 0.56f, 0, 0.0f, 24.0f,
        5, 3, 2, {246, 128, 62, 255}
    },
    {
        CowboyWeapon::DynamiteToss,
        "Dinamit Lontar",
        "LEDAKAN AREA",
        "Melempar dinamit meledak luas + jejak api pembakar kerumunan Sheriff!",
        28.0f, 0.72f, 430.0f, 480.0f, 1, 0.0f, 0, 88.0f, 22.0f,
        5, 2, 3, {244, 76, 84, 255}
    },
    {
        CowboyWeapon::FrontierBow,
        "Busur Barat",
        "TEMBUS 3 MUSUH",
        "Panah koboi tajam menembus barisan musuh dengan jangkauan terjauh!",
        25.0f, 0.44f, 580.0f, 780.0f, 1, 0.0f, 3, 0.0f, 14.0f,
        4, 4, 5, {86, 224, 152, 255}
    }
}};

const std::array<RelicProfile, RELIC_COUNT> kRelics = {{
    {RelicType::Ricochet,       "Peluru Pantul",    "+2 Pantulan",          "Peluru memantul otomatis ke 2 musuh terdekat!",            {92, 220, 255, 255}},
    {RelicType::Multishot,      "Tembakan Ganda",   "+1 Peluru",            "Menambah +1 proyektil ekstra di setiap tembakan!",         {255, 206, 64, 255}},
    {RelicType::ExplosiveCrit,  "Crit Dinamit",     "Crit Meledak!",        "Setiap Critical Hit memicu ledakan dinamit 88px!",         {248, 92, 72, 255}},
    {RelicType::FireDash,       "Jejak Api Dash",   "Api & Dorong Dash",    "Dash meninggalkan kobaran api & dorong musuh sekitar!",    {255, 134, 48, 255}},
    {RelicType::VampireFangs,   "Lencana Vampir",   "+3 HP / Kill",         "Setiap musuh tumbang memulihkan +3 HP!",                   {236, 78, 136, 255}},
    {RelicType::AutoTurret,     "Menara Koboi",     "Turret Otomatis",      "Turret tembaga mini ikut menembak musuh di sekitarmu!",    {194, 158, 92, 255}},
    {RelicType::LuckyDice,      "Dadu Buronan",     "+12% Crit & +40% $",   "Naikkan Crit Chance +12% dan Emas & Bounty +40%!",         {112, 238, 128, 255}},
    {RelicType::ChainZap,       "Petir Gurun",      "Sambaran 2 Musuh",     "Tembakan memicu kilat berantai ke 2 musuh terdekat!",      {132, 186, 255, 255}},
    {RelicType::GiantBullets,   "Peluru Raksasa",   "+38% DMG & Ukuran",    "Peluru jauh lebih besar dan +38% Damage murni!",           {252, 158, 56, 255}},
    {RelicType::QuickdrawBoots, "Sepatu Kilat",     "+15% SPD & +22% Focus","Lari lebih lincah dan Focus Rapid-Fire makin ngebut!",     {188, 126, 255, 255}}
}};

const std::array<MetaUpgradeProfile, META_UPGRADE_COUNT> kMetaUpgrades = {{
    {MetaUpgradeId::GoldBullets,  "Peluru Emas",     "+18% Damage / Lv",             40,  {255, 198, 56, 255}},
    {MetaUpgradeId::QuickTrigger, "Pelatuk Kilat",   "+14% Fire Rate / Lv",          45,  {246, 132, 62, 255}},
    {MetaUpgradeId::Sharpshooter, "Bidik Jitu",      "+6% Crit & +20% Crit DMG/Lv",  50,  {244, 78, 96, 255}},
    {MetaUpgradeId::CowboyVest,   "Rompi Koboi",     "+22 HP & +0.9 HP/s / Lv",      40,  {86, 218, 136, 255}},
    {MetaUpgradeId::SpurBoots,    "Sepatu Kuda",     "+7% Speed & -8% Dash CD / Lv", 45,  {92, 198, 255, 255}},
    {MetaUpgradeId::GoldMagnet,   "Magnet Emas",     "+38px Jarak Sedot / Lv",       35,  {196, 128, 255, 255}},
    {MetaUpgradeId::WantedPoster, "Poster Buronan",  "+35% Emas & Bounty $ / Lv",    60,  {255, 220, 74, 255}},
    {MetaUpgradeId::RelicSatchel, "Kantong Relic",   "Bonus Relic Awal (Lv 3/6/9)!", 75,  {255, 148, 198, 255}}
}};

} // namespace

const WeaponProfile& GetWeaponProfile(CowboyWeapon type) {
    int idx = std::clamp(static_cast<int>(type), 0, WEAPON_COUNT - 1);
    return kWeapons[static_cast<size_t>(idx)];
}

const RelicProfile& GetRelicProfile(RelicType type) {
    int idx = std::clamp(static_cast<int>(type), 0, RELIC_COUNT - 1);
    return kRelics[static_cast<size_t>(idx)];
}

const MetaUpgradeProfile& GetMetaUpgradeProfile(MetaUpgradeId id) {
    int idx = std::clamp(static_cast<int>(id), 0, META_UPGRADE_COUNT - 1);
    return kMetaUpgrades[static_cast<size_t>(idx)];
}

long long GetMetaUpgradeCost(MetaUpgradeId id, int currentLevel) {
    if (currentLevel >= META_MAX_LEVEL) return 0;
    const auto& prof = GetMetaUpgradeProfile(id);
    double scaled = static_cast<double>(prof.baseCost) * std::pow(1.58, static_cast<double>(std::max(0, currentLevel)));
    return static_cast<long long>(std::llround(scaled / 5.0) * 5LL);
}

const char* GetBossDisplayName(BossKind kind) {
    switch (kind) {
        case BossKind::KaptenKaktus:   return "KAPTEN KAKTUS";
        case BossKind::DinamitBill:    return "DINAMIT BILL";
        case BossKind::SheriffBanteng: return "SHERIFF BANTENG BESI";
    }
    return "SHERIFF BURONAN";
}

std::string FormatMoney(long long amount) {
    if (amount >= 1000000000LL) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "$%.2fB", static_cast<double>(amount) / 1e9);
        return buf;
    }
    if (amount >= 1000000LL) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "$%.2fM", static_cast<double>(amount) / 1e6);
        return buf;
    }
    std::string raw = std::to_string(std::max(0LL, amount));
    std::string out;
    int len = static_cast<int>(raw.size());
    for (int i = 0; i < len; ++i) {
        if (i > 0 && (len - i) % 3 == 0) out.push_back(',');
        out.push_back(raw[static_cast<size_t>(i)]);
    }
    return "$" + out;
}

MostWantedSimulation::MostWantedSimulation(uint32_t rngSeed) {
    ResetToSaloonLobby(rngSeed);
}

uint32_t MostWantedSimulation::NextRand() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = (x == 0u) ? 0xB0077E57u : x;
    return rngState_;
}

void MostWantedSimulation::ApplyMetaUpgrades(const std::array<int, META_UPGRADE_COUNT>& metaLevels) {
    for (int i = 0; i < META_UPGRADE_COUNT; ++i) {
        metaLevels_[static_cast<size_t>(i)] = std::clamp(metaLevels[static_cast<size_t>(i)], 0, META_MAX_LEVEL);
    }
}

void MostWantedSimulation::InitHeroStats(OutlawHero& hero, CowboyWeapon weapon) {
    PlayerId savedId = hero.id;
    int savedCursor = hero.weaponCursor;
    hero = OutlawHero{};
    hero.id = savedId;
    hero.weapon = weapon;
    hero.weaponCursor = savedCursor;

    const int lvDmg   = metaLevels_[static_cast<size_t>(MetaUpgradeId::GoldBullets)];
    const int lvRate  = metaLevels_[static_cast<size_t>(MetaUpgradeId::QuickTrigger)];
    const int lvCrit  = metaLevels_[static_cast<size_t>(MetaUpgradeId::Sharpshooter)];
    const int lvVest  = metaLevels_[static_cast<size_t>(MetaUpgradeId::CowboyVest)];
    const int lvBoot  = metaLevels_[static_cast<size_t>(MetaUpgradeId::SpurBoots)];
    const int lvMag   = metaLevels_[static_cast<size_t>(MetaUpgradeId::GoldMagnet)];
    const int lvPost  = metaLevels_[static_cast<size_t>(MetaUpgradeId::WantedPoster)];
    const int lvRelic = metaLevels_[static_cast<size_t>(MetaUpgradeId::RelicSatchel)];

    hero.maxHp = PLAYER_BASE_MAX_HP + static_cast<float>(lvVest) * 22.0f;
    hero.hp = hero.maxHp;
    hero.hpRegen = static_cast<float>(lvVest) * 0.9f;
    hero.damageMult = 1.0f + static_cast<float>(lvDmg) * 0.18f;
    hero.fireRateMult = 1.0f + static_cast<float>(lvRate) * 0.14f;
    hero.critChance = std::min(0.85f, 0.10f + static_cast<float>(lvCrit) * 0.06f);
    hero.critDamageMult = 1.85f + static_cast<float>(lvCrit) * 0.20f;
    hero.moveSpeed = PLAYER_BASE_SPEED * (1.0f + static_cast<float>(lvBoot) * 0.07f);
    hero.dashCooldownMax = std::max(0.65f, DASH_BASE_COOLDOWN * std::pow(0.92f, static_cast<float>(lvBoot)));
    hero.magnetRadius = PLAYER_BASE_MAGNET + static_cast<float>(lvMag) * 38.0f;
    hero.goldMult = 1.0f + static_cast<float>(lvPost) * 0.35f;

    // Relic Satchel permanent upgrade grants free starting relics at Lv 3, Lv 6, and Lv 9!
    int bonusStartRelics = lvRelic / 3;
    for (int r = 0; r < bonusStartRelics; ++r) {
        RelicType picked = static_cast<RelicType>(NextRand() % RELIC_COUNT);
        ApplyRelicToHero(hero, picked);
    }
}

void MostWantedSimulation::ResetToSaloonLobby(uint32_t rngSeed,
                                              const std::array<int, META_UPGRADE_COUNT>& metaLevels) {
    rngState_ = (rngSeed == 0u) ? 0xB0077E57u : rngSeed;
    ApplyMetaUpgrades(metaLevels);

    phase_ = MatchPhase::SaloonLobby;
    currentWave_ = 1;
    endlessMode_ = false;
    bossSpawnedThisWave_ = false;
    waveDuration_ = DurationForWave(1);
    waveTimeRemaining_ = waveDuration_;
    totalElapsedTime_ = 0.0f;

    runGoldEarned_ = 0;
    runBounty_ = 500;
    teamLevel_ = 1;
    teamExp_ = 0;
    expToNextLevel_ = 10;
    totalKills_ = 0;
    pendingDrafts_ = 0;
    highNoonMeter_ = 0.0f;
    highNoonTimer_ = 0.0f;
    buddyLinkActive_ = false;
    spawnTimer_ = 0.65f;
    autoSpawnEnabled_ = true;
    nextEnemyId_ = 1;

    enemies_.clear();
    playerBullets_.clear();
    enemyBullets_.clear();
    dynamiteHazards_.clear();
    firePools_.clear();
    pickups_.clear();
    lightningArcs_.clear();
    frameEvents_.clear();

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        heroes_[i].id = static_cast<PlayerId>(i);
        heroes_[i].weaponCursor = (i == 0) ? 0 : 1;
        InitHeroStats(heroes_[i], static_cast<CowboyWeapon>(heroes_[i].weaponCursor));
        heroes_[i].lobbyReady = false;
    }
    heroes_[0].pos = {540.0f, 380.0f};
    heroes_[0].facing = {-1.0f, 0.0f};
    heroes_[1].pos = {740.0f, 380.0f};
    heroes_[1].facing = {1.0f, 0.0f};
}

void MostWantedSimulation::Reset(uint32_t rngSeed,
                                 CowboyWeapon p1Weapon,
                                 CowboyWeapon p2Weapon,
                                 const std::array<int, META_UPGRADE_COUNT>& metaLevels) {
    ResetToSaloonLobby(rngSeed, metaLevels);
    heroes_[0].weaponCursor = static_cast<int>(p1Weapon);
    heroes_[1].weaponCursor = static_cast<int>(p2Weapon);
    StartRunFromLobby();
}

void MostWantedSimulation::StartRunFromLobby() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        CowboyWeapon chosen = static_cast<CowboyWeapon>(std::clamp(heroes_[i].weaponCursor, 0, WEAPON_COUNT - 1));
        InitHeroStats(heroes_[i], chosen);
        heroes_[i].lobbyReady = true;
    }
    heroes_[0].pos = {555.0f, 378.0f};
    heroes_[1].pos = {725.0f, 378.0f};
    runGoldEarned_ = 0;
    runBounty_ = 500 + static_cast<long long>(metaLevels_[static_cast<size_t>(MetaUpgradeId::WantedPoster)]) * 250LL;
    InitWave(1);
}

void MostWantedSimulation::ContinueEndlessMode() {
    endlessMode_ = true;
    InitWave(currentWave_ + 1);
}

void MostWantedSimulation::JumpToWave(int wave) {
    currentWave_ = std::max(1, wave);
    InitWave(currentWave_);
}

void MostWantedSimulation::SetHighNoonMeter(float val) {
    highNoonMeter_ = std::clamp(val, 0.0f, HIGH_NOON_MAX);
}

void MostWantedSimulation::InitWave(int wave) {
    currentWave_ = std::max(1, wave);
    phase_ = MatchPhase::Playing;
    waveDuration_ = DurationForWave(currentWave_);
    waveTimeRemaining_ = waveDuration_;
    bossSpawnedThisWave_ = false;
    spawnTimer_ = 0.55f;

    enemyBullets_.clear();
    dynamiteHazards_.clear();

    // Revive downed teammate & refresh partial HP on new wave
    for (auto& h : heroes_) {
        if (h.downed) {
            h.downed = false;
            h.reviveProgress = 0.0f;
            h.hp = h.maxHp * 0.65f;
        } else {
            h.hp = std::min(h.maxHp, h.hp + h.maxHp * 0.25f);
        }
        h.invulnTimer = 1.2f;
    }

    // Spawn iconic Wanted Poster Bosses on Wave 3, Wave 5, Wave 7, and every 2 waves in Endless!
    bool isBossWave = (currentWave_ == 3 || currentWave_ == 5 || currentWave_ == TARGET_WAVES ||
                       (endlessMode_ && currentWave_ % 2 == 1));
    if (isBossWave) {
        bossSpawnedThisWave_ = true;
        BossKind bk = BossKind::KaptenKaktus;
        if (currentWave_ == 5) bk = BossKind::DinamitBill;
        else if (currentWave_ >= TARGET_WAVES) bk = static_cast<BossKind>((currentWave_ == TARGET_WAVES) ? 2 : (currentWave_ % 3));
        Vector2 bPos{SCREEN_WIDTH * 0.78f, 345.0f};
        SpawnEnemyDirect(EnemyType::Boss, bPos, bk);

        SimEvent ev;
        ev.type = SimEventType::BossSpawned;
        ev.pos = bPos;
        ev.enemyType = EnemyType::Boss;
        ev.bossKind = bk;
        ev.value = currentWave_;
        frameEvents_.push_back(ev);
    }
}

void MostWantedSimulation::ApplyRelicToHero(OutlawHero& hero, RelicType relic) {
    int idx = std::clamp(static_cast<int>(relic), 0, RELIC_COUNT - 1);
    hero.relicStacks[static_cast<size_t>(idx)]++;
    hero.totalRelics++;

    switch (relic) {
        case RelicType::LuckyDice:
            hero.critChance = std::min(0.95f, hero.critChance + 0.12f);
            hero.goldMult += 0.40f;
            break;
        case RelicType::GiantBullets:
            hero.damageMult *= 1.38f;
            hero.bulletSizeMult = std::min(2.4f, hero.bulletSizeMult + 0.25f);
            break;
        case RelicType::QuickdrawBoots:
            hero.moveSpeed = std::min(430.0f, hero.moveSpeed * 1.15f);
            hero.focusFireRateBonus += 0.22f;
            break;
        case RelicType::VampireFangs:
            hero.maxHp += 10.0f;
            if (!hero.downed) hero.hp = std::min(hero.maxHp, hero.hp + 15.0f);
            break;
        default:
            break;
    }
}

void MostWantedSimulation::RollDraftForHero(OutlawHero& hero) {
    hero.draftPicked = false;
    hero.draftCursor = 1;
    std::array<int, RELIC_COUNT> pool{};
    for (int i = 0; i < RELIC_COUNT; ++i) pool[static_cast<size_t>(i)] = i;
    // Partial Fisher-Yates shuffle for 3 distinct choices
    for (int i = 0; i < DRAFT_CHOICE_COUNT; ++i) {
        int swapIdx = i + static_cast<int>(NextRand() % static_cast<uint32_t>(RELIC_COUNT - i));
        std::swap(pool[static_cast<size_t>(i)], pool[static_cast<size_t>(swapIdx)]);
        hero.draftChoices[static_cast<size_t>(i)] = static_cast<RelicType>(pool[static_cast<size_t>(i)]);
    }
}

void MostWantedSimulation::OpenRelicDraft() {
    phase_ = MatchPhase::LevelUpDraft;
    for (auto& h : heroes_) {
        RollDraftForHero(h);
    }
}

void MostWantedSimulation::OpenDraftForShowcase() {
    OpenRelicDraft();
}

bool MostWantedSimulation::PickDraftChoice(PlayerId id, int choiceIdx) {
    if (phase_ != MatchPhase::LevelUpDraft || choiceIdx < 0 || choiceIdx >= DRAFT_CHOICE_COUNT) return false;
    auto& h = GetHeroMutable(id);
    if (h.draftPicked) return false;

    RelicType chosen = h.draftChoices[static_cast<size_t>(choiceIdx)];
    ApplyRelicToHero(h, chosen);
    h.draftCursor = choiceIdx;
    h.draftPicked = true;

    SimEvent ev;
    ev.type = SimEventType::RelicPicked;
    ev.pos = h.pos;
    ev.actor = id;
    ev.value = static_cast<int>(chosen);
    frameEvents_.push_back(ev);

    if (heroes_[0].draftPicked && heroes_[1].draftPicked) {
        if (pendingDrafts_ > 0) {
            pendingDrafts_--;
            OpenRelicDraft();
        } else {
            phase_ = MatchPhase::Playing;
        }
    }
    return true;
}

const OutlawHero& MostWantedSimulation::GetHero(PlayerId id) const {
    return heroes_[static_cast<int>(id)];
}

OutlawHero& MostWantedSimulation::GetHeroMutable(PlayerId id) {
    return heroes_[static_cast<int>(id)];
}

const EnemyEntity* MostWantedSimulation::GetActiveBoss() const {
    for (const auto& e : enemies_) {
        if (e.type == EnemyType::Boss) return &e;
    }
    return nullptr;
}

int MostWantedSimulation::SpawnEnemyDirect(EnemyType type, Vector2 pos, BossKind bossKind) {
    EnemyEntity e;
    e.id = nextEnemyId_++;
    e.type = type;
    e.bossKind = bossKind;
    e.pos = pos;
    e.animPhase = static_cast<float>(NextRand() % 628) * 0.01f;

    float waveScale = 1.0f + static_cast<float>(currentWave_ - 1) * 0.32f;
    if (endlessMode_) {
        waveScale *= std::pow(1.22f, static_cast<float>(std::max(0, currentWave_ - TARGET_WAVES)));
    }

    switch (type) {
        case EnemyType::Bandit:
            e.radius = 15.0f;
            e.maxHp = 26.0f * waveScale;
            e.speed = 112.0f + currentWave_ * 4.0f;
            e.contactDamage = 11.0f;
            e.goldValue = 4 + currentWave_;
            e.bountyValue = 120 + currentWave_ * 45LL;
            break;
        case EnemyType::Gunslinger:
            e.radius = 17.0f;
            e.maxHp = 38.0f * waveScale;
            e.speed = 84.0f;
            e.contactDamage = 12.0f;
            e.shootCooldown = 1.5f;
            e.goldValue = 7 + currentWave_ * 2;
            e.bountyValue = 250 + currentWave_ * 80LL;
            break;
        case EnemyType::Bomber:
            e.radius = 18.0f;
            e.maxHp = 44.0f * waveScale;
            e.speed = 76.0f;
            e.contactDamage = 14.0f;
            e.shootCooldown = 2.2f;
            e.goldValue = 9 + currentWave_ * 2;
            e.bountyValue = 320 + currentWave_ * 95LL;
            break;
        case EnemyType::Marshal:
            e.radius = 23.0f;
            e.maxHp = 145.0f * waveScale;
            e.speed = 72.0f;
            e.contactDamage = 20.0f;
            e.shootCooldown = 2.0f;
            e.goldValue = 24 + currentWave_ * 6;
            e.bountyValue = 1200 + currentWave_ * 350LL;
            break;
        case EnemyType::Boss:
            e.radius = 38.0f;
            e.maxHp = (bossKind == BossKind::SheriffBanteng ? 920.0f : (bossKind == BossKind::DinamitBill ? 640.0f : 440.0f)) * waveScale;
            e.speed = 68.0f;
            e.contactDamage = 26.0f;
            e.shootCooldown = 1.5f;
            e.specialTimer = 3.2f;
            e.goldValue = 90 + currentWave_ * 25;
            e.bountyValue = (bossKind == BossKind::SheriffBanteng ? 25000LL : (bossKind == BossKind::DinamitBill ? 12000LL : 5000LL));
            break;
    }
    e.hp = e.maxHp;
    enemies_.push_back(e);
    return e.id;
}

void MostWantedSimulation::SpawnPickupDirect(BountyPickup::Kind kind, Vector2 pos, long long value) {
    BountyPickup pk;
    pk.kind = kind;
    pk.pos = pos;
    pk.value = value;
    pickups_.push_back(pk);
}

void MostWantedSimulation::SpawnEnemyAtEdge(EnemyType type) {
    int edge = static_cast<int>(NextRand() % 4);
    Vector2 pos{640.0f, 360.0f};
    if (edge == 0) {
        pos = {ARENA_LEFT + 22.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(ARENA_RIGHT - ARENA_LEFT - 44.0f)), ARENA_TOP + 18.0f};
    } else if (edge == 1) {
        pos = {ARENA_LEFT + 22.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(ARENA_RIGHT - ARENA_LEFT - 44.0f)), ARENA_BOTTOM - 18.0f};
    } else if (edge == 2) {
        pos = {ARENA_LEFT + 18.0f, ARENA_TOP + 22.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(ARENA_BOTTOM - ARENA_TOP - 44.0f))};
    } else {
        pos = {ARENA_RIGHT - 18.0f, ARENA_TOP + 22.0f + static_cast<float>(NextRand() % static_cast<uint32_t>(ARENA_BOTTOM - ARENA_TOP - 44.0f))};
    }
    SpawnEnemyDirect(type, pos);
}

void MostWantedSimulation::Update(float dt, const OutlawCommand& p1Cmd, const OutlawCommand& p2Cmd) {
    frameEvents_.clear();
    std::array<OutlawCommand, PLAYER_COUNT> cmds = {p1Cmd, p2Cmd};

    if (phase_ == MatchPhase::SaloonLobby) {
        UpdateLobby(cmds);
    } else if (phase_ == MatchPhase::Playing) {
        UpdatePlaying(dt, cmds);
    } else if (phase_ == MatchPhase::LevelUpDraft) {
        UpdateDraft(cmds);
    }
}

void MostWantedSimulation::UpdateLobby(const std::array<OutlawCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[i];
        const auto& c = cmds[i];
        if (!h.lobbyReady) {
            if (c.leftPressed)  h.weaponCursor = (h.weaponCursor + WEAPON_COUNT - 1) % WEAPON_COUNT;
            if (c.rightPressed) h.weaponCursor = (h.weaponCursor + 1) % WEAPON_COUNT;
            if (c.confirmPressed) h.lobbyReady = true;
        } else if (c.cancelPressed) {
            h.lobbyReady = false;
        }
    }
    if (heroes_[0].lobbyReady && heroes_[1].lobbyReady) {
        StartRunFromLobby();
    }
}

void MostWantedSimulation::UpdateDraft(const std::array<OutlawCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[i];
        const auto& c = cmds[i];
        if (h.draftPicked) continue;
        if (c.leftPressed || c.upPressed)    h.draftCursor = (h.draftCursor + DRAFT_CHOICE_COUNT - 1) % DRAFT_CHOICE_COUNT;
        if (c.rightPressed || c.downPressed) h.draftCursor = (h.draftCursor + 1) % DRAFT_CHOICE_COUNT;
        if (c.confirmPressed) {
            PickDraftChoice(static_cast<PlayerId>(i), h.draftCursor);
            if (phase_ != MatchPhase::LevelUpDraft) return;
        }
    }
}

void MostWantedSimulation::UpdatePlaying(float dt, const std::array<OutlawCommand, PLAYER_COUNT>& cmds) {
    totalElapsedTime_ += dt;
    float enemyDt = dt * GetEnemyTimeScale();
    waveTimeRemaining_ = std::max(0.0f, waveTimeRemaining_ - enemyDt);

    if (highNoonTimer_ > 0.0f) {
        highNoonTimer_ = std::max(0.0f, highNoonTimer_ - dt);
    }

    // Decay lightning visual arcs
    for (auto& arc : lightningArcs_) arc.life -= dt;
    lightningArcs_.erase(
        std::remove_if(lightningArcs_.begin(), lightningArcs_.end(),
                       [](const LightningArc& a) { return a.life <= 0.0f; }),
        lightningArcs_.end());

    // 2P Buddy Link synergy (<= 240px apart -> +15% Fire Rate + charges HIGH NOON!)
    buddyLinkActive_ = (!heroes_[0].downed && !heroes_[1].downed &&
                        VecDistSq(heroes_[0].pos, heroes_[1].pos) <= BUDDY_LINK_RADIUS * BUDDY_LINK_RADIUS);
    if (buddyLinkActive_ && highNoonTimer_ <= 0.0f) {
        highNoonMeter_ = std::min(HIGH_NOON_MAX, highNoonMeter_ + dt * 4.2f);
    }

    // Trigger 2P HIGH NOON SHOWDOWN when meter == 100% and either player presses Action 2!
    if (IsHighNoonReady()) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            if (cmds[i].specialPressed) {
                TriggerHighNoon(static_cast<PlayerId>(i));
                break;
            }
        }
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        UpdateHero(heroes_[i], cmds[i], dt);
    }

    UpdateRevives(dt, cmds);

    if (autoSpawnEnabled_) {
        UpdateWaveSpawner(enemyDt);
    }

    UpdateEnemies(enemyDt);
    UpdatePlayerBullets(dt);
    UpdateEnemyBullets(enemyDt);
    UpdateDynamiteAndFire(enemyDt);
    UpdatePickups(dt);

    // Check Defeat (both outlaws downed simultaneously)
    if (heroes_[0].downed && heroes_[1].downed) {
        phase_ = MatchPhase::Defeat;
        return;
    }

    // If a Level-Up or Chest Draft opened during pickup update, pause wave clear check cleanly
    if (phase_ != MatchPhase::Playing) return;

    // Check Wave Completion (Timer expires on regular wave, OR Boss defeated on Boss wave!)
    bool bossDefeatedNow = bossSpawnedThisWave_ && (GetActiveBoss() == nullptr);
    bool waveFinished = bossSpawnedThisWave_
        ? bossDefeatedNow
        : (waveTimeRemaining_ <= 0.0f);

    if (waveFinished) {
        SimEvent ev;
        ev.type = SimEventType::WaveCleared;
        ev.pos = {SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.5f};
        ev.value = currentWave_;
        frameEvents_.push_back(ev);

        if (currentWave_ == TARGET_WAVES && !endlessMode_) {
            // Grand Bounty Jackpot for taking down Sheriff Banteng Besi!
            long long jackpot = static_cast<long long>(std::llround(250.0f * (0.5f * (heroes_[0].goldMult + heroes_[1].goldMult))));
            runGoldEarned_ += jackpot;
            runBounty_ += 50000LL;
            phase_ = MatchPhase::Victory;
        } else {
            InitWave(currentWave_ + 1);
            // Reward a fresh Relic Draft on clearing a Boss wave!
            if (bossDefeatedNow) {
                OpenRelicDraft();
            }
        }
    }
}

void MostWantedSimulation::TriggerHighNoon(PlayerId actor) {
    if (!IsHighNoonReady()) return;
    highNoonMeter_ = 0.0f;
    highNoonTimer_ = HIGH_NOON_DURATION;

    for (auto& h : heroes_) {
        if (!h.downed) {
            h.hp = std::min(h.maxHp, h.hp + 25.0f);
            h.invulnTimer = std::max(h.invulnTimer, 1.0f);
            h.fireCooldown = 0.0f;
        }
    }

    // Clear closest enemy bullets immediately so High Noon feels heroic & clutch!
    enemyBullets_.clear();

    SimEvent ev;
    ev.type = SimEventType::HighNoonTriggered;
    ev.pos = {(heroes_[0].pos.x + heroes_[1].pos.x) * 0.5f, (heroes_[0].pos.y + heroes_[1].pos.y) * 0.5f};
    ev.actor = actor;
    frameEvents_.push_back(ev);
}

void MostWantedSimulation::UpdateHero(OutlawHero& hero, const OutlawCommand& cmd, float dt) {
    hero.hurtFlash = std::max(0.0f, hero.hurtFlash - dt * 3.2f);
    hero.invulnTimer = std::max(0.0f, hero.invulnTimer - dt);
    hero.dashCooldown = std::max(0.0f, hero.dashCooldown - dt);
    hero.muzzleFlash = std::max(0.0f, hero.muzzleFlash - dt * 8.0f);

    if (hero.downed) {
        hero.isMoving = false;
        hero.isFocused = false;
        hero.focusRamp = 0.0f;
        hero.dashTimer = 0.0f;
        return;
    }

    // Passive HP Regen from Cowboy Vest Saloon upgrade!
    if (hero.hpRegen > 0.0f && hero.hp < hero.maxHp) {
        hero.hp = std::min(hero.maxHp, hero.hp + hero.hpRegen * dt);
    }

    // Action 1: Invulnerable Cowboy Dash!
    if (cmd.dashPressed && hero.dashCooldown <= 0.0f && hero.dashTimer <= 0.0f) {
        Vector2 dir = VecNormalize(cmd.move);
        if (VecLen(dir) < 0.1f) {
            dir = VecNormalize(hero.facing);
            if (VecLen(dir) < 0.1f) dir = {1.0f, 0.0f};
        }
        hero.dashDir = dir;
        hero.dashTimer = DASH_DURATION;
        hero.dashCooldown = hero.dashCooldownMax;
        hero.invulnTimer = std::max(hero.invulnTimer, DASH_DURATION + 0.12f);

        // FireDash relic leaves burning trail & pushes nearby enemies away!
        int fireStacks = hero.relicStacks[static_cast<size_t>(RelicType::FireDash)];
        if (fireStacks > 0) {
            FirePool fp;
            fp.pos = hero.pos;
            fp.radius = 44.0f + fireStacks * 8.0f;
            fp.dps = (26.0f + fireStacks * 18.0f) * hero.damageMult;
            fp.life = 2.6f;
            fp.owner = hero.id;
            firePools_.push_back(fp);
            for (auto& e : enemies_) {
                if (VecDistSq(e.pos, hero.pos) <= 95.0f * 95.0f) {
                    Vector2 away = VecNormalize({e.pos.x - hero.pos.x, e.pos.y - hero.pos.y});
                    DamageEnemy(e, 18.0f * fireStacks * hero.damageMult, hero.id, false, away, 65.0f, false);
                }
            }
        }

        SimEvent ev;
        ev.type = SimEventType::PlayerDashed;
        ev.pos = hero.pos;
        ev.actor = hero.id;
        frameEvents_.push_back(ev);
    }

    if (hero.dashTimer > 0.0f) {
        hero.dashTimer = std::max(0.0f, hero.dashTimer - dt);
        hero.pos.x += hero.dashDir.x * DASH_SPEED * dt;
        hero.pos.y += hero.dashDir.y * DASH_SPEED * dt;
        hero.isMoving = true;
        hero.walkPhase += dt * 2.6f;
    } else {
        float mag = VecLen(cmd.move);
        hero.isMoving = (mag > 0.10f);
        if (hero.isMoving) {
            hero.pos.x += cmd.move.x * hero.moveSpeed * dt;
            hero.pos.y += cmd.move.y * hero.moveSpeed * dt;
            hero.facing = {cmd.move.x / mag, cmd.move.y / mag};
            hero.walkPhase += dt * (0.85f + 0.5f * mag);
        } else {
            hero.walkPhase += dt * 0.5f;
        }
    }

    hero.pos.x = std::clamp(hero.pos.x, ARENA_LEFT + PLAYER_RADIUS, ARENA_RIGHT - PLAYER_RADIUS);
    hero.pos.y = std::clamp(hero.pos.y, ARENA_TOP + PLAYER_RADIUS, ARENA_BOTTOM - PLAYER_RADIUS);

    // Hybrid Bounty-of-One FOCUS RAPID-FIRE MODE!
    // Auto-shoots while moving, AND standing still snaps into 2.2x Rapid-Fire + +25% Crit!
    hero.isFocused = (!hero.isMoving && hero.dashTimer <= 0.0f);
    float targetRamp = (hero.isFocused || IsHighNoonActive()) ? 1.0f : 0.0f;
    hero.focusRamp += (targetRamp - hero.focusRamp) * std::min(1.0f, dt * 10.0f);

    // Find nearest enemy inside weapon range
    const auto& prof = GetWeaponProfile(hero.weapon);
    float effRange = IsHighNoonActive() ? 980.0f : prof.range;
    const EnemyEntity* nearest = nullptr;
    float bestDistSq = effRange * effRange;
    for (const auto& e : enemies_) {
        float dSq = VecDistSq(hero.pos, e.pos);
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            nearest = &e;
        }
    }

    hero.fireCooldown = std::max(0.0f, hero.fireCooldown - dt);
    if (nearest) {
        hero.aimAngle = std::atan2(nearest->pos.y - hero.pos.y, nearest->pos.x - hero.pos.x);
        if (hero.fireCooldown <= 0.0f) {
            FireHeroWeapon(hero, *nearest);
        }
    } else {
        hero.aimAngle = std::atan2(hero.facing.y, hero.facing.x);
    }

    // AutoTurret Relic: orbiting brass cowboy turret fires independent rapid shots!
    int turretStacks = hero.relicStacks[static_cast<size_t>(RelicType::AutoTurret)];
    if (turretStacks > 0 && nearest) {
        hero.turretCooldown = std::max(0.0f, hero.turretCooldown - dt);
        if (hero.turretCooldown <= 0.0f) {
            hero.turretCooldown = std::max(0.14f, 0.58f / (1.0f + 0.35f * static_cast<float>(turretStacks - 1)));
            Vector2 tPos{hero.pos.x + std::cos(totalElapsedTime_ * 2.4f) * 32.0f,
                         hero.pos.y - 12.0f + std::sin(totalElapsedTime_ * 2.4f) * 24.0f};
            Vector2 dir = VecNormalize({nearest->pos.x - tPos.x, nearest->pos.y - tPos.y});
            PlayerBullet b;
            b.owner = hero.id;
            b.weapon = CowboyWeapon::TwinRevolver;
            b.pos = tPos;
            b.vel = {dir.x * 680.0f, dir.y * 680.0f};
            b.radius = 5.5f * hero.bulletSizeMult;
            b.damage = (14.0f + turretStacks * 7.0f) * hero.damageMult;
            b.knockback = 8.0f;
            b.life = 0.95f;
            b.bounceLeft = hero.relicStacks[static_cast<size_t>(RelicType::Ricochet)];
            b.color = {255, 224, 112, 255};
            playerBullets_.push_back(b);
        }
    }
}

void MostWantedSimulation::FireHeroWeapon(OutlawHero& hero, const EnemyEntity& target) {
    const auto& prof = GetWeaponProfile(hero.weapon);
    const bool highNoon = IsHighNoonActive();

    float focusMult = highNoon ? 3.0f : (hero.isFocused ? (FOCUS_FIRE_RATE_MULT * hero.focusFireRateBonus) : 1.0f);
    float linkMult  = buddyLinkActive_ ? 1.15f : 1.0f;
    float teamLvlMult = 1.0f + 0.08f * static_cast<float>(teamLevel_ - 1);

    hero.fireCooldown = std::max(0.065f, prof.baseCooldown / (hero.fireRateMult * focusMult * linkMult));
    hero.muzzleFlash = 1.0f;

    float aimAngle = std::atan2(target.pos.y - hero.pos.y, target.pos.x - hero.pos.x);
    hero.aimAngle = aimAngle;

    float effCrit = highNoon ? 1.0f : std::min(0.98f, hero.critChance + (hero.isFocused ? FOCUS_CRIT_BONUS : 0.0f));
    int extraShots = hero.relicStacks[static_cast<size_t>(RelicType::Multishot)];
    int totalPellets = prof.pellets + extraShots;
    float spread = (totalPellets > 1) ? std::max(prof.spreadAngle, 0.16f * static_cast<float>(extraShots)) : 0.0f;

    int bounces = hero.relicStacks[static_cast<size_t>(RelicType::Ricochet)] * 2;
    float baseDmg = prof.baseDamage * hero.damageMult * teamLvlMult;
    if (highNoon) baseDmg *= 1.35f;

    for (int i = 0; i < totalPellets; ++i) {
        float offset = 0.0f;
        if (totalPellets > 1) {
            float u = static_cast<float>(i) / static_cast<float>(totalPellets - 1) - 0.5f;
            offset = u * spread;
        }
        float a = aimAngle + offset;
        bool isCrit = (static_cast<float>(NextRand() % 1000) / 1000.0f) < effCrit;
        float dmg = isCrit ? (baseDmg * hero.critDamageMult) : baseDmg;

        PlayerBullet b;
        b.owner = hero.id;
        b.weapon = hero.weapon;
        b.pos = {hero.pos.x + std::cos(a) * 18.0f, hero.pos.y - 10.0f + std::sin(a) * 18.0f};
        b.vel = {std::cos(a) * prof.projSpeed, std::sin(a) * prof.projSpeed};
        b.radius = (hero.weapon == CowboyWeapon::DynamiteToss ? 8.5f : 6.0f) * hero.bulletSizeMult;
        b.damage = dmg;
        b.knockback = prof.knockback;
        b.life = (prof.range + 90.0f) / std::max(140.0f, prof.projSpeed);
        b.pierceLeft = prof.basePierce;
        b.bounceLeft = bounces;
        b.explosionRadius = prof.explosionRadius;
        b.isCrit = isCrit;
        b.isHighNoon = highNoon;
        b.color = highNoon ? Palette::UI_GOLD : (isCrit ? Color{255, 240, 130, 255} : prof.accentColor);
        playerBullets_.push_back(b);
    }

    // Focus hits also charge High Noon slightly!
    if (hero.isFocused && !highNoon) {
        highNoonMeter_ = std::min(HIGH_NOON_MAX, highNoonMeter_ + 0.65f);
    }

    SimEvent ev;
    ev.type = SimEventType::ShotFired;
    ev.pos = {hero.pos.x, hero.pos.y - 10.0f};
    ev.actor = hero.id;
    frameEvents_.push_back(ev);
}

void MostWantedSimulation::UpdateRevives(float dt, const std::array<OutlawCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        OutlawHero& target = heroes_[i];
        OutlawHero& helper = heroes_[1 - i];
        const OutlawCommand& helperCmd = cmds[1 - i];
        target.beingRevived = false;

        if (!target.downed) {
            target.reviveProgress = 0.0f;
            continue;
        }

        if (!helper.downed && VecDistSq(target.pos, helper.pos) <= REVIVE_RADIUS * REVIVE_RADIUS) {
            target.beingRevived = true;
            float rescueMult = helperCmd.specialHeld ? 1.55f : 1.0f;
            target.reviveProgress += dt * rescueMult;
            if (target.reviveProgress >= REVIVE_DURATION) {
                target.downed = false;
                target.reviveProgress = 0.0f;
                target.beingRevived = false;
                target.hp = target.maxHp * 0.75f;
                target.invulnTimer = 2.2f;
                if (!IsHighNoonActive()) {
                    highNoonMeter_ = std::min(HIGH_NOON_MAX, highNoonMeter_ + 30.0f);
                }
                // Protective knockback burst clears surrounding bandits!
                for (auto& e : enemies_) {
                    Vector2 away{e.pos.x - target.pos.x, e.pos.y - target.pos.y};
                    float d = VecLen(away);
                    if (d < 145.0f) {
                        Vector2 dir = (d > 0.01f) ? Vector2{away.x / d, away.y / d} : Vector2{1.0f, 0.0f};
                        float push = (e.type == EnemyType::Boss) ? 30.0f : 100.0f;
                        e.pos.x = std::clamp(e.pos.x + dir.x * push, ARENA_LEFT + e.radius, ARENA_RIGHT - e.radius);
                        e.pos.y = std::clamp(e.pos.y + dir.y * push, ARENA_TOP + e.radius, ARENA_BOTTOM - e.radius);
                        e.hitFlash = 0.7f;
                    }
                }
                SimEvent ev;
                ev.type = SimEventType::PlayerRevived;
                ev.pos = target.pos;
                ev.actor = target.id;
                frameEvents_.push_back(ev);
            }
        } else {
            target.reviveProgress = std::max(0.0f, target.reviveProgress - dt * 0.65f);
        }
    }
}

void MostWantedSimulation::UpdateWaveSpawner(float dt) {
    spawnTimer_ -= dt;
    if (spawnTimer_ > 0.0f) return;

    int maxEnemies = std::min(55, 12 + currentWave_ * 5);
    if (static_cast<int>(enemies_.size()) >= maxEnemies) {
        spawnTimer_ = 0.5f;
        return;
    }

    int roll = static_cast<int>(NextRand() % 100);
    EnemyType t = EnemyType::Bandit;
    if (currentWave_ >= 4 && roll < 12) {
        t = EnemyType::Marshal;
    } else if (currentWave_ >= 3 && roll < 30) {
        t = EnemyType::Bomber;
    } else if (currentWave_ >= 2 && roll < 54) {
        t = EnemyType::Gunslinger;
    }

    SpawnEnemyAtEdge(t);
    if (t == EnemyType::Bandit && currentWave_ >= 2) {
        SpawnEnemyAtEdge(EnemyType::Bandit);
    }
    spawnTimer_ = std::max(0.28f, 1.15f - static_cast<float>(currentWave_) * 0.09f);
}

void MostWantedSimulation::UpdateEnemies(float dt) {
    for (auto& e : enemies_) {
        e.hitFlash = std::max(0.0f, e.hitFlash - dt * 5.0f);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.animPhase += dt * 6.5f;

        // Pick nearest living hero
        const OutlawHero* tgt = nullptr;
        float bestDistSq = 1e12f;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            float dSq = VecDistSq(e.pos, h.pos);
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                tgt = &h;
            }
        }
        if (!tgt) continue;

        Vector2 toTgt{tgt->pos.x - e.pos.x, tgt->pos.y - e.pos.y};
        float dist = VecLen(toTgt);
        Vector2 dir = (dist > 0.01f) ? Vector2{toTgt.x / dist, toTgt.y / dist} : Vector2{1.0f, 0.0f};

        // Movement & Wild-West Bullet-Hell Attacks!
        float stopDist = (e.type == EnemyType::Gunslinger || e.type == EnemyType::Bomber) ? 210.0f : 12.0f;
        if (dist > stopDist) {
            e.pos.x += dir.x * e.speed * dt;
            e.pos.y += dir.y * e.speed * dt;
        }
        e.pos.x = std::clamp(e.pos.x, ARENA_LEFT + e.radius, ARENA_RIGHT - e.radius);
        e.pos.y = std::clamp(e.pos.y, ARENA_TOP + e.radius, ARENA_BOTTOM - e.radius);

        // Contact damage
        for (auto& h : heroes_) {
            if (h.downed) continue;
            float hitR = e.radius + PLAYER_RADIUS;
            if (VecDistSq(e.pos, h.pos) <= hitR * hitR && e.attackCooldown <= 0.0f) {
                DamageHero(h, e.contactDamage);
                e.attackCooldown = 0.85f;
            }
        }

        // Ranged Wild-West Enemy Patterns
        if (e.type == EnemyType::Gunslinger) {
            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f) {
                e.shootCooldown = std::max(1.35f, 2.25f - currentWave_ * 0.07f);
                float baseAng = std::atan2(dir.y, dir.x);
                for (int k = -1; k <= 1; ++k) {
                    float a = baseAng + k * 0.24f;
                    EnemyBullet eb;
                    eb.pos = e.pos;
                    eb.vel = {std::cos(a) * 235.0f, std::sin(a) * 235.0f};
                    eb.radius = 6.8f;
                    eb.damage = 11.0f;
                    eb.color = {246, 78, 86, 255};
                    enemyBullets_.push_back(eb);
                }
            }
        } else if (e.type == EnemyType::Bomber) {
            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f) {
                e.shootCooldown = 2.9f;
                DynamiteHazard dyn;
                dyn.pos = {std::clamp(tgt->pos.x, ARENA_LEFT + 50.0f, ARENA_RIGHT - 50.0f),
                           std::clamp(tgt->pos.y, ARENA_TOP + 50.0f, ARENA_BOTTOM - 50.0f)};
                dyn.radius = 58.0f;
                dyn.maxFuse = 1.45f;
                dyn.fuse = dyn.maxFuse;
                dyn.damage = 18.0f;
                dynamiteHazards_.push_back(dyn);
            }
        } else if (e.type == EnemyType::Marshal) {
            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f) {
                e.shootCooldown = 2.3f;
                float baseAng = std::atan2(dir.y, dir.x);
                for (int k = 0; k < 5; ++k) {
                    float a = baseAng + (static_cast<float>(k) - 2.0f) * 0.22f;
                    EnemyBullet eb;
                    eb.pos = e.pos;
                    eb.vel = {std::cos(a) * 220.0f, std::sin(a) * 220.0f};
                    eb.radius = 7.5f;
                    eb.damage = 14.0f;
                    eb.color = {255, 148, 52, 255};
                    enemyBullets_.push_back(eb);
                }
            }
        } else if (e.type == EnemyType::Boss) {
            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f) {
                e.shootCooldown = (e.bossKind == BossKind::SheriffBanteng) ? 1.45f : 1.75f;
                int ringCount = (e.bossKind == BossKind::SheriffBanteng) ? 12 : 8;
                float spinOff = totalElapsedTime_ * 1.15f;
                for (int k = 0; k < ringCount; ++k) {
                    float a = spinOff + static_cast<float>(k) * (2.0f * PI / static_cast<float>(ringCount));
                    EnemyBullet eb;
                    eb.pos = e.pos;
                    eb.vel = {std::cos(a) * 215.0f, std::sin(a) * 215.0f};
                    eb.radius = 8.2f;
                    eb.damage = 15.0f;
                    eb.color = (e.bossKind == BossKind::KaptenKaktus) ? Color{112, 232, 92, 255}
                             : ((e.bossKind == BossKind::DinamitBill) ? Color{255, 122, 46, 255}
                                                                      : Color{248, 66, 98, 255});
                    enemyBullets_.push_back(eb);
                }
            }
            e.specialTimer -= dt;
            if (e.specialTimer <= 0.0f) {
                e.specialTimer = 3.6f;
                if (e.bossKind == BossKind::DinamitBill || e.bossKind == BossKind::SheriffBanteng) {
                    // Drop 2 telegraphed dynamite bombs around players!
                    for (const auto& h : heroes_) {
                        if (h.downed) continue;
                        DynamiteHazard dyn;
                        dyn.pos = {std::clamp(h.pos.x + static_cast<float>(static_cast<int>(NextRand() % 70) - 35), ARENA_LEFT + 55.0f, ARENA_RIGHT - 55.0f),
                                   std::clamp(h.pos.y + static_cast<float>(static_cast<int>(NextRand() % 70) - 35), ARENA_TOP + 55.0f, ARENA_BOTTOM - 55.0f)};
                        dyn.radius = 64.0f;
                        dyn.maxFuse = 1.40f;
                        dyn.fuse = dyn.maxFuse;
                        dyn.damage = 20.0f;
                        dynamiteHazards_.push_back(dyn);
                    }
                }
            }
        }
    }
}

void MostWantedSimulation::DamageEnemy(EnemyEntity& enemy, float dmg, PlayerId attacker, bool isCrit,
                                       Vector2 knockDir, float knockForce, bool allowChain) {
    enemy.hp -= dmg;
    enemy.hitFlash = 1.0f;
    float kbScale = (enemy.type == EnemyType::Boss) ? 0.14f : (enemy.type == EnemyType::Marshal ? 0.45f : 1.0f);
    enemy.pos.x = std::clamp(enemy.pos.x + knockDir.x * knockForce * kbScale, ARENA_LEFT + enemy.radius, ARENA_RIGHT - enemy.radius);
    enemy.pos.y = std::clamp(enemy.pos.y + knockDir.y * knockForce * kbScale, ARENA_TOP + enemy.radius, ARENA_BOTTOM - enemy.radius);

    SimEvent ev;
    ev.type = isCrit ? SimEventType::EnemyCrit : SimEventType::EnemyHit;
    ev.pos = enemy.pos;
    ev.actor = attacker;
    ev.value = static_cast<int>(std::round(dmg));
    frameEvents_.push_back(ev);

    const auto& hero = GetHero(attacker);

    // ExplosiveCrit Relic: Crits detonate in an 88px dynamite shockwave!
    int expCritStacks = hero.relicStacks[static_cast<size_t>(RelicType::ExplosiveCrit)];
    if (allowChain && isCrit && expCritStacks > 0) {
        float blastR = 86.0f + static_cast<float>(expCritStacks - 1) * 14.0f;
        float blastDmg = dmg * (0.45f + 0.20f * static_cast<float>(expCritStacks - 1));
        for (auto& other : enemies_) {
            if (other.id == enemy.id || other.hp <= 0.0f) continue;
            if (VecDistSq(other.pos, enemy.pos) <= (blastR + other.radius) * (blastR + other.radius)) {
                other.hp -= blastDmg;
                other.hitFlash = 1.0f;
            }
        }
        SimEvent boom;
        boom.type = SimEventType::DynamiteExploded;
        boom.pos = enemy.pos;
        boom.actor = attacker;
        boom.value = static_cast<int>(blastR);
        frameEvents_.push_back(boom);
    }

    // ChainZap Relic: arcs desert lightning to 2 nearby enemies!
    int zapStacks = hero.relicStacks[static_cast<size_t>(RelicType::ChainZap)];
    if (allowChain && zapStacks > 0) {
        int arcsLeft = 2 + (zapStacks - 1);
        float zapDmg = dmg * (0.38f + 0.14f * static_cast<float>(zapStacks - 1));
        for (auto& other : enemies_) {
            if (arcsLeft <= 0) break;
            if (other.id == enemy.id || other.hp <= 0.0f) continue;
            if (VecDistSq(other.pos, enemy.pos) <= 175.0f * 175.0f) {
                other.hp -= zapDmg;
                other.hitFlash = 1.0f;
                lightningArcs_.push_back({enemy.pos, other.pos, 0.16f});
                arcsLeft--;
            }
        }
    }
}

void MostWantedSimulation::HandleEnemyKilled(const EnemyEntity& e, PlayerId killer) {
    totalKills_++;
    auto& h = GetHeroMutable(killer);
    h.kills++;

    // VampireFangs Relic heals killer on every kill!
    int vampStacks = h.relicStacks[static_cast<size_t>(RelicType::VampireFangs)];
    if (vampStacks > 0 && !h.downed) {
        h.hp = std::min(h.maxHp, h.hp + 3.0f * static_cast<float>(vampStacks));
    }

    // Escalate Wanted Poster Bounty ($)!
    float bountyMult = 0.5f * (heroes_[0].goldMult + heroes_[1].goldMult);
    runBounty_ += static_cast<long long>(std::llround(static_cast<double>(e.bountyValue) * static_cast<double>(bountyMult)));

    // Charge High Noon meter!
    if (!IsHighNoonActive()) {
        float gain = (e.type == EnemyType::Boss) ? 30.0f : (e.type == EnemyType::Marshal ? 14.0f : 4.5f);
        highNoonMeter_ = std::min(HIGH_NOON_MAX, highNoonMeter_ + gain);
    }

    // Drop Coins, EXP Stars, and guaranteed Relic Chest from Marshals & Bosses!
    if (e.type == EnemyType::Boss) {
        for (int k = 0; k < 10; ++k) {
            float a = static_cast<float>(k) * (2.0f * PI / 10.0f);
            SpawnPickupDirect(BountyPickup::Kind::Coin,
                              {e.pos.x + std::cos(a) * 34.0f, e.pos.y + std::sin(a) * 34.0f},
                              std::max(10LL, e.goldValue / 8LL));
        }
        SpawnPickupDirect(BountyPickup::Kind::RelicChest, e.pos, 1);
    } else if (e.type == EnemyType::Marshal) {
        SpawnPickupDirect(BountyPickup::Kind::Coin, {e.pos.x - 14.0f, e.pos.y}, e.goldValue);
        SpawnPickupDirect(BountyPickup::Kind::RelicChest, {e.pos.x + 14.0f, e.pos.y}, 1);
    } else {
        SpawnPickupDirect(BountyPickup::Kind::Coin, {e.pos.x - 8.0f, e.pos.y}, e.goldValue);
        SpawnPickupDirect(BountyPickup::Kind::ExpStar, {e.pos.x + 8.0f, e.pos.y}, (e.type == EnemyType::Bomber) ? 3 : 2);
        if ((NextRand() % 24) == 0) {
            SpawnPickupDirect(BountyPickup::Kind::HealthTonic, {e.pos.x, e.pos.y - 10.0f}, 24);
        }
    }

    SimEvent killEv;
    killEv.type = SimEventType::EnemyKilled;
    killEv.pos = e.pos;
    killEv.actor = killer;
    killEv.enemyType = e.type;
    killEv.bossKind = e.bossKind;
    frameEvents_.push_back(killEv);
}

void MostWantedSimulation::UpdatePlayerBullets(float dt) {
    std::vector<std::pair<int, PlayerId>> pendingKills;

    for (auto it = playerBullets_.begin(); it != playerBullets_.end(); ) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool remove = (it->life <= 0.0f ||
                       it->pos.x < ARENA_LEFT - 20.0f || it->pos.x > ARENA_RIGHT + 20.0f ||
                       it->pos.y < ARENA_TOP - 20.0f || it->pos.y > ARENA_BOTTOM + 20.0f);

        if (!remove) {
            for (auto& e : enemies_) {
                if (e.hp <= 0.0f || e.id == it->lastHitEnemyId) continue;
                float hitR = it->radius + e.radius;
                if (VecDistSq(it->pos, e.pos) <= hitR * hitR) {
                    Vector2 dir = VecNormalize(it->vel);
                    if (it->explosionRadius > 0.0f) {
                        // Dynamite AoE blast + burning fire pool!
                        float r = it->explosionRadius * GetHero(it->owner).bulletSizeMult;
                        for (auto& oe : enemies_) {
                            if (oe.hp <= 0.0f) continue;
                            if (VecDistSq(oe.pos, it->pos) <= (r + oe.radius) * (r + oe.radius)) {
                                Vector2 away = VecNormalize({oe.pos.x - it->pos.x, oe.pos.y - it->pos.y});
                                DamageEnemy(oe, it->damage, it->owner, it->isCrit, away, it->knockback, true);
                                if (oe.hp <= 0.0f) pendingKills.push_back({oe.id, it->owner});
                            }
                        }
                        FirePool fp;
                        fp.pos = it->pos;
                        fp.radius = r * 0.55f;
                        fp.dps = it->damage * 0.55f;
                        fp.life = 2.0f;
                        fp.owner = it->owner;
                        firePools_.push_back(fp);

                        SimEvent boom;
                        boom.type = SimEventType::DynamiteExploded;
                        boom.pos = it->pos;
                        boom.actor = it->owner;
                        boom.value = static_cast<int>(r);
                        frameEvents_.push_back(boom);
                        remove = true;
                        break;
                    } else {
                        DamageEnemy(e, it->damage, it->owner, it->isCrit, dir, it->knockback, true);
                        it->lastHitEnemyId = e.id;
                        if (e.hp <= 0.0f) pendingKills.push_back({e.id, it->owner});

                        if (it->pierceLeft > 0) {
                            it->pierceLeft--;
                        } else if (it->bounceLeft > 0) {
                            // Ricochet toward nearest other living enemy!
                            const EnemyEntity* nextTarget = nullptr;
                            float bestSq = 280.0f * 280.0f;
                            for (const auto& cand : enemies_) {
                                if (cand.id == e.id || cand.hp <= 0.0f) continue;
                                float dSq = VecDistSq(it->pos, cand.pos);
                                if (dSq < bestSq) {
                                    bestSq = dSq;
                                    nextTarget = &cand;
                                }
                            }
                            if (nextTarget) {
                                float spd = VecLen(it->vel);
                                Vector2 nd = VecNormalize({nextTarget->pos.x - it->pos.x, nextTarget->pos.y - it->pos.y});
                                it->vel = {nd.x * spd, nd.y * spd};
                                it->bounceLeft--;
                                it->life = std::max(it->life, 0.55f);
                            } else {
                                remove = true;
                            }
                        } else {
                            remove = true;
                        }
                        break;
                    }
                }
            }
        }

        if (remove) it = playerBullets_.erase(it);
        else ++it;
    }

    // Collect any enemies dropped to <= 0 HP by explosions/chain lightning as well
    for (auto it = enemies_.begin(); it != enemies_.end(); ) {
        if (it->hp <= 0.0f) {
            PlayerId killer = PlayerId::Tupi;
            for (const auto& pk : pendingKills) {
                if (pk.first == it->id) { killer = pk.second; break; }
            }
            EnemyEntity copy = *it;
            it = enemies_.erase(it);
            HandleEnemyKilled(copy, killer);
        } else {
            ++it;
        }
    }
}

void MostWantedSimulation::UpdateEnemyBullets(float dt) {
    for (auto it = enemyBullets_.begin(); it != enemyBullets_.end(); ) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool remove = (it->life <= 0.0f ||
                       it->pos.x < ARENA_LEFT - 16.0f || it->pos.x > ARENA_RIGHT + 16.0f ||
                       it->pos.y < ARENA_TOP - 16.0f || it->pos.y > ARENA_BOTTOM + 16.0f);

        if (!remove) {
            for (auto& h : heroes_) {
                if (h.downed) continue;
                float hitR = it->radius + PLAYER_RADIUS * 0.85f;
                if (VecDistSq(it->pos, h.pos) <= hitR * hitR) {
                    DamageHero(h, it->damage);
                    remove = true;
                    break;
                }
            }
        }
        if (remove) it = enemyBullets_.erase(it);
        else ++it;
    }
}

void MostWantedSimulation::UpdateDynamiteAndFire(float dt) {
    // 1. Enemy telegraphed dynamite hazards
    for (auto it = dynamiteHazards_.begin(); it != dynamiteHazards_.end(); ) {
        it->fuse -= dt;
        if (it->fuse <= 0.0f) {
            for (auto& h : heroes_) {
                if (h.downed) continue;
                if (VecDistSq(h.pos, it->pos) <= (it->radius + PLAYER_RADIUS) * (it->radius + PLAYER_RADIUS)) {
                    DamageHero(h, it->damage);
                }
            }
            SimEvent boom;
            boom.type = SimEventType::DynamiteExploded;
            boom.pos = it->pos;
            boom.value = static_cast<int>(it->radius);
            frameEvents_.push_back(boom);
            it = dynamiteHazards_.erase(it);
        } else {
            ++it;
        }
    }

    // 2. Player fire pools burn enemies over time!
    for (auto it = firePools_.begin(); it != firePools_.end(); ) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = firePools_.erase(it);
            continue;
        }
        for (auto eIt = enemies_.begin(); eIt != enemies_.end(); ) {
            if (VecDistSq(eIt->pos, it->pos) <= (it->radius + eIt->radius) * (it->radius + eIt->radius)) {
                eIt->hp -= it->dps * dt;
                if (eIt->hp <= 0.0f) {
                    EnemyEntity copy = *eIt;
                    eIt = enemies_.erase(eIt);
                    HandleEnemyKilled(copy, it->owner);
                    continue;
                }
            }
            ++eIt;
        }
        ++it;
    }
}

void MostWantedSimulation::UpdatePickups(float dt) {
    constexpr float collectR = 26.0f;

    for (auto it = pickups_.begin(); it != pickups_.end(); ) {
        it->age += dt;
        const OutlawHero* magnetTarget = nullptr;
        float bestSq = 1e9f;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            float dSq = VecDistSq(it->pos, h.pos);
            float effMag = (it->kind == BountyPickup::Kind::RelicChest) ? (h.magnetRadius * 0.65f) : h.magnetRadius;
            if (dSq < effMag * effMag && dSq < bestSq) {
                bestSq = dSq;
                magnetTarget = &h;
            }
        }
        if (magnetTarget) {
            Vector2 pull = VecNormalize({magnetTarget->pos.x - it->pos.x, magnetTarget->pos.y - it->pos.y});
            float spd = (it->kind == BountyPickup::Kind::RelicChest) ? 260.0f : 420.0f;
            it->pos.x += pull.x * spd * dt;
            it->pos.y += pull.y * spd * dt;
        }

        bool collected = false;
        PlayerId collector = PlayerId::Tupi;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            if (VecDistSq(it->pos, h.pos) <= collectR * collectR) {
                collected = true;
                collector = h.id;
                break;
            }
        }

        if (collected) {
            auto& h = GetHeroMutable(collector);
            if (it->kind == BountyPickup::Kind::Coin) {
                float goldScale = 0.5f * (heroes_[0].goldMult + heroes_[1].goldMult);
                long long earned = std::max(1LL, static_cast<long long>(std::llround(static_cast<double>(it->value) * static_cast<double>(goldScale))));
                runGoldEarned_ += earned;
                teamExp_ += 1;
                SimEvent ev;
                ev.type = SimEventType::CoinCollected;
                ev.pos = it->pos;
                ev.actor = collector;
                ev.value = static_cast<int>(std::min(999999LL, earned));
                frameEvents_.push_back(ev);
            } else if (it->kind == BountyPickup::Kind::ExpStar) {
                teamExp_ += static_cast<int>(it->value);
                SimEvent ev;
                ev.type = SimEventType::CoinCollected;
                ev.pos = it->pos;
                ev.actor = collector;
                ev.value = static_cast<int>(it->value);
                frameEvents_.push_back(ev);
            } else if (it->kind == BountyPickup::Kind::HealthTonic) {
                h.hp = std::min(h.maxHp, h.hp + static_cast<float>(it->value));
                SimEvent ev;
                ev.type = SimEventType::CoinCollected;
                ev.pos = it->pos;
                ev.actor = collector;
                ev.value = static_cast<int>(it->value);
                frameEvents_.push_back(ev);
            } else if (it->kind == BountyPickup::Kind::RelicChest) {
                SimEvent ev;
                ev.type = SimEventType::ChestCollected;
                ev.pos = it->pos;
                ev.actor = collector;
                frameEvents_.push_back(ev);
                if (phase_ == MatchPhase::Playing) OpenRelicDraft();
                else pendingDrafts_++;
            }

            while (teamExp_ >= expToNextLevel_) {
                teamExp_ -= expToNextLevel_;
                teamLevel_++;
                expToNextLevel_ = 10 + (teamLevel_ - 1) * 8;
                for (auto& hero : heroes_) {
                    hero.maxHp += 6.0f;
                    if (!hero.downed) hero.hp = std::min(hero.maxHp, hero.hp + 12.0f);
                }
                SimEvent lvlEv;
                lvlEv.type = SimEventType::LevelUp;
                lvlEv.pos = h.pos;
                lvlEv.value = teamLevel_;
                frameEvents_.push_back(lvlEv);

                if (phase_ == MatchPhase::Playing) OpenRelicDraft();
                else pendingDrafts_++;
            }

            it = pickups_.erase(it);
        } else {
            ++it;
        }
    }
}

void MostWantedSimulation::DamageHero(OutlawHero& hero, float amount) {
    if (hero.downed || hero.invulnTimer > 0.0f) return;
    hero.hp = std::max(0.0f, hero.hp - amount);
    hero.hurtFlash = 1.0f;
    hero.invulnTimer = 0.60f;

    SimEvent ev;
    ev.type = SimEventType::PlayerHurt;
    ev.pos = hero.pos;
    ev.actor = hero.id;
    ev.value = static_cast<int>(std::round(amount));
    frameEvents_.push_back(ev);

    if (hero.hp <= 0.0f) {
        hero.downed = true;
        hero.reviveProgress = 0.0f;
        SimEvent dEv;
        dEv.type = SimEventType::PlayerDowned;
        dEv.pos = hero.pos;
        dEv.actor = hero.id;
        frameEvents_.push_back(dEv);
    }
}

} // namespace mostwanted

} // namespace trp
