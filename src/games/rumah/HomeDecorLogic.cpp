#include "games/rumah/HomeDecorLogic.hpp"

#include <algorithm>
#include <array>
#include <set>

namespace trp::home {

namespace {

constexpr std::array<FurnitureDef, static_cast<size_t>(FurnitureId::Count)> kFurnitureCatalog{{
    // --- Starter Pack (14 Gratis) ---
    {FurnitureId::Wardrobe3D,   "Lemari Kostum 3D",   "Buka ruang ganti 3D",    FurnitureCategory::Utilitas, InteractAction::OpenWardrobe, 2, 1,  0, 120, false, 0},
    {FurnitureId::CozySofa,     "Sofa Krem 2P",       "Duduk santai berdua",    FurnitureCategory::Duduk,    InteractAction::Sit,          2, 1,  0,  90, false, 2},
    {FurnitureId::WoodChair,    "Kursi Kayu",         "Kursi nyaman 1 orang",   FurnitureCategory::Duduk,    InteractAction::Sit,          1, 1,  0,  55, false, 1},
    {FurnitureId::TupiBed,      "Kasur Tupai",        "Tidur nyenyak Zzz",      FurnitureCategory::Tidur,    InteractAction::Sleep,        2, 1,  0,  95, false, 1},
    {FurnitureId::RaraBed,      "Kasur Kelinci",      "Tidur nyenyak Zzz",      FurnitureCategory::Tidur,    InteractAction::Sleep,        2, 1,  0,  95, false, 1},
    {FurnitureId::CoffeeTable,  "Meja Tamu Kayu",     "Nikmati teh hangat",     FurnitureCategory::Meja,     InteractAction::TeaSnack,     2, 1,  0,  65, false, 0},
    {FurnitureId::DiningTable,  "Meja Makan Bundar",  "Makan kue bareng 2P",    FurnitureCategory::Meja,     InteractAction::TeaSnack,     2, 2,  0,  85, false, 0},
    {FurnitureId::Bookshelf,    "Rak Buku Cerita",    "Baca dongeng taman",     FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 2, 1,  0,  80, false, 0},
    {FurnitureId::FloorLamp,    "Lampu Lantai",       "Sakelar cahaya hangat",  FurnitureCategory::Lampu,    InteractAction::ToggleLight,  1, 1,  0,  70, false, 0},
    {FurnitureId::PottedPlant,  "Tanaman Monstera",   "Hijau segar alami",      FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 1, 1,  0,  60, false, 0},
    {FurnitureId::RetroTV,      "TV Retro Tabung",    "Nonton kartun bareng",   FurnitureCategory::Hiburan,  InteractAction::ToggleMedia,  2, 1,  0, 100, false, 0},
    {FurnitureId::KitchenStove, "Kompor & Teko Teh",  "Masak teh manis hangat", FurnitureCategory::Utilitas, InteractAction::ToggleMedia,  2, 1,  0,  95, false, 0},
    {FurnitureId::RoundRug,     "Karpet Bulat",       "Alas empuk bawah meja",  FurnitureCategory::Karpet,   InteractAction::None,         2, 2,  0,  65, true,  0},
    {FurnitureId::WallClock,    "Jam Pendulum",       "Jam kayu klasik",        FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 1, 1,  0,  70, false, 0},

    // --- Katalog Bintang Taman (14 Unlockable) ---
    {FurnitureId::PlushSofa,    "Sofa Beludru Royal", "Sofa mewah untuk 2P",    FurnitureCategory::Duduk,    InteractAction::Sit,          2, 1, 20, 150, false, 2},
    {FurnitureId::BeanBag,      "Beanbag Awan",       "Empuk melayang",         FurnitureCategory::Duduk,    InteractAction::Sit,          1, 1, 10,  95, false, 1},
    {FurnitureId::BunkBed,      "Kasur Tingkat",      "Kasur bertingkat 2P",    FurnitureCategory::Tidur,    InteractAction::Sleep,        2, 1, 30, 165, false, 2},
    {FurnitureId::Fireplace,    "Perapian Bata",      "Api hangat menyala",     FurnitureCategory::Lampu,    InteractAction::ToggleLight,  2, 1, 35, 185, false, 0},
    {FurnitureId::Gramophone,   "Gramofon Musik",     "Putar melodi taman",     FurnitureCategory::Hiburan,  InteractAction::ToggleMedia,  1, 1, 25, 145, false, 0},
    {FurnitureId::ArcadeCab,    "Mesin Arcade Mini",  "Main retro di rumah",    FurnitureCategory::Hiburan,  InteractAction::ToggleMedia,  1, 1, 35, 170, false, 0},
    {FurnitureId::GrandPiano,   "Piano Kayu Mini",    "Mainkan nada ceria",     FurnitureCategory::Hiburan,  InteractAction::ToggleMedia,  2, 1, 40, 195, false, 0},
    {FurnitureId::Aquarium,     "Akuarium Ikan Mas",  "Ikan hias berenang",     FurnitureCategory::Dekorasi, InteractAction::ToggleLight,  2, 1, 30, 160, false, 0},
    {FurnitureId::SakuraBonsai, "Bonsai Sakura",      "Kelopak semi lembut",    FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 1, 1, 20, 130, false, 0},
    {FurnitureId::ArtEasel,     "Kanvas Lukis",       "Pojok lukis kreatif",    FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 1, 1, 15, 115, false, 0},
    {FurnitureId::TeaCart,      "Troli Teh & Kue",    "Sajian kue manis",       FurnitureCategory::Meja,     InteractAction::TeaSnack,     1, 1, 15, 115, false, 0},
    {FurnitureId::StarRug,      "Karpet Bintang",     "Karpet besar emas 3x2",  FurnitureCategory::Karpet,   InteractAction::None,         3, 2, 20, 135, true,  0},
    {FurnitureId::SakuraRug,    "Karpet Sakura",      "Karpet pink kelopak",    FurnitureCategory::Karpet,   InteractAction::None,         2, 2, 15, 120, true,  0},
    {FurnitureId::TrophyShelf,  "Lemari Piala Emas",  "Pajangan piala taman",   FurnitureCategory::Dekorasi, InteractAction::InspectEmote, 2, 1, 25, 175, false, 0},
}};

constexpr std::array<ThemeDef, static_cast<size_t>(WallpaperId::Count)> kWallpapers{{
    {0, "Krim Hangat",   0,  0u},
    {1, "Langit Pastel", 0,  0u},
    {2, "Kabin Kayu",   15, (1u << 2)},
    {3, "Sakura Jepang",20, (1u << 3)},
    {4, "Bintang Malam",25, (1u << 4)},
    {5, "Bata Kafe",    20, (1u << 5)},
}};

constexpr std::array<ThemeDef, static_cast<size_t>(FlooringId::Count)> kFloorings{{
    {0, "Parket Oak",     0,  0u},
    {1, "Ubin Kafe",      0,  0u},
    {2, "Tatami Bambu",  15, (1u << 10)},
    {3, "Marmer Krim",   25, (1u << 11)},
    {4, "Rumput Indoor", 20, (1u << 12)},
    {5, "Kayu Walnut",   20, (1u << 13)},
}};

} // namespace

const FurnitureDef& GetFurnitureDef(FurnitureId id) {
    int idx = std::clamp(static_cast<int>(id), 0, static_cast<int>(FurnitureId::Count) - 1);
    return kFurnitureCatalog[static_cast<size_t>(idx)];
}

const ThemeDef& GetWallpaperDef(WallpaperId id) {
    int idx = std::clamp(static_cast<int>(id), 0, static_cast<int>(WallpaperId::Count) - 1);
    return kWallpapers[static_cast<size_t>(idx)];
}

const ThemeDef& GetFlooringDef(FlooringId id) {
    int idx = std::clamp(static_cast<int>(id), 0, static_cast<int>(FlooringId::Count) - 1);
    return kFloorings[static_cast<size_t>(idx)];
}

const char* GetRoomName(RoomId room) {
    switch (room) {
        case RoomId::RuangTamu:  return "Ruang Tamu";
        case RoomId::KamarTidur: return "Kamar Tidur";
        case RoomId::DapurHobi:  return "Dapur & Hobi";
    }
    return "Ruang Tamu";
}

const char* GetCategoryLabel(FurnitureCategory cat) {
    switch (cat) {
        case FurnitureCategory::Duduk:    return "Duduk";
        case FurnitureCategory::Tidur:    return "Tidur";
        case FurnitureCategory::Meja:     return "Meja";
        case FurnitureCategory::Hiburan:  return "Hiburan";
        case FurnitureCategory::Lampu:    return "Lampu";
        case FurnitureCategory::Dekorasi: return "Dekorasi";
        case FurnitureCategory::Karpet:   return "Karpet";
        case FurnitureCategory::Utilitas: return "Utilitas";
    }
    return "Umum";
}

uint32_t GetFurnitureUnlockBit(FurnitureId id) {
    int raw = static_cast<int>(id);
    if (raw < 14 || raw >= static_cast<int>(FurnitureId::Count)) return 0u;
    return (1u << (raw - 14));
}

bool IsFurnitureUnlocked(FurnitureId id, uint32_t furnMask) {
    const auto& def = GetFurnitureDef(id);
    if (def.starCost <= 0) return true;
    uint32_t bit = GetFurnitureUnlockBit(id);
    return bit == 0u || ((furnMask & bit) != 0u);
}

bool IsWallpaperUnlocked(WallpaperId id, uint32_t themeMask) {
    const auto& def = GetWallpaperDef(id);
    if (def.starCost <= 0 || def.unlockBit == 0u) return true;
    return (themeMask & def.unlockBit) != 0u;
}

bool IsFlooringUnlocked(FlooringId id, uint32_t themeMask) {
    const auto& def = GetFlooringDef(id);
    if (def.starCost <= 0 || def.unlockBit == 0u) return true;
    return (themeMask & def.unlockBit) != 0u;
}

void GetFootprint(FurnitureId id, int rotation, int& outW, int& outH) {
    const auto& def = GetFurnitureDef(id);
    int r = ((rotation % 4) + 4) % 4;
    if (r == 1 || r == 3) {
        outW = def.baseH;
        outH = def.baseW;
    } else {
        outW = def.baseW;
        outH = def.baseH;
    }
}

bool IsDoorwayReservedTile(RoomId room, int gx, int gy) {
    // Keep doorway entrance mats clear of solid furniture so 2P can always walk between rooms & exit!
    if (room == RoomId::RuangTamu) {
        // South front exit mat: cols 4..5, row 5
        if (gy == ROOM_GRID_ROWS - 1 && (gx == 4 || gx == 5)) return true;
        // West doorway to Kamar Tidur: col 0, rows 2..3
        if (gx == 0 && (gy == 2 || gy == 3)) return true;
        // East doorway to Dapur & Hobi: col 9, rows 2..3
        if (gx == ROOM_GRID_COLS - 1 && (gy == 2 || gy == 3)) return true;
    } else if (room == RoomId::KamarTidur) {
        // East doorway back to Ruang Tamu
        if (gx == ROOM_GRID_COLS - 1 && (gy == 2 || gy == 3)) return true;
    } else if (room == RoomId::DapurHobi) {
        // West doorway back to Ruang Tamu
        if (gx == 0 && (gy == 2 || gy == 3)) return true;
    }
    return false;
}

bool CanPlaceFurniture(const RoomState& roomState, RoomId roomId, FurnitureId id,
                       int gx, int gy, int rotation, int ignoreItemIndex) {
    int fw = 1, fh = 1;
    GetFootprint(id, rotation, fw, fh);
    if (gx < 0 || gy < 0 || gx + fw > ROOM_GRID_COLS || gy + fh > ROOM_GRID_ROWS) {
        return false;
    }

    const auto& def = GetFurnitureDef(id);
    if (ignoreItemIndex < 0 && static_cast<int>(roomState.items.size()) >= MAX_ITEMS_PER_ROOM) {
        return false;
    }

    // Solid furniture must never block doorway tiles
    if (!def.isFloorRug) {
        for (int dy = 0; dy < fh; ++dy) {
            for (int dx = 0; dx < fw; ++dx) {
                if (IsDoorwayReservedTile(roomId, gx + dx, gy + dy)) {
                    return false;
                }
            }
        }
    }

    // Rugs only check overlap against other rugs; solid items only check overlap against solid items!
    for (int i = 0; i < static_cast<int>(roomState.items.size()); ++i) {
        if (i == ignoreItemIndex) continue;
        const auto& other = roomState.items[static_cast<size_t>(i)];
        const auto& otherDef = GetFurnitureDef(other.id);
        if (otherDef.isFloorRug != def.isFloorRug) continue;

        int ow = 1, oh = 1;
        GetFootprint(other.id, other.rotation, ow, oh);
        bool overlapX = (gx < other.gridX + ow) && (gx + fw > other.gridX);
        bool overlapY = (gy < other.gridY + oh) && (gy + fh > other.gridY);
        if (overlapX && overlapY) {
            return false;
        }
    }
    return true;
}

int PlaceFurniture(RoomState& roomState, RoomId roomId, FurnitureId id,
                   int gx, int gy, int rotation, bool isOn) {
    int rot = ((rotation % 4) + 4) % 4;
    if (!CanPlaceFurniture(roomState, roomId, id, gx, gy, rot, -1)) {
        return -1;
    }
    PlacedFurniture pf;
    pf.id = id;
    pf.gridX = gx;
    pf.gridY = gy;
    pf.rotation = rot;
    pf.isOn = isOn;
    roomState.items.push_back(pf);
    return static_cast<int>(roomState.items.size()) - 1;
}

bool MoveOrRotateFurniture(RoomState& roomState, RoomId roomId, int itemIndex,
                           int newGx, int newGy, int newRotation) {
    if (itemIndex < 0 || itemIndex >= static_cast<int>(roomState.items.size())) return false;
    auto& item = roomState.items[static_cast<size_t>(itemIndex)];
    int rot = ((newRotation % 4) + 4) % 4;
    if (!CanPlaceFurniture(roomState, roomId, item.id, newGx, newGy, rot, itemIndex)) {
        return false;
    }
    item.gridX = newGx;
    item.gridY = newGy;
    item.rotation = rot;
    return true;
}

bool RemoveFurniture(RoomState& roomState, int itemIndex) {
    if (itemIndex < 0 || itemIndex >= static_cast<int>(roomState.items.size())) return false;
    roomState.items.erase(roomState.items.begin() + itemIndex);
    return true;
}

int FindTopFurnitureAt(const RoomState& roomState, int gx, int gy, bool preferSolid) {
    int foundRug = -1;
    for (int i = static_cast<int>(roomState.items.size()) - 1; i >= 0; --i) {
        const auto& item = roomState.items[static_cast<size_t>(i)];
        int fw = 1, fh = 1;
        GetFootprint(item.id, item.rotation, fw, fh);
        if (gx >= item.gridX && gx < item.gridX + fw && gy >= item.gridY && gy < item.gridY + fh) {
            const auto& def = GetFurnitureDef(item.id);
            if (!def.isFloorRug) {
                if (preferSolid) return i;
            } else {
                if (!preferSolid) return i;
                if (foundRug < 0) foundRug = i;
            }
        }
    }
    return foundRug;
}

HomeState CreateDefaultHomeState() {
    HomeState hs{};
    hs.hasCustomLayout = false;

    // --- Room 0: Ruang Tamu (Warm Storybook Living Room) ---
    {
        auto& r = hs.rooms[static_cast<size_t>(RoomId::RuangTamu)];
        r.wallpaper = WallpaperId::KrimHangat;
        r.flooring = FlooringId::ParketOak;
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::RoundRug,    3, 2, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::RetroTV,     4, 0, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::Bookshelf,   1, 0, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::Wardrobe3D,  7, 0, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::FloorLamp,   0, 0, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::PottedPlant, 9, 0, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::CoffeeTable, 4, 2, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::CozySofa,    4, 3, 2, true); // Facing TV!
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::WoodChair,   2, 3, 1, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::PottedPlant, 1, 5, 0, true);
        PlaceFurniture(r, RoomId::RuangTamu, FurnitureId::WallClock,   3, 0, 0, true);
    }

    // --- Room 1: Kamar Tidur (Tupi & Rara's Cozy Bedroom) ---
    {
        auto& r = hs.rooms[static_cast<size_t>(RoomId::KamarTidur)];
        r.wallpaper = WallpaperId::LangitPastel;
        r.flooring = FlooringId::ParketOak;
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::RoundRug,    4, 2, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::TupiBed,     1, 0, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::RaraBed,     6, 0, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::FloorLamp,   4, 0, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::Wardrobe3D,  1, 4, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::Bookshelf,   5, 4, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::PottedPlant, 0, 0, 0, true);
        PlaceFurniture(r, RoomId::KamarTidur, FurnitureId::WoodChair,   4, 3, 0, true);
    }

    // --- Room 2: Dapur & Pojok Hobi (Kitchen & Tea Nook) ---
    {
        auto& r = hs.rooms[static_cast<size_t>(RoomId::DapurHobi)];
        r.wallpaper = WallpaperId::KrimHangat;
        r.flooring = FlooringId::UbinKafe;
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::KitchenStove, 2, 0, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::Bookshelf,    6, 0, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::WallClock,    5, 0, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::DiningTable,  4, 2, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::WoodChair,    3, 2, 1, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::WoodChair,    6, 2, 3, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::FloorLamp,    9, 0, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::PottedPlant,  8, 4, 0, true);
        PlaceFurniture(r, RoomId::DapurHobi, FurnitureId::CozySofa,     2, 4, 0, true);
    }

    return hs;
}

HappyHomeReport ComputeHappyHomeScore(const HomeState& state) {
    HappyHomeReport rep{};
    std::set<int> globalUnique;
    int score = 0;

    bool anyMissingLamp = false;
    bool anyMissingRug = false;
    bool anyMissingSeat = false;

    for (int ri = 0; ri < ROOM_COUNT; ++ri) {
        const auto& room = state.rooms[static_cast<size_t>(ri)];
        if (!room.items.empty()) {
            rep.decoratedRooms++;
        }

        std::array<int, 8> catCounts{};
        std::set<int> roomUnique;
        for (const auto& item : room.items) {
            const auto& def = GetFurnitureDef(item.id);
            int idInt = static_cast<int>(item.id);
            globalUnique.insert(idInt);
            bool firstInRoom = roomUnique.insert(idInt).second;
            // Full points for first copy in room, 35% for matching duplicates
            score += firstInRoom ? def.happyPoints : (def.happyPoints * 35 / 100);
            catCounts[static_cast<size_t>(def.category)]++;
        }

        // Harmony bonuses per room
        bool hasSeat = catCounts[static_cast<size_t>(FurnitureCategory::Duduk)] > 0 ||
                       catCounts[static_cast<size_t>(FurnitureCategory::Tidur)] > 0;
        bool hasLamp = catCounts[static_cast<size_t>(FurnitureCategory::Lampu)] > 0;
        bool hasRug  = catCounts[static_cast<size_t>(FurnitureCategory::Karpet)] > 0;
        bool hasDecor = catCounts[static_cast<size_t>(FurnitureCategory::Dekorasi)] > 0;
        bool hasFun  = catCounts[static_cast<size_t>(FurnitureCategory::Hiburan)] > 0;

        if (!hasSeat) anyMissingSeat = true;
        if (!hasLamp) anyMissingLamp = true;
        if (!hasRug)  anyMissingRug = true;

        int distinctCategories = 0;
        for (int c : catCounts) {
            if (c > 0) ++distinctCategories;
        }
        if (distinctCategories >= 4) score += 180;
        if (hasSeat && hasLamp && hasRug) score += 150;
        if (hasDecor && hasFun) score += 120;

        // Custom wallpaper / flooring bonus
        if (GetWallpaperDef(room.wallpaper).starCost > 0) score += 110;
        if (GetFlooringDef(room.flooring).starCost > 0)   score += 110;
    }

    // Multi-room decorator bonus
    if (rep.decoratedRooms == ROOM_COUNT) {
        score += 300;
    }

    rep.uniqueItems = static_cast<int>(globalUnique.size());
    rep.totalScore = score;

    if (score >= 4200) {
        rep.rank = "S+";
        rep.nextTip = "Rumah impian bintang 5! Super nyaman & harmonis!";
    } else if (score >= 3300) {
        rep.rank = "S";
        rep.nextTip = "Luar biasa! Tambah tema dinding/lantai spesial untuk Rank S+!";
    } else if (score >= 2500) {
        rep.rank = "A";
        rep.nextTip = "Keren! Koleksi furnitur Katalog Bintang untuk tembus Rank S!";
    } else if (score >= 1600) {
        rep.rank = "B";
        if (anyMissingRug)       rep.nextTip = "Tips: Gelar karpet di ruangan untuk bonus harmoni!";
        else if (anyMissingLamp) rep.nextTip = "Tips: Pasang lampu/perapian hangat di tiap ruangan!";
        else                     rep.nextTip = "Tips: Tambah furnitur hiburan atau dekorasi baru!";
    } else {
        rep.rank = "C";
        if (anyMissingSeat) rep.nextTip = "Tips: Taruh sofa/kursi & lampu agar rumah makin nyaman!";
        else                rep.nextTip = "Tips: Dekorasi ketiga ruangan di Mode Dekorasi!";
    }

    return rep;
}

} // namespace trp::home
