#include "scenes/RumahScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Customization.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "scenes/DuelScene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace trp {

namespace {

constexpr float kDefaultTupiYaw = PI * 0.5f - 0.30f; // 3/4 cozy front angle facing slightly right
constexpr float kDefaultRaraYaw = PI * 0.5f + 0.30f; // 3/4 cozy front angle facing slightly left

Rectangle GetP1PanelRect() { return {24.0f, 428.0f, 604.0f, 240.0f}; }
Rectangle GetP2PanelRect() { return {652.0f, 428.0f, 604.0f, 240.0f}; }
Rectangle GetP1StageRect() { return {24.0f, 82.0f, 604.0f, 340.0f}; }
Rectangle GetP2StageRect() { return {652.0f, 82.0f, 604.0f, 340.0f}; }

} // namespace

RumahScene::RumahScene() {
    Reset();
}

void RumahScene::OnEnter(SceneManager& manager) {
    (void)manager;
    SaveManager::EvaluateTrophies();
    Reset();
}

void RumahScene::OnExit(SceneManager& manager) {
    (void)manager;
    // Revert any unpurchased/locked preview items back to unlocked defaults on exit
    const auto& save = SaveManager::Get();
    CustomizationStore::SanitizeLockedItems(PlayerId::Tupi, save.trophyMask, save.shopUnlockedMask);
    CustomizationStore::SanitizeLockedItems(PlayerId::Rara, save.trophyMask, save.shopUnlockedMask);
    SaveManager::SyncCustomizationAndSave();
}

void RumahScene::Reset() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = WardrobePlayer{};
    }
    players_[0].yawRad = kDefaultTupiYaw;
    players_[1].yawRad = kDefaultRaraYaw;
    particles_.Clear();
    visualTime_ = 0.0f;
    trailPreviewTimer_ = 0.0f;
    inputGuard_ = 0.30f;
    toastTimer_ = 0.0f;
    toastText_.clear();
    draggingStage_ = -1;
    exiting_ = false;
}

void RumahScene::QuickShowcaseDemo() {
    Reset();
    // Showcase 3D PBR Turntable with rich royal/adventurer costumes, 3/4 angles, and Bintang Taman shop!
    SaveManager::GetMutable().playgroundStars = std::max(SaveManager::Get().playgroundStars, 120);
    auto& t = CustomizationStore::GetMutable(PlayerId::Tupi);
    t.headwear = HeadwearType::Crown;
    t.outfit = OutfitType::HeroCape;
    t.accessory = AccessoryType::PilotGoggles;
    t.trail = TrailType::GoldenStars;

    auto& r = CustomizationStore::GetMutable(PlayerId::Rara);
    r.headwear = HeadwearType::CowHorns; // Preview locked shop item (30 Bintang) to showcase Star Shop UI!
    r.outfit = OutfitType::RoyalTunic;
    r.accessory = AccessoryType::MiniBackpack;
    r.trail = TrailType::Rainbow;

    players_[0].yawRad = PI * 0.5f - 0.52f;
    players_[0].userRotated = true;
    players_[1].yawRad = PI * 0.5f + 0.62f;
    players_[1].userRotated = true;
    players_[1].selectedRow = 0;
}

void RumahScene::TriggerCelebrate(int idx, Vector2 burstPos, bool bigGold) {
    players_[idx].hopVel = bigGold ? 290.0f : 220.0f;
    players_[idx].emoteTimer = bigGold ? 1.15f : 0.65f;
    Color col = (idx == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    particles_.EmitBurst(burstPos, Palette::UI_GOLD, bigGold ? 24 : 10, 50.0f, bigGold ? 220.0f : 150.0f,
                         3.5f, bigGold ? 8.5f : 7.0f, bigGold ? 0.72f : 0.45f, ParticleShape::Star);
    particles_.EmitRing(burstPos, bigGold ? Palette::UI_GOLD : col, 12.0f, bigGold ? 76.0f : 52.0f, 0.38f);
}

bool RumahScene::TryBuyCurrentLockedItem(int idx, Vector2 burstPos) {
    PlayerId pid = static_cast<PlayerId>(idx);
    const auto& lo = CustomizationStore::Get(pid);
    const auto& save = SaveManager::Get();
    int row = players_[idx].selectedRow;

    uint32_t shopBit = 0u;
    int cost = 0;
    const char* itemName = nullptr;

    if (row == 0 && !CustomizationStore::IsHeadwearUnlocked(lo.headwear, save.trophyMask, save.shopUnlockedMask)) {
        shopBit = CustomizationStore::GetHeadwearShopBit(lo.headwear);
        cost = CustomizationStore::GetHeadwearStarCost(lo.headwear);
        itemName = CustomizationStore::GetHeadwearName(pid, lo.headwear);
    } else if (row == 1 && !CustomizationStore::IsOutfitUnlocked(lo.outfit, save.trophyMask, save.shopUnlockedMask)) {
        shopBit = CustomizationStore::GetOutfitShopBit(lo.outfit);
        cost = CustomizationStore::GetOutfitStarCost(lo.outfit);
        itemName = CustomizationStore::GetOutfitName(pid, lo.outfit);
    } else {
        return false;
    }

    if (shopBit == 0u || cost <= 0) return false;

    if (SaveManager::SpendPlaygroundStars(cost, shopBit)) {
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::LevelClear);
        TriggerCelebrate(idx, burstPos, true);
        toastText_ = std::string("TERBUKA! ") + itemName + " (-" + std::to_string(cost) + " Bintang)";
        toastColor_ = Palette::UI_GREEN;
        toastTimer_ = 2.6f;
        return true;
    }

    AudioManager::PlaySfx(SfxType::HazardBuzz);
    toastText_ = "Bintang belum cukup! Butuh " + std::to_string(cost) + " Bintang Taman.";
    toastColor_ = Palette::UI_RED;
    toastTimer_ = 2.2f;
    return true;
}

void RumahScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    toastTimer_ = std::max(0.0f, toastTimer_ - dt);
    particles_.Update(dt);

    // Live 2D trail sparkle accents around both turntable bases!
    trailPreviewTimer_ -= dt;
    if (trailPreviewTimer_ <= 0.0f) {
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Tupi, {326.0f, 386.0f}, visualTime_);
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Rara, {954.0f, 386.0f}, visualTime_);
        trailPreviewTimer_ = 0.16f;
    }

    if (exiting_) return;

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    // Top-left clickable Back to Playground button
    Rectangle backBtn{20.0f, 16.0f, 168.0f, 44.0f};
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    // Mouse horizontal drag on either 3D turntable stage for silky 360-degree inspection!
    Vector2 mPos = input.GetMouseVirtualPos();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(mPos, GetP1StageRect())) {
            draggingStage_ = 0;
            lastDragX_ = mPos.x;
        } else if (CheckCollisionPointRec(mPos, GetP2StageRect())) {
            draggingStage_ = 1;
            lastDragX_ = mPos.x;
        }
    }
    if (draggingStage_ >= 0) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float dx = mPos.x - lastDragX_;
            if (std::fabs(dx) > 0.5f) {
                players_[draggingStage_].yawRad += dx * 0.012f;
                players_[draggingStage_].userRotated = true;
                lastDragX_ = mPos.x;
            }
        } else {
            draggingStage_ = -1;
        }
    }

    UpdateWardrobePlayer(0, dt, input.GetState(PlayerId::Tupi), input, GetP1PanelRect(), GetP1StageRect());
    UpdateWardrobePlayer(1, dt, input.GetState(PlayerId::Rara), input, GetP2PanelRect(), GetP2StageRect());

    if (players_[0].ready && players_[1].ready) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void RumahScene::UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                                      const InputManager& globalInput, Rectangle panel, Rectangle stageZone) {
    auto& wp = players_[idx];
    PlayerId pid = static_cast<PlayerId>(idx);
    const auto& save = SaveManager::Get();
    Vector2 burstPos{stageZone.x + stageZone.width * 0.5f, stageZone.y + stageZone.height * 0.55f};

    if (wp.hopHeight > 0.0f || wp.hopVel > 0.0f) {
        wp.hopHeight += wp.hopVel * dt;
        wp.hopVel -= 980.0f * dt;
        if (wp.hopHeight < 0.0f) {
            wp.hopHeight = 0.0f;
            wp.hopVel = 0.0f;
        }
    }
    wp.emoteTimer = std::max(0.0f, wp.emoteTimer - dt);

    // Independent 360-degree turntable rotation:
    // P1: Q/E or Gamepad L1/R1  |  P2: U/O or Gamepad L1/R1
    float rotDir = 0.0f;
    if (idx == 0) {
        if (IsKeyDown(KEY_Q) || input.l1Down) rotDir -= 1.0f;
        if (IsKeyDown(KEY_E) || input.r1Down) rotDir += 1.0f;
    } else {
        if (IsKeyDown(KEY_U) || input.l1Down) rotDir -= 1.0f;
        if (IsKeyDown(KEY_O) || input.r1Down) rotDir += 1.0f;
    }

    // Clickable "< 360" and "360 >" turntable rotation buttons flanking pedestal
    float pedCx = stageZone.x + stageZone.width * 0.5f;
    Rectangle rotLeftBtn{pedCx - 178.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    Rectangle rotRightBtn{pedCx + 102.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && globalInput.IsMouseHovered(rotLeftBtn)) rotDir -= 1.0f;
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && globalInput.IsMouseHovered(rotRightBtn)) rotDir += 1.0f;

    if (std::fabs(rotDir) > 0.01f) {
        wp.yawRad += rotDir * 2.35f * dt;
        wp.userRotated = true;
    } else if (!wp.userRotated) {
        // Gentle subtle turntable breathing sway until player manually spins 360!
        float baseYaw = (idx == 0) ? kDefaultTupiYaw : kDefaultRaraYaw;
        wp.yawRad = baseYaw + std::sin(visualTime_ * 0.95f + idx * 1.4f) * 0.22f;
    }

    constexpr int rowCount = 5; // 0:Headwear, 1:Outfit, 2:Accessory, 3:Trail, 4:Ready
    int prevRow = wp.selectedRow;
    if (input.upPressed) {
        wp.selectedRow = (wp.selectedRow + rowCount - 1) % rowCount;
        wp.ready = false;
    }
    if (input.downPressed) {
        wp.selectedRow = (wp.selectedRow + 1) % rowCount;
        wp.ready = false;
    }

    auto cycleRow = [&](int row, int delta) {
        wp.ready = false;
        if (row == 0) {
            CustomizationStore::CycleHeadwear(pid, delta);
        } else if (row == 1) {
            CustomizationStore::CycleOutfit(pid, delta);
        } else if (row == 2) {
            CustomizationStore::CycleAccessory(pid, delta);
        } else if (row == 3) {
            CustomizationStore::CycleTrail(pid, delta);
        } else {
            return;
        }
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::Hop);
        TriggerCelebrate(idx, burstPos, false);
    };

    if (input.leftPressed) cycleRow(wp.selectedRow, -1);
    if (input.rightPressed) cycleRow(wp.selectedRow, +1);

    if (input.action1Pressed) {
        if (wp.selectedRow == 4) {
            CustomizationStore::SanitizeLockedItems(pid, save.trophyMask, save.shopUnlockedMask);
            SaveManager::SyncCustomizationAndSave();
            wp.ready = !wp.ready;
            AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
            if (wp.ready) TriggerCelebrate(idx, burstPos, true);
        } else if (!TryBuyCurrentLockedItem(idx, burstPos)) {
            cycleRow(wp.selectedRow, +1);
        }
    }

    if (input.action2Pressed) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, burstPos, false);
    }

    // Calibrated mouse hover & click support for the 4 category rows + Buy Pill + Random + Ready
    float rowY0 = panel.y + 12.0f;
    for (int r = 0; r < 4; ++r) {
        Rectangle rowRect{panel.x + 14.0f, rowY0 + r * 44.0f, panel.width - 28.0f, 38.0f};
        Rectangle buyBtn{rowRect.x + rowRect.width - 142.0f, rowRect.y + 5.0f, 134.0f, 28.0f};
        if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(rowRect)) {
            wp.selectedRow = r;
        }
        if (globalInput.IsMouseClicked(buyBtn)) {
            wp.selectedRow = r;
            if (TryBuyCurrentLockedItem(idx, burstPos)) {
                continue;
            }
        }
        if (globalInput.IsMouseClicked(rowRect)) {
            wp.selectedRow = r;
            int dir = (globalInput.GetMouseVirtualPos().x < rowRect.x + rowRect.width * 0.45f) ? -1 : +1;
            cycleRow(r, dir);
        }
    }

    Rectangle randBtn{panel.x + 14.0f, panel.y + 190.0f, 178.0f, 38.0f};
    if (globalInput.IsMouseClicked(randBtn)) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, burstPos, false);
    }

    Rectangle readyBtn{panel.x + 202.0f, panel.y + 190.0f, panel.width - 216.0f, 38.0f};
    if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(readyBtn)) {
        wp.selectedRow = 4;
    }
    if (globalInput.IsMouseClicked(readyBtn)) {
        wp.selectedRow = 4;
        CustomizationStore::SanitizeLockedItems(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        wp.ready = !wp.ready;
        AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
        if (wp.ready) TriggerCelebrate(idx, burstPos, true);
    }

    if (wp.selectedRow != prevRow) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }
}

void RumahScene::Draw3D(const InputManager& input) const {
    (void)input;
    if (!turntable3d_) return;
    turntable3d_->DrawWardrobeTurntable3D(
        players_[0].yawRad, players_[1].yawRad,
        players_[0].hopHeight, players_[1].hopHeight,
        players_[0].emoteTimer, players_[1].emoteTimer,
        visualTime_,
        players_[0].ready, players_[1].ready);
}

void RumahScene::Draw(const InputManager& input) const {
    if (!turntable3d_) {
        DrawCozyFallbackInterior();
    }

    // Subtle warm top vignette bar framing header over the 3D studio
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 86, ColorAlpha({46, 30, 18, 255}, 0.56f), ColorAlpha({46, 30, 18, 255}, 0.0f));

    // Top-left clickable Back to Playground button
    Rectangle backBtn{20.0f, 16.0f, 168.0f, 44.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{255, 168, 72, 255} : Color{234, 128, 52, 255},
                             backHover ? Color{212, 108, 34, 255} : Color{186, 86, 28, 255},
                             backHover ? Palette::UI_GOLD : WHITE, 0.38f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 16, WHITE, Palette::INK, 1);

    // Center Wooden Signboard Header
    Rectangle header{272.0f, 8.0f, 566.0f, 66.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("RUMAH TUPI & RARA", static_cast<int>(header.x + header.width * 0.5f),
                                       14, 30, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Lemari 3D 360 Derajat & Toko Bintang Taman!",
                                       static_cast<int>(header.x + header.width * 0.5f),
                                       49, 13, {255, 240, 206, 255}, Palette::INK, 1);

    // Top-right Shared Bintang Taman Currency Badge + Trophy Count Badge!
    const auto& save = SaveManager::Get();
    Rectangle starBadge{854.0f, 16.0f, 212.0f, 44.0f};
    UIHelper::DrawPanel(starBadge, ColorAlpha({44, 34, 18, 255}, 0.94f), Palette::UI_GOLD, 0.38f, 2.4f);
    UIHelper::DrawComicStarburst({starBadge.x + 26.0f, starBadge.y + 22.0f}, 6.5f, 13.5f, 5, -18.0f, Palette::UI_GOLD, Palette::INK);
    char starTxt[36];
    std::snprintf(starTxt, sizeof(starTxt), "Bintang: %d", save.playgroundStars);
    UIHelper::DrawOutlinedText(starTxt, static_cast<int>(starBadge.x + 48.0f), static_cast<int>(starBadge.y + 12.0f),
                               17, Palette::UI_GOLD, Palette::INK, 1);

    Rectangle trophyBadge{1076.0f, 16.0f, 184.0f, 44.0f};
    UIHelper::DrawPanel(trophyBadge, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::TUPI_SECONDARY, 0.38f, 2.2f);
    UIHelper::DrawTrophyIcon({trophyBadge.x + 24.0f, trophyBadge.y + 22.0f}, 0.68f, Palette::UI_GOLD);
    char trTxt[32];
    std::snprintf(trTxt, sizeof(trTxt), "Trofi: %d / %d", SaveManager::CountUnlockedTrophies(),
                  static_cast<int>(TrophyId::Count));
    UIHelper::DrawOutlinedText(trTxt, static_cast<int>(trophyBadge.x + 46.0f), static_cast<int>(trophyBadge.y + 12.0f),
                               16, WHITE, Palette::INK, 1);

    // Dual Side-by-Side Bottom Wardrobe Panels + 3D Stage Overlay Controls
    DrawWardrobePanel(0, GetP1PanelRect(), GetP1StageRect(), input.GetState(PlayerId::Tupi), input);
    DrawWardrobePanel(1, GetP2PanelRect(), GetP2StageRect(), input.GetState(PlayerId::Rara), input);

    particles_.Draw();

    // Purchase / Unlock Toast Notification centered over the 3D window
    if (toastTimer_ > 0.0f && !toastText_.empty()) {
        float a = std::min(1.0f, toastTimer_ * 1.8f);
        Rectangle tBox{SCREEN_WIDTH * 0.5f - 230.0f, 92.0f, 460.0f, 40.0f};
        DrawRectangleRounded(tBox, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.94f * a));
        DrawRectangleRoundedLinesEx(tBox, 0.45f, 8, 2.6f, ColorAlpha(toastColor_, a));
        UIHelper::DrawCenteredOutlinedText(toastText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(tBox.y + 9.0f),
                                           16, ColorAlpha(toastColor_, a), ColorAlpha(Palette::INK, a), 1);
    }

    // Footer 2P Couch Controls Bar
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, Color{28, 24, 22, 244});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 44)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 44)}, 2.0f, Palette::INK);
    UIHelper::DrawCenteredText("P1: W/S Pilih | A/D Ganti | Q/E Putar 360 | F Beli/Siap   ||   P2: Panah Pilih/Ganti | U/O Putar 360 | K Beli/Siap   ||   Drag Mouse: Putar",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_TEXT);
}

void RumahScene::DrawCozyFallbackInterior() const {
    ClearBackground({248, 232, 206, 255});
    for (int x = 0; x < SCREEN_WIDTH; x += 48) {
        DrawRectangle(x, 0, 24, SCREEN_HEIGHT, {242, 222, 192, 255});
    }
    DrawRectangle(0, 410, SCREEN_WIDTH, SCREEN_HEIGHT - 410, Palette::WOOD_LIGHT);
}

void RumahScene::DrawWardrobePanel(int idx, Rectangle panel, Rectangle stageZone,
                                   const PlayerInputState& input, const InputManager& globalInput) const {
    const bool isTupi = (idx == 0);
    const PlayerId pid = static_cast<PlayerId>(idx);
    const auto& wp = players_[idx];
    const auto& loadout = CustomizationStore::Get(pid);
    const auto& save = SaveManager::Get();
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color accentDark = isTupi ? Palette::TUPI_DARK : Palette::RARA_DARK;

    // 1. Subtle 3D Stage Corner Name Ribbon + 360 Turntable Buttons (leaving 3D character 100% unobstructed!)
    Rectangle namePill{isTupi ? (stageZone.x + 12.0f) : (stageZone.x + stageZone.width - 196.0f),
                       stageZone.y + 10.0f, 184.0f, 32.0f};
    UIHelper::DrawGlossyRect(namePill, accent, accentDark, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "P1 TUPI (TUPAI)" : "P2 RARA (KELINCI)",
                                       static_cast<int>(namePill.x + namePill.width * 0.5f),
                                       static_cast<int>(namePill.y + 7.0f), 14, WHITE, Palette::INK, 1);

    // 360-degree rotation pills cleanly flanking the wooden turntable pedestal
    float pedCx = stageZone.x + stageZone.width * 0.5f;
    Rectangle rotLeftBtn{pedCx - 178.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    Rectangle rotRightBtn{pedCx + 102.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    bool hL = globalInput.IsMouseHovered(rotLeftBtn);
    bool hR = globalInput.IsMouseHovered(rotRightBtn);
    UIHelper::DrawGlossyRect(rotLeftBtn, hL ? Color{96, 118, 152, 240} : Color{44, 52, 70, 224},
                             Color{26, 32, 46, 224}, hL ? Palette::UI_GOLD : accent, 0.45f, 1.8f);
    UIHelper::DrawGlossyRect(rotRightBtn, hR ? Color{96, 118, 152, 240} : Color{44, 52, 70, 224},
                             Color{26, 32, 46, 224}, hR ? Palette::UI_GOLD : accent, 0.45f, 1.8f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "< Q" : "< U", static_cast<int>(rotLeftBtn.x + 38.0f),
                                       static_cast<int>(rotLeftBtn.y + 7.0f), 14, WHITE, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "E >" : "O >", static_cast<int>(rotRightBtn.x + 38.0f),
                                       static_cast<int>(rotRightBtn.y + 7.0f), 14, WHITE, Palette::INK, 1);

    // Locked preview indicator on stage when trying on an unowned Shop/Trophy item
    bool hwLocked = !CustomizationStore::IsHeadwearUnlocked(loadout.headwear, save.trophyMask, save.shopUnlockedMask);
    bool outLocked = !CustomizationStore::IsOutfitUnlocked(loadout.outfit, save.trophyMask, save.shopUnlockedMask);
    if (hwLocked || outLocked) {
        Rectangle lockTag{isTupi ? (stageZone.x + 12.0f) : (stageZone.x + stageZone.width - 196.0f),
                          stageZone.y + 48.0f, 184.0f, 26.0f};
        DrawRectangleRounded(lockTag, 0.45f, 6, ColorAlpha({168, 42, 52, 255}, 0.92f));
        DrawRectangleRoundedLinesEx(lockTag, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("PREVIEW TOKO BINTANG", static_cast<int>(lockTag.x + lockTag.width * 0.5f),
                                           static_cast<int>(lockTag.y + 6.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
    }

    // 2. Compact Sleek Bottom Wardrobe Panel (y = 428..668)
    UIHelper::DrawPanel(panel, ColorAlpha({30, 34, 46, 255}, 0.95f), accent, 0.08f, 2.8f);

    const char* rowLabels[4] = {"TOPI & PITA", "KOSTUM / BAJU", "AKSESORIS", "EFEK JEJAK"};
    const char* rowValues[4] = {
        CustomizationStore::GetHeadwearName(pid, loadout.headwear),
        CustomizationStore::GetOutfitName(pid, loadout.outfit),
        CustomizationStore::GetAccessoryName(loadout.accessory),
        CustomizationStore::GetTrailName(pid, loadout.trail)
    };
    bool rowLocked[4] = {hwLocked, outLocked, false, false};
    int rowCosts[4] = {
        hwLocked ? CustomizationStore::GetHeadwearStarCost(loadout.headwear) : 0,
        outLocked ? CustomizationStore::GetOutfitStarCost(loadout.outfit) : 0,
        0, 0
    };
    const char* rowHints[4] = {
        hwLocked ? CustomizationStore::GetHeadwearUnlockHint(loadout.headwear) : "",
        outLocked ? CustomizationStore::GetOutfitUnlockHint(loadout.outfit) : "",
        "", ""
    };

    float rowY0 = panel.y + 12.0f;
    for (int r = 0; r < 4; ++r) {
        bool sel = (wp.selectedRow == r);
        Rectangle rowRect{panel.x + 14.0f, rowY0 + r * 44.0f, panel.width - 28.0f, 38.0f};
        Color bgTop = rowLocked[r] ? Color{76, 42, 54, 255} : (sel ? Color{66, 90, 132, 255} : Color{40, 50, 70, 255});
        Color bgBot = rowLocked[r] ? Color{52, 28, 38, 255} : (sel ? Color{46, 66, 102, 255} : Color{28, 36, 52, 255});
        Color rim = rowLocked[r] ? Palette::UI_GOLD : (sel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.18f));
        UIHelper::DrawGlossyRect(rowRect, bgTop, bgBot, rim, 0.28f, sel ? 2.4f : 1.4f);

        // Category label on left
        UIHelper::DrawTextSmooth(rowLabels[r], static_cast<int>(rowRect.x + 12.0f), static_cast<int>(rowRect.y + 12.0f),
                                 11, sel ? Palette::UI_GOLD : Palette::UI_MUTED);

        // Current item name
        std::string valTxt = sel ? (std::string("< ") + rowValues[r] + " >") : rowValues[r];
        UIHelper::DrawOutlinedText(valTxt.c_str(), static_cast<int>(rowRect.x + 128.0f),
                                   static_cast<int>(rowRect.y + 10.0f), 16,
                                   rowLocked[r] ? Color{255, 224, 178, 255} : WHITE, Palette::INK, 1);

        // Interactive Bintang Taman Shop Buy Pill when locked!
        if (rowLocked[r] && rowCosts[r] > 0) {
            bool canAfford = (save.playgroundStars >= rowCosts[r]);
            Rectangle buyBtn{rowRect.x + rowRect.width - 142.0f, rowRect.y + 5.0f, 134.0f, 28.0f};
            bool hBuy = globalInput.IsMouseHovered(buyBtn);
            Color bTop = canAfford ? (hBuy ? Color{92, 226, 118, 255} : Color{56, 186, 86, 255}) : Color{118, 86, 46, 255};
            Color bBot = canAfford ? Color{36, 136, 62, 255} : Color{82, 58, 32, 255};
            UIHelper::DrawGlossyRect(buyBtn, bTop, bBot, Palette::UI_GOLD, 0.45f, 1.8f);
            char buyTxt[32];
            std::snprintf(buyTxt, sizeof(buyTxt), "BELI %d BINTANG", rowCosts[r]);
            UIHelper::DrawCenteredOutlinedText(buyTxt, static_cast<int>(buyBtn.x + buyBtn.width * 0.5f),
                                               static_cast<int>(buyBtn.y + 7.0f), 11, WHITE, Palette::INK, 1);

            if (rowHints[r][0] != '\0') {
                int hw = UIHelper::MeasureTextSmooth(rowHints[r], 10);
                UIHelper::DrawTextSmooth(rowHints[r], static_cast<int>(buyBtn.x - hw - 8.0f),
                                         static_cast<int>(rowRect.y + 13.0f), 10, Palette::UI_GOLD);
            }
        }
    }

    // Bottom Row: Randomize Button + Ready Button
    const char* randHint = input.gamepadConnected ? "[Kotak] Acak Gaya" : (isTupi ? "G: Acak Gaya" : "L: Acak Gaya");
    Rectangle randBtn{panel.x + 14.0f, panel.y + 190.0f, 178.0f, 38.0f};
    bool hRand = globalInput.IsMouseHovered(randBtn);
    UIHelper::DrawGlossyRect(randBtn, hRand ? Color{255, 212, 82, 255} : Color{238, 176, 44, 255},
                             {194, 122, 22, 255}, WHITE, 0.40f, 1.8f);
    UIHelper::DrawCenteredOutlinedText(randHint, static_cast<int>(randBtn.x + randBtn.width * 0.5f),
                                       static_cast<int>(randBtn.y + 10.0f), 14, WHITE, Palette::INK, 1);

    Rectangle readyBtn{panel.x + 202.0f, panel.y + 190.0f, panel.width - 216.0f, 38.0f};
    const char* readyLbl = wp.ready ? "SIAP! (Menunggu Rekan)" : "SIAP & KEMBALI KE TAMAN";
    UIHelper::DrawMenuButton(readyBtn, readyLbl, wp.selectedRow == 4 || wp.ready,
                             wp.ready ? Palette::UI_GREEN : accent, visualTime_);
}

} // namespace trp
