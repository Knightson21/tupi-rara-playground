#include "scenes/ZombieScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "graphics/ZombieEnvArt.hpp"
#include "graphics/ZombiePlantArt.hpp"
#include "graphics/ZombieEnemyArt.hpp"
#include "graphics/ZombieUiArt.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace zombie;

namespace {

// 8 Classic PvZ Seed Packet Cards (x=180..840) + Shovel Button (x=846..902) + Flag Panel (x=908..1268)
Rectangle GetSeedCardRect(int index) {
    const float startX = 180.0f;
    const float cardW = 79.0f;
    const float gap = 4.0f;
    return {startX + index * (cardW + gap), 10.0f, cardW, 96.0f};
}

Rectangle GetShovelBtnRect() {
    return {846.0f, 10.0f, 56.0f, 96.0f};
}

Rectangle GetPvzTombBtnRect(int idx) {
    // 4 classic carved tombstone slabs stacked neatly inside the right graveyard monument!
    const float bx = 706.0f;
    const float bw = 484.0f;
    if (idx == 0) return {bx, 180.0f, bw, 110.0f}; // Big Adventure Slab!
    if (idx == 1) return {bx, 306.0f, bw, 94.0f};  // Survival (11 Mode) Slab!
    if (idx == 2) return {bx, 416.0f, bw, 86.0f};  // Pilih Level (50 Stage) Slab!
    return {bx, 518.0f, bw, 80.0f};                // Almanak Kebun Slab!
}

Rectangle GetAdvWorldTabRect(int w) {
    const float tabW = 216.0f;
    const float gap = 14.0f;
    const float startX = (SCREEN_WIDTH - (tabW * 5.0f + gap * 4.0f)) * 0.5f;
    return {startX + w * (tabW + gap), 116.0f, tabW, 46.0f};
}

Rectangle GetAdvLevelCardRect(int idx) {
    // 2 rows x 5 cols = 10 levels per World (50 levels total!)
    int col = idx % 5;
    int row = idx / 5;
    const float cw = 216.0f;
    const float ch = 196.0f;
    const float gx = 16.0f;
    const float gy = 18.0f;
    const float sx = (SCREEN_WIDTH - (cw * 5.0f + gx * 4.0f)) * 0.5f;
    const float sy = 180.0f;
    return {sx + col * (cw + gx), sy + row * (ch + gy), cw, ch};
}

Rectangle GetSurvivalCardRect(int idx) {
    if (idx == 10) {
        // Featured 11th Mode: Pool Endless full-width golden banner at bottom!
        return {84.0f, 520.0f, SCREEN_WIDTH - 168.0f, 128.0f};
    }
    int col = idx % 5;
    int row = idx / 5; // 0 = 5 Normal (5 Flags), 1 = 5 Hard (10 Flags)
    const float cw = 210.0f;
    const float ch = 172.0f;
    const float gx = 16.0f;
    const float gy = 26.0f;
    const float sx = (SCREEN_WIDTH - (cw * 5.0f + gx * 4.0f)) * 0.5f;
    const float sy = 132.0f;
    return {sx + col * (cw + gx), sy + row * (ch + gy), cw, ch};
}

Color GetBiomeAccent(LawnBiome biome) {
    switch (biome) {
        case LawnBiome::Day:   return {104, 214, 78, 255};
        case LawnBiome::Night: return {138, 124, 246, 255};
        case LawnBiome::Pool:  return {62, 198, 246, 255};
        case LawnBiome::Fog:   return {84, 212, 178, 255};
        case LawnBiome::Roof:  return {244, 134, 68, 255};
    }
    return Palette::UI_GREEN;
}

} // namespace

ZombieScene::ZombieScene() {
    sim_.StartAdventureLevel(1, 101);
    uiState_ = UiState::PvzMainMenu;
}

void ZombieScene::OnEnter(SceneManager& manager) {
    (void)manager;
    uiState_ = UiState::PvzMainMenu;
    pvzMenuSel_ = 0;
    int curLv = SaveManager::Get().zombieAdventureMaxLevel;
    advWorldTab_ = std::clamp((curLv - 1) / 10, 0, 4);
    advStageSel_ = std::clamp((curLv - 1) % 10, 0, 9);
    menuGuard_ = 0.25f;
    visualTime_ = 0.0f;
    particles_.Clear();
    floatingTexts_.clear();
}

void ZombieScene::Reset() {
    if (uiState_ == UiState::Playing) {
        StartCurrentReplay();
    } else {
        uiState_ = UiState::PvzMainMenu;
        menuGuard_ = 0.22f;
    }
}

void ZombieScene::StartAdventure(int level1To50) {
    level1To50 = std::clamp(level1To50, 1, ADVENTURE_LEVEL_COUNT);
    lastAdventureLevel_ = level1To50;
    lastWasSurvival_ = false;
    uiState_ = UiState::Playing;
    sim_.StartAdventureLevel(level1To50, 0);
    particles_.Clear();
    floatingTexts_.clear();
    explosions_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    const auto& sp = GetAdventureLevelSpec(level1To50);
    waveBannerTimer_ = 3.0f;
    waveBannerText_ = std::string("LEVEL ") + sp.code + ": " + sp.worldName + " - " + sp.subtitle + "!";
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
    lastSunAmount_ = sim_.GetSun();
    sunPopTimer_ = 0.0f;
}

void ZombieScene::StartSurvival(int survivalId0To10) {
    survivalId0To10 = std::clamp(survivalId0To10, 0, SURVIVAL_MODE_COUNT - 1);
    lastSurvivalId_ = survivalId0To10;
    lastWasSurvival_ = true;
    uiState_ = UiState::Playing;
    sim_.StartSurvivalMode(survivalId0To10, 0);
    particles_.Clear();
    floatingTexts_.clear();
    explosions_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    const auto& sp = GetSurvivalModeSpec(survivalId0To10);
    waveBannerTimer_ = 3.0f;
    waveBannerText_ = std::string(sp.name) + " - " + sp.tierLabel + "!";
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
    lastSunAmount_ = sim_.GetSun();
    sunPopTimer_ = 0.0f;
}

void ZombieScene::StartCurrentReplay() {
    if (lastWasSurvival_) {
        StartSurvival(lastSurvivalId_);
    } else {
        StartAdventure(lastAdventureLevel_);
    }
}

void ZombieScene::QuickOpenPvzMenu() {
    uiState_ = UiState::PvzMainMenu;
    pvzMenuSel_ = 0;
    menuGuard_ = 0.0f;
}

void ZombieScene::QuickOpenAdventureSelect(int worldIdx) {
    uiState_ = UiState::AdventureSelect;
    advWorldTab_ = std::clamp(worldIdx, 0, 4);
    advStageSel_ = 0;
    menuGuard_ = 0.0f;
}

void ZombieScene::QuickOpenSurvivalSelect() {
    uiState_ = UiState::SurvivalSelect;
    survivalSel_ = 10;
    menuGuard_ = 0.0f;
}

void ZombieScene::QuickOpenAlmanac(int tab) {
    uiState_ = UiState::Almanac;
    almanacTab_ = std::clamp(tab, 0, 2);
    almanacSel_ = (almanacTab_ == 1) ? 22 : 0; // Highlight SUPER FUSION Frost-Fire Pea (index 22 -> PlantType 30) on Fusion tab!
    menuGuard_ = 0.0f;
}

void ZombieScene::QuickShowcaseAllPlants(bool fusionShowcase) {
    if (!fusionShowcase) {
        // Showcase 0: All 8 Pure Base Plants (with Ice-shroom & Chomper!) + Wall-Nut 3 Damage Stages + Chomper Chewing!
        StartAdventure(1);
        sim_.SetAutoSpawnEnabled(false);
        sim_.SetSun(2500);
        auto placeBase = [&](int r, int c, PlantType pt) {
            sim_.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
            sim_.TryPlantAt(PlayerId::Tupi, pt, r, c);
        };
        // Row 0: Sunflower (charging Sun), Peashooter, IceShroom, Chomper (ready) & Chomper (chewing!)
        placeBase(0, 1, PlantType::Sunflower);
        placeBase(0, 2, PlantType::Peashooter);
        placeBase(0, 3, PlantType::IceShroom);
        placeBase(0, 4, PlantType::Chomper);
        placeBase(0, 5, PlantType::Chomper);
        // Row 1: Wall-Nut 3 Damage Stages side-by-side (100%, 52%, 22% HP)!
        placeBase(1, 2, PlantType::WallNut);
        placeBase(1, 3, PlantType::WallNut);
        placeBase(1, 4, PlantType::WallNut);
        // Row 2: CherryBomb, Jalapeno, PotatoMine (Unarmed), PotatoMine (Armed!)
        placeBase(2, 1, PlantType::CherryBomb);
        placeBase(2, 2, PlantType::Jalapeno);
        placeBase(2, 3, PlantType::PotatoMine);
        placeBase(2, 4, PlantType::PotatoMine);
        // Row 3: Sunflower on Flower Pot + Peashooter on Lily Pad preview!
        placeBase(3, 2, PlantType::Sunflower);
        placeBase(3, 3, PlantType::Peashooter);
        sim_.SetSun(500);

        for (auto& pl : sim_.GetPlantsMutable()) {
            pl.spawnPopTimer = 0.0f;
            if (pl.row == 0 && pl.col == 1) pl.sunChargeGlow = 0.85f;
            if (pl.row == 0 && pl.col == 2) pl.shootRecoilTimer = 0.14f;
            if (pl.row == 0 && pl.col == 3) pl.actionTimer = 99.0f; // Pause Ice-shroom fuse for gallery!
            if (pl.row == 0 && pl.col == 5) pl.chewTimer = 8.0f;    // Chewing animation preview!
            if (pl.row == 1 && pl.col == 3) pl.hp = pl.maxHp * 0.52f; // Stage 2 cracks + bandage!
            if (pl.row == 1 && pl.col == 4) pl.hp = pl.maxHp * 0.22f; // Stage 3 bite + tears!
            if (pl.row == 2 && (pl.col == 1 || pl.col == 2)) pl.actionTimer = 99.0f; // Pause fuse for gallery inspection!
            if (pl.row == 2 && pl.col == 3) { pl.armed = false; pl.actionTimer = 99.0f; }
            if (pl.row == 2 && pl.col == 4) { pl.armed = true; }
            if (pl.row == 3 && pl.col == 2) { pl.onFlowerPot = true; }
            if (pl.row == 3 && pl.col == 3) { pl.onLilyPad = true; }
        }
        // Position Tupi over Peashooter with IceShroom selected to show Live Fusion Preview & +F badges!
        sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(0, 2);
        sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::IceShroom);
        sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 2);
        waveBannerTimer_ = 0.0f;
    } else {
        // Showcase 1: Authentic PvZ: Fusion Hybrids (including Repeater, SnowPea, FrostFirePea, FrostSunflower & 5 Chomper Fusions!)
        StartAdventure(21);
        sim_.SetAutoSpawnEnabled(false);
        sim_.SetSun(9999);
        auto placeChain = [&](int r, int c, PlantType a, PlantType b, PlantType c3 = PlantType::Sunflower, bool hasThird = false) {
            sim_.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
            sim_.GetHeroMutable(PlayerId::Rara).seedCooldowns.fill(0.0f);
            sim_.TryPlantAt(PlayerId::Tupi, a, r, c);
            sim_.TryPlantAt(PlayerId::Rara, b, r, c);
            if (hasThird) {
                sim_.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
                sim_.TryPlantAt(PlayerId::Tupi, c3, r, c);
            }
        };
        // Row 0: Repeater, SnowPea, GatlingPea, SnowRepeater, GatlingSnowPea, FrostFirePea!
        placeChain(0, 1, PlantType::Peashooter, PlantType::Peashooter);                                // Repeater!
        placeChain(0, 2, PlantType::Peashooter, PlantType::IceShroom);                                 // Snow Pea!
        placeChain(0, 3, PlantType::Peashooter, PlantType::Peashooter, PlantType::Peashooter, true);   // Gatling Pea!
        placeChain(0, 4, PlantType::Peashooter, PlantType::IceShroom, PlantType::Peashooter, true);    // Snow Repeater!
        placeChain(0, 5, PlantType::Peashooter, PlantType::Jalapeno, PlantType::IceShroom, true);      // SUPER Frost-Fire Pea!
        placeChain(0, 6, PlantType::Sunflower, PlantType::IceShroom);                                  // Frost Sunflower!
        // Row 1: CherryBomber, GatlingCherry, GatlingBlaze, DoubleSunshooter, TwinSunflower
        placeChain(1, 1, PlantType::Peashooter, PlantType::CherryBomb, PlantType::CherryBomb, true);   // SUPER Cherry-bomber!
        placeChain(1, 2, PlantType::Peashooter, PlantType::CherryBomb);                                // Cherry-shooter!
        placeChain(1, 3, PlantType::Peashooter, PlantType::Jalapeno);                                  // Blaze Pea!
        placeChain(1, 4, PlantType::Peashooter, PlantType::Sunflower, PlantType::Sunflower, true);     // DoubleSunshooter!
        placeChain(1, 5, PlantType::Sunflower, PlantType::Sunflower);                                  // TwinSunflower!
        placeChain(1, 6, PlantType::Peashooter, PlantType::PotatoMine);                                // Potato-shooter!
        // Row 2: All 5 Chomper Fusions side-by-side!
        placeChain(2, 1, PlantType::Chomper, PlantType::Peashooter);                                   // Pea-Chomper!
        placeChain(2, 2, PlantType::Chomper, PlantType::WallNut);                                      // Nut-Chomper!
        placeChain(2, 3, PlantType::Chomper, PlantType::Sunflower);                                    // Sun-Chomper!
        placeChain(2, 4, PlantType::Chomper, PlantType::IceShroom);                                    // Frost-Chomper!
        placeChain(2, 5, PlantType::Chomper, PlantType::CherryBomb);                                   // SUPER Cherry-Chomper!
        placeChain(2, 6, PlantType::Sunflower, PlantType::PotatoMine);                                 // Sun Mine!
        // Row 3: Wall-Nut Common Fusions: PeaNut, SunNut, FrostNut, CherryNut, FlameNut, MineNut
        placeChain(3, 1, PlantType::WallNut, PlantType::Peashooter);
        placeChain(3, 2, PlantType::WallNut, PlantType::Sunflower);
        placeChain(3, 3, PlantType::WallNut, PlantType::IceShroom);
        placeChain(3, 4, PlantType::WallNut, PlantType::CherryBomb);
        placeChain(3, 5, PlantType::WallNut, PlantType::Jalapeno);
        placeChain(3, 6, PlantType::WallNut, PlantType::PotatoMine);
        // Row 4: Rolling Bowling Giant Wall-nut in col 4!
        placeChain(4, 4, PlantType::WallNut, PlantType::WallNut);
        sim_.SetSun(950);

        for (auto& pl : sim_.GetPlantsMutable()) {
            pl.spawnPopTimer = 0.0f;
            if (pl.type == PlantType::SunMine) pl.armed = true;
            if (pl.type == PlantType::GiantWallNut) pl.rollingX = ZombieSimulation::GetCellCenter(4, 5).x;
        }
        sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 1);
        sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 2);
        waveBannerTimer_ = 0.0f;
    }
}

void ZombieScene::QuickShowcaseAllZombies() {
    // World 3-1 Night Pool: Left 4 cols = Pool (Ducky Zombies), Right 5 cols = Grass (All Damage States!)
    StartAdventure(21);
    sim_.SetAutoSpawnEnabled(false);
    sim_.SetSun(650);

    auto addZ = [&](ZombieType type, int row, int col, float hpRatio, bool chilled = false, bool enraged = false, bool biting = false) {
        Vector2 p = ZombieSimulation::GetCellCenter(row, col);
        int id = sim_.SpawnZombieDirect(type, row, p.x);
        for (auto& z : sim_.GetZombiesMutable()) {
            if (z.id == id) {
                z.hp = z.maxHp * hpRatio;
                z.chillTimer = chilled ? 6.0f : 0.0f;
                z.enraged = enraged;
                z.isBiting = biting;
                z.biteCycleTimer = biting ? 1.4f : 0.0f;
                z.armDropTriggered = (hpRatio <= 0.50f);
                z.lastArmorStage = GetZombieArmorStage(type, hpRatio);
                z.baseSpeed = 0.0f; // Keep clean gallery columns for QA inspection
                break;
            }
        }
    };

    // Row 0: Pool Ducky Basic (col 2), Basic Full (col 4), Basic <50% Armless + Chilled (col 6), Basic Biting (col 8)
    addZ(ZombieType::Basic, 0, 2, 1.0f);
    addZ(ZombieType::Basic, 0, 4, 1.0f);
    addZ(ZombieType::Basic, 0, 6, 0.36f, true, false, false);
    addZ(ZombieType::Basic, 0, 8, 0.85f, false, false, true);

    // Row 1: Conehead 3-Stage Armor (Stage 3 Intact -> Stage 2 Dented -> Stage 1 Ripped + Armless)
    addZ(ZombieType::Conehead, 1, 4, 1.0f);
    addZ(ZombieType::Conehead, 1, 6, 0.56f);
    addZ(ZombieType::Conehead, 1, 8, 0.40f);

    // Row 2: Buckethead 3-Stage Armor (Stage 3 Intact -> Stage 2 Dented -> Stage 1 Crumpled + Armless)
    addZ(ZombieType::Buckethead, 2, 4, 1.0f);
    addZ(ZombieType::Buckethead, 2, 6, 0.54f);
    addZ(ZombieType::Buckethead, 2, 8, 0.34f);

    // Row 3: Newspaper 3-Stage (Intact -> Torn -> ENRAGED with red eyes, spiky hair & speed streaks!)
    addZ(ZombieType::Newspaper, 3, 4, 1.0f);
    addZ(ZombieType::Newspaper, 3, 6, 0.62f);
    addZ(ZombieType::Newspaper, 3, 8, 0.40f, false, true, false);

    // Row 4: Pool Ducky Conehead (col 2), Football Intact (col 4), Football Cracked (col 6), Gargantuar + Imp (col 8)
    addZ(ZombieType::Conehead, 4, 2, 1.0f);
    addZ(ZombieType::Football, 4, 4, 1.0f);
    addZ(ZombieType::Football, 4, 6, 0.28f);
    addZ(ZombieType::Gargantuar, 4, 8, 0.90f);

    sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(2, 0);
    sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 0);
    waveBannerTimer_ = 0.0f;
}

void ZombieScene::QuickShowcaseVfx() {
    // World 1-1 Day Backyard: Showcase ALL Fase 5 VFX, Frost-Fire Pea, Ice-Shroom Freeze & Chomper!
    StartAdventure(1);
    sim_.SetAutoSpawnEnabled(false);
    sim_.SetSun(2400);

    // Plant elemental fusion shooters so live SunPea, FrostPea, FrostFirePea & PiercingPea fire across the lawn!
    auto place = [&](int r, int c, PlantType a, bool fuse = false, PlantType b = PlantType::Sunflower,
                     bool fuse3 = false, PlantType c3 = PlantType::Sunflower) {
        sim_.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
        sim_.GetHeroMutable(PlayerId::Rara).seedCooldowns.fill(0.0f);
        sim_.TryPlantAt(PlayerId::Tupi, a, r, c);
        if (fuse) sim_.TryPlantAt(PlayerId::Rara, b, r, c);
        if (fuse3) {
            sim_.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
            sim_.TryPlantAt(PlayerId::Tupi, c3, r, c);
        }
    };
    place(0, 1, PlantType::Peashooter, true, PlantType::Sunflower);                       // SunPea!
    place(1, 1, PlantType::Peashooter, true, PlantType::IceShroom);                       // SnowPea!
    place(2, 1, PlantType::Peashooter, true, PlantType::Jalapeno, true, PlantType::IceShroom); // FrostFirePea!
    place(3, 1, PlantType::Peashooter, true, PlantType::WallNut);                         // PiercingPea!
    place(4, 2, PlantType::Chomper, true, PlantType::CherryBomb);                         // CherryChomper!
    sim_.SetSun(450);

    // Spawn zombies on right columns so plants actively shoot + freeze one in an Ice Block!
    sim_.SpawnZombieDirect(ZombieType::Buckethead, 0, ZombieSimulation::GetCellCenter(0, 8).x);
    sim_.SpawnZombieDirect(ZombieType::Conehead, 1, ZombieSimulation::GetCellCenter(1, 7).x);
    sim_.SpawnZombieDirect(ZombieType::Football, 2, ZombieSimulation::GetCellCenter(2, 8).x);
    sim_.SpawnZombieDirect(ZombieType::Gargantuar, 3, ZombieSimulation::GetCellCenter(3, 8).x);
    sim_.SpawnZombieDirect(ZombieType::Basic, 4, ZombieSimulation::GetCellCenter(4, 7).x);
    // Freeze the Conehead & Gargantuar in crystal ice blocks for QA inspection!
    for (auto& z : sim_.GetZombiesMutable()) {
        if (z.row == 1 || z.row == 3) {
            z.freezeTimer = 3.5f;
            z.chillTimer = 8.0f;
        }
    }

    // Position Tupi & Rara ready to show steel shovel & leafy carrot wand!
    sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 4);
    sim_.GetHeroMutable(PlayerId::Tupi).facing = {1.0f, 0.0f};
    sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 3);
    sim_.GetHeroMutable(PlayerId::Rara).facing = {1.0f, 0.0f};

    for (int i = 0; i < 20; ++i) {
        sim_.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }

    // Plant Jalapeno at end of setup so it explodes right around frame 15 and blazes across Row 4 on capture!
    place(4, 1, PlantType::Jalapeno);
    for (auto& pl : sim_.GetPlantsMutable()) {
        if (pl.type == PlantType::Jalapeno) pl.actionTimer = 0.85f;
    }

    // Trigger crisp comic KABOOM!! & SPUDOW!! explosions timed cleanly across 25-frame capture!
    explosions_.push_back({ZombieSimulation::GetCellCenter(0, 5), false, 1.80f, 1.80f});
    explosions_.push_back({ZombieSimulation::GetCellCenter(2, 6), true,  1.85f, 1.85f});
    particles_.EmitBurst(ZombieSimulation::GetCellCenter(0, 5), {255, 92, 54, 255}, 24, 50.0f, 150.0f, 4.5f, 9.5f, 1.6f, ParticleShape::Star);
    particles_.EmitBurst(ZombieSimulation::GetCellCenter(2, 6), {242, 184, 96, 255}, 20, 45.0f, 140.0f, 4.0f, 8.5f, 1.6f, ParticleShape::Circle);

    waveBannerTimer_ = 0.0f;
}

void ZombieScene::QuickStartAdventureShowcase(int level1To50) {
    StartAdventure(level1To50);
    shovelMouseMode_ = false;
    sim_.SetSun(1800);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 0, 0); // Fusion -> TwinSunflower!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 1);
    sim_.TryPlantAt(PlayerId::Rara, sim_.HasFog() ? PlantType::Sunflower : PlantType::Jalapeno, 1, 1); // Fusion!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Repeater, 2, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Repeater, 2, 1);  // Fusion -> GatlingPea!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::SnowPea, 3, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 3, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::CherryBomb, 3, 4); // Fusion -> CherryNut!
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 1, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::PotatoMine, 4, 5);
    sim_.SetSun(325);

    if (sim_.HasPoolLane()) {
        // Place Tupi & Rara splashing & playing inside the 4-col full-height Night Pool!
        sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 2);
        sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::Jalapeno);
        sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 2);
        sim_.GetHeroMutable(PlayerId::Rara).selectedPlant = static_cast<int>(PlantType::CherryBomb);
    } else {
        sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 4);
        sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::Jalapeno);
        sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 3);
        sim_.GetHeroMutable(PlayerId::Rara).selectedPlant = static_cast<int>(PlantType::CherryBomb);
    }

    sim_.SpawnZombieDirect(ZombieType::Conehead, 0, 880.0f);
    sim_.SpawnZombieDirect(ZombieType::Newspaper, 1, 820.0f);
    sim_.SpawnZombieDirect(ZombieType::Buckethead, 2, 860.0f);
    sim_.SpawnZombieDirect(ZombieType::Gargantuar, 3, 940.0f);
    if (level1To50 == 50) {
        sim_.SpawnZombieDirect(ZombieType::Zomboss, 2, LAWN_RIGHT - 42.0f);
    } else {
        sim_.SpawnZombieDirect(ZombieType::Football, 4, 900.0f);
    }

    for (int i = 0; i < 40; ++i) {
        sim_.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    waveBannerTimer_ = 2.6f;
}

void ZombieScene::QuickShowcaseDemo(bool endless) {
    if (endless) {
        StartSurvival(10); // Iconic Night Pool Endless!
    } else {
        StartAdventure(21); // World 3-1 Night Pool showcase!
    }
    shovelMouseMode_ = false;
    sim_.SetSun(2200);
    // Showcase both Base & PvZ Fusion Hybrids inside the 4-col Night Pool & right grass!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 0, 0);  // TwinSunflower!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Jalapeno, 1, 1);   // FlamePeashooter!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Repeater, 2, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Repeater, 2, 1);   // GatlingPea!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::SnowPea, 3, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 3, 1);    // FrostNut!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 4, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 1, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::CherryBomb, 1, 4); // CherryNut!
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 2, 0);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::PotatoMine, 4, 5);
    sim_.SetSun(endless ? 350 : 250);

    // Tupi & Rara splashing and playing in the 4-col full-height Night Pool wearing their swim rings!
    // Tupi carries a Sunflower lifted overhead ready to fuse onto another plant!
    auto& tupi = sim_.GetHeroMutable(PlayerId::Tupi);
    tupi.pos = ZombieSimulation::GetCellCenter(2, 2);
    tupi.selectedPlant = static_cast<int>(PlantType::Jalapeno);
    tupi.carryingPlant = true;
    tupi.carriedType = PlantType::Sunflower;

    auto& rara = sim_.GetHeroMutable(PlayerId::Rara);
    rara.pos = ZombieSimulation::GetCellCenter(4, 1); // Hovering over Peashooter with SnowPea selected -> FUSION!
    rara.selectedPlant = static_cast<int>(PlantType::SnowPea);

    sim_.SpawnZombieDirect(ZombieType::Basic, 0, 990.0f);
    sim_.SpawnZombieDirect(ZombieType::Newspaper, 1, 830.0f);
    sim_.SpawnZombieDirect(ZombieType::Buckethead, 2, 575.0f); // Splashing inside col 3 of 4-col pool!
    sim_.SpawnZombieDirect(ZombieType::Conehead, 2, 860.0f);   // Walking on grass col 6 before entering pool!
    sim_.SpawnZombieDirect(ZombieType::Gargantuar, 3, 945.0f);
    sim_.SpawnZombieDirect(ZombieType::Football, 4, 1020.0f);

    sim_.SpawnSunDirect({380.0f, 220.0f}, 260.0f, SUN_ORB_VALUE, false);
    sim_.SpawnSunDirect({740.0f, 440.0f}, 460.0f, SUN_ORB_VALUE, false);

    GardenerCommand p1Atk{};
    p1Atk.attackPressed = true;
    GardenerCommand p2Atk{};
    p2Atk.attackPressed = true;
    for (int i = 0; i < 42; ++i) {
        sim_.Update(1.0f / 60.0f, (i == 34) ? p1Atk : GardenerCommand{}, (i == 34) ? p2Atk : GardenerCommand{});
    }
    waveBannerTimer_ = 0.0f;
}

// ============================================================================
// CLASSIC PVZ MENU UPDATE HANDLERS
// ============================================================================
void ZombieScene::UpdatePvzMainMenu(const InputManager& input, SceneManager& manager) {
    Rectangle backBtn{22.0f, 20.0f, 178.0f, 44.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    int prev = pvzMenuSel_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        pvzMenuSel_ = (pvzMenuSel_ + 3) % 4;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        pvzMenuSel_ = (pvzMenuSel_ + 1) % 4;
    }

    bool clicked = false;
    for (int i = 0; i < 4; ++i) {
        Rectangle r = GetPvzTombBtnRect(i);
        if (input.IsMouseMoved() && input.IsMouseHovered(r)) {
            pvzMenuSel_ = i;
        }
        if (input.IsMouseClicked(r)) {
            pvzMenuSel_ = i;
            clicked = true;
        }
    }
    if (pvzMenuSel_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (pvzMenuSel_ == 0) {
            int nextLv = std::clamp(SaveManager::Get().zombieAdventureMaxLevel, 1, ADVENTURE_LEVEL_COUNT);
            StartAdventure(nextLv);
        } else if (pvzMenuSel_ == 1) {
            uiState_ = UiState::SurvivalSelect;
            menuGuard_ = 0.18f;
        } else if (pvzMenuSel_ == 2) {
            uiState_ = UiState::AdventureSelect;
            int curLv = SaveManager::Get().zombieAdventureMaxLevel;
            advWorldTab_ = std::clamp((curLv - 1) / 10, 0, 4);
            advStageSel_ = std::clamp((curLv - 1) % 10, 0, 9);
            menuGuard_ = 0.18f;
        } else {
            uiState_ = UiState::Almanac;
            menuGuard_ = 0.18f;
        }
    }
}

void ZombieScene::UpdateAdventureSelect(const InputManager& input) {
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    Rectangle unlockBtn{SCREEN_WIDTH - 244.0f, 20.0f, 222.0f, 44.0f};

    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        uiState_ = UiState::PvzMainMenu;
        menuGuard_ = 0.18f;
        return;
    }
    if (input.IsMouseClicked(unlockBtn)) {
        advUnlockAll_ = !advUnlockAll_;
        AudioManager::PlaySfx(SfxType::SwitchClick);
        return;
    }

    // World tabs (Q/E, L1/R1, or Mouse click!)
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    int prevW = advWorldTab_;
    if (IsKeyPressed(KEY_Q) || s1.l1Pressed || s2.l1Pressed) advWorldTab_ = (advWorldTab_ + 4) % 5;
    if (IsKeyPressed(KEY_E) || s1.r1Pressed || s2.r1Pressed) advWorldTab_ = (advWorldTab_ + 1) % 5;
    for (int w = 0; w < 5; ++w) {
        if (input.IsMouseClicked(GetAdvWorldTabRect(w))) {
            advWorldTab_ = w;
        }
    }
    if (advWorldTab_ != prevW) AudioManager::PlaySfx(SfxType::UiMove);

    int prevSel = advStageSel_;
    if (input.IsAnyLeftPressed())  advStageSel_ = (advStageSel_ + 9) % 10;
    if (input.IsAnyRightPressed()) advStageSel_ = (advStageSel_ + 1) % 10;
    if (input.IsAnyUpPressed())    advStageSel_ = (advStageSel_ + 5) % 10;
    if (input.IsAnyDownPressed())  advStageSel_ = (advStageSel_ + 5) % 10;

    bool clicked = false;
    for (int i = 0; i < 10; ++i) {
        Rectangle r = GetAdvLevelCardRect(i);
        if (input.IsMouseMoved() && input.IsMouseHovered(r)) advStageSel_ = i;
        if (input.IsMouseClicked(r)) {
            advStageSel_ = i;
            clicked = true;
        }
    }
    if (advStageSel_ != prevSel) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        int lv = advWorldTab_ * 10 + advStageSel_ + 1;
        bool unlocked = advUnlockAll_ || (lv <= SaveManager::Get().zombieAdventureMaxLevel);
        if (unlocked) {
            AudioManager::PlaySfx(SfxType::AttractionEnter);
            StartAdventure(lv);
        } else {
            AudioManager::PlaySfx(SfxType::HazardBuzz);
        }
    }
}

void ZombieScene::UpdateSurvivalSelect(const InputManager& input) {
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        uiState_ = UiState::PvzMainMenu;
        menuGuard_ = 0.18f;
        return;
    }

    int prev = survivalSel_;
    if (input.IsAnyLeftPressed()) {
        if (survivalSel_ == 10) survivalSel_ = 9;
        else if (survivalSel_ % 5 == 0) survivalSel_ += 4;
        else survivalSel_ -= 1;
    }
    if (input.IsAnyRightPressed()) {
        if (survivalSel_ == 10) survivalSel_ = 0;
        else if (survivalSel_ % 5 == 4) survivalSel_ -= 4;
        else survivalSel_ += 1;
    }
    if (input.IsAnyDownPressed()) {
        if (survivalSel_ < 5) survivalSel_ += 5;
        else if (survivalSel_ < 10) survivalSel_ = 10;
        else survivalSel_ = 0;
    }
    if (input.IsAnyUpPressed()) {
        if (survivalSel_ == 10) survivalSel_ = 7;
        else if (survivalSel_ >= 5) survivalSel_ -= 5;
        else survivalSel_ = 10;
    }

    bool clicked = false;
    for (int i = 0; i < SURVIVAL_MODE_COUNT; ++i) {
        Rectangle r = GetSurvivalCardRect(i);
        if (input.IsMouseMoved() && input.IsMouseHovered(r)) survivalSel_ = i;
        if (input.IsMouseClicked(r)) {
            survivalSel_ = i;
            clicked = true;
        }
    }
    if (survivalSel_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        StartSurvival(survivalSel_);
    }
}

void ZombieScene::UpdateAlmanac(const InputManager& input) {
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        uiState_ = UiState::PvzMainMenu;
        menuGuard_ = 0.18f;
        return;
    }

    Rectangle tab0{170.0f, 94.0f, 290.0f, 46.0f};
    Rectangle tab1{495.0f, 94.0f, 290.0f, 46.0f};
    Rectangle tab2{820.0f, 94.0f, 290.0f, 46.0f};
    int prevTab = almanacTab_;
    if (input.IsMouseClicked(tab0)) almanacTab_ = 0;
    if (input.IsMouseClicked(tab1)) almanacTab_ = 1;
    if (input.IsMouseClicked(tab2)) almanacTab_ = 2;
    const auto& s1 = input.GetState(PlayerId::Tupi);
    if (IsKeyPressed(KEY_Q) || s1.l1Pressed) almanacTab_ = (almanacTab_ + 2) % 3;
    if (IsKeyPressed(KEY_E) || s1.r1Pressed) almanacTab_ = (almanacTab_ + 1) % 3;
    if (almanacTab_ != prevTab) {
        almanacSel_ = 0;
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    int maxItems = (almanacTab_ == 0) ? PLANT_COUNT
                 : ((almanacTab_ == 1) ? (TOTAL_PLANT_TYPES - PLANT_COUNT) : ZOMBIE_TYPE_COUNT);
    int cols = (almanacTab_ == 1) ? 5 : 2;
    int prev = almanacSel_;
    if (input.IsAnyLeftPressed())  almanacSel_ = (almanacSel_ + maxItems - 1) % maxItems;
    if (input.IsAnyRightPressed()) almanacSel_ = (almanacSel_ + 1) % maxItems;
    if (input.IsAnyUpPressed())    almanacSel_ = std::max(0, almanacSel_ - cols);
    if (input.IsAnyDownPressed())  almanacSel_ = std::min(maxItems - 1, almanacSel_ + cols);

    for (int i = 0; i < maxItems; ++i) {
        int col = i % cols;
        int row = i / cols;
        Rectangle card = (almanacTab_ == 1)
            ? Rectangle{52.0f + col * 104.0f, 158.0f + row * 82.0f, 98.0f, 76.0f}
            : Rectangle{72.0f + col * 244.0f, 162.0f + row * 124.0f, 228.0f, 112.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(card)) almanacSel_ = i;
        if (input.IsMouseClicked(card)) almanacSel_ = i;
    }
    if (almanacSel_ != prev) AudioManager::PlaySfx(SfxType::UiMove);
}

void ZombieScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    particles_.Update(dt);
    iceFlashTimer_ = std::max(0.0f, iceFlashTimer_ - dt);

    if (uiState_ != UiState::Playing) {
        if (menuGuard_ > 0.0f) {
            menuGuard_ = std::max(0.0f, menuGuard_ - dt);
            return;
        }
        switch (uiState_) {
            case UiState::PvzMainMenu:     UpdatePvzMainMenu(input, manager); break;
            case UiState::AdventureSelect: UpdateAdventureSelect(input); break;
            case UiState::SurvivalSelect:  UpdateSurvivalSelect(input); break;
            case UiState::Almanac:         UpdateAlmanac(input); break;
            default: break;
        }
        return;
    }

    if (shakeTimer_ > 0.0f) shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    if (waveBannerTimer_ > 0.0f) waveBannerTimer_ = std::max(0.0f, waveBannerTimer_ - dt);
    if (sunPopTimer_ > 0.0f) sunPopTimer_ = std::max(0.0f, sunPopTimer_ - dt);
    int curSun = sim_.GetSun();
    if (curSun > lastSunAmount_) {
        sunPopTimer_ = 0.28f;
    }
    lastSunAmount_ = curSun;

    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos.x += ft.vel.x * dt;
        ft.pos.y += ft.vel.y * dt;
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end());

    for (auto& ex : explosions_) {
        ex.life -= dt;
    }
    explosions_.erase(
        std::remove_if(explosions_.begin(), explosions_.end(),
                       [](const ExplosionVfx& ex) { return ex.life <= 0.0f; }),
        explosions_.end());

    if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        if (!resultRecorded_) {
            bool won = (sim_.GetPhase() == MatchPhase::Victory);
            if (won) {
                manager.RecordZombieWin();
                if (sim_.IsAdventure()) {
                    SaveManager::MarkZombieAdventureCleared(sim_.GetAdventureLevel());
                } else if (sim_.IsSurvival()) {
                    SaveManager::RecordZombieSurvivalResult(sim_.GetSurvivalId(), sim_.GetFlagsSurvived(), true);
                }
                AudioManager::PlaySfx(SfxType::MatchVictory);
            } else {
                if (sim_.IsSurvival()) {
                    SaveManager::RecordZombieSurvivalResult(sim_.GetSurvivalId(), sim_.GetFlagsSurvived(), false);
                }
                if (sim_.IsEndless()) {
                    manager.RecordZombieEndlessBest(sim_.GetFlagsSurvived());
                }
                AudioManager::PlaySfx(SfxType::HazardBuzz);
            }
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
            endSelection_ = 0;
        }
        if (sim_.GetPhase() == MatchPhase::Victory) {
            confettiTimer_ -= dt;
            if (confettiTimer_ <= 0.0f) {
                Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
                Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 120.0f};
                particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
                confettiTimer_ = 0.22f;
            }
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateEndMenu(input, manager);
        return;
    }

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        bool isP1 = (pid == PlayerId::Tupi);
        GardenerCommand cmd;
        cmd.move = s.move;
        cmd.plantPressed = s.action1Pressed;
        cmd.attackPressed = s.action2Pressed;

        if (isP1) {
            cmd.prevSeedPressed = IsKeyPressed(KEY_Q) || s.l1Pressed;
            cmd.nextSeedPressed = IsKeyPressed(KEY_E) || s.r1Pressed;
            cmd.pickupFusePressed = IsKeyPressed(KEY_R) || s.psTrianglePressed;
            cmd.shovelPressed = IsKeyPressed(KEY_X) || s.psCirclePressed;
            for (int k = 0; k < PLANT_COUNT; ++k) {
                if (IsKeyPressed(KEY_ONE + k)) cmd.directSelectSeed = k;
            }
        } else {
            cmd.prevSeedPressed = IsKeyPressed(KEY_U) || IsKeyPressed(KEY_COMMA) || s.l1Pressed;
            cmd.nextSeedPressed = IsKeyPressed(KEY_O) || IsKeyPressed(KEY_PERIOD) || s.r1Pressed;
            cmd.pickupFusePressed = IsKeyPressed(KEY_I) || s.psTrianglePressed;
            cmd.shovelPressed = IsKeyPressed(KEY_M) || IsKeyPressed(KEY_J) || s.psCirclePressed;
        }
        return cmd;
    };

    GardenerCommand c1 = makeCmd(PlayerId::Tupi);
    GardenerCommand c2 = makeCmd(PlayerId::Rara);

    // Clickable HUD Shovel Tool Button!
    Rectangle shovelBtn = GetShovelBtnRect();
    if (input.IsMouseClicked(shovelBtn)) {
        shovelMouseMode_ = !shovelMouseMode_;
        AudioManager::PlaySfx(SfxType::SwitchClick);
    }

    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        if (input.IsMouseClicked(card)) {
            c1.directSelectSeed = i;
            shovelMouseMode_ = false;
            AudioManager::PlaySfx(SfxType::UiMove);
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && input.IsMouseHovered(card)) {
            c2.directSelectSeed = i;
            shovelMouseMode_ = false;
            AudioManager::PlaySfx(SfxType::UiMove);
        }
    }

    Vector2 mPos = input.GetMouseVirtualPos();
    if (input.IsMouseLeftPressed()) {
        int mr = 0, mc = 0;
        if (shovelMouseMode_ && ZombieSimulation::WorldToCell(mPos, mr, mc)) {
            if (sim_.TryShovelPlantAt(PlayerId::Tupi, mr, mc)) {
                shovelMouseMode_ = false;
            }
        } else if (sim_.CollectSunAtPoint(mPos, 42.0f)) {
            AudioManager::PlaySfx(SfxType::GemCollect);
        }
    } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        // Right-clicking directly on a lawn plant also shovels it cleanly!
        int mr = 0, mc = 0;
        if (ZombieSimulation::WorldToCell(mPos, mr, mc) && sim_.GetPlantAt(mr, mc) != nullptr) {
            sim_.TryShovelPlantAt(PlayerId::Tupi, mr, mc);
            shovelMouseMode_ = false;
        }
    }

    int prevSeed0 = sim_.GetHero(PlayerId::Tupi).selectedPlant;
    int prevSeed1 = sim_.GetHero(PlayerId::Rara).selectedPlant;

    sim_.Update(dt, c1, c2);

    if (sim_.GetHero(PlayerId::Tupi).selectedPlant != prevSeed0 ||
        sim_.GetHero(PlayerId::Rara).selectedPlant != prevSeed1) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    ProcessSimEvents(manager);

    if (std::fmod(visualTime_, 0.11f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& h = sim_.GetHero(pid);
            if (h.dizzyTimer <= 0.0f && h.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid, h.pos, visualTime_);
            }
        }
    }
}

void ZombieScene::ProcessSimEvents(SceneManager& manager) {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case ZombieEventType::PlantPlaced:
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 10, 35.0f, 110.0f, 3.0f, 6.0f, 0.35f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::SwitchClick);
                break;

            case ZombieEventType::PlantFused: {
                const auto& fSpec = GetPlantSpec(static_cast<PlantType>(ev.value));
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 24, 55.0f, 190.0f, 4.0f, 9.0f, 0.55f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, fSpec.accentColor, 16, 45.0f, 150.0f, 3.5f, 7.5f, 0.45f, ParticleShape::Circle);
                floatingTexts_.push_back({{ev.pos.x, ev.pos.y - 26.0f}, {0.0f, -48.0f},
                                          std::string("FUSION: ") + fSpec.shortName + "!", Palette::UI_GOLD, 18, 1.05f, 1.05f});
                AudioManager::PlaySfx(SfxType::LevelUp);
                break;
            }

            case ZombieEventType::PlantPickedUp:
                particles_.EmitBurst(ev.pos, {146, 232, 112, 255}, 10, 30.0f, 95.0f, 3.0f, 5.5f, 0.35f, ParticleShape::Circle);
                floatingTexts_.push_back({{ev.pos.x, ev.pos.y - 24.0f}, {0.0f, -40.0f},
                                          "ANGKAT!", {182, 246, 146, 255}, 15, 0.75f, 0.75f});
                AudioManager::PlaySfx(SfxType::UiMove);
                break;

            case ZombieEventType::PlantShoveled:
                particles_.EmitBurst(ev.pos, {158, 112, 68, 255}, 14, 40.0f, 130.0f, 3.5f, 6.5f, 0.42f, ParticleShape::Square);
                floatingTexts_.push_back({{ev.pos.x, ev.pos.y - 20.0f}, {0.0f, -44.0f},
                                          "SEKOP! +25 Sun", Palette::UI_GOLD, 15, 0.85f, 0.85f});
                AudioManager::PlaySfx(SfxType::SwitchClick);
                break;

            case ZombieEventType::PlantEaten:
                particles_.EmitBurst(ev.pos, {104, 186, 72, 255}, 10, 35.0f, 120.0f, 3.0f, 6.0f, 0.4f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::CherryExploded:
            case ZombieEventType::PotatoExploded: {
                bool isPotato = (ev.type == ZombieEventType::PotatoExploded);
                explosions_.push_back({ev.pos, isPotato, 0.95f, 0.95f});
                particles_.EmitBurst(ev.pos, isPotato ? Color{242, 184, 96, 255} : Color{255, 76, 62, 255},
                                     34, 75.0f, 270.0f, 5.0f, 11.5f, 0.70f, ParticleShape::Star);
                if (isPotato) {
                    // Erupting rich dirt clods & mashed potato clouds!
                    particles_.EmitBurst(ev.pos, {126, 82, 46, 255}, 18, 55.0f, 190.0f, 4.5f, 8.5f, 0.62f, ParticleShape::Square);
                    particles_.EmitBurst(ev.pos, {252, 238, 198, 255}, 14, 35.0f, 130.0f, 6.0f, 12.0f, 0.58f, ParticleShape::Circle);
                } else {
                    particles_.EmitBurst(ev.pos, {255, 214, 72, 255}, 18, 50.0f, 210.0f, 4.5f, 9.5f, 0.62f, ParticleShape::Circle);
                }
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 18.0f, 160.0f, 0.52f);
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.30f;
                shakeIntensity_ = 8.5f;
                break;
            }

            case ZombieEventType::JalapenoBurned: {
                float ry = ZombieSimulation::GetCellCenter(ev.value, 4).y;
                for (int c = 0; c < COLS; ++c) {
                    Vector2 cp{LAWN_LEFT + (c + 0.5f) * CELL_W, ry};
                    particles_.EmitBurst(cp, {255, 118, 36, 255}, 8, 40.0f, 175.0f, 4.5f, 9.5f, 0.55f, ParticleShape::Star);
                    if (sim_.HasFog() && c >= 4) {
                        // Billowing white steam clouds as Jalapeno melts the Fog!
                        particles_.EmitBurst({cp.x, cp.y - 12.0f}, {238, 248, 252, 255}, 10, 28.0f, 110.0f, 6.5f, 13.0f, 0.85f, ParticleShape::Circle);
                    }
                }
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.30f;
                shakeIntensity_ = 7.5f;
                FloatingText ft;
                ft.pos = {ev.pos.x, ry - 26.0f};
                ft.text = sim_.HasFog() ? "API JALAPENO! KABUT MENCAIR!" : "JALAPENO FIRE!!";
                ft.color = {255, 198, 72, 255};
                ft.fontSize = 24;
                ft.maxLife = 1.15f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::IceShroomFrozen: {
                iceFlashTimer_ = 0.72f;
                particles_.EmitBurst(ev.pos, {118, 224, 255, 255}, 34, 65.0f, 240.0f, 4.0f, 9.5f, 0.75f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, {226, 250, 255, 255}, 24, 45.0f, 180.0f, 3.0f, 7.0f, 0.65f, ParticleShape::Circle);
                particles_.EmitRing(ev.pos, {144, 236, 255, 255}, 22.0f, 260.0f, 0.60f);
                for (const auto& z : sim_.GetZombies()) {
                    particles_.EmitBurst({z.x, z.y - 12.0f}, {168, 238, 255, 255}, 8, 25.0f, 95.0f, 3.0f, 6.0f, 0.55f, ParticleShape::Square);
                }
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 6.0f;
                FloatingText ft;
                ft.pos = {LAWN_LEFT + COLS * CELL_W * 0.5f, LAWN_TOP + ROWS * CELL_H * 0.42f};
                ft.text = "JAMUR ES! SEMUA ZOMBIE BEKU!!";
                ft.color = {164, 242, 255, 255};
                ft.fontSize = 24;
                ft.maxLife = 1.25f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::ChomperDevoured: {
                const auto& cSpec = GetPlantSpec(static_cast<PlantType>(ev.value));
                particles_.EmitBurst(ev.pos, cSpec.accentColor, 16, 40.0f, 145.0f, 3.5f, 7.5f, 0.45f, ParticleShape::Circle);
                particles_.EmitBurst(ev.pos, WHITE, 8, 30.0f, 110.0f, 2.5f, 5.0f, 0.35f, ParticleShape::Star);
                floatingTexts_.push_back({{ev.pos.x, ev.pos.y - 26.0f}, {0.0f, -44.0f},
                                          "CHOMP!!", cSpec.accentColor, 18, 0.85f, 0.85f});
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;
            }

            case ZombieEventType::PeaFired:
                AudioManager::PlaySfx(SfxType::LaserPew);
                break;

            case ZombieEventType::HeroAttacked:
                particles_.EmitBurst(ev.pos, {255, 232, 162, 255}, 6, 30.0f, 95.0f, 2.5f, 5.0f, 0.25f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                break;

            case ZombieEventType::ZombieHit:
                particles_.EmitBurst(ev.pos, {126, 232, 86, 255}, 6, 35.0f, 115.0f, 2.6f, 5.2f, 0.26f, ParticleShape::Circle);
                particles_.EmitBurst(ev.pos, {226, 255, 198, 255}, 3, 25.0f, 80.0f, 1.8f, 3.6f, 0.20f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyHit);
                break;

            case ZombieEventType::ZombieArmDropped:
                particles_.EmitBurst(ev.pos, {144, 182, 122, 255}, 8, 45.0f, 130.0f, 3.5f, 6.5f, 0.45f, ParticleShape::Square);
                particles_.EmitBurst(ev.pos, {244, 240, 224, 255}, 4, 35.0f, 105.0f, 2.5f, 4.5f, 0.38f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::ZombieArmorBroken: {
                ZombieType zt = static_cast<ZombieType>(ev.value);
                Color debrisCol = (zt == ZombieType::Conehead) ? Color{250, 128, 32, 255}
                                : ((zt == ZombieType::Buckethead) ? Color{178, 188, 202, 255}
                                : ((zt == ZombieType::Football) ? Color{216, 42, 52, 255}
                                : Color{246, 240, 220, 255}));
                particles_.EmitBurst(ev.pos, debrisCol, 12, 55.0f, 165.0f, 3.5f, 7.5f, 0.50f, ParticleShape::Square);
                if (zt == ZombieType::Newspaper) {
                    particles_.EmitBurst(ev.pos, {255, 76, 62, 255}, 8, 40.0f, 130.0f, 3.0f, 6.0f, 0.40f, ParticleShape::Star);
                    floatingTexts_.push_back({{ev.pos.x, ev.pos.y - 16.0f}, {0.0f, -42.0f},
                                              "MARAH!!", {255, 86, 72, 255}, 18, 0.85f, 0.85f});
                }
                AudioManager::PlaySfx(SfxType::FightHitLight);
                break;
            }

            case ZombieEventType::ZombieKilled:
                particles_.EmitBurst(ev.pos, {118, 178, 108, 255}, 12, 40.0f, 155.0f, 3.5f, 6.5f, 0.45f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::SunCollected: {
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 8, 35.0f, 115.0f, 3.0f, 5.5f, 0.35f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::GemCollect);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 16.0f};
                ft.text = "+" + std::to_string(ev.value) + " SUN";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 16;
                ft.maxLife = 0.75f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::MowerTriggered:
                particles_.EmitBurst(ev.pos, Palette::UI_AMBER, 16, 50.0f, 170.0f, 4.0f, 7.0f, 0.5f, ParticleShape::Square);
                AudioManager::PlaySfx(SfxType::CowBoost);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 6.0f;
                break;

            case ZombieEventType::MowerRestored: {
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 20, 45.0f, 155.0f, 4.0f, 7.5f, 0.65f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::ReviveChime);
                FloatingText ft;
                ft.pos = {LAWN_LEFT + 90.0f, LAWN_TOP + ROWS * CELL_H * 0.5f};
                ft.text = "PEMOTONG RUMPUT DIPERBAIKI!";
                ft.color = Palette::UI_GREEN;
                ft.fontSize = 20;
                ft.maxLife = 1.4f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::BossSpawned: {
                waveBannerText_ = "BOSS LEVEL 5-10: DR. ZOMBOSS MECHA MUNCUL!!";
                waveBannerTimer_ = 4.0f;
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.45f;
                shakeIntensity_ = 9.0f;
                break;
            }

            case ZombieEventType::HugeWaveStarted: {
                if (sim_.IsEndless()) {
                    waveBannerText_ = "SURVIVAL ENDLESS - GELOMBANG BENDERA " + std::to_string(ev.value) + "!!";
                } else if (ev.value >= sim_.GetTotalFlags() && sim_.GetTotalFlags() > 0) {
                    waveBannerText_ = "GELOMBANG TERAKHIR ZOMBIE!!";
                } else {
                    waveBannerText_ = "GELOMBANG BESAR BENDERA " + std::to_string(ev.value) + " MENDEKAT!";
                }
                waveBannerTimer_ = 3.2f;
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.22f;
                shakeIntensity_ = 5.0f;
                break;
            }

            case ZombieEventType::EndlessFlagCleared: {
                if (sim_.IsSurvival()) {
                    SaveManager::RecordZombieSurvivalResult(sim_.GetSurvivalId(), ev.value, false);
                }
                if (sim_.IsEndless()) {
                    manager.RecordZombieEndlessBest(ev.value);
                }
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 28, 70.0f, 220.0f, 4.5f, 9.0f, 0.8f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelClear);
                waveBannerText_ = "BENDERA " + std::to_string(ev.value) + " SELESAI! BONUS MATAHARI!";
                waveBannerTimer_ = 3.2f;
                break;
            }

            case ZombieEventType::HeroDizzy:
                AudioManager::PlaySfx(SfxType::HeroHurt);
                break;

            case ZombieEventType::HeroRecovered:
                AudioManager::PlaySfx(SfxType::ReviveChime);
                break;
        }
    }
}

void ZombieScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    (void)manager;
    constexpr int count = 3;
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + count - 1) % count;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % count;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 84.0f, 680.0f, 552.0f};
    bool clicked = false;
    for (int i = 0; i < count; ++i) {
        Rectangle btn{modal.x + 110.0f, 386.0f + i * 62.0f, modal.width - 220.0f, 50.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    bool isWin = (sim_.GetPhase() == MatchPhase::Victory);
    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (isWin) {
            if (sim_.IsAdventure()) {
                if (endSelection_ == 0) {
                    if (sim_.GetAdventureLevel() < ADVENTURE_LEVEL_COUNT) {
                        StartAdventure(sim_.GetAdventureLevel() + 1);
                    } else {
                        uiState_ = UiState::AdventureSelect;
                        menuGuard_ = 0.2f;
                    }
                } else if (endSelection_ == 1) {
                    uiState_ = UiState::AdventureSelect;
                    menuGuard_ = 0.2f;
                } else {
                    uiState_ = UiState::PvzMainMenu;
                    menuGuard_ = 0.2f;
                }
            } else {
                if (endSelection_ == 0) {
                    sim_.ContinueToEndless();
                    lastWasSurvival_ = true;
                    lastSurvivalId_ = 10;
                    resultRecorded_ = false;
                    waveBannerText_ = "LANJUT SURVIVAL ENDLESS! (+100 SUN)";
                    waveBannerTimer_ = 3.2f;
                } else if (endSelection_ == 1) {
                    uiState_ = UiState::SurvivalSelect;
                    menuGuard_ = 0.2f;
                } else {
                    uiState_ = UiState::PvzMainMenu;
                    menuGuard_ = 0.2f;
                }
            }
        } else {
            if (endSelection_ == 0) {
                StartCurrentReplay();
            } else if (endSelection_ == 1) {
                uiState_ = lastWasSurvival_ ? UiState::SurvivalSelect : UiState::AdventureSelect;
                menuGuard_ = 0.2f;
            } else {
                uiState_ = UiState::PvzMainMenu;
                menuGuard_ = 0.2f;
            }
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        uiState_ = UiState::PvzMainMenu;
        menuGuard_ = 0.2f;
    }
}

// ============================================================================
// MAIN DRAW ROUTER
// ============================================================================
void ZombieScene::Draw(const InputManager& input) const {
    if (uiState_ == UiState::PvzMainMenu) {
        DrawPvzMainMenu(input);
        return;
    }
    if (uiState_ == UiState::AdventureSelect) {
        DrawAdventureSelect(input);
        return;
    }
    if (uiState_ == UiState::SurvivalSelect) {
        DrawSurvivalSelect(input);
        return;
    }
    if (uiState_ == UiState::Almanac) {
        DrawAlmanac(input);
        return;
    }

    ClearBackground({38, 66, 46, 255});

    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.30f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    rlPushMatrix();
    rlTranslatef(shakeOffset.x, shakeOffset.y, 0.0f);
    DrawBackyard();
    DrawGraves();
    DrawTileCursors();
    DrawMowers();
    DrawPlants();
    DrawZombies();
    DrawFlameRows();
    DrawSlashArcs();
    DrawProjectiles();
    DrawHeroes();
    DrawExplosionVfxs();
    DrawFogOverlay();
    DrawBiomeAtmosphere();
    DrawSunOrbs();
    particles_.Draw();
    DrawFloatingTexts();
    rlPopMatrix();

    if (iceFlashTimer_ > 0.0f) {
        float fa = std::clamp(iceFlashTimer_ / 0.72f, 0.0f, 1.0f);
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha({148, 232, 255, 255}, fa * 0.28f));
    }

    DrawHUD(input);

    if (waveBannerTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float a = std::min(1.0f, waveBannerTimer_ * 1.4f);
        Rectangle b{SCREEN_WIDTH * 0.5f - 330.0f, LAWN_BOTTOM - 68.0f, 660.0f, 52.0f};
        DrawRectangleRounded(b, 0.30f, 8, ColorAlpha({56, 20, 24, 255}, 0.92f * a));
        DrawRectangleRoundedLinesEx(b, 0.30f, 8, 2.8f, ColorAlpha(Palette::UI_GOLD, a));
        UIHelper::DrawCenteredOutlinedText(waveBannerText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(b.y + 14.0f),
                                           20, ColorAlpha(Palette::UI_GOLD, a), ColorAlpha(Palette::INK, a), 2);
    }

    if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        DrawEndOverlay();
    }
}

// ============================================================================
// CLASSIC PVZ 1 TOMBSTONE MAIN MENU + 50-LEVEL ADVENTURE + 11 SURVIVAL + ALMANAC
// ============================================================================
void ZombieScene::DrawBiomeThumb(LawnBiome biome, Rectangle r, float time) {
    ZombieEnvArt::DrawBiomeThumb(biome, r, time);
}

void ZombieScene::DrawPvzMainMenu(const InputManager& input) const {
    // Full Illustrated Backyard + Twilight Cemetery Panorama + Wrought-Iron Fence!
    ZombieUiArt::DrawPvzMenuBackdrop(visualTime_);

    // Top-left Back to Playground button (Carved Oak Wood Style)
    Rectangle backBtn{22.0f, 20.0f, 178.0f, 44.0f};
    bool bh = input.IsMouseHovered(backBtn);
    ZombieUiArt::DrawOakWoodPlank(backBtn, 0.30f, false, bh ? Color{186, 114, 48, 255} : Color{138, 82, 42, 255});
    if (bh) DrawRectangleRoundedLinesEx(backBtn, 0.30f, 6, 2.8f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 16, WHITE, Palette::INK, 1);

    // Classic Wooden PvZ Welcome Signboard on Left with Oak Post & Parchment Stats!
    Rectangle sign{214.0f, 46.0f, 416.0f, 206.0f};
    DrawRectangleRounded({sign.x + 194.0f, sign.y + sign.height - 6.0f, 26.0f, 224.0f}, 0.2f, 4, {84, 52, 28, 255});
    DrawRectangleRoundedLinesEx({sign.x + 194.0f, sign.y + sign.height - 6.0f, 26.0f, 224.0f}, 0.2f, 4, 2.6f, Palette::INK);
    ZombieUiArt::DrawOakWoodPlank(sign, 0.16f, true, {128, 80, 44, 255});

    UIHelper::DrawCenteredOutlinedText("KEBUN ZOMBIE", static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(sign.y + 15.0f), 36, Palette::UI_GOLD, {52, 24, 10, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Edisi Klasik PvZ - Tupi (Tupai) & Rara (Kelinci)",
                                       static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(sign.y + 60.0f), 14, {255, 244, 208, 255}, Palette::INK, 1);

    // Live Progress Stats printed on Cream Garden Parchment inset!
    const auto& save = SaveManager::Get();
    int advCleared = SaveManager::CountZombieAdventureCleared();
    int survCleared = SaveManager::CountZombieSurvivalCleared();
    char prog1[80], prog2[80];
    std::snprintf(prog1, sizeof(prog1), "Petualangan: %d / 50 Level  (Aktif: %s)",
                  advCleared, GetAdventureLevelSpec(save.zombieAdventureMaxLevel).code);
    std::snprintf(prog2, sizeof(prog2), "Survival: %d / 11 Mode  |  Rekor Endless: B%d",
                  survCleared, save.stats.zombieEndlessBestFlag);

    Rectangle statCard{sign.x + 22.0f, sign.y + 96.0f, sign.width - 44.0f, 84.0f};
    ZombieUiArt::DrawParchmentPanel(statCard, {94, 58, 30, 255}, 2.4f, 0.18f);
    UIHelper::DrawCenteredOutlinedText(prog1, static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(statCard.y + 15.0f), 15, {42, 134, 48, 255}, {255, 252, 236, 255}, 1);
    UIHelper::DrawCenteredOutlinedText(prog2, static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(statCard.y + 47.0f), 14, {164, 92, 18, 255}, {255, 252, 236, 255}, 1);

    // Animated Heroes & Iconic Storybook Plants standing proudly on the lawn!
    DrawPlantArt(PlantType::Sunflower,  {250.0f, 540.0f}, 1.32f, visualTime_ * 3.0f, 1.0f);
    DrawPlantArt(PlantType::Peashooter, {560.0f, 548.0f}, 1.32f, visualTime_ * 3.4f, 1.0f);
    DrawPlantArt(PlantType::PotatoMine, {408.0f, 594.0f}, 1.08f, visualTime_ * 4.0f, 1.0f, true);

    CharacterVisualState tVS{};
    tVS.pos = {346.0f, 536.0f};
    tVS.facing = {0.7f, 0.2f};
    tVS.walkPhase = visualTime_;
    tVS.hopHeight = std::fabs(std::sin(visualTime_ * 3.2f)) * 5.0f;
    tVS.scale = 1.48f;
    tVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tVS);

    CharacterVisualState rVS{};
    rVS.pos = {468.0f, 536.0f};
    rVS.facing = {-0.7f, 0.2f};
    rVS.walkPhase = visualTime_ + 1.0f;
    rVS.hopHeight = std::fabs(std::sin(visualTime_ * 3.2f + 1.2f)) * 5.0f;
    rVS.scale = 1.48f;
    rVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, rVS);

    // Iconic Classic PvZ Mossy Granite Tombstone Monument on Right!
    Rectangle monument{676.0f, 74.0f, 544.0f, 566.0f};
    ZombieUiArt::DrawGraniteTombstoneMonument(monument, visualTime_);

    // 4 Carved Granite Tombstone Slab Buttons!
    const auto& curAdv = GetAdventureLevelSpec(save.zombieAdventureMaxLevel);
    char advSub[64];
    std::snprintf(advSub, sizeof(advSub), "LANJUT LEVEL %s (%s)  -  Total 50 Level!", curAdv.code, curAdv.worldName);
    char survSub[64];
    std::snprintf(survSub, sizeof(survSub), "11 Mode Klasik: 5 Normal, 5 Keras, & Kolam Endless (%d/11)", survCleared);

    const char* titles[4] = {
        "PETUALANGAN (ADVENTURE)",
        "SURVIVAL (11 PILIHAN)",
        "PILIH LEVEL (1-1 s/d 5-10)",
        "ALMANAK KEBUN"
    };
    const char* subs[4] = {
        advSub,
        survSub,
        "Jelajahi 5 Dunia: Siang, Malam, Kolam, Kabut & Boss Atap!",
        "Buku Kebun: 8 Tanaman, 20 PvZ Fusion, & 7 Zombie + Boss!"
    };
    const Color accents[4] = {
        {96, 208, 72, 255},
        {244, 138, 46, 255},
        {68, 188, 246, 255},
        {198, 128, 242, 255}
    };

    for (int i = 0; i < 4; ++i) {
        ZombieUiArt::DrawCarvedTombSlab(GetPvzTombBtnRect(i), i, titles[i], subs[i],
                                        accents[i], pvzMenuSel_ == i, visualTime_);
    }

    // Bottom Carved Oak Hint Strip
    DrawRectangleGradientV(0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, 42, {74, 46, 26, 250}, {48, 28, 16, 255});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 42)},
               {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 42)}, 2.6f, Palette::INK);
    UIHelper::DrawCenteredText("Atas/Bawah/Mouse: Pilih Menu  |  [X]/F/K/Enter/Klik: Masuk  |  [Bulat]/Esc: Kembali ke Taman",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawAdventureSelect(const InputManager& input) const {
    LawnBiome curBiome = static_cast<LawnBiome>(advWorldTab_);
    Color bgTop = (curBiome == LawnBiome::Night || curBiome == LawnBiome::Fog)
                      ? Color{22, 32, 58, 255}
                      : ((curBiome == LawnBiome::Roof) ? Color{96, 48, 38, 255} : Color{34, 72, 44, 255});
    Color bgBot = {24, 30, 34, 255};
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, bgTop, bgBot);

    // Subtle atmospheric fireflies / pollen motes floating in background
    for (int f = 0; f < 16; ++f) {
        float fx = std::fmod(f * 89.0f + visualTime_ * (8.0f + (f % 3) * 4.0f), static_cast<float>(SCREEN_WIDTH));
        float fy = 120.0f + static_cast<float>((f * 53) % 520) + std::sin(visualTime_ * 2.0f + f) * 12.0f;
        float glow = 0.22f + 0.20f * std::sin(visualTime_ * 3.5f + f * 1.3f);
        DrawCircleV({fx, fy}, 3.2f, ColorAlpha({255, 242, 162, 255}, glow));
    }

    // Top Navigation Bar (Carved Oak Buttons)
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    bool bh = input.IsMouseHovered(backBtn);
    ZombieUiArt::DrawOakWoodPlank(backBtn, 0.30f, false, bh ? Color{186, 114, 48, 255} : Color{138, 82, 42, 255});
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    Rectangle unlockBtn{SCREEN_WIDTH - 244.0f, 20.0f, 222.0f, 44.0f};
    ZombieUiArt::DrawOakWoodPlank(unlockBtn, 0.30f, false,
                                  advUnlockAll_ ? Color{68, 152, 62, 255} : Color{86, 66, 52, 255});
    if (advUnlockAll_) DrawRectangleRoundedLinesEx(unlockBtn, 0.30f, 6, 2.6f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText(advUnlockAll_ ? "BUKA SEMUA 50: AKTIF" : "BUKA SEMUA 50: OFF",
                                       static_cast<int>(unlockBtn.x + unlockBtn.width * 0.5f),
                                       static_cast<int>(unlockBtn.y + 12.0f), 13, WHITE, Palette::INK, 1);

    // Center Oak Header Plaque with Brass Rivets
    Rectangle hdr{258.0f, 12.0f, 764.0f, 86.0f};
    ZombieUiArt::DrawOakWoodPlank(hdr, 0.18f, true, {124, 78, 42, 255});
    UIHelper::DrawCenteredOutlinedText("PETUALANGAN KEBUN ZOMBIE - 50 LEVEL (1-1 s/d 5-10)",
                                       SCREEN_WIDTH / 2, 24, 24, Palette::UI_GOLD, Palette::INK, 2);
    char progBuf[96];
    std::snprintf(progBuf, sizeof(progBuf), "Tamat: %d / 50 Level  |  Level Terbuka: %s  |  Ganti Dunia: Q/E atau L1/R1",
                  SaveManager::CountZombieAdventureCleared(),
                  GetAdventureLevelSpec(SaveManager::Get().zombieAdventureMaxLevel).code);
    UIHelper::DrawCenteredOutlinedText(progBuf, SCREEN_WIDTH / 2, 62, 13, {255, 244, 208, 255}, Palette::INK, 1);

    // 5 Wooden Signboard Biome Tabs
    const char* tabNames[5] = {
        "1. SIANG (1-1..1-10)",
        "2. MALAM (2-1..2-10)",
        "3. KOLAM (3-1..3-10)",
        "4. KABUT (4-1..4-10)",
        "5. ATAP (5-1..5-10)"
    };
    for (int w = 0; w < 5; ++w) {
        bool active = (advWorldTab_ == w);
        Rectangle r = GetAdvWorldTabRect(w);
        Color acc = GetBiomeAccent(static_cast<LawnBiome>(w));
        ZombieUiArt::DrawOakWoodPlank(r, 0.24f, false, active ? ColorLerp({136, 86, 46, 255}, acc, 0.38f)
                                                               : Color{72, 54, 42, 255});
        if (active) DrawRectangleRoundedLinesEx(r, 0.24f, 6, 3.0f, Palette::UI_GOLD);
        // Tiny biome color gem pip on left of tab
        DrawCircleV({r.x + 15.0f, r.y + r.height * 0.5f}, 5.5f, Palette::INK);
        DrawCircleV({r.x + 15.0f, r.y + r.height * 0.5f}, 4.0f, acc);
        UIHelper::DrawCenteredOutlinedText(tabNames[w], static_cast<int>(r.x + r.width * 0.5f + 6.0f),
                                           static_cast<int>(r.y + 14.0f), 13, active ? WHITE : Color{226, 220, 206, 255},
                                           Palette::INK, active ? 2 : 1);
    }

    // 2x5 Grid of 10 Aged-Parchment Garden Postcard Level Cards!
    int maxUnlocked = SaveManager::Get().zombieAdventureMaxLevel;
    for (int i = 0; i < 10; ++i) {
        int lv = advWorldTab_ * 10 + i + 1;
        const auto& sp = GetAdventureLevelSpec(lv);
        bool unlocked = advUnlockAll_ || (lv <= maxUnlocked);
        bool cleared = SaveManager::IsZombieAdventureCleared(lv);
        bool sel = (advStageSel_ == i);

        Rectangle base = GetAdvLevelCardRect(i);
        float lift = sel ? -5.0f : 0.0f;
        Rectangle r{base.x, base.y + lift, base.width, base.height};
        Color acc = GetBiomeAccent(sp.biome);

        if (unlocked) {
            ZombieUiArt::DrawParchmentPanel(r, sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : Color{98, 66, 36, 255}),
                                            sel ? 3.8f : 2.4f, 0.12f);
        } else {
            UIHelper::DrawPanel(r, {48, 46, 52, 236}, sel ? Palette::UI_GOLD : Color{92, 92, 102, 255},
                                0.12f, sel ? 3.2f : 1.8f);
        }

        // Rich Biome Thumbnail inside photo inset
        Rectangle thumb{r.x + 10.0f, r.y + 10.0f, r.width - 20.0f, 68.0f};
        DrawBiomeThumb(sp.biome, thumb, visualTime_);
        if (!unlocked) {
            DrawRectangleRec(thumb, ColorAlpha(BLACK, 0.58f));
        }

        // Level Code Badge (e.g. "1-1" .. "5-10")
        UIHelper::DrawOutlinedText(sp.code, static_cast<int>(thumb.x + 10.0f), static_cast<int>(thumb.y + 8.0f),
                                   24, Palette::UI_GOLD, Palette::INK, 2);

        if (cleared) {
            Rectangle donePill{thumb.x + thumb.width - 78.0f, thumb.y + 8.0f, 70.0f, 22.0f};
            DrawRectangleRounded(donePill, 0.5f, 4, Palette::UI_GREEN);
            DrawRectangleRoundedLinesEx(donePill, 0.5f, 4, 1.4f, Palette::INK);
            UIHelper::DrawCenteredOutlinedText("TAMAT!", static_cast<int>(donePill.x + 35.0f),
                                               static_cast<int>(donePill.y + 4.0f), 11, WHITE, Palette::INK, 1);
        } else if (sp.isBossLevel) {
            Rectangle bossPill{thumb.x + thumb.width - 74.0f, thumb.y + 8.0f, 66.0f, 22.0f};
            DrawRectangleRounded(bossPill, 0.5f, 4, Palette::UI_RED);
            DrawRectangleRoundedLinesEx(bossPill, 0.5f, 4, 1.4f, Palette::UI_GOLD);
            UIHelper::DrawCenteredOutlinedText("BOSS!", static_cast<int>(bossPill.x + 33.0f),
                                               static_cast<int>(bossPill.y + 4.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
        } else if (!unlocked) {
            UIHelper::DrawCenteredOutlinedText("TERKUNCI", static_cast<int>(thumb.x + thumb.width * 0.5f),
                                               static_cast<int>(thumb.y + 40.0f), 13, Palette::UI_MUTED, Palette::INK, 1);
        }

        UIHelper::DrawCenteredOutlinedText(sp.subtitle, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 86.0f), 13,
                                           unlocked ? (sel ? Color{156, 72, 16, 255} : Color{56, 36, 20, 255}) : Color{186, 190, 198, 255},
                                           unlocked ? Color{255, 250, 232, 255} : Palette::INK, 1);

        char flagTxt[40];
        std::snprintf(flagTxt, sizeof(flagTxt), "%d Bendera  |  Sun Awal %d", sp.totalFlags, sp.startingSun);
        UIHelper::DrawCenteredText(flagTxt, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 114.0f), 11,
                                   unlocked ? Color{96, 68, 42, 255} : Color{162, 168, 178, 255});

        Rectangle playBtn{r.x + 16.0f, r.y + r.height - 46.0f, r.width - 32.0f, 34.0f};
        UIHelper::DrawMenuButton(playBtn, unlocked ? (sel ? "MAIN SEKARANG!" : "PILIH") : "TERKUNCI",
                                 sel && unlocked, unlocked ? acc : Color{82, 86, 98, 255}, visualTime_);
    }

    // Bottom Carved Oak Helper Strip
    DrawRectangleGradientV(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, {74, 46, 26, 250}, {48, 28, 16, 255});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 44)},
               {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 44)}, 2.6f, Palette::INK);
    UIHelper::DrawCenteredText("Panah/D-Pad/Mouse: Pilih Level (1-1..5-10)  |  Q/E / L1/R1: Ganti 5 Dunia  |  Klik 'BUKA SEMUA 50' untuk bebas pilih!",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawSurvivalSelect(const InputManager& input) const {
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {42, 54, 40, 255}, {22, 28, 32, 255});

    // Top Navigation Bar
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    bool bh = input.IsMouseHovered(backBtn);
    ZombieUiArt::DrawOakWoodPlank(backBtn, 0.30f, false, bh ? Color{186, 114, 48, 255} : Color{138, 82, 42, 255});
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    Rectangle hdr{244.0f, 12.0f, 792.0f, 84.0f};
    ZombieUiArt::DrawOakWoodPlank(hdr, 0.18f, true, {124, 78, 42, 255});
    UIHelper::DrawCenteredOutlinedText("SURVIVAL KLASIK - 11 PILIHAN MODE", SCREEN_WIDTH / 2, 22, 28,
                                       Palette::UI_GOLD, Palette::INK, 2);
    char sProg[96];
    std::snprintf(sProg, sizeof(sProg), "Selesai: %d / 11 Survival  |  5 Normal (5 Bendera)  +  5 Keras (10 Bendera)  +  Kolam Endless!",
                  SaveManager::CountZombieSurvivalCleared());
    UIHelper::DrawCenteredOutlinedText(sProg, SCREEN_WIDTH / 2, 60, 13, {255, 244, 208, 255}, Palette::INK, 1);

    // Wooden ribbon section labels
    UIHelper::DrawOutlinedText("SURVIVAL NORMAL (5 BENDERA)", 86, 108, 15, Palette::UI_GREEN, Palette::INK, 1);
    UIHelper::DrawOutlinedText("SURVIVAL KERAS / HARD (10 BENDERA + GARGANTUAR)", 86, 308, 15, {255, 146, 76, 255}, Palette::INK, 1);

    const auto& save = SaveManager::Get();

    for (int i = 0; i < SURVIVAL_MODE_COUNT; ++i) {
        const auto& sp = GetSurvivalModeSpec(i);
        bool sel = (survivalSel_ == i);
        bool cleared = SaveManager::IsZombieSurvivalCleared(i);
        int bestF = save.zombieSurvivalBestFlags[static_cast<size_t>(i)];
        if (i == 10) bestF = std::max(bestF, save.stats.zombieEndlessBestFlag);

        Rectangle base = GetSurvivalCardRect(i);
        float lift = sel ? -4.0f : 0.0f;
        Rectangle r{base.x, base.y + lift, base.width, base.height};
        Color acc = sp.isEndless ? Palette::UI_GOLD : (sp.isHard ? Color{236, 98, 48, 255} : GetBiomeAccent(sp.biome));

        if (sp.isEndless) {
            // Prestigious Gold-Trimmed Oak Plaque for #11 Pool Endless!
            ZombieUiArt::DrawOakWoodPlank(r, 0.14f, true, {118, 72, 34, 255});
            DrawRectangleRoundedLinesEx(r, 0.14f, 8, sel ? 4.0f : 2.6f, Palette::UI_GOLD);

            Rectangle thumb{r.x + 18.0f, r.y + 16.0f, 196.0f, r.height - 32.0f};
            DrawBiomeThumb(sp.biome, thumb, visualTime_);
            UIHelper::DrawTrophyIcon({thumb.x + thumb.width * 0.5f, thumb.y + 48.0f}, 1.25f, Palette::UI_GOLD);

            UIHelper::DrawOutlinedText("#11  SURVIVAL: KOLAM TANPA BATAS (ENDLESS)",
                                       static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 18.0f),
                                       23, Palette::UI_GOLD, Palette::INK, 2);
            UIHelper::DrawTextSmooth("Mode legendaris PvZ Klasik! Gelombang bendera tanpa batas, Gargantuar, +125 Sun tiap bendera, & perbaikan Pemotong Rumput!",
                                     static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 52.0f), 13, {255, 246, 218, 255});

            char recBuf[64];
            std::snprintf(recBuf, sizeof(recBuf), "REKOR TERBAIK: %d BENDERA BERTAHAN", bestF);
            UIHelper::DrawOutlinedText(recBuf, static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 82.0f),
                                       16, Palette::UI_GREEN, Palette::INK, 1);

            Rectangle goBtn{r.x + r.width - 256.0f, r.y + r.height - 54.0f, 238.0f, 40.0f};
            UIHelper::DrawMenuButton(goBtn, "MAIN ENDLESS", sel, {248, 128, 46, 255}, visualTime_);
            continue;
        }

        // Tactile Parchment Postcard Cards for the 10 Survival Modes (5 Normal + 5 Hard)
        ZombieUiArt::DrawParchmentPanel(r, sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : Color{96, 64, 34, 255}),
                                        sel ? 3.8f : 2.4f, 0.12f);

        Rectangle thumb{r.x + 10.0f, r.y + 10.0f, r.width - 20.0f, 64.0f};
        DrawBiomeThumb(sp.biome, thumb, visualTime_);

        char numBadge[12];
        std::snprintf(numBadge, sizeof(numBadge), "#%d", i + 1);
        UIHelper::DrawOutlinedText(numBadge, static_cast<int>(thumb.x + 8.0f), static_cast<int>(thumb.y + 6.0f),
                                   16, Palette::UI_GOLD, Palette::INK, 1);

        if (cleared) {
            Rectangle donePill{thumb.x + thumb.width - 74.0f, thumb.y + 6.0f, 66.0f, 20.0f};
            DrawRectangleRounded(donePill, 0.5f, 4, Palette::UI_GREEN);
            DrawRectangleRoundedLinesEx(donePill, 0.5f, 4, 1.3f, Palette::INK);
            UIHelper::DrawCenteredOutlinedText("MENANG!", static_cast<int>(donePill.x + 33.0f),
                                               static_cast<int>(donePill.y + 3.0f), 10, WHITE, Palette::INK, 1);
        } else if (sp.isHard) {
            Rectangle hPill{thumb.x + thumb.width - 66.0f, thumb.y + 6.0f, 58.0f, 20.0f};
            DrawRectangleRounded(hPill, 0.5f, 4, Palette::UI_RED);
            DrawRectangleRoundedLinesEx(hPill, 0.5f, 4, 1.3f, Palette::UI_GOLD);
            UIHelper::DrawCenteredOutlinedText("KERAS", static_cast<int>(hPill.x + 29.0f),
                                               static_cast<int>(hPill.y + 3.0f), 10, Palette::UI_GOLD, Palette::INK, 1);
        }

        UIHelper::DrawCenteredOutlinedText(sp.shortName, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 82.0f), 15,
                                           sel ? Color{156, 72, 16, 255} : Color{54, 34, 18, 255},
                                           {255, 250, 232, 255}, 1);

        char infoTxt[48];
        std::snprintf(infoTxt, sizeof(infoTxt), "%d Bendera  |  Rekor: %d/%d", sp.targetFlags, std::min(bestF, sp.targetFlags), sp.targetFlags);
        UIHelper::DrawCenteredText(infoTxt, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 106.0f), 11, {96, 68, 42, 255});

        Rectangle btn{r.x + 14.0f, r.y + r.height - 40.0f, r.width - 28.0f, 30.0f};
        UIHelper::DrawMenuButton(btn, sel ? "MULAI!" : "PILIH", sel, acc, visualTime_);
    }

    DrawRectangleGradientV(0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, 42, {74, 46, 26, 250}, {48, 28, 16, 255});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 42)},
               {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 42)}, 2.6f, Palette::INK);
    UIHelper::DrawCenteredText("Panah/D-Pad/Mouse: Pilih 1 dari 11 Survival  |  [X]/F/K/Enter/Klik: Mulai  |  [Bulat]/Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawAlmanac(const InputManager& input) const {
    // Rich Gardener's Wooden Workbench Table Backdrop!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {78, 52, 34, 255}, {44, 28, 18, 255});
    for (float wy = 80.0f; wy < SCREEN_HEIGHT; wy += 96.0f) {
        DrawLineEx({0.0f, wy}, {static_cast<float>(SCREEN_WIDTH), wy}, 2.0f, ColorAlpha({32, 18, 10, 255}, 0.45f));
    }

    // Back Button (Oak Plank)
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    bool bh = input.IsMouseHovered(backBtn);
    ZombieUiArt::DrawOakWoodPlank(backBtn, 0.30f, false, bh ? Color{186, 114, 48, 255} : Color{138, 82, 42, 255});
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    UIHelper::DrawCenteredOutlinedText("ALMANAK KEBUN ZOMBIE & FUSION", SCREEN_WIDTH / 2, 22, 30, Palette::UI_GOLD, Palette::INK, 3);

    // 3 Book Index Tabs above the Leather Journal
    Rectangle tab0{170.0f, 94.0f, 290.0f, 46.0f};
    Rectangle tab1{495.0f, 94.0f, 290.0f, 46.0f};
    Rectangle tab2{820.0f, 94.0f, 290.0f, 46.0f};
    UIHelper::DrawMenuButton(tab0, "TANAMAN DASAR (8)", almanacTab_ == 0, Palette::UI_GREEN, visualTime_);
    UIHelper::DrawMenuButton(tab1, "PVZ FUSION (29)", almanacTab_ == 1, Palette::UI_GOLD, visualTime_);
    UIHelper::DrawMenuButton(tab2, "ZOMBIE & BOSS (7)", almanacTab_ == 2, Palette::UI_RED, visualTime_);

    // Open Leather-Bound Gardener's Field Journal with Cream Parchment Pages & Red Silk Ribbon!
    Rectangle book{32.0f, 144.0f, SCREEN_WIDTH - 64.0f, 526.0f};
    float spineX = 588.0f;
    ZombieUiArt::DrawAlmanacLeatherBook(book, spineX, visualTime_);

    auto getTierColor = [](FusionTier tier) -> Color {
        switch (tier) {
            case FusionTier::Super:    return {216, 46, 66, 255};
            case FusionTier::Upgraded: return {28, 138, 198, 255};
            case FusionTier::Common:   return {184, 126, 24, 255};
            default:                   return {136, 104, 68, 255};
        }
    };
    auto getTierLabel = [](FusionTier tier) -> const char* {
        switch (tier) {
            case FusionTier::Super:    return "SUPER FUSION (TIER 3)";
            case FusionTier::Upgraded: return "UPGRADED FUSION (TIER 2)";
            case FusionTier::Common:   return "COMMON FUSION (TIER 1)";
            default:                   return "TANAMAN DASAR";
        }
    };

    // Left Parchment Page: Cards Grid (exact hitboxes preserved!)
    int maxItems = (almanacTab_ == 0) ? PLANT_COUNT
                 : ((almanacTab_ == 1) ? (TOTAL_PLANT_TYPES - PLANT_COUNT) : ZOMBIE_TYPE_COUNT);
    int cols = (almanacTab_ == 1) ? 5 : 2;
    for (int i = 0; i < maxItems; ++i) {
        int col = i % cols;
        int row = i / cols;
        Rectangle card = (almanacTab_ == 1)
            ? Rectangle{52.0f + col * 104.0f, 158.0f + row * 82.0f, 98.0f, 76.0f}
            : Rectangle{72.0f + col * 244.0f, 162.0f + row * 124.0f, 228.0f, 112.0f};
        bool sel = (almanacSel_ == i);
        Color cardBorder = {152, 122, 84, 255};
        if (almanacTab_ == 1) {
            const auto& fsp = GetPlantSpec(static_cast<PlantType>(PLANT_COUNT + i));
            cardBorder = getTierColor(fsp.tier);
        }
        Color cardBg = sel ? Color{254, 246, 212, 255} : Color{234, 222, 190, 255};
        DrawRectangleRounded({card.x + 1.5f, card.y + 2.0f, card.width, card.height}, 0.14f, 6, ColorAlpha(Palette::INK, 0.18f));
        DrawRectangleRounded(card, 0.14f, 6, cardBg);
        DrawRectangleRoundedLinesEx(card, 0.14f, 6, sel ? 3.4f : 1.8f, sel ? Color{216, 138, 24, 255} : cardBorder);

        if (almanacTab_ == 0) {
            const auto& sp = GetPlantSpec(static_cast<PlantType>(i));
            DrawPlantArt(sp.type, {card.x + 48.0f, card.y + 56.0f}, 0.85f, visualTime_ * 2.8f + i, 1.0f, true);
            UIHelper::DrawTextSmooth(sp.shortName, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 24.0f),
                                     16, sel ? Color{154, 72, 16, 255} : Color{52, 34, 18, 255});
            char cBuf[24];
            std::snprintf(cBuf, sizeof(cBuf), "%d SUN", sp.sunCost);
            UIHelper::DrawTextSmooth(cBuf, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 56.0f), 14, {178, 108, 16, 255});
        } else if (almanacTab_ == 1) {
            const auto& sp = GetPlantSpec(static_cast<PlantType>(PLANT_COUNT + i));
            DrawPlantArt(sp.type, {card.x + card.width * 0.5f, card.y + 32.0f}, 0.56f, visualTime_ * 2.8f + i, 1.0f, true);
            UIHelper::DrawCenteredText(sp.shortName, static_cast<int>(card.x + card.width * 0.5f),
                                       static_cast<int>(card.y + 57.0f), 10, sel ? Color{154, 72, 16, 255} : Color{52, 34, 18, 255});
            if (sp.tier == FusionTier::Super || sp.tier == FusionTier::Upgraded) {
                DrawCircleV({card.x + card.width - 8.5f, card.y + 8.5f}, 4.0f, getTierColor(sp.tier));
            }
        } else {
            const auto& zs = GetZombieInfoSpec(static_cast<ZombieType>(i));
            DrawZombiePreviewArt(zs.type, {card.x + 44.0f, card.y + 62.0f}, 0.70f, visualTime_ * 3.0f + i);
            UIHelper::DrawTextSmooth(zs.name, static_cast<int>(card.x + 84.0f), static_cast<int>(card.y + 24.0f),
                                     13, sel ? Color{154, 72, 16, 255} : Color{52, 34, 18, 255});
            char hBuf[24];
            std::snprintf(hBuf, sizeof(hBuf), "HP: %.0f", zs.baseHp);
            UIHelper::DrawTextSmooth(hBuf, static_cast<int>(card.x + 84.0f), static_cast<int>(card.y + 56.0f), 13, {178, 42, 46, 255});
        }
    }

    // Right Parchment Page: Polaroid Garden Snapshot + Clean Ink Stat Table!
    Rectangle det{608.0f, 164.0f, 608.0f, 480.0f};
    Rectangle stageBox{det.x + 36.0f, det.y + 22.0f, det.width - 72.0f, 198.0f};
    LawnBiome photoBiome = (almanacTab_ == 2) ? LawnBiome::Night
                         : ((almanacTab_ == 1) ? LawnBiome::Pool : LawnBiome::Day);
    ZombieUiArt::DrawPolaroidFrame(stageBox, photoBiome, visualTime_);

    if (almanacTab_ == 0 || almanacTab_ == 1) {
        int pIdx = (almanacTab_ == 1) ? (PLANT_COUNT + almanacSel_) : almanacSel_;
        const auto& sp = GetPlantSpec(static_cast<PlantType>(pIdx));
        DrawPlantArt(sp.type, {stageBox.x + stageBox.width * 0.5f, stageBox.y + 116.0f}, 1.95f, visualTime_ * 3.0f, 1.0f, true);

        if (sp.isFusion) {
            Color tc = getTierColor(sp.tier);
            Rectangle tPill{stageBox.x + 12.0f, stageBox.y + 10.0f, 216.0f, 26.0f};
            DrawRectangleRounded(tPill, 0.45f, 6, ColorAlpha({24, 28, 38, 255}, 0.90f));
            DrawRectangleRoundedLinesEx(tPill, 0.45f, 6, 2.0f, tc);
            UIHelper::DrawCenteredOutlinedText(getTierLabel(sp.tier), static_cast<int>(tPill.x + tPill.width * 0.5f),
                                               static_cast<int>(tPill.y + 6.0f), 12, WHITE, Palette::INK, 1);
        }

        UIHelper::DrawCenteredOutlinedText(sp.name, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 252.0f), 26, {122, 58, 18, 255}, {255, 250, 232, 255}, 1);
        UIHelper::DrawCenteredText(sp.desc, static_cast<int>(det.x + det.width * 0.5f),
                                   static_cast<int>(det.y + 292.0f), 13, {58, 40, 24, 255});

        // Clean Ruled Ink Stat Table on Parchment!
        Rectangle tbl{det.x + 36.0f, det.y + 328.0f, det.width - 72.0f, 124.0f};
        DrawRectangleRounded(tbl, 0.10f, 6, ColorAlpha({224, 208, 172, 255}, 0.58f));
        DrawRectangleRoundedLinesEx(tbl, 0.10f, 6, 1.8f, {136, 106, 68, 255});
        DrawLineEx({tbl.x + 10.0f, tbl.y + 42.0f}, {tbl.x + tbl.width - 10.0f, tbl.y + 42.0f}, 1.3f, ColorAlpha({136, 106, 68, 255}, 0.65f));
        DrawLineEx({tbl.x + 10.0f, tbl.y + 84.0f}, {tbl.x + tbl.width - 10.0f, tbl.y + 84.0f}, 1.3f, ColorAlpha({136, 106, 68, 255}, 0.65f));

        char row1[96];
        std::snprintf(row1, sizeof(row1), "Biaya Dasar: %d Sun     |     Ketahanan HP: %.0f", sp.sunCost, sp.maxHp);
        UIHelper::DrawCenteredText(row1, static_cast<int>(tbl.x + tbl.width * 0.5f),
                                   static_cast<int>(tbl.y + 13.0f), 15, {42, 118, 42, 255});

        if (sp.isFusion && sp.recipe[0] != '\0') {
            std::string rTxt = std::string("RESEP FUSION: ") + sp.recipe;
            UIHelper::DrawCenteredText(rTxt.c_str(), static_cast<int>(tbl.x + tbl.width * 0.5f),
                                       static_cast<int>(tbl.y + 55.0f), 14, {168, 86, 16, 255});
            UIHelper::DrawCenteredText("Tanam di atasnya atau Angkat (R / I / Segitiga) lalu gabung!",
                                       static_cast<int>(tbl.x + tbl.width * 0.5f), static_cast<int>(tbl.y + 96.0f),
                                       12, {78, 56, 36, 255});
        } else {
            UIHelper::DrawCenteredText("Tipe: Tanaman Dasar Murni (Bisa digabung ke 29 PvZ Fusion!)",
                                       static_cast<int>(tbl.x + tbl.width * 0.5f), static_cast<int>(tbl.y + 55.0f),
                                       13, {86, 60, 34, 255});
            UIHelper::DrawCenteredText("Tekan Q/E atau L1/R1 saat bermain untuk memilih kartu bibit.",
                                       static_cast<int>(tbl.x + tbl.width * 0.5f), static_cast<int>(tbl.y + 96.0f),
                                       12, {78, 56, 36, 255});
        }
    } else {
        const auto& zs = GetZombieInfoSpec(static_cast<ZombieType>(almanacSel_));
        DrawZombiePreviewArt(zs.type, {stageBox.x + stageBox.width * 0.5f, stageBox.y + 120.0f}, 1.42f, visualTime_ * 3.0f);
        UIHelper::DrawCenteredOutlinedText(zs.name, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 252.0f), 28, {136, 34, 38, 255}, {255, 250, 232, 255}, 1);
        UIHelper::DrawCenteredText(zs.desc, static_cast<int>(det.x + det.width * 0.5f),
                                   static_cast<int>(det.y + 296.0f), 14, {58, 40, 24, 255});

        Rectangle tbl{det.x + 36.0f, det.y + 336.0f, det.width - 72.0f, 108.0f};
        DrawRectangleRounded(tbl, 0.10f, 6, ColorAlpha({224, 208, 172, 255}, 0.58f));
        DrawRectangleRoundedLinesEx(tbl, 0.10f, 6, 1.8f, {136, 106, 68, 255});
        DrawLineEx({tbl.x + 10.0f, tbl.y + 54.0f}, {tbl.x + tbl.width - 10.0f, tbl.y + 54.0f}, 1.3f, ColorAlpha({136, 106, 68, 255}, 0.65f));

        char stBuf[96];
        std::snprintf(stBuf, sizeof(stBuf), "Ketahanan HP: %.0f     |     Kecepatan: %.0f px/s", zs.baseHp, zs.baseSpeed);
        UIHelper::DrawCenteredText(stBuf, static_cast<int>(tbl.x + tbl.width * 0.5f),
                                   static_cast<int>(tbl.y + 18.0f), 15, {164, 46, 38, 255});
        UIHelper::DrawCenteredText("Catatan Lapangan: Waspadai serangan jarak dekat, bantu dengan Tupi & Rara!",
                                   static_cast<int>(tbl.x + tbl.width * 0.5f),
                                   static_cast<int>(tbl.y + 72.0f), 12, {78, 56, 36, 255});
    }

    // Bottom Helper Strip
    DrawRectangleGradientV(0, SCREEN_HEIGHT - 40, SCREEN_WIDTH, 40, {56, 36, 22, 250}, {34, 20, 12, 255});
    UIHelper::DrawCenteredText("Panah/Mouse: Lihat Entri Almanak  |  Klik Tab di Atas: Ganti Kategori  |  Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 27, 13, Palette::UI_GOLD);
}

// ============================================================================
// 5-BIOME BACKYARD & ENTITY RENDERING
// ============================================================================
void ZombieScene::DrawBackyard() const {
    ZombieEnvArt::DrawBackyard(sim_, visualTime_);
}

void ZombieScene::DrawGraves() const {
    ZombieEnvArt::DrawGraves(sim_.GetGraves(), sim_.GetBiome(), visualTime_);
}

void ZombieScene::DrawTileCursors() const {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& h = sim_.GetHero(static_cast<PlayerId>(i));
        if (h.dizzyTimer > 0.0f) continue;

        Rectangle cell{
            LAWN_LEFT + h.hoverCol * CELL_W + 4.0f,
            LAWN_TOP + h.hoverRow * CELL_H + 4.0f,
            CELL_W - 8.0f,
            CELL_H - 8.0f
        };
        Color teamCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        PlantType incoming = h.carryingPlant ? h.carriedType : static_cast<PlantType>(h.selectedPlant);
        bool blockedGrave = sim_.HasGraveAt(h.hoverRow, h.hoverCol);
        const PlantEntity* existing = sim_.GetPlantAt(h.hoverRow, h.hoverCol);
        bool isPoolBonus = sim_.IsPoolTile(h.hoverRow, h.hoverCol);

        PlantType fusedResult = PlantType::TwinSunflower;
        bool canFuse = !blockedGrave && sim_.CanFuseAt(incoming, h.hoverRow, h.hoverCol, &fusedResult);
        bool seedReady = h.carryingPlant || (h.seedCooldowns[static_cast<size_t>(h.selectedPlant)] <= 0.0f);
        int neededSun = h.carryingPlant ? 0 : (canFuse ? GetPlantSpec(incoming).sunCost : sim_.GetEffectivePlantCost(incoming, h.hoverRow, h.hoverCol));
        bool canAfford = (!blockedGrave && seedReady && sim_.GetSun() >= neededSun);

        const char* actionBadge = nullptr;
        if (!blockedGrave) {
            if (canFuse && canAfford) {
                actionBadge = "FUSION!";
            } else if (h.carryingPlant && existing == nullptr) {
                actionBadge = "TARUH";
            }
        }

        ZombieEnvArt::DrawTileCursorFrame(cell, teamCol, canAfford, blockedGrave, isPoolBonus && existing == nullptr && !h.carryingPlant,
                                          i == 0, visualTime_, actionBadge);

        if (!blockedGrave && canAfford) {
            Vector2 c = ZombieSimulation::GetCellCenter(h.hoverRow, h.hoverCol);
            if (canFuse) {
                DrawCircleV(c, 26.0f, ColorAlpha(Palette::UI_GOLD, 0.28f));
                const auto& fSpec = GetPlantSpec(fusedResult);
                char fuseLbl[64];
                std::snprintf(fuseLbl, sizeof(fuseLbl), "[F] FUSION -> %s!", fSpec.shortName);
                int tw = MeasureText(fuseLbl, 12);
                float pillW = std::max(122.0f, static_cast<float>(tw) + 18.0f);
                Rectangle pill{c.x - pillW * 0.5f, cell.y - 22.0f, pillW, 20.0f};
                DrawRectangleRounded(pill, 0.45f, 6, ColorAlpha({32, 22, 12, 255}, 0.92f));
                DrawRectangleRoundedLinesEx(pill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
                UIHelper::DrawCenteredText(fuseLbl, static_cast<int>(c.x), static_cast<int>(pill.y + 4.0f), 12, Palette::UI_GOLD);
            } else if (existing == nullptr) {
                DrawCircleV(c, 22.0f, ColorAlpha(GetPlantSpec(incoming).accentColor, 0.20f));
                DrawPlantArt(incoming, c, 0.65f, visualTime_ * 2.5f, 1.0f, true);
            }
        }
    }
}

void ZombieScene::DrawMowers() const {
    ZombieEnvArt::DrawMowers(sim_, visualTime_);
}

void ZombieScene::DrawPlantArt(PlantType type, Vector2 c, float s, float animPhase, float hpRatio, bool armed) {
    ZombiePlantArt::PlantRenderParams pr{};
    pr.type = type;
    pr.center = c;
    pr.scale = s;
    pr.animPhase = animPhase;
    pr.hpRatio = hpRatio;
    pr.armed = armed;
    pr.blinkSeed = static_cast<float>(static_cast<int>(type)) * 1.47f;
    pr.isPreview = true;
    ZombiePlantArt::DrawPlant(pr);
}

void ZombieScene::DrawPlants() const {
    for (const auto& pl : sim_.GetPlants()) {
        Vector2 c = ZombieSimulation::GetCellCenter(pl.row, pl.col);
        bool isRolling = (pl.type == PlantType::GiantWallNut && pl.rollingX > 0.0f);
        if (isRolling) {
            c.x = pl.rollingX;
            ZombiePlantArt::DrawPlantShadow(c, 1.25f);
        } else if (pl.onLilyPad) {
            ZombiePlantArt::DrawLilyPad(c, 1.0f, visualTime_, pl.blinkSeed);
            c.y += std::sin(visualTime_ * 2.4f + pl.blinkSeed) * 1.6f - 2.0f;
        } else if (pl.onFlowerPot) {
            ZombiePlantArt::DrawFlowerPot(c, 1.0f);
            c.y -= 5.0f;
        } else {
            ZombiePlantArt::DrawPlantShadow(c, 1.0f);
        }

        // Subtle tier-colored PvZ Fusion halo glow underneath Fusion hybrid plants!
        const auto& pSpec = GetPlantSpec(pl.type);
        if (pSpec.isFusion) {
            float glow = 0.22f + 0.12f * std::sin(visualTime_ * 4.5f + pl.id);
            Color auraCol = (pSpec.tier == FusionTier::Super) ? Color{255, 76, 98, 255}
                          : ((pSpec.tier == FusionTier::Upgraded) ? Color{96, 224, 255, 255} : Palette::UI_GOLD);
            DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y + 2.0f),
                               (pSpec.tier == FusionTier::Super) ? 42.0f : 36.0f,
                               ColorAlpha(auraCol, glow), ColorAlpha(auraCol, 0.0f));
        }

        float hpRatio = std::clamp(pl.hp / std::max(1.0f, pl.maxHp), 0.0f, 1.0f);
        ZombiePlantArt::PlantRenderParams pr{};
        pr.type = pl.type;
        pr.center = c;
        pr.scale = 1.0f;
        pr.animPhase = pl.animPhase;
        pr.hpRatio = hpRatio;
        pr.armed = pl.armed;
        pr.recoil = std::clamp(pl.shootRecoilTimer / 0.26f, 0.0f, 1.0f);
        pr.spawnPop = std::clamp(pl.spawnPopTimer / 0.34f, 0.0f, 1.0f);
        pr.sunGlow = pl.sunChargeGlow;
        pr.hurtFlash = pl.hurtFlash;
        pr.blinkSeed = pl.blinkSeed;
        pr.isChewing = (pl.chewTimer > 0.0f);
        pr.isPreview = false;
        ZombiePlantArt::DrawPlant(pr);

        if (!isRolling && pl.hp < pl.maxHp && pl.type != PlantType::CherryBomb &&
            pl.type != PlantType::Jalapeno && pl.type != PlantType::IceShroom) {
            Vector2 barBase = ZombieSimulation::GetCellCenter(pl.row, pl.col);
            Rectangle hpBg{barBase.x - 24.0f, barBase.y + 32.0f, 48.0f, 6.0f};
            DrawRectangleRounded(hpBg, 0.5f, 4, Palette::INK);
            DrawRectangleRounded({hpBg.x + 1.0f, hpBg.y + 1.0f, (hpBg.width - 2.0f) * hpRatio, hpBg.height - 2.0f},
                                 0.5f, 4, (hpRatio > 0.4f) ? Palette::UI_GREEN : Palette::UI_RED);
        }
    }
}

void ZombieScene::DrawZombiePreviewArt(ZombieType type, Vector2 center, float scale, float animPhase) {
    ZombieEnemyArt::DrawZombiePreview(type, center, scale, animPhase);
}

void ZombieScene::DrawZombies() const {
    for (int r = 0; r < ROWS; ++r) {
        for (const auto& z : sim_.GetZombies()) {
            if (z.row == r) DrawZombie(z);
        }
    }
}

void ZombieScene::DrawZombie(const ZombieEntity& z) const {
    ZombieEnemyArt::DrawZombie(z, visualTime_, true);
}

namespace {
inline void DrawVfxTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) DrawTriangle(a, c, b, col);
    else DrawTriangle(a, b, c, col);
}
} // namespace

void ZombieScene::DrawFlameRows() const {
    for (const auto& fr : sim_.GetFlameRows()) {
        float a = std::clamp(fr.life / std::max(0.01f, fr.maxLife), 0.0f, 1.0f);
        float y = LAWN_TOP + fr.row * CELL_H;
        float cy = y + CELL_H * 0.5f;
        float rowW = COLS * CELL_W;

        // Warm outer fire glow bed across entire lane
        DrawRectangleGradientV(static_cast<int>(LAWN_LEFT), static_cast<int>(y + 4.0f),
                               static_cast<int>(rowW), static_cast<int>(CELL_H - 8.0f),
                               ColorAlpha({255, 64, 24, 255}, 0.42f * a),
                               ColorAlpha({224, 38, 18, 255}, 0.68f * a));

        // 3-Layer Waving Organic Cartoon Flame Tongues (Crimson -> Orange -> Bright Yellow Core)!
        int tongues = 22;
        float step = rowW / static_cast<float>(tongues);
        for (int i = 0; i < tongues; ++i) {
            float fx = LAWN_LEFT + (i + 0.5f) * step;
            float wave1 = std::sin(visualTime_ * 18.0f + i * 1.15f) * 10.0f;
            float wave2 = std::cos(visualTime_ * 14.0f + i * 0.85f) * 7.0f;
            float hOuter = (42.0f + std::fabs(wave1) * 1.6f) * a;
            float hMid   = (30.0f + std::fabs(wave2) * 1.4f) * a;
            float hCore  = (18.0f + std::fabs(wave1) * 0.9f) * a;

            // Outer crimson flame tongue
            DrawVfxTri({fx - step * 0.72f, y + CELL_H - 8.0f},
                       {fx + step * 0.72f, y + CELL_H - 8.0f},
                       {fx + wave1 * 0.45f, y + CELL_H - 12.0f - hOuter},
                       ColorAlpha({236, 48, 26, 255}, 0.88f * a));
            // Mid vivid orange tongue
            DrawVfxTri({fx - step * 0.52f, y + CELL_H - 10.0f},
                       {fx + step * 0.52f, y + CELL_H - 10.0f},
                       {fx - wave2 * 0.4f, y + CELL_H - 14.0f - hMid},
                       ColorAlpha({255, 134, 28, 255}, 0.92f * a));
            // Inner bright yellow-white roaring core
            DrawVfxTri({fx - step * 0.30f, y + CELL_H - 12.0f},
                       {fx + step * 0.30f, y + CELL_H - 12.0f},
                       {fx + wave1 * 0.25f, y + CELL_H - 16.0f - hCore},
                       ColorAlpha({255, 242, 138, 255}, 0.96f * a));

            // Floating ember sparks rising above flames
            if (i % 2 == 0) {
                float sparkY = cy - 16.0f - std::fmod(visualTime_ * 95.0f + i * 17.0f, 38.0f);
                DrawCircleV({fx + wave2, sparkY}, 3.0f * a, ColorAlpha({255, 232, 92, 255}, 0.88f * a));
            }
        }
    }
}

void ZombieScene::DrawExplosionVfxs() const {
    for (const auto& ex : explosions_) {
        float norm = std::clamp(ex.life / std::max(0.01f, ex.maxLife), 0.0f, 1.0f);
        float prog = 1.0f - norm; // 0 -> 1 expansion
        float alpha = std::clamp(norm * 1.45f, 0.0f, 1.0f);
        float popScale = (prog < 0.18f) ? (0.55f + (prog / 0.18f) * 0.62f)
                                        : (1.17f - (prog - 0.18f) * 0.22f);

        // 1) Expanding fiery red-gold or earthy-cream shockwave ring!
        float ringR = (26.0f + prog * 110.0f);
        Color ringCol = ex.isPotato ? Color{248, 194, 86, 255} : Color{255, 78, 42, 255};
        DrawRing(ex.pos, std::max(1.0f, ringR - 10.0f * norm), ringR, 0.0f, 360.0f, 28, ColorAlpha(ringCol, 0.55f * alpha));

        // 2) Billowing Cartoon Smoke Cloud Puff Ring (8 puffy shaded clouds!)
        Color puffDark = ex.isPotato ? Color{154, 112, 68, 255} : Color{186, 86, 54, 255};
        Color puffLit  = ex.isPotato ? Color{252, 240, 206, 255} : Color{255, 224, 168, 255};
        for (int i = 0; i < 8; ++i) {
            float ang = i * (2.0f * PI / 8.0f) + prog * 0.4f;
            float dist = (22.0f + prog * 54.0f);
            float rad = (24.0f + (i % 2) * 7.0f) * (0.75f + 0.35f * norm);
            Vector2 cp{ex.pos.x + std::cos(ang) * dist, ex.pos.y + std::sin(ang) * dist * 0.85f};
            DrawCircleV(cp, rad + 2.6f, ColorAlpha(Palette::INK, 0.72f * alpha));
            DrawCircleV(cp, rad, ColorAlpha(puffDark, 0.84f * alpha));
            DrawCircleV({cp.x - rad * 0.18f, cp.y - rad * 0.20f}, rad * 0.72f, ColorAlpha(puffLit, 0.86f * alpha));
        }

        // 3) Iconic Jagged Comic Starburst Badge + Bold Callout ("KABOOM!!" / "SPUDOW!!")
        Color burstOuter = ex.isPotato ? Color{246, 164, 42, 255} : Color{236, 46, 38, 255};
        Color burstInner = ex.isPotato ? Color{255, 242, 164, 255} : Color{255, 228, 78, 255};
        UIHelper::DrawComicStarburst(ex.pos, 32.0f * popScale, 56.0f * popScale, 12, prog * 28.0f,
                                     ColorAlpha(burstOuter, alpha), ColorAlpha(Palette::INK, alpha));
        UIHelper::DrawComicStarburst(ex.pos, 22.0f * popScale, 40.0f * popScale, 12, prog * 28.0f + 12.0f,
                                     ColorAlpha(burstInner, alpha), ColorAlpha(Palette::INK, alpha * 0.45f));

        const char* callout = ex.isPotato ? "SPUDOW!!" : "KABOOM!!";
        int fontSize = static_cast<int>(26.0f * popScale);
        UIHelper::DrawCenteredOutlinedText(callout, static_cast<int>(ex.pos.x),
                                           static_cast<int>(ex.pos.y - fontSize * 0.5f),
                                           fontSize, ColorAlpha(WHITE, alpha),
                                           ColorAlpha(ex.isPotato ? Color{112, 54, 18, 255} : Color{138, 18, 22, 255}, alpha), 3);
    }
}

void ZombieScene::DrawFogOverlay() const {
    if (!sim_.HasFog() || sim_.GetFogClearTimer() > 0.0f) return;

    // 3-Layer Organic Rolling Fog Banks over columns 5..8 — parting warmly around Tupi & Rara's glowing lanterns!
    const Vector2 h1 = sim_.GetHero(PlayerId::Tupi).pos;
    const Vector2 h2 = sim_.GetHero(PlayerId::Rara).pos;

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 5; c < COLS; ++c) {
            Vector2 p = ZombieSimulation::GetCellCenter(r, c);
            float d1 = std::sqrt((p.x - h1.x) * (p.x - h1.x) + (p.y - h1.y) * (p.y - h1.y));
            float d2 = std::sqrt((p.x - h2.x) * (p.x - h2.x) + (p.y - h2.y) * (p.y - h2.y));
            float minD = std::min(d1, d2);
            float fogAlpha = std::clamp((minD - 102.0f) / 138.0f, 0.0f, 0.90f);
            if (fogAlpha <= 0.02f) continue;

            float drift1 = std::sin(visualTime_ * 1.1f + r * 1.4f + c * 0.8f) * 18.0f;
            float drift2 = std::cos(visualTime_ * 0.85f + r * 0.9f + c * 1.2f) * 14.0f;
            float drift3 = std::sin(visualTime_ * 1.55f + r * 2.1f - c * 0.6f) * 11.0f;

            // Layer 1: Deep misty teal base cloud
            float jx = std::sin(r * 3.1f + c * 2.3f) * 20.0f;
            float jy = std::cos(r * 2.7f - c * 1.9f) * 16.0f;
            DrawCircleGradient(static_cast<int>(p.x + jx + drift1), static_cast<int>(p.y + jy + 8.0f), 112.0f,
                               ColorAlpha({146, 186, 198, 255}, fogAlpha * 0.84f),
                               ColorAlpha({146, 186, 198, 255}, 0.0f));
            // Layer 2: Billowy silver-blue rolling cloud lobe
            DrawCircleGradient(static_cast<int>(p.x - jx * 0.6f - drift2 * 0.8f), static_cast<int>(p.y - 12.0f + drift3 * 0.5f), 94.0f,
                               ColorAlpha({194, 224, 232, 255}, fogAlpha * 0.78f),
                               ColorAlpha({194, 224, 232, 255}, 0.0f));
            // Layer 3: Soft feathered curling mist highlight (zero hard edges!)
            DrawCircleGradient(static_cast<int>(p.x + drift3 * 1.2f - jy * 0.5f), static_cast<int>(p.y + 18.0f + jx * 0.4f), 74.0f,
                               ColorAlpha({224, 244, 248, 255}, fogAlpha * 0.46f),
                               ColorAlpha({224, 244, 248, 255}, 0.0f));
        }
    }
}

void ZombieScene::DrawBiomeAtmosphere() const {
    LawnBiome biome = sim_.GetBiome();
    bool isNight = sim_.IsNightAtmosphere();

    if (biome == LawnBiome::Day) {
        // Warm diagonal afternoon sunlight shafts (god rays) & drifting golden pollen motes!
        for (int i = 0; i < 3; ++i) {
            float sway = std::sin(visualTime_ * 0.55f + i * 1.7f) * 18.0f;
            float topX = 240.0f + i * 285.0f + sway;
            float rayW = 78.0f + (i % 2) * 24.0f;
            Color rayCol = ColorAlpha({255, 246, 182, 255}, 0.085f);
            DrawVfxTri({topX, LAWN_TOP}, {topX + rayW, LAWN_TOP}, {topX + 145.0f, LAWN_BOTTOM}, rayCol);
            DrawVfxTri({topX + rayW, LAWN_TOP}, {topX + rayW + 145.0f, LAWN_BOTTOM}, {topX + 145.0f, LAWN_BOTTOM}, rayCol);
        }
        // Gentle golden pollen motes floating lazily across sunny yard
        for (int p = 0; p < 14; ++p) {
            float px = LAWN_LEFT + std::fmod(p * 79.0f + visualTime_ * (14.0f + (p % 3) * 5.0f), COLS * CELL_W);
            float py = LAWN_TOP + 22.0f + static_cast<float>((p * 47) % static_cast<int>(ROWS * CELL_H - 44.0f))
                     + std::sin(visualTime_ * 1.8f + p) * 10.0f;
            float a = 0.35f + 0.30f * std::sin(visualTime_ * 3.0f + p * 1.4f);
            DrawCircleV({px, py}, 2.4f, ColorAlpha({255, 246, 172, 255}, a));
        }
    } else if (biome == LawnBiome::Roof && !isNight) {
        // Warm golden sunset cloud wisps drifting over Sunset Roof (5-1..5-9)!
        for (int c = 0; c < 3; ++c) {
            float cx = LAWN_LEFT + std::fmod(c * 320.0f + visualTime_ * (12.0f + c * 3.0f), COLS * CELL_W + 160.0f) - 80.0f;
            float cy = LAWN_TOP + 45.0f + c * 145.0f;
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 95.0f, 18.0f, ColorAlpha({255, 212, 134, 255}, 0.09f));
        }
    } else if (biome == LawnBiome::Roof && isNight) {
        // Boss 5-10 Stormy Night Roof: subtle slanted drizzle streaks + rare distant lightning shimmer!
        for (int d = 0; d < 22; ++d) {
            float rx = LAWN_LEFT + std::fmod(d * 67.0f - visualTime_ * 140.0f + 900.0f, COLS * CELL_W);
            float ry = LAWN_TOP + std::fmod(d * 53.0f + visualTime_ * 360.0f, ROWS * CELL_H);
            DrawLineEx({rx, ry}, {rx - 5.0f, ry + 13.0f}, 1.3f, ColorAlpha({186, 214, 248, 255}, 0.24f));
        }
        float flashPulse = std::fmod(visualTime_, 6.8f);
        if (flashPulse < 0.14f) {
            float flA = (1.0f - flashPulse / 0.14f) * 0.16f;
            DrawRectangle(static_cast<int>(LAWN_LEFT), static_cast<int>(LAWN_TOP),
                          static_cast<int>(COLS * CELL_W), static_cast<int>(ROWS * CELL_H),
                          ColorAlpha({216, 232, 255, 255}, flA));
        }
    } else if (isNight) {
        // Night / Pool / Fog: Soft cool moonlight sheen + warm glowing fireflies drifting over the lawn!
        for (int i = 0; i < 2; ++i) {
            float topX = 320.0f + i * 380.0f + std::sin(visualTime_ * 0.4f + i) * 14.0f;
            Color moonCol = ColorAlpha({156, 206, 255, 255}, 0.055f);
            DrawVfxTri({topX, LAWN_TOP}, {topX + 96.0f, LAWN_TOP}, {topX + 120.0f, LAWN_BOTTOM}, moonCol);
            DrawVfxTri({topX + 96.0f, LAWN_TOP}, {topX + 216.0f, LAWN_BOTTOM}, {topX + 120.0f, LAWN_BOTTOM}, moonCol);
        }
    }
}

void ZombieScene::DrawSlashArcs() const {
    for (const auto& sl : sim_.GetSlashArcs()) {
        float t = std::clamp(sl.life / std::max(0.01f, sl.maxLife), 0.0f, 1.0f);
        float sDeg = (sl.angle - 1.15f) * RAD2DEG;
        float eDeg = (sl.angle + 1.15f) * RAD2DEG;
        // Layered comic crescent slash: soft outer trail -> vivid mid arc -> crisp white specular blade edge!
        DrawRing(sl.pos, sl.radius * 0.42f, sl.radius + 4.0f, sDeg, eDeg, 20, ColorAlpha(sl.color, 0.34f * t));
        DrawRing(sl.pos, sl.radius * 0.64f, sl.radius, sDeg, eDeg, 20, ColorAlpha(sl.color, 0.68f * t));
        DrawRing(sl.pos, sl.radius * 0.84f, sl.radius + 1.0f, sDeg, eDeg, 20, ColorAlpha(WHITE, 0.88f * t));
        // Sparkling comic dust/star dots along the swing edge
        for (int k = 0; k < 3; ++k) {
            float ang = sl.angle - 0.8f + k * 0.8f;
            Vector2 sp{sl.pos.x + std::cos(ang) * (sl.radius + 6.0f), sl.pos.y + std::sin(ang) * (sl.radius + 6.0f)};
            DrawCircleV(sp, 3.2f * t, ColorAlpha({255, 246, 178, 255}, 0.85f * t));
        }
    }
}

void ZombieScene::DrawProjectiles() const {
    for (const auto& p : sim_.GetProjectiles()) {
        switch (p.kind) {
            case ProjKind::Pea: {
                // Soft emerald motion wake tail + 3D cel-shaded glossy pea!
                DrawVfxTri({p.pos.x - p.radius - 16.0f, p.pos.y},
                           {p.pos.x - 1.0f, p.pos.y - p.radius * 0.72f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius * 0.72f},
                           ColorAlpha({148, 244, 102, 255}, 0.42f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {84, 194, 48, 255});
                DrawCircleV({p.pos.x - 1.0f, p.pos.y - 1.2f}, p.radius * 0.82f, {132, 236, 82, 255});
                DrawCircleV({p.pos.x - 2.6f, p.pos.y - 2.6f}, 2.8f, WHITE);
                break;
            }
            case ProjKind::FrostPea: {
                // Sparkling ice motion wake + crystalline 3D Frost Pea!
                DrawVfxTri({p.pos.x - p.radius - 20.0f, p.pos.y},
                           {p.pos.x - 1.0f, p.pos.y - p.radius * 0.80f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius * 0.80f},
                           ColorAlpha({146, 234, 255, 255}, 0.48f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 9.0f,
                                   ColorAlpha({112, 226, 255, 255}, 0.42f), ColorAlpha({112, 226, 255, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {68, 186, 238, 255});
                DrawCircleV({p.pos.x - 1.0f, p.pos.y - 1.2f}, p.radius * 0.80f, {146, 234, 255, 255});
                DrawCircleV({p.pos.x - 2.6f, p.pos.y - 2.6f}, 3.0f, WHITE);
                // Trailing frost snowflake dot
                DrawCircleV({p.pos.x - p.radius - 9.0f, p.pos.y + std::sin(visualTime_ * 16.0f + p.pos.x) * 4.5f},
                            2.2f, ColorAlpha(WHITE, 0.85f));
                break;
            }
            case ProjKind::CherryPea: {
                DrawVfxTri({p.pos.x - p.radius - 16.0f, p.pos.y},
                           {p.pos.x - 1.0f, p.pos.y - p.radius * 0.72f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius * 0.72f},
                           ColorAlpha({255, 92, 62, 255}, 0.45f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 9.0f,
                                   ColorAlpha({255, 72, 62, 255}, 0.42f), ColorAlpha({255, 72, 62, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius + 0.5f, {226, 36, 48, 255});
                DrawCircleV({p.pos.x - 2.4f, p.pos.y - 2.4f}, 3.2f, {255, 206, 176, 255});
                DrawLineEx({p.pos.x, p.pos.y - p.radius}, {p.pos.x - 4.0f, p.pos.y - p.radius - 5.0f}, 2.0f, {84, 52, 34, 255});
                DrawCircleV({p.pos.x - 4.5f, p.pos.y - p.radius - 6.0f}, 3.2f, {255, 224, 72, 255});
                break;
            }
            case ProjKind::FirePea: {
                float fl = std::sin(visualTime_ * 26.0f + p.pos.x * 0.1f) * 3.0f;
                // Winding-safe multi-layered blazing FirePea flame comet tail!
                DrawVfxTri({p.pos.x - p.radius - 22.0f, p.pos.y + fl * 0.6f},
                           {p.pos.x - 1.0f, p.pos.y - p.radius - 3.0f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius + 3.0f},
                           ColorAlpha({246, 62, 22, 255}, 0.86f));
                DrawVfxTri({p.pos.x - p.radius - 13.0f, p.pos.y - fl * 0.4f},
                           {p.pos.x - 1.0f, p.pos.y - p.radius * 0.7f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius * 0.7f},
                           ColorAlpha({255, 214, 62, 255}, 0.92f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 11.0f,
                                   ColorAlpha({255, 138, 34, 255}, 0.46f), ColorAlpha({255, 138, 34, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.0f, {168, 34, 18, 255});
                DrawCircleV(p.pos, p.radius, {255, 136, 32, 255});
                DrawCircleV({p.pos.x + 1.0f, p.pos.y - 1.0f}, p.radius * 0.58f, {255, 244, 152, 255});
                break;
            }
            case ProjKind::SunPea: {
                DrawVfxTri({p.pos.x - p.radius - 18.0f, p.pos.y},
                           {p.pos.x - 1.0f, p.pos.y - p.radius * 0.75f},
                           {p.pos.x - 1.0f, p.pos.y + p.radius * 0.75f},
                           ColorAlpha({255, 232, 92, 255}, 0.48f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 10.0f,
                                   ColorAlpha({255, 224, 72, 255}, 0.46f), ColorAlpha({255, 224, 72, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {255, 206, 42, 255});
                DrawCircleV({p.pos.x - 2.0f, p.pos.y - 2.0f}, 3.2f, {255, 252, 204, 255});
                break;
            }
            case ProjKind::PiercingPea: {
                DrawVfxTri({p.pos.x - p.radius - 20.0f, p.pos.y},
                           {p.pos.x, p.pos.y - p.radius * 0.75f},
                           {p.pos.x, p.pos.y + p.radius * 0.75f},
                           ColorAlpha({146, 236, 92, 255}, 0.55f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {186, 146, 74, 255});
                DrawCircleV({p.pos.x - 2.0f, p.pos.y}, p.radius * 0.65f, {118, 226, 76, 255});
                DrawCircleV({p.pos.x + 2.5f, p.pos.y - 2.0f}, 2.4f, WHITE);
                break;
            }
            case ProjKind::PotatoPuff: {
                DrawCircleV({p.pos.x - 9.0f, p.pos.y}, 4.5f, ColorAlpha({216, 182, 134, 255}, 0.42f));
                DrawCircleV(p.pos, p.radius + 1.8f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {212, 162, 102, 255});
                DrawCircleV({p.pos.x - 1.8f, p.pos.y - 1.8f}, 2.4f, {248, 220, 174, 255});
                break;
            }
            case ProjKind::MegaCherry: {
                DrawVfxTri({p.pos.x - p.radius - 24.0f, p.pos.y},
                           {p.pos.x - 2.0f, p.pos.y - p.radius * 0.85f},
                           {p.pos.x - 2.0f, p.pos.y + p.radius * 0.85f},
                           ColorAlpha({255, 86, 42, 255}, 0.58f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 13.0f,
                                   ColorAlpha({255, 62, 54, 255}, 0.48f), ColorAlpha({255, 62, 54, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.6f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {206, 26, 44, 255});
                DrawCircleV({p.pos.x - 3.2f, p.pos.y - 3.2f}, 4.2f, {255, 198, 172, 255});
                DrawLineEx({p.pos.x, p.pos.y - p.radius}, {p.pos.x - 6.0f, p.pos.y - p.radius - 7.0f}, 2.6f, {84, 52, 34, 255});
                DrawCircleV({p.pos.x - 6.5f, p.pos.y - p.radius - 8.0f}, 4.4f, {255, 228, 74, 255});
                break;
            }
            case ProjKind::FrostFirePea: {
                // SUPER FUSION: Thermal Shock dual-tone ice/fire orb!
                DrawVfxTri({p.pos.x - p.radius - 26.0f, p.pos.y - 3.0f},
                           {p.pos.x - 2.0f, p.pos.y - p.radius * 0.9f},
                           {p.pos.x - 2.0f, p.pos.y},
                           ColorAlpha({82, 224, 255, 255}, 0.65f));
                DrawVfxTri({p.pos.x - p.radius - 26.0f, p.pos.y + 3.0f},
                           {p.pos.x - 2.0f, p.pos.y},
                           {p.pos.x - 2.0f, p.pos.y + p.radius * 0.9f},
                           ColorAlpha({255, 114, 38, 255}, 0.65f));
                DrawCircleGradient(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius + 14.0f,
                                   ColorAlpha({182, 118, 255, 255}, 0.50f), ColorAlpha({182, 118, 255, 255}, 0.0f));
                DrawCircleV(p.pos, p.radius + 2.4f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {158, 92, 246, 255});
                DrawCircleV({p.pos.x - 2.2f, p.pos.y - 2.2f}, p.radius * 0.56f, {132, 236, 255, 255});
                DrawCircleV({p.pos.x + 2.2f, p.pos.y + 2.2f}, p.radius * 0.52f, {255, 174, 56, 255});
                break;
            }
            case ProjKind::Acorn: {
                // Tupi's spinning Acorn projectile with warm motion trail!
                DrawVfxTri({p.pos.x - 18.0f, p.pos.y}, {p.pos.x, p.pos.y - 6.0f}, {p.pos.x, p.pos.y + 6.0f},
                           ColorAlpha({252, 192, 92, 255}, 0.45f));
                DrawCircleV(p.pos, p.radius + 2.2f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {222, 134, 58, 255});
                DrawCircleV({p.pos.x - 2.8f, p.pos.y - 2.0f}, 4.0f, {128, 72, 34, 255});
                DrawCircleV({p.pos.x + 2.0f, p.pos.y - 2.2f}, 2.2f, {255, 224, 168, 255});
                break;
            }
            case ProjKind::Carrot: {
                // Rara's Spinning Boomerang Carrot with Lush 3-Leaf Tuft & Fresh Wind Swirl Ring!
                float ang = visualTime_ * 15.0f + p.pos.x * 0.05f;
                float cs = std::cos(ang);
                float sn = std::sin(ang);
                auto rot = [&](float x, float y) -> Vector2 {
                    return {p.pos.x + x * cs - y * sn, p.pos.y + x * sn + y * cs};
                };
                // Fresh swirling wind aura ring
                DrawRing(p.pos, 11.0f, 15.5f, ang * RAD2DEG, ang * RAD2DEG + 210.0f, 14, ColorAlpha({186, 252, 216, 255}, 0.52f));
                DrawVfxTri({p.pos.x - 22.0f, p.pos.y}, {p.pos.x - 2.0f, p.pos.y - 8.0f}, {p.pos.x - 2.0f, p.pos.y + 8.0f},
                           ColorAlpha({146, 242, 172, 255}, 0.36f));
                // Spinning glossy orange carrot body
                DrawVfxTri(rot(13.5f, 0.0f), rot(-8.5f, -6.5f), rot(-8.5f, 6.5f), Palette::INK);
                DrawVfxTri(rot(10.8f, 0.0f), rot(-6.8f, -4.6f), rot(-6.8f, 4.6f), {252, 134, 38, 255});
                DrawLineEx(rot(-3.0f, -2.5f), rot(5.0f, -1.2f), 2.0f, {255, 206, 132, 255});
                // Lush 3-leaf green carrot crown!
                DrawCircleV(rot(-9.5f, -3.5f), 3.4f, {72, 198, 72, 255});
                DrawCircleV(rot(-11.0f, 0.0f), 3.8f, {92, 224, 86, 255});
                DrawCircleV(rot(-9.5f, 3.5f), 3.4f, {72, 198, 72, 255});
                break;
            }
        }
    }
}

void ZombieScene::DrawHeroes() const {
    std::array<PlayerId, 2> order = {PlayerId::Tupi, PlayerId::Rara};
    if (sim_.GetHero(PlayerId::Tupi).pos.y > sim_.GetHero(PlayerId::Rara).pos.y) {
        order = {PlayerId::Rara, PlayerId::Tupi};
    }

    for (PlayerId pid : order) {
        const auto& h = sim_.GetHero(pid);
        bool isTupi = (pid == PlayerId::Tupi);

        // Warm glowing handheld garden lantern aura around Tupi & Rara in Fog biome!
        if (sim_.HasFog()) {
            float flicker = 1.0f + 0.06f * std::sin(visualTime_ * 9.0f + (isTupi ? 0.0f : 2.3f));
            DrawCircleGradient(static_cast<int>(h.pos.x), static_cast<int>(h.pos.y), 132.0f * flicker,
                               ColorAlpha({255, 224, 118, 255}, 0.28f), ColorAlpha({255, 224, 118, 255}, 0.0f));
        }

        // In Pool & Fog levels, Tupi & Rara wear cute default swim floaties (ban pelampung)
        // and splash/bob happily when playing inside the 4-column backyard pool!
        bool hasSwimFloatie = sim_.HasPoolLane();
        bool inPoolWater = hasSwimFloatie && sim_.IsPointInPool(h.pos);
        float waterBob = inPoolWater ? (std::sin(visualTime_ * 4.4f + (isTupi ? 0.0f : 1.7f)) * 2.4f) : 0.0f;

        if (hasSwimFloatie) {
            ZombieEnvArt::DrawHeroSwimFloatieBack(pid, h.pos, inPoolWater, h.isMoving, visualTime_);
        }

        CharacterVisualState vs;
        vs.pos = {h.pos.x, h.pos.y + waterBob};
        vs.facing = h.facing;
        vs.walkPhase = h.walkPhase;
        vs.isMoving = h.isMoving;
        vs.hopHeight = (h.plantAnimTimer > 0.0f) ? (std::sin((h.plantAnimTimer / 0.28f) * PI) * 10.0f) : 0.0f;
        vs.emoteTimer = (h.swingTimer > 0.0f) ? 0.5f : 0.0f;
        vs.scale = 0.94f;
        vs.isDowned = (h.dizzyTimer > 0.0f);
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter(pid, vs);

        if (hasSwimFloatie) {
            ZombieEnvArt::DrawHeroSwimFloatieFront(pid, h.pos, inPoolWater, h.isMoving, visualTime_);
        }

        if (h.dizzyTimer <= 0.0f) {
            float swingAng = (h.swingTimer > 0.0f) ? ((h.swingTimer / 0.22f - 0.5f) * 2.2f) : -0.35f;
            float cs = std::cos(swingAng);
            float sn = std::sin(swingAng);
            Vector2 hand{h.pos.x + 17.0f, h.pos.y - 10.0f + waterBob};
            Vector2 tip{hand.x + cs * 24.0f, hand.y + sn * 24.0f};
            Vector2 perp{-sn, cs};

            if (isTupi) {
                // Tupi's Hand-Painted Oak-Handled Glossy Steel Garden Shovel!
                DrawLineEx(hand, tip, 7.0f, Palette::INK);
                DrawLineEx(hand, tip, 4.0f, {194, 138, 76, 255});
                // Pointed glossy steel spade blade
                Vector2 bTip{tip.x + cs * 12.5f, tip.y + sn * 12.5f};
                Vector2 bL{tip.x - cs * 2.0f + perp.x * 8.5f, tip.y - sn * 2.0f + perp.y * 8.5f};
                Vector2 bR{tip.x - cs * 2.0f - perp.x * 8.5f, tip.y - sn * 2.0f - perp.y * 8.5f};
                DrawVfxTri({bTip.x + cs * 2.5f, bTip.y + sn * 2.5f},
                           {bL.x + perp.x * 2.2f, bL.y + perp.y * 2.2f},
                           {bR.x - perp.x * 2.2f, bR.y - perp.y * 2.2f}, Palette::INK);
                DrawVfxTri(bTip, bL, bR, {178, 194, 214, 255});
                DrawVfxTri(bTip, tip, bL, {226, 238, 248, 255});
                DrawCircleV(tip, 3.2f, Palette::UI_GOLD); // Brass collar
            } else {
                // Rara's Glossy Leaf-Crowned Boomerang Carrot!
                Vector2 cBase{hand.x + cs * 4.0f, hand.y + sn * 4.0f};
                Vector2 cTip{hand.x + cs * 28.0f, hand.y + sn * 28.0f};
                Vector2 cL{cBase.x + perp.x * 6.5f, cBase.y + perp.y * 6.5f};
                Vector2 cR{cBase.x - perp.x * 6.5f, cBase.y - perp.y * 6.5f};
                DrawVfxTri({cTip.x + cs * 2.5f, cTip.y + sn * 2.5f},
                           {cL.x + perp.x * 2.0f, cL.y + perp.y * 2.0f},
                           {cR.x - perp.x * 2.0f, cR.y - perp.y * 2.0f}, Palette::INK);
                DrawVfxTri(cTip, cL, cR, {252, 134, 38, 255});
                DrawLineEx(cBase, {cTip.x - cs * 6.0f, cTip.y - sn * 6.0f}, 2.2f, {255, 208, 128, 255});
                // Cute 3-leaf green carrot tuft at hilt
                DrawCircleV({cBase.x - cs * 3.0f + perp.x * 3.5f, cBase.y - sn * 3.0f + perp.y * 3.5f}, 4.0f, {74, 204, 76, 255});
                DrawCircleV({cBase.x - cs * 5.0f, cBase.y - sn * 5.0f}, 4.5f, {96, 228, 88, 255});
                DrawCircleV({cBase.x - cs * 3.0f - perp.x * 3.5f, cBase.y - sn * 3.0f - perp.y * 3.5f}, 4.0f, {74, 204, 76, 255});
            }

            // Cute warm brass lantern held on opposite side in Fog biome!
            if (sim_.HasFog()) {
                Vector2 lPos{h.pos.x - 19.0f, h.pos.y - 6.0f + waterBob};
                DrawCircleV(lPos, 8.0f, ColorAlpha({255, 224, 96, 255}, 0.55f));
                DrawRectangleRounded({lPos.x - 4.5f, lPos.y - 6.0f, 9.0f, 12.0f}, 0.35f, 4, {255, 232, 118, 255});
                DrawRectangleRoundedLinesEx({lPos.x - 4.5f, lPos.y - 6.0f, 9.0f, 12.0f}, 0.35f, 4, 1.8f, Palette::INK);
            }
        } else {
            for (int k = 0; k < 3; ++k) {
                float a = visualTime_ * 6.0f + k * (2.0f * PI / 3.0f);
                Vector2 st{h.pos.x + std::cos(a) * 18.0f, h.pos.y - 52.0f + std::sin(a) * 6.0f};
                UIHelper::DrawComicStarburst(st, 3.0f, 6.5f, 4, visualTime_ * 120.0f, Palette::UI_GOLD, Palette::INK);
            }
            UIHelper::DrawCenteredOutlinedText("PUSING!", static_cast<int>(h.pos.x),
                                               static_cast<int>(h.pos.y - 72.0f), 13, Palette::UI_AMBER, Palette::INK, 1);
        }

        // Lifted plant carried overhead for relocation or free PvZ Fusion!
        if (h.carryingPlant && h.dizzyTimer <= 0.0f) {
            float liftBob = std::sin(visualTime_ * 6.5f + (isTupi ? 0.0f : 1.5f)) * 2.5f;
            Vector2 carryPos{h.pos.x, h.pos.y - 58.0f + waterBob + liftBob};
            DrawCircleGradient(static_cast<int>(carryPos.x), static_cast<int>(carryPos.y), 30.0f,
                               ColorAlpha({255, 224, 88, 255}, 0.45f), ColorAlpha({255, 224, 88, 255}, 0.0f));
            // Cute mini pot/soil saucer underneath carried plant
            DrawEllipse(static_cast<int>(carryPos.x), static_cast<int>(carryPos.y + 15.0f), 16.0f, 5.5f, Palette::INK);
            DrawEllipse(static_cast<int>(carryPos.x), static_cast<int>(carryPos.y + 14.5f), 14.0f, 4.2f, {164, 98, 56, 255});
            float hpPct = std::clamp(h.carriedHp / std::max(1.0f, h.carriedMaxHp), 0.0f, 1.0f);
            DrawPlantArt(h.carriedType, carryPos, 0.70f, visualTime_ * 4.5f, hpPct, h.carriedArmed);
            // Tiny golden tag above carried plant
            Rectangle tagR{carryPos.x - 32.0f, carryPos.y - 35.0f, 64.0f, 15.0f};
            DrawRectangleRounded(tagR, 0.45f, 4, ColorAlpha({38, 26, 16, 255}, 0.90f));
            DrawRectangleRoundedLinesEx(tagR, 0.45f, 4, 1.4f, Palette::UI_GOLD);
            UIHelper::DrawCenteredText("BAWA", static_cast<int>(carryPos.x), static_cast<int>(tagR.y + 2.0f), 10, Palette::UI_GOLD);
        }

        if (h.dizzyTimer <= 0.0f && h.hp < h.maxHp) {
            float hpPct = std::clamp(h.hp / std::max(1.0f, h.maxHp), 0.0f, 1.0f);
            float barY = h.carryingPlant ? (h.pos.y - 102.0f) : (h.pos.y - 66.0f);
            Rectangle hpR{h.pos.x - 22.0f, barY, 44.0f, 6.5f};
            DrawRectangleRounded(hpR, 0.5f, 4, Palette::INK);
            DrawRectangleRounded({hpR.x + 1.0f, hpR.y + 1.0f, (hpR.width - 2.0f) * hpPct, hpR.height - 2.0f},
                                 0.5f, 4, (hpPct > 0.4f) ? Palette::UI_GREEN : Palette::UI_RED);
        }
    }
}

void ZombieScene::DrawSunOrbs() const {
    for (const auto& s : sim_.GetSunOrbs()) {
        float pulse = 1.0f + 0.10f * std::sin(visualTime_ * 8.0f + s.id);
        float alpha = (s.life < 2.2f) ? (0.45f + 0.55f * std::fabs(std::sin(visualTime_ * 14.0f))) : 1.0f;
        UIHelper::DrawComicStarburst(s.pos, 15.0f * pulse, 23.0f * pulse, 10, visualTime_ * 45.0f,
                                     ColorAlpha({255, 224, 66, 255}, alpha), ColorAlpha(Palette::INK, alpha));
        DrawCircleV(s.pos, 13.0f * pulse, ColorAlpha({255, 244, 152, 255}, alpha));
        DrawCircleV({s.pos.x - 3.5f, s.pos.y - 4.0f}, 4.0f, ColorAlpha(WHITE, 0.65f * alpha));
    }
}

void ZombieScene::DrawFloatingTexts() const {
    for (const auto& ft : floatingTexts_) {
        float a = std::clamp(ft.life / std::max(0.01f, ft.maxLife), 0.0f, 1.0f);
        UIHelper::DrawCenteredTextShadow(ft.text.c_str(), static_cast<int>(ft.pos.x), static_cast<int>(ft.pos.y),
                                         ft.fontSize, ColorAlpha(ft.color, a), ColorAlpha(BLACK, a * 0.7f));
    }
}

void ZombieScene::DrawHUD(const InputManager& input) const {
    // Top Tactile Carved Oak Wood PvZ Seed-Bank Header Bar!
    ZombieUiArt::DrawHudOakHeaderBg(116.0f);

    // 1. Shared Co-op SUN Bank with Golden Spinning Emblem & Pop-Scale Bounce! (x=12..174)
    Rectangle sunBox{12.0f, 10.0f, 162.0f, 96.0f};
    float popT = std::clamp(sunPopTimer_ / 0.28f, 0.0f, 1.0f);
    float popScale = 1.0f + std::sin(popT * PI) * 0.20f;
    ZombieUiArt::DrawSunBankPanel(sunBox, sim_.GetSun(), popScale, visualTime_);

    // 2. 8 Classic Serrated-Edge Paper Seed Envelope Packets! (x=180..840)
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        PlantType pt = static_cast<PlantType>(i);
        const auto& spec = GetPlantSpec(pt);
        bool p1Sel = (p1.selectedPlant == i);
        bool p2Sel = (p2.selectedPlant == i);
        bool affordable = (sim_.GetSun() >= spec.sunCost);

        float cd = std::max(p1Sel ? p1.seedCooldowns[static_cast<size_t>(i)] : 0.0f,
                            p2Sel ? p2.seedCooldowns[static_cast<size_t>(i)] : 0.0f);
        float cdPct = (cd > 0.05f) ? std::clamp(cd / std::max(0.1f, spec.cooldown), 0.0f, 1.0f) : 0.0f;

        bool fusionCompat = (!p1.carryingPlant && p1.dizzyTimer <= 0.0f && sim_.CanFuseAt(pt, p1.hoverRow, p1.hoverCol)) ||
                            (!p2.carryingPlant && p2.dizzyTimer <= 0.0f && sim_.CanFuseAt(pt, p2.hoverRow, p2.hoverCol));

        ZombieUiArt::DrawSeedPacketCard(card, pt, spec.sunCost, spec.shortName,
                                        affordable, p1Sel, p2Sel, cdPct, visualTime_, i, fusionCompat);
    }

    // 2.5 Classic Carved Oak Shovel Tool Slot (x=846..902) - Dig up plants for +25 Sun!
    Rectangle shovelBtn = GetShovelBtnRect();
    ZombieUiArt::DrawShovelToolSlot(shovelBtn, shovelMouseMode_, input.IsMouseHovered(shovelBtn), visualTime_);

    // 3. Tactile Oak & Bronze Wave Progress Meter with Fluttering Flags & Detailed Zombie Head! (x=908..1268)
    bool endless = sim_.IsEndless();
    Rectangle progBox{908.0f, 10.0f, 360.0f, 96.0f};
    std::string title = sim_.GetModeHeaderTitle();

    char subBuf[72];
    int tf = sim_.GetTotalFlags();
    if (sim_.IsInEndlessBreather()) {
        std::snprintf(subBuf, sizeof(subBuf), "Istirahat %.1fs - Siapkan Tanaman untuk Bendera %d!",
                      sim_.GetEndlessBreatherTimer(), sim_.GetEndlessFlag());
    } else if (endless) {
        std::snprintf(subBuf, sizeof(subBuf), "Bertahan %d Bendera | Rekor: B%d",
                      sim_.GetFlagsSurvived(), std::max(SaveManager::Get().stats.zombieEndlessBestFlag, sim_.GetFlagsSurvived()));
    } else if (sim_.GetMode() == GameMode::SurvivalFixed) {
        std::snprintf(subBuf, sizeof(subBuf), "Survival: Bendera %d / %d (+Bonus Sun tiap Bendera!)",
                      sim_.GetEndlessFlag(), tf);
    } else {
        std::snprintf(subBuf, sizeof(subBuf), "Tahan %d Bendera%s", tf,
                      sim_.IsBossLevel() ? " + Kalahkan DR. ZOMBOSS!" : " untuk Menang!");
    }

    ZombieUiArt::DrawWaveProgressPanel(progBox, title.c_str(), sim_.GetTotalZombiesKilled(),
                                       sim_.GetWaveProgress(), tf, endless, sim_.IsInEndlessBreather(),
                                       subBuf, GetBiomeAccent(sim_.GetBiome()), visualTime_);

    // Floating shovel cursor indicator when Mouse Shovel Mode is toggled on
    if (shovelMouseMode_) {
        Vector2 mp = input.GetMouseVirtualPos();
        DrawCircleV(mp, 20.0f, ColorAlpha(Palette::UI_GOLD, 0.28f));
        DrawLineEx({mp.x - 10.0f, mp.y + 12.0f}, {mp.x + 6.0f, mp.y - 10.0f}, 6.0f, Palette::INK);
        DrawLineEx({mp.x - 10.0f, mp.y + 12.0f}, {mp.x + 6.0f, mp.y - 10.0f}, 3.5f, {194, 138, 82, 255});
        DrawTriangle({mp.x + 15.0f, mp.y - 21.0f}, {mp.x + 1.0f, mp.y - 15.0f}, {mp.x + 13.0f, mp.y - 5.0f},
                     {198, 212, 228, 255});
        UIHelper::DrawCenteredOutlinedText("KLIK TANAMAN UTK GALI (+25)", static_cast<int>(mp.x),
                                           static_cast<int>(mp.y + 22.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
    }

    // Bottom Carved Oak Controls Plank Strip
    DrawRectangleGradientV(0, SCREEN_HEIGHT - 58, SCREEN_WIDTH, 58, {68, 42, 24, 252}, {44, 26, 14, 255});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 58)},
               {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 58)}, 3.0f, Palette::INK);
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 55)},
               {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 55)}, 1.4f, ColorAlpha({186, 134, 82, 255}, 0.40f));

    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? ("P1 TUPI " + s1.controllerTag + ": L1/R1 Bibit | [X] Tanam | [Kotak] Serang | [Segitiga] Fusion | [Bulat] Sekop")
        : "P1 TUPI [KB]: WASD | Q/E Bibit | F Tanam/Fusion | G Hantam | R Angkat/Fusion | X Sekop";
    std::string h2 = s2.gamepadConnected
        ? ("P2 RARA " + s2.controllerTag + ": L1/R1 Bibit | [X] Tanam | [Kotak] Wortel | [Segitiga] Fusion | [Bulat] Sekop")
        : "P2 RARA [KB]: Panah | U/O Bibit | K Tanam/Fusion | L Wortel | I Angkat/Fusion | M Sekop";
    UIHelper::DrawTextSmooth(h1.c_str(), 18, SCREEN_HEIGHT - 48, 12, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 12);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 18 - w2, SCREEN_HEIGHT - 48, 12, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("PvZ FUSION: Tanam/Angkat tanaman ke tanaman lain!  |  Klik SEKOP / Klik Kanan: Gali (+25 Sun)  |  Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 22, 12, Palette::UI_GOLD);
}

void ZombieScene::DrawEndOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.72f));

    bool isWin = (sim_.GetPhase() == MatchPhase::Victory);
    bool isEndless = sim_.IsEndless();
    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 84.0f, 680.0f, 552.0f};
    Color borderCol = isWin ? Palette::UI_GOLD : (isEndless ? Color{248, 134, 54, 255} : Palette::UI_RED);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, borderCol, 0.08f, 3.2f);

    if (isWin) {
        std::string winTitle = sim_.IsAdventure()
            ? (std::string("LEVEL ") + GetAdventureLevelSpec(sim_.GetAdventureLevel()).code + " SELESAI!!")
            : "SURVIVAL SELESAI! KEMENANGAN!";
        UIHelper::DrawCenteredOutlinedText(winTitle.c_str(), SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 30, Palette::UI_GOLD, Palette::INK, 3);
        const char* sub = (sim_.IsAdventure() && sim_.GetAdventureLevel() == ADVENTURE_LEVEL_COUNT)
            ? "SELAMAT! DR. ZOMBOSS KALAH! Semua 50 Level Petualangan TAMAT!!"
            : (sim_.IsAdventure() ? "Progres tersimpan otomatis! Level berikutnya kini terbuka!"
                                  : "Kebun selamat! Lanjut ke Survival Endless atau pilih Survival lain?");
        UIHelper::DrawCenteredText(sub, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_GREEN);
    } else if (isEndless) {
        UIHelper::DrawCenteredOutlinedText("SURVIVAL ENDLESS BERAKHIR!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 31, {255, 174, 72, 255}, Palette::INK, 3);
        char eSub[96];
        std::snprintf(eSub, sizeof(eSub), "Hebat! Bertahan %d Bendera  |  Rekor Terbaik: %d Bendera",
                      sim_.GetFlagsSurvived(),
                      std::max(SaveManager::Get().stats.zombieEndlessBestFlag, sim_.GetFlagsSurvived()));
        UIHelper::DrawCenteredText(eSub, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_GOLD);
    } else {
        UIHelper::DrawCenteredOutlinedText("ZOMBIE MASUK KE RUMAH!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 31, Palette::UI_RED, Palette::INK, 3);
        UIHelper::DrawCenteredText("Gunakan Ranjau Kentang (25 Sun), Cabai Jalapeno, & bantuan Tupi & Rara!",
                                   SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_TEXT);
    }

    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {SCREEN_WIDTH * 0.5f - 110.0f, modal.y + 138.0f}, 34.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH * 0.5f + 110.0f, modal.y + 138.0f}, 34.0f);

    Rectangle statBox{modal.x + 42.0f, modal.y + 190.0f, modal.width - 84.0f, 88.0f};
    UIHelper::DrawPanel(statBox, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.16f, 1.8f);
    char s1[96], s2[96];
    std::snprintf(s1, sizeof(s1), "Zombie Kalah: %d   |   Tanaman Ditanam: %d   |   Sun Dipanen: %d",
                  sim_.GetTotalZombiesKilled(), sim_.GetTotalPlantsPlanted(), sim_.GetTotalSunCollected());
    std::snprintf(s2, sizeof(s2), "Tupi: %d Tanam / %d Kill   |   Rara: %d Tanam / %d Kill",
                  sim_.GetHero(PlayerId::Tupi).plantsPlanted, sim_.GetHero(PlayerId::Tupi).zombieKills,
                  sim_.GetHero(PlayerId::Rara).plantsPlanted, sim_.GetHero(PlayerId::Rara).zombieKills);
    UIHelper::DrawCenteredText(s1, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 18.0f), 15, WHITE);
    UIHelper::DrawCenteredText(s2, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 48.0f), 15, Palette::UI_GOLD);

    std::string btn0;
    if (isWin && sim_.IsAdventure()) {
        if (sim_.GetAdventureLevel() < ADVENTURE_LEVEL_COUNT) {
            btn0 = std::string("LANJUT LEVEL ") + GetAdventureLevelSpec(sim_.GetAdventureLevel() + 1).code + " ->";
        } else {
            btn0 = "BUKA PETA 50 LEVEL";
        }
    } else if (isWin) {
        btn0 = "LANJUT SURVIVAL ENDLESS!";
    } else {
        btn0 = "COBA LAGI";
    }

    const char* btn1 = (sim_.IsAdventure() || !lastWasSurvival_) ? "PILIH LEVEL (50 STAGE)" : "PILIH SURVIVAL (11 MODE)";
    const char* btn2 = "KEMBALI KE MENU KEBUN ZOMBIE";
    const char* labels[3] = {btn0.c_str(), btn1, btn2};
    const Color cols[3] = {Palette::UI_GREEN, Palette::UI_GOLD, Palette::TUPI_PRIMARY};

    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 110.0f, 386.0f + i * 62.0f, modal.width - 220.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, labels[i], endSelection_ == i, cols[i], visualTime_);
    }
}

} // namespace trp
