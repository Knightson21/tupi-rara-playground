#include "scenes/MainMenuScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "core/SettingsManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace trp {

MainMenuScene::MainMenuScene() {
    Reset();
}

void MainMenuScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void MainMenuScene::Reset() {
    activePanel_ = SubPanel::None;
    menuSelection_ = 0;
    settingsSelection_ = 0;
    inputGuard_ = 0.25f;
    ambientTimer_ = 0.0f;
    particles_.Clear();
}

void MainMenuScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    particles_.Update(dt);

    // Gentle floating sunbeam/petal particles in high animation quality
    const bool highAnim = (SettingsManager::Get().animQuality == AnimationQuality::High);
    ambientTimer_ -= dt;
    if (ambientTimer_ <= 0.0f) {
        Particle p;
        p.pos = {static_cast<float>(GetRandomValue(60, SCREEN_WIDTH - 60)),
                 static_cast<float>(GetRandomValue(90, 560))};
        p.vel = {static_cast<float>(GetRandomValue(10, 26)), static_cast<float>(GetRandomValue(-18, -6))};
        p.size = 3.5f;
        p.endSize = 0.5f;
        p.maxLife = 2.8f;
        p.life = p.maxLife;
        p.drag = 0.99f;
        p.color = ColorAlpha({255, 248, 178, 255}, 0.65f);
        p.shape = ParticleShape::Star;
        particles_.Spawn(p);
        ambientTimer_ = highAnim ? 0.35f : 0.85f;
    }

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    if (activePanel_ == SubPanel::None) {
        UpdateMainButtons(input, manager);
    } else if (activePanel_ == SubPanel::Settings) {
        UpdateSettingsPanel(input);
    } else {
        // HowToPlay or About -> confirm, cancel, or mouse click on close button / outside modal closes modal
        Rectangle modal = (activePanel_ == SubPanel::HowToPlay)
                              ? Rectangle{SCREEN_WIDTH * 0.5f - 390.0f, 82.0f, 780.0f, 556.0f}
                              : Rectangle{SCREEN_WIDTH * 0.5f - 330.0f, 114.0f, 660.0f, 492.0f};
        Rectangle closeBtn = (activePanel_ == SubPanel::HowToPlay)
                                 ? Rectangle{modal.x + 210.0f, modal.y + modal.height - 80.0f, modal.width - 420.0f, 50.0f}
                                 : Rectangle{modal.x + 170.0f, modal.y + modal.height - 80.0f, modal.width - 340.0f, 50.0f};
        bool clickedClose = input.IsMouseClicked(closeBtn) ||
                            (input.IsMouseLeftPressed() && !input.IsMouseHovered(modal));
        if (input.IsAnyConfirmPressed() || input.IsAnyCancelPressed() || input.IsAnyPausePressed() || clickedClose) {
            AudioManager::PlaySfx(SfxType::UiBack);
            activePanel_ = SubPanel::None;
        }
    }
}

void MainMenuScene::UpdateMainButtons(const InputManager& input, SceneManager& manager) {
    // Top-right F11 fullscreen badge & Ekspedisi LEGO 5-Stage replay badge below it
    Rectangle f11Badge{SCREEN_WIDTH - 196.0f, 18.0f, 174.0f, 36.0f};
    Rectangle legoBadge{SCREEN_WIDTH - 246.0f, 64.0f, 224.0f, 36.0f};
    if (input.IsMouseClicked(f11Badge)) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        SettingsManager::RequestFullscreenToggle();
        return;
    }
    if (input.IsMouseClicked(legoBadge)) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        manager.RequestSceneChange(SceneType::GerbangPetualangan);
        return;
    }

    // Layout: 0 = MULAI BERMAIN (top), [1=PENGATURAN | 2=CARA BERMAIN], [3=TENTANG GAME | 4=KELUAR GAME]
    int prev = menuSelection_;
    if (input.IsAnyDownPressed()) {
        if (menuSelection_ == 0) menuSelection_ = 1;
        else if (menuSelection_ == 1) menuSelection_ = 3;
        else if (menuSelection_ == 2) menuSelection_ = 4;
        else menuSelection_ = 0;
    }
    if (input.IsAnyUpPressed()) {
        if (menuSelection_ == 0) menuSelection_ = 3;
        else if (menuSelection_ == 1 || menuSelection_ == 2) menuSelection_ = 0;
        else if (menuSelection_ == 3) menuSelection_ = 1;
        else if (menuSelection_ == 4) menuSelection_ = 2;
    }
    if (input.IsAnyLeftPressed()) {
        if (menuSelection_ == 2) menuSelection_ = 1;
        else if (menuSelection_ == 4) menuSelection_ = 3;
        else if (menuSelection_ == 1) menuSelection_ = 2;
        else if (menuSelection_ == 3) menuSelection_ = 4;
    }
    if (input.IsAnyRightPressed()) {
        if (menuSelection_ == 1) menuSelection_ = 2;
        else if (menuSelection_ == 3) menuSelection_ = 4;
        else if (menuSelection_ == 2) menuSelection_ = 1;
        else if (menuSelection_ == 4) menuSelection_ = 3;
    }

    // Calibrated mouse hover & click matching DrawMainButtons() geometry
    const float btnW = 240.0f;
    const float btnH = 56.0f;
    const float gapX = 24.0f;
    const float gapY = 18.0f;
    const float startX = SCREEN_WIDTH * 0.5f - btnW - gapX * 0.5f;
    const float startY = 392.0f;
    const Rectangle btnRects[5] = {
        {SCREEN_WIDTH * 0.5f - 210.0f, 266.0f, 420.0f, 84.0f},
        {startX, startY, btnW, btnH},
        {startX + btnW + gapX, startY, btnW, btnH},
        {startX, startY + btnH + gapY, btnW, btnH},
        {startX + btnW + gapX, startY + btnH + gapY, btnW, btnH}
    };

    bool mouseActivated = false;
    for (int i = 0; i < 5; ++i) {
        if (input.IsMouseMoved() && input.IsMouseHovered(btnRects[i])) {
            menuSelection_ = i;
        }
        if (input.IsMouseClicked(btnRects[i])) {
            menuSelection_ = i;
            mouseActivated = true;
        }
    }

    if (menuSelection_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyConfirmPressed() || mouseActivated) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (menuSelection_ == 0) {
            if (!SaveManager::Get().introAdventureCleared) {
                manager.RequestSceneChange(SceneType::GerbangPetualangan);
            } else {
                manager.RequestSceneChange(SceneType::Hub);
            }
        } else if (menuSelection_ == 1) {
            activePanel_ = SubPanel::Settings;
            settingsSelection_ = 0;
        } else if (menuSelection_ == 2) {
            activePanel_ = SubPanel::HowToPlay;
        } else if (menuSelection_ == 3) {
            activePanel_ = SubPanel::About;
        } else if (menuSelection_ == 4) {
            manager.RequestExit();
        }
    }
}

void MainMenuScene::UpdateSettingsPanel(const InputManager& input) {
    constexpr int rows = 8; // 0:Master, 1:Music, 2:SFX, 3:MusicToggle, 4:SfxToggle, 5:Fullscreen, 6:AnimQuality, 7:Back
    int prevSel = settingsSelection_;
    if (input.IsAnyUpPressed()) {
        settingsSelection_ = (settingsSelection_ + rows - 1) % rows;
    }
    if (input.IsAnyDownPressed()) {
        settingsSelection_ = (settingsSelection_ + 1) % rows;
    }

    auto& cfg = SettingsManager::GetMutable();
    bool changed = false;
    bool clickedBack = false;
    bool clickedToggleRow = false;

    // Mouse hover, click, and live volume slider dragging
    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 76.0f, 660.0f, 574.0f};
    float y0 = modal.y + 72.0f;
    for (int i = 0; i < 7; ++i) {
        Rectangle row{modal.x + 34.0f, y0 + i * 56.0f, modal.width - 68.0f, 46.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(row)) {
            settingsSelection_ = i;
        }
        if (i < 3) {
            Rectangle sliderHit{row.x + row.width - 238.0f, row.y + 4.0f, 166.0f, 38.0f};
            if (input.IsMouseHeld(sliderHit)) {
                settingsSelection_ = i;
                float barX = row.x + row.width - 230.0f;
                float barW = 150.0f;
                float norm = std::clamp((input.GetMouseVirtualPos().x - barX) / barW, 0.0f, 1.0f);
                float snapped = std::round(norm * 20.0f) / 20.0f; // crisp 5% increments
                float* target = (i == 0) ? &cfg.masterVolume : (i == 1 ? &cfg.musicVolume : &cfg.sfxVolume);
                if (std::fabs(*target - snapped) > 0.001f) {
                    *target = snapped;
                    changed = true;
                }
            }
        } else if (input.IsMouseClicked(row)) {
            settingsSelection_ = i;
            clickedToggleRow = true;
        }
    }

    Rectangle backBtn{modal.x + 140.0f, y0 + 7 * 56.0f + 12.0f, modal.width - 280.0f, 52.0f};
    if (input.IsMouseMoved() && input.IsMouseHovered(backBtn)) {
        settingsSelection_ = 7;
    }
    if (input.IsMouseClicked(backBtn) || (input.IsMouseLeftPressed() && !input.IsMouseHovered(modal))) {
        settingsSelection_ = 7;
        clickedBack = true;
    }

    if (settingsSelection_ != prevSel) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    int delta = 0;
    if (input.IsAnyLeftPressed()) delta = -1;
    if (input.IsAnyRightPressed()) delta = +1;

    if (delta != 0) {
        switch (settingsSelection_) {
            case 0:
                cfg.masterVolume = std::clamp(std::round((cfg.masterVolume + delta * 0.1f) * 10.0f) / 10.0f, 0.0f, 1.0f);
                changed = true;
                break;
            case 1:
                cfg.musicVolume = std::clamp(std::round((cfg.musicVolume + delta * 0.1f) * 10.0f) / 10.0f, 0.0f, 1.0f);
                changed = true;
                break;
            case 2:
                cfg.sfxVolume = std::clamp(std::round((cfg.sfxVolume + delta * 0.1f) * 10.0f) / 10.0f, 0.0f, 1.0f);
                changed = true;
                break;
            case 3:
                cfg.musicEnabled = !cfg.musicEnabled;
                changed = true;
                break;
            case 4:
                cfg.sfxEnabled = !cfg.sfxEnabled;
                changed = true;
                break;
            case 5:
                cfg.fullscreen = !cfg.fullscreen;
                SettingsManager::RequestFullscreenToggle();
                changed = true;
                break;
            case 6:
                cfg.animQuality = (cfg.animQuality == AnimationQuality::High)
                                      ? AnimationQuality::Medium
                                      : AnimationQuality::High;
                changed = true;
                break;
            default:
                break;
        }
    }

    if (input.IsAnyConfirmPressed() || clickedToggleRow || clickedBack) {
        if (settingsSelection_ == 3) {
            cfg.musicEnabled = !cfg.musicEnabled;
            changed = true;
        } else if (settingsSelection_ == 4) {
            cfg.sfxEnabled = !cfg.sfxEnabled;
            changed = true;
        } else if (settingsSelection_ == 5) {
            cfg.fullscreen = !cfg.fullscreen;
            SettingsManager::RequestFullscreenToggle();
            changed = true;
        } else if (settingsSelection_ == 6) {
            cfg.animQuality = (cfg.animQuality == AnimationQuality::High)
                                  ? AnimationQuality::Medium
                                  : AnimationQuality::High;
            changed = true;
        } else if (settingsSelection_ == 7) {
            AudioManager::PlaySfx(SfxType::UiBack);
            SettingsManager::Save();
            activePanel_ = SubPanel::None;
            return;
        }
    }

    if (changed) {
        AudioManager::ApplySettings();
        SettingsManager::Save();
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        SettingsManager::Save();
        activePanel_ = SubPanel::None;
    }
}

void MainMenuScene::Draw(const InputManager& input) const {
    DrawParkEntranceBackground();
    particles_.Draw();
    DrawCharacterShowcase();
    DrawLogo();
    DrawMainButtons();

    // Top-right fullscreen hint signboard
    Rectangle f11Badge{SCREEN_WIDTH - 196.0f, 18.0f, 174.0f, 36.0f};
    UIHelper::DrawGlossyRect(f11Badge, {78, 128, 188, 255}, {44, 78, 126, 255}, {148, 206, 255, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("F11: Layar Penuh", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                                       static_cast<int>(f11Badge.y + 10.0f), 14, WHITE, Palette::INK, 1);

    // Top-left live P1 & P2 controller pill
    Rectangle pBadge{20.0f, 18.0f, 246.0f, 64.0f};
    UIHelper::DrawPanel(pBadge, ColorAlpha(Palette::UI_PANEL, 0.88f), Palette::UI_GOLD, 0.24f, 2.2f);
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {44.0f, 36.0f}, 11.0f);
    std::string p1BadgeTxt = s1.gamepadConnected ? ("P1 TUPI: " + s1.statusLabel) : "P1 TUPI: Keyboard";
    UIHelper::DrawTextSmooth(p1BadgeTxt.c_str(), 64, 29, 13, Palette::TUPI_SECONDARY);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {44.0f, 64.0f}, 11.0f);
    std::string p2BadgeTxt = s2.gamepadConnected ? ("P2 RARA: " + s2.statusLabel) : "P2 RARA: Keyboard";
    UIHelper::DrawTextSmooth(p2BadgeTxt.c_str(), 64, 57, 13, Palette::RARA_SECONDARY);

    // Bottom navigation helper ribbon
    Rectangle bottomBar{SCREEN_WIDTH * 0.5f - 360.0f, SCREEN_HEIGHT - 44.0f, 720.0f, 32.0f};
    UIHelper::DrawPanel(bottomBar, ColorAlpha(Palette::UI_PANEL, 0.88f), {92, 206, 244, 200}, 0.45f, 1.8f);
    UIHelper::DrawCenteredText("Stik PS3/PS4 / Keyboard / Mouse!  |  D-Pad/Atas-Bawah: Pilih  |  [X]/F/K/Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 34, 13, Palette::UI_TEXT);

    if (activePanel_ == SubPanel::Settings) {
        DrawSettingsModal();
    } else if (activePanel_ == SubPanel::HowToPlay) {
        DrawHowToPlayModal(input);
    } else if (activePanel_ == SubPanel::About) {
        DrawAboutModal();
    }
}

void MainMenuScene::DrawParkEntranceBackground() const {
    const bool highAnim = (SettingsManager::Get().animQuality == AnimationQuality::High);

    // 1. Hand-painted sunlit sky gradient
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 440, {92, 190, 252, 255}, {204, 240, 255, 255});

    // Warm sunbeam glow top-left
    DrawCircleGradient(170, 90, 260.0f, ColorAlpha({255, 248, 178, 255}, 0.45f), ColorAlpha(WHITE, 0.0f));

    // 2. Drifting fluffy storybook clouds
    auto drawCloud = [&](float baseX, float y, float sc) {
        float x = std::fmod(baseX + elapsedTime_ * (highAnim ? 12.0f : 5.0f), SCREEN_WIDTH + 260.0f) - 130.0f;
        DrawCircleV({x, y}, 28.0f * sc, ColorAlpha(WHITE, 0.88f));
        DrawCircleV({x + 26.0f * sc, y - 10.0f * sc}, 34.0f * sc, ColorAlpha(WHITE, 0.92f));
        DrawCircleV({x + 58.0f * sc, y - 2.0f * sc}, 26.0f * sc, ColorAlpha(WHITE, 0.88f));
        DrawEllipse(static_cast<int>(x + 28.0f * sc), static_cast<int>(y + 12.0f * sc), 52.0f * sc, 16.0f * sc, ColorAlpha(WHITE, 0.92f));
    };
    drawCloud(140.0f, 118.0f, 1.0f);
    drawCloud(580.0f, 88.0f, 0.82f);
    drawCloud(960.0f, 134.0f, 1.12f);

    // Occasional distant animated birds gliding across sky
    if (highAnim) {
        for (int b = 0; b < 3; ++b) {
            float bx = std::fmod(220.0f + b * 290.0f + elapsedTime_ * 26.0f, SCREEN_WIDTH + 120.0f) - 60.0f;
            float by = 148.0f + b * 24.0f + std::sin(elapsedTime_ * 3.0f + b) * 7.0f;
            float flap = std::sin(elapsedTime_ * 9.5f + b * 1.4f) * 5.0f;
            DrawLineEx({bx - 9.0f, by - flap}, {bx, by}, 2.2f, ColorAlpha(Palette::INK, 0.55f));
            DrawLineEx({bx, by}, {bx + 9.0f, by - flap}, 2.2f, ColorAlpha(Palette::INK, 0.55f));
        }
    }

    // 3. Distant Amusement Park Skyline (Ferris Wheel + Carnival Tent + Castle Silhouette!)
    // Ferris wheel gently rotating in distance
    Vector2 fw{760.0f, 365.0f};
    float fwR = 86.0f;
    float fwRot = elapsedTime_ * (highAnim ? 12.0f : 4.0f);
    DrawLineEx({fw.x - 36.0f, 465.0f}, fw, 5.0f, ColorAlpha({146, 174, 214, 255}, 0.85f));
    DrawLineEx({fw.x + 36.0f, 465.0f}, fw, 5.0f, ColorAlpha({146, 174, 214, 255}, 0.85f));
    DrawCircleLinesV(fw, fwR, ColorAlpha({156, 186, 224, 255}, 0.85f));
    DrawCircleLinesV(fw, fwR - 3.0f, ColorAlpha(WHITE, 0.65f));
    const Color cabCols[4] = {Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GOLD, Palette::TUPI_ACCENT};
    for (int i = 0; i < 8; ++i) {
        float ang = (fwRot + i * 45.0f) * DEG2RAD;
        Vector2 spoke{fw.x + std::cos(ang) * fwR, fw.y + std::sin(ang) * fwR};
        DrawLineEx(fw, spoke, 2.0f, ColorAlpha({166, 194, 232, 255}, 0.72f));
        DrawCircleV(spoke, 7.5f, ColorAlpha(cabCols[i % 4], 0.82f));
    }

    // Distant striped carnival tent on right
    Vector2 tTop{930.0f, 336.0f};
    DrawTriangle(tTop, {858.0f, 412.0f}, {1002.0f, 412.0f}, ColorAlpha({248, 128, 148, 255}, 0.85f));
    DrawTriangle(tTop, {898.0f, 412.0f}, {962.0f, 412.0f}, ColorAlpha({255, 236, 174, 255}, 0.85f));
    DrawRectangle(868, 412, 124, 52, ColorAlpha({248, 228, 198, 255}, 0.82f));

    // Distant fairytale castle on left
    Color castleCol = ColorAlpha({176, 196, 226, 255}, 0.86f);
    DrawRectangle(340, 360, 120, 96, castleCol);
    DrawRectangle(324, 330, 32, 126, castleCol);
    DrawRectangle(444, 330, 32, 126, castleCol);
    DrawTriangle({340.0f, 296.0f}, {318.0f, 332.0f}, {362.0f, 332.0f}, ColorAlpha(Palette::TUPI_ACCENT, 0.85f));
    DrawTriangle({460.0f, 296.0f}, {438.0f, 332.0f}, {482.0f, 332.0f}, ColorAlpha(Palette::RARA_PRIMARY, 0.85f));

    // 4. Layered rolling green park hills
    DrawEllipse(220, 560, 460, 190, {118, 204, 88, 255});
    DrawEllipse(1060, 555, 480, 195, {112, 198, 84, 255});
    DrawEllipse(640, 615, 620, 210, Palette::GRASS_LIGHT);
    DrawRectangle(0, 520, SCREEN_WIDTH, 200, Palette::GRASS_DARK);
    DrawEllipse(640, 540, 660, 95, Palette::GRASS_LIGHT);

    // 5. Winding sandy entrance pathway leading into the park (path drawn behind foreground plaza for seamless join!)
    DrawLineEx({640.0f, 610.0f}, {840.0f, 472.0f}, 54.0f, Palette::PATH_BORDER);
    DrawLineEx({640.0f, 610.0f}, {840.0f, 472.0f}, 42.0f, Palette::PATH_BASE);
    DrawEllipse(640, 645, 360, 74, Palette::PATH_BORDER);
    DrawEllipse(640, 648, 344, 64, Palette::PATH_BASE);

    // 6. Festive carnival bunting flags draped across top sky!
    const Color flags[4] = {Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
    auto drawBuntingArc = [&](Vector2 a, Vector2 b, int n) {
        DrawLineEx(a, b, 3.0f, Palette::INK);
        for (int i = 0; i < n; ++i) {
            float t0 = static_cast<float>(i) / static_cast<float>(n);
            float t1 = static_cast<float>(i + 0.82f) / static_cast<float>(n);
            float tm = (t0 + t1) * 0.5f;
            float sag0 = std::sin(t0 * PI) * 20.0f;
            float sag1 = std::sin(t1 * PI) * 20.0f;
            float sagm = std::sin(tm * PI) * 20.0f;
            Vector2 p1{a.x + (b.x - a.x) * t0, a.y + (b.y - a.y) * t0 + sag0};
            Vector2 p2{a.x + (b.x - a.x) * t1, a.y + (b.y - a.y) * t1 + sag1};
            if (p1.x > p2.x) std::swap(p1, p2);
            float sway = std::sin(elapsedTime_ * 3.8f + i * 0.6f) * 3.0f;
            Vector2 tip{a.x + (b.x - a.x) * tm + sway, a.y + (b.y - a.y) * tm + sagm + 26.0f};
            DrawLineEx(p1, tip, 2.5f, Palette::INK);
            DrawLineEx(p2, tip, 2.5f, Palette::INK);
            DrawTriangle(p1, tip, p2, flags[i % 4]);
        }
    };
    drawBuntingArc({220.0f, 22.0f}, {585.0f, 74.0f}, 7);
    drawBuntingArc({1060.0f, 22.0f}, {695.0f, 74.0f}, 7);

    // 7. Large illustrated storybook trees framing left & right edges
    auto drawBigTree = [&](float tx, float ty, float r) {
        float sway = std::sin(elapsedTime_ * 1.8f + tx * 0.01f) * (highAnim ? 3.5f : 1.0f);
        // Trunk
        DrawRectangleRounded({tx - 18.0f, ty + 20.0f, 36.0f, 150.0f}, 0.3f, 6, Palette::WOOD_MID);
        DrawRectangleRoundedLinesEx({tx - 18.0f, ty + 20.0f, 36.0f, 150.0f}, 0.3f, 6, 3.0f, Palette::INK);
        // Multi-puff hand-inked canopy
        Vector2 c{tx + sway, ty};
        DrawCircleV(c, r + 4.0f, Palette::INK);
        DrawCircleV({c.x - r * 0.52f, c.y + r * 0.22f}, r * 0.72f + 4.0f, Palette::INK);
        DrawCircleV({c.x + r * 0.52f, c.y + r * 0.20f}, r * 0.72f + 4.0f, Palette::INK);
        DrawCircleV({c.x, c.y - r * 0.42f}, r * 0.74f + 4.0f, Palette::INK);
        DrawCircleV(c, r, {72, 156, 68, 255});
        DrawCircleV({c.x - r * 0.52f, c.y + r * 0.22f}, r * 0.72f, {64, 146, 62, 255});
        DrawCircleV({c.x + r * 0.52f, c.y + r * 0.20f}, r * 0.72f, {64, 146, 62, 255});
        DrawCircleV({c.x, c.y - r * 0.42f}, r * 0.74f, {86, 178, 76, 255});
        DrawCircleV({c.x - r * 0.18f, c.y - r * 0.36f}, r * 0.52f, {126, 212, 92, 255});
    };
    drawBigTree(68.0f, 326.0f, 82.0f);
    drawBigTree(1212.0f, 326.0f, 82.0f);

    // 8. Foreground corner flower bushes
    const Vector2 flowers[8] = {
        {118, 620}, {210, 646}, {326, 634}, {954, 634},
        {1070, 646}, {1164, 620}, {162, 570}, {1118, 570}
    };
    const Color fCols[4] = {Palette::UI_GOLD, Palette::RARA_PRIMARY, WHITE, Palette::TUPI_PRIMARY};
    for (int i = 0; i < 8; ++i) {
        float sw = std::sin(elapsedTime_ * 2.5f + i) * 2.0f;
        Vector2 p{flowers[i].x + sw, flowers[i].y};
        DrawCircleV({p.x - 5, p.y}, 5.5f, Palette::INK);
        DrawCircleV({p.x + 5, p.y}, 5.5f, Palette::INK);
        DrawCircleV({p.x, p.y - 5}, 5.5f, Palette::INK);
        DrawCircleV({p.x, p.y + 5}, 5.5f, Palette::INK);
        DrawCircleV({p.x - 5, p.y}, 4.0f, fCols[i % 4]);
        DrawCircleV({p.x + 5, p.y}, 4.0f, fCols[i % 4]);
        DrawCircleV({p.x, p.y - 5}, 4.0f, fCols[i % 4]);
        DrawCircleV({p.x, p.y + 5}, 4.0f, fCols[i % 4]);
        DrawCircleV(p, 3.0f, Palette::UI_GOLD);
    }
}

void MainMenuScene::DrawLogo() const {
    float floatY = std::sin(elapsedTime_ * 2.2f) * 3.5f;

    // Warm wooden decorative arch ribbon behind logo
    Rectangle plaque{SCREEN_WIDTH * 0.5f - 310.0f, 64.0f + floatY, 620.0f, 152.0f};
    UIHelper::DrawWoodBanner(plaque, 0.24f);

    // Sparkling comic stars flanking the handcrafted logo
    UIHelper::DrawComicStarburst({plaque.x - 14.0f, plaque.y + 54.0f}, 10.0f, 22.0f, 5, elapsedTime_ * 30.0f, Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawComicStarburst({plaque.x + plaque.width + 14.0f, plaque.y + 54.0f}, 10.0f, 22.0f, 5, -elapsedTime_ * 30.0f, Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawComicStarburst({plaque.x + 12.0f, plaque.y + 122.0f}, 7.0f, 15.0f, 5, -elapsedTime_ * 36.0f, Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawComicStarburst({plaque.x + plaque.width - 12.0f, plaque.y + 122.0f}, 7.0f, 15.0f, 5, elapsedTime_ * 36.0f, Palette::UI_GOLD, Palette::INK);

    // Bold dimensional 2-line handcrafted title
    UIHelper::DrawCenteredOutlinedText("TUPI & RARA", SCREEN_WIDTH / 2, static_cast<int>(80.0f + floatY),
                                       58, Palette::UI_GOLD, {62, 30, 16, 255}, 4);
    UIHelper::DrawCenteredOutlinedText("PLAYGROUND", SCREEN_WIDTH / 2, static_cast<int>(146.0f + floatY),
                                       48, {255, 240, 178, 255}, {62, 30, 16, 255}, 4);
}

void MainMenuScene::DrawCharacterShowcase() const {
    // Tupi & Rara warmly greeting players near the entrance!
    bool tupiWave = std::fmod(elapsedTime_, 5.0f) < 1.6f;
    bool raraWave = std::fmod(elapsedTime_ + 2.5f, 5.0f) < 1.6f;

    CharacterVisualState tVS;
    tVS.pos = {245.0f, 558.0f};
    tVS.facing = {0.75f, 0.25f};
    tVS.walkPhase = elapsedTime_;
    tVS.isMoving = false;
    tVS.hopHeight = tupiWave ? std::fabs(std::sin(elapsedTime_ * 7.5f)) * 12.0f : 0.0f;
    tVS.emoteTimer = tupiWave ? 0.5f : 0.0f;
    tVS.scale = 1.92f;
    tVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tVS);

    CharacterVisualState rVS;
    rVS.pos = {SCREEN_WIDTH - 245.0f, 558.0f};
    rVS.facing = {-0.75f, 0.25f};
    rVS.walkPhase = elapsedTime_ + 0.8f;
    rVS.isMoving = false;
    rVS.hopHeight = raraWave ? std::fabs(std::sin(elapsedTime_ * 7.5f + 1.0f)) * 12.0f : 0.0f;
    rVS.emoteTimer = raraWave ? 0.5f : 0.0f;
    rVS.scale = 1.92f;
    rVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, rVS);
}

void MainMenuScene::DrawMainButtons() const {
    // Featured big green "MULAI BERMAIN" signboard button + 3 colorful painted playground signs below!
    Rectangle playBtn{SCREEN_WIDTH * 0.5f - 210.0f, 266.0f, 420.0f, 84.0f};
    bool playSel = (menuSelection_ == 0);
    float playBounce = playSel ? (std::sin(elapsedTime_ * 7.0f) * 2.5f - 2.0f) : 0.0f;
    Rectangle pRect{playBtn.x, playBtn.y + playBounce, playBtn.width, playBtn.height};

    // Golden wooden outer frame around primary CTA (like reference Title Screen!)
    DrawRectangleRounded({pRect.x - 7.0f, pRect.y - 7.0f, pRect.width + 14.0f, pRect.height + 14.0f},
                         0.36f, 12, playSel ? Palette::UI_GOLD : Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx({pRect.x - 7.0f, pRect.y - 7.0f, pRect.width + 14.0f, pRect.height + 14.0f},
                                0.36f, 12, 3.0f, Palette::INK);
    UIHelper::DrawGlossyRect(pRect, {118, 226, 72, 255}, {58, 168, 42, 255},
                             playSel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.55f), 0.32f, 2.5f);

    if (playSel) {
        UIHelper::DrawComicStarburst({pRect.x - 20.0f, pRect.y + pRect.height * 0.5f}, 7.0f, 15.0f, 5, elapsedTime_ * 45.0f, Palette::UI_GOLD, Palette::INK);
        UIHelper::DrawComicStarburst({pRect.x + pRect.width + 20.0f, pRect.y + pRect.height * 0.5f}, 7.0f, 15.0f, 5, -elapsedTime_ * 45.0f, Palette::UI_GOLD, Palette::INK);
    }

    UIHelper::DrawCenteredOutlinedText("MULAI BERMAIN", SCREEN_WIDTH / 2, static_cast<int>(pRect.y + 18.0f),
                                       32, WHITE, Palette::INK, 3);
    const char* playSub = SaveManager::Get().introAdventureCleared
                              ? "Masuk ke Taman Bermain 2-Pemain"
                              : "Ekspedisi 3D LEGO (5 Stage) Menuju Taman!";
    UIHelper::DrawCenteredOutlinedText(playSub, SCREEN_WIDTH / 2,
                                       static_cast<int>(pRect.y + 54.0f), 14, {236, 255, 210, 255}, Palette::INK, 1);

    // Top-right clickable Ekspedisi LEGO 5-Stage badge cleanly below F11 pill
    Rectangle legoBadge{SCREEN_WIDTH - 246.0f, 64.0f, 224.0f, 36.0f};
    UIHelper::DrawGlossyRect(legoBadge, {242, 174, 46, 255}, {182, 114, 24, 255}, Palette::UI_GOLD, 0.48f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("EKSPEDISI LEGO (5 STAGE)", static_cast<int>(legoBadge.x + legoBadge.width * 0.5f),
                                       static_cast<int>(legoBadge.y + 10.0f), 13, WHITE, Palette::INK, 1);

    // 4 secondary painted wooden buttons neatly arranged in a 2x2 grid below MULAI BERMAIN
    const char* labels[4] = {"PENGATURAN", "CARA BERMAIN", "TENTANG GAME", "KELUAR GAME"};
    const Color accents[4] = {
        {64, 174, 248, 255},
        {238, 102, 168, 255},
        {68, 196, 146, 255},
        {238, 76, 86, 255}
    };

    const float btnW = 240.0f;
    const float btnH = 56.0f;
    const float gapX = 24.0f;
    const float gapY = 18.0f;
    const float startX = SCREEN_WIDTH * 0.5f - btnW - gapX * 0.5f;
    const float startY = 392.0f;

    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        Rectangle btn{startX + col * (btnW + gapX), startY + row * (btnH + gapY), btnW, btnH};
        UIHelper::DrawMenuButton(btn, labels[i], (menuSelection_ == i + 1), accents[i], elapsedTime_);
    }
}

void MainMenuScene::DrawSettingsModal() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.65f));
    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 76.0f, 660.0f, 574.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.08f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GOLD, 0.08f, 3.0f);

    UIHelper::DrawCenteredOutlinedText("PENGATURAN", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 18.0f),
                                       32, Palette::UI_GOLD, Palette::INK, 2);

    const auto& cfg = SettingsManager::Get();
    auto pctStr = [](float v) {
        char b[16];
        std::snprintf(b, sizeof(b), "%d%%", static_cast<int>(std::round(v * 100.0f)));
        return std::string(b);
    };

    const char* labels[7] = {
        "Volume Utama",
        "Volume Musik",
        "Volume Efek Suara",
        "Musik Latar",
        "Efek Suara (SFX)",
        "Mode Layar Penuh",
        "Kualitas Animasi"
    };

    std::string vals[7] = {
        pctStr(cfg.masterVolume),
        pctStr(cfg.musicVolume),
        pctStr(cfg.sfxVolume),
        cfg.musicEnabled ? "NYALA" : "MATI",
        cfg.sfxEnabled ? "NYALA" : "MATI",
        cfg.fullscreen ? "LAYAR PENUH" : "JENDELA",
        (cfg.animQuality == AnimationQuality::High) ? "TINGGI" : "SEDANG"
    };

    float y0 = modal.y + 72.0f;
    for (int i = 0; i < 7; ++i) {
        bool sel = (settingsSelection_ == i);
        Rectangle row{modal.x + 34.0f, y0 + i * 56.0f, modal.width - 68.0f, 46.0f};
        UIHelper::DrawGlossyRect(row,
                                 sel ? Color{70, 98, 144, 255} : Color{38, 52, 76, 255},
                                 sel ? Color{48, 70, 108, 255} : Color{28, 38, 58, 255},
                                 sel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.18f), 0.30f, sel ? 2.4f : 1.4f);

        UIHelper::DrawTextSmooth(labels[i], static_cast<int>(row.x + 18.0f), static_cast<int>(row.y + 13.0f), 18, WHITE);

        if (i < 3) {
            float valF = (i == 0) ? cfg.masterVolume : (i == 1 ? cfg.musicVolume : cfg.sfxVolume);
            UIHelper::DrawProgressBar({row.x + row.width - 230.0f, row.y + 11.0f, 150.0f, 24.0f},
                                      valF, Palette::UI_GREEN, {26, 34, 48, 255}, WHITE, nullptr);
            UIHelper::DrawTextSmooth(vals[i].c_str(), static_cast<int>(row.x + row.width - 68.0f),
                     static_cast<int>(row.y + 14.0f), 17, Palette::UI_GOLD);
        } else {
            std::string display = sel ? ("<  " + vals[i] + "  >") : vals[i];
            int tw = UIHelper::MeasureTextSmooth(display.c_str(), 18);
            UIHelper::DrawTextSmooth(display.c_str(), static_cast<int>(row.x + row.width - tw - 18.0f),
                     static_cast<int>(row.y + 14.0f), 18, sel ? Palette::UI_GOLD : Palette::UI_GREEN);
        }
    }

    Rectangle backBtn{modal.x + 140.0f, y0 + 7 * 56.0f + 12.0f, modal.width - 280.0f, 52.0f};
    UIHelper::DrawMenuButton(backBtn, "SIMPAN & KEMBALI", settingsSelection_ == 7, Palette::UI_GREEN, elapsedTime_);

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   Kiri/Kanan: Ubah Nilai   |   Esc/B: Kembali",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 24.0f), 13, Palette::UI_MUTED);
}

void MainMenuScene::DrawHowToPlayModal(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.65f));
    Rectangle modal{SCREEN_WIDTH * 0.5f - 390.0f, 82.0f, 780.0f, 556.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.08f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::RARA_PRIMARY, 0.08f, 3.0f);

    UIHelper::DrawCenteredOutlinedText("CARA BERMAIN", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 18.0f),
                                       32, Palette::UI_GOLD, Palette::INK, 2);

    // P1 & P2 side-by-side control cards
    Rectangle p1Card{modal.x + 28.0f, modal.y + 72.0f, 352.0f, 200.0f};
    Rectangle p2Card{modal.x + modal.width - 380.0f, modal.y + 72.0f, 352.0f, 200.0f};
    UIHelper::DrawPanel(p1Card, Palette::UI_PANEL_LIGHT, Palette::TUPI_PRIMARY, 0.14f, 2.4f);
    UIHelper::DrawPanel(p2Card, Palette::UI_PANEL_LIGHT, Palette::RARA_PRIMARY, 0.14f, 2.4f);

    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {p1Card.x + 36.0f, p1Card.y + 34.0f}, 18.0f);
    UIHelper::DrawOutlinedText("PLAYER 1 - TUPI", static_cast<int>(p1Card.x + 64.0f), static_cast<int>(p1Card.y + 22.0f), 20, Palette::TUPI_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("Keyboard : W / A / S / D (Gerak)", static_cast<int>(p1Card.x + 20.0f), static_cast<int>(p1Card.y + 70.0f), 15, WHITE);
    UIHelper::DrawTextSmooth("Aksi 1   : F  (Lompat / Masuk / Serang)", static_cast<int>(p1Card.x + 20.0f), static_cast<int>(p1Card.y + 98.0f), 15, Palette::UI_GREEN);
    UIHelper::DrawTextSmooth("Aksi 2   : G  (Jurus / Dash / Sapa)", static_cast<int>(p1Card.x + 20.0f), static_cast<int>(p1Card.y + 126.0f), 15, Palette::UI_AMBER);
    UIHelper::DrawTextSmooth("Stik PS3/PS4: Analog/D-Pad + [X] Aksi 1 + [Kotak] Aksi 2", static_cast<int>(p1Card.x + 16.0f), static_cast<int>(p1Card.y + 158.0f), 12, Palette::UI_MUTED);

    CharacterRenderer::DrawPortrait(PlayerId::Rara, {p2Card.x + 36.0f, p2Card.y + 34.0f}, 18.0f);
    UIHelper::DrawOutlinedText("PLAYER 2 - RARA", static_cast<int>(p2Card.x + 64.0f), static_cast<int>(p2Card.y + 22.0f), 20, Palette::RARA_PRIMARY, Palette::INK, 1);
    UIHelper::DrawTextSmooth("Keyboard : Tombol Panah (Gerak)", static_cast<int>(p2Card.x + 20.0f), static_cast<int>(p2Card.y + 70.0f), 15, WHITE);
    UIHelper::DrawTextSmooth("Aksi 1   : K  (Lompat / Masuk / Serang)", static_cast<int>(p2Card.x + 20.0f), static_cast<int>(p2Card.y + 98.0f), 15, Palette::TUPI_ACCENT);
    UIHelper::DrawTextSmooth("Aksi 2   : L  (Jurus / Dash / Sapa)", static_cast<int>(p2Card.x + 20.0f), static_cast<int>(p2Card.y + 126.0f), 15, Palette::RARA_PRIMARY);
    UIHelper::DrawTextSmooth("Stik PS3/PS4: Analog/D-Pad + [X] Aksi 1 + [Kotak] Aksi 2", static_cast<int>(p2Card.x + 16.0f), static_cast<int>(p2Card.y + 158.0f), 12, Palette::UI_MUTED);

    // Playground Exploration Guide
    Rectangle guideBox{modal.x + 28.0f, modal.y + 288.0f, modal.width - 56.0f, 166.0f};
    UIHelper::DrawPanel(guideBox, {34, 48, 70, 240}, Palette::UI_GOLD, 0.14f, 2.0f);
    UIHelper::DrawOutlinedText("MENJELAJAHI TAMAN BERMAIN:", static_cast<int>(guideBox.x + 20.0f), static_cast<int>(guideBox.y + 14.0f), 18, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawTextSmooth("1. Gerakkan Tupi & Rara bebas mengelilingi taman alami untuk mendekati 8 wahana fisik.", static_cast<int>(guideBox.x + 20.0f), static_cast<int>(guideBox.y + 48.0f), 15, WHITE);
    UIHelper::DrawTextSmooth("2. Stik PS3 (base USB/Wireless) & PS4 (DS4) otomatis terdeteksi! Tekan START/OPTIONS untuk Jeda.", static_cast<int>(guideBox.x + 20.0f), static_cast<int>(guideBox.y + 76.0f), 14, WHITE);
    UIHelper::DrawTextSmooth("3. Tekan Aksi 1 (F / K / [X]) di dekat wahana ATAU berdiri berdua 1.5 detik untuk bermain!", static_cast<int>(guideBox.x + 20.0f), static_cast<int>(guideBox.y + 104.0f), 15, Palette::UI_GREEN);
    UIHelper::DrawTextSmooth("4. Di Duel Taman 3D: [Kotak]/[Segitiga] = Pukul, [X]/[Bulat] = Tendang, L1 = Sidestep, R1 = Banting/Rage!", static_cast<int>(guideBox.x + 20.0f), static_cast<int>(guideBox.y + 132.0f), 14, Palette::RARA_SECONDARY);

    Rectangle closeBtn{modal.x + 210.0f, modal.y + modal.height - 80.0f, modal.width - 420.0f, 50.0f};
    UIHelper::DrawMenuButton(closeBtn, "MENGERTI!", true, Palette::UI_GREEN, elapsedTime_);
}

void MainMenuScene::DrawAboutModal() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.65f));
    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 84.0f, 680.0f, 552.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.08f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GREEN, 0.08f, 3.0f);

    UIHelper::DrawCenteredOutlinedText("TENTANG GAME", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 16.0f),
                                       32, Palette::UI_GOLD, Palette::INK, 2);

    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f),
                                       26, WHITE, Palette::INK, 2);
    UIHelper::DrawCenteredText("Versi 2.22.0  |  Game 2-Pemain Lokal (Stik PS3/PS4, Keyboard & Mouse UI)",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + 96.0f), 15, Palette::UI_GREEN);

    Rectangle infoBox{modal.x + 32.0f, modal.y + 128.0f, modal.width - 64.0f, 324.0f};
    UIHelper::DrawPanel(infoBox, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.14f, 1.8f);
    UIHelper::DrawTextSmooth("Ekspedisi 3D LEGO (5 Stage) + 8 Wahana Taman Bermain:", static_cast<int>(infoBox.x + 20.0f), static_cast<int>(infoBox.y + 12.0f), 16, Palette::UI_GOLD);
    UIHelper::DrawTextSmooth("- Ekspedisi Gerbang LEGO (3D Bricks ala Indiana Jones + Boss Fight Rakit!)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 38.0f), 13, Palette::UI_AMBER);
    UIHelper::DrawTextSmooth("- Adu Sapi (5 Jalur + Sapi Roket & Emas + Sudden Death)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 62.0f), 13, WHITE);
    UIHelper::DrawTextSmooth("- Pertahankan Benteng (Co-op Brotato Survivor 6 Senjata & Boss)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 86.0f), 13, WHITE);
    UIHelper::DrawTextSmooth("- Kabur dari Labirin (Co-op Pico Park 15 Stage + Pilih Stage & Bintang)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 110.0f), 13, WHITE);
    UIHelper::DrawTextSmooth("- Duel Taman 3D (Chibi Tupi & Rara: 14 Gaya Bertarung + Mode Mokujin!)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 134.0f), 13, {255, 168, 220, 255});
    UIHelper::DrawTextSmooth("- Gedung Olahraga (Ala Wii Sports: Tenis Taman, Boling 2 Jalur & Panahan!)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 158.0f), 13, {126, 218, 255, 255});
    UIHelper::DrawTextSmooth("- Bola Taman & Kebun Zombie (PvZ PS3 + Survival Endless)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 182.0f), 13, WHITE);
    UIHelper::DrawTextSmooth("- Rumah Tupi & Rara (Topi Fedora Indy, Kostum Rahasia Trofi & Trail)", static_cast<int>(infoBox.x + 26.0f), static_cast<int>(infoBox.y + 206.0f), 13, WHITE);
    UIHelper::DrawTextSmooth("Dibangun dengan C++17 & Raylib 5.5 (100% Grafik 2D/3D PBR & Audio Prosedural).", static_cast<int>(infoBox.x + 20.0f), static_cast<int>(infoBox.y + 276.0f), 13, Palette::UI_MUTED);

    Rectangle closeBtn{modal.x + 180.0f, modal.y + modal.height - 74.0f, modal.width - 360.0f, 50.0f};
    UIHelper::DrawMenuButton(closeBtn, "KEMBALI", true, Palette::UI_GREEN, elapsedTime_);
}

} // namespace trp
