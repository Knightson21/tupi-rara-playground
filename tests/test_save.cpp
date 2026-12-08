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

    // 2. Customization sync & stats round-trip
    CustomizationStore::ResetAll();
    CustomizationStore::GetMutable(PlayerId::Tupi).headwear = HeadwearType::Crown;
    CustomizationStore::GetMutable(PlayerId::Tupi).outfit = OutfitType::HeroCape;
    CustomizationStore::GetMutable(PlayerId::Tupi).accessory = AccessoryType::StarShades;
    CustomizationStore::GetMutable(PlayerId::Rara).headwear = HeadwearType::WizardHat;
    CustomizationStore::GetMutable(PlayerId::Rara).outfit = OutfitType::WinterCoat;
    CustomizationStore::GetMutable(PlayerId::Rara).accessory = AccessoryType::Scarf;
    SaveManager::SyncCustomizationAndSave(tmpPath);

    PlaygroundStats stats{};
    stats.aduSapiTupiWins = 4;
    stats.aduSapiRaraWins = 2;
    stats.bentengWins = 3;
    stats.labirinClears = 2;
    stats.labirinBestTime = 42.5f;
    stats.duelTupiWins = 5;
    stats.duelRaraWins = 6;
    stats.bolaTupiWins = 1;
    stats.bolaRaraWins = 3;
    SaveManager::GetMutable().labirinMaxUnlockedLevel = 5;
    SaveManager::GetMutable().labirinStarsMask = 0x15u;
    SaveManager::GetMutable().trophyMask = 0x0Au;
    SaveManager::SyncStatsAndSave(stats, tmpPath);

    // Wipe runtime state and reload from disk
    CustomizationStore::ResetAll();
    SaveManager::GetMutable() = SaveData{};

    bool ok = SaveManager::Load(tmpPath);
    SaveManager::ApplyToCustomizationStore();
    Check(ok, "Save file round-trip loads successfully");
    Check(CustomizationStore::Get(PlayerId::Tupi).headwear == HeadwearType::Crown, "P1 headwear persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).outfit == OutfitType::HeroCape, "P1 outfit persisted");
    Check(CustomizationStore::Get(PlayerId::Tupi).accessory == AccessoryType::StarShades, "P1 accessory persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).headwear == HeadwearType::WizardHat, "P2 headwear persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).outfit == OutfitType::WinterCoat, "P2 outfit persisted");
    Check(CustomizationStore::Get(PlayerId::Rara).accessory == AccessoryType::Scarf, "P2 accessory persisted");
    Check(SaveManager::Get().stats.aduSapiTupiWins == 4 && SaveManager::Get().stats.aduSapiRaraWins == 2, "Adu Sapi wins persisted");
    Check(SaveManager::Get().stats.bentengWins == 3 && SaveManager::Get().stats.labirinClears == 2, "Benteng & Labirin stats persisted");
    Check(std::fabs(SaveManager::Get().stats.labirinBestTime - 42.5f) < 0.01f, "Labirin best time persisted");
    Check(SaveManager::Get().stats.duelTupiWins == 5 && SaveManager::Get().stats.duelRaraWins == 6, "Duel wins persisted");
    Check(SaveManager::Get().stats.bolaTupiWins == 1 && SaveManager::Get().stats.bolaRaraWins == 3, "Bola wins persisted");
    Check(SaveManager::Get().labirinMaxUnlockedLevel == 5 && SaveManager::Get().labirinStarsMask == 0x15u && SaveManager::Get().trophyMask == 0x0Au,
          "Labirin progression and trophy masks persisted");

    // 3. Corrupted / out-of-range values clamp safely
    {
        std::ofstream bad(tmpPath, std::ios::trunc);
        bad << "p1Headwear 999\n";
        bad << "p2Outfit -12\n";
        bad << "aduSapiTupiWins -5\n";
        bad << "labirinBestTime -9.5\n";
        bad << "labirinMaxUnlockedLevel 99\n";
    }
    Check(SaveManager::Load(tmpPath), "Out-of-range save file loads safely without crashing");
    Check(static_cast<int>(SaveManager::Get().loadouts[0].headwear) == static_cast<int>(HeadwearType::Count) - 1,
          "Out-of-range headwear clamped to valid upper bound");
    Check(SaveManager::Get().loadouts[1].outfit == OutfitType::Default,
          "Negative outfit clamped to Default");
    Check(SaveManager::Get().stats.aduSapiTupiWins == 0 && SaveManager::Get().stats.labirinBestTime == 0.0f,
          "Negative stats clamped to 0");
    Check(SaveManager::Get().labirinMaxUnlockedLevel == 16,
          "Labirin unlocked level clamped cleanly");

    std::remove(tmpPath);
    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
