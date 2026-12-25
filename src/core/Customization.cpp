#include "core/Customization.hpp"

#include <random>
#include <vector>

namespace trp {

namespace CustomizationStore {

namespace {
    std::array<CharacterLoadout, PLAYER_COUNT> gLoadouts{};

    int WrapIndex(int current, int delta, int count) {
        int next = (current + delta) % count;
        if (next < 0) next += count;
        return next;
    }

    int RandomIndex(int count) {
        static std::mt19937 rng{std::random_device{}()};
        std::uniform_int_distribution<int> dist(0, count - 1);
        return dist(rng);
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

void CycleTrail(PlayerId id, int delta) {
    auto& lo = GetMutable(id);
    int next = WrapIndex(static_cast<int>(lo.trail), delta, static_cast<int>(TrailType::Count));
    lo.trail = static_cast<TrailType>(next);
}

bool IsHeadwearUnlocked(HeadwearType type, uint32_t trophyMask) {
    switch (type) {
        case HeadwearType::CowHorns:     return (trophyMask & TrophyBit(TrophyId::AduSapiChamp)) != 0u;
        case HeadwearType::KnightHelm:   return (trophyMask & TrophyBit(TrophyId::BentengHero)) != 0u;
        case HeadwearType::DetectiveHat: return (trophyMask & TrophyBit(TrophyId::LabirinMaster)) != 0u;
        case HeadwearType::DojoHeadband: return (trophyMask & TrophyBit(TrophyId::DuelSensei)) != 0u;
        case HeadwearType::IndyFedora:   return (trophyMask & TrophyBit(TrophyId::ParkArchitect)) != 0u;
        default:                         return true;
    }
}

bool IsOutfitUnlocked(OutfitType type, uint32_t trophyMask) {
    switch (type) {
        case OutfitType::CaptainJersey:    return (trophyMask & TrophyBit(TrophyId::BolaCaptain)) != 0u;
        case OutfitType::GardenerOveralls: return (trophyMask & TrophyBit(TrophyId::ZombieGardener)) != 0u;
        default:                           return true;
    }
}

const char* GetHeadwearUnlockHint(HeadwearType type) {
    switch (type) {
        case HeadwearType::CowHorns:     return "Buka: Menang 3x Adu Sapi";
        case HeadwearType::KnightHelm:   return "Buka: Menang Pertahankan Benteng";
        case HeadwearType::DetectiveHat: return "Buka: Tamat 8 Level Labirin";
        case HeadwearType::DojoHeadband: return "Buka: Menang 3x Duel Taman 3D";
        case HeadwearType::IndyFedora:   return "Buka: Tamat Ekspedisi Gerbang LEGO";
        default:                         return "";
    }
}

const char* GetOutfitUnlockHint(OutfitType type) {
    switch (type) {
        case OutfitType::CaptainJersey:    return "Buka: Menang 3x Bola Taman";
        case OutfitType::GardenerOveralls: return "Buka: Menang Kebun Zombie / Flag 5";
        default:                           return "";
    }
}

void SanitizeLockedItems(PlayerId id, uint32_t trophyMask) {
    auto& lo = GetMutable(id);
    if (!IsHeadwearUnlocked(lo.headwear, trophyMask)) {
        lo.headwear = HeadwearType::Default;
    }
    if (!IsOutfitUnlocked(lo.outfit, trophyMask)) {
        lo.outfit = OutfitType::Default;
    }
}

void Randomize(PlayerId id, uint32_t trophyMask) {
    auto& lo = GetMutable(id);

    std::vector<HeadwearType> availHw;
    for (int i = 0; i < static_cast<int>(HeadwearType::Count); ++i) {
        auto hw = static_cast<HeadwearType>(i);
        if (IsHeadwearUnlocked(hw, trophyMask)) availHw.push_back(hw);
    }
    if (!availHw.empty()) {
        lo.headwear = availHw[static_cast<size_t>(RandomIndex(static_cast<int>(availHw.size())))];
    }

    std::vector<OutfitType> availOut;
    for (int i = 0; i < static_cast<int>(OutfitType::Count); ++i) {
        auto out = static_cast<OutfitType>(i);
        if (IsOutfitUnlocked(out, trophyMask)) availOut.push_back(out);
    }
    if (!availOut.empty()) {
        lo.outfit = availOut[static_cast<size_t>(RandomIndex(static_cast<int>(availOut.size())))];
    }

    lo.accessory = static_cast<AccessoryType>(RandomIndex(static_cast<int>(AccessoryType::Count)));
    lo.trail = static_cast<TrailType>(RandomIndex(static_cast<int>(TrailType::Count)));
}

const char* GetHeadwearName(PlayerId id, HeadwearType type) {
    bool isTupi = (id == PlayerId::Tupi);
    switch (type) {
        case HeadwearType::Default:      return isTupi ? "Polos (Asli)" : "Pita Mint (Asli)";
        case HeadwearType::Hat:          return isTupi ? "Topi Koboi" : "Topi Jerami";
        case HeadwearType::Crown:        return "Mahkota Emas";
        case HeadwearType::PartyHat:     return "Topi Pesta";
        case HeadwearType::WizardHat:    return "Topi Penyihir";
        case HeadwearType::Bandana:      return isTupi ? "Bandana Merah" : "Mahkota Bunga";
        case HeadwearType::CowHorns:     return "Topi Tanduk Sapi";
        case HeadwearType::KnightHelm:   return "Helm Ksatria";
        case HeadwearType::DetectiveHat: return "Topi Detektif";
        case HeadwearType::DojoHeadband: return "Ikat Kepala Dojo";
        case HeadwearType::IndyFedora:   return isTupi ? "Topi Fedora Indy" : "Topi Safari Pita";
        case HeadwearType::Count:        break;
    }
    return "Polos";
}

const char* GetOutfitName(PlayerId id, OutfitType type) {
    bool isTupi = (id == PlayerId::Tupi);
    switch (type) {
        case OutfitType::Default:          return isTupi ? "Kaos Petualang Asli" : "Gaun Lipit Pink Asli";
        case OutfitType::Sailor:           return "Kaos Pelaut";
        case OutfitType::WinterCoat:       return "Jaket Hangat";
        case OutfitType::Explorer:         return "Rompi Safari";
        case OutfitType::HeroCape:         return "Kostum Pahlawan";
        case OutfitType::CaptainJersey:    return "Jersey Kapten";
        case OutfitType::MartialGi:        return "Seragam Gi Bela Diri";
        case OutfitType::ParkHoodie:       return "Hoodie Taman Santai";
        case OutfitType::RoyalTunic:       return "Setelan Bangsawan";
        case OutfitType::GardenerOveralls: return "Overall Tukang Kebun";
        case OutfitType::Count:            break;
    }
    return "Asli";
}

const char* GetAccessoryName(AccessoryType type) {
    switch (type) {
        case AccessoryType::None:         return "Tanpa Aksesoris";
        case AccessoryType::RoundGlasses: return "Kacamata Bulat";
        case AccessoryType::StarShades:   return "Kacamata Bintang";
        case AccessoryType::Scarf:        return "Syal Hangat";
        case AccessoryType::MiniBackpack: return "Tas Ransel Mini";
        case AccessoryType::Bowtie:       return "Dasi Kupu-Kupu";
        case AccessoryType::PilotGoggles: return "Goggle Petualang";
        case AccessoryType::Count:        break;
    }
    return "Tanpa Aksesoris";
}

const char* GetTrailName(PlayerId id, TrailType type) {
    bool isTupi = (id == PlayerId::Tupi);
    switch (type) {
        case TrailType::None:        return "Polos";
        case TrailType::GoldenStars: return "Bintang Emas";
        case TrailType::PinkHearts:  return "Hati Pink";
        case TrailType::Rainbow:     return "Pelangi Ceria";
        case TrailType::Elemental:   return isTupi ? "Api Tupai" : "Kilau Mint";
        case TrailType::Count:       break;
    }
    return "Polos";
}

} // namespace CustomizationStore

} // namespace trp
