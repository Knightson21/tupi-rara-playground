#include "scenes/ZombieScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace zombie;

namespace {

// 8 Classic PvZ Seed Packet Cards fitting cleanly between Sun Bank (x=14..176) and Flag Panel (x=904..1266)
Rectangle GetSeedCardRect(int index) {
    const float startX = 184.0f;
    const float cardW = 84.0f;
    const float gap = 5.0f;
    return {startX + index * (cardW + gap), 10.0f, cardW, 96.0f};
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
}

void ZombieScene::StartSurvival(int survivalId0To10) {
    survivalId0To10 = std::clamp(survivalId0To10, 0, SURVIVAL_MODE_COUNT - 1);
    lastSurvivalId_ = survivalId0To10;
    lastWasSurvival_ = true;
    uiState_ = UiState::Playing;
    sim_.StartSurvivalMode(survivalId0To10, 0);
    particles_.Clear();
    floatingTexts_.clear();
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

void ZombieScene::QuickStartAdventureShowcase(int level1To50) {
    StartAdventure(level1To50);
    sim_.SetSun(900);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 4, 0);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::SnowPea, 2, 1);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Repeater, 3, 2);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 1, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::PotatoMine, 3, 5);
    sim_.SetSun(325);

    sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 5);
    sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::Jalapeno);
    sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 4);
    sim_.GetHeroMutable(PlayerId::Rara).selectedPlant = static_cast<int>(PlantType::CherryBomb);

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
        StartSurvival(10); // Iconic Pool Endless!
    } else {
        StartAdventure(21); // World 3-1 Pool Day showcase!
    }
    sim_.SetSun(950);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 2, 0);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::SnowPea, 3, 1);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Repeater, 2, 2);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 1, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::PotatoMine, 4, 5);
    sim_.SetSun(endless ? 350 : 250);

    sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 5);
    sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::Jalapeno);
    sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 5);
    sim_.GetHeroMutable(PlayerId::Rara).selectedPlant = static_cast<int>(PlantType::SnowPea);

    sim_.SpawnZombieDirect(ZombieType::Basic, 0, 990.0f);
    sim_.SpawnZombieDirect(ZombieType::Newspaper, 1, 830.0f);
    sim_.SpawnZombieDirect(ZombieType::Buckethead, 2, 910.0f);
    sim_.SpawnZombieDirect(ZombieType::Gargantuar, 3, 945.0f);
    sim_.SpawnZombieDirect(ZombieType::Football, 4, 1020.0f);

    sim_.SpawnSunDirect({380.0f, 220.0f}, 260.0f, SUN_ORB_VALUE, false);
    sim_.SpawnSunDirect({580.0f, 440.0f}, 460.0f, SUN_ORB_VALUE, false);

    GardenerCommand p1Atk{};
    p1Atk.attackPressed = true;
    GardenerCommand p2Atk{};
    p2Atk.attackPressed = true;
    for (int i = 0; i < 42; ++i) {
        sim_.Update(1.0f / 60.0f, (i == 34) ? p1Atk : GardenerCommand{}, (i == 34) ? p2Atk : GardenerCommand{});
    }
    waveBannerTimer_ = 2.4f;
    waveBannerText_ = endless
        ? "SURVIVAL KOLAM ENDLESS - GELOMBANG BENDERA 1!"
        : "ADVENTURE 3-1: KOLAM RENANG SIANG!";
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

    Rectangle tab0{280.0f, 94.0f, 340.0f, 46.0f};
    Rectangle tab1{660.0f, 94.0f, 340.0f, 46.0f};
    int prevTab = almanacTab_;
    if (input.IsMouseClicked(tab0)) almanacTab_ = 0;
    if (input.IsMouseClicked(tab1)) almanacTab_ = 1;
    const auto& s1 = input.GetState(PlayerId::Tupi);
    if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_E) || s1.l1Pressed || s1.r1Pressed) {
        almanacTab_ = 1 - almanacTab_;
    }
    if (almanacTab_ != prevTab) {
        almanacSel_ = 0;
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    int maxItems = (almanacTab_ == 0) ? PLANT_COUNT : ZOMBIE_TYPE_COUNT;
    int prev = almanacSel_;
    if (input.IsAnyLeftPressed())  almanacSel_ = (almanacSel_ + maxItems - 1) % maxItems;
    if (input.IsAnyRightPressed()) almanacSel_ = (almanacSel_ + 1) % maxItems;
    if (input.IsAnyUpPressed())    almanacSel_ = std::max(0, almanacSel_ - 2);
    if (input.IsAnyDownPressed())  almanacSel_ = std::min(maxItems - 1, almanacSel_ + 2);

    for (int i = 0; i < maxItems; ++i) {
        int col = i % 2;
        int row = i / 2;
        Rectangle card{72.0f + col * 244.0f, 162.0f + row * 124.0f, 228.0f, 112.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(card)) almanacSel_ = i;
        if (input.IsMouseClicked(card)) almanacSel_ = i;
    }
    if (almanacSel_ != prev) AudioManager::PlaySfx(SfxType::UiMove);
}

void ZombieScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    particles_.Update(dt);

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

    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos.x += ft.vel.x * dt;
        ft.pos.y += ft.vel.y * dt;
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end());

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
            for (int k = 0; k < PLANT_COUNT; ++k) {
                if (IsKeyPressed(KEY_ONE + k)) cmd.directSelectSeed = k;
            }
        } else {
            cmd.prevSeedPressed = IsKeyPressed(KEY_U) || IsKeyPressed(KEY_COMMA) || s.l1Pressed;
            cmd.nextSeedPressed = IsKeyPressed(KEY_O) || IsKeyPressed(KEY_PERIOD) || s.r1Pressed;
        }
        return cmd;
    };

    GardenerCommand c1 = makeCmd(PlayerId::Tupi);
    GardenerCommand c2 = makeCmd(PlayerId::Rara);

    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        if (input.IsMouseClicked(card)) {
            c1.directSelectSeed = i;
            AudioManager::PlaySfx(SfxType::UiMove);
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && input.IsMouseHovered(card)) {
            c2.directSelectSeed = i;
            AudioManager::PlaySfx(SfxType::UiMove);
        }
    }
    if (input.IsMouseLeftPressed()) {
        if (sim_.CollectSunAtPoint(input.GetMouseVirtualPos(), 42.0f)) {
            AudioManager::PlaySfx(SfxType::GemCollect);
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

            case ZombieEventType::PlantEaten:
                particles_.EmitBurst(ev.pos, {104, 186, 72, 255}, 10, 35.0f, 120.0f, 3.0f, 6.0f, 0.4f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::CherryExploded:
            case ZombieEventType::PotatoExploded: {
                bool isPotato = (ev.type == ZombieEventType::PotatoExploded);
                particles_.EmitBurst(ev.pos, isPotato ? Color{252, 168, 56, 255} : Color{255, 76, 62, 255},
                                     30, 75.0f, 260.0f, 5.0f, 11.0f, 0.65f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 16.0f, 145.0f, 0.50f);
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 8.0f;
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 24.0f};
                ft.text = isPotato ? "SPUDOW!!" : "KABOOM!!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 26;
                ft.maxLife = 1.0f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::JalapenoBurned: {
                float ry = ZombieSimulation::GetCellCenter(ev.value, 4).y;
                for (int c = 0; c < COLS; c += 2) {
                    particles_.EmitBurst({LAWN_LEFT + (c + 0.5f) * CELL_W, ry}, {255, 118, 36, 255},
                                         12, 40.0f, 180.0f, 4.5f, 9.5f, 0.55f, ParticleShape::Star);
                }
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.30f;
                shakeIntensity_ = 7.5f;
                FloatingText ft;
                ft.pos = {ev.pos.x, ry - 26.0f};
                ft.text = sim_.HasFog() ? "API JALAPENO! KABUT HILANG!" : "JALAPENO FIRE!!";
                ft.color = {255, 188, 62, 255};
                ft.fontSize = 24;
                ft.maxLife = 1.15f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::PeaFired:
                AudioManager::PlaySfx(SfxType::LaserPew);
                break;

            case ZombieEventType::HeroAttacked:
                AudioManager::PlaySfx(SfxType::FightHitLight);
                break;

            case ZombieEventType::ZombieHit:
                particles_.EmitBurst(ev.pos, {132, 224, 96, 255}, 4, 30.0f, 95.0f, 2.5f, 4.5f, 0.22f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyHit);
                break;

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
    DrawFogOverlay();
    DrawSunOrbs();
    particles_.Draw();
    DrawFloatingTexts();
    rlPopMatrix();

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
    switch (biome) {
        case LawnBiome::Day:
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   {112, 206, 252, 255}, {122, 212, 86, 255});
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.55f),
                          static_cast<int>(r.width), static_cast<int>(r.height * 0.45f), {98, 192, 68, 255});
            DrawCircleV({r.x + r.width - 24.0f, r.y + 20.0f}, 12.0f, Palette::UI_GOLD);
            break;
        case LawnBiome::Night:
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   {28, 36, 76, 255}, {44, 72, 68, 255});
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.55f),
                          static_cast<int>(r.width), static_cast<int>(r.height * 0.45f), {46, 98, 66, 255});
            DrawCircleV({r.x + r.width - 24.0f, r.y + 20.0f}, 11.0f, {246, 240, 198, 255});
            DrawCircleV({r.x + r.width - 19.0f, r.y + 17.0f}, 9.0f, {28, 36, 76, 255});
            DrawRectangleRounded({r.x + 24.0f, r.y + r.height * 0.48f, 18.0f, 22.0f}, 0.45f, 4, {132, 138, 152, 255});
            break;
        case LawnBiome::Pool:
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   {112, 212, 255, 255}, {92, 196, 72, 255});
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.52f),
                          static_cast<int>(r.width), static_cast<int>(r.height * 0.30f), {48, 174, 232, 255});
            DrawEllipse(static_cast<int>(r.x + r.width * 0.5f + std::sin(time * 2.0f) * 3.0f),
                        static_cast<int>(r.y + r.height * 0.67f), 14.0f, 6.0f, {74, 198, 78, 255});
            break;
        case LawnBiome::Fog:
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   {32, 46, 72, 255}, {48, 108, 106, 255});
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.56f),
                          static_cast<int>(r.width), static_cast<int>(r.height * 0.26f), {42, 118, 146, 255});
            DrawCircleV({r.x + r.width * 0.72f, r.y + r.height * 0.55f}, 24.0f, ColorAlpha({216, 236, 240, 255}, 0.55f));
            DrawCircleV({r.x + r.width * 0.85f, r.y + r.height * 0.68f}, 20.0f, ColorAlpha({216, 236, 240, 255}, 0.50f));
            break;
        case LawnBiome::Roof:
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   {244, 142, 74, 255}, {252, 206, 118, 255});
            DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height * 0.52f),
                          static_cast<int>(r.width), static_cast<int>(r.height * 0.48f), {184, 88, 62, 255});
            for (int x = 0; x < static_cast<int>(r.width); x += 18) {
                DrawLineEx({r.x + x, r.y + r.height * 0.52f}, {r.x + x, r.y + r.height}, 1.5f, ColorAlpha(Palette::INK, 0.25f));
            }
            break;
    }
    DrawRectangleLinesEx(r, 2.0f, Palette::INK);
}

void ZombieScene::DrawPvzMainMenu(const InputManager& input) const {
    // Classic PvZ 1 Illustrated Backyard + Twilight Cemetery Hill Composition!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {84, 178, 246, 255}, {162, 224, 168, 255});

    // Soft clouds drifting across the upper sky
    for (int i = 0; i < 4; ++i) {
        float cx = std::fmod(120.0f + i * 340.0f + visualTime_ * (8.0f + i * 2.0f), SCREEN_WIDTH + 220.0f) - 110.0f;
        float cy = 78.0f + (i % 2) * 38.0f;
        DrawCircleV({cx, cy}, 34.0f, ColorAlpha(WHITE, 0.82f));
        DrawCircleV({cx + 30.0f, cy + 6.0f}, 26.0f, ColorAlpha(WHITE, 0.82f));
        DrawCircleV({cx - 28.0f, cy + 8.0f}, 24.0f, ColorAlpha(WHITE, 0.82f));
    }

    // Rolling grassy hill on left + moody mossy cemetery mound on right (classic PvZ layout!)
    DrawEllipse(280, 620, 560.0f, 250.0f, {92, 186, 68, 255});
    DrawEllipse(980, 640, 460.0f, 280.0f, {62, 114, 62, 255});
    DrawEllipse(960, 660, 430.0f, 220.0f, {52, 92, 56, 255});

    // Cozy cartoon house silhouette on far-left
    DrawRectangleRounded({-18.0f, 210.0f, 210.0f, 340.0f}, 0.08f, 6, {244, 226, 188, 255});
    DrawRectangleRoundedLinesEx({-18.0f, 210.0f, 210.0f, 340.0f}, 0.08f, 6, 3.0f, Palette::INK);
    DrawTriangle({-40.0f, 224.0f}, {228.0f, 224.0f}, {92.0f, 128.0f}, {222, 82, 72, 255});
    DrawLineEx({-40.0f, 224.0f}, {92.0f, 128.0f}, 3.5f, Palette::INK);
    DrawLineEx({92.0f, 128.0f}, {228.0f, 224.0f}, 3.5f, Palette::INK);
    DrawRectangleRounded({64.0f, 354.0f, 68.0f, 124.0f}, 0.14f, 6, Palette::WOOD_MID);
    DrawRectangleRoundedLinesEx({64.0f, 354.0f, 68.0f, 124.0f}, 0.14f, 6, 2.6f, Palette::INK);
    DrawCircleV({118.0f, 418.0f}, 4.5f, Palette::UI_GOLD);

    // Top-left Back to Playground button
    Rectangle backBtn{22.0f, 20.0f, 178.0f, 44.0f};
    bool bh = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn, bh ? Color{252, 168, 72, 255} : Color{226, 128, 52, 255},
                             {174, 82, 28, 255}, bh ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 16, WHITE, Palette::INK, 1);

    // Classic Wooden PvZ Welcome Signboard on Left!
    Rectangle sign{214.0f, 46.0f, 416.0f, 206.0f};
    DrawRectangleRounded({sign.x + 194.0f, sign.y + sign.height - 6.0f, 26.0f, 220.0f}, 0.2f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx({sign.x + 194.0f, sign.y + sign.height - 6.0f, 26.0f, 220.0f}, 0.2f, 4, 2.5f, Palette::INK);
    UIHelper::DrawWoodBanner(sign, 0.16f);
    UIHelper::DrawCenteredOutlinedText("KEBUN ZOMBIE", static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(sign.y + 16.0f), 36, Palette::UI_GOLD, {56, 26, 12, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Edisi Klasik PvZ - Tupi (Tupai) & Rara (Kelinci)",
                                       static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(sign.y + 62.0f), 14, {255, 242, 204, 255}, Palette::INK, 1);

    // Live Progress Stats on the Welcome Sign!
    const auto& save = SaveManager::Get();
    int advCleared = SaveManager::CountZombieAdventureCleared();
    int survCleared = SaveManager::CountZombieSurvivalCleared();
    char prog1[80], prog2[80];
    std::snprintf(prog1, sizeof(prog1), "Petualangan: %d / 50 Level  (Aktif: %s)",
                  advCleared, GetAdventureLevelSpec(save.zombieAdventureMaxLevel).code);
    std::snprintf(prog2, sizeof(prog2), "Survival: %d / 11 Mode  |  Rekor Endless: B%d",
                  survCleared, save.stats.zombieEndlessBestFlag);

    Rectangle statCard{sign.x + 22.0f, sign.y + 98.0f, sign.width - 44.0f, 84.0f};
    UIHelper::DrawPanel(statCard, ColorAlpha(Palette::UI_PANEL, 0.88f), Palette::UI_GOLD, 0.20f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(prog1, static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(statCard.y + 14.0f), 15, Palette::UI_GREEN, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(prog2, static_cast<int>(sign.x + sign.width * 0.5f),
                                       static_cast<int>(statCard.y + 46.0f), 14, Palette::UI_GOLD, Palette::INK, 1);

    // Animated Heroes & Iconic Plants standing proudly on the lawn!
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

    // Iconic Classic PvZ Stone Tombstone Monument Container on Right!
    Rectangle monument{676.0f, 74.0f, 544.0f, 566.0f};
    DrawRectangleRounded({monument.x + 8.0f, monument.y + 10.0f, monument.width, monument.height},
                         0.16f, 10, ColorAlpha(Palette::INK, 0.38f));
    DrawRectangleRounded(monument, 0.16f, 10, {118, 124, 134, 255});
    DrawRectangleRounded({monument.x + 10.0f, monument.y + 10.0f, monument.width - 20.0f, monument.height - 20.0f},
                         0.14f, 10, {96, 102, 114, 255});
    DrawRectangleRoundedLinesEx(monument, 0.16f, 10, 4.0f, Palette::INK);

    // Decorative moss patches & carved header on Tombstone top
    DrawEllipse(static_cast<int>(monument.x + 86.0f), static_cast<int>(monument.y + 18.0f), 46.0f, 12.0f, {78, 148, 68, 255});
    DrawEllipse(static_cast<int>(monument.x + monument.width - 92.0f), static_cast<int>(monument.y + 22.0f), 52.0f, 14.0f, {72, 138, 64, 255});
    UIHelper::DrawCenteredOutlinedText("MENU KEBUN ZOMBIE", static_cast<int>(monument.x + monument.width * 0.5f),
                                       static_cast<int>(monument.y + 34.0f), 28, Palette::UI_GOLD, Palette::INK, 3);
    UIHelper::DrawCenteredText("Pilih mode seperti PvZ Klasik - Co-op 2 Pemain!",
                               static_cast<int>(monument.x + monument.width * 0.5f),
                               static_cast<int>(monument.y + 70.0f), 14, {226, 232, 240, 255});

    // 4 Carved Stone Tombstone Menu Buttons!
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
        "Info 8 Tanaman Kebun & 7 Jenis Zombie termasuk Dr. Zomboss"
    };
    const Color accents[4] = {
        {102, 220, 76, 255},
        {248, 148, 52, 255},
        {76, 198, 250, 255},
        {214, 152, 252, 255}
    };

    for (int i = 0; i < 4; ++i) {
        bool sel = (pvzMenuSel_ == i);
        Rectangle r = GetPvzTombBtnRect(i);
        float shiftX = sel ? -6.0f : 0.0f;
        Rectangle br{r.x + shiftX, r.y, r.width, r.height};

        Color topC = sel ? Color{154, 166, 156, 255} : Color{128, 134, 144, 255};
        Color botC = sel ? Color{82, 108, 86, 255}   : Color{78, 84, 96, 255};
        UIHelper::DrawGlossyRect(br, topC, botC, sel ? Palette::UI_GOLD : Palette::INK, 0.22f, sel ? 3.8f : 2.6f);

        // Glowing carved left icon pill
        DrawCircleV({br.x + 36.0f, br.y + br.height * 0.5f}, 18.0f, Palette::INK);
        DrawCircleV({br.x + 36.0f, br.y + br.height * 0.5f}, 15.0f, accents[i]);
        const char* iconTxt[4] = {"50", "11", "M", "A"};
        UIHelper::DrawCenteredOutlinedText(iconTxt[i], static_cast<int>(br.x + 36.0f),
                                           static_cast<int>(br.y + br.height * 0.5f - 8.0f), 15, WHITE, Palette::INK, 1);

        int titleSize = (i == 0) ? 24 : 21;
        UIHelper::DrawOutlinedText(titles[i], static_cast<int>(br.x + 68.0f),
                                   static_cast<int>(br.y + (i == 0 ? 22.0f : 14.0f)),
                                   titleSize, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 2);
        UIHelper::DrawTextSmooth(subs[i], static_cast<int>(br.x + 68.0f),
                                 static_cast<int>(br.y + (i == 0 ? 58.0f : 46.0f)), 13,
                                 sel ? Color{234, 255, 224, 255} : Color{214, 222, 232, 255});
    }

    // Bottom hint strip
    DrawRectangle(0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, 42, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Atas/Bawah/Mouse: Pilih Menu  |  [X]/F/K/Enter/Klik: Masuk  |  [Bulat]/Esc: Kembali ke Taman",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawAdventureSelect(const InputManager& input) const {
    LawnBiome curBiome = static_cast<LawnBiome>(advWorldTab_);
    Color bgTop = (curBiome == LawnBiome::Night || curBiome == LawnBiome::Fog)
                      ? Color{22, 30, 56, 255}
                      : ((curBiome == LawnBiome::Roof) ? Color{96, 48, 38, 255} : Color{32, 68, 44, 255});
    Color bgBot = {20, 30, 38, 255};
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, bgTop, bgBot);

    // Top Navigation Bar
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    UIHelper::DrawGlossyRect(backBtn, input.IsMouseHovered(backBtn) ? Color{248, 158, 68, 255} : Color{186, 108, 48, 255},
                             {112, 60, 26, 255}, WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    Rectangle unlockBtn{SCREEN_WIDTH - 244.0f, 20.0f, 222.0f, 44.0f};
    UIHelper::DrawGlossyRect(unlockBtn, advUnlockAll_ ? Color{76, 198, 92, 255} : Color{72, 92, 126, 255},
                             advUnlockAll_ ? Color{44, 136, 58, 255} : Color{46, 58, 84, 255},
                             advUnlockAll_ ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText(advUnlockAll_ ? "BUKA SEMUA 50: AKTIF" : "BUKA SEMUA 50: OFF",
                                       static_cast<int>(unlockBtn.x + unlockBtn.width * 0.5f),
                                       static_cast<int>(unlockBtn.y + 12.0f), 13, WHITE, Palette::INK, 1);

    // Center Header Plaque
    Rectangle hdr{258.0f, 12.0f, 764.0f, 86.0f};
    UIHelper::DrawWoodBanner(hdr, 0.22f);
    UIHelper::DrawCenteredOutlinedText("PETUALANGAN KEBUN ZOMBIE - 50 LEVEL (1-1 s/d 5-10)",
                                       SCREEN_WIDTH / 2, 24, 24, Palette::UI_GOLD, Palette::INK, 2);
    char progBuf[96];
    std::snprintf(progBuf, sizeof(progBuf), "Tamat: %d / 50 Level  |  Level Terbuka: %s  |  Ganti Dunia: Q/E atau L1/R1",
                  SaveManager::CountZombieAdventureCleared(),
                  GetAdventureLevelSpec(SaveManager::Get().zombieAdventureMaxLevel).code);
    UIHelper::DrawCenteredOutlinedText(progBuf, SCREEN_WIDTH / 2, 62, 13, {255, 242, 206, 255}, Palette::INK, 1);

    // 5 World Biome Tabs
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
        UIHelper::DrawGlossyRect(r, active ? acc : Color{48, 58, 76, 255},
                                 active ? ColorBrightness(acc, -0.35f) : Color{32, 38, 52, 255},
                                 active ? Palette::UI_GOLD : ColorAlpha(acc, 0.6f), 0.30f, active ? 3.0f : 1.6f);
        UIHelper::DrawCenteredOutlinedText(tabNames[w], static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 14.0f), 13, active ? WHITE : Color{206, 216, 228, 255},
                                           Palette::INK, 1);
    }

    // 2x5 Grid of 10 Levels in the Selected World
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

        UIHelper::DrawPanel(r, unlocked ? Color{36, 48, 64, 248} : Color{32, 34, 42, 228},
                            sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : (unlocked ? acc : Color{86, 92, 106, 255})),
                            0.14f, sel ? 3.5f : 2.0f);

        // Mini biome preview banner inside card
        Rectangle thumb{r.x + 10.0f, r.y + 10.0f, r.width - 20.0f, 64.0f};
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
            UIHelper::DrawCenteredOutlinedText("TAMAT!", static_cast<int>(donePill.x + 35.0f),
                                               static_cast<int>(donePill.y + 4.0f), 11, WHITE, Palette::INK, 1);
        } else if (sp.isBossLevel) {
            Rectangle bossPill{thumb.x + thumb.width - 74.0f, thumb.y + 8.0f, 66.0f, 22.0f};
            DrawRectangleRounded(bossPill, 0.5f, 4, Palette::UI_RED);
            UIHelper::DrawCenteredOutlinedText("BOSS!", static_cast<int>(bossPill.x + 33.0f),
                                               static_cast<int>(bossPill.y + 4.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
        } else if (!unlocked) {
            UIHelper::DrawCenteredOutlinedText("TERKUNCI", static_cast<int>(thumb.x + thumb.width * 0.5f),
                                               static_cast<int>(thumb.y + 38.0f), 13, Palette::UI_MUTED, Palette::INK, 1);
        }

        UIHelper::DrawCenteredOutlinedText(sp.subtitle, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 84.0f), 13,
                                           sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);

        char flagTxt[40];
        std::snprintf(flagTxt, sizeof(flagTxt), "%d Bendera  |  Sun Awal %d", sp.totalFlags, sp.startingSun);
        UIHelper::DrawCenteredText(flagTxt, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 112.0f), 11, {196, 214, 234, 255});

        Rectangle playBtn{r.x + 16.0f, r.y + r.height - 46.0f, r.width - 32.0f, 34.0f};
        UIHelper::DrawMenuButton(playBtn, unlocked ? (sel ? "MAIN SEKARANG!" : "PILIH") : "TERKUNCI",
                                 sel && unlocked, unlocked ? acc : Color{82, 86, 98, 255}, visualTime_);
    }

    // Bottom Helper Strip
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Panah/D-Pad/Mouse: Pilih Level (1-1..5-10)  |  Q/E / L1/R1: Ganti 5 Dunia  |  Klik 'BUKA SEMUA 50' untuk bebas pilih!",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawSurvivalSelect(const InputManager& input) const {
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {36, 48, 38, 255}, {20, 26, 36, 255});

    // Top Navigation Bar
    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    UIHelper::DrawGlossyRect(backBtn, input.IsMouseHovered(backBtn) ? Color{248, 158, 68, 255} : Color{186, 108, 48, 255},
                             {112, 60, 26, 255}, WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    Rectangle hdr{244.0f, 12.0f, 792.0f, 84.0f};
    UIHelper::DrawWoodBanner(hdr, 0.22f);
    UIHelper::DrawCenteredOutlinedText("SURVIVAL KLASIK - 11 PILIHAN MODE", SCREEN_WIDTH / 2, 22, 28,
                                       Palette::UI_GOLD, Palette::INK, 2);
    char sProg[96];
    std::snprintf(sProg, sizeof(sProg), "Selesai: %d / 11 Survival  |  5 Normal (5 Bendera)  +  5 Keras (10 Bendera)  +  Kolam Endless!",
                  SaveManager::CountZombieSurvivalCleared());
    UIHelper::DrawCenteredOutlinedText(sProg, SCREEN_WIDTH / 2, 60, 13, {255, 242, 206, 255}, Palette::INK, 1);

    // Row section labels
    UIHelper::DrawOutlinedText("SURVIVAL NORMAL (5 BENDERA)", 86, 108, 15, Palette::UI_GREEN, Palette::INK, 1);
    UIHelper::DrawOutlinedText("SURVIVAL KERAS / HARD (10 BENDERA + GARGANTUAR)", 86, 308, 15, {255, 138, 72, 255}, Palette::INK, 1);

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
        Color acc = sp.isEndless ? Palette::UI_GOLD : (sp.isHard ? Color{246, 108, 56, 255} : GetBiomeAccent(sp.biome));

        UIHelper::DrawPanel(r, sp.isEndless ? Color{58, 44, 28, 250} : Color{34, 46, 62, 248},
                            sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : acc), 0.14f, sel ? 3.8f : 2.0f);

        if (sp.isEndless) {
            // Iconic #11 Pool Endless Featured Banner Card!
            Rectangle thumb{r.x + 16.0f, r.y + 16.0f, 198.0f, r.height - 32.0f};
            DrawBiomeThumb(sp.biome, thumb, visualTime_);
            UIHelper::DrawTrophyIcon({thumb.x + thumb.width * 0.5f, thumb.y + 48.0f}, 1.25f, Palette::UI_GOLD);

            UIHelper::DrawOutlinedText("#11  SURVIVAL: KOLAM TANPA BATAS (ENDLESS)",
                                       static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 18.0f),
                                       23, Palette::UI_GOLD, Palette::INK, 2);
            UIHelper::DrawTextSmooth("Mode legendaris PvZ Klasik! Gelombang bendera tanpa batas, Gargantuar, +125 Sun tiap bendera, & perbaikan Pemotong Rumput!",
                                     static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 52.0f), 13, WHITE);

            char recBuf[64];
            std::snprintf(recBuf, sizeof(recBuf), "REKOR TERBAIK: %d BENDERA BERTAHAN", bestF);
            UIHelper::DrawOutlinedText(recBuf, static_cast<int>(r.x + 232.0f), static_cast<int>(r.y + 82.0f),
                                       16, Palette::UI_GREEN, Palette::INK, 1);

            Rectangle goBtn{r.x + r.width - 256.0f, r.y + r.height - 54.0f, 238.0f, 40.0f};
            UIHelper::DrawMenuButton(goBtn, "MAIN ENDLESS", sel, {248, 128, 46, 255}, visualTime_);
            continue;
        }

        // Standard 10 Survival Cards (5 Normal + 5 Hard)
        Rectangle thumb{r.x + 10.0f, r.y + 10.0f, r.width - 20.0f, 64.0f};
        DrawBiomeThumb(sp.biome, thumb, visualTime_);

        char numBadge[12];
        std::snprintf(numBadge, sizeof(numBadge), "#%d", i + 1);
        UIHelper::DrawOutlinedText(numBadge, static_cast<int>(thumb.x + 8.0f), static_cast<int>(thumb.y + 6.0f),
                                   16, Palette::UI_GOLD, Palette::INK, 1);

        if (cleared) {
            Rectangle donePill{thumb.x + thumb.width - 74.0f, thumb.y + 6.0f, 66.0f, 20.0f};
            DrawRectangleRounded(donePill, 0.5f, 4, Palette::UI_GREEN);
            UIHelper::DrawCenteredOutlinedText("MENANG!", static_cast<int>(donePill.x + 33.0f),
                                               static_cast<int>(donePill.y + 3.0f), 10, WHITE, Palette::INK, 1);
        } else if (sp.isHard) {
            Rectangle hPill{thumb.x + thumb.width - 66.0f, thumb.y + 6.0f, 58.0f, 20.0f};
            DrawRectangleRounded(hPill, 0.5f, 4, Palette::UI_RED);
            UIHelper::DrawCenteredOutlinedText("KERAS", static_cast<int>(hPill.x + 29.0f),
                                               static_cast<int>(hPill.y + 3.0f), 10, Palette::UI_GOLD, Palette::INK, 1);
        }

        UIHelper::DrawCenteredOutlinedText(sp.shortName, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 82.0f), 16, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);

        char infoTxt[48];
        std::snprintf(infoTxt, sizeof(infoTxt), "%d Bendera  |  Rekor: %d/%d", sp.targetFlags, std::min(bestF, sp.targetFlags), sp.targetFlags);
        UIHelper::DrawCenteredText(infoTxt, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 106.0f), 11, {202, 220, 236, 255});

        Rectangle btn{r.x + 14.0f, r.y + r.height - 40.0f, r.width - 28.0f, 30.0f};
        UIHelper::DrawMenuButton(btn, sel ? "MULAI!" : "PILIH", sel, acc, visualTime_);
    }

    DrawRectangle(0, SCREEN_HEIGHT - 42, SCREEN_WIDTH, 42, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Panah/D-Pad/Mouse: Pilih 1 dari 11 Survival  |  [X]/F/K/Enter/Klik: Mulai  |  [Bulat]/Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawAlmanac(const InputManager& input) const {
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {56, 42, 30, 255}, {34, 28, 24, 255});

    Rectangle backBtn{22.0f, 20.0f, 188.0f, 44.0f};
    UIHelper::DrawGlossyRect(backBtn, input.IsMouseHovered(backBtn) ? Color{248, 158, 68, 255} : Color{186, 108, 48, 255},
                             {112, 60, 26, 255}, WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< MENU ZOMBIE", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 15, WHITE, Palette::INK, 1);

    UIHelper::DrawCenteredOutlinedText("ALMANAK KEBUN ZOMBIE", SCREEN_WIDTH / 2, 22, 32, Palette::UI_GOLD, Palette::INK, 3);

    Rectangle tab0{280.0f, 94.0f, 340.0f, 46.0f};
    Rectangle tab1{660.0f, 94.0f, 340.0f, 46.0f};
    UIHelper::DrawMenuButton(tab0, "TANAMAN KEBUN (8)", almanacTab_ == 0, Palette::UI_GREEN, visualTime_);
    UIHelper::DrawMenuButton(tab1, "ENSAIKLOPEDIA ZOMBIE (7)", almanacTab_ == 1, Palette::UI_RED, visualTime_);

    int maxItems = (almanacTab_ == 0) ? PLANT_COUNT : ZOMBIE_TYPE_COUNT;
    for (int i = 0; i < maxItems; ++i) {
        int col = i % 2;
        int row = i / 2;
        Rectangle card{72.0f + col * 244.0f, 162.0f + row * 124.0f, 228.0f, 112.0f};
        bool sel = (almanacSel_ == i);
        UIHelper::DrawPanel(card, sel ? Color{68, 86, 62, 250} : Color{42, 48, 58, 240},
                            sel ? Palette::UI_GOLD : Palette::WOOD_LIGHT, 0.14f, sel ? 3.4f : 1.8f);
        if (almanacTab_ == 0) {
            const auto& sp = GetPlantSpec(static_cast<PlantType>(i));
            DrawPlantArt(sp.type, {card.x + 48.0f, card.y + 56.0f}, 0.85f, visualTime_ * 2.8f + i, 1.0f, true);
            UIHelper::DrawOutlinedText(sp.shortName, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 24.0f),
                                       16, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
            char cBuf[24];
            std::snprintf(cBuf, sizeof(cBuf), "%d SUN", sp.sunCost);
            UIHelper::DrawTextSmooth(cBuf, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 56.0f), 14, Palette::UI_GOLD);
        } else {
            const auto& zs = GetZombieInfoSpec(static_cast<ZombieType>(i));
            DrawZombiePreviewArt(zs.type, {card.x + 48.0f, card.y + 62.0f}, 0.72f, visualTime_ * 3.0f + i);
            UIHelper::DrawOutlinedText(zs.name, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 24.0f),
                                       14, sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
            char hBuf[24];
            std::snprintf(hBuf, sizeof(hBuf), "HP: %.0f", zs.baseHp);
            UIHelper::DrawTextSmooth(hBuf, static_cast<int>(card.x + 92.0f), static_cast<int>(card.y + 56.0f), 13, Palette::UI_RED);
        }
    }

    // Right Detail Showcase Card
    Rectangle det{596.0f, 162.0f, 612.0f, 484.0f};
    UIHelper::DrawWoodBanner({det.x - 6.0f, det.y - 6.0f, det.width + 12.0f, det.height + 12.0f}, 0.10f);
    UIHelper::DrawPanel(det, Palette::UI_PANEL, Palette::UI_GOLD, 0.10f, 2.6f);

    Rectangle stageBox{det.x + 28.0f, det.y + 24.0f, det.width - 56.0f, 210.0f};
    DrawBiomeThumb(almanacTab_ == 0 ? LawnBiome::Day : LawnBiome::Night, stageBox, visualTime_);

    if (almanacTab_ == 0) {
        const auto& sp = GetPlantSpec(static_cast<PlantType>(almanacSel_));
        DrawPlantArt(sp.type, {stageBox.x + stageBox.width * 0.5f, stageBox.y + 120.0f}, 2.0f, visualTime_ * 3.0f, 1.0f, true);
        UIHelper::DrawCenteredOutlinedText(sp.name, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 252.0f), 28, Palette::UI_GOLD, Palette::INK, 2);
        UIHelper::DrawCenteredText(sp.desc, static_cast<int>(det.x + det.width * 0.5f),
                                   static_cast<int>(det.y + 300.0f), 15, WHITE);
        char stBuf[96];
        std::snprintf(stBuf, sizeof(stBuf), "Biaya: %d Sun   |   HP: %.0f   |   Isi Ulang: %.1f detik",
                      sp.sunCost, sp.maxHp, sp.cooldown);
        UIHelper::DrawCenteredOutlinedText(stBuf, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 356.0f), 16, Palette::UI_GREEN, Palette::INK, 1);
    } else {
        const auto& zs = GetZombieInfoSpec(static_cast<ZombieType>(almanacSel_));
        DrawZombiePreviewArt(zs.type, {stageBox.x + stageBox.width * 0.5f, stageBox.y + 126.0f}, 1.45f, visualTime_ * 3.0f);
        UIHelper::DrawCenteredOutlinedText(zs.name, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 252.0f), 28, Palette::UI_GOLD, Palette::INK, 2);
        UIHelper::DrawCenteredText(zs.desc, static_cast<int>(det.x + det.width * 0.5f),
                                   static_cast<int>(det.y + 300.0f), 15, WHITE);
        char stBuf[96];
        std::snprintf(stBuf, sizeof(stBuf), "HP Dasar: %.0f   |   Kecepatan: %.0f px/s", zs.baseHp, zs.baseSpeed);
        UIHelper::DrawCenteredOutlinedText(stBuf, static_cast<int>(det.x + det.width * 0.5f),
                                           static_cast<int>(det.y + 356.0f), 16, Palette::UI_AMBER, Palette::INK, 1);
    }
}

// ============================================================================
// 5-BIOME BACKYARD & ENTITY RENDERING
// ============================================================================
void ZombieScene::DrawBackyard() const {
    LawnBiome biome = sim_.GetBiome();
    bool isNight = (biome == LawnBiome::Night || biome == LawnBiome::Fog);
    bool isRoof  = (biome == LawnBiome::Roof);

    // Porch & House Wall on Left
    Color porchCol = isRoof ? Color{148, 86, 62, 255}
                   : (isNight ? Color{102, 86, 72, 255} : Color{186, 146, 102, 255});
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), static_cast<int>(LAWN_LEFT), static_cast<int>(ROWS * CELL_H + 28), porchCol);
    for (int y = static_cast<int>(LAWN_TOP); y < static_cast<int>(LAWN_BOTTOM); y += 26) {
        DrawLineEx({0.0f, static_cast<float>(y)}, {LAWN_LEFT, static_cast<float>(y)}, 1.6f, ColorAlpha(Palette::WOOD_DARK, 0.30f));
    }

    Color wallCol = isNight ? Color{154, 148, 138, 255} : Color{242, 224, 188, 255};
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), 108, static_cast<int>(ROWS * CELL_H + 28), wallCol);
    DrawLineEx({108.0f, LAWN_TOP - 14.0f}, {108.0f, LAWN_BOTTOM + 14.0f}, 4.0f, Palette::INK);
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), 56, static_cast<int>(ROWS * CELL_H + 28),
                  isNight ? Color{134, 58, 62, 255} : Color{224, 86, 76, 255});
    DrawLineEx({56.0f, LAWN_TOP - 14.0f}, {56.0f, LAWN_BOTTOM + 14.0f}, 3.0f, Palette::INK);

    Rectangle door{64.0f, LAWN_TOP + 2 * CELL_H + 14.0f, 44.0f, 74.0f};
    DrawRectangleRounded(door, 0.16f, 4, Palette::WOOD_MID);
    DrawRectangleRoundedLinesEx(door, 0.16f, 4, 2.4f, Palette::INK);
    DrawCircleV({door.x + door.width - 10.0f, door.y + door.height * 0.5f}, 3.6f, Palette::UI_GOLD);

    // Right-side street / roof drop edge
    Color streetCol = isRoof ? Color{224, 138, 76, 255}
                    : (isNight ? Color{78, 84, 98, 255} : Color{156, 152, 142, 255});
    DrawRectangle(static_cast<int>(LAWN_RIGHT), static_cast<int>(LAWN_TOP - 14),
                  SCREEN_WIDTH - static_cast<int>(LAWN_RIGHT), static_cast<int>(ROWS * CELL_H + 28), streetCol);
    for (int y = static_cast<int>(LAWN_TOP); y < static_cast<int>(LAWN_BOTTOM); y += 48) {
        DrawLineEx({LAWN_RIGHT, static_cast<float>(y)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(y)},
                   2.0f, ColorAlpha(Palette::INK, 0.20f));
    }

    // 5x9 Biome-Specific Lawn Tiles!
    for (int r = 0; r < ROWS; ++r) {
        bool isPoolRow = (sim_.HasPoolLane() && r == POOL_ROW);
        for (int c = 0; c < COLS; ++c) {
            Rectangle tile{LAWN_LEFT + c * CELL_W, LAWN_TOP + r * CELL_H, CELL_W, CELL_H};
            bool even = ((r + c) % 2 == 0);
            Color gCol;
            if (isPoolRow) {
                gCol = isNight ? (even ? Color{36, 108, 148, 255} : Color{30, 96, 136, 255})
                               : (even ? Color{56, 184, 238, 255} : Color{44, 168, 224, 255});
            } else if (isRoof) {
                gCol = even ? Color{196, 104, 72, 255} : Color{176, 88, 60, 255};
            } else if (isNight) {
                gCol = even ? Color{56, 118, 74, 255} : Color{46, 102, 66, 255};
            } else {
                gCol = even ? Color{116, 206, 82, 255} : Color{96, 186, 68, 255};
            }
            DrawRectangleRec(tile, gCol);

            if (isPoolRow) {
                // Shimmering animated water ripples!
                float rx = tile.x + 24.0f + std::sin(visualTime_ * 2.4f + c * 1.1f) * 8.0f;
                DrawLineEx({rx, tile.y + 34.0f}, {rx + 32.0f, tile.y + 34.0f}, 2.4f, ColorAlpha(WHITE, 0.40f));
                DrawLineEx({rx + 14.0f, tile.y + 70.0f}, {rx + 46.0f, tile.y + 70.0f}, 2.0f, ColorAlpha(WHITE, 0.30f));
            } else if (isRoof) {
                // Shingle tile ridges
                DrawLineEx({tile.x + 4.0f, tile.y + 34.0f}, {tile.x + tile.width - 4.0f, tile.y + 34.0f}, 1.5f, ColorAlpha(Palette::INK, 0.16f));
                DrawLineEx({tile.x + 4.0f, tile.y + 68.0f}, {tile.x + tile.width - 4.0f, tile.y + 68.0f}, 1.5f, ColorAlpha(Palette::INK, 0.16f));
            } else if ((r * 7 + c * 3) % 3 == 0) {
                Vector2 g{tile.x + 20.0f + ((c * 19) % 50), tile.y + 74.0f};
                Color tuftC = isNight ? Color{38, 86, 56, 255} : Color{78, 162, 54, 255};
                DrawLineEx(g, {g.x - 4.0f, g.y - 7.0f}, 2.0f, tuftC);
                DrawLineEx(g, {g.x + 3.0f, g.y - 8.0f}, 2.0f, tuftC);
            }
        }
        if (isPoolRow) {
            // Crisp poolside stone curbing top & bottom of Row 2!
            DrawRectangle(static_cast<int>(LAWN_LEFT), static_cast<int>(LAWN_TOP + r * CELL_H),
                          static_cast<int>(COLS * CELL_W), 6, {226, 224, 212, 255});
            DrawRectangle(static_cast<int>(LAWN_LEFT), static_cast<int>(LAWN_TOP + (r + 1) * CELL_H - 6),
                          static_cast<int>(COLS * CELL_W), 6, {226, 224, 212, 255});
        }
    }

    // Gentle glowing fireflies in Night / Fog!
    if (isNight) {
        for (int i = 0; i < 8; ++i) {
            float fx = LAWN_LEFT + 80.0f + std::fmod(i * 127.0f + visualTime_ * 14.0f, COLS * CELL_W - 140.0f);
            float fy = LAWN_TOP + 60.0f + std::sin(visualTime_ * 1.8f + i * 1.7f) * 180.0f + 160.0f;
            float a = 0.35f + 0.5f * std::fabs(std::sin(visualTime_ * 3.5f + i));
            DrawCircleV({fx, fy}, 4.5f, ColorAlpha({224, 255, 132, 255}, a));
        }
    }

    // Top & bottom trim
    Color fenceC = isRoof ? Color{144, 68, 48, 255} : (isNight ? Color{154, 162, 174, 255} : Color{246, 240, 224, 255});
    DrawRectangleRounded({LAWN_LEFT - 10.0f, LAWN_TOP - 12.0f, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, fenceC);
    DrawRectangleRoundedLinesEx({LAWN_LEFT - 10.0f, LAWN_TOP - 12.0f, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, 2.2f, Palette::INK);
    DrawRectangleRounded({LAWN_LEFT - 10.0f, LAWN_BOTTOM, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, fenceC);
    DrawRectangleRoundedLinesEx({LAWN_LEFT - 10.0f, LAWN_BOTTOM, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, 2.2f, Palette::INK);
}

void ZombieScene::DrawGraves() const {
    for (const auto& g : sim_.GetGraves()) {
        Vector2 c = ZombieSimulation::GetCellCenter(g.row, g.col);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 26.0f), 28.0f, 10.0f, ColorAlpha(Palette::INK, 0.38f));
        Rectangle stone{c.x - 22.0f, c.y - 26.0f, 44.0f, 52.0f};
        DrawRectangleRounded(stone, 0.45f, 6, {126, 132, 144, 255});
        DrawRectangleRoundedLinesEx(stone, 0.45f, 6, 2.4f, Palette::INK);
        UIHelper::DrawCenteredOutlinedText("RIP", static_cast<int>(c.x), static_cast<int>(c.y - 12.0f), 12, {74, 80, 92, 255}, Palette::INK, 1);
    }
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
        PlantType sel = static_cast<PlantType>(h.selectedPlant);
        int effCost = sim_.GetEffectivePlantCost(sel, h.hoverRow);
        bool blockedGrave = sim_.HasGraveAt(h.hoverRow, h.hoverCol);
        bool canAfford = (!blockedGrave && sim_.GetSun() >= effCost && h.seedCooldowns[static_cast<size_t>(h.selectedPlant)] <= 0.0f);

        float pulse = 0.55f + 0.35f * std::sin(visualTime_ * 8.0f + i * 2.0f);
        DrawRectangleRounded(cell, 0.16f, 6, ColorAlpha(canAfford ? teamCol : Palette::UI_RED, 0.16f));
        DrawRectangleRoundedLinesEx(cell, 0.16f, 6, 3.2f, ColorAlpha(teamCol, pulse));

        bool occupied = blockedGrave;
        for (const auto& pl : sim_.GetPlants()) {
            if (pl.row == h.hoverRow && pl.col == h.hoverCol) {
                occupied = true;
                break;
            }
        }
        if (!occupied && canAfford) {
            Vector2 c = ZombieSimulation::GetCellCenter(h.hoverRow, h.hoverCol);
            DrawCircleV(c, 22.0f, ColorAlpha(GetPlantSpec(sel).accentColor, 0.22f));
            DrawPlantArt(sel, c, 0.65f, visualTime_ * 2.5f, 1.0f, true);
            if (sim_.HasPoolLane() && h.hoverRow == POOL_ROW) {
                UIHelper::DrawCenteredOutlinedText("+25 Teratai", static_cast<int>(c.x), static_cast<int>(c.y + 24.0f),
                                                   10, Palette::UI_GOLD, Palette::INK, 1);
            }
        }
    }
}

void ZombieScene::DrawMowers() const {
    for (const auto& m : sim_.GetMowers()) {
        if (m.state == MowerState::Spent) continue;
        float cy = ZombieSimulation::GetCellCenter(m.row, 0).y + 8.0f;
        float shake = (m.state == MowerState::Running) ? std::sin(visualTime_ * 45.0f) * 2.0f : 0.0f;
        Vector2 p{m.x, cy + shake};
        bool isPoolCleaner = (sim_.HasPoolLane() && m.row == POOL_ROW);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 18.0f), 26.0f, 8.0f, ColorAlpha(Palette::INK, 0.28f));
        DrawLineEx({p.x - 14.0f, p.y - 4.0f}, {p.x - 28.0f, p.y - 24.0f}, 5.5f, Palette::INK);
        DrawLineEx({p.x - 14.0f, p.y - 4.0f}, {p.x - 28.0f, p.y - 24.0f}, 3.0f, {214, 222, 232, 255});
        Rectangle body{p.x - 22.0f, p.y - 10.0f, 44.0f, 22.0f};
        DrawRectangleRounded(body, 0.38f, 6, isPoolCleaner ? Color{56, 174, 246, 255} : Color{236, 56, 66, 255});
        DrawRectangleRounded({body.x + 6.0f, body.y - 8.0f, 24.0f, 12.0f}, 0.4f, 4, {168, 178, 194, 255});
        DrawRectangleRoundedLinesEx(body, 0.38f, 6, 2.5f, Palette::INK);
        DrawCircleV({p.x - 13.0f, p.y + 12.0f}, 8.5f, Palette::INK);
        DrawCircleV({p.x - 13.0f, p.y + 12.0f}, 4.5f, {226, 232, 240, 255});
        DrawCircleV({p.x + 14.0f, p.y + 12.0f}, 8.5f, Palette::INK);
        DrawCircleV({p.x + 14.0f, p.y + 12.0f}, 4.5f, {226, 232, 240, 255});
    }
}

void ZombieScene::DrawPlantArt(PlantType type, Vector2 c, float s, float animPhase, float hpRatio, bool armed) {
    float bob = std::sin(animPhase) * 2.8f * s;
    Vector2 p{c.x, c.y + bob};

    switch (type) {
        case PlantType::Sunflower: {
            DrawLineEx({c.x, c.y + 24.0f * s}, {p.x, p.y + 4.0f * s}, 7.0f * s, Palette::INK);
            DrawLineEx({c.x, c.y + 24.0f * s}, {p.x, p.y + 4.0f * s}, 4.2f * s, {68, 178, 62, 255});
            DrawEllipse(static_cast<int>(c.x - 12.0f * s), static_cast<int>(c.y + 19.0f * s), 11.0f * s, 5.5f * s, {78, 192, 68, 255});
            DrawEllipse(static_cast<int>(c.x + 12.0f * s), static_cast<int>(c.y + 19.0f * s), 11.0f * s, 5.5f * s, {78, 192, 68, 255});
            for (int i = 0; i < 10; ++i) {
                float a = (static_cast<float>(i) / 10.0f) * 2.0f * PI + std::sin(animPhase * 0.5f) * 0.1f;
                Vector2 pt{p.x + std::cos(a) * 19.0f * s, p.y - 6.0f * s + std::sin(a) * 19.0f * s};
                DrawCircleV(pt, 8.8f * s, Palette::INK);
                DrawCircleV(pt, 6.8f * s, {255, 214, 54, 255});
            }
            Vector2 fc{p.x, p.y - 6.0f * s};
            DrawCircleV(fc, 16.0f * s, Palette::INK);
            DrawCircleV(fc, 13.8f * s, {146, 86, 44, 255});
            DrawCircleV({fc.x - 4.8f * s, fc.y - 2.5f * s}, 2.4f * s, Palette::INK);
            DrawCircleV({fc.x + 4.8f * s, fc.y - 2.5f * s}, 2.4f * s, Palette::INK);
            DrawLineEx({fc.x - 5.5f * s, fc.y + 4.5f * s}, {fc.x, fc.y + 7.2f * s}, 2.2f * s, Palette::INK);
            DrawLineEx({fc.x, fc.y + 7.2f * s}, {fc.x + 5.5f * s, fc.y + 4.5f * s}, 2.2f * s, Palette::INK);
            break;
        }

        case PlantType::Peashooter:
        case PlantType::SnowPea:
        case PlantType::Repeater: {
            bool isSnow = (type == PlantType::SnowPea);
            bool isRep  = (type == PlantType::Repeater);
            Color headCol = isSnow ? Color{96, 212, 255, 255}
                          : (isRep ? Color{68, 194, 72, 255} : Color{116, 224, 78, 255});

            DrawLineEx({c.x - 2.0f * s, c.y + 24.0f * s}, {p.x - 2.0f * s, p.y + 2.0f * s}, 7.0f * s, Palette::INK);
            DrawLineEx({c.x - 2.0f * s, c.y + 24.0f * s}, {p.x - 2.0f * s, p.y + 2.0f * s}, 4.2f * s, {68, 178, 62, 255});
            DrawEllipse(static_cast<int>(c.x - 13.0f * s), static_cast<int>(c.y + 21.0f * s), 12.0f * s, 5.5f * s, {78, 192, 68, 255});
            DrawEllipse(static_cast<int>(c.x + 11.0f * s), static_cast<int>(c.y + 21.0f * s), 12.0f * s, 5.5f * s, {78, 192, 68, 255});

            Vector2 hc{p.x - 3.0f * s, p.y - 8.0f * s};
            if (isSnow) {
                DrawTriangle({hc.x - 26.0f * s, hc.y - 6.0f * s}, {hc.x - 10.0f * s, hc.y + 2.0f * s}, {hc.x - 12.0f * s, hc.y - 14.0f * s}, {198, 244, 255, 255});
            } else if (isRep) {
                DrawTriangle({hc.x - 26.0f * s, hc.y - 10.0f * s}, {hc.x - 10.0f * s, hc.y + 4.0f * s}, {hc.x - 10.0f * s, hc.y - 14.0f * s}, {52, 162, 58, 255});
            }

            Rectangle snout{hc.x + 8.0f * s, hc.y - 8.5f * s, 19.0f * s, 17.0f * s};
            DrawRectangleRounded(snout, 0.35f, 6, headCol);
            DrawRectangleRoundedLinesEx(snout, 0.35f, 6, 2.4f * s, Palette::INK);
            DrawEllipse(static_cast<int>(snout.x + snout.width), static_cast<int>(hc.y), 5.0f * s, 8.8f * s, Palette::INK);
            DrawEllipse(static_cast<int>(snout.x + snout.width), static_cast<int>(hc.y), 3.0f * s, 6.2f * s, {36, 62, 42, 255});

            DrawCircleV(hc, 17.5f * s, Palette::INK);
            DrawCircleV(hc, 15.2f * s, headCol);
            DrawCircleV({hc.x - 5.0f * s, hc.y - 6.0f * s}, 4.8f * s, ColorAlpha(WHITE, 0.38f));
            DrawCircleV({hc.x + 4.5f * s, hc.y - 4.0f * s}, 4.5f * s, Palette::INK);
            DrawCircleV({hc.x + 3.6f * s, hc.y - 5.2f * s}, 1.6f * s, WHITE);
            if (isRep) {
                DrawLineEx({hc.x - 2.0f * s, hc.y - 11.0f * s}, {hc.x + 10.0f * s, hc.y - 7.5f * s}, 3.0f * s, Palette::INK);
            }
            break;
        }

        case PlantType::WallNut: {
            Vector2 nc{p.x, p.y - 1.0f * s};
            DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y), 22.0f * s, 26.0f * s, Palette::INK);
            DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y), 19.5f * s, 23.5f * s, {206, 150, 86, 255});
            DrawCircleV({nc.x - 6.5f * s, nc.y - 4.5f * s}, 5.2f * s, Palette::INK);
            DrawCircleV({nc.x + 6.5f * s, nc.y - 4.5f * s}, 5.2f * s, Palette::INK);
            DrawCircleV({nc.x - 6.5f * s, nc.y - 4.5f * s}, 3.8f * s, WHITE);
            DrawCircleV({nc.x + 6.5f * s, nc.y - 4.5f * s}, 3.8f * s, WHITE);
            DrawCircleV({nc.x - 5.5f * s, nc.y - 4.5f * s}, 1.9f * s, Palette::INK);
            DrawCircleV({nc.x + 7.5f * s, nc.y - 4.5f * s}, 1.9f * s, Palette::INK);
            if (hpRatio > 0.6f) {
                DrawLineEx({nc.x - 6.0f * s, nc.y + 8.0f * s}, {nc.x + 6.0f * s, nc.y + 8.0f * s}, 2.4f * s, Palette::INK);
            } else {
                DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 9.5f * s), 5.0f * s, 3.2f * s, Palette::INK);
            }
            break;
        }

        case PlantType::CherryBomb: {
            float swell = 1.0f + 0.14f * std::fabs(std::sin(animPhase * 4.0f));
            float r = 14.0f * s * swell;
            Vector2 topStem{p.x, p.y - 24.0f * s};
            Vector2 c1{p.x - 12.5f * s, p.y + 4.0f * s};
            Vector2 c2{p.x + 12.5f * s, p.y + 6.0f * s};
            DrawLineEx(c1, topStem, 4.5f * s, Palette::INK);
            DrawLineEx(c2, topStem, 4.5f * s, Palette::INK);
            DrawLineEx(c1, topStem, 2.4f * s, {78, 192, 68, 255});
            DrawLineEx(c2, topStem, 2.4f * s, {78, 192, 68, 255});
            for (Vector2 cc : {c1, c2}) {
                DrawCircleV(cc, r + 2.4f * s, Palette::INK);
                DrawCircleV(cc, r, {236, 46, 62, 255});
                DrawCircleV({cc.x - 3.0f * s, cc.y}, 2.4f * s, WHITE);
                DrawCircleV({cc.x + 3.5f * s, cc.y}, 2.4f * s, WHITE);
                DrawLineEx({cc.x - 6.0f * s, cc.y - 4.0f * s}, {cc.x + 6.0f * s, cc.y - 2.0f * s}, 2.0f * s, Palette::INK);
            }
            break;
        }

        case PlantType::PotatoMine: {
            // Dirt mound at base
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 22.0f * s, 9.0f * s, {126, 86, 52, 255});
            if (!armed) {
                // Buried sleeping mound + tiny tip peeking out
                DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13.0f * s), 14.0f * s, 7.0f * s, {158, 114, 72, 255});
                DrawCircleV({c.x, c.y + 4.0f * s}, 4.0f * s, {122, 132, 146, 255});
            } else {
                // Popped-up cartoon potato with blinking red warning antenna!
                Vector2 pc{p.x, p.y + 4.0f * s};
                DrawLineEx({pc.x, pc.y - 12.0f * s}, {pc.x, pc.y - 26.0f * s}, 3.6f * s, Palette::INK);
                bool blink = std::sin(animPhase * 3.8f) > 0.0f;
                DrawCircleV({pc.x, pc.y - 27.0f * s}, 6.2f * s, Palette::INK);
                DrawCircleV({pc.x, pc.y - 27.0f * s}, 4.5f * s, blink ? Color{255, 58, 58, 255} : Color{168, 48, 48, 255});
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 20.0f * s, 16.0f * s, Palette::INK);
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 17.5f * s, 13.8f * s, {198, 148, 92, 255});
                DrawCircleV({pc.x - 5.5f * s, pc.y - 2.0f * s}, 2.6f * s, Palette::INK);
                DrawCircleV({pc.x + 5.5f * s, pc.y - 2.0f * s}, 2.6f * s, Palette::INK);
                DrawRectangle(static_cast<int>(pc.x - 3.5f * s), static_cast<int>(pc.y + 4.0f * s),
                              static_cast<int>(7.0f * s), static_cast<int>(4.0f * s), WHITE);
            }
            break;
        }

        case PlantType::Jalapeno: {
            float swell = 1.0f + 0.14f * std::fabs(std::sin(animPhase * 4.5f));
            Vector2 jc{p.x, p.y + 2.0f * s};
            // Green stem cap
            DrawLineEx({jc.x, jc.y - 16.0f * s}, {jc.x + 6.0f * s, jc.y - 26.0f * s}, 4.8f * s, Palette::INK);
            DrawLineEx({jc.x, jc.y - 16.0f * s}, {jc.x + 6.0f * s, jc.y - 26.0f * s}, 2.6f * s, {78, 198, 68, 255});
            // Fiery red pepper body
            DrawEllipse(static_cast<int>(jc.x), static_cast<int>(jc.y), 13.5f * s * swell, 23.0f * s * swell, Palette::INK);
            DrawEllipse(static_cast<int>(jc.x), static_cast<int>(jc.y), 11.2f * s * swell, 20.5f * s * swell, {242, 54, 42, 255});
            DrawEllipse(static_cast<int>(jc.x - 3.0f * s), static_cast<int>(jc.y - 4.0f * s), 3.6f * s, 9.0f * s, ColorAlpha({255, 206, 98, 255}, 0.55f));
            // Fierce eyes & angry brow!
            DrawCircleV({jc.x - 4.0f * s, jc.y - 4.0f * s}, 3.2f * s, WHITE);
            DrawCircleV({jc.x + 4.0f * s, jc.y - 4.0f * s}, 3.2f * s, WHITE);
            DrawCircleV({jc.x - 3.5f * s, jc.y - 4.0f * s}, 1.5f * s, Palette::INK);
            DrawCircleV({jc.x + 4.5f * s, jc.y - 4.0f * s}, 1.5f * s, Palette::INK);
            DrawLineEx({jc.x - 7.5f * s, jc.y - 9.0f * s}, {jc.x, jc.y - 6.0f * s}, 2.2f * s, Palette::INK);
            DrawLineEx({jc.x + 7.5f * s, jc.y - 9.0f * s}, {jc.x, jc.y - 6.0f * s}, 2.2f * s, Palette::INK);
            break;
        }
    }
}

void ZombieScene::DrawPlants() const {
    for (const auto& pl : sim_.GetPlants()) {
        Vector2 c = ZombieSimulation::GetCellCenter(pl.row, pl.col);
        if (pl.onLilyPad) {
            // Floating cartoon green Lily Pad on Pool row!
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 30.0f, 13.0f, Palette::INK);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 27.5f, 11.0f, {74, 198, 82, 255});
            DrawEllipse(static_cast<int>(c.x - 4.0f), static_cast<int>(c.y + 20.0f), 14.0f, 5.0f, {118, 224, 108, 255});
        } else if (pl.onFlowerPot) {
            // Warm terracotta Flower Pot on Roof biome!
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 28.0f), 22.0f, 8.0f, ColorAlpha(Palette::INK, 0.28f));
            Rectangle pot{c.x - 18.0f, c.y + 12.0f, 36.0f, 18.0f};
            DrawRectangleRounded(pot, 0.25f, 4, {198, 108, 62, 255});
            DrawRectangleRoundedLinesEx(pot, 0.25f, 4, 2.0f, Palette::INK);
            Rectangle rim{c.x - 22.0f, c.y + 9.0f, 44.0f, 7.0f};
            DrawRectangleRounded(rim, 0.35f, 4, {222, 128, 76, 255});
            DrawRectangleRoundedLinesEx(rim, 0.35f, 4, 1.8f, Palette::INK);
        } else {
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 26.0f), 24.0f, 9.0f, ColorAlpha(Palette::INK, 0.24f));
        }

        float hpRatio = std::clamp(pl.hp / std::max(1.0f, pl.maxHp), 0.0f, 1.0f);
        DrawPlantArt(pl.type, c, 1.0f, pl.animPhase, hpRatio, pl.armed);

        if (pl.hp < pl.maxHp && pl.type != PlantType::CherryBomb && pl.type != PlantType::Jalapeno) {
            Rectangle hpBg{c.x - 24.0f, c.y + 32.0f, 48.0f, 6.0f};
            DrawRectangleRounded(hpBg, 0.5f, 4, Palette::INK);
            DrawRectangleRounded({hpBg.x + 1.0f, hpBg.y + 1.0f, (hpBg.width - 2.0f) * hpRatio, hpBg.height - 2.0f},
                                 0.5f, 4, (hpRatio > 0.4f) ? Palette::UI_GREEN : Palette::UI_RED);
        }
    }
}

void ZombieScene::DrawZombiePreviewArt(ZombieType type, Vector2 center, float scale, float animPhase) {
    ZombieEntity dummy{};
    dummy.type = type;
    dummy.x = center.x;
    dummy.y = center.y;
    dummy.hp = GetZombieInfoSpec(type).baseHp;
    dummy.maxHp = dummy.hp;
    dummy.animPhase = animPhase;

    rlPushMatrix();
    rlTranslatef(center.x, center.y, 0.0f);
    rlScalef(scale, scale, 1.0f);
    rlTranslatef(-center.x, -center.y, 0.0f);
    // Lightweight inline preview matching DrawZombie style
    Color skin = {148, 186, 128, 255};
    if (type == ZombieType::Zomboss) {
        Rectangle mech{center.x - 36.0f, center.y - 36.0f, 72.0f, 68.0f};
        DrawRectangleRounded(mech, 0.16f, 6, {104, 114, 134, 255});
        DrawRectangleRoundedLinesEx(mech, 0.16f, 6, 3.0f, Palette::INK);
        DrawCircleV({center.x - 14.0f, center.y - 12.0f}, 9.0f, {255, 62, 62, 255});
        DrawCircleV({center.x + 14.0f, center.y - 12.0f}, 9.0f, {255, 62, 62, 255});
        DrawCircleV({center.x, center.y - 42.0f}, 18.0f, ColorAlpha({146, 224, 255, 255}, 0.65f));
        DrawCircleV({center.x, center.y - 40.0f}, 11.0f, skin);
    } else {
        float sc = (type == ZombieType::Gargantuar) ? 1.25f : 1.0f;
        DrawCircleV({center.x, center.y - 16.0f * sc}, 15.0f * sc, Palette::INK);
        DrawCircleV({center.x, center.y - 16.0f * sc}, 13.0f * sc, skin);
        Color coat = (type == ZombieType::Football) ? Color{206, 48, 56, 255}
                   : ((type == ZombieType::Newspaper) ? Color{118, 138, 168, 255} : Color{102, 78, 62, 255});
        DrawRectangleRounded({center.x - 14.0f * sc, center.y - 2.0f * sc, 28.0f * sc, 26.0f * sc}, 0.3f, 4, coat);
        DrawRectangleRoundedLinesEx({center.x - 14.0f * sc, center.y - 2.0f * sc, 28.0f * sc, 26.0f * sc}, 0.3f, 4, 2.2f, Palette::INK);
        if (type == ZombieType::Conehead) {
            DrawTriangle({center.x - 13.0f, center.y - 24.0f}, {center.x + 13.0f, center.y - 24.0f}, {center.x, center.y - 48.0f}, {252, 128, 36, 255});
        } else if (type == ZombieType::Buckethead) {
            DrawRectangleRounded({center.x - 14.0f, center.y - 44.0f, 28.0f, 20.0f}, 0.25f, 4, {168, 178, 194, 255});
        } else if (type == ZombieType::Newspaper) {
            DrawRectangleRounded({center.x - 28.0f, center.y - 10.0f, 18.0f, 24.0f}, 0.15f, 4, {244, 240, 224, 255});
            DrawRectangleRoundedLinesEx({center.x - 28.0f, center.y - 10.0f, 18.0f, 24.0f}, 0.15f, 4, 1.8f, Palette::INK);
        } else if (type == ZombieType::Gargantuar) {
            DrawLineEx({center.x + 14.0f, center.y + 4.0f}, {center.x + 28.0f, center.y - 36.0f}, 7.0f, Palette::WOOD_DARK);
        }
    }
    rlPopMatrix();
}

void ZombieScene::DrawZombies() const {
    for (int r = 0; r < ROWS; ++r) {
        for (const auto& z : sim_.GetZombies()) {
            if (z.row == r) DrawZombie(z);
        }
    }
}

void ZombieScene::DrawZombie(const ZombieEntity& z) const {
    // Special Towering Dr. Zomboss Roof Mecha Renderer!
    if (z.type == ZombieType::Zomboss) {
        float bob = std::sin(z.animPhase) * 6.0f;
        Vector2 p{z.x, z.y + bob};
        DrawEllipse(static_cast<int>(z.x), static_cast<int>(z.y + 92.0f), 64.0f, 22.0f, ColorAlpha(Palette::INK, 0.36f));

        Color metal = (z.hitFlash > 0.15f) ? ColorLerp({104, 114, 134, 255}, WHITE, z.hitFlash * 0.7f) : Color{104, 114, 134, 255};
        // Mecha Legs & Torso
        DrawRectangleRounded({p.x - 42.0f, p.y + 34.0f, 30.0f, 56.0f}, 0.25f, 6, {74, 82, 98, 255});
        DrawRectangleRounded({p.x + 12.0f, p.y + 34.0f, 30.0f, 56.0f}, 0.25f, 6, {74, 82, 98, 255});
        Rectangle torso{p.x - 54.0f, p.y - 54.0f, 108.0f, 96.0f};
        DrawRectangleRounded(torso, 0.18f, 8, metal);
        DrawRectangleRoundedLinesEx(torso, 0.18f, 8, 3.6f, Palette::INK);

        // Glowing Red Mecha Eyes & Steel Jaw!
        DrawCircleV({p.x - 24.0f, p.y - 22.0f}, 12.0f, Palette::INK);
        DrawCircleV({p.x + 12.0f, p.y - 22.0f}, 12.0f, Palette::INK);
        DrawCircleV({p.x - 24.0f, p.y - 22.0f}, 9.5f, {255, 62, 56, 255});
        DrawCircleV({p.x + 12.0f, p.y - 22.0f}, 9.5f, {255, 62, 56, 255});
        Rectangle jaw{p.x - 36.0f, p.y + 4.0f, 62.0f, 22.0f};
        DrawRectangleRounded(jaw, 0.25f, 4, {46, 52, 64, 255});
        for (int t = 0; t < 5; ++t) {
            DrawRectangle(static_cast<int>(jaw.x + 6 + t * 11), static_cast<int>(jaw.y + 4), 7, 14, {236, 238, 224, 255});
        }

        // Glass Cockpit Dome with Dr. Zomboss inside!
        DrawCircleV({p.x - 4.0f, p.y - 68.0f}, 28.0f, Palette::INK);
        DrawCircleV({p.x - 4.0f, p.y - 68.0f}, 24.5f, ColorAlpha({146, 228, 255, 255}, 0.72f));
        DrawCircleV({p.x - 4.0f, p.y - 66.0f}, 14.0f, {146, 192, 128, 255});
        DrawCircleV({p.x - 9.0f, p.y - 67.0f}, 3.5f, WHITE);
        DrawCircleV({p.x + 1.0f, p.y - 67.0f}, 3.5f, WHITE);

        // Big Boss HP Bar!
        float ratio = std::clamp(z.hp / std::max(1.0f, z.maxHp), 0.0f, 1.0f);
        Rectangle hpBg{p.x - 62.0f, p.y - 112.0f, 124.0f, 14.0f};
        DrawRectangleRounded(hpBg, 0.5f, 6, Palette::INK);
        DrawRectangleRounded({hpBg.x + 2.0f, hpBg.y + 2.0f, (hpBg.width - 4.0f) * ratio, hpBg.height - 4.0f},
                             0.5f, 6, {246, 58, 62, 255});
        UIHelper::DrawCenteredOutlinedText("DR. ZOMBOSS", static_cast<int>(p.x), static_cast<int>(hpBg.y - 16.0f),
                                           12, Palette::UI_GOLD, Palette::INK, 1);
        return;
    }

    bool isGarg = (z.type == ZombieType::Gargantuar);
    float s = isGarg ? 1.48f : 1.0f;
    float wobble = std::sin(z.animPhase) * 3.0f * s;
    float bob = std::fabs(std::sin(z.animPhase)) * 3.5f * s;
    Vector2 p{z.x, z.y - bob};

    Color skin = (z.chillTimer > 0.0f) ? Color{118, 214, 246, 255} : Color{148, 186, 128, 255};
    Color coat = (z.type == ZombieType::Football) ? Color{206, 48, 56, 255}
               : ((z.type == ZombieType::Newspaper) ? Color{118, 138, 174, 255}
               : (isGarg ? Color{86, 72, 62, 255} : Color{102, 78, 62, 255}));
    if (z.hitFlash > 0.15f) {
        skin = ColorLerp(skin, WHITE, z.hitFlash * 0.75f);
        coat = ColorLerp(coat, WHITE, z.hitFlash * 0.75f);
    }

    DrawEllipse(static_cast<int>(z.x), static_cast<int>(z.y + 28.0f * s), 22.0f * s, 8.5f * s, ColorAlpha(Palette::INK, 0.28f));

    // Legs (hidden under ducky float if in Pool!)
    if (!z.inPool) {
        float step = std::sin(z.animPhase) * 6.0f * s;
        DrawLineEx({p.x - 5.0f * s, p.y + 12.0f * s}, {p.x - 7.0f * s + step, p.y + 27.0f * s}, 8.0f * s, Palette::INK);
        DrawLineEx({p.x - 5.0f * s, p.y + 12.0f * s}, {p.x - 7.0f * s + step, p.y + 27.0f * s}, 4.5f * s, {64, 78, 108, 255});
        DrawLineEx({p.x + 6.0f * s, p.y + 12.0f * s}, {p.x + 8.0f * s - step, p.y + 27.0f * s}, 8.0f * s, Palette::INK);
        DrawLineEx({p.x + 6.0f * s, p.y + 12.0f * s}, {p.x + 8.0f * s - step, p.y + 27.0f * s}, 4.5f * s, {64, 78, 108, 255});
    }

    // Gargantuar's Giant Wooden Utility Pole!
    if (isGarg) {
        float slam = z.isBiting ? std::sin(visualTime_ * 10.0f) * 24.0f : 0.0f;
        DrawLineEx({p.x + 16.0f, p.y - 6.0f}, {p.x + 30.0f - slam, p.y - 54.0f + slam * 0.6f}, 11.0f, Palette::INK);
        DrawLineEx({p.x + 16.0f, p.y - 6.0f}, {p.x + 30.0f - slam, p.y - 54.0f + slam * 0.6f}, 7.0f, Palette::WOOD_MID);
    }

    float armY = z.isBiting ? (std::sin(visualTime_ * 22.0f) * 5.0f) : 0.0f;
    DrawLineEx({p.x - 4.0f * s, p.y - 2.0f * s}, {p.x - 24.0f * s, p.y + 2.0f * s + armY}, 8.5f * s, Palette::INK);
    DrawLineEx({p.x - 4.0f * s, p.y - 2.0f * s}, {p.x - 24.0f * s, p.y + 2.0f * s + armY}, 5.0f * s, coat);
    DrawCircleV({p.x - 25.0f * s, p.y + 2.0f * s + armY}, 4.5f * s, skin);

    Rectangle torso{p.x - 13.0f * s, p.y - 10.0f * s, 26.0f * s, 26.0f * s};
    DrawRectangleRounded(torso, 0.35f, 6, coat);
    DrawRectangleRoundedLinesEx(torso, 0.35f, 6, 2.5f, Palette::INK);

    if (z.inPool) {
        // Adorable yellow Rubber Ducky Swim Tube on Pool lane!
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 12.0f * s), 23.0f * s, 10.0f * s, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 12.0f * s), 20.5f * s, 8.0f * s, Palette::UI_GOLD);
        DrawCircleV({p.x - 18.0f * s, p.y + 6.0f * s}, 7.5f * s, Palette::INK);
        DrawCircleV({p.x - 18.0f * s, p.y + 6.0f * s}, 5.8f * s, Palette::UI_GOLD);
        DrawCircleV({p.x - 23.0f * s, p.y + 7.0f * s}, 3.0f * s, {246, 128, 36, 255});
    }

    if (z.type == ZombieType::Football) {
        DrawCircleV({p.x - 12.0f, p.y - 6.0f}, 8.5f, WHITE);
        DrawCircleV({p.x + 12.0f, p.y - 6.0f}, 8.5f, WHITE);
    } else if (!isGarg) {
        DrawTriangle({p.x - 5.0f, p.y - 6.0f}, {p.x - 1.0f, p.y - 6.0f}, {p.x - 4.0f, p.y + 9.0f}, {226, 52, 62, 255});
    }

    // Newspaper held out front (disappears when enraged!)
    if (z.type == ZombieType::Newspaper && !z.enraged) {
        Rectangle paper{p.x - 32.0f, p.y - 16.0f, 18.0f, 26.0f};
        DrawRectangleRounded(paper, 0.14f, 4, {246, 242, 226, 255});
        DrawLineEx({paper.x + 3.0f, paper.y + 6.0f}, {paper.x + 14.0f, paper.y + 6.0f}, 2.0f, {74, 82, 96, 255});
        DrawLineEx({paper.x + 3.0f, paper.y + 12.0f}, {paper.x + 14.0f, paper.y + 12.0f}, 1.5f, {118, 124, 136, 255});
        DrawRectangleRoundedLinesEx(paper, 0.14f, 4, 2.0f, Palette::INK);
    }

    Vector2 hd{p.x + wobble * 0.4f, p.y - 22.0f * s};
    DrawCircleV(hd, 16.5f * s, Palette::INK);
    DrawCircleV(hd, 14.2f * s, skin);
    DrawCircleV({hd.x - 6.0f * s, hd.y - 2.0f * s}, 5.2f * s, Palette::INK);
    DrawCircleV({hd.x + 3.5f * s, hd.y - 2.5f * s}, 4.2f * s, Palette::INK);
    DrawCircleV({hd.x - 6.0f * s, hd.y - 2.0f * s}, 3.8f * s, z.enraged ? Color{255, 118, 118, 255} : Color{255, 248, 198, 255});
    DrawCircleV({hd.x + 3.5f * s, hd.y - 2.5f * s}, 3.0f * s, z.enraged ? Color{255, 118, 118, 255} : Color{255, 248, 198, 255});
    DrawCircleV({hd.x - 7.0f * s, hd.y - 2.0f * s}, 1.8f * s, Palette::INK);
    DrawCircleV({hd.x + 2.5f * s, hd.y - 2.5f * s}, 1.6f * s, Palette::INK);
    DrawRectangleRounded({hd.x - 9.0f * s, hd.y + 4.5f * s, 13.0f * s, 5.5f * s}, 0.4f, 4, {92, 34, 44, 255});

    if (z.type == ZombieType::Conehead && z.hp > z.maxHp * 0.44f) {
        DrawTriangle({hd.x - 15.0f, hd.y - 9.0f}, {hd.x + 15.0f, hd.y - 9.0f}, {hd.x + 2.0f, hd.y - 36.0f}, Palette::INK);
        DrawTriangle({hd.x - 12.5f, hd.y - 10.0f}, {hd.x + 12.5f, hd.y - 10.0f}, {hd.x + 2.0f, hd.y - 32.0f}, {252, 128, 36, 255});
        DrawLineEx({hd.x - 6.0f, hd.y - 19.0f}, {hd.x + 8.0f, hd.y - 19.0f}, 3.2f, WHITE);
    } else if (z.type == ZombieType::Buckethead && z.hp > z.maxHp * 0.30f) {
        Rectangle bkt{hd.x - 15.0f, hd.y - 31.0f, 30.0f, 22.0f};
        DrawRectangleRounded(bkt, 0.25f, 4, {168, 178, 194, 255});
        DrawRectangleRoundedLinesEx(bkt, 0.25f, 4, 2.6f, Palette::INK);
    } else if (z.type == ZombieType::Football) {
        DrawCircleV({hd.x + 1.0f, hd.y - 5.0f}, 16.5f, Palette::INK);
        DrawCircleV({hd.x + 1.0f, hd.y - 5.0f}, 14.0f, {226, 46, 56, 255});
        DrawLineEx({hd.x - 13.0f, hd.y - 2.0f}, {hd.x - 4.0f, hd.y - 2.0f}, 3.0f, Palette::UI_GOLD);
    }

    if (z.hp < z.maxHp || isGarg) {
        float ratio = std::clamp(z.hp / std::max(1.0f, z.maxHp), 0.0f, 1.0f);
        float bw = isGarg ? 62.0f : 40.0f;
        Rectangle hpBg{z.x - bw * 0.5f, hd.y - 38.0f * s, bw, 7.0f};
        DrawRectangleRounded(hpBg, 0.5f, 4, Palette::INK);
        DrawRectangleRounded({hpBg.x + 1.0f, hpBg.y + 1.0f, (hpBg.width - 2.0f) * ratio, hpBg.height - 2.0f},
                             0.5f, 4, Palette::UI_RED);
    }
}

void ZombieScene::DrawFlameRows() const {
    for (const auto& fr : sim_.GetFlameRows()) {
        float a = std::clamp(fr.life / std::max(0.01f, fr.maxLife), 0.0f, 1.0f);
        float y = LAWN_TOP + fr.row * CELL_H;
        DrawRectangle(static_cast<int>(LAWN_LEFT), static_cast<int>(y + 8.0f),
                      static_cast<int>(COLS * CELL_W), static_cast<int>(CELL_H - 16.0f),
                      ColorAlpha({255, 86, 32, 255}, 0.72f * a));
        DrawRectangle(static_cast<int>(LAWN_LEFT), static_cast<int>(y + 26.0f),
                      static_cast<int>(COLS * CELL_W), static_cast<int>(CELL_H - 52.0f),
                      ColorAlpha({255, 226, 78, 255}, 0.85f * a));
    }
}

void ZombieScene::DrawFogOverlay() const {
    if (!sim_.HasFog() || sim_.GetFogClearTimer() > 0.0f) return;

    // Drifting translucent fog puffs over columns 5..8 — parting automatically around Tupi & Rara's glowing lanterns!
    const Vector2 h1 = sim_.GetHero(PlayerId::Tupi).pos;
    const Vector2 h2 = sim_.GetHero(PlayerId::Rara).pos;

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 5; c < COLS; ++c) {
            Vector2 p = ZombieSimulation::GetCellCenter(r, c);
            float d1 = std::sqrt((p.x - h1.x) * (p.x - h1.x) + (p.y - h1.y) * (p.y - h1.y));
            float d2 = std::sqrt((p.x - h2.x) * (p.x - h2.x) + (p.y - h2.y) * (p.y - h2.y));
            float minD = std::min(d1, d2);
            float fogAlpha = std::clamp((minD - 110.0f) / 110.0f, 0.08f, 0.84f);
            float drift = std::sin(visualTime_ * 1.4f + r * 1.3f + c * 0.7f) * 10.0f;
            DrawCircleV({p.x + drift, p.y}, 68.0f, ColorAlpha({194, 218, 224, 255}, fogAlpha));
            DrawCircleV({p.x - drift * 0.8f, p.y + 12.0f}, 56.0f, ColorAlpha({216, 234, 238, 255}, fogAlpha * 0.85f));
        }
    }
}

void ZombieScene::DrawSlashArcs() const {
    for (const auto& sl : sim_.GetSlashArcs()) {
        float t = std::clamp(sl.life / std::max(0.01f, sl.maxLife), 0.0f, 1.0f);
        float sDeg = (sl.angle - 1.1f) * RAD2DEG;
        float eDeg = (sl.angle + 1.1f) * RAD2DEG;
        DrawRing(sl.pos, sl.radius * 0.50f, sl.radius, sDeg, eDeg, 18, ColorAlpha(sl.color, 0.42f * t));
        DrawRing(sl.pos, sl.radius * 0.80f, sl.radius, sDeg, eDeg, 18, ColorAlpha(WHITE, 0.72f * t));
    }
}

void ZombieScene::DrawProjectiles() const {
    for (const auto& p : sim_.GetProjectiles()) {
        switch (p.kind) {
            case ProjKind::Pea:
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {118, 232, 72, 255});
                DrawCircleV({p.pos.x - 2.2f, p.pos.y - 2.2f}, 2.6f, WHITE);
                break;
            case ProjKind::FrostPea:
                DrawCircleV(p.pos, p.radius + 4.5f, ColorAlpha({112, 226, 255, 255}, 0.35f));
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {104, 222, 255, 255});
                DrawCircleV({p.pos.x - 2.2f, p.pos.y - 2.2f}, 2.8f, WHITE);
                break;
            case ProjKind::Acorn:
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {222, 134, 58, 255});
                DrawCircleV({p.pos.x - 3.0f, p.pos.y - 2.0f}, 3.6f, {128, 72, 34, 255});
                break;
            case ProjKind::Carrot:
                DrawTriangle({p.pos.x + 12.0f, p.pos.y}, {p.pos.x - 8.0f, p.pos.y - 6.0f},
                             {p.pos.x - 8.0f, p.pos.y + 6.0f}, Palette::INK);
                DrawTriangle({p.pos.x + 9.5f, p.pos.y}, {p.pos.x - 6.5f, p.pos.y - 4.2f},
                             {p.pos.x - 6.5f, p.pos.y + 4.2f}, {252, 132, 42, 255});
                DrawCircleV({p.pos.x - 9.0f, p.pos.y}, 3.5f, {82, 206, 78, 255});
                break;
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

        // Warm lantern glow around Tupi & Rara in Fog biome!
        if (sim_.HasFog()) {
            DrawCircleGradient(static_cast<int>(h.pos.x), static_cast<int>(h.pos.y), 118.0f,
                               ColorAlpha({255, 232, 136, 255}, 0.24f), ColorAlpha({255, 232, 136, 255}, 0.0f));
        }

        CharacterVisualState vs;
        vs.pos = h.pos;
        vs.facing = h.facing;
        vs.walkPhase = h.walkPhase;
        vs.isMoving = h.isMoving;
        vs.hopHeight = (h.plantAnimTimer > 0.0f) ? (std::sin((h.plantAnimTimer / 0.28f) * PI) * 10.0f) : 0.0f;
        vs.emoteTimer = (h.swingTimer > 0.0f) ? 0.5f : 0.0f;
        vs.scale = 0.94f;
        vs.isDowned = (h.dizzyTimer > 0.0f);
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter(pid, vs);

        if (h.dizzyTimer <= 0.0f) {
            float swingAng = (h.swingTimer > 0.0f) ? ((h.swingTimer / 0.22f - 0.5f) * 2.2f) : -0.35f;
            Vector2 hand{h.pos.x + 18.0f, h.pos.y - 12.0f};
            Vector2 tip{hand.x + std::cos(swingAng) * 24.0f, hand.y + std::sin(swingAng) * 24.0f};
            if (isTupi) {
                DrawLineEx(hand, tip, 6.5f, Palette::INK);
                DrawLineEx(hand, tip, 3.6f, Palette::WOOD_LIGHT);
                DrawCircleV(tip, 8.2f, Palette::INK);
                DrawCircleV(tip, 6.0f, {176, 188, 206, 255});
            } else {
                DrawLineEx(hand, tip, 6.5f, Palette::INK);
                DrawLineEx(hand, tip, 3.8f, {252, 138, 42, 255});
                DrawCircleV(tip, 6.5f, {82, 212, 86, 255});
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

        if (h.dizzyTimer <= 0.0f && h.hp < h.maxHp) {
            float hpPct = std::clamp(h.hp / std::max(1.0f, h.maxHp), 0.0f, 1.0f);
            Rectangle hpR{h.pos.x - 22.0f, h.pos.y - 66.0f, 44.0f, 6.5f};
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
    // Top Wooden PvZ Seed-Bank Header Bar
    DrawRectangle(0, 0, SCREEN_WIDTH, 116, {64, 42, 26, 252});
    DrawLineEx({0.0f, 116.0f}, {static_cast<float>(SCREEN_WIDTH), 116.0f}, 3.5f, Palette::INK);

    // 1. Shared Co-op SUN Bank (Left: x=12..176)
    Rectangle sunBox{12.0f, 10.0f, 162.0f, 96.0f};
    UIHelper::DrawPanel(sunBox, {96, 62, 36, 255}, Palette::UI_GOLD, 0.16f, 2.8f);
    UIHelper::DrawComicStarburst({sunBox.x + 38.0f, sunBox.y + 48.0f}, 15.0f, 23.0f, 10, visualTime_ * 35.0f,
                                 Palette::UI_GOLD, Palette::INK);
    DrawCircleV({sunBox.x + 38.0f, sunBox.y + 48.0f}, 11.0f, {255, 244, 152, 255});
    UIHelper::DrawTextSmooth("MATAHARI", static_cast<int>(sunBox.x + 68.0f), static_cast<int>(sunBox.y + 18.0f), 11, {255, 232, 164, 255});
    char sunBuf[24];
    std::snprintf(sunBuf, sizeof(sunBuf), "%d", sim_.GetSun());
    UIHelper::DrawOutlinedText(sunBuf, static_cast<int>(sunBox.x + 68.0f), static_cast<int>(sunBox.y + 40.0f), 32, WHITE, Palette::INK, 2);

    // 2. 8 Classic PvZ Seed Packet Cards! (x=184..891)
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        PlantType pt = static_cast<PlantType>(i);
        const auto& spec = GetPlantSpec(pt);
        bool p1Sel = (p1.selectedPlant == i);
        bool p2Sel = (p2.selectedPlant == i);
        bool affordable = (sim_.GetSun() >= spec.sunCost);

        Color border = (p1Sel && p2Sel) ? Palette::UI_GOLD
                     : (p1Sel ? Palette::TUPI_PRIMARY : (p2Sel ? Palette::RARA_PRIMARY : Color{138, 108, 76, 255}));
        Color bg = affordable ? Color{236, 224, 192, 255} : Color{154, 146, 132, 255};
        UIHelper::DrawPanel(card, bg, border, 0.14f, (p1Sel || p2Sel) ? 3.2f : 1.6f);

        DrawPlantArt(pt, {card.x + card.width * 0.5f, card.y + 44.0f}, 0.64f, visualTime_ * 2.0f + i, 1.0f, true);
        UIHelper::DrawCenteredText(spec.shortName, static_cast<int>(card.x + card.width * 0.5f),
                                   static_cast<int>(card.y + 5.0f), 10, Palette::INK);

        Rectangle costR{card.x + 12.0f, card.y + card.height - 22.0f, card.width - 24.0f, 17.0f};
        DrawRectangleRounded(costR, 0.4f, 4, affordable ? Color{76, 52, 32, 230} : Color{152, 42, 46, 230});
        char cBuf[16];
        std::snprintf(cBuf, sizeof(cBuf), "%d", spec.sunCost);
        UIHelper::DrawCenteredText(cBuf, static_cast<int>(costR.x + costR.width * 0.5f),
                                   static_cast<int>(costR.y + 2.0f), 12, Palette::UI_GOLD);

        float cd = std::max(p1Sel ? p1.seedCooldowns[static_cast<size_t>(i)] : 0.0f,
                            p2Sel ? p2.seedCooldowns[static_cast<size_t>(i)] : 0.0f);
        if (cd > 0.05f) {
            float pct = std::clamp(cd / std::max(0.1f, spec.cooldown), 0.0f, 1.0f);
            DrawRectangleRounded({card.x + 2.0f, card.y + 2.0f, card.width - 4.0f, (card.height - 4.0f) * pct},
                                 0.14f, 4, ColorAlpha(BLACK, 0.55f));
        }

        if (p1Sel) {
            DrawCircleV({card.x + 10.0f, card.y + 11.0f}, 8.5f, Palette::INK);
            DrawCircleV({card.x + 10.0f, card.y + 11.0f}, 6.8f, Palette::TUPI_PRIMARY);
            UIHelper::DrawCenteredText("1", static_cast<int>(card.x + 10.0f), static_cast<int>(card.y + 6.0f), 10, WHITE);
        }
        if (p2Sel) {
            DrawCircleV({card.x + card.width - 10.0f, card.y + 11.0f}, 8.5f, Palette::INK);
            DrawCircleV({card.x + card.width - 10.0f, card.y + 11.0f}, 6.8f, Palette::RARA_PRIMARY);
            UIHelper::DrawCenteredText("2", static_cast<int>(card.x + card.width - 10.0f), static_cast<int>(card.y + 6.0f), 10, WHITE);
        }
    }

    // 3. Flag Progress & Biome Status Panel (Top-Right: x=902..1268)
    bool endless = sim_.IsEndless();
    Rectangle progBox{902.0f, 10.0f, 366.0f, 96.0f};
    UIHelper::DrawPanel(progBox, Palette::UI_PANEL, endless ? Color{248, 128, 52, 255} : GetBiomeAccent(sim_.GetBiome()), 0.16f, 2.2f);

    std::string title = sim_.GetModeHeaderTitle();
    UIHelper::DrawOutlinedText(title.c_str(), static_cast<int>(progBox.x + 12.0f),
                               static_cast<int>(progBox.y + 10.0f), 14, Palette::UI_GOLD, Palette::INK, 1);
    char kBuf[32];
    std::snprintf(kBuf, sizeof(kBuf), "KILL: %d", sim_.GetTotalZombiesKilled());
    int kw = UIHelper::MeasureTextSmooth(kBuf, 12);
    UIHelper::DrawTextSmooth(kBuf, static_cast<int>(progBox.x + progBox.width - kw - 12.0f),
                             static_cast<int>(progBox.y + 11.0f), 12, Palette::UI_GREEN);

    Rectangle bar{progBox.x + 14.0f, progBox.y + 42.0f, progBox.width - 28.0f, 22.0f};
    float prog = sim_.GetWaveProgress();
    DrawRectangleRounded(bar, 0.45f, 6, {24, 34, 48, 240});
    if (prog > 0.01f) {
        float fillW = (bar.width - 4.0f) * prog;
        Color barCol = endless ? Color{248, 134, 54, 255} : Color{96, 224, 92, 255};
        DrawRectangleRounded({bar.x + bar.width - 2.0f - fillW, bar.y + 2.0f, fillW, bar.height - 4.0f},
                             0.42f, 6, barCol);
    }
    DrawRectangleRoundedLinesEx(bar, 0.45f, 6, 2.0f, Palette::UI_GOLD);

    auto drawFlag = [&](float fFrac) {
        float fx = bar.x + bar.width * (1.0f - fFrac);
        DrawLineEx({fx, bar.y - 8.0f}, {fx, bar.y + 12.0f}, 2.4f, WHITE);
        DrawTriangle({fx, bar.y - 8.0f}, {fx - 12.0f, bar.y - 3.0f}, {fx, bar.y + 2.0f}, Palette::UI_RED);
    };
    int tf = sim_.GetTotalFlags();
    if (endless || tf <= 1) {
        drawFlag(0.96f);
    } else {
        int markers = std::min(tf, 5);
        for (int f = 1; f <= markers; ++f) {
            drawFlag(static_cast<float>(f) / static_cast<float>(markers) * 0.96f);
        }
    }

    float zx = bar.x + bar.width - (bar.width * prog);
    DrawCircleV({zx, bar.y + bar.height * 0.5f}, 9.0f, Palette::INK);
    DrawCircleV({zx, bar.y + bar.height * 0.5f}, 7.2f, {148, 192, 126, 255});

    char subBuf[72];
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
    UIHelper::DrawCenteredText(subBuf, static_cast<int>(progBox.x + progBox.width * 0.5f),
                               static_cast<int>(progBox.y + 72.0f), 11,
                               sim_.IsInEndlessBreather() ? Palette::UI_GREEN : Palette::UI_GOLD);

    // Bottom Controls Strip
    DrawRectangle(0, SCREEN_HEIGHT - 58, SCREEN_WIDTH, 58, {22, 30, 42, 248});
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? ("P1 TUPI " + s1.controllerTag + ": Gerak | L1/R1: 8 Bibit | [X]: Tanam | [Kotak]: Sekop!")
        : "P1 TUPI [KB]: WASD Gerak | Q/E (1-8): 8 Bibit | F: Tanam | G: Hantam Sekop!";
    std::string h2 = s2.gamepadConnected
        ? ("P2 RARA " + s2.controllerTag + ": Gerak | L1/R1: 8 Bibit | [X]: Tanam | [Kotak]: Wortel!")
        : "P2 RARA [KB]: Panah Gerak | U/O: 8 Bibit | K: Tanam | L: Lempar Wortel!";
    UIHelper::DrawTextSmooth(h1.c_str(), 20, SCREEN_HEIGHT - 48, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 20 - w2, SCREEN_HEIGHT - 48, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Panen Sun dengan mendekat atau Klik Mouse  |  5 Mesin Pemotong Rumput Siaga  |  START/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 22, 13, Palette::UI_GOLD);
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
