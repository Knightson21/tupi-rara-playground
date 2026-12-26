#include "games/labirin/LabirinLogic.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace labirin {

namespace {
    bool Overlaps(Rectangle a, Rectangle b) {
        return (a.x < b.x + b.width) && (a.x + a.width > b.x) &&
               (a.y < b.y + b.height) && (a.y + a.height > b.y);
    }

    bool OverlapsExpandedX(Rectangle a, Rectangle b, float eps) {
        return (a.x - eps < b.x + b.width) && (a.x + a.width + eps > b.x) &&
               (a.y < b.y + b.height - 4.0f) && (a.y + a.height > b.y + 4.0f);
    }

    MovingPlatform MakeLift(int channel, Vector2 startPos, Vector2 endPos, Vector2 size, float speed) {
        MovingPlatform mp;
        mp.channel = channel;
        mp.startPos = startPos;
        mp.endPos = endPos;
        mp.size = size;
        mp.speed = speed;
        mp.progress = 0.0f;
        mp.dir = 1.0f;
        mp.pauseTimer = 0.0f;
        mp.rect = {startPos.x, startPos.y, size.x, size.y};
        mp.delta = {0.0f, 0.0f};
        return mp;
    }
}

Color LabirinSimulation::GetChannelColor(int channel) {
    switch (channel) {
        case 0: return {64, 184, 246, 255};  // Cyan Blue
        case 1: return {255, 196, 58, 255};  // Warm Gold
        case 2: return {186, 114, 246, 255}; // Violet
        default: return {84, 224, 134, 255}; // Emerald
    }
}

std::string LabirinSimulation::GetLevelTitle(int index) {
    static const char* TITLES[LEVEL_COUNT] = {
        "Menara Kerja Sama",
        "Jembatan Jurang",
        "Benteng Bertingkat",
        "Lompatan Jamur",
        "Tuas Rahasia",
        "Lift Kerja Sama",
        "Kejar Waktu!",
        "Puncak Istana",
        "Dorong Berdua!",
        "Timbangan Kembar",
        "Tangga Awan",
        "Estafet Lift",
        "Jembatan Bergantian",
        "Bawa Kotak Lift",
        "Istana Pico Park!"
    };
    int clamped = std::clamp(index, 0, LEVEL_COUNT - 1);
    return TITLES[clamped];
}

std::string LabirinSimulation::GetLevelHintPreview(int index) {
    return BuildLevel(std::clamp(index, 0, LEVEL_COUNT - 1)).hint;
}

LabirinSimulation::LabirinSimulation() {
    ResetAll();
}

void LabirinSimulation::ResetAll() {
    allCleared_ = false;
    restartCount_ = 0;
    totalTime_ = 0.0f;
    levelClearFlash_ = 0.0f;
    LoadLevel(0);
}

void LabirinSimulation::LoadLevel(int levelIndex) {
    currentLevel_ = std::clamp(levelIndex, 0, LEVEL_COUNT - 1);
    LevelDefinition def = BuildLevel(currentLevel_);

    levelName_ = def.name;
    levelHint_ = def.hint;
    solids_ = def.solids;
    buttons_ = def.buttons;
    springs_ = def.springs;
    levers_ = def.levers;
    movingPlatforms_ = def.movingPlatforms;
    mechanisms_ = def.mechanisms;
    spikes_ = def.spikes;
    channelActive_ = {false, false, false, false};

    keyPos_ = def.keyPos;
    keyCollected_ = false;
    hasStar_ = def.hasStar;
    starPos_ = def.starPos;
    starCollected_ = false;
    exitDoor_ = def.exitDoor;

    crates_.clear();
    int cid = 1;
    for (const auto& sp : def.crateSpawns) {
        CrateEntity c;
        c.id = cid++;
        c.spawn = sp;
        c.rect = {sp.x, sp.y, CRATE_SIZE, CRATE_SIZE};
        c.heavyTwoPlayer = false;
        crates_.push_back(c);
    }
    for (const auto& sp : def.heavyCrateSpawns) {
        CrateEntity c;
        c.id = cid++;
        c.spawn = sp;
        c.rect = {sp.x, sp.y, CRATE_SIZE, CRATE_SIZE};
        c.heavyTwoPlayer = true;
        crates_.push_back(c);
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = LabirinPlayer{};
        players_[i].id = static_cast<PlayerId>(i);
        players_[i].rect = {def.spawns[i].x, def.spawns[i].y, PLAYER_W, PLAYER_H};
        players_[i].facingX = 1.0f;
    }
}

void LabirinSimulation::RestartCurrentLevel() {
    restartCount_++;
    LoadLevel(currentLevel_);
}

LevelDefinition LabirinSimulation::BuildLevel(int index) {
    LevelDefinition def;

    // Dinding samping + langit-langit (sama untuk semua level)
    def.solids.push_back({0.0f, ROOM_TOP, 20.0f, ROOM_BOTTOM - ROOM_TOP});
    def.solids.push_back({1260.0f, ROOM_TOP, 20.0f, ROOM_BOTTOM - ROOM_TOP});
    def.solids.push_back({0.0f, ROOM_TOP, 1280.0f, 18.0f});

    // Aturan desain (supaya TIDAK PERNAH mustahil atau soft-lock):
    //  * Lompat tunggal = ~120px, lompat dari kepala rekan = ~166px, Jamur Trampolin = ~249px.
    //  * Kotak didorong cukup dengan berjalan, ditarik dengan Aksi 2, dan respawn otomatis bila jatuh.
    //  * Tuas Permanen (Aksi 2) mengunci mekanisme tetap terbuka; Tombol Berwaktu memberi durasi 5.5 dtk.
    //  * Setiap level punya 1 Bintang Rahasia Emas opsional yang selalu aman dijangkau.

    if (index == 0) {
        // LEVEL 1: Menara Kerja Sama (Saling Injak + Kotak & Tombol)
        def.name = "Level 1: Menara Kerja Sama";
        def.hint = "Satu berdiri, satu lompat ke kepala rekan -> ambil Kunci. Dorong kotak ke tombol biru!";

        def.spawns = {Vector2{70.0f, 574.0f}, Vector2{120.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 1240.0f, 54.0f});
        def.solids.push_back({230.0f, 480.0f, 240.0f, 24.0f}); // Balkon kunci (140px)
        def.solids.push_back({948.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({948.0f, 466.0f, 312.0f, 24.0f});

        def.spikes.push_back({{560.0f, 604.0f, 60.0f, 16.0f}});

        def.crateSpawns.push_back({700.0f, 574.0f});
        def.buttons.push_back({0, {846.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({0, MechanismKind::Gate, {956.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {350.0f, 438.0f};
        def.hasStar = true;
        def.starPos = {442.0f, 366.0f}; // Lompat tunggal dari balkon kunci
        def.exitDoor = {1120.0f, 540.0f, 68.0f, 80.0f};

    } else if (index == 1) {
        // LEVEL 2: Jembatan Jurang (2 Kotak + Jembatan + Undakan Saling Injak)
        def.name = "Level 2: Jembatan Jurang";
        def.hint = "Dorong kotak ke tombol biru untuk jembatan. Kunci di balkon atas: Saling Injak dari undakan!";

        def.spawns = {Vector2{50.0f, 574.0f}, Vector2{96.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 420.0f, 54.0f});
        def.solids.push_back({680.0f, 620.0f, 580.0f, 54.0f});

        def.solids.push_back({154.0f, 540.0f, 116.0f, 22.0f});
        def.solids.push_back({300.0f, 400.0f, 140.0f, 24.0f});
        def.solids.push_back({428.0f, 346.0f, 12.0f, 54.0f});

        def.solids.push_back({1090.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1090.0f, 466.0f, 170.0f, 24.0f});

        def.spikes.push_back({{790.0f, 604.0f, 60.0f, 16.0f}});

        def.crateSpawns.push_back({150.0f, 574.0f});
        def.crateSpawns.push_back({880.0f, 574.0f});

        def.buttons.push_back({0, {330.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {440.0f, 620.0f, 240.0f, 24.0f}, 0.0f, false});

        def.buttons.push_back({1, {988.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1098.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {365.0f, 358.0f};
        def.hasStar = true;
        def.starPos = {560.0f, 512.0f}; // Lompat dari tengah jembatan biru
        def.exitDoor = {1160.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 2) {
        // LEVEL 3: Benteng Bertingkat (Estafet Tombol Kembar + Pintu Emas)
        def.name = "Level 3: Benteng Bertingkat";
        def.hint = "Satu tahan tombol biru, rekan menyeberang & tahan tombol seberang. Kunci di balkon, dorong kotak ke tombol emas!";

        def.spawns = {Vector2{70.0f, 574.0f}, Vector2{120.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 460.0f, 54.0f});
        def.solids.push_back({760.0f, 620.0f, 500.0f, 54.0f});

        def.solids.push_back({940.0f, 480.0f, 170.0f, 24.0f});

        def.solids.push_back({1150.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1150.0f, 466.0f, 110.0f, 24.0f});

        def.spikes.push_back({{210.0f, 604.0f, 60.0f, 16.0f}});

        def.crateSpawns.push_back({890.0f, 574.0f});

        def.buttons.push_back({0, {360.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.buttons.push_back({0, {780.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {480.0f, 620.0f, 280.0f, 24.0f}, 0.0f, false});

        def.buttons.push_back({1, {1048.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1158.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {1030.0f, 438.0f};
        def.hasStar = true;
        def.starPos = {110.0f, 482.0f}; // Saling injak di sisi kiri
        def.exitDoor = {1186.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 3) {
        // LEVEL 4: Lompatan Jamur -> memperkenalkan JAMUR TRAMPOLIN!
        def.name = "Level 4: Lompatan Jamur";
        def.hint = "Injak Jamur Trampolin merah untuk melambung tinggi! Dorong kotak ke tombol biru & emas.";

        def.spawns = {Vector2{64.0f, 574.0f}, Vector2{114.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 480.0f, 54.0f});             // Lantai kiri
        def.solids.push_back({740.0f, 620.0f, 520.0f, 54.0f});            // Lantai kanan (jurang 500..740)

        // Balkon tengah tinggi (210px -> mulus dijangkau Jamur Trampolin!)
        def.solids.push_back({240.0f, 410.0f, 220.0f, 24.0f});
        // Balkon kunci kanan tinggi (210px, bebas halangan langit di atas Jamur #2!) + kanopi bintang
        def.solids.push_back({822.0f, 410.0f, 220.0f, 24.0f});
        def.solids.push_back({530.0f, 240.0f, 190.0f, 22.0f});

        // Ruang keluar kanan bawah dengan Pintu Emas
        def.solids.push_back({1110.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1110.0f, 466.0f, 150.0f, 24.0f});

        def.spikes.push_back({{832.0f, 604.0f, 56.0f, 16.0f}});

        // Jamur Trampolin (semua bebas halangan atap di atasnya!)
        def.springs.push_back({{162.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f}); // Naik ke balkon kiri
        def.springs.push_back({{748.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f}); // Naik ke balkon kunci
        def.springs.push_back({{834.0f, 392.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f}); // Naik ke kanopi Bintang!

        def.crateSpawns.push_back({300.0f, 574.0f});
        def.crateSpawns.push_back({912.0f, 574.0f});

        def.buttons.push_back({0, {398.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {500.0f, 620.0f, 240.0f, 24.0f}, 0.0f, false});

        def.buttons.push_back({1, {1006.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1118.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {975.0f, 368.0f};
        def.hasStar = true;
        def.starPos = {625.0f, 198.0f}; // Di atas kanopi tengah!
        def.exitDoor = {1174.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 4) {
        // LEVEL 5: Tuas Rahasia -> memperkenalkan TUAS PERMANEN (Lever, Aksi 2)!
        def.name = "Level 5: Tuas Rahasia";
        def.hint = "Melompat lewat Jamur ke jalur atas & tekan Aksi 2 (G/L/X) di Tuas untuk membuka jalur permanen!";

        def.spawns = {Vector2{64.0f, 574.0f}, Vector2{114.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 450.0f, 54.0f});
        def.solids.push_back({750.0f, 620.0f, 510.0f, 54.0f});

        // Jalur atas terpisah kiri & kanan + pulau kunci di tengah atas (bebas halangan langit atas Jamur!)
        def.solids.push_back({220.0f, 420.0f, 270.0f, 24.0f});
        def.solids.push_back({550.0f, 330.0f, 180.0f, 22.0f}); // Pulau kunci
        def.solids.push_back({832.0f, 420.0f, 228.0f, 24.0f});

        // Ruang keluar kanan bawah dengan Pintu Emas
        def.solids.push_back({1110.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1110.0f, 466.0f, 150.0f, 24.0f});

        def.spikes.push_back({{880.0f, 604.0f, 60.0f, 16.0f}});

        // Jamur naik ke jalur atas kiri & dari jalur atas ke pulau kunci & jalur atas kanan
        def.springs.push_back({{148.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});
        def.springs.push_back({{424.0f, 402.0f, 58.0f, 18.0f}, -690.0f, 0.0f});
        def.springs.push_back({{758.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});

        // Tuas Biru (channel 0 -> buka Jembatan bawah permanen) & Tuas Emas (channel 1 -> buka Pintu Keluar permanen)
        def.levers.push_back({0, {300.0f, 384.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {470.0f, 620.0f, 280.0f, 24.0f}, 0.0f, false});

        def.levers.push_back({1, {965.0f, 384.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1118.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {640.0f, 288.0f};
        def.hasStar = true;
        def.starPos = {1018.0f, 314.0f}; // Lompat dari ujung jalur atas kanan
        def.exitDoor = {1174.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 5) {
        // LEVEL 6: Lift Kerja Sama -> memperkenalkan PLATFORM LIFT BERGERAK (auto & tombol)!
        def.name = "Level 6: Lift Kerja Sama";
        def.hint = "Naiki Lift mendatar melintasi jurang! Dorong kotak ke tombol biru agar Lift vertikal naik-turun ke Kunci & Tuas!";

        def.spawns = {Vector2{54.0f, 574.0f}, Vector2{100.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 350.0f, 54.0f});              // Daratan kiri
        def.solids.push_back({890.0f, 620.0f, 370.0f, 54.0f});             // Daratan kanan (jurang 370..890)

        // Balkon atas kanan untuk Kunci & Tuas Emas (y=360)
        def.solids.push_back({1040.0f, 360.0f, 220.0f, 24.0f});

        // Ruang keluar kanan bawah dengan Pintu Emas
        def.solids.push_back({1110.0f, 384.0f, 44.0f, 106.0f});
        def.solids.push_back({1110.0f, 466.0f, 150.0f, 24.0f});

        // Lift #1: Auto-lift horizontal lebar melintasi jurang (385 -> 745)
        def.movingPlatforms.push_back(MakeLift(-1, {385.0f, 594.0f}, {745.0f, 594.0f}, {132.0f, 22.0f}, 125.0f));
        // Lift #2: Lift vertikal dikendalikan tombol biru (otomatis naik-turun saat aktif -> bebas softlock!)
        def.movingPlatforms.push_back(MakeLift(0, {905.0f, 596.0f}, {905.0f, 366.0f}, {122.0f, 22.0f}, 145.0f));

        def.crateSpawns.push_back({155.0f, 574.0f});
        def.buttons.push_back({0, {262.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f});

        // Tuas Emas di balkon atas membuka Pintu Keluar permanen
        def.levers.push_back({1, {1080.0f, 324.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1118.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {1188.0f, 318.0f};
        def.hasStar = true;
        def.starPos = {630.0f, 488.0f}; // Lompat ke atas saat Lift mendatar melintas tengah jurang!
        def.exitDoor = {1174.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 6) {
        // LEVEL 7: Kejar Waktu! -> memperkenalkan TOMBOL BERWAKTU (Timed Switch, 5.5 detik)!
        def.name = "Level 7: Kejar Waktu!";
        def.hint = "Tombol berwaktu menyala 5.5 detik! Injak lalu lari menyeberang jembatan & gerbang sebelum waktunya habis!";

        def.spawns = {Vector2{60.0f, 574.0f}, Vector2{110.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 420.0f, 54.0f});
        def.solids.push_back({700.0f, 620.0f, 560.0f, 54.0f});

        // Balkon bintang kiri (y=410) & balkon kunci kanan (y=410)
        def.solids.push_back({70.0f, 410.0f, 175.0f, 24.0f});
        def.solids.push_back({835.0f, 410.0f, 190.0f, 24.0f});

        // Ruang keluar kanan bawah dengan Pintu Emas
        def.solids.push_back({1110.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1110.0f, 466.0f, 150.0f, 24.0f});

        def.spikes.push_back({{190.0f, 604.0f, 60.0f, 16.0f}});

        def.springs.push_back({{266.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f}); // Ke balkon Bintang kiri
        def.springs.push_back({{754.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f}); // Ke balkon Kunci kanan

        // Tombol Berwaktu Biru (kiri & kanan jurang, 5.5 dtk -> anti terjebak!)
        def.buttons.push_back({0, {344.0f, 608.0f, 80.0f, 12.0f}, false, 5.5f, 0.0f});
        def.buttons.push_back({0, {708.0f, 608.0f, 80.0f, 12.0f}, false, 5.5f, 0.0f});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {440.0f, 620.0f, 260.0f, 24.0f}, 0.0f, false});

        // Tombol Berwaktu Emas (5.5 dtk -> keduanya punya waktu lapang masuk gerbang!)
        def.buttons.push_back({1, {935.0f, 608.0f, 80.0f, 12.0f}, false, 5.5f, 0.0f});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1118.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {930.0f, 368.0f};
        def.hasStar = true;
        def.starPos = {148.0f, 368.0f};
        def.exitDoor = {1174.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 7) {
        // LEVEL 8: Puncak Istana -> menggabungkan Kotak, Jamur, Tuas, Lift, Tombol Berwaktu!
        def.name = "Level 8: Puncak Istana";
        def.hint = "Kotak -> Jembatan biru, Jamur -> Tuas ungu penggerak Lift Kunci, lalu Kotak #2 buka Gerbang Istana!";

        def.spawns = {Vector2{52.0f, 574.0f}, Vector2{98.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 400.0f, 54.0f});              // Halaman kiri
        def.solids.push_back({680.0f, 620.0f, 580.0f, 54.0f});             // Halaman kanan (jurang 420..680)

        // Menara Tengah (y=415) & Loteng Mahkota atas (y=245) - langit 100% bebas di atas Jamur x=704..762!
        def.solids.push_back({780.0f, 415.0f, 300.0f, 24.0f});
        def.solids.push_back({240.0f, 245.0f, 290.0f, 24.0f});

        // Ruang Takhta Keluar (kanan bawah)
        def.solids.push_back({1126.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1126.0f, 466.0f, 134.0f, 24.0f});

        def.spikes.push_back({{790.0f, 604.0f, 60.0f, 16.0f}});

        // 2 Kotak (Anti soft-lock: jatuh jurang otomatis respawn)
        def.crateSpawns.push_back({165.0f, 574.0f});                       // Kotak #1 -> Tombol Biru (Jembatan)
        def.crateSpawns.push_back({890.0f, 574.0f});                       // Kotak #2 -> Tombol Emas (Gerbang Takhta)

        // Channel 0 (Biru): Jembatan halaman
        def.buttons.push_back({0, {316.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {420.0f, 620.0f, 260.0f, 24.0f}, 0.0f, false});

        // Jamur Trampolin naik ke Menara Tengah (bebas halangan atap maupun Lift!)
        def.springs.push_back({{704.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});

        // Channel 2 (Ungu): Tuas di Menara Tengah menggerakkan Lift Menara (554..684) naik-turun ke Loteng Mahkota!
        def.levers.push_back({2, {1008.0f, 379.0f, 36.0f, 36.0f}, false});
        def.movingPlatforms.push_back(MakeLift(2, {554.0f, 415.0f}, {554.0f, 245.0f}, {130.0f, 22.0f}, 145.0f));

        // Channel 1 (Emas): Tombol Berwaktu Emas (juga bisa ditahan Kotak #2) membuka Gerbang Takhta
        def.buttons.push_back({1, {1022.0f, 608.0f, 80.0f, 12.0f}, false, 5.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1134.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {460.0f, 203.0f};
        def.hasStar = true;
        def.starPos = {296.0f, 203.0f};
        def.exitDoor = {1182.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 8) {
        // LEVEL 9: Dorong Berdua! -> Memperkenalkan KOTAK BERAT "2P" khas Pico Park!
        def.name = "Level 9: Dorong Berdua!";
        def.hint = "Kotak bertanda '2P' hanya bergerak bila didorong Tupi & Rara BERDUA! Dorong ke tombol biru & emas!";

        def.spawns = {Vector2{50.0f, 574.0f}, Vector2{92.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 480.0f, 54.0f});
        def.solids.push_back({740.0f, 620.0f, 520.0f, 54.0f});

        // Balkon Bintang kiri (140px -> Saling Injak!) & Balkon Kunci kanan (140px -> Saling Injak!)
        def.solids.push_back({50.0f, 480.0f, 120.0f, 24.0f});
        def.solids.push_back({780.0f, 480.0f, 160.0f, 24.0f});

        // Ruang keluar kanan
        def.solids.push_back({1120.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1120.0f, 466.0f, 140.0f, 24.0f});

        // 2 Kotak Berat "2P" khas Pico Park!
        def.heavyCrateSpawns.push_back({174.0f, 574.0f});
        def.heavyCrateSpawns.push_back({800.0f, 574.0f});

        def.buttons.push_back({0, {392.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {500.0f, 620.0f, 240.0f, 24.0f}, 0.0f, false});

        def.buttons.push_back({1, {1016.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1128.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {860.0f, 438.0f};
        def.hasStar = true;
        def.starPos = {110.0f, 438.0f};
        def.exitDoor = {1178.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 9) {
        // LEVEL 10: Timbangan Kembar -> Memperkenalkan TOMBOL BERAT "2P" khas Pico Park!
        def.name = "Level 10: Timbangan Kembar";
        def.hint = "Injak tombol lebar '2P' BERDUA bersamaan (2/2) agar jembatan menyala 6 detik, lalu lari menyeberang!";

        def.spawns = {Vector2{54.0f, 574.0f}, Vector2{104.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 420.0f, 54.0f});
        def.solids.push_back({580.0f, 620.0f, 220.0f, 54.0f});
        def.solids.push_back({940.0f, 620.0f, 320.0f, 54.0f});

        // Kanopi Kunci & Bintang di kanan Jamur (langit 100% terbuka di atas Jamur x=584..642!)
        def.solids.push_back({658.0f, 410.0f, 198.0f, 24.0f});
        def.springs.push_back({{584.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});

        // Channel 0 (Biru): Tombol 2P Berwaktu 6 dtk
        def.buttons.push_back({0, {296.0f, 608.0f, 118.0f, 12.0f}, false, 6.0f, 0.0f, 2, 0});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {440.0f, 620.0f, 140.0f, 24.0f}, 0.0f, false});

        // Channel 1 (Emas): Tombol 2P Berwaktu 6 dtk di pulau tengah + tombol bantu di kanan (anti terjebak)
        def.buttons.push_back({1, {656.0f, 608.0f, 118.0f, 12.0f}, false, 6.0f, 0.0f, 2, 0});
        def.buttons.push_back({1, {952.0f, 608.0f, 70.0f, 12.0f}, false, 6.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({1, MechanismKind::Bridge, {800.0f, 620.0f, 140.0f, 24.0f}, 0.0f, false});

        def.keyPos = {756.0f, 368.0f};
        def.hasStar = true;
        def.starPos = {756.0f, 256.0f}; // Saling injak di atas kanopi tengah!
        def.exitDoor = {1154.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 10) {
        // LEVEL 11: Tangga Awan -> Menara Vertikal Pico Park (Saling Injak + Tuas Lift + 3 Jamur Langit!)
        def.name = "Level 11: Tangga Awan";
        def.hint = "Saling injak ke balkon kiri/kanan -> tarik Tuas agar Lift & Jembatan aktif buat rekan naik, lalu Jamur ke Awan!";

        def.spawns = {Vector2{565.0f, 574.0f}, Vector2{625.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 1240.0f, 54.0f});
        def.spikes.push_back({{346.0f, 604.0f, 60.0f, 16.0f}});
        def.spikes.push_back({{874.0f, 604.0f, 60.0f, 16.0f}});

        // Tingkat 1 (y = 480, 140px di atas lantai -> Saling Injak pertama, lalu Lift Tuas bawa rekan naik!)
        def.solids.push_back({40.0f, 480.0f, 260.0f, 24.0f});
        def.solids.push_back({520.0f, 480.0f, 240.0f, 24.0f});
        def.solids.push_back({980.0f, 480.0f, 260.0f, 24.0f});

        // Tingkat 2 Awan Langit (semua 3 Jamur memiliki langit 100% terbuka di atasnya!)
        def.solids.push_back({40.0f, 280.0f, 186.0f, 24.0f});   // Sayap Kunci kiri
        def.solids.push_back({450.0f, 270.0f, 236.0f, 24.0f});  // Balkon Pintu Keluar tengah
        def.solids.push_back({1054.0f, 280.0f, 186.0f, 24.0f}); // Sayap Bintang kanan

        // Tuas Biru & Emas membuka Jembatan Tingkat 1 sekaligus Lift dari lantai dasar (lubang lift 100% terbuka!)
        def.levers.push_back({0, {84.0f, 444.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {300.0f, 480.0f, 120.0f, 24.0f}, 0.0f, false});
        def.movingPlatforms.push_back(MakeLift(0, {424.0f, 598.0f}, {424.0f, 480.0f}, {90.0f, 22.0f}, 135.0f));

        def.levers.push_back({1, {1156.0f, 444.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Bridge, {860.0f, 480.0f, 120.0f, 24.0f}, 0.0f, false});
        def.movingPlatforms.push_back(MakeLift(1, {766.0f, 598.0f}, {766.0f, 480.0f}, {90.0f, 22.0f}, 135.0f));

        // 3 Jamur Trampolin menuju Awan Tingkat 2 (100% bebas benturan atap!)
        def.springs.push_back({{236.0f, 462.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});
        def.springs.push_back({{700.0f, 462.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});
        def.springs.push_back({{986.0f, 462.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});

        def.keyPos = {132.0f, 238.0f};
        def.hasStar = true;
        def.starPos = {1146.0f, 238.0f};
        def.exitDoor = {534.0f, 190.0f, 68.0f, 80.0f};

    } else if (index == 11) {
        // LEVEL 12: Estafet Lift -> 3 Lift Sinkron + Tombol Pilar Tengah!
        def.name = "Level 12: Estafet Lift";
        def.hint = "Naiki 2 Lift mendatar! Satu injak tombol biru di Pilar Tengah agar Lift kanan naik ke Kunci & Tuas Emas!";

        def.spawns = {Vector2{54.0f, 574.0f}, Vector2{104.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 240.0f, 54.0f});
        def.solids.push_back({560.0f, 620.0f, 160.0f, 54.0f});
        def.solids.push_back({1020.0f, 620.0f, 240.0f, 54.0f});

        // Balkon Brankas atas kanan (y = 355)
        def.solids.push_back({830.0f, 355.0f, 186.0f, 24.0f});

        // Ruang keluar kanan bawah
        def.solids.push_back({1144.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1144.0f, 466.0f, 116.0f, 24.0f});

        // 2 Auto Lift horizontal + 1 Vertical Lift tombol biru
        def.movingPlatforms.push_back(MakeLift(-1, {272.0f, 594.0f}, {424.0f, 594.0f}, {126.0f, 22.0f}, 115.0f));
        def.movingPlatforms.push_back(MakeLift(-1, {732.0f, 594.0f}, {884.0f, 594.0f}, {126.0f, 22.0f}, 115.0f));
        def.movingPlatforms.push_back(MakeLift(0, {1026.0f, 596.0f}, {1026.0f, 355.0f}, {112.0f, 22.0f}, 150.0f));

        def.buttons.push_back({0, {600.0f, 608.0f, 80.0f, 12.0f}, false, 8.0f, 0.0f, 1, 0});

        // Tuas Emas di balkon atas membuka Gerbang Keluar permanen
        def.levers.push_back({1, {860.0f, 319.0f, 36.0f, 36.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1152.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {946.0f, 313.0f};
        def.hasStar = true;
        def.starPos = {640.0f, 476.0f}; // Saling injak di Pilar Tengah!
        def.exitDoor = {1188.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 12) {
        // LEVEL 13: Jembatan Bergantian -> Estafet 3 Warna (Biru -> Emas -> Ungu) khas Pico Park!
        def.name = "Level 13: Jembatan Bergantian";
        def.hint = "Estafet tombol Biru -> Emas -> Ungu bersama rekan! Gunakan Jamur di pulau ke-3 untuk ambil Kunci!";

        def.spawns = {Vector2{50.0f, 574.0f}, Vector2{96.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 240.0f, 54.0f});   // Pulau 1
        def.solids.push_back({430.0f, 620.0f, 180.0f, 54.0f});  // Pulau 2
        def.solids.push_back({760.0f, 620.0f, 220.0f, 54.0f});  // Pulau 3
        def.solids.push_back({1120.0f, 620.0f, 140.0f, 54.0f}); // Pulau 4 (Pintu Keluar)

        // Balkon Kunci & Bintang di atas tengah (210px -> Jamur Pulau 3!)
        def.solids.push_back({520.0f, 410.0f, 290.0f, 24.0f});
        def.springs.push_back({{842.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});

        // Channel 0 (Biru): Pulau 1 <-> Pulau 2
        def.buttons.push_back({0, {162.0f, 608.0f, 80.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.buttons.push_back({0, {438.0f, 608.0f, 70.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {260.0f, 620.0f, 170.0f, 24.0f}, 0.0f, false});

        // Channel 1 (Emas): Pulau 2 <-> Pulau 3
        def.buttons.push_back({1, {530.0f, 608.0f, 70.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.buttons.push_back({1, {768.0f, 608.0f, 66.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.mechanisms.push_back({1, MechanismKind::Bridge, {610.0f, 620.0f, 150.0f, 24.0f}, 0.0f, false});

        // Channel 2 (Ungu): Pulau 3 <-> Pulau 4
        def.buttons.push_back({2, {908.0f, 608.0f, 66.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.buttons.push_back({2, {1124.0f, 608.0f, 54.0f, 12.0f}, false, 5.5f, 0.0f, 1, 0});
        def.mechanisms.push_back({2, MechanismKind::Bridge, {980.0f, 620.0f, 140.0f, 24.0f}, 0.0f, false});

        def.keyPos = {715.0f, 368.0f};
        def.hasStar = true;
        def.starPos = {566.0f, 368.0f};
        def.exitDoor = {1184.0f, 540.0f, 66.0f, 80.0f};

    } else if (index == 13) {
        // LEVEL 14: Bawa Kotak Lift -> Dorong kotak melintasi Lift sejajar lantai + Dorong Kotak Berat "2P" bersama!
        def.name = "Level 14: Bawa Kotak Lift";
        def.hint = "Dorong kotak kiri ke Lift rata lantai menuju tombol biru (Lift Kunci), lalu dorong kotak '2P' ke tombol emas!";

        def.spawns = {Vector2{46.0f, 574.0f}, Vector2{92.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 350.0f, 54.0f});   // Lantai kiri (20..370)
        def.solids.push_back({650.0f, 620.0f, 610.0f, 54.0f});  // Lantai kanan (650..1260)

        // Balkon Kunci atas tengah-kanan (y = 368, sejajar dengan ujung atas Vertical Lift!)
        def.solids.push_back({490.0f, 368.0f, 250.0f, 24.0f});

        // Ruang keluar kanan bawah
        def.solids.push_back({1126.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1126.0f, 466.0f, 134.0f, 24.0f});

        // Auto Horizontal Lift SEJAJAR LANTAI (y = 620!) -> kotak meluncur mulus tanpa tersangkut!
        def.movingPlatforms.push_back(MakeLift(-1, {372.0f, 620.0f}, {528.0f, 620.0f}, {120.0f, 22.0f}, 100.0f));
        // Vertical Lift tombol biru di sebelah kiri Kotak 2P (tidak pernah menghalangi dorongan Kotak 2P!)
        def.movingPlatforms.push_back(MakeLift(0, {758.0f, 596.0f}, {758.0f, 368.0f}, {98.0f, 22.0f}, 145.0f));

        def.crateSpawns.push_back({150.0f, 574.0f});
        def.heavyCrateSpawns.push_back({936.0f, 574.0f}); // Area dorong kanan 100% lapang!

        def.buttons.push_back({0, {664.0f, 608.0f, 76.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.buttons.push_back({1, {1034.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1134.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {680.0f, 326.0f};
        def.hasStar = true;
        def.starPos = {550.0f, 326.0f};
        def.exitDoor = {1184.0f, 540.0f, 66.0f, 80.0f};

    } else {
        // LEVEL 15: Istana Pico Park! -> GRAND FINALE 15 STAGE (Kotak 2P + Jamur + Tuas + Lift + Tombol 2P!)
        def.name = "Level 15: Istana Pico Park!";
        def.hint = "FINALE! Dorong Kotak '2P' ke biru -> Jamur ke Tuas ungu -> Lift Kunci -> Injak tombol '2P' Emas berdua!";

        def.spawns = {Vector2{46.0f, 574.0f}, Vector2{90.0f, 574.0f}};

        def.solids.push_back({20.0f, 620.0f, 430.0f, 54.0f});
        def.solids.push_back({670.0f, 620.0f, 590.0f, 54.0f});

        // Balkon Tengah (y=410) & Loteng Mahkota Pico (y=232) - langit 100% bebas di atas Jamur x=696..754!
        def.solids.push_back({768.0f, 410.0f, 242.0f, 24.0f});
        def.solids.push_back({248.0f, 232.0f, 286.0f, 24.0f});

        // Ruang Takhta Keluar
        def.solids.push_back({1126.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({1126.0f, 466.0f, 134.0f, 24.0f});

        def.spikes.push_back({{816.0f, 604.0f, 60.0f, 16.0f}});

        // Babak 1: Kotak Berat "2P" -> Tombol Biru (Jembatan)
        def.heavyCrateSpawns.push_back({154.0f, 574.0f});
        def.buttons.push_back({0, {348.0f, 608.0f, 80.0f, 12.0f}, false, 0.0f, 0.0f, 1, 0});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {450.0f, 620.0f, 220.0f, 24.0f}, 0.0f, false});

        // Babak 2: Jamur Trampolin (696..754) -> Balkon Tengah (768..1010) -> Tuas Ungu -> Lift (556..682) ke Loteng!
        def.springs.push_back({{696.0f, 602.0f, 58.0f, 18.0f}, SPRING_BOUNCE_VEL, 0.0f});
        def.levers.push_back({2, {948.0f, 374.0f, 36.0f, 36.0f}, false});
        def.movingPlatforms.push_back(MakeLift(2, {556.0f, 410.0f}, {556.0f, 232.0f}, {126.0f, 22.0f}, 145.0f));

        // Babak 3: Tombol Berat "2P" Berwaktu Emas (6.5 dtk) -> Gerbang Istana!
        def.buttons.push_back({1, {968.0f, 608.0f, 118.0f, 12.0f}, false, 6.5f, 0.0f, 2, 0});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1134.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {468.0f, 190.0f};
        def.hasStar = true;
        def.starPos = {304.0f, 190.0f};
        def.exitDoor = {1184.0f, 540.0f, 66.0f, 80.0f};
    }

    return def;
}

void LabirinSimulation::CollectSolidColliders(std::vector<Rectangle>& out) const {
    out.clear();
    out.insert(out.end(), solids_.begin(), solids_.end());
    for (const auto& mp : movingPlatforms_) {
        out.push_back(mp.rect);
    }
    for (const auto& m : mechanisms_) {
        if (m.kind == MechanismKind::Gate && m.openAmount < 0.85f) {
            Rectangle gateRect = m.rect;
            gateRect.height = m.rect.height * (1.0f - m.openAmount);
            if (gateRect.height > 4.0f) {
                out.push_back(gateRect);
            }
        } else if (m.kind == MechanismKind::Bridge && m.active) {
            out.push_back(m.rect);
        }
    }
}

bool LabirinSimulation::RectOverlapsAny(Rectangle r, const std::vector<Rectangle>& list, int ignoreCrateIdx) const {
    for (const auto& s : list) {
        if (Overlaps(r, s)) return true;
    }
    for (size_t i = 0; i < crates_.size(); ++i) {
        if (static_cast<int>(i) == ignoreCrateIdx) continue;
        if (Overlaps(r, crates_[i].rect)) return true;
    }
    return false;
}

void LabirinSimulation::Update(float dt, const PlatformerCommand& p1Cmd, const PlatformerCommand& p2Cmd) {
    frameEvents_.clear();
    levelClearFlash_ = std::max(0.0f, levelClearFlash_ - dt * 2.5f);

    if (allCleared_) {
        return;
    }

    totalTime_ += dt;
    std::array<PlatformerCommand, PLAYER_COUNT> cmds = {p1Cmd, p2Cmd};

    // Spring animation decay
    for (auto& sp : springs_) {
        sp.compressTimer = std::max(0.0f, sp.compressTimer - dt);
    }

    UpdateButtonsLeversAndMechanisms(dt, cmds);
    UpdateMovingPlatforms(dt);
    UpdateCrates(dt, cmds);
    UpdatePlayers(dt, cmds);
    UpdateButtonsLeversAndMechanisms(0.0f, cmds); // Immediate post-move button/lever refresh
    CheckHazardsAndObjectives();
}

void LabirinSimulation::UpdateButtonsLeversAndMechanisms(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds) {
    channelActive_ = {false, false, false, false};

    // 1. Pressure, Timed, and Pico Park 2-Player Weight Floor Buttons
    for (auto& btn : buttons_) {
        bool wasPressed = btn.pressed;
        Rectangle sensor{btn.rect.x + 4.0f, btn.rect.y - 6.0f, btn.rect.width - 8.0f, btn.rect.height + 6.0f};
        int weight = 0;

        for (const auto& p : players_) {
            if (Overlaps(p.rect, sensor)) {
                weight++;
            }
        }
        for (const auto& c : crates_) {
            if (Overlaps(c.rect, sensor)) {
                weight++;
            }
        }

        btn.currentWeight = weight;
        int req = std::max(1, btn.requiredWeight);
        bool physPressed = (weight >= req);

        bool isActive = physPressed;
        if (btn.timedDuration > 0.0f) {
            if (physPressed) {
                btn.timerRemaining = btn.timedDuration;
            } else if (dt > 0.0f && btn.timerRemaining > 0.0f) {
                btn.timerRemaining = std::max(0.0f, btn.timerRemaining - dt);
            }
            isActive = physPressed || (btn.timerRemaining > 0.0f);
        }

        btn.pressed = isActive;
        if (isActive && btn.channel >= 0 && btn.channel < 4) {
            channelActive_[btn.channel] = true;
        }
        if (physPressed != wasPressed) {
            LabirinEvent ev;
            ev.type = LabirinEventType::ButtonToggled;
            ev.pos = {btn.rect.x + btn.rect.width * 0.5f, btn.rect.y};
            ev.value = physPressed ? 1 : 0;
            frameEvents_.push_back(ev);
        }
    }

    // 2. Permanent Lever Switches (Action 2 while near lever latches permanently!)
    for (auto& lv : levers_) {
        if (!lv.activated) {
            Rectangle reach{lv.rect.x - 14.0f, lv.rect.y - 10.0f, lv.rect.width + 28.0f, lv.rect.height + 16.0f};
            for (int pIdx = 0; pIdx < PLAYER_COUNT; ++pIdx) {
                if ((cmds[pIdx].action2Pressed || cmds[pIdx].pushHeld) && Overlaps(players_[pIdx].rect, reach)) {
                    lv.activated = true;
                    LabirinEvent ev;
                    ev.type = LabirinEventType::LeverFlipped;
                    ev.pos = {lv.rect.x + lv.rect.width * 0.5f, lv.rect.y + lv.rect.height * 0.5f};
                    ev.actor = players_[pIdx].id;
                    ev.value = lv.channel;
                    frameEvents_.push_back(ev);
                    break;
                }
            }
        }
        if (lv.activated && lv.channel >= 0 && lv.channel < 4) {
            channelActive_[lv.channel] = true;
        }
    }

    // 3. Gates & Bridges
    for (auto& m : mechanisms_) {
        bool active = (m.channel >= 0 && m.channel < 4) ? channelActive_[m.channel] : false;
        m.active = active;
        if (dt > 0.0f) {
            float target = active ? 1.0f : 0.0f;
            float speed = 4.2f;
            if (m.openAmount < target) {
                m.openAmount = std::min(target, m.openAmount + speed * dt);
            } else if (m.openAmount > target) {
                m.openAmount = std::max(target, m.openAmount - speed * dt);
            }
        }
    }
}

void LabirinSimulation::UpdateMovingPlatforms(float dt) {
    if (movingPlatforms_.empty()) return;

    for (auto& mp : movingPlatforms_) {
        Rectangle oldRect = mp.rect;
        float distX = mp.endPos.x - mp.startPos.x;
        float distY = mp.endPos.y - mp.startPos.y;
        float dist = std::sqrt(distX * distX + distY * distY);
        float rate = (dist > 1.0f) ? (mp.speed / dist) : 1.0f;

        if (mp.channel < 0) {
            // Auto-oscillating lift with cozy 0.75s dwell at both endpoints (great for ferrying crates & players!)
            if (mp.pauseTimer > 0.0f) {
                mp.pauseTimer = std::max(0.0f, mp.pauseTimer - dt);
            } else {
                mp.progress += mp.dir * rate * dt;
                if (mp.progress >= 1.0f) {
                    mp.progress = 1.0f;
                    mp.dir = -1.0f;
                    mp.pauseTimer = 0.75f;
                } else if (mp.progress <= 0.0f) {
                    mp.progress = 0.0f;
                    mp.dir = 1.0f;
                    mp.pauseTimer = 0.75f;
                }
            }
        } else {
            // Channel-controlled lift: oscillates smoothly between startPos and endPos while active
            // (so permanent levers or crates on buttons NEVER strand players below!), returning to startPos when off.
            bool active = (mp.channel < 4) ? channelActive_[mp.channel] : false;
            if (active) {
                if (mp.pauseTimer > 0.0f) {
                    mp.pauseTimer = std::max(0.0f, mp.pauseTimer - dt);
                } else {
                    mp.progress += mp.dir * rate * dt;
                    if (mp.progress >= 1.0f) {
                        mp.progress = 1.0f;
                        mp.dir = -1.0f;
                        mp.pauseTimer = 0.75f;
                    } else if (mp.progress <= 0.0f) {
                        mp.progress = 0.0f;
                        mp.dir = 1.0f;
                        mp.pauseTimer = 0.75f;
                    }
                }
            } else {
                mp.pauseTimer = 0.0f;
                mp.dir = 1.0f;
                if (mp.progress > 0.0f) {
                    mp.progress = std::max(0.0f, mp.progress - rate * dt);
                }
            }
        }

        mp.rect.x = mp.startPos.x + distX * mp.progress;
        mp.rect.y = mp.startPos.y + distY * mp.progress;
        mp.rect.width = mp.size.x;
        mp.rect.height = mp.size.y;
        mp.delta = {mp.rect.x - oldRect.x, mp.rect.y - oldRect.y};

        if (std::fabs(mp.delta.x) < 0.0001f && std::fabs(mp.delta.y) < 0.0001f) {
            continue;
        }

        // Smoothly carry any player standing atop this moving platform
        for (auto& p : players_) {
            bool onTop = (std::fabs((p.rect.y + p.rect.height) - oldRect.y) <= 5.5f) &&
                         (p.rect.x + p.rect.width > oldRect.x + 2.0f) &&
                         (p.rect.x < oldRect.x + oldRect.width - 2.0f) &&
                         (p.vel.y >= -10.0f);
            if (onTop) {
                Rectangle nextP = p.rect;
                nextP.x += mp.delta.x;
                nextP.y += mp.delta.y;
                if (!RectOverlapsAny(nextP, solids_)) {
                    p.rect = nextP;
                }
            }
        }

        // Smoothly carry any crate resting atop this moving platform
        for (size_t ci = 0; ci < crates_.size(); ++ci) {
            auto& c = crates_[ci];
            bool onTop = (std::fabs((c.rect.y + c.rect.height) - oldRect.y) <= 5.5f) &&
                         (c.rect.x + c.rect.width > oldRect.x + 2.0f) &&
                         (c.rect.x < oldRect.x + oldRect.width - 2.0f) &&
                         (c.velY >= -10.0f);
            if (onTop) {
                Rectangle nextC = c.rect;
                nextC.x += mp.delta.x;
                nextC.y += mp.delta.y;
                if (!RectOverlapsAny(nextC, solids_, static_cast<int>(ci))) {
                    c.rect = nextC;
                }
            }
        }
    }
}

void LabirinSimulation::UpdateCrates(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds) {
    std::vector<Rectangle> envSolids;
    CollectSolidColliders(envSolids);
    for (const auto& m : mechanisms_) {
        if (m.kind == MechanismKind::Gate) envSolids.push_back(m.rect);
    }

    for (auto& p : players_) p.grabbingCrate = false;

    for (size_t i = 0; i < crates_.size(); ++i) {
        CrateEntity& crate = crates_[i];
        crate.beingPushed = false;
        crate.nudgeShake = std::max(0.0f, crate.nudgeShake - dt * 5.0f);

        float sumDir = 0.0f;
        int contributors = 0;
        std::array<bool, PLAYER_COUNT> contributed = {false, false};
        std::array<float, PLAYER_COUNT> contribDir = {0.0f, 0.0f};

        for (int pIdx = 0; pIdx < PLAYER_COUNT; ++pIdx) {
            auto& p = players_[pIdx];
            const auto& cmd = cmds[pIdx];
            if (!OverlapsExpandedX(p.rect, crate.rect, 10.0f)) continue;
            if (std::fabs(cmd.moveX) < 0.25f) continue;

            float pCenterX = p.rect.x + p.rect.width * 0.5f;
            float cCenterX = crate.rect.x + crate.rect.width * 0.5f;
            bool playerOnLeft = pCenterX < cCenterX;
            float moveSign = (cmd.moveX > 0.0f) ? 1.0f : -1.0f;
            bool pushing = (playerOnLeft && moveSign > 0.0f) || (!playerOnLeft && moveSign < 0.0f);

            if (pushing || cmd.pushHeld) {
                sumDir += moveSign;
                contributors++;
                contributed[pIdx] = true;
                contribDir[pIdx] = moveSign;
                p.grabbingCrate = true;
            }
        }

        // Pico Park Chain-Push support: if partner stands behind/near the pusher and pushes the same way!
        if (contributors == 1) {
            int pusherIdx = contributed[0] ? 0 : 1;
            int helperIdx = 1 - pusherIdx;
            const auto& helperCmd = cmds[helperIdx];
            if (std::fabs(helperCmd.moveX) >= 0.25f) {
                float helperSign = (helperCmd.moveX > 0.0f) ? 1.0f : -1.0f;
                if (helperSign == contribDir[pusherIdx] &&
                    OverlapsExpandedX(players_[helperIdx].rect, players_[pusherIdx].rect, 28.0f)) {
                    sumDir += helperSign;
                    contributors++;
                    players_[helperIdx].grabbingCrate = true;
                }
            }
        }

        int dirSign = 0;
        if (crate.heavyTwoPlayer) {
            if (contributors >= 2 && std::fabs(sumDir) >= 1.5f) {
                dirSign = (sumDir > 0.0f) ? 1 : -1;
            } else if (contributors == 1) {
                // Visual rattle cue: too heavy for 1 player alone!
                crate.nudgeShake = 0.24f;
            }
        } else if (contributors > 0 && std::fabs(sumDir) > 0.5f) {
            dirSign = (sumDir > 0.0f) ? 1 : -1;
        }

        float pushVelX = 0.0f;
        if (dirSign != 0) {
            float speed = (contributors >= 2) ? CRATE_PUSH_SPEED_TEAM : CRATE_PUSH_SPEED;
            pushVelX = speed * static_cast<float>(dirSign);
        }

        if (std::fabs(pushVelX) > 0.1f) {
            float dx = pushVelX * dt;
            Rectangle nextR = crate.rect;
            nextR.x += dx;

            // Gentle 4px step-assist onto flush moving lifts/edges so crates glide without snagging
            bool canMove = !RectOverlapsAny(nextR, envSolids, static_cast<int>(i));
            if (!canMove) {
                Rectangle steppedR = nextR;
                steppedR.y -= 4.0f;
                if (!RectOverlapsAny(steppedR, envSolids, static_cast<int>(i))) {
                    nextR = steppedR;
                    canMove = true;
                }
            }

            if (canMove) {
                crate.beingPushed = true;
                for (auto& p : players_) {
                    bool onTop = (std::fabs((p.rect.y + p.rect.height) - crate.rect.y) < 4.0f) &&
                                 (p.rect.x + p.rect.width > crate.rect.x + 2.0f) &&
                                 (p.rect.x < crate.rect.x + crate.rect.width - 2.0f);
                    if (onTop) {
                        Rectangle pNext = p.rect;
                        pNext.x += dx;
                        if (!RectOverlapsAny(pNext, envSolids)) {
                            p.rect.x += dx;
                        }
                    }
                }
                crate.rect.x = nextR.x;
                crate.rect.y = nextR.y;
            }
        }

        crate.velY = std::min(MAX_FALL_SPEED, crate.velY + GRAVITY * dt);
        float dy = crate.velY * dt;
        crate.rect.y += dy;
        crate.onGround = false;

        for (const auto& s : envSolids) {
            if (Overlaps(crate.rect, s)) {
                if (crate.velY > 0.0f) {
                    crate.rect.y = s.y - crate.rect.height;
                    crate.velY = 0.0f;
                    crate.onGround = true;
                } else if (crate.velY < 0.0f) {
                    crate.rect.y = s.y + s.height;
                    crate.velY = 0.0f;
                }
            }
        }

        for (size_t j = 0; j < crates_.size(); ++j) {
            if (i == j) continue;
            if (Overlaps(crate.rect, crates_[j].rect)) {
                if (crate.velY > 0.0f) {
                    crate.rect.y = crates_[j].rect.y - crate.rect.height;
                    crate.velY = 0.0f;
                    crate.onGround = true;
                }
            }
        }

        // Kotak jatuh ke jurang -> otomatis kembali ke tempat awal (anti soft-lock!)
        if (crate.rect.y > ROOM_BOTTOM + 40.0f) {
            LabirinEvent ev;
            ev.type = LabirinEventType::CrateRespawned;
            ev.pos = {crate.rect.x + crate.rect.width * 0.5f, ROOM_BOTTOM - 10.0f};
            frameEvents_.push_back(ev);
            crate.rect = {crate.spawn.x, crate.spawn.y, CRATE_SIZE, CRATE_SIZE};
            crate.velY = 0.0f;
        }
    }
}

void LabirinSimulation::UpdatePlayers(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds) {
    std::vector<Rectangle> envSolids;
    CollectSolidColliders(envSolids);

    std::array<float, PLAYER_COUNT> deltaX = {0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> prevBottom = {
        players_[0].rect.y + players_[0].rect.height,
        players_[1].rect.y + players_[1].rect.height
    };
    std::array<bool, PLAYER_COUNT> wasStandingOnPartner = {
        players_[0].standingOnPartner,
        players_[1].standingOnPartner
    };

    // 1. Horizontal movement + jump timers
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        const auto& cmd = cmds[i];

        if (cmd.jumpPressed) {
            p.jumpBufferTimer = JUMP_BUFFER_TIME;
        } else {
            p.jumpBufferTimer = std::max(0.0f, p.jumpBufferTimer - dt);
        }

        if (p.onGround || p.standingOnPartner) {
            p.coyoteTimer = COYOTE_TIME;
        } else {
            p.coyoteTimer = std::max(0.0f, p.coyoteTimer - dt);
        }

        if (p.jumpBufferTimer > 0.0f && p.coyoteTimer > 0.0f) {
            p.vel.y = PLAYER_JUMP_VEL;
            p.onGround = false;
            p.standingOnPartner = false;
            p.jumpBufferTimer = 0.0f;
            p.coyoteTimer = 0.0f;

            LabirinEvent ev;
            ev.type = LabirinEventType::PlayerJumped;
            ev.pos = {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height};
            ev.actor = p.id;
            frameEvents_.push_back(ev);
        }

        float moveX = std::clamp(cmd.moveX, -1.0f, 1.0f);
        p.isMoving = std::fabs(moveX) > 0.12f;
        p.pushingCrate = false;

        if (p.isMoving) {
            p.facingX = (moveX > 0.0f) ? 1.0f : -1.0f;
            p.vel.x = moveX * (p.grabbingCrate ? std::min(PLAYER_MOVE_SPEED, CRATE_PUSH_SPEED) : PLAYER_MOVE_SPEED);
            p.walkPhase += dt * (0.9f + 0.4f * std::fabs(moveX));
        } else {
            p.vel.x = 0.0f;
            p.walkPhase += dt;
        }

        float oldX = p.rect.x;
        p.rect.x += p.vel.x * dt;

        for (const auto& s : envSolids) {
            if (Overlaps(p.rect, s)) {
                if (p.vel.x > 0.0f) {
                    p.rect.x = s.x - p.rect.width;
                } else if (p.vel.x < 0.0f) {
                    p.rect.x = s.x + s.width;
                }
            }
        }

        for (const auto& c : crates_) {
            if (Overlaps(p.rect, c.rect)) {
                if (p.vel.x > 0.0f) {
                    p.rect.x = c.rect.x - p.rect.width;
                    p.pushingCrate = true;
                } else if (p.vel.x < 0.0f) {
                    p.rect.x = c.rect.x + c.rect.width;
                    p.pushingCrate = true;
                }
            }
        }

        deltaX[i] = p.rect.x - oldX;
    }

    // 2. Carry riding player horizontally if standing on partner's head
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        int other = 1 - i;
        if (wasStandingOnPartner[i] && std::fabs(deltaX[other]) > 0.001f) {
            Rectangle carried = players_[i].rect;
            carried.x += deltaX[other];
            if (!RectOverlapsAny(carried, envSolids)) {
                players_[i].rect.x = carried.x;
            }
        }
    }

    // 3. Vertical gravity + solid/crate collisions
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        p.vel.y = std::min(MAX_FALL_SPEED, p.vel.y + GRAVITY * dt);
        p.rect.y += p.vel.y * dt;
        p.onGround = false;
        p.standingOnPartner = false;

        for (const auto& s : envSolids) {
            if (Overlaps(p.rect, s)) {
                if (p.vel.y >= 0.0f) {
                    p.rect.y = s.y - p.rect.height;
                    p.vel.y = 0.0f;
                    p.onGround = true;
                } else {
                    p.rect.y = s.y + s.height;
                    p.vel.y = 0.0f;
                }
            }
        }

        for (const auto& c : crates_) {
            if (Overlaps(p.rect, c.rect)) {
                if (p.vel.y >= 0.0f) {
                    p.rect.y = c.rect.y - p.rect.height;
                    p.vel.y = 0.0f;
                    p.onGround = true;
                } else {
                    p.rect.y = c.rect.y + c.rect.height;
                    p.vel.y = 0.0f;
                }
            }
        }
    }

    // 4. Head-Stacking resolution
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& top = players_[i];
        const auto& bottom = players_[1 - i];

        if (top.vel.y < 0.0f) continue;

        bool horizAligned = (top.rect.x + top.rect.width > bottom.rect.x + 1.0f) &&
                            (top.rect.x < bottom.rect.x + bottom.rect.width - 1.0f);
        float newBottom = top.rect.y + top.rect.height;
        bool crossedHead = (prevBottom[i] <= bottom.rect.y + 18.0f) &&
                           (newBottom >= bottom.rect.y - 1.0f) &&
                           (newBottom <= bottom.rect.y + 30.0f);

        if (horizAligned && crossedHead) {
            top.rect.y = bottom.rect.y - top.rect.height;
            top.vel.y = 0.0f;
            top.standingOnPartner = true;
            top.onGround = true;
        }
    }

    // 5. Mushroom Spring Pads -> high bouncy launch!
    for (auto& p : players_) {
        if (p.vel.y < -40.0f) continue;
        Rectangle feet{p.rect.x + 3.0f, p.rect.y + p.rect.height - 10.0f, p.rect.width - 6.0f, 12.0f};
        for (auto& sp : springs_) {
            if (Overlaps(feet, sp.rect)) {
                p.rect.y = sp.rect.y - p.rect.height;
                p.vel.y = sp.bounceVel;
                p.onGround = false;
                p.standingOnPartner = false;
                p.coyoteTimer = 0.0f;
                sp.compressTimer = 0.35f;

                LabirinEvent ev;
                ev.type = LabirinEventType::SpringBounced;
                ev.pos = {sp.rect.x + sp.rect.width * 0.5f, sp.rect.y};
                ev.actor = p.id;
                frameEvents_.push_back(ev);
                break;
            }
        }
    }
}

void LabirinSimulation::CheckHazardsAndObjectives() {
    // 1. Spikes & Bottom Pits -> Instant Level Restart
    for (const auto& p : players_) {
        if (p.rect.y > ROOM_BOTTOM + 6.0f) {
            LabirinEvent ev;
            ev.type = LabirinEventType::LevelRestarted;
            ev.pos = {p.rect.x + p.rect.width * 0.5f, ROOM_BOTTOM - 16.0f};
            ev.actor = p.id;
            frameEvents_.push_back(ev);
            RestartCurrentLevel();
            return;
        }

        Rectangle hurtBox{p.rect.x + 5.0f, p.rect.y + 4.0f, p.rect.width - 10.0f, p.rect.height - 6.0f};
        for (const auto& sp : spikes_) {
            if (Overlaps(hurtBox, sp.rect)) {
                LabirinEvent ev;
                ev.type = LabirinEventType::LevelRestarted;
                ev.pos = {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height * 0.5f};
                ev.actor = p.id;
                frameEvents_.push_back(ev);
                RestartCurrentLevel();
                return;
            }
        }
    }

    // 2. Golden Key Pickup
    if (!keyCollected_) {
        Rectangle keyBox{keyPos_.x - 16.0f, keyPos_.y - 16.0f, 32.0f, 32.0f};
        for (const auto& p : players_) {
            if (Overlaps(p.rect, keyBox)) {
                keyCollected_ = true;
                LabirinEvent ev;
                ev.type = LabirinEventType::KeyCollected;
                ev.pos = keyPos_;
                ev.actor = p.id;
                frameEvents_.push_back(ev);
                break;
            }
        }
    }

    // 3. Optional Secret Gold Star Pickup
    if (hasStar_ && !starCollected_) {
        Rectangle starBox{starPos_.x - 18.0f, starPos_.y - 18.0f, 36.0f, 36.0f};
        for (const auto& p : players_) {
            if (Overlaps(p.rect, starBox)) {
                starCollected_ = true;
                LabirinEvent ev;
                ev.type = LabirinEventType::StarCollected;
                ev.pos = starPos_;
                ev.actor = p.id;
                ev.value = currentLevel_;
                frameEvents_.push_back(ev);
                break;
            }
        }
    }

    // 4. Exit Door (requires Key Collected AND both players inside!)
    for (auto& p : players_) {
        p.inExitDoor = Overlaps(p.rect, exitDoor_);
    }

    if (keyCollected_ && players_[0].inExitDoor && players_[1].inExitDoor) {
        if (currentLevel_ + 1 < LEVEL_COUNT) {
            LabirinEvent ev;
            ev.type = LabirinEventType::LevelCleared;
            ev.pos = {exitDoor_.x + exitDoor_.width * 0.5f, exitDoor_.y + exitDoor_.height * 0.5f};
            ev.value = currentLevel_ + 1; // 1-indexed level just cleared
            frameEvents_.push_back(ev);
            levelClearFlash_ = 1.0f;
            LoadLevel(currentLevel_ + 1);
        } else {
            allCleared_ = true;
            LabirinEvent ev;
            ev.type = LabirinEventType::AllLevelsCleared;
            ev.pos = {exitDoor_.x + exitDoor_.width * 0.5f, exitDoor_.y + exitDoor_.height * 0.5f};
            ev.value = LEVEL_COUNT;
            frameEvents_.push_back(ev);
        }
    }
}

const LabirinPlayer& LabirinSimulation::GetPlayer(PlayerId id) const {
    return players_[static_cast<int>(id)];
}

LabirinPlayer& LabirinSimulation::GetPlayerMutable(PlayerId id) {
    return players_[static_cast<int>(id)];
}

} // namespace labirin

} // namespace trp
