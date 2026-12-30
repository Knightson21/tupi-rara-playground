#include "core/SaveManager.hpp"

#include <algorithm>
#include <fstream>
#include <string>

namespace trp {

namespace SaveManager {

namespace {
    SaveData gSave{};

    template <typename EnumT>
    EnumT ClampEnum(int raw, EnumT maxCount) {
        int count = static_cast<int>(maxCount);
        if (count <= 0) return static_cast<EnumT>(0);
        return static_cast<EnumT>(std::clamp(raw, 0, count - 1));
    }
}

const SaveData& Get() {
    return gSave;
}

SaveData& GetMutable() {
    return gSave;
}

bool Load(const char* filePath) {
    gSave = SaveData{};
    if (!filePath || filePath[0] == '\0') {
        return false;
    }

    std::ifstream in(filePath);
    if (!in.is_open()) {
        return false;
    }

    std::string key;
    while (in >> key) {
        if (key == "p1Headwear") {
            int v = 0;
            if (in >> v) gSave.loadouts[0].headwear = ClampEnum(v, HeadwearType::Count);
        } else if (key == "p1Outfit") {
            int v = 0;
            if (in >> v) gSave.loadouts[0].outfit = ClampEnum(v, OutfitType::Count);
        } else if (key == "p1Accessory") {
            int v = 0;
            if (in >> v) gSave.loadouts[0].accessory = ClampEnum(v, AccessoryType::Count);
        } else if (key == "p1Trail") {
            int v = 0;
            if (in >> v) gSave.loadouts[0].trail = ClampEnum(v, TrailType::Count);
        } else if (key == "p2Headwear") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].headwear = ClampEnum(v, HeadwearType::Count);
        } else if (key == "p2Outfit") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].outfit = ClampEnum(v, OutfitType::Count);
        } else if (key == "p2Accessory") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].accessory = ClampEnum(v, AccessoryType::Count);
        } else if (key == "p2Trail") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].trail = ClampEnum(v, TrailType::Count);
        } else if (key == "aduSapiTupiWins") {
            int v = 0;
            if (in >> v) gSave.stats.aduSapiTupiWins = std::max(0, v);
        } else if (key == "aduSapiRaraWins") {
            int v = 0;
            if (in >> v) gSave.stats.aduSapiRaraWins = std::max(0, v);
        } else if (key == "bentengWins") {
            int v = 0;
            if (in >> v) gSave.stats.bentengWins = std::max(0, v);
        } else if (key == "labirinClears") {
            int v = 0;
            if (in >> v) gSave.stats.labirinClears = std::max(0, v);
        } else if (key == "labirinBestTime") {
            float v = 0.0f;
            if (in >> v) gSave.stats.labirinBestTime = std::max(0.0f, v);
        } else if (key == "duelTupiWins") {
            int v = 0;
            if (in >> v) gSave.stats.duelTupiWins = std::max(0, v);
        } else if (key == "duelRaraWins") {
            int v = 0;
            if (in >> v) gSave.stats.duelRaraWins = std::max(0, v);
        } else if (key == "bolaTupiWins") {
            int v = 0;
            if (in >> v) gSave.stats.bolaTupiWins = std::max(0, v);
        } else if (key == "bolaRaraWins") {
            int v = 0;
            if (in >> v) gSave.stats.bolaRaraWins = std::max(0, v);
        } else if (key == "zombieWins") {
            int v = 0;
            if (in >> v) gSave.stats.zombieWins = std::max(0, v);
        } else if (key == "zombieEndlessBestFlag") {
            int v = 0;
            if (in >> v) gSave.stats.zombieEndlessBestFlag = std::max(0, v);
        } else if (key == "sportTupiWins") {
            int v = 0;
            if (in >> v) gSave.stats.sportTupiWins = std::max(0, v);
        } else if (key == "sportRaraWins") {
            int v = 0;
            if (in >> v) gSave.stats.sportRaraWins = std::max(0, v);
        } else if (key == "labirinMaxUnlockedLevel") {
            int v = 1;
            if (in >> v) gSave.labirinMaxUnlockedLevel = std::clamp(v, 1, 32);
        } else if (key == "labirinStarsMask") {
            uint32_t v = 0;
            if (in >> v) gSave.labirinStarsMask = v;
        } else if (key == "labirinClearedMask") {
            uint32_t v = 0;
            if (in >> v) gSave.labirinClearedMask = v;
        } else if (key == "trophyMask") {
            uint32_t v = 0;
            if (in >> v) gSave.trophyMask = v;
        } else if (key == "introAdventureCleared") {
            int v = 0;
            if (in >> v) gSave.introAdventureCleared = (v != 0);
        } else if (key == "adventureUnlockedStage") {
            int v = 1;
            if (in >> v) gSave.adventureUnlockedStage = std::clamp(v, 1, 5);
        } else if (key == "adventureClearedMask") {
            uint32_t v = 0;
            if (in >> v) gSave.adventureClearedMask = v;
        } else if (key == "adventureArtifactsMask") {
            uint32_t v = 0;
            if (in >> v) gSave.adventureArtifactsMask = v;
        } else if (key == "adventureBestStuds") {
            int v = 0;
            if (in >> v) gSave.adventureBestStuds = std::max(0, v);
        } else if (key == "zombieAdventureMaxLevel") {
            int v = 1;
            if (in >> v) gSave.zombieAdventureMaxLevel = std::clamp(v, 1, 50);
        } else if (key == "zombieAdventureClearedLow") {
            uint32_t v = 0;
            if (in >> v) gSave.zombieAdventureClearedLow = v;
        } else if (key == "zombieAdventureClearedHigh") {
            uint32_t v = 0;
            if (in >> v) gSave.zombieAdventureClearedHigh = v;
        } else if (key == "zombieSurvivalClearedMask") {
            uint32_t v = 0;
            if (in >> v) gSave.zombieSurvivalClearedMask = v;
        } else if (key == "zombieSurvivalBestFlag") {
            int idx = -1, v = 0;
            if ((in >> idx >> v) && idx >= 0 && idx < 11) {
                gSave.zombieSurvivalBestFlags[static_cast<size_t>(idx)] = std::max(0, v);
            }
        } else if (key == "playgroundStars") {
            int v = 0;
            if (in >> v) gSave.playgroundStars = std::max(0, v);
        } else if (key == "shopUnlockedMask") {
            uint32_t v = 0;
            if (in >> v) gSave.shopUnlockedMask = v;
        } else if (key == "mostWantedGold") {
            long long v = 0;
            if (in >> v) gSave.mostWantedGold = std::max(0LL, v);
        } else if (key == "mostWantedBestBounty") {
            long long v = 0;
            if (in >> v) gSave.mostWantedBestBounty = std::max(0LL, v);
        } else if (key == "mostWantedUpgrade") {
            int idx = -1, lv = 0;
            if ((in >> idx >> lv) && idx >= 0 && idx < 8) {
                gSave.mostWantedUpgrades[static_cast<size_t>(idx)] = std::clamp(lv, 0, 10);
            }
        } else if (key == "homeCustom") {
            int v = 0;
            if (in >> v) {
                gSave.homeDecor.hasCustomLayout = (v != 0);
                if (gSave.homeDecor.hasCustomLayout) {
                    for (auto& rm : gSave.homeDecor.rooms) rm.items.clear();
                }
            }
        } else if (key == "homeFurnMask") {
            uint32_t v = 0;
            if (in >> v) gSave.homeDecor.furnitureUnlockedMask = v;
        } else if (key == "homeThemeMask") {
            uint32_t v = 0;
            if (in >> v) gSave.homeDecor.themeUnlockedMask = v;
        } else if (key == "homeRoomTheme") {
            int r = -1, w = 0, f = 0;
            if ((in >> r >> w >> f) && r >= 0 && r < home::ROOM_COUNT) {
                auto& rm = gSave.homeDecor.rooms[static_cast<size_t>(r)];
                rm.wallpaper = ClampEnum(w, home::WallpaperId::Count);
                rm.flooring  = ClampEnum(f, home::FlooringId::Count);
            }
        } else if (key == "homeItem") {
            int r = -1, fid = 0, gx = 0, gy = 0, rot = 0, on = 1;
            if ((in >> r >> fid >> gx >> gy >> rot >> on) && r >= 0 && r < home::ROOM_COUNT) {
                auto& rm = gSave.homeDecor.rooms[static_cast<size_t>(r)];
                home::FurnitureId id = ClampEnum(fid, home::FurnitureId::Count);
                home::PlaceFurniture(rm, static_cast<home::RoomId>(r), id, gx, gy, rot, on != 0);
            }
        }
    }

    EvaluateTrophies();
    return true;
}

bool Save(const char* filePath) {
    if (!filePath || filePath[0] == '\0') {
        return false;
    }

    std::ofstream out(filePath, std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }

    out << "p1Headwear " << static_cast<int>(gSave.loadouts[0].headwear) << "\n";
    out << "p1Outfit " << static_cast<int>(gSave.loadouts[0].outfit) << "\n";
    out << "p1Accessory " << static_cast<int>(gSave.loadouts[0].accessory) << "\n";
    out << "p1Trail " << static_cast<int>(gSave.loadouts[0].trail) << "\n";
    out << "p2Headwear " << static_cast<int>(gSave.loadouts[1].headwear) << "\n";
    out << "p2Outfit " << static_cast<int>(gSave.loadouts[1].outfit) << "\n";
    out << "p2Accessory " << static_cast<int>(gSave.loadouts[1].accessory) << "\n";
    out << "p2Trail " << static_cast<int>(gSave.loadouts[1].trail) << "\n";
    out << "aduSapiTupiWins " << gSave.stats.aduSapiTupiWins << "\n";
    out << "aduSapiRaraWins " << gSave.stats.aduSapiRaraWins << "\n";
    out << "bentengWins " << gSave.stats.bentengWins << "\n";
    out << "labirinClears " << gSave.stats.labirinClears << "\n";
    out << "labirinBestTime " << gSave.stats.labirinBestTime << "\n";
    out << "duelTupiWins " << gSave.stats.duelTupiWins << "\n";
    out << "duelRaraWins " << gSave.stats.duelRaraWins << "\n";
    out << "bolaTupiWins " << gSave.stats.bolaTupiWins << "\n";
    out << "bolaRaraWins " << gSave.stats.bolaRaraWins << "\n";
    out << "zombieWins " << gSave.stats.zombieWins << "\n";
    out << "zombieEndlessBestFlag " << gSave.stats.zombieEndlessBestFlag << "\n";
    out << "sportTupiWins " << gSave.stats.sportTupiWins << "\n";
    out << "sportRaraWins " << gSave.stats.sportRaraWins << "\n";
    out << "labirinMaxUnlockedLevel " << gSave.labirinMaxUnlockedLevel << "\n";
    out << "labirinStarsMask " << gSave.labirinStarsMask << "\n";
    out << "labirinClearedMask " << gSave.labirinClearedMask << "\n";
    out << "trophyMask " << gSave.trophyMask << "\n";
    out << "introAdventureCleared " << (gSave.introAdventureCleared ? 1 : 0) << "\n";
    out << "adventureUnlockedStage " << gSave.adventureUnlockedStage << "\n";
    out << "adventureClearedMask " << gSave.adventureClearedMask << "\n";
    out << "adventureArtifactsMask " << gSave.adventureArtifactsMask << "\n";
    out << "adventureBestStuds " << gSave.adventureBestStuds << "\n";
    out << "zombieAdventureMaxLevel " << gSave.zombieAdventureMaxLevel << "\n";
    out << "zombieAdventureClearedLow " << gSave.zombieAdventureClearedLow << "\n";
    out << "zombieAdventureClearedHigh " << gSave.zombieAdventureClearedHigh << "\n";
    out << "zombieSurvivalClearedMask " << gSave.zombieSurvivalClearedMask << "\n";
    for (int i = 0; i < 11; ++i) {
        if (gSave.zombieSurvivalBestFlags[static_cast<size_t>(i)] > 0) {
            out << "zombieSurvivalBestFlag " << i << " " << gSave.zombieSurvivalBestFlags[static_cast<size_t>(i)] << "\n";
        }
    }
    out << "playgroundStars " << gSave.playgroundStars << "\n";
    out << "shopUnlockedMask " << gSave.shopUnlockedMask << "\n";
    out << "mostWantedGold " << gSave.mostWantedGold << "\n";
    out << "mostWantedBestBounty " << gSave.mostWantedBestBounty << "\n";
    for (int i = 0; i < 8; ++i) {
        if (gSave.mostWantedUpgrades[static_cast<size_t>(i)] > 0) {
            out << "mostWantedUpgrade " << i << " " << gSave.mostWantedUpgrades[static_cast<size_t>(i)] << "\n";
        }
    }
    out << "homeFurnMask " << gSave.homeDecor.furnitureUnlockedMask << "\n";
    out << "homeThemeMask " << gSave.homeDecor.themeUnlockedMask << "\n";
    out << "homeCustom " << (gSave.homeDecor.hasCustomLayout ? 1 : 0) << "\n";
    for (int r = 0; r < home::ROOM_COUNT; ++r) {
        const auto& rm = gSave.homeDecor.rooms[static_cast<size_t>(r)];
        out << "homeRoomTheme " << r << " "
            << static_cast<int>(rm.wallpaper) << " "
            << static_cast<int>(rm.flooring) << "\n";
        if (gSave.homeDecor.hasCustomLayout) {
            for (const auto& item : rm.items) {
                out << "homeItem " << r << " "
                    << static_cast<int>(item.id) << " "
                    << item.gridX << " "
                    << item.gridY << " "
                    << item.rotation << " "
                    << (item.isOn ? 1 : 0) << "\n";
            }
        }
    }
    return out.good();
}

void ResetAll(const char* filePath) {
    gSave = SaveData{};
    CustomizationStore::ResetAll();
    Save(filePath);
}

void ApplyToCustomizationStore() {
    CustomizationStore::GetMutable(PlayerId::Tupi) = gSave.loadouts[0];
    CustomizationStore::GetMutable(PlayerId::Rara) = gSave.loadouts[1];
    CustomizationStore::SanitizeLockedItems(PlayerId::Tupi, gSave.trophyMask, gSave.shopUnlockedMask);
    CustomizationStore::SanitizeLockedItems(PlayerId::Rara, gSave.trophyMask, gSave.shopUnlockedMask);
}

void SyncCustomizationAndSave(const char* filePath) {
    gSave.loadouts[0] = CustomizationStore::Get(PlayerId::Tupi);
    gSave.loadouts[1] = CustomizationStore::Get(PlayerId::Rara);
    if (!CustomizationStore::IsHeadwearUnlocked(gSave.loadouts[0].headwear, gSave.trophyMask, gSave.shopUnlockedMask)) gSave.loadouts[0].headwear = HeadwearType::Default;
    if (!CustomizationStore::IsOutfitUnlocked(gSave.loadouts[0].outfit, gSave.trophyMask, gSave.shopUnlockedMask))     gSave.loadouts[0].outfit = OutfitType::Default;
    if (!CustomizationStore::IsHeadwearUnlocked(gSave.loadouts[1].headwear, gSave.trophyMask, gSave.shopUnlockedMask)) gSave.loadouts[1].headwear = HeadwearType::Default;
    if (!CustomizationStore::IsOutfitUnlocked(gSave.loadouts[1].outfit, gSave.trophyMask, gSave.shopUnlockedMask))     gSave.loadouts[1].outfit = OutfitType::Default;
    Save(filePath);
}

void SyncStatsAndSave(const PlaygroundStats& stats, const char* filePath) {
    gSave.stats = stats;
    EvaluateTrophies();
    Save(filePath);
}

void AddPlaygroundStars(int amount, const char* filePath) {
    if (amount <= 0) return;
    gSave.playgroundStars += amount;
    Save(filePath);
}

bool SpendPlaygroundStars(int cost, uint32_t shopBit, const char* filePath) {
    if (shopBit == 0u || (gSave.shopUnlockedMask & shopBit) != 0u) return false;
    if (cost < 0 || gSave.playgroundStars < cost) return false;
    gSave.playgroundStars -= cost;
    gSave.shopUnlockedMask |= shopBit;
    Save(filePath);
    return true;
}

bool IsShopItemUnlocked(uint32_t shopBit) {
    return (gSave.shopUnlockedMask & shopBit) != 0u;
}

bool BuyHomeFurniture(home::FurnitureId id, const char* filePath) {
    const auto& def = home::GetFurnitureDef(id);
    if (def.starCost <= 0) return true;
    uint32_t bit = home::GetFurnitureUnlockBit(id);
    if (bit == 0u || (gSave.homeDecor.furnitureUnlockedMask & bit) != 0u) return false;
    if (gSave.playgroundStars < def.starCost) return false;
    gSave.playgroundStars -= def.starCost;
    gSave.homeDecor.furnitureUnlockedMask |= bit;
    Save(filePath);
    return true;
}

bool BuyHomeWallpaper(home::WallpaperId id, const char* filePath) {
    const auto& def = home::GetWallpaperDef(id);
    if (def.starCost <= 0 || def.unlockBit == 0u) return true;
    if ((gSave.homeDecor.themeUnlockedMask & def.unlockBit) != 0u) return false;
    if (gSave.playgroundStars < def.starCost) return false;
    gSave.playgroundStars -= def.starCost;
    gSave.homeDecor.themeUnlockedMask |= def.unlockBit;
    Save(filePath);
    return true;
}

bool BuyHomeFlooring(home::FlooringId id, const char* filePath) {
    const auto& def = home::GetFlooringDef(id);
    if (def.starCost <= 0 || def.unlockBit == 0u) return true;
    if ((gSave.homeDecor.themeUnlockedMask & def.unlockBit) != 0u) return false;
    if (gSave.playgroundStars < def.starCost) return false;
    gSave.playgroundStars -= def.starCost;
    gSave.homeDecor.themeUnlockedMask |= def.unlockBit;
    Save(filePath);
    return true;
}

void AddMostWantedProgress(long long goldEarned, long long runBounty, const char* filePath) {
    if (goldEarned > 0) {
        gSave.mostWantedGold += goldEarned;
    }
    if (runBounty > gSave.mostWantedBestBounty) {
        gSave.mostWantedBestBounty = runBounty;
    }
    Save(filePath);
}

bool BuyMostWantedUpgrade(int upgradeIndex, long long cost, int maxLevel, const char* filePath) {
    if (upgradeIndex < 0 || upgradeIndex >= 8) return false;
    int& curLv = gSave.mostWantedUpgrades[static_cast<size_t>(upgradeIndex)];
    if (curLv >= maxLevel || cost < 0 || gSave.mostWantedGold < cost) return false;
    gSave.mostWantedGold -= cost;
    curLv++;
    Save(filePath);
    return true;
}

bool IsZombieAdventureCleared(int level1To50) {
    if (level1To50 < 1 || level1To50 > 50) return false;
    int bit = level1To50 - 1;
    if (bit < 32) return (gSave.zombieAdventureClearedLow & (1u << bit)) != 0u;
    return (gSave.zombieAdventureClearedHigh & (1u << (bit - 32))) != 0u;
}

int CountZombieAdventureCleared() {
    int count = 0;
    for (int lv = 1; lv <= 50; ++lv) {
        if (IsZombieAdventureCleared(lv)) ++count;
    }
    return count;
}

void MarkZombieAdventureCleared(int level1To50, const char* filePath) {
    if (level1To50 < 1 || level1To50 > 50) return;
    int bit = level1To50 - 1;
    if (bit < 32) {
        gSave.zombieAdventureClearedLow |= (1u << bit);
    } else {
        gSave.zombieAdventureClearedHigh |= (1u << (bit - 32));
    }
    gSave.zombieAdventureMaxLevel = std::max(gSave.zombieAdventureMaxLevel, std::min(50, level1To50 + 1));
    EvaluateTrophies();
    Save(filePath);
}

bool IsZombieSurvivalCleared(int survivalId) {
    if (survivalId < 0 || survivalId >= 11) return false;
    return (gSave.zombieSurvivalClearedMask & (1u << survivalId)) != 0u;
}

int CountZombieSurvivalCleared() {
    int count = 0;
    for (int i = 0; i < 11; ++i) {
        if (IsZombieSurvivalCleared(i)) ++count;
    }
    return count;
}

void RecordZombieSurvivalResult(int survivalId, int flagsSurvived, bool won, const char* filePath) {
    if (survivalId < 0 || survivalId >= 11) return;
    auto idx = static_cast<size_t>(survivalId);
    if (flagsSurvived > gSave.zombieSurvivalBestFlags[idx]) {
        gSave.zombieSurvivalBestFlags[idx] = flagsSurvived;
    }
    if (won) {
        gSave.zombieSurvivalClearedMask |= (1u << survivalId);
    }
    if (survivalId == 10 && flagsSurvived > gSave.stats.zombieEndlessBestFlag) {
        gSave.stats.zombieEndlessBestFlag = flagsSurvived;
    }
    EvaluateTrophies();
    Save(filePath);
}

uint32_t EvaluateTrophies() {
    uint32_t before = gSave.trophyMask;
    if (gSave.stats.aduSapiTupiWins + gSave.stats.aduSapiRaraWins >= 3) {
        gSave.trophyMask |= TrophyBit(TrophyId::AduSapiChamp);
    }
    if (gSave.stats.bentengWins >= 1) {
        gSave.trophyMask |= TrophyBit(TrophyId::BentengHero);
    }
    if (gSave.stats.labirinClears >= 1) {
        gSave.trophyMask |= TrophyBit(TrophyId::LabirinMaster);
    }
    if (gSave.stats.duelTupiWins + gSave.stats.duelRaraWins >= 3) {
        gSave.trophyMask |= TrophyBit(TrophyId::DuelSensei);
    }
    if (gSave.stats.bolaTupiWins + gSave.stats.bolaRaraWins >= 3) {
        gSave.trophyMask |= TrophyBit(TrophyId::BolaCaptain);
    }
    if (gSave.stats.zombieWins >= 1 || gSave.stats.zombieEndlessBestFlag >= 5 || CountZombieAdventureCleared() >= 1) {
        gSave.trophyMask |= TrophyBit(TrophyId::ZombieGardener);
    }
    if (gSave.introAdventureCleared || (gSave.adventureClearedMask & (1u << 4)) != 0u) {
        gSave.trophyMask |= TrophyBit(TrophyId::ParkArchitect);
    }
    return gSave.trophyMask & (~before);
}

int CountUnlockedTrophies() {
    int count = 0;
    for (int i = 0; i < static_cast<int>(TrophyId::Count); ++i) {
        if ((gSave.trophyMask & (1u << i)) != 0u) ++count;
    }
    return count;
}

} // namespace SaveManager

} // namespace trp
