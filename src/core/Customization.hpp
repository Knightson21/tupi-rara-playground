#pragma once

#include "core/Constants.hpp"
#include <array>
#include <cstdint>

namespace trp {

enum class TrophyId : int {
    AduSapiChamp = 0,  // Menang 3x Adu Sapi -> Topi Tanduk Sapi
    BentengHero = 1,   // Menang Pertahankan Benteng -> Helm Ksatria Benteng
    LabirinMaster = 2, // Tamat 8 Level Labirin -> Topi Detektif Labirin
    DuelSensei = 3,    // Menang 3x Duel Taman 3D -> Ikat Kepala Dojo
    BolaCaptain = 4,   // Menang 3x Bola Taman -> Jersey Kapten Bintang
    ZombieGardener = 5,// Menang / Flag 5 Kebun Zombie -> Overall Tukang Kebun
    ParkArchitect = 6, // Tamat Ekspedisi Gerbang LEGO (5 Stage) -> Topi Fedora Indy
    Count = 7
};

constexpr uint32_t TrophyBit(TrophyId id) {
    return 1u << static_cast<int>(id);
}

enum class HeadwearType : int {
    Default = 0,
    Hat = 1,          // Tupi: Topi Koboi, Rara: Topi Jerami
    Crown = 2,        // Mahkota Emas
    PartyHat = 3,     // Topi Pesta
    WizardHat = 4,    // Topi Penyihir
    Bandana = 5,      // Tupi: Bandana Merah, Rara: Mahkota Bunga
    // Secret Trophy Unlockables:
    CowHorns = 6,     // Trophy: Adu Sapi Champ
    KnightHelm = 7,   // Trophy: Benteng Hero
    DetectiveHat = 8, // Trophy: Labirin Master
    DojoHeadband = 9, // Trophy: Duel Sensei
    IndyFedora = 10,  // Trophy: Park Architect (Ekspedisi Gerbang LEGO)
    Count = 11
};

enum class OutfitType : int {
    Default = 0,
    Sailor = 1,           // Kaos Pelaut Garis Biru-Putih
    WinterCoat = 2,       // Jaket Hangat Berbulu
    Explorer = 3,         // Rompi Penjelajah
    HeroCape = 4,         // Kostum Pahlawan Super
    // Secret Trophy Unlockable:
    CaptainJersey = 5,    // Trophy: Bola Captain
    // New Detailed Wardrobe Collection:
    MartialGi = 6,        // Seragam Gi Bela Diri
    ParkHoodie = 7,       // Hoodie Taman Pastel
    RoyalTunic = 8,       // Setelan Bangsawan
    GardenerOveralls = 9, // Trophy: ZombieGardener (Overall Tukang Kebun Denim)
    Count = 10
};

enum class AccessoryType : int {
    None = 0,
    RoundGlasses = 1, // Kacamata Bulat
    StarShades = 2,   // Kacamata Bintang
    Scarf = 3,        // Syal Hangat Berkibar
    MiniBackpack = 4, // Tas Ransel Petualang Mini
    Bowtie = 5,       // Dasi Kupu-Kupu Manis
    PilotGoggles = 6, // Goggle Petualang di Dahi
    Count = 7
};

enum class TrailType : int {
    None = 0,         // Polos
    GoldenStars = 1,  // Bintang Emas
    PinkHearts = 2,   // Hati Pink
    Rainbow = 3,      // Pelangi
    Elemental = 4,    // Api Tupai (Tupi) / Kilau Mint (Rara)
    Count = 5
};

struct CharacterLoadout {
    HeadwearType headwear = HeadwearType::Default;
    OutfitType outfit = OutfitType::Default;
    AccessoryType accessory = AccessoryType::None;
    TrailType trail = TrailType::None;
};

namespace CustomizationStore {

const CharacterLoadout& Get(PlayerId id);
CharacterLoadout& GetMutable(PlayerId id);
void ResetAll();

void CycleHeadwear(PlayerId id, int delta);
void CycleOutfit(PlayerId id, int delta);
void CycleAccessory(PlayerId id, int delta);
void CycleTrail(PlayerId id, int delta);
void Randomize(PlayerId id, uint32_t trophyMask = 0xFFFFFFFFu, uint32_t shopMask = 0u);

bool IsHeadwearUnlocked(HeadwearType type, uint32_t trophyMask, uint32_t shopMask = 0u);
bool IsOutfitUnlocked(OutfitType type, uint32_t trophyMask, uint32_t shopMask = 0u);
uint32_t GetHeadwearShopBit(HeadwearType type);
uint32_t GetOutfitShopBit(OutfitType type);
int GetHeadwearStarCost(HeadwearType type);
int GetOutfitStarCost(OutfitType type);
const char* GetHeadwearUnlockHint(HeadwearType type);
const char* GetOutfitUnlockHint(OutfitType type);
void SanitizeLockedItems(PlayerId id, uint32_t trophyMask, uint32_t shopMask = 0u);

const char* GetHeadwearName(PlayerId id, HeadwearType type);
const char* GetOutfitName(PlayerId id, OutfitType type);
const char* GetAccessoryName(AccessoryType type);
const char* GetTrailName(PlayerId id, TrailType type);

} // namespace CustomizationStore

} // namespace trp
