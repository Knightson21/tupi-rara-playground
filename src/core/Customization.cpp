#include "core/Customization.hpp"

#include "raylib.h"

namespace trp {

namespace CustomizationStore {

namespace {
    std::array<CharacterLoadout, PLAYER_COUNT> gLoadouts{};

    int WrapIndex(int current, int delta, int count) {
        int next = (current + delta) % count;
        if (next < 0) next += count;
        return next;
    }
}

const CharacterLoadout& Get(PlayerId id) {
    return gLoadouts[static_cast<int>(id)];
}

CharacterLoadout& GetMutable(PlayerId id) {
    return gLoadouts[static_cast<int>(id)];
}

void ResetAll() {
    gLoadouts[0] = CharacterLoadout{};
    gLoadouts[1] = CharacterLoadout{};
}

void CycleHeadwear(PlayerId id, int delta) {
    auto& lo = GetMutable(id);
    int next = WrapIndex(static_cast<int>(lo.headwear), delta, static_cast<int>(HeadwearType::Count));
    lo.headwear = static_cast<HeadwearType>(next);
}

void CycleOutfit(PlayerId id, int delta) {
    auto& lo = GetMutable(id);
    int next = WrapIndex(static_cast<int>(lo.outfit), delta, static_cast<int>(OutfitType::Count));
    lo.outfit = static_cast<OutfitType>(next);
}

void CycleAccessory(PlayerId id, int delta) {
    auto& lo = GetMutable(id);
    int next = WrapIndex(static_cast<int>(lo.accessory), delta, static_cast<int>(AccessoryType::Count));
    lo.accessory = static_cast<AccessoryType>(next);
}

void Randomize(PlayerId id) {
    auto& lo = GetMutable(id);
    lo.headwear = static_cast<HeadwearType>(GetRandomValue(0, static_cast<int>(HeadwearType::Count) - 1));
    lo.outfit = static_cast<OutfitType>(GetRandomValue(0, static_cast<int>(OutfitType::Count) - 1));
    lo.accessory = static_cast<AccessoryType>(GetRandomValue(0, static_cast<int>(AccessoryType::Count) - 1));
}

const char* GetHeadwearName(PlayerId id, HeadwearType type) {
    bool isTupi = (id == PlayerId::Tupi);
    switch (type) {
        case HeadwearType::Default:   return isTupi ? "Polos (Asli)" : "Pita Mint (Asli)";
        case HeadwearType::Hat:       return isTupi ? "Topi Koboi" : "Topi Jerami";
        case HeadwearType::Crown:     return "Mahkota Emas";
        case HeadwearType::PartyHat:  return "Topi Pesta";
        case HeadwearType::WizardHat: return "Topi Penyihir";
        case HeadwearType::Bandana:   return isTupi ? "Bandana Merah" : "Mahkota Bunga";
        case HeadwearType::Count:     break;
    }
    return "Polos";
}

const char* GetOutfitName(PlayerId id, OutfitType type) {
    bool isTupi = (id == PlayerId::Tupi);
    switch (type) {
        case OutfitType::Default:    return isTupi ? "Ransel Asli" : "Gaun Pink Asli";
        case OutfitType::Sailor:     return "Kaos Pelaut";
        case OutfitType::WinterCoat: return "Jaket Hangat";
        case OutfitType::Explorer:   return "Rompi Safari";
        case OutfitType::HeroCape:   return "Kostum Pahlawan";
        case OutfitType::Count:      break;
    }
    return "Asli";
}

const char* GetAccessoryName(AccessoryType type) {
    switch (type) {
        case AccessoryType::None:         return "Tanpa Aksesoris";
        case AccessoryType::RoundGlasses: return "Kacamata Bulat";
        case AccessoryType::StarShades:   return "Kacamata Bintang";
        case AccessoryType::Scarf:        return "Syal Hangat";
        case AccessoryType::Count:        break;
    }
    return "Tanpa Aksesoris";
}

} // namespace CustomizationStore

} // namespace trp
