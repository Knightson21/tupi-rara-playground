#include "games/zombie/ZombieLogic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace trp {

namespace zombie {

namespace {

constexpr PlantSpec PLANT_SPECS[PLANT_COUNT] = {
    {
        PlantType::Sunflower,
        "Bunga Matahari", "Matahari",
        "Menghasilkan +25 Matahari berkala (lebih cepat di Malam!).",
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
        "Kacang es melambatkan kecepatan & gigitan zombie 50%!",
        175, 6.0f, 85.0f, 1.50f, {86, 212, 255, 255}
    },
    {
        PlantType::WallNut,
        "Kacang Dinding", "Dinding",
        "Perisai keras 380 HP! Tanam ulang di atasnya untuk sembuhkan!",
        50, 10.0f, 380.0f, 99.0f, {206, 152, 86, 255}
    },
    {
        PlantType::CherryBomb,
        "Bom Ceri", "Bom Ceri",
        "Ledakan instan 3x3 menyapu semua zombie di sekitarnya (300 dmg)!",
        150, 16.0f, 120.0f, 0.85f, {244, 66, 86, 255}
    },
    {
        PlantType::Repeater,
        "Penembak Ganda", "Ganda x2",
        "Menembakkan 2 kacang sekaligus tiap serang (44 dmg)!",
        200, 6.5f, 90.0f, 1.50f, {58, 186, 98, 255}
    },
    {
        PlantType::PotatoMine,
        "Ranjau Kentang", "Kentang",
        "Murah 25 Sun! Aktif setelah 5 detik, meledak 360 dmg saat diinjak!",
        25, 12.0f, 80.0f, 5.0f, {194, 148, 92, 255}
    },
    {
        PlantType::Jalapeno,
        "Cabai Jalapeno", "Jalapeno",
        "Membakar SELURUH 1 jalur (320 dmg) & menghilangkan Kabut sementara!",
        125, 19.0f, 120.0f, 0.70f, {246, 82, 46, 255}
    }
};

constexpr ZombieInfoSpec ZOMBIE_SPECS[ZOMBIE_TYPE_COUNT] = {
    {ZombieType::Basic,      "Zombie Kebun",      "Zombie klasik pemakan tanaman.", 95.0f, 24.0f},
    {ZombieType::Conehead,   "Zombie Kerucut",    "Kerucut lalu lintas memberi armor ekstra.", 215.0f, 24.0f},
    {ZombieType::Buckethead, "Zombie Ember Besi", "Ember baja sangat keras! Cocok dibom atau dibekukan.", 370.0f, 22.0f},
    {ZombieType::Football,   "Zombie Football",   "Pelari cepat berhelm merah, tabrak barisan depan!", 215.0f, 44.0f},
    {ZombieType::Newspaper,  "Zombie Koran",      "Saat korannya hancur, dia MENGAMUK & lari sangat cepat!", 225.0f, 23.0f},
    {ZombieType::Gargantuar, "Gargantuar Raksasa","Raksasa pemukul tiang! HP super besar & menghancurkan tanaman.", 1150.0f, 16.0f},
    {ZombieType::Zomboss,    "Dr. Zomboss Mecha", "BOSS Atap 5-10! Memanggil pasukan & menginjak jalur atap!", 3400.0f, 0.0f}
};

constexpr SurvivalModeSpec SURVIVAL_SPECS[SURVIVAL_MODE_COUNT] = {
    // 5 Normal Survival Modes (5 Flags each -> ~4.5-5 min playtime!)
    {
        0, "Survival: Siang", "Siang", "NORMAL (5 BENDERA)",
        "Tahan 5 Gelombang Bendera di Halaman Siang cerah!",
        LawnBiome::Day, 5, false, false, 200, 56.0f, true, false, false, false
    },
    {
        1, "Survival: Malam", "Malam", "NORMAL (5 BENDERA)",
        "5 Bendera di Malam berbintang! Tanpa Sun langit + Batu Nisan!",
        LawnBiome::Night, 5, false, false, 225, 56.0f, false, false, false, true
    },
    {
        2, "Survival: Kolam", "Kolam", "NORMAL (5 BENDERA)",
        "5 Bendera di Halaman Kolam Renang! Jalur tengah butuh Teratai (+25 Sun).",
        LawnBiome::Pool, 5, false, false, 225, 56.0f, true, true, false, false
    },
    {
        3, "Survival: Kabut", "Kabut", "NORMAL (5 BENDERA)",
        "5 Bendera di Kolam Malam Berkabut! Dekatkan Lentera Tupi & Rara atau Jalapeno!",
        LawnBiome::Fog, 5, false, false, 250, 56.0f, false, true, true, true
    },
    {
        4, "Survival: Atap", "Atap", "NORMAL (5 BENDERA)",
        "5 Bendera di Atap Rumah Sunset dengan serangan mendadak tiap Bendera!",
        LawnBiome::Roof, 5, false, false, 225, 56.0f, true, false, false, false
    },

    // 5 Hard Survival Modes (10 Flags each -> ~9-10 min playtime + Gargantuars!)
    {
        5, "Survival: Siang (Keras)", "Siang Keras", "KERAS (10 BENDERA)",
        "10 Bendera brutal di Halaman Siang dengan Zombie Koran & Gargantuar!",
        LawnBiome::Day, 10, true, false, 275, 52.0f, true, false, false, false
    },
    {
        6, "Survival: Malam (Keras)", "Malam Keras", "KERAS (10 BENDERA)",
        "10 Bendera di Malam gelap! Banyak Batu Nisan & gelombang intens!",
        LawnBiome::Night, 10, true, false, 300, 52.0f, false, false, false, true
    },
    {
        7, "Survival: Kolam (Keras)", "Kolam Keras", "KERAS (10 BENDERA)",
        "10 Bendera ganas di Kolam Renang dengan Gargantuar & Football!",
        LawnBiome::Pool, 10, true, false, 300, 52.0f, true, true, false, false
    },
    {
        8, "Survival: Kabut (Keras)", "Kabut Keras", "KERAS (10 BENDERA)",
        "10 Bendera mencekam di Kolam Kabut Malam! Kerja sama Tupi & Rara kunci menang!",
        LawnBiome::Fog, 10, true, false, 325, 52.0f, false, true, true, true
    },
    {
        9, "Survival: Atap (Keras)", "Atap Keras", "KERAS (10 BENDERA)",
        "10 Bendera puncak di Atap Rumah melawan Gargantuar & pasukan penuh!",
        LawnBiome::Roof, 10, true, false, 300, 52.0f, true, false, false, false
    },

    // Iconic 11th Survival Mode: Pool Endless!
    {
        10, "Survival: Kolam Tanpa Batas (Endless)", "Kolam Endless", "ENDLESS (TANPA BATAS!)",
        "Mode legendaris PvZ! Bertahan sebanyak mungkin Bendera di Kolam + Bonus +125 Sun & perbaikan Pemotong Rumput!",
        LawnBiome::Pool, 0, true, true, 300, 48.0f, true, true, false, false
    }
};

std::array<AdventureLevelSpec, ADVENTURE_LEVEL_COUNT> BuildAdventureSpecs() {
    std::array<AdventureLevelSpec, ADVENTURE_LEVEL_COUNT> out{};
    const char* worldNames[5] = {
        "Halaman Siang",
        "Halaman Malam",
        "Kolam Renang",
        "Kolam Berkabut",
        "Atap Rumah"
    };
    const char* stageFlavors[5][10] = {
        {"Pagi Cerah", "Mulai Menanam", "Kerucut Pertama", "Benteng Kacang", "Serbuan Pagi",
         "Ember Besi", "Kacang Es", "Ganda & Ceri", "Jalur Penuh", "Puncak Halaman Siang"},
        {"Bulan Purnama", "Batu Nisan", "Ranjau Kentang", "Zombie Koran", "Serangan Tengah Malam",
         "Amukan Koran", "Hemat Matahari", "Malam Panjang", "Bayangan Ember", "Puncak Halaman Malam"},
        {"Kolam Biru", "Bebek Karet", "Teratai Segar", "Cabai Jalapeno", "Pesta Kolam",
         "Pelari Kolam", "Koran & Ember", "Gargantuar Muncul!", "Gelombang Kolam", "Puncak Kolam Renang"},
        {"Kabut Tipis", "Lentera Penjaga", "Kabut & Nisan", "Api Pengusir Kabut", "Malam Berkabut",
         "Pelari di Kabut", "Pasukan Berat", "Raksasa di Kabut", "Kabut Pekat", "Puncak Kolam Berkabut"},
        {"Genteng Sunset", "Pot Bunga Atap", "Jatuh dari Langit", "Atap Membara", "Serbuan Atap",
         "Barisan Baja", "Gargantuar Atap", "Badai Senja", "Gerbang Zomboss", "BOSS: DR. ZOMBOSS!"}
    };

    for (int i = 0; i < ADVENTURE_LEVEL_COUNT; ++i) {
        int lv = i + 1;
        int w = i / 10;       // 0..4
        int s = i % 10;       // 0..9
        AdventureLevelSpec sp{};
        sp.levelNumber = lv;
        sp.world = w + 1;
        sp.stage = s + 1;
        std::snprintf(sp.code, sizeof(sp.code), "%d-%d", sp.world, sp.stage);
        sp.worldName = worldNames[w];
        sp.subtitle = stageFlavors[w][s];
        sp.biome = static_cast<LawnBiome>(w);
        sp.hasSkySun = (w == 0 || w == 2 || w == 4);
        sp.hasPoolLane = (w == 2 || w == 3);
        sp.hasFog = (w == 3);
        sp.hasGraves = (w == 1 || w == 3);
        sp.isBossLevel = (lv == 50);

        // Authentic longer PvZ pacing: 1 -> 2 -> 3 -> 4 flags!
        if (w == 0) {
            sp.totalFlags = (s < 3) ? 1 : ((s < 8) ? 2 : 3);
            sp.secondsPerFlag = (s < 3) ? 68.0f : 60.0f;
        } else if (w == 1) {
            sp.totalFlags = (s < 2) ? 2 : ((s < 8) ? 2 : 3);
            sp.secondsPerFlag = 62.0f;
        } else if (w == 2) {
            sp.totalFlags = (s < 4) ? 2 : ((s < 9) ? 3 : 4);
            sp.secondsPerFlag = 60.0f;
        } else if (w == 3) {
            sp.totalFlags = (s < 3) ? 2 : ((s < 8) ? 3 : 4);
            sp.secondsPerFlag = 60.0f;
        } else {
            sp.totalFlags = (s == 9) ? 3 : ((s < 4) ? 3 : 4);
            sp.secondsPerFlag = (s == 9) ? 54.0f : 58.0f;
        }

        sp.startingSun = sp.hasSkySun ? (150 + w * 15) : (185 + w * 15);
        if (sp.isBossLevel) sp.startingSun = 350;

        sp.hpMultiplier = 0.92f + static_cast<float>(i) * 0.018f;
        sp.spawnInterval = std::max(2.05f, 5.2f - static_cast<float>(i) * 0.064f);
        out[static_cast<size_t>(i)] = sp;
    }
    return out;
}

const std::array<AdventureLevelSpec, ADVENTURE_LEVEL_COUNT>& AdventureTable() {
    static const auto table = BuildAdventureSpecs();
    return table;
}

constexpr float CLASSIC_FLAG1_TIME = 50.0f;
constexpr float CLASSIC_FINAL_WAVE_TIME = 104.0f;
constexpr float ENDLESS_CYCLE_TIME = 46.0f;
constexpr float ENDLESS_BREATHER_TIME = 4.5f;

float VecDistSq(Vector2 a, Vector2 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

} // namespace

const char* GetBiomeName(LawnBiome biome) {
    switch (biome) {
        case LawnBiome::Day:   return "Halaman Siang";
        case LawnBiome::Night: return "Halaman Malam";
        case LawnBiome::Pool:  return "Kolam Renang";
        case LawnBiome::Fog:   return "Kolam Berkabut";
        case LawnBiome::Roof:  return "Atap Rumah";
    }
    return "Halaman Siang";
}

const PlantSpec& GetPlantSpec(PlantType type) {
    int idx = std::clamp(static_cast<int>(type), 0, PLANT_COUNT - 1);
    return PLANT_SPECS[idx];
}

const ZombieInfoSpec& GetZombieInfoSpec(ZombieType type) {
    int idx = std::clamp(static_cast<int>(type), 0, ZOMBIE_TYPE_COUNT - 1);
    return ZOMBIE_SPECS[idx];
}

const AdventureLevelSpec& GetAdventureLevelSpec(int level1To50) {
    int idx = std::clamp(level1To50 - 1, 0, ADVENTURE_LEVEL_COUNT - 1);
    return AdventureTable()[static_cast<size_t>(idx)];
}

const SurvivalModeSpec& GetSurvivalModeSpec(int survivalId0To10) {
    int idx = std::clamp(survivalId0To10, 0, SURVIVAL_MODE_COUNT - 1);
    return SURVIVAL_SPECS[idx];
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

void ZombieSimulation::InitCommonState(uint32_t rngSeed) {
    if (rngSeed == 0) {
        rngState_ = static_cast<uint32_t>(std::time(nullptr)) ^ 0x9F2B7C11u;
    } else {
        rngState_ = rngSeed;
    }

    phase_ = MatchPhase::Playing;
    elapsedTime_ = 0.0f;
    skySunTimer_ = 4.2f;
    flagsTriggered_ = 0;
    finalWaveSpawned_ = false;
    autoSpawnEnabled_ = true;
    bossSpawned_ = false;
    fogClearTimer_ = 0.0f;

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
    graves_.clear();
    flameRows_.clear();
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

void ZombieSimulation::SpawnBiomeGraves(int count) {
    graves_.clear();
    int attempts = 0;
    while (static_cast<int>(graves_.size()) < count && attempts < 80) {
        ++attempts;
        int r = static_cast<int>(NextRand() % ROWS);
        if (hasPoolLane_ && r == POOL_ROW) continue;
        int c = 5 + static_cast<int>(NextRand() % 4); // Columns 5..8
        if (HasGraveAt(r, c)) continue;
        graves_.push_back({r, c, static_cast<int>(NextRand() % 3)});
    }
}

void ZombieSimulation::Reset(uint32_t rngSeed, GameMode mode) {
    InitCommonState(rngSeed);
    mode_ = mode;
    adventureLevel_ = 1;
    survivalId_ = (mode == GameMode::Endless) ? 10 : 0;
    biome_ = LawnBiome::Day;
    totalFlags_ = (mode == GameMode::Endless) ? 0 : 2;
    secondsPerFlag_ = (mode == GameMode::Endless) ? ENDLESS_CYCLE_TIME : CLASSIC_FLAG1_TIME;
    hasSkySun_ = true;
    hasPoolLane_ = false;
    hasFog_ = false;
    isBossLevel_ = false;
    hpMultiplier_ = 1.0f;
    baseSpawnInterval_ = 4.6f;

    sun_ = (mode_ == GameMode::Endless) ? 200 : STARTING_SUN;
    zombieSpawnTimer_ = (mode_ == GameMode::Endless) ? 4.2f : 5.0f;
}

void ZombieSimulation::StartAdventureLevel(int level1To50, uint32_t rngSeed) {
    InitCommonState(rngSeed);
    const auto& spec = GetAdventureLevelSpec(level1To50);
    mode_ = GameMode::Adventure;
    adventureLevel_ = spec.levelNumber;
    survivalId_ = 0;
    biome_ = spec.biome;
    totalFlags_ = spec.totalFlags;
    secondsPerFlag_ = spec.secondsPerFlag;
    hasSkySun_ = spec.hasSkySun;
    hasPoolLane_ = spec.hasPoolLane;
    hasFog_ = spec.hasFog;
    isBossLevel_ = spec.isBossLevel;
    hpMultiplier_ = spec.hpMultiplier;
    baseSpawnInterval_ = spec.spawnInterval;
    sun_ = spec.startingSun;
    zombieSpawnTimer_ = 6.0f;

    if (spec.hasGraves) {
        int gCount = 3 + (spec.stage / 3);
        SpawnBiomeGraves(std::min(6, gCount));
    }
}

void ZombieSimulation::StartSurvivalMode(int survivalId0To10, uint32_t rngSeed) {
    InitCommonState(rngSeed);
    const auto& spec = GetSurvivalModeSpec(survivalId0To10);
    survivalId_ = spec.id;
    mode_ = spec.isEndless ? GameMode::Endless : GameMode::SurvivalFixed;
    biome_ = spec.biome;
    totalFlags_ = spec.targetFlags;
    secondsPerFlag_ = spec.secondsPerFlag;
    hasSkySun_ = spec.hasSkySun;
    hasPoolLane_ = spec.hasPoolLane;
    hasFog_ = spec.hasFog;
    isBossLevel_ = false;
    hpMultiplier_ = spec.isHard ? 1.18f : 1.0f;
    baseSpawnInterval_ = spec.isHard ? 3.2f : 3.9f;
    sun_ = spec.startingSun;
    zombieSpawnTimer_ = 4.4f;

    if (spec.hasGraves) {
        SpawnBiomeGraves(spec.isHard ? 5 : 4);
    }
}

void ZombieSimulation::ContinueToEndless() {
    int prevFlags = std::max(2, flagsSurvived_ > 0 ? flagsSurvived_ : totalFlags_);
    mode_ = GameMode::Endless;
    survivalId_ = 10;
    totalFlags_ = 0;
    secondsPerFlag_ = ENDLESS_CYCLE_TIME;
    phase_ = MatchPhase::Playing;
    finalWaveSpawned_ = false;
    flagsSurvived_ = prevFlags;
    endlessFlag_ = prevFlags + 1;
    endlessCycleTimer_ = 0.0f;
    endlessHugeSpawned_ = false;
    endlessBreatherTimer_ = ENDLESS_BREATHER_TIME;
    zombieSpawnTimer_ = 3.0f;
    sun_ += 100;
    for (auto& h : heroes_) {
        h.hp = h.maxHp;
        h.dizzyTimer = 0.0f;
    }
}

void ZombieSimulation::AdvanceEndlessToHugeWave() {
    if (mode_ == GameMode::Endless || mode_ == GameMode::SurvivalFixed) {
        endlessBreatherTimer_ = 0.0f;
        endlessCycleTimer_ = secondsPerFlag_;
    }
}

std::string ZombieSimulation::GetModeHeaderTitle() const {
    char buf[64];
    if (mode_ == GameMode::Adventure) {
        const auto& sp = GetAdventureLevelSpec(adventureLevel_);
        std::snprintf(buf, sizeof(buf), "ADVENTURE %s - %s", sp.code, sp.worldName);
        return buf;
    }
    if (mode_ == GameMode::SurvivalFixed) {
        const auto& sp = GetSurvivalModeSpec(survivalId_);
        std::snprintf(buf, sizeof(buf), "%s (B%d/%d)", sp.shortName, endlessFlag_, totalFlags_);
        return buf;
    }
    if (mode_ == GameMode::Endless) {
        std::snprintf(buf, sizeof(buf), "ENDLESS (%s) - BENDERA %d", GetBiomeName(biome_), endlessFlag_);
        return buf;
    }
    return "KEBUN ZOMBIE (CO-OP)";
}

float ZombieSimulation::GetWaveProgress() const {
    if (mode_ == GameMode::Endless) {
        if (endlessBreatherTimer_ > 0.0f) return 0.0f;
        return std::clamp(endlessCycleTimer_ / std::max(1.0f, secondsPerFlag_), 0.0f, 1.0f);
    }
    if (mode_ == GameMode::SurvivalFixed) {
        if (totalFlags_ <= 0) return 0.0f;
        float completed = static_cast<float>(flagsSurvived_);
        float inFlag = (endlessBreatherTimer_ > 0.0f) ? 0.0f
                     : (endlessHugeSpawned_ ? 0.96f : std::clamp(endlessCycleTimer_ / std::max(1.0f, secondsPerFlag_), 0.0f, 0.96f));
        return std::clamp((completed + inFlag) / static_cast<float>(totalFlags_), 0.0f, 1.0f);
    }
    if (mode_ == GameMode::Adventure) {
        float totalDur = std::max(1.0f, static_cast<float>(totalFlags_) * secondsPerFlag_);
        return std::clamp(elapsedTime_ / totalDur, 0.0f, 1.0f);
    }
    return std::clamp(elapsedTime_ / CLASSIC_FINAL_WAVE_TIME, 0.0f, 1.0f);
}

int ZombieSimulation::GetEffectivePlantCost(PlantType type, int row) const {
    int cost = GetPlantSpec(type).sunCost;
    if (hasPoolLane_ && row == POOL_ROW) {
        cost += LILYPAD_EXTRA_SUN;
    }
    return cost;
}

bool ZombieSimulation::HasGraveAt(int row, int col) const {
    for (const auto& g : graves_) {
        if (g.row == row && g.col == col) return true;
    }
    return false;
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
        if (z.hp <= 0.0f) continue;
        if (z.type == ZombieType::Zomboss) return true; // Tall mecha hittable from all rows!
        if (z.row == row && z.x >= fromX - 18.0f && z.x <= LAWN_RIGHT + 42.0f) {
            return true;
        }
    }
    return false;
}

bool ZombieSimulation::TryPlantAt(PlayerId actor, PlantType type, int row, int col) {
    if (phase_ != MatchPhase::Playing) return false;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return false;
    if (HasGraveAt(row, col)) return false;

    auto& hero = heroes_[static_cast<int>(actor)];
    const auto& spec = GetPlantSpec(type);
    int pIdx = static_cast<int>(type);
    int effectiveCost = GetEffectivePlantCost(type, row);

    if (sun_ < effectiveCost || hero.seedCooldowns[static_cast<size_t>(pIdx)] > 0.0f) {
        return false;
    }

    PlantEntity* existing = FindPlantAt(row, col);
    if (existing != nullptr) {
        // Wall-Nut first-aid repair! Planting Wall-Nut over a damaged Wall-Nut heals it to full!
        if (type == PlantType::WallNut && existing->type == PlantType::WallNut && existing->hp < existing->maxHp * 0.85f) {
            sun_ -= spec.sunCost; // Already on LilyPad if in pool!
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

    sun_ -= effectiveCost;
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
    pl.onLilyPad = (hasPoolLane_ && row == POOL_ROW);
    pl.onFlowerPot = (biome_ == LawnBiome::Roof);
    pl.armed = (type != PlantType::PotatoMine);
    if (type == PlantType::Sunflower) {
        pl.actionTimer = hasSkySun_ ? 5.5f : 4.2f;
    } else if (type == PlantType::CherryBomb || type == PlantType::Jalapeno || type == PlantType::PotatoMine) {
        pl.actionTimer = spec.actionInterval;
    } else {
        pl.actionTimer = 0.45f;
    }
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
    z.inPool = (hasPoolLane_ && row == POOL_ROW && type != ZombieType::Zomboss);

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
            z.maxHp = 215.0f;
            z.baseSpeed = 44.0f;
            z.biteDps = 30.0f;
            z.radius = 22.0f;
            break;
        case ZombieType::Newspaper:
            z.maxHp = 225.0f;
            z.baseSpeed = 23.0f;
            z.biteDps = 26.0f;
            z.radius = 21.0f;
            break;
        case ZombieType::Gargantuar:
            z.maxHp = 1150.0f;
            z.baseSpeed = 16.0f;
            z.biteDps = 135.0f;
            z.radius = 30.0f;
            break;
        case ZombieType::Zomboss:
            z.row = 2;
            z.x = LAWN_RIGHT - 42.0f;
            z.y = GetCellCenter(2, 8).y;
            z.maxHp = 3400.0f;
            z.baseSpeed = 0.0f;
            z.biteDps = 0.0f;
            z.radius = 58.0f;
            z.bossActionTimer = 4.5f;
            break;
    }

    if (type != ZombieType::Zomboss) {
        float mult = hpMultiplier_;
        if (mode_ == GameMode::Endless && endlessFlag_ > 1) {
            mult *= (1.0f + std::min(2.0f, static_cast<float>(endlessFlag_ - 1) * 0.12f));
        } else if (mode_ == GameMode::SurvivalFixed && endlessFlag_ > 1) {
            mult *= (1.0f + static_cast<float>(endlessFlag_ - 1) * 0.06f);
        }
        z.maxHp *= mult;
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
    if (fogClearTimer_ > 0.0f) {
        fogClearTimer_ = std::max(0.0f, fogClearTimer_ - dt);
    }

    for (auto& arc : slashArcs_) {
        arc.life -= dt;
    }
    slashArcs_.erase(
        std::remove_if(slashArcs_.begin(), slashArcs_.end(),
                       [](const SlashArc& s) { return s.life <= 0.0f; }),
        slashArcs_.end());

    for (auto& fr : flameRows_) {
        fr.life -= dt;
    }
    flameRows_.erase(
        std::remove_if(flameRows_.begin(), flameRows_.end(),
                       [](const FlameRow& f) { return f.life <= 0.0f; }),
        flameRows_.end());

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
        if (mode_ == GameMode::Endless || mode_ == GameMode::SurvivalFixed) {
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

    if ((mode_ == GameMode::Classic || mode_ == GameMode::Adventure) &&
        phase_ == MatchPhase::Playing && finalWaveSpawned_ && zombies_.empty()) {
        flagsSurvived_ = totalFlags_;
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

    h.pos.x = std::clamp(h.pos.x, LAWN_LEFT - 14.0f, LAWN_RIGHT + 14.0f);
    h.pos.y = std::clamp(h.pos.y, LAWN_TOP + 16.0f, LAWN_BOTTOM - 16.0f);
    h.onLawn = WorldToCell(h.pos, h.hoverRow, h.hoverCol);

    if (cmd.plantPressed) {
        TryPlantAt(h.id, static_cast<PlantType>(h.selectedPlant), h.hoverRow, h.hoverCol);
    }

    if (cmd.attackPressed && h.attackCooldown <= 0.0f) {
        PerformHeroAttack(h);
    }
}

void ZombieSimulation::PerformHeroAttack(HeroGardener& h) {
    bool isTupi = (h.id == PlayerId::Tupi);
    h.attackCooldown = isTupi ? 0.36f : 0.38f;
    h.swingTimer = 0.22f;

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

    SlashArc arc;
    arc.pos = h.pos;
    arc.angle = aimAngle;
    arc.radius = isTupi ? 92.0f : 78.0f;
    arc.color = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    arc.maxLife = 0.20f;
    arc.life = arc.maxLife;
    slashArcs_.push_back(arc);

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
            if (z.type != ZombieType::Zomboss) {
                float kbScale = (z.type == ZombieType::Gargantuar) ? 0.25f : 1.0f;
                z.knockbackVelX = std::max(z.knockbackVelX, kbImpulse * kbScale);
            }
            if (!isTupi && z.type != ZombieType::Zomboss) {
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
        bool hitBoss = (z.type == ZombieType::Zomboss && std::fabs(z.x - center.x) <= 220.0f);
        if (hitBoss || (std::abs(z.row - bomb.row) <= 1 && std::abs(zCol - bomb.col) <= 1)) {
            z.hp -= 520.0f;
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

void ZombieSimulation::DetonatePotatoMine(const PlantEntity& mine) {
    Vector2 center = GetCellCenter(mine.row, mine.col);
    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        if (z.row == mine.row && std::fabs(z.x - center.x) <= CELL_W * 0.95f) {
            z.hp -= 560.0f;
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
    ev.type = ZombieEventType::PotatoExploded;
    ev.pos = center;
    frameEvents_.push_back(ev);
}

void ZombieSimulation::DetonateJalapeno(const PlantEntity& pepper) {
    Vector2 center = GetCellCenter(pepper.row, pepper.col);
    flameRows_.push_back({pepper.row, 0.85f, 0.85f});
    if (hasFog_) {
        fogClearTimer_ = std::max(fogClearTimer_, 10.0f);
    }

    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        if (z.row == pepper.row || z.type == ZombieType::Zomboss) {
            z.hp -= 540.0f;
            z.hitFlash = 1.0f;
            z.chillTimer = 0.0f;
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
    ev.type = ZombieEventType::JalapenoBurned;
    ev.pos = center;
    ev.value = pepper.row;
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

        if (pl.type == PlantType::Jalapeno) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f) {
                pl.exploded = true;
                DetonateJalapeno(pl);
            }
            continue;
        }

        if (pl.type == PlantType::PotatoMine) {
            if (!pl.armed) {
                pl.actionTimer -= dt;
                if (pl.actionTimer <= 0.0f) {
                    pl.armed = true;
                }
            } else {
                for (const auto& z : zombies_) {
                    if (z.hp > 0.0f && z.row == pl.row && std::fabs(z.x - cellPos.x) <= 38.0f) {
                        pl.exploded = true;
                        DetonatePotatoMine(pl);
                        break;
                    }
                }
            }
            continue;
        }

        if (pl.type == PlantType::Sunflower) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f) {
                SpawnSunDirect({cellPos.x, cellPos.y - 16.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                pl.actionTimer = hasSkySun_ ? spec.actionInterval : (spec.actionInterval * 0.78f);
            }
            continue;
        }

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
            bool isBoss = (z.type == ZombieType::Zomboss);
            if (!isBoss && z.row != it->row && std::fabs(z.y - it->pos.y) > CELL_H * 0.42f) continue;

            float dx = z.x - it->pos.x;
            float dy = isBoss ? 0.0f : (z.y - it->pos.y);
            float hitR = z.radius + it->radius;
            if (dx * dx + dy * dy <= hitR * hitR) {
                z.hp -= it->damage;
                z.hitFlash = 1.0f;
                if (it->chillDuration > 0.0f && !isBoss) {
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
    std::vector<std::pair<ZombieType, int>> bossSummons;

    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        z.chillTimer = std::max(0.0f, z.chillTimer - dt);
        z.hitFlash = std::max(0.0f, z.hitFlash - dt * 3.5f);

        // Newspaper Zombie enrages when newspaper shield breaks (< 52% HP)!
        if (z.type == ZombieType::Newspaper && !z.enraged && z.hp < z.maxHp * 0.52f) {
            z.enraged = true;
            z.baseSpeed = 54.0f;
            z.biteDps = 38.0f;
        }

        // Level 5-10 Dr. Zomboss Roof Mecha behavior!
        if (z.type == ZombieType::Zomboss) {
            z.animPhase += dt * 2.8f;
            z.bossActionTimer -= dt;
            if (z.bossActionTimer <= 0.0f) {
                int r1 = static_cast<int>(NextRand() % ROWS);
                int r2 = (r1 + 1 + static_cast<int>(NextRand() % (ROWS - 1))) % ROWS;
                uint32_t roll = NextRand() % 100;
                ZombieType zt = (roll < 30) ? ZombieType::Conehead
                              : ((roll < 62) ? ZombieType::Buckethead
                              : ((roll < 86) ? ZombieType::Football : ZombieType::Newspaper));
                bossSummons.push_back({zt, r1});
                if (z.hp < z.maxHp * 0.6f) {
                    bossSummons.push_back({ZombieType::Conehead, r2});
                }
                // Periodically stomp a forward plant in col 5..7
                for (auto& pl : plants_) {
                    if (pl.hp > 0.0f && pl.col >= 5 && pl.row == r1) {
                        pl.hp = 0.0f;
                        ZombieEvent ev;
                        ev.type = ZombieEventType::PlantEaten;
                        ev.pos = GetCellCenter(pl.row, pl.col);
                        frameEvents_.push_back(ev);
                        break;
                    }
                }
                z.bossActionTimer = (z.hp < z.maxHp * 0.45f) ? 4.2f : 5.6f;
            }
            continue;
        }

        float chillMult = (z.chillTimer > 0.0f) ? 0.50f : 1.0f;
        z.animPhase += dt * ((z.enraged ? 8.5f : 4.5f) * chillMult);
        z.isBiting = false;

        if (z.knockbackVelX > 1.0f) {
            z.x = std::min(LAWN_RIGHT + 36.0f, z.x + z.knockbackVelX * dt);
            z.knockbackVelX *= std::max(0.0f, 1.0f - dt * 8.0f);
        }

        PlantEntity* targetPlant = nullptr;
        for (auto& pl : plants_) {
            if (pl.hp <= 0.0f || pl.exploded || pl.row != z.row) continue;
            // Unarmed or armed Potato Mine gets stepped on, not blocked when armed
            if (pl.type == PlantType::PotatoMine && pl.armed) continue;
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

        for (auto& h : heroes_) {
            if (h.dizzyTimer > 0.0f || h.invulnTimer > 0.0f) continue;
            float dSq = VecDistSq(h.pos, {z.x, z.y});
            float biteR = HERO_RADIUS + z.radius - 4.0f;
            if (dSq <= biteR * biteR) {
                float hitDmg = (z.type == ZombieType::Gargantuar) ? 34.0f : 18.0f;
                h.hp = std::max(0.0f, h.hp - hitDmg);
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

    for (const auto& s : bossSummons) {
        SpawnZombieDirect(s.first, s.second, LAWN_RIGHT - 90.0f);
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
            if (z.type == ZombieType::Zomboss) continue;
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
    if (autoSpawnEnabled_ && hasSkySun_) {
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

void ZombieSimulation::RestoreSpentMowers(int flagNumber) {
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
        rev.value = flagNumber;
        frameEvents_.push_back(rev);
    }
}

ZombieType ZombieSimulation::PickWaveZombie(int flagIndex, bool isHuge) {
    uint32_t r = NextRand() % 100;
    if (mode_ == GameMode::Adventure) {
        int lv = adventureLevel_;
        if (lv <= 2) return ZombieType::Basic;
        if (lv <= 5) return (r < 62) ? ZombieType::Basic : ZombieType::Conehead;
        if (lv <= 10) {
            if (r < 34) return ZombieType::Basic;
            if (r < 74) return ZombieType::Conehead;
            return ZombieType::Buckethead;
        }
        if (lv <= 20) {
            if (r < 24) return ZombieType::Basic;
            if (r < 52) return ZombieType::Conehead;
            if (r < 76) return ZombieType::Newspaper;
            return ZombieType::Buckethead;
        }
        if (lv <= 35) {
            if (r < 16) return ZombieType::Basic;
            if (r < 40) return ZombieType::Conehead;
            if (r < 62) return ZombieType::Newspaper;
            if (r < 80) return ZombieType::Buckethead;
            if (r < 95 || !isHuge) return ZombieType::Football;
            return ZombieType::Gargantuar;
        }
        // Levels 36..50 (Late Fog & Roof): full PvZ chaos + Gargantuars!
        if (r < 12) return ZombieType::Basic;
        if (r < 30) return ZombieType::Conehead;
        if (r < 50) return ZombieType::Newspaper;
        if (r < 72) return ZombieType::Buckethead;
        if (r < 90) return ZombieType::Football;
        return ZombieType::Gargantuar;
    }

    // Classic, SurvivalFixed, and Endless escalation!
    bool allowGarg = (mode_ == GameMode::Endless && flagIndex >= 4) ||
                     (mode_ == GameMode::SurvivalFixed && GetSurvivalModeSpec(survivalId_).isHard && flagIndex >= 3);
    if (flagIndex <= 1) {
        if (r < 42) return ZombieType::Basic;
        if (r < 76) return ZombieType::Conehead;
        if (r < 90) return ZombieType::Newspaper;
        return ZombieType::Football;
    }
    if (flagIndex == 2) {
        if (r < 20) return ZombieType::Basic;
        if (r < 48) return ZombieType::Conehead;
        if (r < 66) return ZombieType::Newspaper;
        if (r < 86) return ZombieType::Buckethead;
        return ZombieType::Football;
    }
    if (allowGarg && isHuge && r >= 86) {
        return ZombieType::Gargantuar;
    }
    if (r < 12) return ZombieType::Basic;
    if (r < 34) return ZombieType::Conehead;
    if (r < 54) return ZombieType::Newspaper;
    if (r < 78) return ZombieType::Buckethead;
    return ZombieType::Football;
}

void ZombieSimulation::SpawnHugeWave(int flagNumber) {
    int count = 8;
    if (mode_ == GameMode::Endless) {
        count = std::min(30, 7 + flagNumber * 3);
    } else if (mode_ == GameMode::SurvivalFixed) {
        bool hard = GetSurvivalModeSpec(survivalId_).isHard;
        count = std::min(26, (hard ? 9 : 7) + flagNumber * 2);
    } else if (mode_ == GameMode::Adventure) {
        count = std::min(22, 6 + (adventureLevel_ / 6) + flagNumber * 2);
    } else {
        count = (flagNumber == 1) ? 7 : 11;
    }

    for (int i = 0; i < count; ++i) {
        int row = (i < ROWS) ? i : static_cast<int>(NextRand() % ROWS);
        float stagger = static_cast<float>(i) * 24.0f + static_cast<float>(NextRand() % 28);
        ZombieType t = PickWaveZombie(flagNumber, true);
        SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f + stagger);
    }

    // Night/Fog Tombstone ambush rises on Huge Waves!
    for (const auto& g : graves_) {
        if ((NextRand() % 100) < 60) {
            Vector2 gp = GetCellCenter(g.row, g.col);
            SpawnZombieDirect((NextRand() % 2 == 0) ? ZombieType::Basic : ZombieType::Conehead, g.row, gp.x);
        }
    }

    // Roof Bungee ambush drop on Huge Waves!
    if (biome_ == LawnBiome::Roof && flagNumber >= 2) {
        int rDrop = static_cast<int>(NextRand() % ROWS);
        SpawnZombieDirect(ZombieType::Conehead, rDrop, GetCellCenter(rDrop, 7).x);
    }

    // Level 5-10 Finale: Spawn Dr. Zomboss on Final Flag!
    if (isBossLevel_ && !bossSpawned_ && flagNumber >= totalFlags_) {
        bossSpawned_ = true;
        SpawnZombieDirect(ZombieType::Zomboss, 2, LAWN_RIGHT - 42.0f);
        ZombieEvent bev;
        bev.type = ZombieEventType::BossSpawned;
        bev.pos = GetCellCenter(2, 8);
        frameEvents_.push_back(bev);
    }

    ZombieEvent ev;
    ev.type = ZombieEventType::HugeWaveStarted;
    ev.pos = {LAWN_LEFT + COLS * CELL_W * 0.5f, LAWN_TOP + ROWS * CELL_H * 0.5f};
    ev.value = flagNumber;
    frameEvents_.push_back(ev);
}

void ZombieSimulation::UpdateWaveDirector(float dt) {
    if (mode_ == GameMode::Classic) {
        if (flagsTriggered_ == 0 && elapsedTime_ >= CLASSIC_FLAG1_TIME) {
            flagsTriggered_ = 1;
            SpawnHugeWave(1);
        }
        if (!finalWaveSpawned_ && elapsedTime_ >= CLASSIC_FINAL_WAVE_TIME) {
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
        } else if (elapsedTime_ < CLASSIC_FLAG1_TIME) {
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
        return;
    }

    // 50-Level Adventure Wave Director (1..4 Flags + longer tactical pacing!)
    int nextFlag = flagsTriggered_ + 1;
    float nextFlagTime = static_cast<float>(nextFlag) * secondsPerFlag_;
    if (nextFlag <= totalFlags_ && elapsedTime_ >= nextFlagTime) {
        flagsTriggered_ = nextFlag;
        if (nextFlag >= totalFlags_) {
            finalWaveSpawned_ = true;
        }
        SpawnHugeWave(nextFlag);
        if (finalWaveSpawned_) return;
    }
    if (finalWaveSpawned_) return;

    zombieSpawnTimer_ -= dt;
    if (zombieSpawnTimer_ > 0.0f) return;

    int row = static_cast<int>(NextRand() % ROWS);
    ZombieType t = (elapsedTime_ < 24.0f) ? ZombieType::Basic : PickWaveZombie(flagsTriggered_ + 1, false);
    SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f);

    float progress = GetWaveProgress();
    zombieSpawnTimer_ = std::max(1.35f, baseSpawnInterval_ * (1.0f - progress * 0.42f));
}

void ZombieSimulation::UpdateEndlessWaveDirector(float dt) {
    // 1. Brief peaceful breather between Survival / Endless Flag waves to plant & harvest Sun!
    if (endlessBreatherTimer_ > 0.0f) {
        endlessBreatherTimer_ = std::max(0.0f, endlessBreatherTimer_ - dt);
        return;
    }

    // 2. If Huge Wave for this Flag has spawned, wait until all zombies are cleared!
    if (endlessHugeSpawned_) {
        if (zombies_.empty()) {
            flagsSurvived_ = endlessFlag_;
            flagsTriggered_ = endlessFlag_;

            int bonusSun = (mode_ == GameMode::SurvivalFixed && GetSurvivalModeSpec(survivalId_).isHard) ? 125 : 100;
            sun_ += bonusSun;
            totalSunCollected_ += bonusSun;

            ZombieEvent cev;
            cev.type = ZombieEventType::EndlessFlagCleared;
            cev.pos = {LAWN_LEFT + COLS * CELL_W * 0.5f, LAWN_TOP + ROWS * CELL_H * 0.5f};
            cev.value = endlessFlag_;
            frameEvents_.push_back(cev);

            // Check Fixed Survival Victory (5 Flags for Normal, 10 Flags for Hard)!
            if (mode_ == GameMode::SurvivalFixed && flagsSurvived_ >= totalFlags_) {
                finalWaveSpawned_ = true;
                phase_ = MatchPhase::Victory;
                return;
            }

            // Every 2nd Flag cleared: repair Spent Lawn Mowers!
            if (endlessFlag_ % 2 == 0) {
                RestoreSpentMowers(endlessFlag_);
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
    if (endlessCycleTimer_ >= secondsPerFlag_) {
        endlessHugeSpawned_ = true;
        flagsTriggered_ = endlessFlag_;
        SpawnHugeWave(endlessFlag_);
        return;
    }

    // 4. Steady escalating stream of zombies during the Flag build-up
    zombieSpawnTimer_ -= dt;
    if (zombieSpawnTimer_ > 0.0f) return;

    int row = static_cast<int>(NextRand() % ROWS);
    ZombieType t = PickWaveZombie(endlessFlag_, false);
    SpawnZombieDirect(t, row, LAWN_RIGHT + 26.0f);

    if (endlessFlag_ >= 4 && (NextRand() % 100) < static_cast<uint32_t>(std::min(65, (endlessFlag_ - 3) * 15))) {
        int row2 = (row + 1 + static_cast<int>(NextRand() % (ROWS - 1))) % ROWS;
        ZombieType t2 = ((NextRand() % 2) == 0) ? ZombieType::Conehead : ZombieType::Buckethead;
        SpawnZombieDirect(t2, row2, LAWN_RIGHT + 54.0f);
    }

    zombieSpawnTimer_ = std::max(0.95f, baseSpawnInterval_ - static_cast<float>(endlessFlag_ - 1) * 0.25f);
}

} // namespace zombie

} // namespace trp
