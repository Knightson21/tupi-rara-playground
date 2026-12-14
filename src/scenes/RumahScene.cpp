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
    SaveManager::EvaluateTrophies();
    Reset();
}

void RumahScene::OnExit(SceneManager& manager) {
    (void)manager;
    // Ensure any locked preview items revert cleanly to unlocked defaults when leaving wardrobe
    uint32_t mask = SaveManager::Get().trophyMask;
    CustomizationStore::SanitizeLockedItems(PlayerId::Tupi, mask);
    CustomizationStore::SanitizeLockedItems(PlayerId::Rara, mask);
    SaveManager::SyncCustomizationAndSave();
}

void RumahScene::Reset() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = WardrobePlayer{};
    }
    particles_.Clear();
    visualTime_ = 0.0f;
    trailPreviewTimer_ = 0.0f;
    inputGuard_ = 0.30f;
    exiting_ = false;
}

void RumahScene::TriggerCelebrate(int idx, Vector2 burstPos) {
    players_[idx].hopVel = 240.0f;
    players_[idx].emoteTimer = 0.65f;
    Color col = (idx == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    particles_.EmitBurst(burstPos, Palette::UI_GOLD, 10, 45.0f, 150.0f, 3.5f, 7.5f, 0.45f, ParticleShape::Star);
    particles_.EmitRing(burstPos, col, 10.0f, 52.0f, 0.35f);
}

void RumahScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    particles_.Update(dt);

    // Live trail sparkle preview around both dressing rugs!
    trailPreviewTimer_ -= dt;
    if (trailPreviewTimer_ <= 0.0f) {
        Vector2 tFoot{56.0f + 270.0f, 108.0f + 186.0f};
        Vector2 rFoot{SCREEN_WIDTH - 596.0f + 270.0f, 108.0f + 186.0f};
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Tupi, tFoot, visualTime_);
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Rara, rFoot, visualTime_);
        trailPreviewTimer_ = 0.14f;
    }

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
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void RumahScene::UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                                      const InputManager& globalInput, Rectangle panel) {
    auto& wp = players_[idx];
    PlayerId pid = static_cast<PlayerId>(idx);
    uint32_t trophyMask = SaveManager::Get().trophyMask;
    Vector2 previewPos{panel.x + panel.width * 0.5f, panel.y + 160.0f};

    if (wp.hopHeight > 0.0f || wp.hopVel > 0.0f) {
        wp.hopHeight += wp.hopVel * dt;
        wp.hopVel -= 980.0f * dt;
        if (wp.hopHeight < 0.0f) {
            wp.hopHeight = 0.0f;
            wp.hopVel = 0.0f;
        }
    }
    wp.emoteTimer = std::max(0.0f, wp.emoteTimer - dt);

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
        TriggerCelebrate(idx, previewPos);
    };

    if (input.leftPressed) {
        cycleRow(wp.selectedRow, -1);
    }
    if (input.rightPressed) {
        cycleRow(wp.selectedRow, +1);
    }

    if (input.action1Pressed) {
        if (wp.selectedRow == 4) {
            CustomizationStore::SanitizeLockedItems(pid, trophyMask);
            SaveManager::SyncCustomizationAndSave();
            wp.ready = !wp.ready;
            AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
            if (wp.ready) {
                TriggerCelebrate(idx, previewPos);
            }
        } else {
            cycleRow(wp.selectedRow, +1);
        }
    }

    if (input.action2Pressed) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, trophyMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, previewPos);
    }

    // Calibrated mouse hover & click support
    Rectangle stage{panel.x + 24.0f, panel.y + 30.0f, panel.width - 48.0f, 178.0f};
    Rectangle randPill{stage.x + stage.width - 96.0f, stage.y + 10.0f, 86.0f, 26.0f};
    if (globalInput.IsMouseClicked(randPill)) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, trophyMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, previewPos);
    }

    float startY = panel.y + 220.0f;
    for (int r = 0; r < 4; ++r) {
        Rectangle rowRect{panel.x + 24.0f, startY + r * 62.0f, panel.width - 48.0f, 54.0f};
        if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(rowRect)) {
            wp.selectedRow = r;
        }
        if (globalInput.IsMouseClicked(rowRect)) {
            wp.selectedRow = r;
            int dir = (globalInput.GetMouseVirtualPos().x < rowRect.x + rowRect.width * 0.42f) ? -1 : +1;
            cycleRow(r, dir);
        }
    }

    Rectangle readyBtn{panel.x + 24.0f, panel.y + 476.0f, panel.width - 48.0f, 54.0f};
    if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(readyBtn)) {
        wp.selectedRow = 4;
    }
    if (globalInput.IsMouseClicked(readyBtn)) {
        wp.selectedRow = 4;
        CustomizationStore::SanitizeLockedItems(pid, trophyMask);
        SaveManager::SyncCustomizationAndSave();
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

    // Top-right Trophy count badge
    Rectangle trophyBadge{SCREEN_WIDTH - 224.0f, 24.0f, 198.0f, 46.0f};
    UIHelper::DrawPanel(trophyBadge, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.35f, 2.2f);
    UIHelper::DrawTrophyIcon({trophyBadge.x + 28.0f, trophyBadge.y + 24.0f}, 0.72f, Palette::UI_GOLD);
    char trTxt[32];
    std::snprintf(trTxt, sizeof(trTxt), "Trofi: %d / %d", SaveManager::CountUnlockedTrophies(),
                  static_cast<int>(TrophyId::Count));
    UIHelper::DrawOutlinedText(trTxt, static_cast<int>(trophyBadge.x + 52.0f), static_cast<int>(trophyBadge.y + 14.0f),
                               17, Palette::UI_GOLD, Palette::INK, 1);

    // Header wooden signboard
    Rectangle header{260.0f, 12.0f, 760.0f, 78.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("RUMAH TUPI & RARA", SCREEN_WIDTH / 2, 20, 34, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Ganti Topi, Kostum, Aksesoris & Efek Jejak! Kumpulkan Trofi untuk kostum rahasia.",
                                       SCREEN_WIDTH / 2, 60, 13, {255, 240, 206, 255}, Palette::INK, 1);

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
    ClearBackground({248, 232, 206, 255});
    for (int x = 0; x < SCREEN_WIDTH; x += 48) {
        DrawRectangle(x, 0, 24, SCREEN_HEIGHT, {242, 222, 192, 255});
    }

    DrawRectangle(0, 480, SCREEN_WIDTH, SCREEN_HEIGHT - 480, Palette::WOOD_LIGHT);
    for (int y = 480; y < SCREEN_HEIGHT; y += 36) {
        DrawLineEx({0.0f, static_cast<float>(y)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(y)},
                   2.0f, ColorAlpha(Palette::WOOD_DARK, 0.35f));
    }
    DrawRectangle(0, 474, SCREEN_WIDTH, 10, Palette::WOOD_MID);
    DrawLineEx({0.0f, 474.0f}, {static_cast<float>(SCREEN_WIDTH), 474.0f}, 3.0f, Palette::INK);

    Vector2 winC{SCREEN_WIDTH * 0.5f, 250.0f};
    DrawCircleV(winC, 54.0f, Palette::INK);
    DrawCircleV(winC, 50.0f, Palette::WOOD_MID);
    DrawCircleV(winC, 42.0f, {126, 212, 255, 255});
    float cx = winC.x - 16.0f + std::sin(visualTime_ * 0.8f) * 10.0f;
    DrawCircleV({cx, winC.y - 8.0f}, 11.0f, WHITE);
    DrawCircleV({cx + 12.0f, winC.y - 11.0f}, 13.0f, WHITE);
    DrawCircleV({cx + 22.0f, winC.y - 7.0f}, 10.0f, WHITE);
    DrawLineEx({winC.x - 42.0f, winC.y}, {winC.x + 42.0f, winC.y}, 5.0f, Palette::WOOD_MID);
    DrawLineEx({winC.x, winC.y - 42.0f}, {winC.x, winC.y + 42.0f}, 5.0f, Palette::WOOD_MID);
    DrawCircleLinesV(winC, 42.0f, Palette::INK);
}

void RumahScene::DrawWardrobePanel(int idx, Rectangle panel, const PlayerInputState& input) const {
    const bool isTupi = (idx == 0);
    const PlayerId pid = static_cast<PlayerId>(idx);
    const auto& wp = players_[idx];
    const auto& loadout = CustomizationStore::Get(pid);
    const uint32_t trophyMask = SaveManager::Get().trophyMask;
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color accentDark = isTupi ? Palette::TUPI_DARK : Palette::RARA_DARK;

    UIHelper::DrawPanel(panel, ColorAlpha(Palette::UI_PANEL, 0.94f), accent, 0.08f, 3.0f);

    Rectangle ribbon{panel.x + 22.0f, panel.y - 16.0f, panel.width - 44.0f, 36.0f};
    UIHelper::DrawGlossyRect(ribbon, accent, accentDark, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "LEMARI TUPI (P1)" : "LEMARI RARA (P2)",
                                       static_cast<int>(ribbon.x + ribbon.width * 0.5f),
                                       static_cast<int>(ribbon.y + 9.0f), 18, WHITE, Palette::INK, 2);

    // Character dressing mirror stage
    Rectangle stage{panel.x + 24.0f, panel.y + 30.0f, panel.width - 48.0f, 178.0f};
    DrawRectangleRounded(stage, 0.14f, 10, isTupi ? Color{56, 48, 66, 255} : Color{62, 44, 68, 255});
    DrawCircleGradient(static_cast<int>(stage.x + stage.width * 0.5f),
                       static_cast<int>(stage.y + stage.height * 0.48f),
                       120.0f, ColorAlpha(accent, 0.24f), ColorAlpha(accent, 0.0f));
    DrawRectangleRoundedLinesEx(stage, 0.14f, 10, 2.5f, ColorAlpha(accent, 0.65f));

    Vector2 charFoot{stage.x + stage.width * 0.5f, stage.y + stage.height - 24.0f};
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 82.0f, 21.0f, Palette::INK);
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 78.0f, 18.0f,
                isTupi ? Color{242, 186, 108, 255} : Color{244, 152, 198, 255});
    DrawEllipse(static_cast<int>(charFoot.x), static_cast<int>(charFoot.y + 2.0f), 58.0f, 12.0f,
                ColorAlpha(WHITE, 0.28f));

    CharacterVisualState vs;
    vs.pos = charFoot;
    vs.facing = {std::sin(visualTime_ * 1.4f + idx * 1.5f) * 0.6f, 0.2f};
    vs.walkPhase = visualTime_;
    vs.isMoving = false;
    vs.hopHeight = wp.hopHeight;
    vs.emoteTimer = wp.emoteTimer;
    vs.scale = 1.72f;
    vs.showNameTag = false;
    CharacterRenderer::DrawCharacter(pid, vs);

    // Randomize pill inside top-right of stage
    const char* randHint = input.gamepadConnected ? "[Kotak]: Acak" : (isTupi ? "G: Acak" : "L: Acak");
    Rectangle randPill{stage.x + stage.width - 114.0f, stage.y + 10.0f, 104.0f, 26.0f};
    UIHelper::DrawGlossyRect(randPill, {255, 198, 56, 255}, {214, 138, 24, 255}, WHITE, 0.5f, 1.5f);
    UIHelper::DrawCenteredOutlinedText(randHint, static_cast<int>(randPill.x + randPill.width * 0.5f),
                                       static_cast<int>(randPill.y + 6.0f), 13, WHITE, Palette::INK, 1);

    // Locked preview indicator on stage if previewing an unearned trophy reward
    bool hwLocked = !CustomizationStore::IsHeadwearUnlocked(loadout.headwear, trophyMask);
    bool outLocked = !CustomizationStore::IsOutfitUnlocked(loadout.outfit, trophyMask);
    if (hwLocked || outLocked) {
        Rectangle lockTag{stage.x + 10.0f, stage.y + 10.0f, 148.0f, 26.0f};
        DrawRectangleRounded(lockTag, 0.45f, 6, ColorAlpha({180, 42, 54, 255}, 0.92f));
        DrawRectangleRoundedLinesEx(lockTag, 0.45f, 6, 1.5f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("PREVIEW TERKUNCI", static_cast<int>(lockTag.x + lockTag.width * 0.5f),
                                           static_cast<int>(lockTag.y + 6.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
    }

    // 4 Category selector rows
    const char* rowLabels[4] = {"TOPI & PITA", "KOSTUM / BAJU", "AKSESORIS", "EFEK JEJAK (TRAIL)"};
    const char* rowValues[4] = {
        CustomizationStore::GetHeadwearName(pid, loadout.headwear),
        CustomizationStore::GetOutfitName(pid, loadout.outfit),
        CustomizationStore::GetAccessoryName(loadout.accessory),
        CustomizationStore::GetTrailName(pid, loadout.trail)
    };
    bool rowLocked[4] = {hwLocked, outLocked, false, false};
    const char* rowHints[4] = {
        hwLocked ? CustomizationStore::GetHeadwearUnlockHint(loadout.headwear) : "",
        outLocked ? CustomizationStore::GetOutfitUnlockHint(loadout.outfit) : "",
        "",
        ""
    };

    float startY = panel.y + 220.0f;
    for (int r = 0; r < 4; ++r) {
        bool sel = (wp.selectedRow == r);
        Rectangle rowRect{panel.x + 24.0f, startY + r * 62.0f, panel.width - 48.0f, 54.0f};
        Color bgTop = rowLocked[r] ? Color{72, 42, 54, 255} : (sel ? Color{68, 92, 134, 255} : Color{40, 54, 78, 255});
        Color bgBot = rowLocked[r] ? Color{50, 28, 38, 255} : (sel ? Color{48, 68, 104, 255} : Color{28, 38, 58, 255});
        Color rim = rowLocked[r] ? Palette::UI_RED : (sel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.2f));
        UIHelper::DrawGlossyRect(rowRect, bgTop, bgBot, rim, 0.30f, sel ? 2.5f : 1.5f);

        UIHelper::DrawTextSmooth(rowLabels[r], static_cast<int>(rowRect.x + 16.0f), static_cast<int>(rowRect.y + 6.0f),
                                 11, sel ? Palette::UI_GOLD : Palette::UI_MUTED);
        std::string valTxt = sel ? (std::string("<  ") + rowValues[r] + "  >") : rowValues[r];
        UIHelper::DrawOutlinedText(valTxt.c_str(), static_cast<int>(rowRect.x + 16.0f),
                                   static_cast<int>(rowRect.y + 22.0f), 18,
                                   rowLocked[r] ? Color{255, 198, 198, 255} : WHITE, Palette::INK, 1);

        if (rowLocked[r] && rowHints[r][0] != '\0') {
            int hw = UIHelper::MeasureTextSmooth(rowHints[r], 12);
            UIHelper::DrawTextSmooth(rowHints[r], static_cast<int>(rowRect.x + rowRect.width - hw - 14.0f),
                                     static_cast<int>(rowRect.y + 19.0f), 12, Palette::UI_GOLD);
        }
    }

    // Row 4: Ready / Exit button
    Rectangle readyBtn{panel.x + 24.0f, panel.y + 476.0f, panel.width - 48.0f, 54.0f};
    const char* readyLbl = wp.ready ? "SIAP! (Menunggu Rekan)" : "SIAP & KEMBALI KE TAMAN";
    UIHelper::DrawMenuButton(readyBtn, readyLbl, wp.selectedRow == 4 || wp.ready,
                             wp.ready ? Palette::UI_GREEN : accent, visualTime_);
}

} // namespace trp
