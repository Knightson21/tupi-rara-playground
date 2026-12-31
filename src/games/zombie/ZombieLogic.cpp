#include "games/zombie/ZombieLogic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>

namespace trp {

namespace zombie {

namespace {

constexpr PlantSpec PLANT_SPECS[TOTAL_PLANT_TYPES] = {
    // 8 Pure Base Seeds (0..7) - Authentic PvZ Fusion Seed Bank!
    {
        PlantType::Sunflower,
        "Bunga Matahari", "Matahari",
        "Menghasilkan +25 Matahari berkala (lebih cepat di Malam!).", "",
        50, 5.0f, 80.0f, 11.0f, {255, 212, 54, 255}, false, FusionTier::Base
    },
    {
        PlantType::Peashooter,
        "Penembak Kacang", "Kacang",
        "Tembak kacang hijau (22 dmg)! +Kacang = Repeater, +Jamur Es = Snow Pea!", "",
        100, 4.5f, 85.0f, 1.45f, {98, 216, 78, 255}, false, FusionTier::Base
    },
    {
        PlantType::IceShroom,
        "Jamur Es", "Jamur Es",
        "Bekukan SEMUA zombie 3.5 detik (+8s dingin, 40 dmg)! Bahan Fusion Es!", "",
        75, 16.0f, 95.0f, 0.55f, {92, 206, 255, 255}, false, FusionTier::Base
    },
    {
        PlantType::WallNut,
        "Kacang Dinding", "Dinding",
        "Perisai keras 380 HP! Dinding sehat + Dinding = Giant Bowling!", "",
        50, 10.0f, 380.0f, 99.0f, {206, 152, 86, 255}, false, FusionTier::Base
    },
    {
        PlantType::CherryBomb,
        "Bom Ceri", "Bom Ceri",
        "Ledakan instan 3x3 (520 dmg) atau Fusion Cherry-shooter / Bomber!", "",
        150, 16.0f, 120.0f, 0.85f, {244, 66, 86, 255}, false, FusionTier::Base
    },
    {
        PlantType::Chomper,
        "Tanaman Pemakan", "Chomper",
        "Melahap 1 zombie langsung (180 dmg ke Boss/Raksasa), kunyah 11 detik!", "",
        150, 7.5f, 140.0f, 11.0f, {178, 86, 232, 255}, false, FusionTier::Base
    },
    {
        PlantType::PotatoMine,
        "Ranjau Kentang", "Kentang",
        "Murah 25 Sun! Aktif 5 detik, meledak 560 dmg saat diinjak!", "",
        25, 12.0f, 80.0f, 5.0f, {194, 148, 92, 255}, false, FusionTier::Base
    },
    {
        PlantType::Jalapeno,
        "Cabai Jalapeno", "Jalapeno",
        "Membakar 1 jalur penuh (540 dmg) & halau Kabut! Bisa di-Fusion!", "",
        125, 19.0f, 120.0f, 0.70f, {246, 82, 46, 255}, false, FusionTier::Base
    },

    // Authentic PvZ Fusion Hybrids (8..36) - 29 Fusions!
    {
        PlantType::Repeater,
        "Repeater", "Repeater",
        "COMMON FUSION: Menembak 2 kacang beruntun (bisa di-Fusion ke Gatling!).",
        "Kacang + Kacang",
        200, 6.5f, 125.0f, 1.48f, {58, 186, 98, 255}, true, FusionTier::Common
    },
    {
        PlantType::SnowPea,
        "Snow Pea", "Snow Pea",
        "COMMON FUSION: Menembak Kacang Es (22 dmg + lambatkan zombie 50%!).",
        "Kacang + Jamur Es",
        175, 6.0f, 125.0f, 1.48f, {86, 212, 255, 255}, true, FusionTier::Common
    },
    {
        PlantType::TwinSunflower,
        "Twin Sunflower", "Kembar",
        "COMMON FUSION: Menghasilkan 2x Matahari (+50 Sun) tiap siklus!",
        "Matahari + Matahari",
        100, 5.0f, 130.0f, 10.5f, {255, 224, 68, 255}, true, FusionTier::Common
    },
    {
        PlantType::PeaSunflower,
        "Sunshooter", "SunShoot",
        "COMMON FUSION: Menembak Sun-Pea emas (26 dmg) & hasilkan +25 Sun!",
        "Kacang + Matahari",
        150, 5.0f, 135.0f, 1.45f, {218, 234, 72, 255}, true, FusionTier::Common
    },
    {
        PlantType::PeaNut,
        "Pea-nut", "Pea-Nut",
        "COMMON FUSION: Perisai 440 HP yang menembak kacang TEMBUS zombie!",
        "Dinding + Kacang",
        150, 7.0f, 440.0f, 1.45f, {188, 182, 86, 255}, true, FusionTier::Common
    },
    {
        PlantType::GatlingPea,
        "Gatling Pea", "Gatling",
        "UPGRADED FUSION: Menembakkan 4 kacang beruntun (bisa di-Fusion lagi!).",
        "Repeater + Kacang / Repeater",
        300, 8.0f, 150.0f, 1.45f, {48, 178, 86, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::SnowRepeater,
        "Snow Repeater", "Snow x2",
        "UPGRADED FUSION: Menembak 2 kacang es beruntun yang membekukan!",
        "Snow Pea + Kacang / Repeater + Jamur Es",
        275, 7.0f, 145.0f, 1.45f, {82, 224, 255, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::CherryPeashooter,
        "Cherry-shooter", "CherryPea",
        "COMMON FUSION: Menembak Peluru Ceri Meledak (65 dmg splash)!",
        "Kacang + Bom Ceri",
        250, 8.0f, 150.0f, 1.70f, {246, 68, 92, 255}, true, FusionTier::Common
    },
    {
        PlantType::FlamePeashooter,
        "Blaze Pea", "BlazePea",
        "COMMON FUSION: Semburan api saat Fusion + Bola Api 58 dmg & halau kabut!",
        "Kacang + Jalapeno",
        225, 8.0f, 150.0f, 1.55f, {255, 118, 42, 255}, true, FusionTier::Common
    },
    {
        PlantType::SunNut,
        "Sun-nut", "Sun-Nut",
        "COMMON FUSION: Dinding emas 440 HP! Hasilkan Sun berkala & saat digigit!",
        "Dinding + Matahari",
        100, 7.0f, 440.0f, 9.5f, {255, 206, 66, 255}, true, FusionTier::Common
    },
    {
        PlantType::FrostNut,
        "Frost-nut", "FrostNut",
        "COMMON FUSION: Dinding es 460 HP! Membekukan penggigit & tembak es!",
        "Dinding + Jamur Es / Snow Pea",
        125, 8.0f, 460.0f, 1.80f, {104, 224, 255, 255}, true, FusionTier::Common
    },
    {
        PlantType::CherryNut,
        "Cherry-nut", "CherryNut",
        "COMMON FUSION: Ledakan Ceri saat Fusion + 460 HP + 3x3 KABOOM saat hancur!",
        "Dinding + Bom Ceri",
        200, 9.0f, 460.0f, 99.0f, {238, 66, 86, 255}, true, FusionTier::Common
    },
    {
        PlantType::JalapenoNut,
        "Flame-nut", "FlameNut",
        "COMMON FUSION: Dinding api 460 HP! Membakar 1 BARIS PENUH saat hancur!",
        "Dinding + Jalapeno",
        175, 9.0f, 460.0f, 99.0f, {252, 92, 46, 255}, true, FusionTier::Common
    },
    {
        PlantType::PotatoNut,
        "Mine-nut", "Mine-Nut",
        "COMMON FUSION: Dinding 440 HP! Gelombang SPUDOW berkala ke depan!",
        "Dinding + Kentang",
        75, 8.0f, 440.0f, 6.5f, {206, 146, 84, 255}, true, FusionTier::Common
    },
    {
        PlantType::PotatoShooter,
        "Potato-shooter", "PotatoPea",
        "COMMON FUSION: Refund +50 Sun! Tembak makin cepat saat zombie dekat + SPUDOW!",
        "Kacang + Kentang",
        125, 6.0f, 130.0f, 1.45f, {214, 162, 98, 255}, true, FusionTier::Common
    },
    {
        PlantType::SunMine,
        "Sun Mine", "SunMine",
        "COMMON FUSION: Ranjau emas cepat aktif (3.5s), meledak + hujan +75 Sun!",
        "Matahari + Kentang",
        75, 10.0f, 95.0f, 3.5f, {255, 212, 74, 255}, true, FusionTier::Common
    },
    {
        PlantType::GiantWallNut,
        "Giant Wall-nut", "GiantNut",
        "COMMON FUSION: Kenari raksasa langsung MENGGELINDING melindas 1 baris!",
        "Dinding (Sehat) + Dinding",
        100, 12.0f, 1200.0f, 99.0f, {222, 166, 94, 255}, true, FusionTier::Common
    },
    {
        PlantType::CherryBomber,
        "Cherry-bomber", "Bomber",
        "SUPER FUSION: Ledakan 3x3 saat Fusion + menembak Bom Ceri 145 dmg luas!",
        "Cherry-shooter + Bom Ceri",
        400, 12.0f, 220.0f, 2.35f, {222, 34, 58, 255}, true, FusionTier::Super
    },
    {
        PlantType::GatlingCherry,
        "Gatling Cherry", "GatCherry",
        "UPGRADED FUSION: Menembakkan 4 Peluru Ceri Meledak sekaligus!",
        "Gatling Pea + Bom Ceri / CherryPea + Repeater",
        450, 10.0f, 200.0f, 1.65f, {244, 54, 72, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::GatlingSnowPea,
        "Gatling Snow Pea", "GatSnow",
        "UPGRADED FUSION: Menembakkan 4 Kacang Es pembeku beruntun super cepat!",
        "Gatling Pea + Jamur Es / Snow x2 + Repeater",
        375, 10.0f, 195.0f, 1.45f, {78, 218, 255, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::GatlingBlaze,
        "Gatling Blaze", "GatBlaze",
        "UPGRADED FUSION: Menembakkan 4 Bola Api Jalapeno penghancur Gargantuar!",
        "Gatling Pea + Jalapeno / BlazePea + Repeater",
        425, 10.0f, 200.0f, 1.55f, {255, 112, 34, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::DoubleSunshooter,
        "Double Sunshooter", "SunShoot2",
        "UPGRADED FUSION: Menembak 2x Sun-Pea emas & menghasilkan +50 Sun!",
        "Sunshooter + Matahari / Kembar + Kacang",
        200, 7.0f, 175.0f, 1.40f, {255, 232, 86, 255}, true, FusionTier::Upgraded
    },
    {
        PlantType::FrostFirePea,
        "Frost-Fire Pea", "FrostFire",
        "SUPER FUSION: Peluru Es & Api Thermal Shock (85 dmg splash + chill)!",
        "Blaze Pea + Jamur Es / Snow Pea + Jalapeno",
        300, 9.0f, 210.0f, 1.45f, {168, 132, 255, 255}, true, FusionTier::Super
    },
    {
        PlantType::FrostSunflower,
        "Frost Sunflower", "FrostSun",
        "COMMON FUSION: Hasilkan +25 Sun + pancarkan aura dingin chill sekitar!",
        "Matahari + Jamur Es",
        125, 6.0f, 135.0f, 10.5f, {124, 224, 248, 255}, true, FusionTier::Common
    },
    {
        PlantType::PeaChomper,
        "Pea-Chomper", "PeaChomp",
        "COMMON FUSION: Melahap zombie & tetap menembak kacang saat mengunyah!",
        "Chomper + Kacang",
        250, 8.0f, 180.0f, 9.5f, {146, 206, 98, 255}, true, FusionTier::Common
    },
    {
        PlantType::NutChomper,
        "Nut-Chomper", "NutChomp",
        "COMMON FUSION: Perisai 520 HP + melahap zombie & pulihkan +100 HP tiap kunyah!",
        "Chomper + Dinding",
        200, 9.0f, 520.0f, 9.5f, {196, 146, 118, 255}, true, FusionTier::Common
    },
    {
        PlantType::SunChomper,
        "Sun-Chomper", "SunChomp",
        "COMMON FUSION: Melahap zombie dan langsung memanen +75 Sun!",
        "Chomper + Matahari",
        200, 8.0f, 185.0f, 9.5f, {248, 202, 74, 255}, true, FusionTier::Common
    },
    {
        PlantType::FrostChomper,
        "Frost-Chomper", "IceChomp",
        "COMMON FUSION: Melahap zombie + embusan es membekukan zombie di depan!",
        "Chomper + Jamur Es",
        225, 8.5f, 190.0f, 9.5f, {104, 214, 255, 255}, true, FusionTier::Common
    },
    {
        PlantType::CherryChomper,
        "Cherry-Chomper", "BoomChomp",
        "SUPER FUSION: Melahap zombie lalu memuntahkan Bom Ceri 110 dmg splash!",
        "Chomper + Bom Ceri",
        300, 10.0f, 220.0f, 8.5f, {236, 56, 86, 255}, true, FusionTier::Super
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
    int idx = std::clamp(static_cast<int>(type), 0, TOTAL_PLANT_TYPES - 1);
    return PLANT_SPECS[idx];
}

bool TryGetFusionResult(PlantType a, PlantType b, PlantType& outFusion) {
    auto matchPair = [&](PlantType x, PlantType y) {
        return (a == x && b == y) || (a == y && b == x);
    };

    // --- Tier 2 / Tier 3 Upgraded & Super Chain Fusions (check higher chains first!) ---
    if (matchPair(PlantType::CherryPeashooter, PlantType::CherryBomb)) {
        outFusion = PlantType::CherryBomber; // SUPER FUSION!
        return true;
    }
    if (matchPair(PlantType::FlamePeashooter, PlantType::IceShroom) ||
        matchPair(PlantType::SnowPea, PlantType::Jalapeno)) {
        outFusion = PlantType::FrostFirePea; // SUPER FUSION: Thermal Shock!
        return true;
    }
    if (matchPair(PlantType::Chomper, PlantType::CherryBomb)) {
        outFusion = PlantType::CherryChomper; // SUPER FUSION!
        return true;
    }
    if (matchPair(PlantType::GatlingPea, PlantType::CherryBomb) ||
        matchPair(PlantType::CherryPeashooter, PlantType::Repeater)) {
        outFusion = PlantType::GatlingCherry;
        return true;
    }
    if (matchPair(PlantType::GatlingPea, PlantType::IceShroom) ||
        matchPair(PlantType::GatlingPea, PlantType::SnowPea) ||
        matchPair(PlantType::SnowRepeater, PlantType::Repeater) ||
        matchPair(PlantType::SnowRepeater, PlantType::SnowPea) ||
        matchPair(PlantType::SnowRepeater, PlantType::Peashooter)) {
        outFusion = PlantType::GatlingSnowPea;
        return true;
    }
    if (matchPair(PlantType::GatlingPea, PlantType::Jalapeno) ||
        matchPair(PlantType::FlamePeashooter, PlantType::Repeater)) {
        outFusion = PlantType::GatlingBlaze;
        return true;
    }
    if (matchPair(PlantType::PeaSunflower, PlantType::Sunflower) ||
        matchPair(PlantType::TwinSunflower, PlantType::Peashooter) ||
        matchPair(PlantType::PeaSunflower, PlantType::Peashooter)) {
        outFusion = PlantType::DoubleSunshooter;
        return true;
    }
    if (matchPair(PlantType::Repeater, PlantType::Repeater) ||
        matchPair(PlantType::Repeater, PlantType::Peashooter)) {
        outFusion = PlantType::GatlingPea;
        return true;
    }
    if (matchPair(PlantType::SnowPea, PlantType::Repeater) ||
        matchPair(PlantType::SnowPea, PlantType::Peashooter) ||
        matchPair(PlantType::SnowPea, PlantType::SnowPea) ||
        matchPair(PlantType::Repeater, PlantType::IceShroom)) {
        outFusion = PlantType::SnowRepeater;
        return true;
    }

    // --- Tier 1 Common Fusions (Authentic PvZ: Fusion Wiki!) ---
    if (matchPair(PlantType::Peashooter, PlantType::Peashooter)) {
        outFusion = PlantType::Repeater; // Authentic PvZ Fusion rule!
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::IceShroom)) {
        outFusion = PlantType::SnowPea; // Authentic PvZ Fusion rule!
        return true;
    }
    if (matchPair(PlantType::Sunflower, PlantType::Sunflower)) {
        outFusion = PlantType::TwinSunflower;
        return true;
    }
    if (matchPair(PlantType::Sunflower, PlantType::IceShroom)) {
        outFusion = PlantType::FrostSunflower;
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::Sunflower)) {
        outFusion = PlantType::PeaSunflower; // Sunshooter!
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::WallNut)) {
        outFusion = PlantType::PeaNut; // Piercing Pea-nut!
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::PotatoMine)) {
        outFusion = PlantType::PotatoShooter;
        return true;
    }
    if (matchPair(PlantType::Sunflower, PlantType::PotatoMine)) {
        outFusion = PlantType::SunMine;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::WallNut)) {
        outFusion = PlantType::GiantWallNut; // Bowling Giant Wall-nut!
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::CherryBomb) ||
        matchPair(PlantType::Repeater, PlantType::CherryBomb)) {
        outFusion = PlantType::CherryPeashooter;
        return true;
    }
    if (matchPair(PlantType::Peashooter, PlantType::Jalapeno) ||
        matchPair(PlantType::Repeater, PlantType::Jalapeno)) {
        outFusion = PlantType::FlamePeashooter;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::Sunflower)) {
        outFusion = PlantType::SunNut;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::IceShroom) ||
        matchPair(PlantType::WallNut, PlantType::SnowPea)) {
        outFusion = PlantType::FrostNut;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::CherryBomb)) {
        outFusion = PlantType::CherryNut;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::Jalapeno)) {
        outFusion = PlantType::JalapenoNut;
        return true;
    }
    if (matchPair(PlantType::WallNut, PlantType::PotatoMine)) {
        outFusion = PlantType::PotatoNut;
        return true;
    }

    // --- Chomper Fusion Family ---
    if (matchPair(PlantType::Chomper, PlantType::Peashooter)) {
        outFusion = PlantType::PeaChomper;
        return true;
    }
    if (matchPair(PlantType::Chomper, PlantType::WallNut)) {
        outFusion = PlantType::NutChomper;
        return true;
    }
    if (matchPair(PlantType::Chomper, PlantType::Sunflower)) {
        outFusion = PlantType::SunChomper;
        return true;
    }
    if (matchPair(PlantType::Chomper, PlantType::IceShroom)) {
        outFusion = PlantType::FrostChomper;
        return true;
    }

    return false;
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
        int c = 5 + static_cast<int>(NextRand() % 4); // Right-side grass columns 5..8 (never in left 4-col pool!)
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

bool ZombieSimulation::IsPoolTile(int row, int col) const {
    // First 4 columns from the left (cols 0..3) across ALL 5 rows are the swimming pool!
    return hasPoolLane_ && row >= 0 && row < ROWS && col >= 0 && col < POOL_COL_COUNT;
}

bool ZombieSimulation::IsPointInPool(Vector2 pos) const {
    if (!hasPoolLane_) return false;
    float poolRight = LAWN_LEFT + POOL_COL_COUNT * CELL_W;
    return pos.x >= LAWN_LEFT - 6.0f && pos.x <= poolRight - 4.0f &&
           pos.y >= LAWN_TOP + 2.0f && pos.y <= LAWN_BOTTOM - 2.0f;
}

bool ZombieSimulation::IsNightAtmosphere() const {
    // Classic PvZ: Night, Pool, Fog, and Level 5-10 Dr. Zomboss Roof Battle are all nighttime!
    return biome_ == LawnBiome::Night ||
           biome_ == LawnBiome::Pool ||
           biome_ == LawnBiome::Fog ||
           (biome_ == LawnBiome::Roof && isBossLevel_);
}

int ZombieSimulation::GetEffectivePlantCost(PlantType type, int row, int col) const {
    int cost = GetPlantSpec(type).sunCost;
    if (IsPoolTile(row, col)) {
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

const PlantEntity* ZombieSimulation::GetPlantAt(int row, int col) const {
    for (const auto& pl : plants_) {
        if (pl.row == row && pl.col == col && !pl.exploded && pl.hp > 0.0f) {
            return &pl;
        }
    }
    return nullptr;
}

bool ZombieSimulation::CanFuseAt(PlantType incoming, int row, int col, PlantType* outResult) const {
    const PlantEntity* existing = GetPlantAt(row, col);
    if (existing == nullptr) return false;
    PlantType fused = PlantType::TwinSunflower;
    if (TryGetFusionResult(existing->type, incoming, fused)) {
        if (outResult) *outResult = fused;
        return true;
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
    bool isBaseSeed = (pIdx >= 0 && pIdx < PLANT_COUNT);
    if (isBaseSeed && hero.seedCooldowns[static_cast<size_t>(pIdx)] > 0.0f) {
        return false;
    }

    PlantEntity* existing = FindPlantAt(row, col);
    if (existing != nullptr) {
        // 1. Wall-Nut first-aid repair! Planting Wall-Nut over a DAMAGED Wall-Nut (<85% HP) heals it to full!
        //    (Planting Wall-Nut over a HEALTHY Wall-Nut fuses into Bowling Giant Wall-nut!)
        if (type == PlantType::WallNut && existing->type == PlantType::WallNut && existing->hp < existing->maxHp * 0.85f) {
            if (sun_ < spec.sunCost) return false;
            sun_ -= spec.sunCost; // Already on LilyPad if in pool!
            existing->hp = existing->maxHp;
            existing->spawnPopTimer = 0.30f;
            if (isBaseSeed) hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
            hero.plantAnimTimer = 0.25f;
            ZombieEvent ev;
            ev.type = ZombieEventType::PlantPlaced;
            ev.pos = GetCellCenter(row, col);
            ev.actor = actor;
            ev.value = pIdx;
            frameEvents_.push_back(ev);
            return true;
        }

        // 2. Instant Combo Bomb Synergies from PvZ Fusion Wiki (Sun Bomb / Sun Pepper)!
        bool sunBombCombo = (existing->type == PlantType::Sunflower && type == PlantType::CherryBomb);
        bool sunPepperCombo = (existing->type == PlantType::Sunflower && type == PlantType::Jalapeno);
        if (sunBombCombo || sunPepperCombo) {
            if (sun_ < spec.sunCost) return false;
            sun_ -= spec.sunCost;
            if (isBaseSeed) hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
            hero.plantAnimTimer = 0.30f;
            Vector2 cPos = GetCellCenter(row, col);
            if (sunBombCombo) {
                DetonateCherryBomb(*existing);
            } else {
                DetonateJalapeno(*existing);
            }
            for (int k = 0; k < 4; ++k) {
                SpawnSunDirect({cPos.x + (k - 1.5f) * 18.0f, cPos.y - 16.0f}, cPos.y + 18.0f, SUN_ORB_VALUE, false);
            }
            existing->exploded = true;
            return true;
        }

        // 3. PvZ Fusion! Planting a compatible seed directly onto an existing plant fuses them!
        PlantType fused = PlantType::TwinSunflower;
        if (TryGetFusionResult(existing->type, type, fused)) {
            int fuseCost = spec.sunCost; // Already on LilyPad if in pool!
            if (sun_ < fuseCost) return false;
            sun_ -= fuseCost;
            if (isBaseSeed) hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
            hero.plantAnimTimer = 0.30f;
            hero.plantsPlanted++;
            totalPlantsPlanted_++;

            const auto& fSpec = GetPlantSpec(fused);
            existing->type = fused;
            existing->maxHp = fSpec.maxHp;
            existing->hp = fSpec.maxHp;
            existing->armed = (fused != PlantType::SunMine);
            existing->burstRemaining = 0;
            existing->actionTimer = (fused == PlantType::SunMine) ? fSpec.actionInterval : 0.40f;
            existing->secondaryTimer = (fused == PlantType::FrostSunflower) ? 2.5f : 4.5f;
            existing->hurtFlash = 0.0f;
            existing->spawnPopTimer = 0.38f;
            existing->shootRecoilTimer = 0.0f;
            existing->rollingX = (fused == PlantType::GiantWallNut) ? GetCellCenter(row, col).x : 0.0f;
            existing->chewTimer = 0.0f;
            existing->altShotToggle = 0;

            // Authentic PvZ Fusion On-Fusion Bonus Effects!
            if (fused == PlantType::PotatoShooter) {
                sun_ += 50; // Wiki: Potato-shooter instantly returns +50 Sun on fusion!
            } else if (fused == PlantType::CherryBomber || fused == PlantType::CherryNut ||
                       fused == PlantType::GatlingCherry) {
                DetonateCherryBomb(*existing); // Wiki: 3x3 Cherry explosion right on fusion!
            } else if (fused == PlantType::FlamePeashooter || fused == PlantType::GatlingBlaze ||
                       fused == PlantType::FrostFirePea) {
                if (hasFog_) fogClearTimer_ = std::max(fogClearTimer_, 6.0f);
                flameRows_.push_back({row, 0.35f, 0.35f});
            }

            ZombieEvent ev;
            ev.type = ZombieEventType::PlantFused;
            ev.pos = GetCellCenter(row, col);
            ev.actor = actor;
            ev.value = static_cast<int>(fused);
            frameEvents_.push_back(ev);
            return true;
        }
        return false;
    }

    int effectiveCost = GetEffectivePlantCost(type, row, col);
    if (sun_ < effectiveCost) {
        return false;
    }

    sun_ -= effectiveCost;
    if (isBaseSeed) hero.seedCooldowns[static_cast<size_t>(pIdx)] = spec.cooldown;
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
    pl.onLilyPad = IsPoolTile(row, col);
    pl.onFlowerPot = (biome_ == LawnBiome::Roof);
    pl.armed = (type != PlantType::PotatoMine && type != PlantType::SunMine);
    if (type == PlantType::Sunflower || type == PlantType::TwinSunflower || type == PlantType::FrostSunflower) {
        pl.actionTimer = hasSkySun_ ? 5.5f : 4.2f;
    } else if (type == PlantType::CherryBomb || type == PlantType::Jalapeno ||
               type == PlantType::IceShroom || type == PlantType::PotatoMine || type == PlantType::SunMine) {
        pl.actionTimer = spec.actionInterval;
    } else {
        pl.actionTimer = 0.45f;
    }
    pl.secondaryTimer = (type == PlantType::FrostSunflower) ? 2.5f : 4.5f;
    pl.animPhase = static_cast<float>(pl.id) * 0.9f;
    pl.spawnPopTimer = 0.34f;
    pl.blinkSeed = static_cast<float>(pl.id) * 1.73f;
    pl.rollingX = (type == PlantType::GiantWallNut) ? GetCellCenter(row, col).x : 0.0f;
    pl.chewTimer = 0.0f;
    pl.altShotToggle = 0;
    plants_.push_back(pl);

    ZombieEvent ev;
    ev.type = ZombieEventType::PlantPlaced;
    ev.pos = GetCellCenter(row, col);
    ev.actor = actor;
    ev.value = pIdx;
    frameEvents_.push_back(ev);
    return true;
}

bool ZombieSimulation::TryPickupOrDropPlant(PlayerId actor, int row, int col) {
    if (phase_ != MatchPhase::Playing) return false;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return false;

    auto& hero = heroes_[static_cast<int>(actor)];

    // Case A: Hero is NOT carrying -> pick up living plant at (row, col)!
    if (!hero.carryingPlant) {
        for (auto it = plants_.begin(); it != plants_.end(); ++it) {
            if (it->row == row && it->col == col && !it->exploded && it->hp > 0.0f) {
                if (it->type == PlantType::CherryBomb || it->type == PlantType::Jalapeno ||
                    it->type == PlantType::IceShroom || it->type == PlantType::GiantWallNut) {
                    return false; // Instant bombs / rolling giant nuts can't be picked up mid-action
                }
                hero.carryingPlant = true;
                hero.carriedType = it->type;
                hero.carriedHp = it->hp;
                hero.carriedMaxHp = it->maxHp;
                hero.carriedArmed = it->armed;
                hero.plantAnimTimer = 0.22f;
                int pickedIdx = static_cast<int>(it->type);
                plants_.erase(it);

                ZombieEvent ev;
                ev.type = ZombieEventType::PlantPickedUp;
                ev.pos = GetCellCenter(row, col);
                ev.actor = actor;
                ev.value = pickedIdx;
                frameEvents_.push_back(ev);
                return true;
            }
        }
        return false;
    }

    // Case B: Hero IS carrying -> FUSE onto compatible plant OR drop onto empty tile!
    if (HasGraveAt(row, col)) return false;

    PlantEntity* existing = FindPlantAt(row, col);
    if (existing != nullptr) {
        PlantType fused = PlantType::TwinSunflower;
        if (TryGetFusionResult(existing->type, hero.carriedType, fused)) {
            const auto& fSpec = GetPlantSpec(fused);
            existing->type = fused;
            existing->maxHp = fSpec.maxHp;
            existing->hp = fSpec.maxHp;
            existing->armed = (fused != PlantType::SunMine);
            existing->burstRemaining = 0;
            existing->actionTimer = (fused == PlantType::SunMine) ? fSpec.actionInterval : 0.35f;
            existing->secondaryTimer = (fused == PlantType::FrostSunflower) ? 2.5f : 4.2f;
            existing->hurtFlash = 0.0f;
            existing->spawnPopTimer = 0.38f;
            existing->shootRecoilTimer = 0.0f;
            existing->rollingX = (fused == PlantType::GiantWallNut) ? GetCellCenter(row, col).x : 0.0f;
            existing->chewTimer = 0.0f;
            existing->altShotToggle = 0;
            hero.carryingPlant = false;
            hero.plantAnimTimer = 0.30f;

            if (fused == PlantType::PotatoShooter) {
                sun_ += 50;
            } else if (fused == PlantType::CherryBomber || fused == PlantType::CherryNut ||
                       fused == PlantType::GatlingCherry) {
                DetonateCherryBomb(*existing);
            } else if (fused == PlantType::FlamePeashooter || fused == PlantType::GatlingBlaze ||
                       fused == PlantType::FrostFirePea) {
                if (hasFog_) fogClearTimer_ = std::max(fogClearTimer_, 6.0f);
                flameRows_.push_back({row, 0.35f, 0.35f});
            }

            ZombieEvent ev;
            ev.type = ZombieEventType::PlantFused;
            ev.pos = GetCellCenter(row, col);
            ev.actor = actor;
            ev.value = static_cast<int>(fused);
            frameEvents_.push_back(ev);
            return true;
        }
        return false; // Occupied by non-compatible plant
    }

    // Empty tile -> place carried plant down!
    PlantEntity pl;
    pl.id = nextId_++;
    pl.type = hero.carriedType;
    pl.row = row;
    pl.col = col;
    pl.hp = hero.carriedHp;
    pl.maxHp = hero.carriedMaxHp;
    pl.armed = hero.carriedArmed;
    pl.onLilyPad = IsPoolTile(row, col);
    pl.onFlowerPot = (biome_ == LawnBiome::Roof);
    pl.actionTimer = (pl.type == PlantType::Sunflower || pl.type == PlantType::TwinSunflower ||
                      pl.type == PlantType::FrostSunflower) ? 4.5f : 0.45f;
    pl.secondaryTimer = (pl.type == PlantType::FrostSunflower) ? 2.5f : 4.5f;
    pl.animPhase = static_cast<float>(pl.id) * 0.9f;
    pl.spawnPopTimer = 0.30f;
    pl.blinkSeed = static_cast<float>(pl.id) * 1.73f;
    plants_.push_back(pl);

    hero.carryingPlant = false;
    hero.plantAnimTimer = 0.24f;

    ZombieEvent ev;
    ev.type = ZombieEventType::PlantPlaced;
    ev.pos = GetCellCenter(row, col);
    ev.actor = actor;
    ev.value = static_cast<int>(pl.type);
    frameEvents_.push_back(ev);
    return true;
}

bool ZombieSimulation::TryShovelPlantAt(PlayerId actor, int row, int col) {
    if (phase_ != MatchPhase::Playing) return false;
    if (row < 0 || row >= ROWS || col < 0 || col >= COLS) return false;

    for (auto it = plants_.begin(); it != plants_.end(); ++it) {
        if (it->row == row && it->col == col && !it->exploded && it->hp > 0.0f) {
            int digType = static_cast<int>(it->type);
            plants_.erase(it);
            sun_ += SHOVEL_REFUND_SUN;
            auto& hero = heroes_[static_cast<int>(actor)];
            hero.swingTimer = 0.22f;

            ZombieEvent ev;
            ev.type = ZombieEventType::PlantShoveled;
            ev.pos = GetCellCenter(row, col);
            ev.actor = actor;
            ev.value = digType;
            frameEvents_.push_back(ev);
            return true;
        }
    }
    return false;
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

int GetZombieArmorStage(ZombieType type, float hpRatio) {
    switch (type) {
        case ZombieType::Conehead:
            if (hpRatio > 0.66f) return 3;
            if (hpRatio > 0.46f) return 2;
            if (hpRatio > 0.34f) return 1;
            return 0;
        case ZombieType::Buckethead:
            if (hpRatio > 0.66f) return 3;
            if (hpRatio > 0.44f) return 2;
            if (hpRatio > 0.28f) return 1;
            return 0;
        case ZombieType::Football:
            if (hpRatio > 0.65f) return 3;
            if (hpRatio > 0.38f) return 2;
            if (hpRatio > 0.16f) return 1;
            return 0;
        case ZombieType::Newspaper:
            if (hpRatio > 0.74f) return 3;
            if (hpRatio > 0.52f) return 2;
            return 0;
        default:
            return 0;
    }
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
    float poolRightX = LAWN_LEFT + POOL_COL_COUNT * CELL_W - 6.0f;
    z.inPool = (hasPoolLane_ && type != ZombieType::Zomboss && x <= poolRightX);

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
    z.lastArmorStage = GetZombieArmorStage(type, 1.0f);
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

    if (cmd.shovelPressed) {
        if (h.carryingPlant) {
            // Shoveling while carrying discards carried plant cleanly for +25 Sun refund!
            h.carryingPlant = false;
            sun_ += SHOVEL_REFUND_SUN;
            h.swingTimer = 0.22f;
            ZombieEvent ev;
            ev.type = ZombieEventType::PlantShoveled;
            ev.pos = h.pos;
            ev.actor = h.id;
            ev.value = static_cast<int>(h.carriedType);
            frameEvents_.push_back(ev);
        } else {
            TryShovelPlantAt(h.id, h.hoverRow, h.hoverCol);
        }
    }

    if (cmd.pickupFusePressed) {
        TryPickupOrDropPlant(h.id, h.hoverRow, h.hoverCol);
    } else if (cmd.plantPressed) {
        if (h.carryingPlant) {
            TryPickupOrDropPlant(h.id, h.hoverRow, h.hoverCol);
        } else {
            TryPlantAt(h.id, static_cast<PlantType>(h.selectedPlant), h.hoverRow, h.hoverCol);
        }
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

void ZombieSimulation::DetonateIceShroom(const PlantEntity& shroom) {
    Vector2 center = GetCellCenter(shroom.row, shroom.col);
    for (auto& z : zombies_) {
        if (z.hp <= 0.0f) continue;
        bool isBoss = (z.type == ZombieType::Zomboss);
        z.hp -= 40.0f;
        z.hitFlash = 1.0f;
        z.freezeTimer = std::max(z.freezeTimer, isBoss ? 1.5f : 3.5f);
        z.chillTimer = std::max(z.chillTimer, isBoss ? 4.0f : 11.5f); // 3.5s solid freeze + 8s chill!
        if (z.hp <= 0.0f) {
            totalZombiesKilled_++;
            ZombieEvent kev;
            kev.type = ZombieEventType::ZombieKilled;
            kev.pos = {z.x, z.y};
            frameEvents_.push_back(kev);
        }
    }

    ZombieEvent ev;
    ev.type = ZombieEventType::IceShroomFrozen;
    ev.pos = center;
    frameEvents_.push_back(ev);
}

void ZombieSimulation::UpdatePlants(float dt) {
    for (auto& pl : plants_) {
        pl.animPhase += dt * 3.8f;
        pl.hurtFlash = std::max(0.0f, pl.hurtFlash - dt * 3.0f);
        pl.shootRecoilTimer = std::max(0.0f, pl.shootRecoilTimer - dt);
        pl.spawnPopTimer = std::max(0.0f, pl.spawnPopTimer - dt);
        pl.sunChargeGlow = std::max(0.0f, pl.sunChargeGlow - dt * 2.5f);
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

        if (pl.type == PlantType::IceShroom) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f) {
                pl.exploded = true;
                DetonateIceShroom(pl);
            }
            continue;
        }

        if (pl.type == PlantType::PotatoMine || pl.type == PlantType::SunMine) {
            if (!pl.armed) {
                pl.actionTimer -= dt;
                if (pl.actionTimer <= 0.0f) {
                    pl.armed = true;
                    pl.spawnPopTimer = 0.36f; // Energetic pop out of the dirt mound!
                }
            } else {
                for (const auto& z : zombies_) {
                    if (z.hp > 0.0f && z.row == pl.row && std::fabs(z.x - cellPos.x) <= 38.0f) {
                        pl.exploded = true;
                        DetonatePotatoMine(pl);
                        if (pl.type == PlantType::SunMine) {
                            // Authentic PvZ Fusion Sun Mine rains +75 Sun on detonation!
                            for (int k = 0; k < 3; ++k) {
                                SpawnSunDirect({cellPos.x + (k - 1) * 18.0f, cellPos.y - 16.0f},
                                               cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                            }
                        }
                        break;
                    }
                }
            }
            continue;
        }

        // Authentic PvZ Fusion Bowling Giant Wall-nut: rolls right down the lane crushing EVERY zombie!
        if (pl.type == PlantType::GiantWallNut) {
            if (pl.rollingX <= 0.0f) pl.rollingX = cellPos.x;
            pl.rollingX += 295.0f * dt;
            pl.animPhase += dt * 7.0f; // Fast rolling spin
            for (auto& z : zombies_) {
                if (z.hp <= 0.0f) continue;
                bool isBoss = (z.type == ZombieType::Zomboss);
                if (!isBoss && z.row != pl.row) continue;
                if (std::fabs(z.x - pl.rollingX) <= z.radius + 30.0f) {
                    z.hp -= 600.0f * dt * 10.0f; // Crushing bowling damage!
                    z.hitFlash = 1.0f;
                    if (!isBoss) z.knockbackVelX = std::max(z.knockbackVelX, 220.0f);
                    if (z.hp <= 0.0f) {
                        totalZombiesKilled_++;
                        ZombieEvent kev;
                        kev.type = ZombieEventType::ZombieKilled;
                        kev.pos = {z.x, z.y};
                        frameEvents_.push_back(kev);
                    }
                }
            }
            if (pl.rollingX > LAWN_RIGHT + 54.0f) {
                pl.exploded = true;
            }
            continue;
        }

        // Pure Sun Producers: Sunflower, TwinSunflower (+50 Sun!), & FrostSunflower (+25 Sun + Chill Aura!)
        if (pl.type == PlantType::Sunflower || pl.type == PlantType::TwinSunflower || pl.type == PlantType::FrostSunflower) {
            pl.actionTimer -= dt;
            if (pl.actionTimer < 1.6f) {
                pl.sunChargeGlow = std::clamp(1.0f - pl.actionTimer / 1.6f, 0.0f, 1.0f);
            }
            if (pl.actionTimer <= 0.0f) {
                if (pl.type == PlantType::TwinSunflower) {
                    SpawnSunDirect({cellPos.x - 10.0f, cellPos.y - 16.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                    SpawnSunDirect({cellPos.x + 10.0f, cellPos.y - 16.0f}, cellPos.y + 20.0f, SUN_ORB_VALUE, false);
                } else {
                    SpawnSunDirect({cellPos.x, cellPos.y - 16.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                }
                pl.shootRecoilTimer = 0.32f;
                pl.sunChargeGlow = 1.0f;
                pl.actionTimer = hasSkySun_ ? spec.actionInterval : (spec.actionInterval * 0.78f);
            }
            if (pl.type == PlantType::FrostSunflower) {
                pl.secondaryTimer -= dt;
                if (pl.secondaryTimer <= 0.0f) {
                    pl.secondaryTimer = 2.6f;
                    constexpr float auraR = 235.0f;
                    for (auto& z : zombies_) {
                        if (z.hp > 0.0f && z.type != ZombieType::Zomboss &&
                            VecDistSq({z.x, z.y}, cellPos) <= auraR * auraR) {
                            z.chillTimer = std::max(z.chillTimer, 4.5f);
                        }
                    }
                }
            }
            continue;
        }

        // Chomper & 5 Chomper Fusions (Devour zombie whole or 180 dmg bite vs Gargantuar/Boss!)
        bool isChomperFamily = (pl.type == PlantType::Chomper || pl.type == PlantType::PeaChomper ||
                                pl.type == PlantType::NutChomper || pl.type == PlantType::SunChomper ||
                                pl.type == PlantType::FrostChomper || pl.type == PlantType::CherryChomper);
        if (isChomperFamily) {
            if (pl.chewTimer > 0.0f) {
                pl.chewTimer = std::max(0.0f, pl.chewTimer - dt);
                if (pl.chewTimer <= 0.0f) {
                    pl.spawnPopTimer = 0.25f;
                    if (pl.type == PlantType::NutChomper) {
                        pl.hp = std::min(pl.maxHp, pl.hp + 100.0f);
                    }
                }
            } else {
                // Find closest zombie directly ahead in row (1.15 tiles reach)
                ZombieEntity* biteTarget = nullptr;
                float bestX = 1e9f;
                for (auto& z : zombies_) {
                    if (z.hp <= 0.0f) continue;
                    bool isBoss = (z.type == ZombieType::Zomboss);
                    if (!isBoss && z.row != pl.row) continue;
                    if (z.x >= cellPos.x - 20.0f && z.x <= cellPos.x + 120.0f && z.x < bestX) {
                        bestX = z.x;
                        biteTarget = &z;
                    }
                }
                if (biteTarget != nullptr) {
                    pl.shootRecoilTimer = 0.35f;
                    bool giant = (biteTarget->type == ZombieType::Gargantuar || biteTarget->type == ZombieType::Zomboss);
                    if (giant) {
                        float biteDmg = (pl.type == PlantType::CherryChomper) ? 220.0f : 180.0f;
                        biteTarget->hp -= biteDmg;
                        biteTarget->hitFlash = 1.0f;
                        pl.chewTimer = 1.6f;
                        ZombieEvent hev;
                        hev.type = ZombieEventType::ZombieHit;
                        hev.pos = {biteTarget->x, biteTarget->y};
                        hev.value = static_cast<int>(biteDmg);
                        frameEvents_.push_back(hev);
                        if (biteTarget->hp <= 0.0f) {
                            totalZombiesKilled_++;
                            ZombieEvent kev;
                            kev.type = ZombieEventType::ZombieKilled;
                            kev.pos = {biteTarget->x, biteTarget->y};
                            frameEvents_.push_back(kev);
                        }
                    } else {
                        biteTarget->hp = 0.0f;
                        totalZombiesKilled_++;
                        ZombieEvent kev;
                        kev.type = ZombieEventType::ZombieKilled;
                        kev.pos = {biteTarget->x, biteTarget->y};
                        frameEvents_.push_back(kev);
                        pl.chewTimer = spec.actionInterval;
                    }

                    ZombieEvent cev;
                    cev.type = ZombieEventType::ChomperDevoured;
                    cev.pos = cellPos;
                    cev.value = static_cast<int>(pl.type);
                    frameEvents_.push_back(cev);

                    // Fusion Chomper devour bonuses!
                    if (pl.type == PlantType::SunChomper) {
                        for (int k = 0; k < 3; ++k) {
                            SpawnSunDirect({cellPos.x + (k - 1) * 16.0f, cellPos.y - 16.0f},
                                           cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                        }
                    } else if (pl.type == PlantType::NutChomper) {
                        pl.hp = std::min(pl.maxHp, pl.hp + 40.0f);
                    } else if (pl.type == PlantType::FrostChomper) {
                        for (auto& oz : zombies_) {
                            if (oz.hp > 0.0f && oz.row == pl.row && oz.x >= cellPos.x - 10.0f && oz.x <= cellPos.x + 225.0f) {
                                oz.hp -= 30.0f;
                                oz.hitFlash = 1.0f;
                                oz.freezeTimer = std::max(oz.freezeTimer, 2.5f);
                                oz.chillTimer = std::max(oz.chillTimer, 6.5f);
                                if (oz.hp <= 0.0f) {
                                    totalZombiesKilled_++;
                                    ZombieEvent kev;
                                    kev.type = ZombieEventType::ZombieKilled;
                                    kev.pos = {oz.x, oz.y};
                                    frameEvents_.push_back(kev);
                                }
                            }
                        }
                    } else if (pl.type == PlantType::CherryChomper) {
                        LawnProjectile cp;
                        cp.kind = ProjKind::CherryPea;
                        cp.row = pl.row;
                        cp.pos = {cellPos.x + 24.0f, cellPos.y - 6.0f};
                        cp.vel = {430.0f, 0.0f};
                        cp.damage = 110.0f;
                        cp.radius = 12.0f;
                        cp.splashRadius = 96.0f;
                        projectiles_.push_back(cp);
                        ZombieEvent pev;
                        pev.type = ZombieEventType::PeaFired;
                        pev.pos = cp.pos;
                        frameEvents_.push_back(pev);
                    }
                }
            }
            // Only PeaChomper continues down to shooter logic (even while chewing!)
            if (pl.type != PlantType::PeaChomper) {
                continue;
            }
        }

        // Dual-Action Fusion Sun Producers: Sunshooter (PeaSunflower), DoubleSunshooter (+50!), & SunNut!
        if (pl.type == PlantType::PeaSunflower || pl.type == PlantType::DoubleSunshooter || pl.type == PlantType::SunNut) {
            pl.secondaryTimer -= dt;
            if (pl.secondaryTimer < 1.5f) {
                pl.sunChargeGlow = std::clamp(1.0f - pl.secondaryTimer / 1.5f, 0.0f, 1.0f);
            }
            if (pl.secondaryTimer <= 0.0f) {
                if (pl.type == PlantType::DoubleSunshooter) {
                    SpawnSunDirect({cellPos.x - 10.0f, cellPos.y - 18.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                    SpawnSunDirect({cellPos.x + 10.0f, cellPos.y - 18.0f}, cellPos.y + 20.0f, SUN_ORB_VALUE, false);
                } else {
                    SpawnSunDirect({cellPos.x, cellPos.y - 18.0f}, cellPos.y + 18.0f, SUN_ORB_VALUE, false);
                }
                pl.shootRecoilTimer = 0.28f;
                pl.sunChargeGlow = 1.0f;
                pl.secondaryTimer = hasSkySun_ ? 10.0f : 8.0f;
            }
        }

        // Fusion Mine-nut (PotatoNut): periodic SPUDOW shockwave against close zombies without dying!
        if (pl.type == PlantType::PotatoNut) {
            pl.secondaryTimer = std::max(0.0f, pl.secondaryTimer - dt);
            if (pl.secondaryTimer <= 0.0f) {
                bool hitAny = false;
                for (auto& z : zombies_) {
                    if (z.hp > 0.0f && z.row == pl.row && std::fabs(z.x - cellPos.x) <= 68.0f) {
                        z.hp -= 190.0f;
                        z.hitFlash = 1.0f;
                        z.knockbackVelX = std::max(z.knockbackVelX, 175.0f);
                        if (z.hp <= 0.0f) {
                            totalZombiesKilled_++;
                            ZombieEvent kev;
                            kev.type = ZombieEventType::ZombieKilled;
                            kev.pos = {z.x, z.y};
                            frameEvents_.push_back(kev);
                        }
                        hitAny = true;
                    }
                }
                if (hitAny) {
                    pl.secondaryTimer = spec.actionInterval;
                    pl.shootRecoilTimer = 0.30f;
                    ZombieEvent ev;
                    ev.type = ZombieEventType::PotatoExploded;
                    ev.pos = cellPos;
                    frameEvents_.push_back(ev);
                }
            }
            continue;
        }

        // Fusion Potato-shooter proximity SPUDOW detonation if zombie steps right onto it!
        if (pl.type == PlantType::PotatoShooter && pl.armed) {
            for (const auto& z : zombies_) {
                if (z.hp > 0.0f && z.row == pl.row && std::fabs(z.x - cellPos.x) <= 34.0f) {
                    pl.exploded = true;
                    DetonatePotatoMine(pl);
                    // Wiki: releases potato puffs burst in lane on detonation!
                    for (int k = 0; k < 4; ++k) {
                        LawnProjectile bp;
                        bp.kind = ProjKind::PotatoPuff;
                        bp.row = pl.row;
                        bp.pos = {cellPos.x + 12.0f + k * 8.0f, cellPos.y - 6.0f + (k - 1.5f) * 7.0f};
                        bp.vel = {510.0f, (k - 1.5f) * 35.0f};
                        bp.damage = 32.0f;
                        bp.radius = 7.5f;
                        projectiles_.push_back(bp);
                    }
                    break;
                }
            }
            if (pl.exploded) continue;
        }

        auto makePlantProjectile = [&](PlantEntity& shooter) -> LawnProjectile {
            LawnProjectile p;
            p.row = shooter.row;
            p.pos = {cellPos.x + 24.0f, cellPos.y - 8.0f};
            p.vel = {470.0f, 0.0f};
            p.damage = 22.0f;

            switch (shooter.type) {
                case PlantType::SnowPea:
                case PlantType::SnowRepeater:
                case PlantType::FrostNut:
                case PlantType::GatlingSnowPea:
                    p.kind = ProjKind::FrostPea;
                    p.chillDuration = 4.8f;
                    break;
                case PlantType::CherryPeashooter:
                case PlantType::GatlingCherry:
                    p.kind = ProjKind::CherryPea;
                    p.damage = 65.0f;
                    p.radius = 10.0f;
                    p.splashRadius = 78.0f;
                    break;
                case PlantType::CherryBomber:
                    p.kind = ProjKind::MegaCherry;
                    p.damage = 145.0f;
                    p.radius = 13.0f;
                    p.vel = {410.0f, 0.0f};
                    p.splashRadius = 112.0f;
                    break;
                case PlantType::FlamePeashooter:
                case PlantType::GatlingBlaze:
                    p.kind = ProjKind::FirePea;
                    p.damage = 58.0f;
                    p.radius = 10.5f;
                    p.splashRadius = 64.0f;
                    break;
                case PlantType::FrostFirePea:
                    shooter.altShotToggle = (shooter.altShotToggle + 1) % 2;
                    p.kind = ProjKind::FrostFirePea;
                    p.damage = 85.0f;
                    p.radius = 11.5f;
                    p.splashRadius = 84.0f;
                    p.chillDuration = 4.8f;
                    break;
                case PlantType::PeaSunflower:
                case PlantType::DoubleSunshooter:
                    p.kind = ProjKind::SunPea;
                    p.damage = 26.0f;
                    p.radius = 8.6f;
                    break;
                case PlantType::PeaNut:
                    p.kind = ProjKind::PiercingPea;
                    p.damage = 24.0f;
                    p.radius = 8.4f;
                    p.piercing = true; // Authentic PvZ Fusion Pea-nut pierces zombies!
                    break;
                case PlantType::PotatoShooter:
                    p.kind = ProjKind::PotatoPuff;
                    p.damage = 30.0f;
                    p.radius = 7.6f;
                    p.pos = {cellPos.x + 20.0f, cellPos.y + 2.0f};
                    break;
                default:
                    p.kind = ProjKind::Pea;
                    break;
            }
            return p;
        };

        // Burst follow-up peas (Repeater x2, SnowRepeater x2, DoubleSunshooter x2, Gatling family x4!)
        if (pl.burstRemaining > 0) {
            pl.burstTimer -= dt;
            if (pl.burstTimer <= 0.0f) {
                LawnProjectile p = makePlantProjectile(pl);
                projectiles_.push_back(p);
                pl.burstRemaining--;
                bool isGatling = (pl.type == PlantType::GatlingPea || pl.type == PlantType::GatlingCherry ||
                                  pl.type == PlantType::GatlingSnowPea || pl.type == PlantType::GatlingBlaze);
                pl.burstTimer = isGatling ? 0.11f : 0.16f;
                pl.shootRecoilTimer = 0.22f;
                ZombieEvent ev;
                ev.type = ZombieEventType::PeaFired;
                ev.pos = p.pos;
                frameEvents_.push_back(ev);
            }
        }

        // All Shooting Plants (Base + Authentic PvZ Fusion!)
        bool isShooter = (pl.type == PlantType::Peashooter || pl.type == PlantType::SnowPea ||
                          pl.type == PlantType::Repeater || pl.type == PlantType::PeaSunflower ||
                          pl.type == PlantType::DoubleSunshooter || pl.type == PlantType::PeaNut ||
                          pl.type == PlantType::GatlingPea || pl.type == PlantType::SnowRepeater ||
                          pl.type == PlantType::CherryPeashooter || pl.type == PlantType::CherryBomber ||
                          pl.type == PlantType::FlamePeashooter || pl.type == PlantType::FrostNut ||
                          pl.type == PlantType::PotatoShooter || pl.type == PlantType::GatlingCherry ||
                          pl.type == PlantType::GatlingSnowPea || pl.type == PlantType::GatlingBlaze ||
                          pl.type == PlantType::FrostFirePea || pl.type == PlantType::PeaChomper);
        if (isShooter) {
            pl.actionTimer -= dt;
            if (pl.actionTimer <= 0.0f && HasZombieAheadInRow(pl.row, cellPos.x)) {
                LawnProjectile p = makePlantProjectile(pl);
                projectiles_.push_back(p);

                if (pl.type == PlantType::Repeater || pl.type == PlantType::SnowRepeater ||
                    pl.type == PlantType::DoubleSunshooter || pl.type == PlantType::FrostFirePea) {
                    pl.burstRemaining = 1;
                    pl.burstTimer = 0.16f;
                } else if (pl.type == PlantType::GatlingPea || pl.type == PlantType::GatlingCherry ||
                           pl.type == PlantType::GatlingSnowPea || pl.type == PlantType::GatlingBlaze) {
                    pl.burstRemaining = 3;
                    pl.burstTimer = 0.11f;
                }
                pl.shootRecoilTimer = 0.26f;

                // Wiki: Potato-shooter ramps fire speed from 1.45s down to 0.48s as zombies approach!
                if (pl.type == PlantType::PotatoShooter) {
                    float minDist = 700.0f;
                    for (const auto& z : zombies_) {
                        if (z.hp > 0.0f && (z.row == pl.row || z.type == ZombieType::Zomboss) && z.x >= cellPos.x - 10.0f) {
                            minDist = std::min(minDist, z.x - cellPos.x);
                        }
                    }
                    float t = std::clamp(minDist / 520.0f, 0.0f, 1.0f);
                    pl.actionTimer = 0.48f + t * 0.97f;
                } else if (pl.type == PlantType::PeaChomper) {
                    pl.actionTimer = 1.55f;
                } else {
                    pl.actionTimer = spec.actionInterval;
                }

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
            if (it->piercing && z.id == it->lastHitZombieId) continue;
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

                // Splash AOE for Fusion CherryPea, MegaCherry, FirePea & FrostFirePea!
                if (it->splashRadius > 0.0f) {
                    float spSq = it->splashRadius * it->splashRadius;
                    float spDmg = it->damage * 0.55f;
                    for (auto& oz : zombies_) {
                        if (&oz == &z || oz.hp <= 0.0f) continue;
                        if (VecDistSq({oz.x, oz.y}, it->pos) <= spSq) {
                            oz.hp -= spDmg;
                            oz.hitFlash = 1.0f;
                            if (it->chillDuration > 0.0f && oz.type != ZombieType::Zomboss) {
                                oz.chillTimer = std::max(oz.chillTimer, it->chillDuration);
                            }
                            if (oz.hp <= 0.0f) {
                                totalZombiesKilled_++;
                                ZombieEvent kev;
                                kev.type = ZombieEventType::ZombieKilled;
                                kev.pos = {oz.x, oz.y};
                                frameEvents_.push_back(kev);
                            }
                        }
                    }
                    if ((it->kind == ProjKind::FirePea || it->kind == ProjKind::FrostFirePea) && hasFog_) {
                        fogClearTimer_ = std::max(fogClearTimer_, 2.5f);
                    }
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

                if (it->piercing) {
                    it->lastHitZombieId = z.id;
                } else {
                    hit = true;
                    break;
                }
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
        z.freezeTimer = std::max(0.0f, z.freezeTimer - dt);
        z.hitFlash = std::max(0.0f, z.hitFlash - dt * 3.5f);
        z.armorBreakFlash = std::max(0.0f, z.armorBreakFlash - dt * 3.5f);

        float hpRatio = std::clamp(z.hp / std::max(1.0f, z.maxHp), 0.0f, 1.0f);

        // Universal PvZ arm-drop threshold at 50% HP (all non-Boss zombies)
        if (z.type != ZombieType::Zomboss && !z.armDropTriggered && hpRatio <= 0.50f) {
            z.armDropTriggered = true;
            ZombieEvent aev;
            aev.type = ZombieEventType::ZombieArmDropped;
            aev.pos = {z.x - 14.0f, z.y - 4.0f};
            aev.value = static_cast<int>(z.type);
            frameEvents_.push_back(aev);
        }

        // 3-stage armor degradation tracking (Conehead, Buckethead, Football, Newspaper)
        int curArmorStage = GetZombieArmorStage(z.type, hpRatio);
        if (curArmorStage < z.lastArmorStage) {
            z.lastArmorStage = curArmorStage;
            z.armorBreakFlash = 1.0f;
            ZombieEvent bev;
            bev.type = ZombieEventType::ZombieArmorBroken;
            bev.pos = {z.x, z.y - 26.0f};
            bev.value = static_cast<int>(z.type);
            frameEvents_.push_back(bev);
        }

        // Newspaper Zombie enrages when newspaper shield breaks (< 52% HP)!
        if (z.type == ZombieType::Newspaper && !z.enraged && z.hp < z.maxHp * 0.52f) {
            z.enraged = true;
            z.baseSpeed = 54.0f;
            z.biteDps = 38.0f;
        }

        // Level 5-10 Dr. Zomboss Roof Mecha behavior!
        if (z.type == ZombieType::Zomboss) {
            if (z.freezeTimer > 0.0f) continue; // Frozen briefly by Ice-shroom!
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

        // Solid ice-block freeze from Ice-shroom / Frost-Chomper: completely stops movement & biting!
        if (z.freezeTimer > 0.0f) {
            z.isBiting = false;
            if (z.knockbackVelX > 1.0f) {
                z.x = std::min(LAWN_RIGHT + 36.0f, z.x + z.knockbackVelX * dt);
                z.knockbackVelX *= std::max(0.0f, 1.0f - dt * 8.0f);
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

        // First 4 columns from left (cols 0..3, ALL 5 rows) are pool: zombies put on ducky tube upon splashing in!
        if (hasPoolLane_) {
            float poolRightX = LAWN_LEFT + POOL_COL_COUNT * CELL_W - 6.0f;
            z.inPool = (z.x <= poolRightX && z.x >= LAWN_LEFT - 10.0f);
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
            z.biteCycleTimer += dt * (z.enraged ? 13.0f : 8.5f) * chillMult;
            float prevHp = targetPlant->hp;
            targetPlant->hp -= z.biteDps * chillMult * dt;
            targetPlant->hurtFlash = 0.65f;

            // Reactive PvZ Fusion Wall-Nut effects when bitten!
            if (targetPlant->type == PlantType::FrostNut) {
                z.chillTimer = std::max(z.chillTimer, 4.0f);
            } else if (targetPlant->type == PlantType::JalapenoNut) {
                z.hp -= 16.0f * dt; // Burns biting zombie!
            } else if (targetPlant->type == PlantType::SunNut &&
                       prevHp > targetPlant->maxHp * 0.5f && targetPlant->hp <= targetPlant->maxHp * 0.5f) {
                Vector2 pPos = GetCellCenter(targetPlant->row, targetPlant->col);
                SpawnSunDirect({pPos.x, pPos.y - 16.0f}, pPos.y + 18.0f, SUN_ORB_VALUE, false);
            }

            if (targetPlant->hp <= 0.0f) {
                if (targetPlant->type == PlantType::CherryNut) {
                    targetPlant->exploded = true;
                    DetonateCherryBomb(*targetPlant);
                } else if (targetPlant->type == PlantType::JalapenoNut) {
                    targetPlant->exploded = true;
                    DetonateJalapeno(*targetPlant);
                } else {
                    ZombieEvent ev;
                    ev.type = ZombieEventType::PlantEaten;
                    ev.pos = GetCellCenter(targetPlant->row, targetPlant->col);
                    frameEvents_.push_back(ev);
                }
            }
        } else {
            z.biteCycleTimer = std::max(0.0f, z.biteCycleTimer - dt * 6.0f);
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
