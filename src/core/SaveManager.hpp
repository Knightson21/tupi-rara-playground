#pragma once

#include "core/Customization.hpp"
#include "games/rumah/HomeDecorLogic.hpp"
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

    // Kebun Zombie Classic PvZ (50 Adventure Levels + 11 Survival Modes) persistent progress
    int zombieAdventureMaxLevel = 1;          // 1..50
    uint32_t zombieAdventureClearedLow = 0;   // Levels 1..32 (bits 0..31)
    uint32_t zombieAdventureClearedHigh = 0;  // Levels 33..50 (bits 0..17)
    uint32_t zombieSurvivalClearedMask = 0;   // Survival modes 0..10 (bits 0..10)
    std::array<int, 11> zombieSurvivalBestFlags{};

    // Shared 2P Bintang Taman (Playground Stars) progression & Rumah shop unlocks
    int playgroundStars = 0;
    uint32_t shopUnlockedMask = 0;

    // Most Wanted (Bounty of One-inspired 2P Survivor Incremental) persistent progression
    long long mostWantedGold = 0;
    long long mostWantedBestBounty = 0;
    std::array<int, 8> mostWantedUpgrades{};

    // Rumah Tupi & Rara — Animal Crossing 3-Room Interior & Furniture Catalog
    home::HomeState homeDecor = home::CreateDefaultHomeState();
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

// Shared 2P Bintang Taman helpers
void AddPlaygroundStars(int amount, const char* filePath = DEFAULT_SAVE_FILE);
bool SpendPlaygroundStars(int cost, uint32_t shopBit, const char* filePath = DEFAULT_SAVE_FILE);
bool IsShopItemUnlocked(uint32_t shopBit);

// Rumah Interior Decorator catalog unlock & layout persistence
bool BuyHomeFurniture(home::FurnitureId id, const char* filePath = DEFAULT_SAVE_FILE);
bool BuyHomeWallpaper(home::WallpaperId id, const char* filePath = DEFAULT_SAVE_FILE);
bool BuyHomeFlooring(home::FlooringId id, const char* filePath = DEFAULT_SAVE_FILE);

// Most Wanted incremental gold & permanent Saloon upgrade helpers
void AddMostWantedProgress(long long goldEarned, long long runBounty, const char* filePath = DEFAULT_SAVE_FILE);
bool BuyMostWantedUpgrade(int upgradeIndex, long long cost, int maxLevel = 10, const char* filePath = DEFAULT_SAVE_FILE);

// Kebun Zombie 50-Adventure & 11-Survival progress helpers
bool IsZombieAdventureCleared(int level1To50);
int CountZombieAdventureCleared();
void MarkZombieAdventureCleared(int level1To50, const char* filePath = DEFAULT_SAVE_FILE);
bool IsZombieSurvivalCleared(int survivalId);
int CountZombieSurvivalCleared();
void RecordZombieSurvivalResult(int survivalId, int flagsSurvived, bool won, const char* filePath = DEFAULT_SAVE_FILE);

// Evaluate trophy thresholds against stats & return newly unlocked bitmask
uint32_t EvaluateTrophies();
int CountUnlockedTrophies();

} // namespace SaveManager

} // namespace trp
