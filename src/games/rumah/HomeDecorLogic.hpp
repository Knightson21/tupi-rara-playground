#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace trp::home {

constexpr int ROOM_COUNT = 3;
constexpr int ROOM_GRID_COLS = 10;
constexpr int ROOM_GRID_ROWS = 6;
constexpr int MAX_ITEMS_PER_ROOM = 28;

enum class RoomId : int {
    RuangTamu = 0,  // Main Living Room (South -> Hub, West -> KamarTidur, East -> DapurHobi)
    KamarTidur = 1, // Cozy Bedroom (East -> RuangTamu)
    DapurHobi = 2   // Kitchen & Hobby Nook (West -> RuangTamu)
};

enum class FurnitureCategory : int {
    Duduk = 0,
    Tidur = 1,
    Meja = 2,
    Hiburan = 3,
    Lampu = 4,
    Dekorasi = 5,
    Karpet = 6,
    Utilitas = 7
};

enum class InteractAction : int {
    None = 0,
    Sit = 1,
    Sleep = 2,
    ToggleLight = 3,
    ToggleMedia = 4,
    OpenWardrobe = 5,
    TeaSnack = 6,
    InspectEmote = 7
};

enum class FurnitureId : int {
    // --- Starter Pack (14 Gratis) ---
    Wardrobe3D = 0,
    CozySofa = 1,
    WoodChair = 2,
    TupiBed = 3,
    RaraBed = 4,
    CoffeeTable = 5,
    DiningTable = 6,
    Bookshelf = 7,
    FloorLamp = 8,
    PottedPlant = 9,
    RetroTV = 10,
    KitchenStove = 11,
    RoundRug = 12,
    WallClock = 13,

    // --- Katalog Bintang Taman (14 Unlockable) ---
    PlushSofa = 14,
    BeanBag = 15,
    BunkBed = 16,
    Fireplace = 17,
    Gramophone = 18,
    ArcadeCab = 19,
    GrandPiano = 20,
    Aquarium = 21,
    SakuraBonsai = 22,
    ArtEasel = 23,
    TeaCart = 24,
    StarRug = 25,
    SakuraRug = 26,
    TrophyShelf = 27,

    Count = 28
};

enum class WallpaperId : int {
    KrimHangat = 0,   // Gratis
    LangitPastel = 1, // Gratis
    KabinKayu = 2,    // 15 Bintang
    SakuraJepang = 3, // 20 Bintang
    BintangMalam = 4, // 25 Bintang
    BataKafe = 5,     // 20 Bintang
    Count = 6
};

enum class FlooringId : int {
    ParketOak = 0,    // Gratis
    UbinKafe = 1,     // Gratis
    TatamiBambu = 2,  // 15 Bintang
    MarmerKrim = 3,   // 25 Bintang
    RumputIndoor = 4, // 20 Bintang
    KayuWalnut = 5,   // 20 Bintang
    Count = 6
};

struct FurnitureDef {
    FurnitureId id;
    const char* name;
    const char* shortDesc;
    FurnitureCategory category;
    InteractAction action;
    int baseW; // Grid width at rotation 0/2
    int baseH; // Grid height at rotation 0/2
    int starCost; // 0 = Starter Pack gratis
    int happyPoints;
    bool isFloorRug; // Rugs sit under solid furniture & never block walking
    int seatCapacity; // 0, 1, or 2 players can sit/sleep simultaneously
};

struct ThemeDef {
    int id;
    const char* name;
    int starCost;
    uint32_t unlockBit; // bit in homeThemeUnlockedMask (0 = gratis)
};

struct PlacedFurniture {
    FurnitureId id = FurnitureId::CozySofa;
    int gridX = 0;
    int gridY = 0;
    int rotation = 0; // 0=Front(S), 1=Right(E), 2=Back(N), 3=Left(W)
    bool isOn = true; // Active state for lamps, TV, fireplace, stove, gramophone, arcade
};

struct RoomState {
    WallpaperId wallpaper = WallpaperId::KrimHangat;
    FlooringId flooring = FlooringId::ParketOak;
    std::vector<PlacedFurniture> items;
};

struct HomeState {
    std::array<RoomState, ROOM_COUNT> rooms{};
    uint32_t furnitureUnlockedMask = 0u; // Bits for catalog furniture (id >= 14 -> bit (id - 14))
    uint32_t themeUnlockedMask = 0u;     // Bits 0..5 wallpapers, bits 8..13 floorings
    bool hasCustomLayout = false;
};

struct HappyHomeReport {
    int totalScore = 0;
    int uniqueItems = 0;
    int decoratedRooms = 0;
    const char* rank = "C";
    std::string nextTip;
};

// Static catalog queries
const FurnitureDef& GetFurnitureDef(FurnitureId id);
const ThemeDef& GetWallpaperDef(WallpaperId id);
const ThemeDef& GetFlooringDef(FlooringId id);
const char* GetRoomName(RoomId room);
const char* GetCategoryLabel(FurnitureCategory cat);

// Unlock helpers
uint32_t GetFurnitureUnlockBit(FurnitureId id);
bool IsFurnitureUnlocked(FurnitureId id, uint32_t furnMask);
bool IsWallpaperUnlocked(WallpaperId id, uint32_t themeMask);
bool IsFlooringUnlocked(FlooringId id, uint32_t themeMask);

// Footprint & doorway helpers
void GetFootprint(FurnitureId id, int rotation, int& outW, int& outH);
bool IsDoorwayReservedTile(RoomId room, int gx, int gy);
bool CanPlaceFurniture(const RoomState& roomState, RoomId roomId, FurnitureId id,
                       int gx, int gy, int rotation, int ignoreItemIndex = -1);

// Room manipulation (pure logic, returns index or -1)
int PlaceFurniture(RoomState& roomState, RoomId roomId, FurnitureId id,
                   int gx, int gy, int rotation, bool isOn = true);
bool MoveOrRotateFurniture(RoomState& roomState, RoomId roomId, int itemIndex,
                           int newGx, int newGy, int newRotation);
bool RemoveFurniture(RoomState& roomState, int itemIndex);
int FindTopFurnitureAt(const RoomState& roomState, int gx, int gy, bool preferSolid = true);

// Default starter cozy 3-room layout + Happy Home scoring
HomeState CreateDefaultHomeState();
HappyHomeReport ComputeHappyHomeScore(const HomeState& state);

} // namespace trp::home
