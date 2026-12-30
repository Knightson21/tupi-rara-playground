#include "core/SaveManager.hpp"
#include "games/rumah/HomeDecorLogic.hpp"
#include <cstdio>
#include <iostream>

using namespace trp;
using namespace trp::home;

namespace {
int gPassed = 0;
int gFailed = 0;

void Check(bool cond, const char* name) {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
        ++gPassed;
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        ++gFailed;
    }
}
} // namespace

int main() {
    // 1. Default 3-room cozy home initializes cleanly with all 3 rooms furnished
    HomeState home = CreateDefaultHomeState();
    Check(!home.rooms[0].items.empty() && !home.rooms[1].items.empty() && !home.rooms[2].items.empty(),
          "Default 3-room starter layout furnishes Ruang Tamu, Kamar Tidur, and Dapur & Hobi");

    // 2. Doorway reservation safety: solid furniture cannot block doorways!
    RoomState emptyLiving{};
    Check(!CanPlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::CozySofa, 4, 5, 0),
          "Solid sofa cannot block Ruang Tamu south exit doormat");
    Check(!CanPlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::Bookshelf, 0, 2, 1),
          "Solid bookshelf cannot block Ruang Tamu west doorway to Kamar Tidur");
    Check(!CanPlaceFurniture(emptyLiving, RoomId::KamarTidur, FurnitureId::WoodChair, 9, 2, 0),
          "Solid chair cannot block Kamar Tidur east doorway back to Ruang Tamu");

    // 3. Rug vs Solid furniture layering: solid furniture CAN sit directly on top of a floor rug!
    int rugIdx = PlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::StarRug, 3, 2, 0);
    Check(rugIdx >= 0, "StarRug (3x2) places cleanly in center of room");
    int sofaIdx = PlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::CozySofa, 3, 2, 0);
    Check(sofaIdx >= 0, "CozySofa (2x1) stacks cleanly ON TOP of StarRug without collision");
    Check(PlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::CoffeeTable, 3, 2, 0) < 0,
          "Second solid item cannot overlap CozySofa on the same tiles");
    Check(PlaceFurniture(emptyLiving, RoomId::RuangTamu, FurnitureId::RoundRug, 3, 2, 0) < 0,
          "Second rug cannot overlap StarRug on the floor layer");

    // 4. Rotation swaps footprint width & height properly
    int fw = 0, fh = 0;
    GetFootprint(FurnitureId::CozySofa, 0, fw, fh);
    Check(fw == 2 && fh == 1, "CozySofa footprint is 2x1 at rotation 0");
    GetFootprint(FurnitureId::CozySofa, 1, fw, fh);
    Check(fw == 1 && fh == 2, "CozySofa footprint swaps to 1x2 when rotated 90 degrees");
    Check(MoveOrRotateFurniture(emptyLiving, RoomId::RuangTamu, sofaIdx, 3, 2, 1),
          "Rotating CozySofa in-place updates footprint cleanly");

    // 5. Catalog starter vs Bintang Taman unlock rules
    Check(IsFurnitureUnlocked(FurnitureId::CozySofa, 0u) && IsFurnitureUnlocked(FurnitureId::Wardrobe3D, 0u),
          "Starter Pack furniture is unlocked for free by default");
    Check(!IsFurnitureUnlocked(FurnitureId::Fireplace, 0u) && !IsWallpaperUnlocked(WallpaperId::BintangMalam, 0u),
          "Premium catalog Fireplace and BintangMalam wallpaper start locked");

    // 6. Happy Home Score scales meaningfully when upgrading rooms
    HappyHomeReport baseRep = ComputeHappyHomeScore(home);
    Check(baseRep.totalScore > 1500 && baseRep.decoratedRooms == 3,
          "Default 3-room layout earns a solid Happy Home score across all 3 rooms");
    home.rooms[0].wallpaper = WallpaperId::SakuraJepang;
    home.rooms[0].flooring = FlooringId::MarmerKrim;
    PlaceFurniture(home.rooms[0], RoomId::RuangTamu, FurnitureId::Fireplace, 2, 0, 0, true);
    HappyHomeReport upRep = ComputeHappyHomeScore(home);
    Check(upRep.totalScore > baseRep.totalScore,
          "Adding premium furniture and custom wall/floor increases Happy Home score");

    // 7. Full SaveManager persistence round-trip (Buy + Place + Theme + Reload!)
    const char* tmpFile = "test_home_decor_save.tmp";
    SaveManager::ResetAll(tmpFile);
    SaveManager::AddPlaygroundStars(100, tmpFile);
    Check(SaveManager::BuyHomeFurniture(FurnitureId::Fireplace, tmpFile),
          "BuyHomeFurniture deducts Bintang Taman and unlocks Fireplace");
    Check(SaveManager::BuyHomeWallpaper(WallpaperId::BintangMalam, tmpFile),
          "BuyHomeWallpaper deducts Bintang Taman and unlocks BintangMalam");
    Check(SaveManager::BuyHomeFlooring(FlooringId::KayuWalnut, tmpFile),
          "BuyHomeFlooring deducts Bintang Taman and unlocks KayuWalnut");
    Check(SaveManager::Get().playgroundStars == 100 - 35 - 25 - 20,
          "Bintang Taman balance deducted accurately after 3 catalog purchases");

    auto& sd = SaveManager::GetMutable().homeDecor;
    sd.hasCustomLayout = true;
    sd.rooms[1].wallpaper = WallpaperId::BintangMalam;
    sd.rooms[1].flooring = FlooringId::KayuWalnut;
    sd.rooms[1].items.clear();
    PlaceFurniture(sd.rooms[1], RoomId::KamarTidur, FurnitureId::Fireplace, 3, 0, 0, false);
    SaveManager::Save(tmpFile);

    SaveManager::ResetAll("test_home_decor_other.tmp");
    Check(SaveManager::Load(tmpFile), "Reloading saved home decor file succeeds");
    const auto& loaded = SaveManager::Get().homeDecor;
    Check(IsFurnitureUnlocked(FurnitureId::Fireplace, loaded.furnitureUnlockedMask) &&
          IsWallpaperUnlocked(WallpaperId::BintangMalam, loaded.themeUnlockedMask) &&
          IsFlooringUnlocked(FlooringId::KayuWalnut, loaded.themeUnlockedMask) &&
          loaded.rooms[1].wallpaper == WallpaperId::BintangMalam &&
          loaded.rooms[1].flooring == FlooringId::KayuWalnut &&
          loaded.rooms[1].items.size() == 1 &&
          loaded.rooms[1].items[0].id == FurnitureId::Fireplace &&
          loaded.rooms[1].items[0].isOn == false,
          "Reloaded HomeState preserves unlocks, room themes, placed furniture, and lamp on/off state");

    std::remove(tmpFile);
    std::remove("test_home_decor_other.tmp");

    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
