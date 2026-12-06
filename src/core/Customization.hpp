#pragma once

#include "core/Constants.hpp"
#include <array>

namespace trp {

enum class HeadwearType : int {
    Default = 0,
    Hat = 1,        // Tupi: Topi Koboi, Rara: Topi Jerami
    Crown = 2,      // Mahkota Emas
    PartyHat = 3,   // Topi Pesta
    WizardHat = 4,  // Topi Penyihir
    Bandana = 5,    // Tupi: Bandana Merah, Rara: Mahkota Bunga
    Count = 6
};

enum class OutfitType : int {
    Default = 0,
    Sailor = 1,     // Kaos Pelaut Garis Biru-Putih
    WinterCoat = 2, // Jaket Hangat Berbulu
    Explorer = 3,   // Rompi Penjelajah
    HeroCape = 4,   // Kostum Pahlawan Super
    Count = 5
};

enum class AccessoryType : int {
    None = 0,
    RoundGlasses = 1, // Kacamata Bulat
    StarShades = 2,   // Kacamata Bintang
    Scarf = 3,        // Syal Hangat Berkibar
    Count = 4
};

struct CharacterLoadout {
    HeadwearType headwear = HeadwearType::Default;
    OutfitType outfit = OutfitType::Default;
    AccessoryType accessory = AccessoryType::None;
};

namespace CustomizationStore {

const CharacterLoadout& Get(PlayerId id);
CharacterLoadout& GetMutable(PlayerId id);
void ResetAll();

void CycleHeadwear(PlayerId id, int delta);
void CycleOutfit(PlayerId id, int delta);
void CycleAccessory(PlayerId id, int delta);
void Randomize(PlayerId id);

const char* GetHeadwearName(PlayerId id, HeadwearType type);
const char* GetOutfitName(PlayerId id, OutfitType type);
const char* GetAccessoryName(AccessoryType type);

} // namespace CustomizationStore

} // namespace trp
