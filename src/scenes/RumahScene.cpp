#include "scenes/RumahScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Customization.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace trp {

RumahScene::RumahScene() {
    Reset();
}

void RumahScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void RumahScene::Reset() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = WardrobePlayer{};
    }
    particles_.Clear();
    visualTime_ = 0.0f;
    inputGuard_ = 0.30f;
    exiting_ = false;
}

void RumahScene::TriggerCelebrate(int idx, Vector2 burstPos) {
    players_[idx].hopVel = 260.0f;
    players_[idx].emoteTimer = 0.65f;
    Color col = (idx == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    particles_.EmitBurst(burstPos, Palette::UI_GOLD, 10, 45.0f, 150.0f, 3.5f, 7.5f, 0.45f, ParticleShape::Star);
    particles_.EmitRing(burstPos, col, 10.0f, 52.0f, 0.35f);
}

void RumahScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    particles_.Update(dt);

    if (exiting_) {
        return;
    }

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    // Top-left clickable Back to Playground button
    Rectangle backBtn{26.0f, 24.0f, 198.0f, 46.0f};
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        SaveManager::SyncCustomizationAndSave();
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    Rectangle p1Panel{56.0f, 108.0f, 540.0f, 548.0f};
    Rectangle p2Panel{SCREEN_WIDTH - 596.0f, 108.0f, 540.0f, 548.0f};
    UpdateWardrobePlayer(0, dt, input.GetState(PlayerId::Tupi), input, p1Panel);
    UpdateWardrobePlayer(1, dt, input.GetState(PlayerId::Rara), input, p2Panel);

    if (players_[0].ready && players_[1].ready) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        SaveManager::SyncCustomizationAndSave();
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void RumahScene::UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                                      const InputManager& globalInput, Rectangle panel) {
    auto& wp = players_[idx];
    PlayerId pid = static_cast<PlayerId>(idx);
    Vector2 previewPos{(idx == 0) ? 310.0f : (SCREEN_WIDTH - 310.0f), 275.0f};

    // Hop & emote animation
    if (wp.hopHeight > 0.0f || wp.hopVel > 0.0f) {
        wp.hopHeight += wp.hopVel * dt;
        wp.hopVel -= 980.0f * dt;
        if (wp.hopHeight < 0.0f) {
            wp.hopHeight = 0.0f;
            wp.hopVel = 0.0f;
        }
    }
    wp.emoteTimer = std::max(0.0f, wp.emoteTimer - dt);

    constexpr int rowCount = 4;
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
        } else {
            return;
        }
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::Hop);
        TriggerCelebrate(idx, previewPos);
    };

    if (input.leftPressed) {
        cycleRow(wp.selectedRow, -1);
    }
    if (input.rightPressed) {
        cycleRow(wp.selectedRow, +1);
    }

    // Action 1: Cycle item or toggle Ready on bottom button
    if (input.action1Pressed) {
        if (wp.selectedRow == 3) {
            wp.ready = !wp.ready;
            AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
            if (wp.ready) {
                TriggerCelebrate(idx, previewPos);
            }
        } else {
            cycleRow(wp.selectedRow, +1);
        }
    }

    // Action 2: Randomize full outfit & accessories!
    if (input.action2Pressed) {
        wp.ready = false;
        CustomizationStore::Randomize(pid);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, previewPos);
    }

    // Calibrated mouse hover & click support for both wardrobes
    Rectangle stage{panel.x + 24.0f, panel.y + 34.0f, panel.width - 48.0f, 212.0f};
    Rectangle randPill{stage.x + stage.width - 96.0f, stage.y + 10.0f, 86.0f, 26.0f};
    if (globalInput.IsMouseClicked(randPill)) {
        wp.ready = false;
        CustomizationStore::Randomize(pid);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, previewPos);
    }

    float startY = panel.y + 264.0f;
    for (int r = 0; r < 3; ++r) {
        Rectangle rowRect{panel.x + 24.0f, startY + r * 66.0f, panel.width - 48.0f, 54.0f};
        if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(rowRect)) {
            wp.selectedRow = r;
        }
        if (globalInput.IsMouseClicked(rowRect)) {
            wp.selectedRow = r;
            int dir = (globalInput.GetMouseVirtualPos().x < rowRect.x + rowRect.width * 0.42f) ? -1 : +1;
            cycleRow(r, dir);
        }
    }

    Rectangle readyBtn{panel.x + 24.0f, startY + 3 * 66.0f + 4.0f, panel.width - 48.0f, 54.0f};
    if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(readyBtn)) {
        wp.selectedRow = 3;
    }
    if (globalInput.IsMouseClicked(readyBtn)) {
        wp.selectedRow = 3;
        wp.ready = !wp.ready;
        AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
        if (wp.ready) {
            TriggerCelebrate(idx, previewPos);
        }
    }

    if (wp.selectedRow != prevRow) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }
}

void RumahScene::Draw(const InputManager& input) const {
    DrawCozyInterior();

    // Top-left clickable Back to Playground button
    Rectangle backBtn{26.0f, 24.0f, 198.0f, 46.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{255, 168, 72, 255} : Color{234, 128, 52, 255},
                             backHover ? Color{212, 108, 34, 255} : Color{186, 86, 28, 255},
                             backHover ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 13.0f), 17, WHITE, Palette::INK, 1);

    // Header wooden signboard
    Rectangle header{270.0f, 12.0f, 740.0f, 78.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("RUMAH TUPI & RARA", SCREEN_WIDTH / 2, 20, 34, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Ganti Topi, Kostum & Aksesoris! Tersimpan otomatis & langsung dipakai.",
                                       SCREEN_WIDTH / 2, 60, 14, {255, 240, 206, 255}, Palette::INK, 1);

    // Side-by-side wardrobe panels for P1 Tupi (Left) and P2 Rara (Right)
    DrawWardrobePanel(0, {56.0f, 108.0f, 540.0f, 548.0f}, input.GetState(PlayerId::Tupi));
    DrawWardrobePanel(1, {SCREEN_WIDTH - 596.0f, 108.0f, 540.0f, 548.0f}, input.GetState(PlayerId::Rara));

    particles_.Draw();

    // Footer controls bar
    DrawRectangle(0, SCREEN_HEIGHT - 46, SCREEN_WIDTH, 46, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Klik Mouse / Atas-Bawah: Pilih   |   Kiri/Kanan atau Klik: Ganti Item   |   G/L/Acak: Acak Gaya   |   Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 30, 14, Palette::UI_TEXT);
}

void RumahScene::DrawCozyInterior() const {
    // Warm cream striped storybook wallpaper
    ClearBackground({248, 232, 206, 255});
    for (int x = 0; x < SCREEN_WIDTH; x += 48) {
        DrawRectangle(x, 0, 24, SCREEN_HEIGHT, {242, 222, 192, 255});
    }

    // Warm wooden floor wainscoting at bottom
    DrawRectangle(0, 480, SCREEN_WIDTH, SCREEN_HEIGHT - 480, Palette::WOOD_LIGHT);
    for (int y = 480; y < SCREEN_HEIGHT; y += 36) {
        DrawLineEx({0.0f, static_cast<float>(y)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(y)},
                   2.0f, ColorAlpha(Palette::WOOD_DARK, 0.35f));
    }
    DrawRectangle(0, 474, SCREEN_WIDTH, 10, Palette::WOOD_MID);
    DrawLineEx({0.0f, 474.0f}, {static_cast<float>(SCREEN_WIDTH), 474.0f}, 3.0f, Palette::INK);

    // Cute round sunlit garden window in the center wall
    Vector2 winC{SCREEN_WIDTH * 0.5f, 275.0f};
    DrawCircleV(winC, 54.0f, Palette::INK);
    DrawCircleV(winC, 50.0f, Palette::WOOD_MID);
    DrawCircleV(winC, 42.0f, {126, 212, 255, 255});
    // Fluffy cloud drifting past window
    float cx = winC.x - 16.0f + std::sin(visualTime_ * 0.8f) * 10.0f;
    DrawCircleV({cx, winC.y - 8.0f}, 11.0f, WHITE);
    DrawCircleV({cx + 12.0f, winC.y - 11.0f}, 13.0f, WHITE);
    DrawCircleV({cx + 22.0f, winC.y - 7.0f}, 10.0f, WHITE);
    // Window cross-frame
    DrawLineEx({winC.x - 42.0f, winC.y}, {winC.x + 42.0f, winC.y}, 5.0f, Palette::WOOD_MID);
    DrawLineEx({winC.x, winC.y - 42.0f}, {winC.x, winC.y + 42.0f}, 5.0f, Palette::WOOD_MID);
    DrawCircleLinesV(winC, 42.0f, Palette::INK);
}

void RumahScene::DrawWardrobePanel(int idx, Rectangle panel, const PlayerInputState& input) const {
    const bool isTupi = (idx == 0);
    const PlayerId pid = static_cast<PlayerId>(idx);
    const auto& wp = players_[idx];
    const auto& loadout = CustomizationStore::Get(pid);
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color accentDark = isTupi ? Palette::TUPI_DARK : Palette::RARA_DARK;

    // Outer cozy panel
    UIHelper::DrawPanel(panel, ColorAlpha(Palette::UI_PANEL, 0.94f), accent, 0.08f, 3.0f);

    // Top player title ribbon
    Rectangle ribbon{panel.x + 22.0f, panel.y - 16.0f, panel.width - 44.0f, 36.0f};
    UIHelper::DrawGlossyRect(ribbon, accent, accentDark, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "LEMARI TUPI (P1)" : "LEMARI RARA (P2)",
                                       static_cast<int>(ribbon.x + ribbon.width * 0.5f),
                                       static_cast<int>(ribbon.y + 9.0f), 18, WHITE, Palette::INK, 2);

    // Character dressing stage mirror area
    Rectangle stage{panel.x + 24.0f, panel.y + 34.0f, panel.width - 48.0f, 212.0f};
    DrawRectangleRounded(stage, 0.14f, 10, isTupi ? Color{56, 48, 66, 255} : Color{62, 44, 68, 255});
    DrawCircleGradient(static_cast<int>(stage.x + stage.width * 0.5f),
                       static_cast<int>(stage.y + stage.height * 0.48f),
                       130.0f, ColorAlpha(accent, 0.24f), ColorAlpha(accent, 0.0f));
    DrawRectangleRoundedLinesEx(stage, 0.14f, 10, 2.5f, ColorAlpha(accent, 0.65f));

    // Cozy round rug under character
    Vector2 charFoot{stage.x + stage.width * 0.5f, stage.y + stage.height - 28.0f};
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 88.0f, 24.0f, Palette::INK);
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 84.0f, 21.0f,
                isTupi ? Color{242, 186, 108, 255} : Color{244, 152, 198, 255});
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 64.0f, 14.0f,
                ColorAlpha(WHITE, 0.28f));

    // Large live character preview!
    CharacterVisualState vs;
    vs.pos = charFoot;
    vs.facing = {std::sin(visualTime_ * 1.4f + idx * 1.5f) * 0.6f, 0.2f};
    vs.walkPhase = visualTime_;
    vs.isMoving = false;
    vs.hopHeight = wp.hopHeight;
    vs.emoteTimer = wp.emoteTimer;
    vs.scale = 1.95f;
    vs.showNameTag = false;
    CharacterRenderer::DrawCharacter(pid, vs);

    // Randomize hint pill inside top-right of stage
    const char* randHint = input.gamepadConnected ? "X: Acak" : (isTupi ? "G: Acak" : "L: Acak");
    Rectangle randPill{stage.x + stage.width - 96.0f, stage.y + 10.0f, 86.0f, 26.0f};
    UIHelper::DrawGlossyRect(randPill, {255, 198, 56, 255}, {214, 138, 24, 255}, WHITE, 0.5f, 1.5f);
    UIHelper::DrawCenteredOutlinedText(randHint, static_cast<int>(randPill.x + randPill.width * 0.5f),
                                       static_cast<int>(randPill.y + 6.0f), 13, WHITE, Palette::INK, 1);

    // 3 Category selector rows
    const char* rowLabels[3] = {"TOPI & PITA", "KOSTUM / BAJU", "AKSESORIS"};
    const char* rowValues[3] = {
        CustomizationStore::GetHeadwearName(pid, loadout.headwear),
        CustomizationStore::GetOutfitName(pid, loadout.outfit),
        CustomizationStore::GetAccessoryName(loadout.accessory)
    };

    float startY = panel.y + 264.0f;
    for (int r = 0; r < 3; ++r) {
        bool sel = (wp.selectedRow == r);
        Rectangle rowRect{panel.x + 24.0f, startY + r * 66.0f, panel.width - 48.0f, 54.0f};
        Color bgTop = sel ? Color{68, 92, 134, 255} : Color{40, 54, 78, 255};
        Color bgBot = sel ? Color{48, 68, 104, 255} : Color{28, 38, 58, 255};
        UIHelper::DrawGlossyRect(rowRect, bgTop, bgBot, sel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.2f), 0.30f, sel ? 2.5f : 1.5f);

        UIHelper::DrawTextSmooth(rowLabels[r], static_cast<int>(rowRect.x + 16.0f), static_cast<int>(rowRect.y + 7.0f),
                 11, sel ? Palette::UI_GOLD : Palette::UI_MUTED);
        std::string valTxt = sel ? (std::string("<  ") + rowValues[r] + "  >") : rowValues[r];
        UIHelper::DrawOutlinedText(valTxt.c_str(), static_cast<int>(rowRect.x + 16.0f),
                                   static_cast<int>(rowRect.y + 23.0f), 19, WHITE, Palette::INK, 1);
    }

    // Row 3: Ready / Exit button
    Rectangle readyBtn{panel.x + 24.0f, startY + 3 * 66.0f + 4.0f, panel.width - 48.0f, 54.0f};
    const char* readyLbl = wp.ready ? "SIAP! (Menunggu Rekan)" : "SIAP & KEMBALI KE TAMAN";
    UIHelper::DrawMenuButton(readyBtn, readyLbl, wp.selectedRow == 3 || wp.ready,
                             wp.ready ? Palette::UI_GREEN : accent, visualTime_);
}

} // namespace trp
