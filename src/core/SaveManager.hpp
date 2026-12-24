#pragma once

#include "core/Customization.hpp"
#include <array>
#include <cstdint>

namespace trp {

struct PlaygroundStats {
    int aduSapiTupiWins = 0;
    int aduSapiRaraWins = 0;
    int bentengWins = 0;
    int labirinClears = 0;
    float labirinBestTime = 0.0f;
    int duelTupiWins = 0;
    int duelRaraWins = 0;
    int bolaTupiWins = 0;
    int bolaRaraWins = 0;
    int zombieWins = 0;
    int zombieEndlessBestFlag = 0;
    int sportTupiWins = 0;
    int sportRaraWins = 0;
};

struct SaveData {
    std::array<CharacterLoadout, PLAYER_COUNT> loadouts{};
    PlaygroundStats stats{};
    int labirinMaxUnlockedLevel = 1;
    uint32_t labirinStarsMask = 0;
    uint32_t labirinClearedMask = 0;
    uint32_t trophyMask = 0;

    // Ekspedisi Gerbang LEGO (5 Stage) persistent progress
    bool introAdventureCleared = false;
    int adventureUnlockedStage = 1;
    uint32_t adventureClearedMask = 0;
    uint32_t adventureArtifactsMask = 0;
    int adventureBestStuds = 0;
};

namespace SaveManager {

constexpr const char* DEFAULT_SAVE_FILE = "tupi_rara_save.cfg";

const SaveData& Get();
SaveData& GetMutable();

bool Load(const char* filePath = DEFAULT_SAVE_FILE);
bool Save(const char* filePath = DEFAULT_SAVE_FILE);
void ResetAll(const char* filePath = DEFAULT_SAVE_FILE);

// Convenience helpers to synchronize runtime stores with persistent SaveData
void ApplyToCustomizationStore();
void SyncCustomizationAndSave(const char* filePath = DEFAULT_SAVE_FILE);
void SyncStatsAndSave(const PlaygroundStats& stats, const char* filePath = DEFAULT_SAVE_FILE);

// Evaluate trophy thresholds against stats & return newly unlocked bitmask
uint32_t EvaluateTrophies();
int CountUnlockedTrophies();

} // namespace SaveManager

} // namespace trp
