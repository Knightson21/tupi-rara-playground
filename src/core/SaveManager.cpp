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
        } else if (key == "p2Headwear") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].headwear = ClampEnum(v, HeadwearType::Count);
        } else if (key == "p2Outfit") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].outfit = ClampEnum(v, OutfitType::Count);
        } else if (key == "p2Accessory") {
            int v = 0;
            if (in >> v) gSave.loadouts[1].accessory = ClampEnum(v, AccessoryType::Count);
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
        } else if (key == "labirinMaxUnlockedLevel") {
            int v = 1;
            if (in >> v) gSave.labirinMaxUnlockedLevel = std::clamp(v, 1, 16);
        } else if (key == "labirinStarsMask") {
            uint32_t v = 0;
            if (in >> v) gSave.labirinStarsMask = v;
        } else if (key == "trophyMask") {
            uint32_t v = 0;
            if (in >> v) gSave.trophyMask = v;
        }
    }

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
    out << "p2Headwear " << static_cast<int>(gSave.loadouts[1].headwear) << "\n";
    out << "p2Outfit " << static_cast<int>(gSave.loadouts[1].outfit) << "\n";
    out << "p2Accessory " << static_cast<int>(gSave.loadouts[1].accessory) << "\n";
    out << "aduSapiTupiWins " << gSave.stats.aduSapiTupiWins << "\n";
    out << "aduSapiRaraWins " << gSave.stats.aduSapiRaraWins << "\n";
    out << "bentengWins " << gSave.stats.bentengWins << "\n";
    out << "labirinClears " << gSave.stats.labirinClears << "\n";
    out << "labirinBestTime " << gSave.stats.labirinBestTime << "\n";
    out << "duelTupiWins " << gSave.stats.duelTupiWins << "\n";
    out << "duelRaraWins " << gSave.stats.duelRaraWins << "\n";
    out << "bolaTupiWins " << gSave.stats.bolaTupiWins << "\n";
    out << "bolaRaraWins " << gSave.stats.bolaRaraWins << "\n";
    out << "labirinMaxUnlockedLevel " << gSave.labirinMaxUnlockedLevel << "\n";
    out << "labirinStarsMask " << gSave.labirinStarsMask << "\n";
    out << "trophyMask " << gSave.trophyMask << "\n";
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
}

void SyncCustomizationAndSave(const char* filePath) {
    gSave.loadouts[0] = CustomizationStore::Get(PlayerId::Tupi);
    gSave.loadouts[1] = CustomizationStore::Get(PlayerId::Rara);
    Save(filePath);
}

void SyncStatsAndSave(const PlaygroundStats& stats, const char* filePath) {
    gSave.stats = stats;
    Save(filePath);
}

} // namespace SaveManager

} // namespace trp
