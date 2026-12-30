#include "scenes/LabirinScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace labirin;

namespace {
    int CountMaskBits(uint32_t mask) {
        int n = 0;
        for (int i = 0; i < LEVEL_COUNT; ++i) {
            if ((mask & (1u << i)) != 0u) ++n;
        }
        return n;
    }

    const char* GetLevelMechanicTag(int idx) {
        static const char* TAGS[LEVEL_COUNT] = {
            "Saling Injak + Kotak",
            "Jembatan + 2 Kotak",
            "Tombol Kembar",
            "Jamur Trampolin!",
            "Tuas Permanen!",
            "Lift Bergerak!",
            "Tombol Berwaktu!",
            "Istana 5 Mekanik!",
            "Kotak Berat 2P!",
            "Tombol Berat 2P!",
            "Menara Awan!",
            "3 Lift Estafet!",
            "Estafet 3 Warna!",
            "Kotak Naik Lift!",
            "Finale Pico Park!"
        };
        return TAGS[std::clamp(idx, 0, LEVEL_COUNT - 1)];
    }

    Color GetChapterColor(int row) {
        switch (row) {
            case 0: return {62, 206, 136, 255};  // Bab 1: Dasar Taman (Emerald)
            case 1: return {68, 176, 248, 255};  // Bab 2: Menara Mekanik (Sky Blue)
            default: return {252, 168, 56, 255}; // Bab 3: Tantangan Pico (Warm Gold)
        }
    }

    constexpr int GRID_COLS = 5;
    constexpr int GRID_ROWS = 3;

    Rectangle GetLevelCardRect(int idx) {
        int col = idx % GRID_COLS;
        int row = idx / GRID_COLS;
        const float cardW = 216.0f;
        const float cardH = 124.0f;
        const float gapX = 14.0f;
        const float gapY = 14.0f;
        const float startX = 120.0f;
        const float startY = 104.0f;
        return {startX + col * (cardW + gapX), startY + row * (cardH + gapY), cardW, cardH};
    }

    Rectangle GetStageSelectPlayBtnRect() {
        return {SCREEN_WIDTH - 344.0f, 550.0f, 320.0f, 76.0f};
    }

    Rectangle GetInGameStageBtnRect() {
        return {16.0f, 12.0f, 146.0f, 42.0f};
    }
}

LabirinScene::LabirinScene() {
    Reset();
}

void LabirinScene::OnEnter(SceneManager& manager) {
    (void)manager;
    phase_ = LabirinPhase::LevelSelect;
    selectedLevel_ = std::clamp(selectedLevel_, 0, LEVEL_COUNT - 1);
    selectGuard_ = 0.25f;
    bannerTimer_ = 0.0f;
    particles_.Clear();
    visualTime_ = 0.0f;
}

void LabirinScene::Reset() {
    // Restart current level when called from Pause -> Restart; default to Level 0 if in LevelSelect
    if (phase_ == LabirinPhase::Playing) {
        StartLevel(sim_.GetCurrentLevelIndex());
    } else {
        StartLevel(0);
    }
}

void LabirinScene::QuickStartLevel(int levelIndex) {
    StartLevel(std::clamp(levelIndex, 0, LEVEL_COUNT - 1));
}

void LabirinScene::StartLevel(int levelIndex) {
    phase_ = LabirinPhase::Playing;
    sim_.ResetAll();
    sim_.LoadLevel(std::clamp(levelIndex, 0, LEVEL_COUNT - 1));
    selectedLevel_ = sim_.GetCurrentLevelIndex();
    particles_.Clear();
    visualTime_ = 0.0f;
    restartFlash_ = 0.0f;
    bannerTimer_ = 2.0f;
    bannerText_ = sim_.GetLevelName();
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    victorySelection_ = 0;
}

void LabirinScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    restartFlash_ = std::max(0.0f, restartFlash_ - dt * 3.5f);
    bannerTimer_ = std::max(0.0f, bannerTimer_ - dt);
    particles_.Update(dt);

    if (phase_ == LabirinPhase::LevelSelect) {
        if (selectGuard_ > 0.0f) {
            selectGuard_ = std::max(0.0f, selectGuard_ - dt);
            return;
        }
        UpdateLevelSelect(input, manager);
        return;
    }

    if (sim_.IsAllCleared()) {
        if (!resultRecorded_) {
            manager.RecordLabirinClear(sim_.GetTotalTime());
            SaveManager::GetMutable().labirinMaxUnlockedLevel = LEVEL_COUNT;
            SaveManager::GetMutable().labirinClearedMask |= (1u << (LEVEL_COUNT - 1));
            SaveManager::Save();
            AudioManager::PlaySfx(SfxType::MatchVictory);
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
        }
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 120.0f};
            particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
            confettiTimer_ = 0.22f;
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateVictoryMenu(input, manager);
        return;
    }

    // Quick jump back to Stage Selection UI via clicking top-left Stage pill or pressing TAB
    if (input.IsMouseClicked(GetInGameStageBtnRect()) || IsKeyPressed(KEY_TAB)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        selectedLevel_ = sim_.GetCurrentLevelIndex();
        phase_ = LabirinPhase::LevelSelect;
        selectGuard_ = 0.20f;
        return;
    }

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        PlatformerCommand cmd;
        cmd.moveX = s.move.x;
        cmd.jumpPressed = s.action1Pressed;
        cmd.pushHeld = s.action2Down;
        cmd.action2Pressed = s.action2Pressed;
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    if (std::fmod(visualTime_, 0.10f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& p = sim_.GetPlayer(pid);
            if (p.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid,
                                                     {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height},
                                                     visualTime_);
            }
        }
    }
}

void LabirinScene::UpdateLevelSelect(const InputManager& input, SceneManager& manager) {
    Rectangle backBtn{20.0f, 20.0f, 172.0f, 46.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    int prev = selectedLevel_;
    if (input.IsAnyLeftPressed()) {
        int row = selectedLevel_ / GRID_COLS;
        int col = (selectedLevel_ % GRID_COLS + GRID_COLS - 1) % GRID_COLS;
        selectedLevel_ = row * GRID_COLS + col;
    }
    if (input.IsAnyRightPressed()) {
        int row = selectedLevel_ / GRID_COLS;
        int col = (selectedLevel_ % GRID_COLS + 1) % GRID_COLS;
        selectedLevel_ = row * GRID_COLS + col;
    }
    if (input.IsAnyUpPressed()) {
        selectedLevel_ = (selectedLevel_ + LEVEL_COUNT - GRID_COLS) % LEVEL_COUNT;
    }
    if (input.IsAnyDownPressed()) {
        selectedLevel_ = (selectedLevel_ + GRID_COLS) % LEVEL_COUNT;
    }

    bool clickedCard = false;
    for (int i = 0; i < LEVEL_COUNT; ++i) {
        Rectangle card = GetLevelCardRect(i);
        if (input.IsMouseMoved() && input.IsMouseHovered(card)) {
            selectedLevel_ = i;
        }
        if (input.IsMouseClicked(card)) {
            selectedLevel_ = i;
            clickedCard = true;
        }
    }

    bool clickedPlay = input.IsMouseClicked(GetStageSelectPlayBtnRect());

    if (selectedLevel_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyConfirmPressed() || clickedCard || clickedPlay) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        StartLevel(selectedLevel_);
    }
}

void LabirinScene::ProcessEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case LabirinEventType::PlayerJumped:
                particles_.EmitDust(ev.pos, {220, 232, 224, 200}, 4);
                AudioManager::PlaySfx(SfxType::Hop);
                break;

            case LabirinEventType::SpringBounced:
                particles_.EmitBurst(ev.pos, {255, 118, 128, 255}, 14, 50.0f, 190.0f, 3.5f, 7.0f, 0.45f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 8.0f, 46.0f, 0.30f);
                AudioManager::PlaySfx(SfxType::SpringBounce);
                break;

            case LabirinEventType::LeverFlipped: {
                Color col = LabirinSimulation::GetChannelColor(ev.value);
                particles_.EmitBurst(ev.pos, col, 16, 45.0f, 165.0f, 3.5f, 7.0f, 0.5f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, col, 8.0f, 52.0f, 0.35f);
                AudioManager::PlaySfx(SfxType::LeverFlip);
                bannerText_ = "TUAS AKTIF! Mekanisme terbuka permanen!";
                bannerTimer_ = 1.6f;
                break;
            }

            case LabirinEventType::CrateRespawned:
                particles_.EmitBurst(ev.pos, Palette::UI_AMBER, 14, 45.0f, 150.0f, 3.5f, 7.0f, 0.5f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::CrateRespawn);
                bannerText_ = "Kotak jatuh ke jurang -> kembali ke posisi awal!";
                bannerTimer_ = 1.6f;
                break;

            case LabirinEventType::KeyCollected:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 28, 65.0f, 230.0f, 4.0f, 9.0f, 0.75f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 12.0f, 82.0f, 0.50f);
                particles_.EmitRing(ev.pos, WHITE, 8.0f, 52.0f, 0.35f);
                AudioManager::PlaySfx(SfxType::KeyChime);
                bannerText_ = "KUNCI DIDAPAT! Masuk Pintu Keluar berdua!";
                bannerTimer_ = 2.0f;
                break;

            case LabirinEventType::StarCollected: {
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 32, 70.0f, 250.0f, 4.5f, 9.5f, 0.80f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 10.0f, 84.0f, 0.55f);
                AudioManager::PlaySfx(SfxType::LevelUp);
                SaveManager::GetMutable().labirinStarsMask |= (1u << std::clamp(ev.value, 0, LEVEL_COUNT - 1));
                SaveManager::AddPlaygroundStars(5);
                SaveManager::Save();
                bannerText_ = "BINTANG RAHASIA! (+5 Bintang Taman)";
                bannerTimer_ = 2.1f;
                break;
            }

            case LabirinEventType::ButtonToggled:
                if (ev.value == 1) {
                    particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 10, 35.0f, 115.0f, 2.8f, 5.5f, 0.35f, ParticleShape::Star);
                    particles_.EmitRing(ev.pos, Palette::UI_GOLD, 6.0f, 38.0f, 0.28f);
                    AudioManager::PlaySfx(SfxType::SwitchClick);
                }
                break;

            case LabirinEventType::LevelRestarted:
                restartFlash_ = 0.85f;
                particles_.EmitBurst(ev.pos, Palette::UI_RED, 16, 60.0f, 210.0f, 3.5f, 7.0f, 0.45f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                break;

            case LabirinEventType::LevelCleared: {
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 32, 70.0f, 250.0f, 4.5f, 9.0f, 0.75f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 22, 60.0f, 210.0f, 4.0f, 8.0f, 0.70f, ParticleShape::Square);
                particles_.EmitRing(ev.pos, Palette::UI_GREEN, 12.0f, 92.0f, 0.50f);
                AudioManager::PlaySfx(SfxType::LevelClear);
                int clearedIdx = std::clamp(ev.value - 1, 0, LEVEL_COUNT - 1);
                SaveManager::GetMutable().labirinClearedMask |= (1u << clearedIdx);
                SaveManager::AddPlaygroundStars(5);
                int nextUnlock = std::min(LEVEL_COUNT, ev.value + 1);
                if (nextUnlock > SaveManager::Get().labirinMaxUnlockedLevel) {
                    SaveManager::GetMutable().labirinMaxUnlockedLevel = nextUnlock;
                }
                SaveManager::Save();
                selectedLevel_ = sim_.GetCurrentLevelIndex();
                bannerText_ = "STAGE SELESAI! (+5 Bintang)  ->  " + sim_.GetLevelName();
                bannerTimer_ = 2.3f;
                break;
            }

            case LabirinEventType::AllLevelsCleared:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 42, 85.0f, 290.0f, 5.0f, 10.0f, 0.90f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 16.0f, 130.0f, 0.65f);
                SaveManager::GetMutable().labirinClearedMask |= (1u << (LEVEL_COUNT - 1));
                SaveManager::Save();
                break;
        }
    }
}

void LabirinScene::UpdateVictoryMenu(const InputManager& input, SceneManager& manager) {
    constexpr int count = 3;
    int prev = victorySelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        victorySelection_ = (victorySelection_ + count - 1) % count;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        victorySelection_ = (victorySelection_ + 1) % count;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    bool clicked = false;
    for (int i = 0; i < count; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 62.0f, modal.width - 230.0f, 48.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) victorySelection_ = i;
        if (input.IsMouseClicked(btn)) {
            victorySelection_ = i;
            clicked = true;
        }
    }
    if (victorySelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (victorySelection_ == 0) {
            phase_ = LabirinPhase::LevelSelect;
            selectGuard_ = 0.25f;
        } else if (victorySelection_ == 1) {
            StartLevel(0);
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void LabirinScene::Draw(const InputManager& input) const {
    if (phase_ == LabirinPhase::LevelSelect) {
        DrawLevelSelect(input);
        return;
    }

    DrawDungeonBackground();
    DrawConduitWires();
    DrawSolids();
    DrawMovingPlatforms();
    DrawMechanismsAndButtons();
    DrawSpringsAndLevers();
    DrawSpikes();
    DrawKeyStarAndExit();
    DrawCrates();
    DrawPlayers();
    particles_.Draw();

    if (restartFlash_ > 0.01f) {
        DrawRectangle(0, static_cast<int>(ROOM_TOP), SCREEN_WIDTH,
                      static_cast<int>(ROOM_BOTTOM - ROOM_TOP),
                      ColorAlpha(Palette::UI_RED, restartFlash_ * 0.42f));
    }

    if (bannerTimer_ > 0.01f && !sim_.IsAllCleared()) {
        float alpha = std::min(1.0f, bannerTimer_ * 1.4f);
        Rectangle pill{SCREEN_WIDTH * 0.5f - 300.0f, 94.0f, 600.0f, 42.0f};
        UIHelper::DrawPanel(pill, ColorAlpha(Palette::UI_PANEL, 0.90f * alpha),
                            ColorAlpha(Palette::UI_GOLD, alpha), 0.45f, 2.0f);
        UIHelper::DrawCenteredText(bannerText_.c_str(), SCREEN_WIDTH / 2, 105, 18, ColorAlpha(Palette::UI_GOLD, alpha));
    }

    DrawHUD(input);

    if (sim_.IsAllCleared()) {
        DrawVictoryOverlay();
    }
}

void LabirinScene::DrawLevelSelect(const InputManager& input) const {
    DrawDungeonBackground();

    // Top-left clickable Back to Playground button
    Rectangle backBtn{20.0f, 20.0f, 172.0f, 46.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{255, 168, 72, 255} : Color{234, 128, 52, 255},
                             backHover ? Color{212, 108, 34, 255} : Color{186, 86, 28, 255},
                             backHover ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 13.0f), 17, WHITE, Palette::INK, 1);

    // Header Wooden Banner
    Rectangle header{212.0f, 10.0f, 696.0f, 76.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("KABUR DARI LABIRIN - PILIH STAGE",
                                       static_cast<int>(header.x + header.width * 0.5f), 18, 28,
                                       Palette::UI_GOLD, {62, 30, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("15 Stage Co-op Gaya Pico Park! Pilih stage mana saja untuk langsung bermain berdua.",
                                       static_cast<int>(header.x + header.width * 0.5f), 55, 13,
                                       {255, 240, 206, 255}, Palette::INK, 1);

    // Top-right Dual Progress Badges (Cleared Stages & Secret Stars)
    const auto& save = SaveManager::Get();
    int totalStars = CountMaskBits(save.labirinStarsMask);
    int totalCleared = CountMaskBits(save.labirinClearedMask);

    Rectangle progPill{SCREEN_WIDTH - 348.0f, 16.0f, 328.0f, 54.0f};
    UIHelper::DrawPanel(progPill, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.30f, 2.2f);
    char clrTxt[32], starTxt[32];
    std::snprintf(clrTxt, sizeof(clrTxt), "Selesai: %d/%d", totalCleared, LEVEL_COUNT);
    std::snprintf(starTxt, sizeof(starTxt), "Bintang: %d/%d", totalStars, LEVEL_COUNT);
    UIHelper::DrawOutlinedText(clrTxt, static_cast<int>(progPill.x + 18.0f), static_cast<int>(progPill.y + 17.0f),
                               16, Palette::UI_GREEN, Palette::INK, 1);
    UIHelper::DrawComicStarburst({progPill.x + 182.0f, progPill.y + 27.0f}, 5.5f, 12.0f, 5, visualTime_ * 30.0f,
                                 Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawOutlinedText(starTxt, static_cast<int>(progPill.x + 200.0f), static_cast<int>(progPill.y + 17.0f),
                               16, Palette::UI_GOLD, Palette::INK, 1);

    // 3 Thematic Chapter Ribbons on the left side of each row
    const char* chapNum[GRID_ROWS]  = {"BAB 1", "BAB 2", "BAB 3"};
    const char* chapName[GRID_ROWS] = {"DASAR", "MEKANIK", "PICO!"};
    for (int r = 0; r < GRID_ROWS; ++r) {
        Rectangle rowFirst = GetLevelCardRect(r * GRID_COLS);
        Rectangle rib{20.0f, rowFirst.y + 4.0f, 88.0f, rowFirst.height - 8.0f};
        Color cc = GetChapterColor(r);
        UIHelper::DrawPanel(rib, ColorAlpha({26, 36, 52, 255}, 0.95f), cc, 0.20f, 2.4f);
        UIHelper::DrawCenteredOutlinedText(chapNum[r], static_cast<int>(rib.x + rib.width * 0.5f),
                                           static_cast<int>(rib.y + 26.0f), 17, cc, Palette::INK, 1);
        UIHelper::DrawCenteredOutlinedText(chapName[r], static_cast<int>(rib.x + rib.width * 0.5f),
                                           static_cast<int>(rib.y + 52.0f), 14, WHITE, Palette::INK, 1);
        char rngTxt[16];
        std::snprintf(rngTxt, sizeof(rngTxt), "%d - %d", r * GRID_COLS + 1, (r + 1) * GRID_COLS);
        UIHelper::DrawCenteredText(rngTxt, static_cast<int>(rib.x + rib.width * 0.5f),
                                   static_cast<int>(rib.y + 82.0f), 12, Palette::UI_MUTED);
    }

    // 5x3 Stage Selection Card Grid (15 Stages!)
    for (int i = 0; i < LEVEL_COUNT; ++i) {
        int row = i / GRID_COLS;
        Color chapCol = GetChapterColor(row);
        Rectangle card = GetLevelCardRect(i);
        bool sel = (i == selectedLevel_);
        bool cleared = ((save.labirinClearedMask & (1u << i)) != 0u);
        bool hasStar = ((save.labirinStarsMask & (1u << i)) != 0u);
        bool isPicoNew = (i >= 8);

        float lift = sel ? (-4.0f + std::sin(visualTime_ * 6.5f) * 1.8f) : 0.0f;
        Rectangle c{card.x, card.y + lift, card.width, card.height};

        Color bg = sel ? Color{56, 86, 124, 248}
                       : (cleared ? Color{34, 62, 62, 242} : Color{34, 48, 70, 240});
        Color border = sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : ColorAlpha(chapCol, 0.72f));
        UIHelper::DrawPanel(c, bg, border, 0.16f, sel ? 3.4f : 2.0f);

        // Stage Number Medallion (top-left)
        Vector2 med{c.x + 26.0f, c.y + 26.0f};
        DrawCircleV(med, 18.0f, Palette::INK);
        DrawCircleV(med, 15.5f, sel ? Palette::UI_GOLD : (cleared ? Palette::UI_GREEN : chapCol));
        char numBuf[8];
        std::snprintf(numBuf, sizeof(numBuf), "%d", i + 1);
        UIHelper::DrawCenteredOutlinedText(numBuf, static_cast<int>(med.x), static_cast<int>(med.y - 9.0f),
                                           17, WHITE, Palette::INK, 1);

        // "PICO" accent badge for Stages 9-15, or "SELESAI" green badge if cleared
        if (cleared) {
            Rectangle clrPill{c.x + 50.0f, c.y + 15.0f, 68.0f, 20.0f};
            DrawRectangleRounded(clrPill, 0.5f, 4, {42, 168, 92, 240});
            DrawRectangleRoundedLinesEx(clrPill, 0.5f, 4, 1.4f, Palette::INK);
            UIHelper::DrawCenteredOutlinedText("SELESAI", static_cast<int>(clrPill.x + clrPill.width * 0.5f),
                                               static_cast<int>(clrPill.y + 3.5f), 11, WHITE, Palette::INK, 1);
        } else if (isPicoNew) {
            Rectangle newPill{c.x + 50.0f, c.y + 15.0f, 64.0f, 20.0f};
            DrawRectangleRounded(newPill, 0.5f, 4, {236, 98, 62, 240});
            DrawRectangleRoundedLinesEx(newPill, 0.5f, 4, 1.4f, Palette::INK);
            UIHelper::DrawCenteredOutlinedText("PICO!", static_cast<int>(newPill.x + newPill.width * 0.5f),
                                               static_cast<int>(newPill.y + 3.5f), 11, WHITE, Palette::INK, 1);
        }

        // Secret Star Indicator (top-right of card)
        Vector2 sc{c.x + c.width - 24.0f, c.y + 25.0f};
        if (hasStar) {
            UIHelper::DrawComicStarburst(sc, 6.5f, 14.0f, 5, visualTime_ * 36.0f + i * 20.0f, Palette::UI_GOLD, Palette::INK);
        } else {
            UIHelper::DrawComicStarburst(sc, 5.5f, 11.5f, 5, 0.0f, Color{58, 68, 86, 220}, Palette::INK);
        }

        // Stage Title
        UIHelper::DrawOutlinedText(LabirinSimulation::GetLevelTitle(i).c_str(),
                                   static_cast<int>(c.x + 12.0f), static_cast<int>(c.y + 52.0f),
                                   15, WHITE, Palette::INK, 1);

        // Mechanic Tag pill at bottom of card
        Rectangle tagRect{c.x + 12.0f, c.y + 82.0f, c.width - 24.0f, 26.0f};
        DrawRectangleRounded(tagRect, 0.42f, 6, ColorAlpha(chapCol, sel ? 0.28f : 0.18f));
        DrawRectangleRoundedLinesEx(tagRect, 0.42f, 6, 1.4f, ColorAlpha(chapCol, sel ? 0.95f : 0.65f));
        UIHelper::DrawCenteredText(GetLevelMechanicTag(i), static_cast<int>(c.x + c.width * 0.5f),
                                   static_cast<int>(tagRect.y + 6.0f), 12, sel ? Palette::UI_GOLD : Palette::UI_TEXT);
    }

    // Bottom Selected Stage Detail Panel & Play CTA Button!
    Rectangle detailBox{20.0f, 526.0f, SCREEN_WIDTH - 40.0f, 128.0f};
    Color selChapCol = GetChapterColor(selectedLevel_ / GRID_COLS);
    UIHelper::DrawPanel(detailBox, ColorAlpha(Palette::UI_PANEL, 0.96f), selChapCol, 0.14f, 2.6f);

    // Mini Tupi & Rara portraits cheering beside the selected stage info
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {detailBox.x + 44.0f, detailBox.y + 42.0f}, 20.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {detailBox.x + 44.0f, detailBox.y + 92.0f}, 20.0f);

    char selTitle[96];
    std::snprintf(selTitle, sizeof(selTitle), "STAGE %d: %s", selectedLevel_ + 1,
                  LabirinSimulation::GetLevelTitle(selectedLevel_).c_str());
    UIHelper::DrawOutlinedText(selTitle, static_cast<int>(detailBox.x + 84.0f), static_cast<int>(detailBox.y + 16.0f),
                               24, Palette::UI_GOLD, Palette::INK, 2);

    char selMeta[96];
    std::snprintf(selMeta, sizeof(selMeta), "Mekanik: %s   |   Status: %s   |   Bintang: %s",
                  GetLevelMechanicTag(selectedLevel_),
                  ((save.labirinClearedMask & (1u << selectedLevel_)) != 0u) ? "SUDAH SELESAI" : "SIAP DIMAINKAN",
                  ((save.labirinStarsMask & (1u << selectedLevel_)) != 0u) ? "TERKUMPUL" : "BELUM");
    UIHelper::DrawTextSmooth(selMeta, static_cast<int>(detailBox.x + 84.0f), static_cast<int>(detailBox.y + 50.0f),
                             14, selChapCol);

    std::string hintPreview = LabirinSimulation::GetLevelHintPreview(selectedLevel_);
    UIHelper::DrawTextSmooth(hintPreview.c_str(), static_cast<int>(detailBox.x + 84.0f),
                             static_cast<int>(detailBox.y + 82.0f), 14, WHITE);

    // Big Glossy Play CTA Button on the right of the detail bar
    Rectangle playBtn = GetStageSelectPlayBtnRect();
    char ctaTxt[48];
    std::snprintf(ctaTxt, sizeof(ctaTxt), "MULAI STAGE %d ->", selectedLevel_ + 1);
    UIHelper::DrawMenuButton(playBtn, ctaTxt, true, Palette::UI_GREEN, visualTime_);

    // Bottom helper bar
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("D-Pad / WASD / Panah / Mouse: Pilih Stage (1-15)  |  Klik / F / K / [X] / Enter: Mulai  |  [Bulat]/Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_TEXT);
}

void LabirinScene::DrawDungeonBackground() const {
    // Rich warm garden-temple atmospheric backdrop gradient
    DrawRectangleGradientV(0, static_cast<int>(ROOM_TOP), SCREEN_WIDTH,
                           static_cast<int>(ROOM_BOTTOM - ROOM_TOP),
                           {26, 40, 48, 255}, {20, 30, 38, 255});

    // 1. Hand-painted carved temple masonry bricks with subtle mossy blocks
    constexpr int bw = 80;
    constexpr int bh = 48;
    for (int row = 0; row < 14; ++row) {
        int y = static_cast<int>(ROOM_TOP) + row * bh;
        int offset = (row % 2 == 0) ? 0 : bw / 2;
        for (int x = -bw; x < SCREEN_WIDTH + bw; x += bw) {
            Rectangle brick{static_cast<float>(x + offset + 2), static_cast<float>(y + 2),
                            static_cast<float>(bw - 4), static_cast<float>(bh - 4)};
            int hash = std::abs(row * 17 + (x / bw) * 31);
            Color col = (hash % 7 == 0) ? Color{36, 56, 56, 255}
                      : ((hash % 3 == 0) ? Color{34, 48, 58, 255} : Color{28, 41, 51, 255});
            DrawRectangleRounded(brick, 0.14f, 4, col);
            DrawRectangle(static_cast<int>(brick.x + 4), static_cast<int>(brick.y + 3),
                          static_cast<int>(brick.width - 8), 3, ColorAlpha(WHITE, 0.045f));
            if (hash % 11 == 0) {
                DrawEllipse(static_cast<int>(brick.x + brick.width * 0.5f), static_cast<int>(brick.y + 7.0f),
                            18.0f, 5.0f, ColorAlpha({84, 178, 108, 255}, 0.22f));
            }
        }
    }

    // 2. Arched Temple Skylight Windows + Diagonal Warm Golden Sunbeams!
    const float archXs[3] = {290.0f, 640.0f, 990.0f};
    for (int i = 0; i < 3; ++i) {
        float ax = archXs[i];
        float ay = ROOM_TOP + 22.0f;
        Rectangle archBox{ax - 38.0f, ay, 76.0f, 92.0f};
        DrawRectangleRounded(archBox, 0.55f, 8, {46, 76, 86, 175});
        DrawRectangleRounded({archBox.x + 7.0f, archBox.y + 8.0f, archBox.width - 14.0f, archBox.height - 14.0f},
                             0.50f, 8, {128, 206, 214, 92});
        DrawRectangleRoundedLinesEx(archBox, 0.55f, 8, 3.0f, ColorAlpha(Palette::INK, 0.45f));
        // Diagonal warm sunbeam shaft streaming down from each skylight arch
        float sway = std::sin(visualTime_ * 0.65f + i * 1.3f) * 10.0f;
        DrawTriangle({ax - 32.0f, ay + 12.0f}, {ax - 120.0f + sway, ROOM_BOTTOM},
                     {ax + 32.0f, ay + 12.0f}, ColorAlpha({255, 242, 186, 255}, 0.055f));
        DrawTriangle({ax + 32.0f, ay + 12.0f}, {ax - 120.0f + sway, ROOM_BOTTOM},
                     {ax + 24.0f + sway, ROOM_BOTTOM}, ColorAlpha({255, 242, 186, 255}, 0.045f));
    }

    // 3. Soft Swaying Hanging Garden Vines Draped from Top Temple Ceiling
    for (int v = 0; v < 7; ++v) {
        float vx = 95.0f + v * 182.0f;
        float len = 46.0f + (v % 3) * 24.0f;
        float swing = std::sin(visualTime_ * 1.6f + v * 1.1f) * 6.0f;
        DrawLineEx({vx, ROOM_TOP}, {vx + swing, ROOM_TOP + len}, 2.5f, ColorAlpha({56, 138, 82, 255}, 0.72f));
        for (int lf = 1; lf <= 4; ++lf) {
            float u = static_cast<float>(lf) / 4.0f;
            Vector2 lp{vx + swing * u, ROOM_TOP + len * u};
            float dir = (lf % 2 == 0) ? 1.0f : -1.0f;
            DrawEllipse(static_cast<int>(lp.x + dir * 6.0f), static_cast<int>(lp.y),
                        6.0f, 3.4f, ColorAlpha({92, 202, 118, 255}, 0.72f));
        }
    }

    // 4. Four Warm Flickering Temple Wall Torches with Radial Light Pools
    const float torchXs[4] = {180.0f, 500.0f, 780.0f, 1100.0f};
    for (int i = 0; i < 4; ++i) {
        Vector2 t{torchXs[i], 210.0f};
        float flicker = 1.0f + 0.09f * std::sin(visualTime_ * 12.0f + i * 1.7f);
        DrawCircleGradient(static_cast<int>(t.x), static_cast<int>(t.y), 96.0f * flicker,
                           ColorAlpha({255, 182, 74, 255}, 0.16f), ColorAlpha({255, 146, 48, 255}, 0.0f));
        DrawRectangleRounded({t.x - 5.0f, t.y + 4.0f, 10.0f, 24.0f}, 0.35f, 4, Palette::WOOD_DARK);
        DrawRectangleRoundedLinesEx({t.x - 5.0f, t.y + 4.0f, 10.0f, 24.0f}, 0.35f, 4, 1.8f, Palette::INK);
        DrawCircleV({t.x, t.y}, 8.0f * flicker, Palette::TUPI_PRIMARY);
        DrawCircleV({t.x, t.y - 2.0f}, 4.8f * flicker, Palette::UI_GOLD);
        DrawCircleV({t.x, t.y - 3.0f}, 2.2f, WHITE);
    }

    DrawRectangleGradientV(0, static_cast<int>(ROOM_BOTTOM - 36), SCREEN_WIDTH, 36,
                           ColorAlpha(BLACK, 0.0f), ColorAlpha({140, 24, 34, 255}, 0.45f));
}

void LabirinScene::DrawConduitWires() const {
    auto drawWire = [&](Vector2 a, Vector2 b, int channel, bool active) {
        Color col = LabirinSimulation::GetChannelColor(channel);
        Color lineCol = ColorAlpha(col, active ? 0.85f : 0.26f);
        float thick = active ? 3.8f : 2.0f;
        Vector2 mid{b.x, a.y};
        if (active) {
            DrawLineEx(a, mid, 8.5f, ColorAlpha(col, 0.22f));
            DrawLineEx(mid, b, 8.5f, ColorAlpha(col, 0.22f));
        }
        DrawLineEx(a, mid, thick, lineCol);
        DrawLineEx(mid, b, thick, lineCol);
        DrawCircleV(mid, active ? 5.5f : 3.5f, lineCol);

        // Animated glowing energy orb traveling along active conduit wires!
        if (active) {
            float u = std::fmod(visualTime_ * 1.45f + static_cast<float>(channel) * 0.27f, 1.0f);
            Vector2 orb = (u < 0.5f)
                ? Vector2{a.x + (mid.x - a.x) * (u * 2.0f), a.y + (mid.y - a.y) * (u * 2.0f)}
                : Vector2{mid.x + (b.x - mid.x) * ((u - 0.5f) * 2.0f), mid.y + (b.y - mid.y) * ((u - 0.5f) * 2.0f)};
            DrawCircleV(orb, 8.0f, ColorAlpha(col, 0.35f));
            DrawCircleV(orb, 4.2f, WHITE);
        }
    };

    for (const auto& btn : sim_.GetButtons()) {
        Vector2 bPos{btn.rect.x + btn.rect.width * 0.5f, btn.rect.y + btn.rect.height * 0.5f};
        for (const auto& m : sim_.GetMechanisms()) {
            if (m.channel != btn.channel) continue;
            drawWire(bPos, {m.rect.x + m.rect.width * 0.5f, m.rect.y + m.rect.height * 0.5f}, btn.channel, btn.pressed);
        }
        for (const auto& mp : sim_.GetMovingPlatforms()) {
            if (mp.channel != btn.channel) continue;
            drawWire(bPos, {mp.startPos.x + mp.size.x * 0.5f, mp.startPos.y + mp.size.y * 0.5f}, btn.channel, btn.pressed);
        }
    }

    for (const auto& lv : sim_.GetLevers()) {
        Vector2 lPos{lv.rect.x + lv.rect.width * 0.5f, lv.rect.y + lv.rect.height * 0.5f};
        for (const auto& m : sim_.GetMechanisms()) {
            if (m.channel != lv.channel) continue;
            drawWire(lPos, {m.rect.x + m.rect.width * 0.5f, m.rect.y + m.rect.height * 0.5f}, lv.channel, lv.activated);
        }
        for (const auto& mp : sim_.GetMovingPlatforms()) {
            if (mp.channel != lv.channel) continue;
            drawWire(lPos, {mp.startPos.x + mp.size.x * 0.5f, mp.startPos.y + mp.size.y * 0.5f}, lv.channel, lv.activated);
        }
    }
}

void LabirinScene::DrawSolids() const {
    for (const auto& s : sim_.GetSolids()) {
        // 2.5D Soft drop shadow under each stone block & ledge
        DrawRectangleRounded({s.x + 3.0f, s.y + 5.0f, s.width, s.height}, 0.08f, 4, ColorAlpha(Palette::INK, 0.34f));

        // Beveled 2.5D temple stone base with darker underside lip
        DrawRectangleRounded(s, 0.08f, 4, {82, 106, 126, 255});
        if (s.height >= 16.0f) {
            DrawRectangle(static_cast<int>(s.x + 2), static_cast<int>(s.y + s.height - 6),
                          static_cast<int>(s.width - 4), 5, ColorAlpha(Palette::INK, 0.24f));
        }
        if (s.width >= 40.0f && s.height >= 20.0f) {
            DrawRectangle(static_cast<int>(s.x + 3), static_cast<int>(s.y + 3),
                          static_cast<int>(s.width - 6), 5, ColorAlpha(WHITE, 0.16f));
            // Subtle hand-drawn masonry block seams
            for (float bx = s.x + 42.0f; bx < s.x + s.width - 14.0f; bx += 42.0f) {
                DrawLineEx({bx, s.y + 8.0f}, {bx, s.y + s.height - 4.0f}, 1.6f, ColorAlpha(Palette::INK, 0.22f));
            }
        }
        DrawRectangleRoundedLinesEx(s, 0.08f, 4, 2.8f, Palette::INK);

        // Lush 2.5D storybook moss/hedge cap + tiny garden blossoms on walkable ledges!
        if (s.width >= 80.0f && s.height <= 60.0f) {
            Rectangle mossCap{s.x, s.y, s.width, 10.0f};
            for (float mx = s.x + 12.0f; mx < s.x + s.width - 10.0f; mx += 22.0f) {
                DrawCircleV({mx, s.y + 10.0f}, 6.8f, Palette::INK);
            }
            for (float mx = s.x + 12.0f; mx < s.x + s.width - 10.0f; mx += 22.0f) {
                DrawCircleV({mx, s.y + 9.2f}, 5.0f, {74, 188, 110, 255});
            }
            DrawRectangleRounded(mossCap, 0.45f, 4, {96, 212, 128, 255});
            DrawRectangle(static_cast<int>(s.x + 5), static_cast<int>(s.y + 2),
                          static_cast<int>(s.width - 10), 3, ColorAlpha(WHITE, 0.38f));
            DrawRectangleRoundedLinesEx(mossCap, 0.45f, 4, 2.2f, Palette::INK);
            // Tiny storybook flowers tucked along wide mossy ledges
            for (float fx = s.x + 34.0f; fx < s.x + s.width - 28.0f; fx += 96.0f) {
                Color flCol = (static_cast<int>(fx) % 2 == 0) ? Color{255, 198, 224, 255} : Palette::UI_GOLD;
                DrawCircleV({fx, s.y + 4.5f}, 3.2f, flCol);
                DrawCircleV({fx, s.y + 4.5f}, 1.4f, WHITE);
            }
        }
    }
}

void LabirinScene::DrawMovingPlatforms() const {
    for (const auto& mp : sim_.GetMovingPlatforms()) {
        Color trim = (mp.channel >= 0) ? LabirinSimulation::GetChannelColor(mp.channel) : Palette::UI_GOLD;

        // Guide rail track between startPos and endPos
        Vector2 a{mp.startPos.x + mp.size.x * 0.5f, mp.startPos.y + mp.size.y * 0.5f};
        Vector2 b{mp.endPos.x + mp.size.x * 0.5f, mp.endPos.y + mp.size.y * 0.5f};
        DrawLineEx(a, b, 6.0f, ColorAlpha(Palette::INK, 0.55f));
        DrawLineEx(a, b, 2.5f, ColorAlpha(trim, 0.50f));
        DrawCircleV(a, 6.0f, Palette::INK);
        DrawCircleV(a, 4.0f, trim);
        DrawCircleV(b, 6.0f, Palette::INK);
        DrawCircleV(b, 4.0f, trim);

        // Platform wooden/brass carriage
        DrawRectangleRounded({mp.rect.x + 2.0f, mp.rect.y + 3.0f, mp.rect.width, mp.rect.height}, 0.38f, 6, ColorAlpha(Palette::INK, 0.4f));
        DrawRectangleRounded(mp.rect, 0.38f, 6, {196, 140, 74, 255});
        DrawRectangleRounded({mp.rect.x + 6.0f, mp.rect.y + 3.0f, mp.rect.width - 12.0f, 5.0f}, 0.5f, 4, ColorAlpha(WHITE, 0.35f));
        DrawRectangleRounded({mp.rect.x + 8.0f, mp.rect.y + mp.rect.height - 7.0f, mp.rect.width - 16.0f, 4.0f}, 0.5f, 4, trim);
        DrawRectangleRoundedLinesEx(mp.rect, 0.38f, 6, 2.8f, Palette::INK);

        // End rivets
        DrawCircleV({mp.rect.x + 12.0f, mp.rect.y + mp.rect.height * 0.5f}, 4.0f, trim);
        DrawCircleV({mp.rect.x + mp.rect.width - 12.0f, mp.rect.y + mp.rect.height * 0.5f}, 4.0f, trim);
    }
}

void LabirinScene::DrawMechanismsAndButtons() const {
    for (const auto& m : sim_.GetMechanisms()) {
        Color col = LabirinSimulation::GetChannelColor(m.channel);

        if (m.kind == MechanismKind::Gate) {
            DrawRectangleLinesEx(m.rect, 2.0f, ColorAlpha(col, 0.35f));
            float curH = m.rect.height * (1.0f - m.openAmount);
            if (curH > 3.0f) {
                Rectangle door{m.rect.x, m.rect.y, m.rect.width, curH};
                DrawRectangleRounded(door, 0.18f, 4, ColorBrightness(col, -0.25f));
                for (float bx = door.x + 7.0f; bx < door.x + door.width - 4.0f; bx += 7.0f) {
                    DrawLineEx({bx, door.y + 3.0f}, {bx, door.y + door.height - 3.0f}, 2.4f, ColorAlpha(WHITE, 0.65f));
                }
                DrawRectangleRoundedLinesEx(door, 0.18f, 4, 3.0f, Palette::INK);
                DrawRectangleRoundedLinesEx({door.x + 2.0f, door.y + 2.0f, door.width - 4.0f, std::max(1.0f, door.height - 4.0f)},
                                            0.14f, 4, 1.5f, col);
            }
        } else {
            if (m.active) {
                DrawRectangleRounded({m.rect.x, m.rect.y + 3.0f, m.rect.width, m.rect.height}, 0.35f, 6, ColorAlpha(Palette::INK, 0.4f));
                DrawRectangleRounded(m.rect, 0.35f, 6, col);
                DrawRectangleRounded({m.rect.x + 6.0f, m.rect.y + 3.0f, m.rect.width - 12.0f, 6.0f}, 0.6f, 4, ColorAlpha(WHITE, 0.45f));
                for (float px = m.rect.x + 18.0f; px < m.rect.x + m.rect.width - 14.0f; px += 28.0f) {
                    DrawLineEx({px, m.rect.y + 4.0f}, {px, m.rect.y + m.rect.height - 4.0f}, 2.4f, ColorAlpha(Palette::INK, 0.35f));
                }
                DrawRectangleRoundedLinesEx(m.rect, 0.35f, 6, 3.0f, Palette::INK);
            } else {
                DrawRectangleRounded(m.rect, 0.35f, 6, ColorAlpha(col, 0.14f));
                DrawRectangleRoundedLinesEx(m.rect, 0.35f, 6, 2.2f, ColorAlpha(col, 0.55f));
                UIHelper::DrawCenteredText("JEMBATAN", static_cast<int>(m.rect.x + m.rect.width * 0.5f),
                                           static_cast<int>(m.rect.y + 5.0f), 12, ColorAlpha(col, 0.72f));
            }
        }
    }

    for (const auto& btn : sim_.GetButtons()) {
        Color col = LabirinSimulation::GetChannelColor(btn.channel);
        Rectangle base{btn.rect.x - 5.0f, btn.rect.y + 5.0f, btn.rect.width + 10.0f, 9.0f};
        DrawRectangleRounded(base, 0.45f, 4, {56, 68, 86, 255});
        DrawRectangleRoundedLinesEx(base, 0.45f, 4, 2.2f, Palette::INK);

        float capH = btn.pressed ? 5.5f : 12.0f;
        float capY = btn.rect.y + (12.0f - capH);
        Rectangle cap{btn.rect.x + 2.0f, capY, btn.rect.width - 4.0f, capH};
        DrawRectangleRounded(cap, 0.50f, 6, btn.pressed ? WHITE : col);
        DrawRectangleRoundedLinesEx(cap, 0.50f, 6, 2.4f, Palette::INK);
        if (btn.pressed) {
            float bPulse = 0.85f + 0.15f * std::sin(visualTime_ * 10.0f);
            Vector2 bc{btn.rect.x + btn.rect.width * 0.5f, btn.rect.y + 2.0f};
            DrawCircleGradient(static_cast<int>(bc.x), static_cast<int>(bc.y), 36.0f * bPulse,
                               ColorAlpha(col, 0.42f), ColorAlpha(col, 0.0f));
            DrawRing(bc, 16.0f * bPulse, 19.0f * bPulse, 0.0f, 360.0f, 24, ColorAlpha(WHITE, 0.45f));
        }

        // 2-Player Sync Weight Button badge (Pico Park style "2P: 0/2" -> "2P: 2/2!")
        float cx = btn.rect.x + btn.rect.width * 0.5f;
        float topOffset = 0.0f;
        if (btn.requiredWeight >= 2) {
            char wBuf[24];
            std::snprintf(wBuf, sizeof(wBuf), "2P: %d/%d", std::min(btn.currentWeight, btn.requiredWeight), btn.requiredWeight);
            Color wCol = (btn.currentWeight >= btn.requiredWeight)
                ? Palette::UI_GREEN
                : ((btn.currentWeight > 0) ? Palette::UI_GOLD : col);
            Rectangle pill{cx - 34.0f, btn.rect.y - 24.0f, 68.0f, 18.0f};
            DrawRectangleRounded(pill, 0.5f, 4, ColorAlpha(Palette::INK, 0.85f));
            DrawRectangleRoundedLinesEx(pill, 0.5f, 4, 1.5f, wCol);
            UIHelper::DrawCenteredOutlinedText(wBuf, static_cast<int>(cx), static_cast<int>(pill.y + 3.0f),
                                               12, wCol, Palette::INK, 1);
            topOffset = 22.0f;
        }

        // Timed button countdown indicator (bar + seconds)
        if (btn.timedDuration > 0.0f) {
            if (btn.timerRemaining > 0.01f) {
                float frac = std::clamp(btn.timerRemaining / btn.timedDuration, 0.0f, 1.0f);
                Rectangle bar{cx - 34.0f, btn.rect.y - 22.0f - topOffset, 68.0f, 10.0f};
                DrawRectangleRounded(bar, 0.5f, 4, {22, 30, 42, 230});
                DrawRectangleRounded({bar.x + 1.5f, bar.y + 1.5f, (bar.width - 3.0f) * frac, bar.height - 3.0f},
                                     0.5f, 4, (frac < 0.28f) ? Palette::UI_RED : col);
                DrawRectangleRoundedLinesEx(bar, 0.5f, 4, 1.5f, Palette::INK);

                char tBuf[16];
                std::snprintf(tBuf, sizeof(tBuf), "%.1fs", btn.timerRemaining);
                UIHelper::DrawCenteredOutlinedText(tBuf, static_cast<int>(cx), static_cast<int>(bar.y - 16.0f),
                                                   13, (frac < 0.28f) ? Palette::UI_RED : Palette::UI_GOLD, Palette::INK, 1);
            } else if (btn.requiredWeight < 2) {
                UIHelper::DrawCenteredOutlinedText("WAKTU", static_cast<int>(cx), static_cast<int>(btn.rect.y - 22.0f),
                                                   11, col, Palette::INK, 1);
            }
        }
    }
}

void LabirinScene::DrawSpringsAndLevers() const {
    // 1. Storybook Cartoon Mushroom Spring Pads!
    for (const auto& sp : sim_.GetSprings()) {
        float cx = sp.rect.x + sp.rect.width * 0.5f;
        float bottomY = sp.rect.y + sp.rect.height;
        float bounceScale = 1.0f + std::sin((sp.compressTimer / 0.35f) * PI * 2.0f) * (sp.compressTimer > 0.01f ? 0.32f : 0.0f);
        float capY = bottomY - 12.0f * bounceScale;

        // Coiled spring stem
        DrawLineEx({cx - 12.0f, bottomY}, {cx + 12.0f, capY + 6.0f}, 4.5f, Palette::INK);
        DrawLineEx({cx + 12.0f, bottomY}, {cx - 12.0f, capY + 6.0f}, 4.5f, Palette::INK);
        DrawLineEx({cx - 12.0f, bottomY}, {cx + 12.0f, capY + 6.0f}, 2.2f, {226, 232, 240, 255});
        DrawLineEx({cx + 12.0f, bottomY}, {cx - 12.0f, capY + 6.0f}, 2.2f, {226, 232, 240, 255});

        // Base plate
        Rectangle base{sp.rect.x + 6.0f, bottomY - 5.0f, sp.rect.width - 12.0f, 5.0f};
        DrawRectangleRounded(base, 0.4f, 4, {78, 92, 112, 255});
        DrawRectangleRoundedLinesEx(base, 0.4f, 4, 2.0f, Palette::INK);

        // Plump red mushroom cap with white spots!
        float capW = sp.rect.width * 0.52f * (2.0f - bounceScale * 0.9f);
        float capH = 12.0f * bounceScale;
        DrawEllipse(static_cast<int>(cx), static_cast<int>(capY), capW + 3.0f, capH + 3.0f, Palette::INK);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(capY), capW, capH, {236, 68, 78, 255});
        DrawCircleV({cx - capW * 0.45f, capY - 2.0f}, 4.2f, WHITE);
        DrawCircleV({cx + capW * 0.42f, capY - 1.5f}, 3.8f, WHITE);
        DrawCircleV({cx, capY - 4.5f}, 4.6f, WHITE);
    }

    // 2. Permanent Lever Switches!
    for (const auto& lv : sim_.GetLevers()) {
        Color col = LabirinSimulation::GetChannelColor(lv.channel);
        float cx = lv.rect.x + lv.rect.width * 0.5f;
        float by = lv.rect.y + lv.rect.height;

        // Mounting pedestal
        Rectangle base{cx - 14.0f, by - 10.0f, 28.0f, 10.0f};
        DrawRectangleRounded(base, 0.4f, 4, {84, 98, 118, 255});
        DrawRectangleRoundedLinesEx(base, 0.4f, 4, 2.2f, Palette::INK);

        // Angled handle (-38 deg OFF left, +38 deg ON right)
        float angle = (lv.activated ? 38.0f : -38.0f) * DEG2RAD;
        Vector2 pivot{cx, by - 9.0f};
        Vector2 tip{pivot.x + std::sin(angle) * 26.0f, pivot.y - std::cos(angle) * 26.0f};
        DrawLineEx(pivot, tip, 7.5f, Palette::INK);
        DrawLineEx(pivot, tip, 4.0f, Palette::WOOD_LIGHT);

        if (lv.activated) {
            DrawCircleV(tip, 15.0f, ColorAlpha(col, 0.34f));
        }
        DrawCircleV(tip, 8.5f, Palette::INK);
        DrawCircleV(tip, 6.2f, lv.activated ? WHITE : col);

        if (!lv.activated) {
            // Subtle "Aksi 2" hint when either player is close
            Rectangle reach{lv.rect.x - 28.0f, lv.rect.y - 24.0f, lv.rect.width + 56.0f, lv.rect.height + 34.0f};
            bool near = CheckCollisionRecs(sim_.GetPlayer(PlayerId::Tupi).rect, reach) ||
                        CheckCollisionRecs(sim_.GetPlayer(PlayerId::Rara).rect, reach);
            if (near) {
                UIHelper::DrawCenteredOutlinedText("Aksi 2 (G/L/X)!", static_cast<int>(cx),
                                                   static_cast<int>(lv.rect.y - 22.0f), 13, Palette::UI_GOLD, Palette::INK, 1);
            }
        }
    }
}

void LabirinScene::DrawSpikes() const {
    for (const auto& sp : sim_.GetSpikes()) {
        constexpr float toothW = 14.0f;
        int count = std::max(1, static_cast<int>(sp.rect.width / toothW));
        float actualW = sp.rect.width / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            float x0 = sp.rect.x + i * actualW;
            float xMid = x0 + actualW * 0.5f;
            float x1 = x0 + actualW;
            float yBot = sp.rect.y + sp.rect.height;
            float yTop = sp.rect.y;
            DrawLineEx({xMid, yTop}, {x0, yBot}, 4.5f, Palette::INK);
            DrawLineEx({xMid, yTop}, {x1, yBot}, 4.5f, Palette::INK);
            DrawTriangle({xMid, yTop}, {x0, yBot}, {x1, yBot}, {228, 236, 246, 255});
            DrawTriangle({xMid, yTop}, {xMid - actualW * 0.24f, yTop + 7.5f},
                         {xMid + actualW * 0.24f, yTop + 7.5f}, Palette::UI_RED);
        }
    }
}

void LabirinScene::DrawCrates() const {
    for (const auto& c : sim_.GetCrates()) {
        float jitter = (c.nudgeShake > 0.01f) ? std::sin(visualTime_ * 55.0f) * 3.0f : 0.0f;
        Rectangle r{c.rect.x + jitter, c.rect.y, c.rect.width, c.rect.height};

        DrawRectangleRounded({r.x + 3.0f, r.y + 4.0f, r.width, r.height}, 0.18f, 6, ColorAlpha(Palette::INK, 0.35f));

        if (c.heavyTwoPlayer) {
            // Iconic Pico Park Heavy "2P" Iron-Bound Block!
            DrawRectangleRounded(r, 0.18f, 6, {194, 118, 52, 255});
            DrawRectangleRounded({r.x + 5.0f, r.y + 4.0f, r.width - 10.0f, 8.0f}, 0.5f, 4, ColorAlpha(Palette::UI_GOLD, 0.45f));
            DrawRectangleRoundedLinesEx({r.x + 4.0f, r.y + 4.0f, r.width - 8.0f, r.height - 8.0f},
                                        0.14f, 4, 2.6f, {92, 62, 46, 255});
            DrawRectangleRoundedLinesEx(r, 0.18f, 6, 3.4f, Palette::INK);

            // Bold "2P" medallion stamped on the front!
            Vector2 mid{r.x + r.width * 0.5f, r.y + r.height * 0.5f};
            DrawCircleV(mid, 14.5f, Palette::INK);
            DrawCircleV(mid, 12.2f, c.beingPushed ? Palette::UI_GREEN : Palette::UI_GOLD);
            UIHelper::DrawCenteredOutlinedText("2P", static_cast<int>(mid.x), static_cast<int>(mid.y - 8.0f),
                                               15, WHITE, Palette::INK, 1);

            if (c.nudgeShake > 0.04f) {
                UIHelper::DrawCenteredOutlinedText("DORONG BERDUA!", static_cast<int>(mid.x),
                                                   static_cast<int>(r.y - 20.0f), 12, Palette::UI_GOLD, Palette::INK, 1);
            }
        } else {
            DrawRectangleRounded(r, 0.18f, 6, Palette::WOOD_LIGHT);
            DrawRectangleRounded({r.x + 5.0f, r.y + 4.0f, r.width - 10.0f, 8.0f}, 0.5f, 4, ColorAlpha(WHITE, 0.24f));

            DrawLineEx({r.x + 7.0f, r.y + 7.0f}, {r.x + r.width - 7.0f, r.y + r.height - 7.0f}, 6.5f, Palette::INK);
            DrawLineEx({r.x + r.width - 7.0f, r.y + 7.0f}, {r.x + 7.0f, r.y + r.height - 7.0f}, 6.5f, Palette::INK);
            DrawLineEx({r.x + 7.0f, r.y + 7.0f}, {r.x + r.width - 7.0f, r.y + r.height - 7.0f}, 3.8f, Palette::WOOD_DARK);
            DrawLineEx({r.x + r.width - 7.0f, r.y + 7.0f}, {r.x + 7.0f, r.y + r.height - 7.0f}, 3.8f, Palette::WOOD_DARK);

            DrawRectangleRoundedLinesEx(r, 0.18f, 6, 3.2f, Palette::INK);
        }

        Color bolt = c.beingPushed ? Palette::UI_GOLD : Color{236, 206, 146, 255};
        Vector2 bolts[4] = {
            {r.x + 8.0f, r.y + 8.0f},
            {r.x + r.width - 8.0f, r.y + 8.0f},
            {r.x + 8.0f, r.y + r.height - 8.0f},
            {r.x + r.width - 8.0f, r.y + r.height - 8.0f}
        };
        for (const auto& b : bolts) {
            DrawCircleV(b, 4.2f, Palette::INK);
            DrawCircleV(b, 2.8f, bolt);
        }
    }
}

void LabirinScene::DrawKeyStarAndExit() const {
    // 1. Exit Archway
    Rectangle door = sim_.GetExitDoor();
    bool unlocked = sim_.IsKeyCollected();

    Rectangle archOuter{door.x - 9.0f, door.y - 9.0f, door.width + 18.0f, door.height + 9.0f};
    DrawRectangleRounded(archOuter, 0.38f, 8, {118, 138, 158, 255});
    DrawRectangleRoundedLinesEx(archOuter, 0.38f, 8, 3.2f, Palette::INK);

    if (unlocked) {
        float pulse = 0.65f + 0.35f * std::sin(visualTime_ * 6.5f);
        Vector2 portalCenter{door.x + door.width * 0.5f, door.y + door.height * 0.54f};
        DrawCircleGradient(static_cast<int>(portalCenter.x), static_cast<int>(portalCenter.y),
                           72.0f + pulse * 14.0f, ColorAlpha(Palette::UI_GREEN, 0.32f), ColorAlpha(Palette::UI_GOLD, 0.0f));
        DrawRectangleRounded(door, 0.36f, 8, Palette::UI_GREEN);
        UIHelper::DrawComicStarburst(portalCenter, 12.0f * pulse, 26.0f * pulse, 8, visualTime_ * 60.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.72f), ColorAlpha(WHITE, 0.55f));
        DrawRectangleRoundedLinesEx(door, 0.36f, 8, 3.0f, Palette::INK);
        DrawRectangleRoundedLinesEx({door.x + 2.0f, door.y + 2.0f, door.width - 4.0f, door.height - 4.0f},
                                    0.34f, 8, 2.0f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("KELUAR!", static_cast<int>(door.x + door.width * 0.5f),
                                           static_cast<int>(door.y - 28.0f), 15, Palette::UI_GREEN, Palette::INK, 2);
    } else {
        DrawRectangleRounded(door, 0.36f, 8, {92, 62, 44, 255});
        DrawRectangleRoundedLinesEx(door, 0.36f, 8, 3.0f, Palette::INK);
        Vector2 lc{door.x + door.width * 0.5f, door.y + door.height * 0.52f};
        DrawCircleLinesV({lc.x, lc.y - 8.0f}, 9.0f, Palette::INK);
        DrawCircleLinesV({lc.x, lc.y - 8.0f}, 7.2f, Palette::UI_GOLD);
        Rectangle lockBody{lc.x - 11.0f, lc.y - 4.0f, 22.0f, 17.0f};
        DrawRectangleRounded(lockBody, 0.30f, 4, Palette::UI_GOLD);
        DrawRectangleRoundedLinesEx(lockBody, 0.30f, 4, 2.4f, Palette::INK);
        DrawCircleV({lc.x, lc.y + 4.0f}, 2.8f, Palette::INK);
        UIHelper::DrawCenteredOutlinedText("TERKUNCI", static_cast<int>(door.x + door.width * 0.5f),
                                           static_cast<int>(door.y - 26.0f), 12, Palette::UI_MUTED, Palette::INK, 1);
    }

    if (unlocked) {
        bool p1In = sim_.GetPlayer(PlayerId::Tupi).inExitDoor;
        bool p2In = sim_.GetPlayer(PlayerId::Rara).inExitDoor;
        DrawCircleV({door.x + 18.0f, door.y + 16.0f}, 8.0f, Palette::INK);
        DrawCircleV({door.x + 18.0f, door.y + 16.0f}, 6.0f, p1In ? Palette::TUPI_PRIMARY : Color{56, 70, 62, 255});
        DrawCircleV({door.x + door.width - 18.0f, door.y + 16.0f}, 8.0f, Palette::INK);
        DrawCircleV({door.x + door.width - 18.0f, door.y + 16.0f}, 6.0f, p2In ? Palette::RARA_PRIMARY : Color{56, 70, 62, 255});
    }

    // 2. Golden Key with warm radial beacon & orbiting magic sparkles!
    if (!unlocked) {
        float bob = std::sin(visualTime_ * 5.0f) * 5.5f;
        Vector2 k{sim_.GetKeyPos().x, sim_.GetKeyPos().y + bob};
        DrawCircleGradient(static_cast<int>(k.x), static_cast<int>(k.y), 40.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.36f), ColorAlpha(Palette::UI_GOLD, 0.0f));
        UIHelper::DrawComicStarburst(k, 14.0f, 26.0f, 8, visualTime_ * 45.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.34f), ColorAlpha(WHITE, 0.16f));
        for (int sp = 0; sp < 3; ++sp) {
            float a = visualTime_ * 3.2f + sp * (2.0f * PI / 3.0f);
            DrawCircleV({k.x + std::cos(a) * 24.0f, k.y + std::sin(a) * 16.0f}, 2.8f, ColorAlpha(WHITE, 0.85f));
        }
        DrawCircleV({k.x - 9.0f, k.y}, 11.5f, Palette::INK);
        DrawLineEx({k.x - 1.0f, k.y}, {k.x + 19.0f, k.y}, 9.0f, Palette::INK);
        DrawLineEx({k.x + 10.0f, k.y}, {k.x + 10.0f, k.y + 10.0f}, 7.5f, Palette::INK);
        DrawLineEx({k.x + 16.0f, k.y}, {k.x + 16.0f, k.y + 9.0f}, 7.5f, Palette::INK);
        DrawCircleV({k.x - 9.0f, k.y}, 8.8f, Palette::UI_GOLD);
        DrawCircleV({k.x - 9.0f, k.y}, 3.8f, {32, 46, 56, 255});
        DrawLineEx({k.x - 1.0f, k.y}, {k.x + 17.5f, k.y}, 5.0f, Palette::UI_GOLD);
        DrawLineEx({k.x + 10.0f, k.y}, {k.x + 10.0f, k.y + 8.5f}, 3.8f, Palette::UI_GOLD);
        DrawLineEx({k.x + 16.0f, k.y}, {k.x + 16.0f, k.y + 7.5f}, 3.8f, Palette::UI_GOLD);
        DrawCircleV({k.x - 11.5f, k.y - 3.0f}, 2.2f, WHITE);
    }

    // 3. Optional Secret Gold Star with radiant sparkle halo
    if (sim_.HasStar() && !sim_.IsStarCollected()) {
        float bob = std::sin(visualTime_ * 4.2f + 1.2f) * 5.0f;
        Vector2 s{sim_.GetStarPos().x, sim_.GetStarPos().y + bob};
        DrawCircleGradient(static_cast<int>(s.x), static_cast<int>(s.y), 38.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.36f), ColorAlpha(Palette::UI_GOLD, 0.0f));
        UIHelper::DrawComicStarburst(s, 9.0f, 20.0f, 5, visualTime_ * 48.0f, Palette::UI_GOLD, Palette::INK);
        DrawCircleV({s.x - 3.0f, s.y - 3.0f}, 3.2f, WHITE);
    }
}

void LabirinScene::DrawPlayers() const {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        const auto& p = sim_.GetPlayer(pid);

        CharacterVisualState vs;
        vs.pos = {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height};
        vs.facing = {p.facingX, 0.0f};
        vs.walkPhase = p.walkPhase;
        vs.isMoving = p.isMoving && p.onGround;
        vs.hopHeight = 0.0f;
        vs.emoteTimer = p.inExitDoor && sim_.IsKeyCollected() ? 0.5f : 0.0f;
        vs.scale = 0.90f;
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter(pid, vs);
    }
}

void LabirinScene::DrawHUD(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, static_cast<int>(ROOM_TOP), {20, 28, 38, 245});
    DrawLineEx({0.0f, ROOM_TOP}, {static_cast<float>(SCREEN_WIDTH), ROOM_TOP}, 2.0f, ColorAlpha(Palette::UI_GREEN, 0.55f));

    char lvlBuf[48];
    std::snprintf(lvlBuf, sizeof(lvlBuf), "< STAGE %d/%d", sim_.GetCurrentLevelIndex() + 1, LEVEL_COUNT);
    Rectangle lvlPill = GetInGameStageBtnRect();
    bool lvlHover = input.IsMouseHovered(lvlPill);
    UIHelper::DrawGlossyRect(lvlPill,
                             lvlHover ? Color{86, 226, 154, 255} : Color{58, 204, 134, 255},
                             lvlHover ? Color{42, 168, 108, 255} : Color{28, 146, 92, 255},
                             lvlHover ? Palette::UI_GOLD : Color{140, 246, 186, 255}, 0.35f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(lvlBuf, static_cast<int>(lvlPill.x + lvlPill.width * 0.5f), 25, 16, WHITE, Palette::INK, 1);

    UIHelper::DrawOutlinedText(sim_.GetLevelName().c_str(), 174, 10, 19, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawTextSmooth(sim_.GetLevelHint().c_str(), 174, 37, 13, Palette::UI_TEXT);

    // Star status mini-pill
    bool starGot = sim_.IsStarCollected() ||
                   ((SaveManager::Get().labirinStarsMask & (1u << sim_.GetCurrentLevelIndex())) != 0u);
    Rectangle starPill{SCREEN_WIDTH - 404.0f, 12.0f, 52.0f, 42.0f};
    UIHelper::DrawPanel(starPill, Palette::UI_PANEL_LIGHT, starGot ? Palette::UI_GOLD : Palette::UI_BORDER, 0.35f, 2.0f);
    UIHelper::DrawComicStarburst({starPill.x + 26.0f, starPill.y + 21.0f}, 6.0f, 13.5f, 5,
                                 starGot ? visualTime_ * 35.0f : 0.0f,
                                 starGot ? Palette::UI_GOLD : Color{68, 78, 96, 255}, Palette::INK);

    // Key status pill
    Rectangle keyPill{SCREEN_WIDTH - 342.0f, 12.0f, 152.0f, 42.0f};
    bool hasKey = sim_.IsKeyCollected();
    if (hasKey) {
        UIHelper::DrawGlossyRect(keyPill, {255, 206, 56, 255}, {214, 146, 22, 255}, WHITE, 0.35f, 2.0f);
    } else {
        UIHelper::DrawPanel(keyPill, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.35f, 2.0f);
    }
    UIHelper::DrawCenteredOutlinedText(hasKey ? "KUNCI: SIAP!" : "KUNCI: BELUM",
                                       static_cast<int>(keyPill.x + keyPill.width * 0.5f), 25, 15,
                                       hasKey ? WHITE : Palette::UI_MUTED, Palette::INK, 1);

    // Timer + Restart pill
    Rectangle statPill{SCREEN_WIDTH - 178.0f, 12.0f, 162.0f, 42.0f};
    UIHelper::DrawPanel(statPill, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.35f, 1.5f);
    int secs = static_cast<int>(sim_.GetTotalTime());
    char statTxt[48];
    std::snprintf(statTxt, sizeof(statTxt), "%02d:%02d | Ulang: %d", secs / 60, secs % 60, sim_.GetRestartCount());
    UIHelper::DrawCenteredText(statTxt, static_cast<int>(statPill.x + statPill.width * 0.5f), 25, 14, Palette::UI_TEXT);

    // Bottom footer controls bar
    DrawRectangle(0, static_cast<int>(ROOM_BOTTOM), SCREEN_WIDTH,
                  SCREEN_HEIGHT - static_cast<int>(ROOM_BOTTOM), {20, 28, 38, 245});
    const auto& p1 = input.GetState(PlayerId::Tupi);
    const auto& p2 = input.GetState(PlayerId::Rara);
    std::string p1Hint = p1.gamepadConnected
        ? ("P1 " + p1.controllerTag + ": Jalan | [X]: Lompat | [Kotak]: Tarik Kotak / Tuas")
        : "P1 [KB]: A/D Jalan | F: Lompat | G: Tarik Kotak / Tuas";
    std::string p2Hint = p2.gamepadConnected
        ? ("P2 " + p2.controllerTag + ": Jalan | [X]: Lompat | [Kotak]: Tarik Kotak / Tuas")
        : "P2 [KB]: Panah Jalan | K: Lompat | L: Tarik Kotak / Tuas";

    UIHelper::DrawTextSmooth(p1Hint.c_str(), 24, SCREEN_HEIGHT - 34, 14, Palette::TUPI_SECONDARY);
    int p2W = UIHelper::MeasureTextSmooth(p2Hint.c_str(), 14);
    UIHelper::DrawTextSmooth(p2Hint.c_str(), SCREEN_WIDTH - 24 - p2W, SCREEN_HEIGHT - 34, 14, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Saling Injak | Kotak & Tombol 2P | Tab/Klik Stage: Pilih Stage | START/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 16, 12, Palette::UI_MUTED);
}

void LabirinScene::DrawVictoryOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GREEN, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow("BERHASIL KABUR DARI LABIRIN!", SCREEN_WIDTH / 2, 114, 29, Palette::UI_GREEN);
    UIHelper::DrawCenteredText("Kerja sama luar biasa! Semua 15 stage Pico Park selesai!", SCREEN_WIDTH / 2, 152, 17, Palette::UI_GOLD);

    // Bintang Taman bonus pill!
    Rectangle bonusPill{SCREEN_WIDTH * 0.5f - 108.0f, 180.0f, 216.0f, 30.0f};
    UIHelper::DrawGlossyRect(bonusPill, {248, 198, 56, 255}, {204, 134, 24, 255}, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("+20 BINTANG TAMAN!", SCREEN_WIDTH / 2, 187, 14, WHITE, Palette::INK, 1);

    CharacterVisualState tVS;
    tVS.pos = {SCREEN_WIDTH * 0.5f - 82.0f, 272.0f};
    tVS.facing = {1.0f, 0.0f};
    tVS.walkPhase = visualTime_;
    tVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 16.0f;
    tVS.emoteTimer = 1.0f;
    tVS.scale = 1.25f;
    tVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tVS);

    CharacterVisualState rVS;
    rVS.pos = {SCREEN_WIDTH * 0.5f + 82.0f, 272.0f};
    rVS.facing = {-1.0f, 0.0f};
    rVS.walkPhase = visualTime_ + 0.5f;
    rVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f + 0.8f)) * 16.0f;
    rVS.emoteTimer = 1.0f;
    rVS.scale = 1.25f;
    rVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, rVS);

    int secs = static_cast<int>(sim_.GetTotalTime());
    char timeVal[16], starVal[24], lvlVal[24];
    std::snprintf(timeVal, sizeof(timeVal), "%02d:%02d", secs / 60, secs % 60);
    std::snprintf(starVal, sizeof(starVal), "%d / %d",
                  CountMaskBits(SaveManager::Get().labirinStarsMask), LEVEL_COUNT);
    std::snprintf(lvlVal, sizeof(lvlVal), "%d / %d",
                  CountMaskBits(SaveManager::Get().labirinClearedMask), LEVEL_COUNT);

    float pillW = 180.0f;
    float pillGap = 18.0f;
    float pillX = modal.x + (modal.width - (pillW * 3.0f + pillGap * 2.0f)) * 0.5f;
    UIHelper::DrawStatPill({pillX, 304.0f, pillW, 48.0f}, "STAGE SELESAI", lvlVal, Palette::UI_GREEN);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap), 304.0f, pillW, 48.0f}, "BINTANG EMAS", starVal, Palette::UI_GOLD);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap) * 2.0f, 304.0f, pillW, 48.0f}, "TOTAL WAKTU", timeVal, Palette::TUPI_ACCENT);

    const char* opts[3] = {"Pilih Stage (1-15)", "Main Dari Stage 1", "Kembali ke Playground"};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 62.0f, modal.width - 230.0f, 48.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == victorySelection_, Palette::UI_GREEN, visualTime_);
    }

    UIHelper::DrawCenteredText("Klik Mouse / Atas-Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
