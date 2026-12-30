#include "core/SaveManager.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>

using namespace trp;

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
    const char* tmpPath = "test_save_tmp.cfg";
    std::remove(tmpPath);

    // 1. Missing file returns false and leaves clean defaults
    bool missingLoaded = SaveManager::Load(tmpPath);
    Check(!missingLoaded, "Loading missing save file returns false");
    Check(SaveManager::Get().labirinMaxUnlockedLevel == 1, "Default unlocked labirin level is 1");
    Check(SaveManager::Get().stats.aduSapiTupiWins == 0, "Default stats start at 0");
    Check(SaveManager::CountUnlockedTrophies() == 0, "Default trophy count starts at 0");

    // 2. Locked secret trophy cosmetics cannot be equipped before unlocking
    Check(!CustomizationStore::IsHeadwearUnlocked(HeadwearType::CowHorns, 0u), "CowHorns locked with 0 trophies");
    Check(!CustomizationStore::IsHeadwearUnlocked(HeadwearType::KnightHelm, 0u), "KnightHelm locked with 0 trophies");
    Check(!CustomizationStore::IsHeadwearUnlocked(HeadwearType::DetectiveHat, 0u), "DetectiveHat locked with 0 trophies");
    Check(!CustomizationStore::IsHeadwearUnlocked(HeadwearType::DojoHeadband, 0u), "DojoHeadband locked with 0 trophies");
    Check(!CustomizationStore::IsOutfitUnlocked(OutfitType::CaptainJersey, 0u), "CaptainJersey locked with 0 trophies");
    Check(!CustomizationStore::IsOutfitUnlocked(OutfitType::GardenerOveralls, 0u), "GardenerOveralls locked with 0 trophies");
    Check(CustomizationStore::IsOutfitUnlocked(OutfitType::MartialGi, 0u), "MartialGi unlocked by default");
    Check(CustomizationStore::IsOutfitUnlocked(OutfitType::ParkHoodie, 0u), "ParkHoodie unlocked by default");

    // 3. Stats unlock all 6 trophies automatically & persist trails/costumes
    PlaygroundStats stats{};
    stats.aduSapiTupiWins = 2;
    stats.aduSapiRaraWins = 1; // 3 total -> AduSapiChamp
    stats.bentengWins = 1;     // -> BentengHero
    stats.labirinClears = 1;   // -> LabirinMaster
    stats.labirinBestTime = 42.5f;
    stats.duelTupiWins = 2;
    stats.duelRaraWins = 1;    // 3 total -> DuelSensei
    stats.bolaTupiWins = 1;
    stats.bolaRaraWins = 2;    // 3 total -> BolaCaptain
    stats.zombieWins = 1;      // -> ZombieGardener
    SaveManager::GetMutable().labirinMaxUnlockedLevel = 8;
    SaveManager::GetMutable().labirinStarsMask = 0x55u;
    SaveManager::SyncStatsAndSave(stats, tmpPath);

    Check(SaveManager::CountUnlockedTrophies() == 6, "Meeting all thresholds unlocks all 6 trophies automatically");
    uint32_t mask = SaveManager::Get().trophyMask;
    Check(CustomizationStore::IsHeadwearUnlocked(HeadwearType::CowHorns, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::KnightHelm, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::DetectiveHat, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::DojoHeadband, mask) &&
          CustomizationStore::IsOutfitUnlocked(OutfitType::CaptainJersey, mask) &&
          CustomizationStore::IsOutfitUnlocked(OutfitType::GardenerOveralls, mask),
          "All 6 secret trophy cosmetics unlock when trophies are earned");

    // Equip unlocked secret costumes + new accessories + TrailType and save round-trip
    CustomizationStore::ResetAll();
    CustomizationStore::GetMutable(PlayerId::Tupi).headwear = HeadwearType::DojoHeadband;
    CustomizationStore::GetMutable(PlayerId::Tupi).outfit = OutfitType::GardenerOveralls;
    CustomizationStore::GetMutable(PlayerId::Tupi).accessory = AccessoryType::MiniBackpack;
    CustomizationStore::GetMutable(PlayerId::Tupi).trail = TrailType::Elemental;
    CustomizationStore::GetMutable(PlayerId::Rara).headwear = HeadwearType::CowHorns;
    CustomizationStore::GetMutable(PlayerId::Rara).outfit = OutfitType::RoyalTunic;
    CustomizationStore::GetMutable(PlayerId::Rara).accessory = AccessoryType::PilotGoggles;
    CustomizationStore::GetMutable(PlayerId::Rara).trail = TrailType::Rainbow;
    SaveManager::SyncCustomizationAndSave(tmpPath);

    // Wipe runtime state and reload from disk
    CustomizationStore::ResetAll();
    SaveManager::GetMutable() = SaveData{};

    bool ok = SaveManager::Load(tmpPath);
    SaveManager::ApplyToCustomizationStore();
    Check(ok, "Save file round-trip loads successfully");
    Check(CustomizationStore::Get(PlayerId::Tupi).headwear == HeadwearType::DojoHeadband, "P1 secret headwear persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).outfit == OutfitType::GardenerOveralls, "P1 GardenerOveralls secret outfit persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).accessory == AccessoryType::MiniBackpack, "P1 MiniBackpack persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).trail == TrailType::Elemental, "P1 TrailType persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).headwear == HeadwearType::CowHorns, "P2 secret headwear persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).outfit == OutfitType::RoyalTunic, "P2 RoyalTunic persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).accessory == AccessoryType::PilotGoggles, "P2 PilotGoggles persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).trail == TrailType::Rainbow, "P2 TrailType persisted");
    Check(std::fabs(SaveManager::Get().stats.labirinBestTime - 42.5f) < 0.01f, "Labirin best time persisted");
    Check(SaveManager::Get().labirinMaxUnlockedLevel == 8 && SaveManager::Get().labirinStarsMask == 0x55u,
          "Labirin progression and star bitmask persisted");

    // 4. Out-of-range values & locked items sanitize cleanly
    {
        std::ofstream bad(tmpPath, std::ios::trunc);
        bad << "p1Headwear 999\n";
        bad << "p1Trail 999\n";
        bad << "p2Outfit -12\n";
        bad << "p2Trail -4\n";
        bad << "aduSapiTupiWins -5\n";
        bad << "labirinBestTime -9.5\n";
        bad << "labirinMaxUnlockedLevel 99\n";
    }
    Check(SaveManager::Load(tmpPath), "Out-of-range save file loads safely without crashing");
    SaveManager::ApplyToCustomizationStore();
    Check(CustomizationStore::Get(PlayerId::Tupi).headwear == HeadwearType::Default,
          "Locked headwear sanitized back to Default when trophies are 0");
    Check(static_cast<int>(SaveManager::Get().loadouts[0].trail) == static_cast<int>(TrailType::Count) - 1,
          "Out-of-range trail clamped to valid upper bound");
    Check(SaveManager::Get().loadouts[1].trail == TrailType::None,
          "Negative trail clamped to None");
    Check(SaveManager::Get().stats.aduSapiTupiWins == 0 && SaveManager::Get().stats.labirinBestTime == 0.0f,
          "Negative stats clamped to 0");

    // 5. Shared 2P Bintang Taman currency & Wardrobe shop unlock persistence
    SaveManager::GetMutable() = SaveData{};
    SaveManager::AddPlaygroundStars(35, tmpPath);
    Check(SaveManager::Get().playgroundStars == 35, "AddPlaygroundStars increments Bintang Taman");
    Check(!SaveManager::SpendPlaygroundStars(50, 1u << 2, tmpPath),
          "SpendPlaygroundStars rejects purchase when stars are insufficient");
    Check(!SaveManager::IsShopItemUnlocked(1u << 2), "Failed purchase leaves shop item locked");
    Check(SaveManager::SpendPlaygroundStars(25, 1u << 2, tmpPath),
          "SpendPlaygroundStars succeeds when stars are sufficient");
    Check(SaveManager::Get().playgroundStars == 10 && SaveManager::IsShopItemUnlocked(1u << 2),
          "Successful purchase deducts stars and sets shopUnlockedMask bit");

    // Reload from disk to verify Bintang Taman & shopUnlockedMask round-trip
    SaveManager::GetMutable() = SaveData{};
    Check(SaveManager::Load(tmpPath), "Reload save file with Bintang Taman and shop unlocks");
    Check(SaveManager::Get().playgroundStars == 10 && SaveManager::IsShopItemUnlocked(1u << 2),
          "Bintang Taman balance and shopUnlockedMask persist across Save/Load");

    // 6. Buying CowHorns via Bintang Taman unlocks and persists even with 0 trophies!
    SaveManager::GetMutable() = SaveData{};
    CustomizationStore::ResetAll();
    uint32_t cowBit = CustomizationStore::GetHeadwearShopBit(HeadwearType::CowHorns);
    int cowCost = CustomizationStore::GetHeadwearStarCost(HeadwearType::CowHorns);
    SaveManager::AddPlaygroundStars(cowCost, tmpPath);
    Check(!CustomizationStore::IsHeadwearUnlocked(HeadwearType::CowHorns, 0u, SaveManager::Get().shopUnlockedMask),
          "CowHorns starts locked before Star Shop purchase");
    Check(SaveManager::SpendPlaygroundStars(cowCost, cowBit, tmpPath),
          "Purchasing CowHorns with Bintang Taman succeeds");
    Check(CustomizationStore::IsHeadwearUnlocked(HeadwearType::CowHorns, 0u, SaveManager::Get().shopUnlockedMask),
          "CowHorns unlocks immediately via shopUnlockedMask with 0 trophies");
    CustomizationStore::GetMutable(PlayerId::Tupi).headwear = HeadwearType::CowHorns;
    SaveManager::SyncCustomizationAndSave(tmpPath);
    CustomizationStore::ResetAll();
    SaveManager::GetMutable() = SaveData{};
    SaveManager::Load(tmpPath);
    SaveManager::ApplyToCustomizationStore();
    Check(CustomizationStore::Get(PlayerId::Tupi).headwear == HeadwearType::CowHorns,
          "Shop-bought CowHorns stays equipped across Save/Load with 0 trophies");

    // 7. Most Wanted persistent Koin Buronan, Best Bounty, and 8-Node Saloon Upgrades
    SaveManager::GetMutable() = SaveData{};
    SaveManager::AddMostWantedProgress(260, 12500, tmpPath);
    Check(SaveManager::Get().mostWantedGold == 260 && SaveManager::Get().mostWantedBestBounty == 12500,
          "AddMostWantedProgress accumulates gold and tracks best bounty");
    Check(!SaveManager::BuyMostWantedUpgrade(0, 500, 10, tmpPath),
          "BuyMostWantedUpgrade rejects purchase when gold is insufficient");
    Check(SaveManager::BuyMostWantedUpgrade(0, 40, 10, tmpPath),
          "BuyMostWantedUpgrade deducts gold and upgrades Lv 0 -> Lv 1");
    Check(SaveManager::BuyMostWantedUpgrade(6, 60, 10, tmpPath),
          "BuyMostWantedUpgrade works independently for WantedPoster upgrade");
    Check(SaveManager::Get().mostWantedGold == 160 &&
          SaveManager::Get().mostWantedUpgrades[0] == 1 &&
          SaveManager::Get().mostWantedUpgrades[6] == 1,
          "Most Wanted gold and upgrade levels updated accurately");
    SaveManager::GetMutable() = SaveData{};
    Check(SaveManager::Load(tmpPath), "Reload save file with Most Wanted incremental progress");
    Check(SaveManager::Get().mostWantedGold == 160 &&
          SaveManager::Get().mostWantedBestBounty == 12500 &&
          SaveManager::Get().mostWantedUpgrades[0] == 1 &&
          SaveManager::Get().mostWantedUpgrades[6] == 1,
          "Most Wanted gold, best bounty, and Saloon upgrade levels persist across Save/Load");

    std::remove(tmpPath);
    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
