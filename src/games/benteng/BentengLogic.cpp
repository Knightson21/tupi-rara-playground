#include "games/benteng/BentengLogic.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace benteng {

namespace {
    constexpr WeaponProfile WEAPON_PROFILES[WEAPON_COUNT] = {
        {
            WeaponType::Slingshot,
            "Ketapel Biji",
            "Jarak Jauh - Pantul",
            "Tembak biji cepat yang memantul ke musuh lain!",
            false, 18.0f, 0.54f, 430.0f, 560.0f,
            1, 0.0f, 0, 1, 12.0f, 0.0f, 0.0f, 14,
            3, 3, 4, {126, 218, 92, 255}
        },
        {
            WeaponType::StarSMG,
            "Pistol Bintang",
            "Jarak Jauh - Cepat",
            "Rentetan peluru bintang super cepat non-stop!",
            false, 11.0f, 0.22f, 390.0f, 640.0f,
            1, 0.12f, 0, 0, 7.0f, 0.0f, 0.0f, 15,
            2, 5, 4, {255, 206, 62, 255}
        },
        {
            WeaponType::BubbleShotgun,
            "Shotgun Gelembung",
            "Jarak Dekat - Sebar",
            "Letupan 5 gelembung menyebar sapu gerombolan!",
            false, 11.0f, 0.86f, 290.0f, 470.0f,
            5, 0.54f, 0, 0, 16.0f, 0.0f, 0.0f, 16,
            4, 2, 2, {74, 202, 252, 255}
        },
        {
            WeaponType::WoodSword,
            "Pedang Kayu",
            "Melee - Tebas Area",
            "Ayunan sabit lebar ber-damage tinggi + dorongan kuat!",
            true, 32.0f, 0.56f, 134.0f, 0.0f,
            1, 0.0f, 0, 0, 30.0f, 1.18f, 0.0f, 14,
            4, 4, 2, {252, 138, 66, 255}
        },
        {
            WeaponType::ZapWand,
            "Tongkat Petir",
            "Elemental - Tembus",
            "Baut petir yang menembus banyak musuh segaris!",
            false, 21.0f, 0.64f, 460.0f, 690.0f,
            1, 0.0f, 2, 0, 9.0f, 0.0f, 0.0f, 16,
            4, 3, 5, {182, 112, 252, 255}
        },
        {
            WeaponType::FortHammer,
            "Palu Benteng",
            "Melee - Kejut + Repair",
            "Hantaman gelombang kejut + bonus reparasi Benteng 35%!",
            true, 38.0f, 0.88f, 148.0f, 0.0f,
            1, 0.0f, 0, 0, 36.0f, 1.05f, 88.0f, 16,
            5, 2, 2, {246, 98, 126, 255}
        }
    };

    float VecDistSq(Vector2 a, Vector2 b) {
        float dx = a.x - b.x;
        float dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    float VecLen(Vector2 v) {
        return std::sqrt(v.x * v.x + v.y * v.y);
    }

    Vector2 VecNormalize(Vector2 v) {
        float l = VecLen(v);
        if (l < 0.0001f) return {0.0f, 0.0f};
        return {v.x / l, v.y / l};
    }

    float AngleDiff(float a, float b) {
        float d = std::fmod(a - b + PI, 2.0f * PI);
        if (d < 0.0f) d += 2.0f * PI;
        return d - PI;
    }

    float TierDamageMult(int tier) {
        switch (std::clamp(tier, 1, MAX_WEAPON_TIER)) {
            case 1: return 1.00f;
            case 2: return 1.38f;
            case 3: return 1.85f;
            default: return 2.50f;
        }
    }

    float TierCooldownMult(int tier) {
        switch (std::clamp(tier, 1, MAX_WEAPON_TIER)) {
            case 1: return 1.00f;
            case 2: return 0.90f;
            case 3: return 0.80f;
            default: return 0.70f;
        }
    }

    float DurationForWave(int wave) {
        static const float DURS[TARGET_WAVES] = {22.0f, 26.0f, 30.0f, 34.0f, 38.0f, 48.0f};
        if (wave >= 1 && wave <= TARGET_WAVES) return DURS[wave - 1];
        return 42.0f; // Endless Wave 7+
    }
}

const WeaponProfile& GetWeaponProfile(WeaponType type) {
    int idx = std::clamp(static_cast<int>(type), 0, WEAPON_COUNT - 1);
    return WEAPON_PROFILES[idx];
}

Color GetTierColor(int tier) {
    switch (std::clamp(tier, 1, MAX_WEAPON_TIER)) {
        case 1: return {232, 238, 246, 255}; // Tier 1 Putih
        case 2: return {76, 186, 255, 255};  // Tier 2 Biru
        case 3: return {194, 112, 255, 255}; // Tier 3 Ungu
        default: return {255, 206, 56, 255}; // Tier 4 Emas Legendaris
    }
}

const char* GetTierName(int tier) {
    switch (std::clamp(tier, 1, MAX_WEAPON_TIER)) {
        case 1: return "Tier I";
        case 2: return "Tier II";
        case 3: return "Tier III";
        default: return "Tier IV";
    }
}

BentengSimulation::BentengSimulation(uint32_t rngSeed) {
    Reset(rngSeed);
}

uint32_t BentengSimulation::NextRand() {
    if (rngState_ == 0) rngState_ = 0x9E3779B9u;
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

void BentengSimulation::Reset(uint32_t rngSeed, WeaponType p1Start, WeaponType p2Start) {
    ResetToWeaponSelect(rngSeed);
    heroes_[0].weaponSelectCursor = static_cast<int>(p1Start);
    heroes_[1].weaponSelectCursor = static_cast<int>(p2Start);
    StartWaveFromSelectedWeapons();
}

void BentengSimulation::ResetToWeaponSelect(uint32_t rngSeed) {
    if (rngSeed == 0) {
        rngState_ = static_cast<uint32_t>(std::time(nullptr)) ^ 0x5B3A91C7u;
    } else {
        rngState_ = rngSeed;
    }

    phase_ = MatchPhase::WeaponSelect;
    defeatReason_ = DefeatReason::None;
    currentWave_ = 1;
    endlessMode_ = false;
    bossSpawnedThisWave_ = false;
    waveDuration_ = DurationForWave(1);
    waveTimeRemaining_ = waveDuration_;
    totalElapsedTime_ = 0.0f;

    fortressMaxHp_ = FORTRESS_MAX_HP;
    fortressHp_ = FORTRESS_MAX_HP;
    fortressHurtFlash_ = 0.0f;
    repairEventTimer_ = 0.0f;

    buddyComboMeter_ = 0.0f;
    buddyLinkActive_ = false;
    buddyNovaFlash_ = 0.0f;
    buddyNovaPos_ = FORTRESS_POS;

    teamLevel_ = 1;
    teamExp_ = 0;
    expToNextLevel_ = 10;
    totalKills_ = 0;
    spawnTimer_ = 0.7f;
    autoSpawnEnabled_ = true;
    nextEnemyId_ = 1;

    enemies_.clear();
    projectiles_.clear();
    enemyProjectiles_.clear();
    meleeSlashes_.clear();
    materialGems_.clear();
    frameEvents_.clear();

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        heroes_[i] = HeroState{};
        heroes_[i].id = static_cast<PlayerId>(i);
        heroes_[i].weaponSelectCursor = (i == 0) ? 0 : 1;
        heroes_[i].weaponSelectReady = false;
    }
    heroes_[0].pos = {FORTRESS_POS.x - 108.0f, FORTRESS_POS.y};
    heroes_[0].facing = {-1.0f, 0.0f};
    heroes_[1].pos = {FORTRESS_POS.x + 108.0f, FORTRESS_POS.y};
    heroes_[1].facing = {1.0f, 0.0f};
}

void BentengSimulation::StartWaveFromSelectedWeapons() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[i];
        h.weapons.clear();
        WeaponType chosen = static_cast<WeaponType>(std::clamp(h.weaponSelectCursor, 0, WEAPON_COUNT - 1));
        AddOrMergeWeapon(h, chosen, 1);
        h.weaponSelectReady = true;
    }
    InitWave(1);
}

void BentengSimulation::ContinueEndlessMode() {
    endlessMode_ = true;
    EnterShopPhase();
}

void BentengSimulation::JumpToWave(int wave) {
    currentWave_ = std::max(1, wave);
    InitWave(currentWave_);
}

void BentengSimulation::InitWave(int wave) {
    currentWave_ = std::max(1, wave);
    phase_ = MatchPhase::Playing;
    bossSpawnedThisWave_ = false;
    waveDuration_ = DurationForWave(currentWave_);
    waveTimeRemaining_ = waveDuration_;
    spawnTimer_ = 0.65f;

    enemies_.clear();
    projectiles_.clear();
    enemyProjectiles_.clear();
    meleeSlashes_.clear();
    materialGems_.clear();

    // Reposition & top up both heroes cleanly at wave start
    heroes_[0].pos = {FORTRESS_POS.x - 108.0f, FORTRESS_POS.y};
    heroes_[1].pos = {FORTRESS_POS.x + 108.0f, FORTRESS_POS.y};
    for (auto& h : heroes_) {
        h.downed = false;
        h.reviveProgress = 0.0f;
        h.hp = h.maxHp;
        h.invulnTimer = 1.0f;
        h.dashCooldown = 0.0f;
        h.dashTimer = 0.0f;
        h.shopReady = false;
        for (auto& w : h.weapons) {
            w.cooldown = 0.15f;
            w.swingAnim = 0.0f;
        }
    }

    // Spawn Boss right away on Wave 6 (and every 3 waves in Endless: 9, 12, ...)
    if (autoSpawnEnabled_ && (currentWave_ == TARGET_WAVES || (currentWave_ > TARGET_WAVES && currentWave_ % 3 == 0))) {
        SpawnEnemyDirect(EnemyType::Boss, {FORTRESS_POS.x, ARENA_TOP + 42.0f});
        bossSpawnedThisWave_ = true;
        SimEvent ev;
        ev.type = SimEventType::BossSpawned;
        ev.pos = {FORTRESS_POS.x, ARENA_TOP + 42.0f};
        ev.value = currentWave_;
        frameEvents_.push_back(ev);
    }
}

void BentengSimulation::EnterShopPhase() {
    phase_ = MatchPhase::Shop;
    enemies_.clear();
    projectiles_.clear();
    enemyProjectiles_.clear();
    meleeSlashes_.clear();

    // Vacuum any uncollected material gems cleanly into both players' wallets!
    for (const auto& g : materialGems_) {
        for (auto& h : heroes_) {
            h.materials += std::max(1, static_cast<int>(std::round(g.value * h.materialBonusMult)));
        }
    }
    materialGems_.clear();

    // Gentle inter-wave fortress recovery
    fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + 25.0f);

    for (auto& h : heroes_) {
        h.downed = false;
        h.hp = h.maxHp;
        h.shopCursor = 0;
        h.shopReady = false;
        h.rerollCost = 5 + currentWave_;
        GenerateShopOffersFor(h);
    }
}

void BentengSimulation::GenerateShopOffersFor(HeroState& hero) {
    // 2 Weapon offers + 2 Brotato Passive Item offers!
    for (int i = 0; i < SHOP_OFFER_COUNT; ++i) {
        ShopOffer offer{};
        if (i < 2) {
            offer.kind = ShopOfferKind::Weapon;
            // Bias slightly toward hero's owned weapons so Tier-Merging feels fun & frequent!
            WeaponType wt = static_cast<WeaponType>(NextRand() % WEAPON_COUNT);
            if (!hero.weapons.empty() && (NextRand() % 100) < 42) {
                wt = hero.weapons[NextRand() % hero.weapons.size()].type;
            }
            int tier = 1;
            uint32_t tr = NextRand() % 100;
            if (currentWave_ >= 5 && tr < 24) tier = 3;
            else if (currentWave_ >= 3 && tr < 55) tier = 2;

            const auto& prof = GetWeaponProfile(wt);
            offer.weaponType = wt;
            offer.weaponTier = tier;
            offer.title = prof.name;
            offer.desc = prof.desc;
            offer.cost = prof.baseCost + (tier - 1) * 14 + currentWave_ * 2;
            offer.accentColor = GetTierColor(tier);
        } else {
            // Pick distinct passive item
            int passiveIdx = 1 + static_cast<int>(NextRand() % 7);
            if (i == 3 && static_cast<int>(hero.shopOffers[2].kind) == passiveIdx) {
                passiveIdx = 1 + (passiveIdx % 7);
            }
            offer.kind = static_cast<ShopOfferKind>(passiveIdx);
            switch (offer.kind) {
                case ShopOfferKind::TurboBoots:
                    offer.title = "Sepatu Turbo";
                    offer.desc = "+12% Kecepatan Gerak & Dash -12% CD";
                    offer.cost = 12 + currentWave_ * 2;
                    offer.accentColor = {78, 214, 126, 255};
                    break;
                case ShopOfferKind::PowerGlove:
                    offer.title = "Sarung Tinju";
                    offer.desc = "+22% Damage semua senjata!";
                    offer.cost = 14 + currentWave_ * 2;
                    offer.accentColor = {246, 102, 84, 255};
                    break;
                case ShopOfferKind::RapidCog:
                    offer.title = "Gir Cepat";
                    offer.desc = "+18% Attack Speed semua senjata!";
                    offer.cost = 14 + currentWave_ * 2;
                    offer.accentColor = {255, 206, 56, 255};
                    break;
                case ShopOfferKind::CritGlasses:
                    offer.title = "Kacamata Kritis";
                    offer.desc = "+14% Peluang Kritis (1.75x Damage!)";
                    offer.cost = 13 + currentWave_ * 2;
                    offer.accentColor = {196, 114, 252, 255};
                    break;
                case ShopOfferKind::MagnetCharm:
                    offer.title = "Magnet Koin";
                    offer.desc = "+65px Tarik Koin & +25% Bonus Material";
                    offer.cost = 11 + currentWave_ * 2;
                    offer.accentColor = {72, 218, 252, 255};
                    break;
                case ShopOfferKind::FortressPlate:
                    offer.title = "Baja Benteng";
                    offer.desc = "+40 Max HP Benteng & Pulih +55 HP";
                    offer.cost = 12 + currentWave_ * 2;
                    offer.accentColor = {88, 174, 246, 255};
                    break;
                case ShopOfferKind::BerryHeart:
                default:
                    offer.title = "Buah Pemulih";
                    offer.desc = "+25 Max HP Pemain & Repair +20%";
                    offer.cost = 11 + currentWave_ * 2;
                    offer.accentColor = {248, 118, 178, 255};
                    break;
            }
        }
        hero.shopOffers[i] = offer;
    }
}

bool BentengSimulation::CanAcquireWeapon(const HeroState& hero, WeaponType type, int tier) const {
    if (static_cast<int>(hero.weapons.size()) < MAX_WEAPON_SLOTS) {
        return true;
    }
    if (tier < MAX_WEAPON_TIER) {
        for (const auto& w : hero.weapons) {
            if (w.type == type && w.tier == tier) return true;
        }
    }
    return false;
}

bool BentengSimulation::AddOrMergeWeapon(HeroState& hero, WeaponType type, int tier) {
    tier = std::clamp(tier, 1, MAX_WEAPON_TIER);

    // 1. Check auto-merge with identical (type, tier) first (Brotato signature!)
    if (tier < MAX_WEAPON_TIER) {
        for (size_t i = 0; i < hero.weapons.size(); ++i) {
            if (hero.weapons[i].type == type && hero.weapons[i].tier == tier) {
                hero.weapons[i].tier++;
                SimEvent ev;
                ev.type = SimEventType::WeaponMerged;
                ev.pos = hero.pos;
                ev.actor = hero.id;
                ev.value = hero.weapons[i].tier;
                frameEvents_.push_back(ev);

                // Chain-merge if another slot now matches the newly upgraded tier!
                int upgradedTier = hero.weapons[i].tier;
                while (upgradedTier < MAX_WEAPON_TIER) {
                    int matchA = -1, matchB = -1;
                    for (size_t k = 0; k < hero.weapons.size(); ++k) {
                        if (hero.weapons[k].type == type && hero.weapons[k].tier == upgradedTier) {
                            if (matchA < 0) matchA = static_cast<int>(k);
                            else { matchB = static_cast<int>(k); break; }
                        }
                    }
                    if (matchA >= 0 && matchB >= 0) {
                        hero.weapons[static_cast<size_t>(matchA)].tier++;
                        hero.weapons.erase(hero.weapons.begin() + matchB);
                        upgradedTier = hero.weapons[static_cast<size_t>(matchA)].tier;
                    } else {
                        break;
                    }
                }
                return true;
            }
        }
    }

    // 2. Otherwise add into a free orbiting slot
    if (static_cast<int>(hero.weapons.size()) < MAX_WEAPON_SLOTS) {
        WeaponSlot slot;
        slot.type = type;
        slot.tier = tier;
        slot.cooldown = 0.1f;
        hero.weapons.push_back(slot);
        return true;
    }

    return false;
}

bool BentengSimulation::BuyShopOffer(PlayerId id, int offerIndex) {
    if (phase_ != MatchPhase::Shop || offerIndex < 0 || offerIndex >= SHOP_OFFER_COUNT) {
        return false;
    }
    auto& hero = GetHeroMutable(id);
    auto& offer = hero.shopOffers[static_cast<size_t>(offerIndex)];
    if (offer.purchased || hero.materials < offer.cost) {
        return false;
    }

    if (offer.kind == ShopOfferKind::Weapon) {
        if (!CanAcquireWeapon(hero, offer.weaponType, offer.weaponTier)) {
            return false;
        }
        hero.materials -= offer.cost;
        AddOrMergeWeapon(hero, offer.weaponType, offer.weaponTier);
        offer.purchased = true;
    } else {
        hero.materials -= offer.cost;
        offer.purchased = true;
        switch (offer.kind) {
            case ShopOfferKind::TurboBoots:
                hero.moveSpeed = std::min(420.0f, hero.moveSpeed * 1.12f);
                hero.dashCooldownMax = std::max(0.80f, hero.dashCooldownMax * 0.88f);
                break;
            case ShopOfferKind::PowerGlove:
                hero.damageMult += 0.22f;
                break;
            case ShopOfferKind::RapidCog:
                hero.attackSpeedMult += 0.18f;
                break;
            case ShopOfferKind::CritGlasses:
                hero.critChance = std::min(0.75f, hero.critChance + 0.14f);
                break;
            case ShopOfferKind::MagnetCharm:
                hero.magnetRadius = std::min(360.0f, hero.magnetRadius + 65.0f);
                hero.materialBonusMult += 0.25f;
                break;
            case ShopOfferKind::FortressPlate:
                fortressMaxHp_ += 40.0f;
                fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + 55.0f);
                break;
            case ShopOfferKind::BerryHeart:
                hero.maxHp += 25.0f;
                hero.hp = hero.maxHp;
                hero.repairRate *= 1.20f;
                break;
            default:
                break;
        }
    }

    SimEvent ev;
    ev.type = SimEventType::ItemPurchased;
    ev.pos = hero.pos;
    ev.actor = id;
    ev.value = offer.cost;
    frameEvents_.push_back(ev);
    return true;
}

bool BentengSimulation::RerollShop(PlayerId id) {
    if (phase_ != MatchPhase::Shop) return false;
    auto& hero = GetHeroMutable(id);
    if (hero.materials < hero.rerollCost) return false;
    hero.materials -= hero.rerollCost;
    hero.rerollCost += 3;
    GenerateShopOffersFor(hero);
    SimEvent ev;
    ev.type = SimEventType::ItemPurchased;
    ev.pos = hero.pos;
    ev.actor = id;
    frameEvents_.push_back(ev);
    return true;
}

void BentengSimulation::SetShopReady(PlayerId id, bool ready) {
    if (phase_ != MatchPhase::Shop) return;
    GetHeroMutable(id).shopReady = ready;
    if (heroes_[0].shopReady && heroes_[1].shopReady) {
        InitWave(currentWave_ + 1);
    }
}

void BentengSimulation::SetFortressHp(float hp) {
    fortressHp_ = std::clamp(hp, 0.0f, fortressMaxHp_);
}

void BentengSimulation::SetBuddyComboMeter(float value) {
    buddyComboMeter_ = std::clamp(value, 0.0f, BUDDY_COMBO_MAX);
}

const EnemyEntity* BentengSimulation::GetActiveBoss() const {
    for (const auto& e : enemies_) {
        if (e.type == EnemyType::Boss) return &e;
    }
    return nullptr;
}

void BentengSimulation::Update(float dt, const HeroCommand& p1Cmd, const HeroCommand& p2Cmd) {
    frameEvents_.clear();
    std::array<HeroCommand, PLAYER_COUNT> cmds = {p1Cmd, p2Cmd};
    fortressHurtFlash_ = std::max(0.0f, fortressHurtFlash_ - dt * 3.0f);
    buddyNovaFlash_ = std::max(0.0f, buddyNovaFlash_ - dt * 1.65f);

    if (phase_ == MatchPhase::WeaponSelect) {
        UpdateWeaponSelect(cmds);
    } else if (phase_ == MatchPhase::Playing) {
        UpdatePlaying(dt, cmds);
    } else if (phase_ == MatchPhase::Shop) {
        UpdateShop(cmds);
    }
}

void BentengSimulation::UpdateWeaponSelect(const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[i];
        const auto& c = cmds[i];
        if (!h.weaponSelectReady) {
            if (c.leftPressed)  h.weaponSelectCursor = (h.weaponSelectCursor + WEAPON_COUNT - 1) % WEAPON_COUNT;
            if (c.rightPressed) h.weaponSelectCursor = (h.weaponSelectCursor + 1) % WEAPON_COUNT;
            if (c.upPressed)    h.weaponSelectCursor = (h.weaponSelectCursor + 3) % WEAPON_COUNT;
            if (c.downPressed)  h.weaponSelectCursor = (h.weaponSelectCursor + 3) % WEAPON_COUNT;
            if (c.confirmPressed) {
                h.weaponSelectReady = true;
            }
        } else if (c.cancelPressed) {
            h.weaponSelectReady = false;
        }
    }

    if (heroes_[0].weaponSelectReady && heroes_[1].weaponSelectReady) {
        StartWaveFromSelectedWeapons();
    }
}

void BentengSimulation::UpdateShop(const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    // Cursor indices: 0,1 = top row offers; 2,3 = bottom row offers; 4 = Reroll; 5 = Ready Next Wave
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& h = heroes_[i];
        const auto& c = cmds[i];
        PlayerId pid = static_cast<PlayerId>(i);

        if (h.shopReady) {
            if (c.cancelPressed || c.confirmPressed) {
                h.shopReady = false;
            }
            continue;
        }

        if (c.leftPressed) {
            if (h.shopCursor == 1) h.shopCursor = 0;
            else if (h.shopCursor == 3) h.shopCursor = 2;
            else if (h.shopCursor == 5) h.shopCursor = 4;
            else if (h.shopCursor == 0) h.shopCursor = 1;
            else if (h.shopCursor == 2) h.shopCursor = 3;
            else if (h.shopCursor == 4) h.shopCursor = 5;
        }
        if (c.rightPressed) {
            if (h.shopCursor == 0) h.shopCursor = 1;
            else if (h.shopCursor == 2) h.shopCursor = 3;
            else if (h.shopCursor == 4) h.shopCursor = 5;
            else if (h.shopCursor == 1) h.shopCursor = 0;
            else if (h.shopCursor == 3) h.shopCursor = 2;
            else if (h.shopCursor == 5) h.shopCursor = 4;
        }
        if (c.upPressed) {
            h.shopCursor = (h.shopCursor + 4) % 6;
        }
        if (c.downPressed) {
            h.shopCursor = (h.shopCursor + 2) % 6;
        }

        if (c.cancelPressed) {
            RerollShop(pid);
        }

        if (c.confirmPressed) {
            if (h.shopCursor < SHOP_OFFER_COUNT) {
                BuyShopOffer(pid, h.shopCursor);
            } else if (h.shopCursor == 4) {
                RerollShop(pid);
            } else if (h.shopCursor == 5) {
                h.shopReady = true;
            }
        }
    }

    if (heroes_[0].shopReady && heroes_[1].shopReady) {
        InitWave(currentWave_ + 1);
    }
}

void BentengSimulation::UpdatePlaying(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    totalElapsedTime_ += dt;
    waveTimeRemaining_ = std::max(0.0f, waveTimeRemaining_ - dt);

    // Decay melee slash visual arcs
    for (auto& sl : meleeSlashes_) {
        sl.life -= dt;
    }
    meleeSlashes_.erase(
        std::remove_if(meleeSlashes_.begin(), meleeSlashes_.end(),
                       [](const MeleeSlashEffect& s) { return s.life <= 0.0f; }),
        meleeSlashes_.end());

    // 2P Buddy Link synergy: fighting together within 240px boosts fire rate + charges Kombo Berdua!
    buddyLinkActive_ = (!heroes_[0].downed && !heroes_[1].downed &&
                        VecDistSq(heroes_[0].pos, heroes_[1].pos) <= BUDDY_LINK_RADIUS * BUDDY_LINK_RADIUS);
    if (buddyLinkActive_) {
        buddyComboMeter_ = std::min(BUDDY_COMBO_MAX, buddyComboMeter_ + dt * 3.5f);
    }

    // Trigger 2P Kombo Berdua ("Nova Sahabat") when meter is 100% and either alive hero presses Action 2!
    if (IsBuddyComboReady()) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            bool repairingDamagedFort = heroes_[i].nearFortress && fortressHp_ < fortressMaxHp_;
            if (cmds[i].comboPressed && !repairingDamagedFort) {
                TriggerBuddyCombo(static_cast<PlayerId>(i));
                break;
            }
        }
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        UpdateHero(heroes_[i], cmds[i], dt);
    }

    UpdateRevives(dt, cmds);

    if (autoSpawnEnabled_) {
        UpdateWaveSpawner(dt);
    }

    UpdateEnemies(dt);
    UpdateProjectiles(dt);
    UpdateEnemyProjectiles(dt);
    UpdateMaterialGems(dt);

    // Check defeat conditions
    if (fortressHp_ <= 0.0f) {
        fortressHp_ = 0.0f;
        phase_ = MatchPhase::Defeat;
        defeatReason_ = DefeatReason::FortressDestroyed;
        return;
    }
    if (heroes_[0].downed && heroes_[1].downed) {
        phase_ = MatchPhase::Defeat;
        defeatReason_ = DefeatReason::BothPlayersDowned;
        return;
    }

    // Check Wave Completion (Timer expires OR Boss defeated on Wave 6!)
    bool bossDefeatedNow = bossSpawnedThisWave_ && (GetActiveBoss() == nullptr);
    bool waveFinished = (waveTimeRemaining_ <= 0.0f) || (currentWave_ == TARGET_WAVES && !endlessMode_ && bossDefeatedNow);
    if (waveFinished) {
        SimEvent ev;
        ev.type = SimEventType::WaveCleared;
        ev.pos = FORTRESS_POS;
        ev.value = currentWave_;
        frameEvents_.push_back(ev);

        if (currentWave_ == TARGET_WAVES && !endlessMode_) {
            phase_ = MatchPhase::Victory;
        } else {
            EnterShopPhase();
        }
    }
}

void BentengSimulation::UpdateHero(HeroState& hero, const HeroCommand& cmd, float dt) {
    hero.hurtFlash = std::max(0.0f, hero.hurtFlash - dt * 3.2f);
    hero.invulnTimer = std::max(0.0f, hero.invulnTimer - dt);
    hero.dashCooldown = std::max(0.0f, hero.dashCooldown - dt);
    hero.isRepairing = false;
    hero.weaponOrbitAngle += dt * 1.35f;

    if (hero.downed) {
        hero.isMoving = false;
        hero.dashTimer = 0.0f;
        return;
    }

    float distFort = std::sqrt(VecDistSq(hero.pos, FORTRESS_POS));
    hero.nearFortress = (distFort <= REPAIR_RADIUS);

    if (cmd.dashPressed && hero.dashCooldown <= 0.0f && hero.dashTimer <= 0.0f) {
        Vector2 dir = VecNormalize(cmd.move);
        if (VecLen(dir) < 0.1f) {
            dir = VecNormalize(hero.facing);
            if (VecLen(dir) < 0.1f) dir = {1.0f, 0.0f};
        }
        hero.dashDir = dir;
        hero.dashTimer = DASH_DURATION;
        hero.dashCooldown = hero.dashCooldownMax;
        hero.invulnTimer = std::max(hero.invulnTimer, DASH_DURATION + 0.08f);

        SimEvent ev;
        ev.type = SimEventType::PlayerDashed;
        ev.pos = hero.pos;
        ev.actor = hero.id;
        frameEvents_.push_back(ev);
    }

    // Bonus repair speed from equipped FortHammer(s)!
    float hammerMult = 1.0f;
    for (const auto& w : hero.weapons) {
        if (w.type == WeaponType::FortHammer) hammerMult += 0.35f;
    }

    if (cmd.repairHeld && hero.nearFortress && fortressHp_ < fortressMaxHp_ && hero.dashTimer <= 0.0f) {
        hero.isRepairing = true;
        float heal = hero.repairRate * hammerMult * dt;
        fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + heal);
        repairEventTimer_ -= dt;
        if (repairEventTimer_ <= 0.0f) {
            SimEvent ev;
            ev.type = SimEventType::FortressRepaired;
            ev.pos = FORTRESS_POS;
            ev.actor = hero.id;
            ev.value = static_cast<int>(std::round(hero.repairRate * hammerMult * 0.25f));
            frameEvents_.push_back(ev);
            repairEventTimer_ = 0.22f;
        }
    }

    if (hero.dashTimer > 0.0f) {
        hero.dashTimer = std::max(0.0f, hero.dashTimer - dt);
        hero.pos.x += hero.dashDir.x * DASH_SPEED * dt;
        hero.pos.y += hero.dashDir.y * DASH_SPEED * dt;
        hero.isMoving = true;
        hero.walkPhase += dt * 2.5f;
    } else {
        float mag = VecLen(cmd.move);
        hero.isMoving = (mag > 0.08f);
        if (hero.isMoving) {
            float speedFactor = hero.isRepairing ? 0.55f : 1.0f;
            hero.pos.x += cmd.move.x * hero.moveSpeed * speedFactor * dt;
            hero.pos.y += cmd.move.y * hero.moveSpeed * speedFactor * dt;
            hero.facing = {cmd.move.x / mag, cmd.move.y / mag};
            hero.walkPhase += dt * (0.8f + 0.5f * mag);
        } else {
            hero.walkPhase += dt;
        }
    }

    // Keep hero outside solid Fortress wall
    Vector2 fromFort{hero.pos.x - FORTRESS_POS.x, hero.pos.y - FORTRESS_POS.y};
    float minDist = FORTRESS_RADIUS + PLAYER_RADIUS;
    float d = VecLen(fromFort);
    if (d < minDist) {
        Vector2 n = (d > 0.001f) ? Vector2{fromFort.x / d, fromFort.y / d} : Vector2{1.0f, 0.0f};
        hero.pos.x = FORTRESS_POS.x + n.x * minDist;
        hero.pos.y = FORTRESS_POS.y + n.y * minDist;
    }

    hero.pos.x = std::clamp(hero.pos.x, ARENA_LEFT + PLAYER_RADIUS, ARENA_RIGHT - PLAYER_RADIUS);
    hero.pos.y = std::clamp(hero.pos.y, ARENA_TOP + PLAYER_RADIUS, ARENA_BOTTOM - PLAYER_RADIUS);

    UpdateHeroWeapons(hero, dt);
}

void BentengSimulation::UpdateHeroWeapons(HeroState& hero, float dt) {
    int count = static_cast<int>(hero.weapons.size());
    if (count == 0) return;

    const float orbitR = 30.0f;
    for (int i = 0; i < count; ++i) {
        auto& slot = hero.weapons[static_cast<size_t>(i)];
        const auto& prof = GetWeaponProfile(slot.type);

        float ang = hero.weaponOrbitAngle + (2.0f * PI * static_cast<float>(i)) / static_cast<float>(count);
        slot.worldPos = {
            hero.pos.x + std::cos(ang) * orbitR,
            hero.pos.y - 14.0f + std::sin(ang) * orbitR * 0.72f
        };

        slot.cooldown = std::max(0.0f, slot.cooldown - dt);
        slot.swingAnim = std::max(0.0f, slot.swingAnim - dt * 5.2f);

        // Find nearest enemy within this weapon's range
        const EnemyEntity* nearest = nullptr;
        float range = prof.range + (slot.tier - 1) * 14.0f;
        float bestDistSq = range * range;
        for (const auto& e : enemies_) {
            float dSq = VecDistSq(slot.worldPos, e.pos);
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                nearest = &e;
            }
        }

        if (nearest) {
            slot.aimAngle = std::atan2(nearest->pos.y - slot.worldPos.y, nearest->pos.x - slot.worldPos.x);
            if (slot.cooldown <= 0.0f) {
                FireWeaponSlot(hero, slot, *nearest);
            }
        } else {
            slot.aimAngle = std::atan2(hero.facing.y, hero.facing.x);
        }
    }
}

void BentengSimulation::FireWeaponSlot(HeroState& hero, WeaponSlot& slot, const EnemyEntity& target) {
    const auto& prof = GetWeaponProfile(slot.type);
    float teamLvlMult = 1.0f + 0.08f * static_cast<float>(teamLevel_ - 1);
    float baseDmg = prof.baseDamage * TierDamageMult(slot.tier) * hero.damageMult * teamLvlMult;
    bool isCrit = (static_cast<float>(NextRand() % 1000) / 1000.0f) < hero.critChance;
    float finalDmg = isCrit ? (baseDmg * 1.75f) : baseDmg;

    float aimAngle = std::atan2(target.pos.y - slot.worldPos.y, target.pos.x - slot.worldPos.x);
    slot.aimAngle = aimAngle;
    slot.swingAnim = 1.0f;
    float linkBonus = buddyLinkActive_ ? 1.15f : 1.0f;
    slot.cooldown = std::max(0.10f, (prof.baseCooldown * TierCooldownMult(slot.tier)) / (hero.attackSpeedMult * linkBonus));

    if (prof.isMelee) {
        // Brotato Melee Crescent Slash + optional FortHammer Shockwave!
        float range = prof.range + (slot.tier - 1) * 12.0f;
        float shockR = (prof.shockwaveRadius > 0.0f) ? (prof.shockwaveRadius + (slot.tier - 1) * 12.0f) : 0.0f;

        MeleeSlashEffect slash;
        slash.pos = hero.pos;
        slash.angle = aimAngle;
        slash.range = range;
        slash.arcHalfAngle = prof.meleeArcHalf;
        slash.shockwaveRadius = shockR;
        slash.color = (slot.tier >= 3) ? GetTierColor(slot.tier) : prof.accentColor;
        slash.maxLife = 0.20f;
        slash.life = slash.maxLife;
        meleeSlashes_.push_back(slash);

        std::vector<int> killedIds;
        for (auto& e : enemies_) {
            Vector2 toE{e.pos.x - hero.pos.x, e.pos.y - hero.pos.y};
            float dist = VecLen(toE);
            bool inArc = (dist <= range + e.radius) &&
                         (std::fabs(AngleDiff(std::atan2(toE.y, toE.x), aimAngle)) <= prof.meleeArcHalf);
            bool inShock = (shockR > 0.0f && dist <= shockR + e.radius);
            if (!inArc && !inShock) continue;

            e.hp -= finalDmg;
            e.hitFlash = 1.0f;
            Vector2 kbDir = VecNormalize(toE);
            float kbScale = (e.type == EnemyType::Boss) ? 0.18f : (e.type == EnemyType::Brute ? 0.45f : 1.0f);
            e.pos.x += kbDir.x * prof.knockback * kbScale;
            e.pos.y += kbDir.y * prof.knockback * kbScale;

            SimEvent hitEv;
            hitEv.type = isCrit ? SimEventType::EnemyCrit : SimEventType::EnemyHit;
            hitEv.pos = e.pos;
            hitEv.actor = hero.id;
            hitEv.value = static_cast<int>(std::round(finalDmg));
            frameEvents_.push_back(hitEv);

            if (e.hp <= 0.0f) {
                killedIds.push_back(e.id);
            }
        }

        if (!killedIds.empty()) {
            for (int kid : killedIds) {
                auto it = std::find_if(enemies_.begin(), enemies_.end(), [kid](const EnemyEntity& e) { return e.id == kid; });
                if (it != enemies_.end()) {
                    HandleEnemyKilled(*it, hero.id);
                    enemies_.erase(it);
                }
            }
        }

        SimEvent swEv;
        swEv.type = SimEventType::MeleeSwung;
        swEv.pos = slot.worldPos;
        swEv.actor = hero.id;
        frameEvents_.push_back(swEv);
    } else {
        // Ranged weapon (Slingshot bounce, StarSMG rapid, BubbleShotgun spread, ZapWand pierce)
        int pellets = prof.pellets + ((slot.type == WeaponType::BubbleShotgun && slot.tier >= 3) ? 1 : 0);
        int pierce = prof.basePierce + ((prof.basePierce > 0) ? (slot.tier - 1) : 0);
        int bounce = prof.baseBounce + ((prof.baseBounce > 0) ? (slot.tier / 2) : 0);

        for (int p = 0; p < pellets; ++p) {
            float offset = 0.0f;
            if (pellets > 1) {
                float frac = static_cast<float>(p) / static_cast<float>(pellets - 1) - 0.5f;
                offset = frac * prof.spreadAngle;
            } else if (prof.spreadAngle > 0.0f) {
                float jitter = (static_cast<float>(NextRand() % 200) / 100.0f) - 1.0f;
                offset = jitter * prof.spreadAngle * 0.5f;
            }
            float ang = aimAngle + offset;

            ProjectileEntity proj;
            proj.owner = hero.id;
            proj.weaponType = slot.type;
            proj.pos = {slot.worldPos.x + std::cos(ang) * 12.0f, slot.worldPos.y + std::sin(ang) * 12.0f};
            proj.vel = {std::cos(ang) * prof.projSpeed, std::sin(ang) * prof.projSpeed};
            proj.damage = finalDmg;
            proj.knockback = prof.knockback;
            proj.pierceLeft = pierce;
            proj.bounceLeft = bounce;
            proj.isCrit = isCrit;
            proj.radius = (slot.type == WeaponType::BubbleShotgun) ? 7.5f : (isCrit ? 7.5f : 5.8f);
            proj.life = (prof.range + 80.0f) / std::max(120.0f, prof.projSpeed);
            proj.color = (slot.tier >= 4) ? Palette::UI_GOLD : prof.accentColor;
            projectiles_.push_back(proj);
        }

        SimEvent ev;
        ev.type = SimEventType::ShotFired;
        ev.pos = slot.worldPos;
        ev.actor = hero.id;
        frameEvents_.push_back(ev);
    }
}

void BentengSimulation::HandleEnemyKilled(const EnemyEntity& e, PlayerId killer) {
    totalKills_++;
    heroes_[static_cast<int>(killer)].kills++;

    float comboGain = (e.type == EnemyType::Boss) ? 25.0f : (e.type == EnemyType::Brute ? 14.0f : 6.0f);
    buddyComboMeter_ = std::min(BUDDY_COMBO_MAX, buddyComboMeter_ + comboGain);

    if (e.type == EnemyType::Boss) {
        // Boss explodes into a shower of 8 juicy material gems!
        for (int k = 0; k < 8; ++k) {
            float a = static_cast<float>(k) * (2.0f * PI / 8.0f);
            SpawnMaterialGemDirect({e.pos.x + std::cos(a) * 28.0f, e.pos.y + std::sin(a) * 28.0f}, 5);
        }
    } else {
        SpawnMaterialGemDirect(e.pos, e.materialValue);
    }

    SimEvent killEv;
    killEv.type = SimEventType::EnemyKilled;
    killEv.pos = e.pos;
    killEv.actor = killer;
    killEv.enemyType = e.type;
    frameEvents_.push_back(killEv);
}

void BentengSimulation::UpdateRevives(float dt, const std::array<HeroCommand, PLAYER_COUNT>& cmds) {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        HeroState& target = heroes_[i];
        HeroState& helper = heroes_[1 - i];
        const HeroCommand& helperCmd = cmds[1 - i];
        target.beingRevived = false;

        if (!target.downed) {
            target.reviveProgress = 0.0f;
            continue;
        }

        if (!helper.downed && VecDistSq(target.pos, helper.pos) <= REVIVE_RADIUS * REVIVE_RADIUS) {
            target.beingRevived = true;
            // Holding Action 2 boosts rescue speed by +55% for clutch couch co-op saves!
            float rescueMult = helperCmd.repairHeld ? 1.55f : 1.0f;
            target.reviveProgress += dt * rescueMult;
            if (target.reviveProgress >= REVIVE_DURATION) {
                target.downed = false;
                target.reviveProgress = 0.0f;
                target.beingRevived = false;
                target.hp = target.maxHp * 0.72f;
                target.invulnTimer = 2.0f;
                buddyComboMeter_ = std::min(BUDDY_COMBO_MAX, buddyComboMeter_ + 35.0f);

                // Protective rescue shockwave pushes nearby enemies away so partner rises safely!
                for (auto& e : enemies_) {
                    Vector2 away{e.pos.x - target.pos.x, e.pos.y - target.pos.y};
                    float dist = VecLen(away);
                    if (dist < 135.0f) {
                        Vector2 dir = (dist > 0.01f) ? Vector2{away.x / dist, away.y / dist} : Vector2{1.0f, 0.0f};
                        float push = (e.type == EnemyType::Boss) ? 28.0f : 92.0f;
                        e.pos.x = std::clamp(e.pos.x + dir.x * push, ARENA_LEFT + e.radius, ARENA_RIGHT - e.radius);
                        e.pos.y = std::clamp(e.pos.y + dir.y * push, ARENA_TOP + e.radius, ARENA_BOTTOM - e.radius);
                        e.hitFlash = 0.7f;
                    }
                }

                SimEvent ev;
                ev.type = SimEventType::PlayerRevived;
                ev.pos = target.pos;
                ev.actor = target.id;
                frameEvents_.push_back(ev);
            }
        } else {
            target.reviveProgress = std::max(0.0f, target.reviveProgress - dt * 0.65f);
        }
    }
}

void BentengSimulation::TriggerBuddyCombo(PlayerId actor) {
    if (!IsBuddyComboReady()) return;

    buddyComboMeter_ = 0.0f;
    buddyNovaFlash_ = 1.0f;
    buddyNovaPos_ = {
        (heroes_[0].pos.x + heroes_[1].pos.x) * 0.5f,
        (heroes_[0].pos.y + heroes_[1].pos.y) * 0.5f
    };

    // Heal both heroes & restore Fortress HP!
    for (auto& h : heroes_) {
        if (!h.downed) {
            h.hp = std::min(h.maxHp, h.hp + 25.0f);
            h.invulnTimer = std::max(h.invulnTimer, 0.75f);
        }
    }
    fortressHp_ = std::min(fortressMaxHp_, fortressHp_ + 30.0f);

    // Massive golden-pink Nova Sahabat shockwave damages & knocks back all enemies in range!
    float teamLvlMult = 1.0f + 0.12f * static_cast<float>(teamLevel_ - 1);
    float dmg = BUDDY_NOVA_DAMAGE * teamLvlMult;
    std::vector<int> killedIds;
    for (auto& e : enemies_) {
        Vector2 away{e.pos.x - buddyNovaPos_.x, e.pos.y - buddyNovaPos_.y};
        float dist = VecLen(away);
        if (dist <= BUDDY_NOVA_RADIUS + e.radius) {
            e.hp -= dmg;
            e.hitFlash = 1.0f;
            Vector2 dir = (dist > 0.01f) ? Vector2{away.x / dist, away.y / dist} : Vector2{1.0f, 0.0f};
            float push = (e.type == EnemyType::Boss) ? 38.0f : 115.0f;
            e.pos.x = std::clamp(e.pos.x + dir.x * push, ARENA_LEFT + e.radius, ARENA_RIGHT - e.radius);
            e.pos.y = std::clamp(e.pos.y + dir.y * push, ARENA_TOP + e.radius, ARENA_BOTTOM - e.radius);
            if (e.hp <= 0.0f) {
                killedIds.push_back(e.id);
            }
        }
    }

    // Clear enemy projectiles inside Nova radius!
    enemyProjectiles_.erase(
        std::remove_if(enemyProjectiles_.begin(), enemyProjectiles_.end(),
                       [&](const EnemyProjectile& ep) {
                           return VecDistSq(ep.pos, buddyNovaPos_) <= BUDDY_NOVA_RADIUS * BUDDY_NOVA_RADIUS;
                       }),
        enemyProjectiles_.end());

    for (int kid : killedIds) {
        auto it = std::find_if(enemies_.begin(), enemies_.end(),
                               [kid](const EnemyEntity& e) { return e.id == kid; });
        if (it != enemies_.end()) {
            EnemyEntity copy = *it;
            enemies_.erase(it);
            HandleEnemyKilled(copy, actor);
        }
    }
    // Keep Nova kills from immediately self-refilling the just-spent combo meter
    buddyComboMeter_ = 0.0f;

    SimEvent ev;
    ev.type = SimEventType::BuddyComboTriggered;
    ev.pos = buddyNovaPos_;
    ev.actor = actor;
    ev.value = static_cast<int>(std::round(dmg));
    frameEvents_.push_back(ev);
}

void BentengSimulation::UpdateWaveSpawner(float dt) {
    spawnTimer_ -= dt;
    if (spawnTimer_ > 0.0f) return;

    int w = currentWave_;
    float interval = std::max(0.45f, 1.38f - static_cast<float>(w - 1) * 0.14f);
    int batchSize = (w <= 1) ? 2 : (w <= 3 ? 2 : (w <= 5 ? 3 : 4));

    if (enemies_.size() < 46) {
        for (int b = 0; b < batchSize; ++b) {
            uint32_t roll = NextRand() % 100;
            EnemyType type = EnemyType::Swarm;
            if (w == 1) {
                type = (roll < 82) ? EnemyType::Swarm : EnemyType::Raider;
            } else if (w == 2) {
                type = (roll < 55) ? EnemyType::Swarm : (roll < 85 ? EnemyType::Raider : EnemyType::Brute);
            } else if (w == 3) {
                type = (roll < 38) ? EnemyType::Swarm : (roll < 64 ? EnemyType::Raider : (roll < 84 ? EnemyType::Spitter : EnemyType::Brute));
            } else {
                type = (roll < 30) ? EnemyType::Swarm : (roll < 54 ? EnemyType::Raider : (roll < 78 ? EnemyType::Spitter : EnemyType::Brute));
            }
            SpawnEnemyAtEdge(type);
        }
    }

    spawnTimer_ = interval;
}

void BentengSimulation::SpawnEnemyAtEdge(EnemyType type) {
    uint32_t side = NextRand() % 4;
    Vector2 pos{0.0f, 0.0f};
    float pad = 26.0f;

    auto randRange = [&](float lo, float hi) {
        return lo + (static_cast<float>(NextRand() % 10000) / 10000.0f) * (hi - lo);
    };

    switch (side) {
        case 0: pos = {randRange(ARENA_LEFT, ARENA_RIGHT), ARENA_TOP - pad}; break;
        case 1: pos = {randRange(ARENA_LEFT, ARENA_RIGHT), ARENA_BOTTOM + pad}; break;
        case 2: pos = {ARENA_LEFT - pad, randRange(ARENA_TOP, ARENA_BOTTOM)}; break;
        default: pos = {ARENA_RIGHT + pad, randRange(ARENA_TOP, ARENA_BOTTOM)}; break;
    }

    SpawnEnemyDirect(type, pos);
}

int BentengSimulation::SpawnEnemyDirect(EnemyType type, Vector2 pos) {
    EnemyEntity e;
    e.id = nextEnemyId_++;
    e.type = type;
    e.pos = pos;
    e.animPhase = static_cast<float>(e.id) * 0.65f;

    float waveMult = 1.0f + 0.16f * static_cast<float>(std::max(0, currentWave_ - 1));

    switch (type) {
        case EnemyType::Swarm:
            e.radius = 15.0f;
            e.maxHp = std::round(28.0f * waveMult);
            e.speed = 94.0f;
            e.contactDamage = 10.0f;
            e.fortressDamage = 8.0f;
            e.materialValue = 2;
            break;
        case EnemyType::Raider:
            e.radius = 16.0f;
            e.maxHp = std::round(42.0f * waveMult);
            e.speed = 128.0f;
            e.contactDamage = 14.0f;
            e.fortressDamage = 10.0f;
            e.materialValue = 3;
            break;
        case EnemyType::Brute:
            e.radius = 24.0f;
            e.maxHp = std::round(112.0f * waveMult);
            e.speed = 58.0f;
            e.contactDamage = 22.0f;
            e.fortressDamage = 18.0f;
            e.materialValue = 5;
            break;
        case EnemyType::Spitter:
            e.radius = 16.0f;
            e.maxHp = std::round(36.0f * waveMult);
            e.speed = 82.0f;
            e.contactDamage = 10.0f;
            e.fortressDamage = 8.0f;
            e.shootCooldown = 1.5f;
            e.materialValue = 4;
            break;
        case EnemyType::Boss:
            e.radius = 40.0f;
            e.maxHp = std::round(560.0f * waveMult);
            e.speed = 72.0f;
            e.contactDamage = 26.0f;
            e.fortressDamage = 24.0f;
            e.shootCooldown = 2.6f;
            e.specialTimer = 4.2f;
            e.materialValue = 25;
            break;
    }
    e.hp = e.maxHp;
    enemies_.push_back(e);
    return e.id;
}

void BentengSimulation::SpawnMaterialGemDirect(Vector2 pos, int value) {
    MaterialGem gem;
    gem.pos = pos;
    gem.value = std::max(1, value);
    materialGems_.push_back(gem);
}

void BentengSimulation::DamageHero(HeroState& hero, float amount) {
    if (hero.downed || hero.invulnTimer > 0.0f) return;
    hero.hp = std::max(0.0f, hero.hp - amount);
    hero.hurtFlash = 1.0f;
    hero.invulnTimer = 0.68f;

    SimEvent ev;
    ev.type = SimEventType::PlayerHurt;
    ev.pos = hero.pos;
    ev.actor = hero.id;
    ev.value = static_cast<int>(std::round(amount));
    frameEvents_.push_back(ev);

    if (hero.hp <= 0.0f) {
        hero.downed = true;
        hero.reviveProgress = 0.0f;
        SimEvent downEv;
        downEv.type = SimEventType::PlayerDowned;
        downEv.pos = hero.pos;
        downEv.actor = hero.id;
        frameEvents_.push_back(downEv);
    }
}

void BentengSimulation::UpdateEnemies(float dt) {
    for (auto& e : enemies_) {
        e.hitFlash = std::max(0.0f, e.hitFlash - dt * 5.0f);
        e.attackCooldown = std::max(0.0f, e.attackCooldown - dt);
        e.animPhase += dt * (e.speed / 16.0f);

        Vector2 target = FORTRESS_POS;
        if (e.type != EnemyType::Brute) {
            float aggroRange = (e.type == EnemyType::Raider || e.type == EnemyType::Spitter || e.type == EnemyType::Boss)
                                   ? 480.0f : 160.0f;
            float bestDistSq = aggroRange * aggroRange;
            for (const auto& h : heroes_) {
                if (h.downed) continue;
                float dSq = VecDistSq(e.pos, h.pos);
                if (dSq < bestDistSq) {
                    bestDistSq = dSq;
                    target = h.pos;
                }
            }
        }

        Vector2 toTarget{target.x - e.pos.x, target.y - e.pos.y};
        float distToTarget = VecLen(toTarget);
        Vector2 dir = VecNormalize(toTarget);

        if (e.type == EnemyType::Spitter) {
            // Spitter keeps mid-range distance & shoots crimson energy orbs!
            if (distToTarget > 235.0f) {
                e.vel = {dir.x * e.speed, dir.y * e.speed};
            } else if (distToTarget < 155.0f) {
                e.vel = {-dir.x * e.speed * 0.55f, -dir.y * e.speed * 0.55f};
            } else {
                e.vel = {0.0f, 0.0f};
            }
            e.pos.x += e.vel.x * dt;
            e.pos.y += e.vel.y * dt;

            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f && distToTarget < 460.0f) {
                EnemyProjectile ep;
                ep.pos = e.pos;
                ep.vel = {dir.x * 235.0f, dir.y * 235.0f};
                ep.damage = 11.0f;
                ep.radius = 7.0f;
                ep.life = 2.8f;
                enemyProjectiles_.push_back(ep);
                e.shootCooldown = 2.25f;
            }
        } else if (e.type == EnemyType::Boss) {
            // Boss Siege King: steady march + periodic 8-orb crimson nova ring!
            e.vel = {dir.x * e.speed, dir.y * e.speed};
            e.pos.x += e.vel.x * dt;
            e.pos.y += e.vel.y * dt;

            e.shootCooldown -= dt;
            if (e.shootCooldown <= 0.0f) {
                constexpr int ringCount = 8;
                float baseAng = e.animPhase * 0.35f;
                for (int r = 0; r < ringCount; ++r) {
                    float a = baseAng + (2.0f * PI * static_cast<float>(r)) / static_cast<float>(ringCount);
                    EnemyProjectile ep;
                    ep.pos = e.pos;
                    ep.vel = {std::cos(a) * 210.0f, std::sin(a) * 210.0f};
                    ep.damage = 14.0f;
                    ep.radius = 8.5f;
                    ep.life = 3.2f;
                    enemyProjectiles_.push_back(ep);
                }
                e.shootCooldown = 3.1f;
            }
        } else {
            e.vel = {dir.x * e.speed, dir.y * e.speed};
            e.pos.x += e.vel.x * dt;
            e.pos.y += e.vel.y * dt;
        }

        // Collision with Fortress
        Vector2 fromFort{e.pos.x - FORTRESS_POS.x, e.pos.y - FORTRESS_POS.y};
        float fortMinDist = FORTRESS_RADIUS + e.radius;
        float fortDist = VecLen(fromFort);
        if (fortDist < fortMinDist) {
            Vector2 n = (fortDist > 0.001f) ? Vector2{fromFort.x / fortDist, fromFort.y / fortDist} : Vector2{1.0f, 0.0f};
            e.pos.x = FORTRESS_POS.x + n.x * fortMinDist;
            e.pos.y = FORTRESS_POS.y + n.y * fortMinDist;

            if (e.attackCooldown <= 0.0f) {
                fortressHp_ = std::max(0.0f, fortressHp_ - e.fortressDamage);
                fortressHurtFlash_ = 1.0f;
                e.attackCooldown = 1.05f;

                SimEvent ev;
                ev.type = SimEventType::FortressHit;
                ev.pos = {FORTRESS_POS.x + n.x * FORTRESS_RADIUS, FORTRESS_POS.y + n.y * FORTRESS_RADIUS};
                ev.value = static_cast<int>(e.fortressDamage);
                frameEvents_.push_back(ev);
            }
        }

        // Collision with living heroes
        for (auto& h : heroes_) {
            if (h.downed) continue;
            float minDist = PLAYER_RADIUS + e.radius;
            if (VecDistSq(h.pos, e.pos) < minDist * minDist) {
                DamageHero(h, e.contactDamage);
            }
        }
    }

    // Soft enemy-to-enemy separation
    for (size_t i = 0; i < enemies_.size(); ++i) {
        for (size_t j = i + 1; j < enemies_.size(); ++j) {
            Vector2 diff{enemies_[j].pos.x - enemies_[i].pos.x, enemies_[j].pos.y - enemies_[i].pos.y};
            float minDist = (enemies_[i].radius + enemies_[j].radius) * 0.85f;
            float dSq = diff.x * diff.x + diff.y * diff.y;
            if (dSq > 0.001f && dSq < minDist * minDist) {
                float d = std::sqrt(dSq);
                float push = (minDist - d) * 0.35f;
                float nx = diff.x / d;
                float ny = diff.y / d;
                enemies_[i].pos.x -= nx * push;
                enemies_[i].pos.y -= ny * push;
                enemies_[j].pos.x += nx * push;
                enemies_[j].pos.y += ny * push;
            }
        }
    }
}

void BentengSimulation::UpdateProjectiles(float dt) {
    for (auto it = projectiles_.begin(); it != projectiles_.end(); ) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool removeProj = (it->life <= 0.0f ||
                           it->pos.x < ARENA_LEFT - 40.0f || it->pos.x > ARENA_RIGHT + 40.0f ||
                           it->pos.y < ARENA_TOP - 40.0f || it->pos.y > ARENA_BOTTOM + 40.0f);

        if (!removeProj) {
            for (auto eIt = enemies_.begin(); eIt != enemies_.end(); ++eIt) {
                if (eIt->id == it->lastHitEnemyId) continue;
                float hitR = it->radius + eIt->radius;
                if (VecDistSq(it->pos, eIt->pos) <= hitR * hitR) {
                    int hitId = eIt->id;
                    Vector2 hitPos = eIt->pos;
                    eIt->hp -= it->damage;
                    eIt->hitFlash = 1.0f;

                    Vector2 kb = VecNormalize(it->vel);
                    float kbScale = (eIt->type == EnemyType::Boss) ? 0.15f : (eIt->type == EnemyType::Brute ? 0.4f : 1.0f);
                    eIt->pos.x += kb.x * it->knockback * kbScale;
                    eIt->pos.y += kb.y * it->knockback * kbScale;

                    SimEvent hitEv;
                    hitEv.type = it->isCrit ? SimEventType::EnemyCrit : SimEventType::EnemyHit;
                    hitEv.pos = it->pos;
                    hitEv.actor = it->owner;
                    hitEv.value = static_cast<int>(std::round(it->damage));
                    frameEvents_.push_back(hitEv);

                    if (eIt->hp <= 0.0f) {
                        HandleEnemyKilled(*eIt, it->owner);
                        enemies_.erase(eIt);
                    }

                    it->lastHitEnemyId = hitId;

                    // Slingshot Bounce to another nearby enemy!
                    if (it->bounceLeft > 0) {
                        const EnemyEntity* nextTarget = nullptr;
                        float bestSq = 250.0f * 250.0f;
                        for (const auto& cand : enemies_) {
                            if (cand.id == hitId) continue;
                            float dSq = VecDistSq(hitPos, cand.pos);
                            if (dSq < bestSq) {
                                bestSq = dSq;
                                nextTarget = &cand;
                            }
                        }
                        if (nextTarget) {
                            float spd = VecLen(it->vel);
                            Vector2 nd = VecNormalize({nextTarget->pos.x - it->pos.x, nextTarget->pos.y - it->pos.y});
                            it->vel = {nd.x * spd, nd.y * spd};
                            it->bounceLeft--;
                            it->damage *= 0.88f;
                            break;
                        }
                    }

                    // ZapWand Piercing!
                    if (it->pierceLeft > 0) {
                        it->pierceLeft--;
                        it->damage *= 0.90f;
                        break;
                    }

                    removeProj = true;
                    break;
                }
            }
        }

        if (removeProj) {
            it = projectiles_.erase(it);
        } else {
            ++it;
        }
    }
}

void BentengSimulation::UpdateEnemyProjectiles(float dt) {
    for (auto it = enemyProjectiles_.begin(); it != enemyProjectiles_.end(); ) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;

        bool remove = (it->life <= 0.0f ||
                       it->pos.x < ARENA_LEFT - 30.0f || it->pos.x > ARENA_RIGHT + 30.0f ||
                       it->pos.y < ARENA_TOP - 30.0f || it->pos.y > ARENA_BOTTOM + 30.0f);

        // Hit Fortress
        if (!remove) {
            float fortHitR = FORTRESS_RADIUS + it->radius;
            if (VecDistSq(it->pos, FORTRESS_POS) <= fortHitR * fortHitR) {
                fortressHp_ = std::max(0.0f, fortressHp_ - it->damage * 0.75f);
                fortressHurtFlash_ = 1.0f;
                SimEvent ev;
                ev.type = SimEventType::FortressHit;
                ev.pos = it->pos;
                ev.value = static_cast<int>(std::round(it->damage * 0.75f));
                frameEvents_.push_back(ev);
                remove = true;
            }
        }

        // Hit living hero
        if (!remove) {
            for (auto& h : heroes_) {
                if (h.downed) continue;
                float hitR = PLAYER_RADIUS + it->radius;
                if (VecDistSq(it->pos, h.pos) <= hitR * hitR) {
                    DamageHero(h, it->damage);
                    remove = true;
                    break;
                }
            }
        }

        if (remove) it = enemyProjectiles_.erase(it);
        else ++it;
    }
}

void BentengSimulation::UpdateMaterialGems(float dt) {
    constexpr float collectRadius = 26.0f;

    for (auto it = materialGems_.begin(); it != materialGems_.end(); ) {
        it->age += dt;

        const HeroState* target = nullptr;
        float bestDistSq = 1e9f;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            float dSq = VecDistSq(it->pos, h.pos);
            if (dSq < h.magnetRadius * h.magnetRadius && dSq < bestDistSq) {
                bestDistSq = dSq;
                target = &h;
            }
        }

        if (target) {
            Vector2 pull = VecNormalize({target->pos.x - it->pos.x, target->pos.y - it->pos.y});
            float pullSpeed = 360.0f;
            it->pos.x += pull.x * pullSpeed * dt;
            it->pos.y += pull.y * pullSpeed * dt;
        }

        bool collected = false;
        PlayerId collector = PlayerId::Tupi;
        for (const auto& h : heroes_) {
            if (h.downed) continue;
            if (VecDistSq(it->pos, h.pos) <= collectRadius * collectRadius) {
                collected = true;
                collector = h.id;
                break;
            }
        }

        if (collected) {
            int rawVal = it->value;
            // Co-op friendly: EVERY collected gem adds Material to BOTH players' wallets!
            for (auto& h : heroes_) {
                h.materials += std::max(1, static_cast<int>(std::round(rawVal * h.materialBonusMult)));
            }
            teamExp_ += rawVal;
            buddyComboMeter_ = std::min(BUDDY_COMBO_MAX, buddyComboMeter_ + 2.0f);

            SimEvent ev;
            ev.type = SimEventType::MaterialCollected;
            ev.pos = it->pos;
            ev.actor = collector;
            ev.value = rawVal;
            frameEvents_.push_back(ev);

            // Instant Team Level-Up stat boost (+8% global damage & +8 Max HP!)
            while (teamExp_ >= expToNextLevel_) {
                teamExp_ -= expToNextLevel_;
                teamLevel_++;
                expToNextLevel_ = 10 + (teamLevel_ - 1) * 7;
                for (auto& h : heroes_) {
                    h.maxHp += 8.0f;
                    if (!h.downed) h.hp = std::min(h.maxHp, h.hp + 12.0f);
                }
                SimEvent lvlEv;
                lvlEv.type = SimEventType::LevelUp;
                lvlEv.pos = FORTRESS_POS;
                lvlEv.value = teamLevel_;
                frameEvents_.push_back(lvlEv);
            }

            it = materialGems_.erase(it);
        } else {
            ++it;
        }
    }
}

const HeroState& BentengSimulation::GetHero(PlayerId id) const {
    return heroes_[static_cast<int>(id)];
}

HeroState& BentengSimulation::GetHeroMutable(PlayerId id) {
    return heroes_[static_cast<int>(id)];
}

} // namespace benteng

} // namespace trp
