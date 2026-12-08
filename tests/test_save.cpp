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

    // 3. Stats unlock all 5 trophies automatically & persist trails/costumes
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
    SaveManager::GetMutable().labirinMaxUnlockedLevel = 8;
    SaveManager::GetMutable().labirinStarsMask = 0x55u;
    SaveManager::SyncStatsAndSave(stats, tmpPath);

    Check(SaveManager::CountUnlockedTrophies() == 5, "Meeting all thresholds unlocks all 5 trophies automatically");
    uint32_t mask = SaveManager::Get().trophyMask;
    Check(CustomizationStore::IsHeadwearUnlocked(HeadwearType::CowHorns, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::KnightHelm, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::DetectiveHat, mask) &&
          CustomizationStore::IsHeadwearUnlocked(HeadwearType::DojoHeadband, mask) &&
          CustomizationStore::IsOutfitUnlocked(OutfitType::CaptainJersey, mask),
          "All 5 secret trophy cosmetics unlock when trophies are earned");

    // Equip unlocked secret costumes + TrailType and save round-trip
    CustomizationStore::ResetAll();
    CustomizationStore::GetMutable(PlayerId::Tupi).headwear = HeadwearType::DojoHeadband;
    CustomizationStore::GetMutable(PlayerId::Tupi).outfit = OutfitType::CaptainJersey;
    CustomizationStore::GetMutable(PlayerId::Tupi).accessory = AccessoryType::StarShades;
    CustomizationStore::GetMutable(PlayerId::Tupi).trail = TrailType::Elemental;
    CustomizationStore::GetMutable(PlayerId::Rara).headwear = HeadwearType::CowHorns;
    CustomizationStore::GetMutable(PlayerId::Rara).outfit = OutfitType::WinterCoat;
    CustomizationStore::GetMutable(PlayerId::Rara).accessory = AccessoryType::Scarf;
    CustomizationStore::GetMutable(PlayerId::Rara).trail = TrailType::Rainbow;
    SaveManager::SyncCustomizationAndSave(tmpPath);

    // Wipe runtime state and reload from disk
    CustomizationStore::ResetAll();
    SaveManager::GetMutable() = SaveData{};

    bool ok = SaveManager::Load(tmpPath);
    SaveManager::ApplyToCustomizationStore();
    Check(ok, "Save file round-trip loads successfully");
    Check(CustomizationStore::Get(PlayerId::Tupi).headwear == HeadwearType::DojoHeadband, "P1 secret headwear persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).outfit == OutfitType::CaptainJersey, "P1 secret outfit persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).trail == TrailType::Elemental, "P1 TrailType persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).headwear == HeadwearType::CowHorns, "P2 secret headwear persisted");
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

    std::remove(tmpPath);
    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
