#include "scenes/LabirinScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace labirin;

LabirinScene::LabirinScene() {
    Reset();
}

void LabirinScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void LabirinScene::Reset() {
    sim_.ResetAll();
    particles_.Clear();
    visualTime_ = 0.0f;
    restartFlash_ = 0.0f;
    bannerTimer_ = 1.6f;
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

    if (sim_.IsAllCleared()) {
        if (!resultRecorded_) {
            manager.RecordLabirinClear(sim_.GetTotalTime());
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

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        PlatformerCommand cmd;
        cmd.moveX = s.move.x;
        cmd.jumpPressed = s.action1Pressed;
        cmd.pushHeld = s.action2Down;
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();
}

void LabirinScene::ProcessEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case LabirinEventType::PlayerJumped:
                particles_.EmitDust(ev.pos, {220, 232, 224, 200}, 4);
                AudioManager::PlaySfx(SfxType::Hop);
                break;

            case LabirinEventType::CrateRespawned:
                particles_.EmitBurst(ev.pos, Palette::UI_AMBER, 14, 45.0f, 150.0f, 3.5f, 7.0f, 0.5f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::CrateRespawn);
                bannerText_ = "Kotak jatuh ke jurang -> kembali ke posisi awal!";
                bannerTimer_ = 1.6f;
                break;

            case LabirinEventType::KeyCollected:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 22, 60.0f, 210.0f, 4.0f, 8.0f, 0.65f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 10.0f, 64.0f, 0.45f);
                AudioManager::PlaySfx(SfxType::KeyChime);
                bannerText_ = "KUNCI DIDAPAT! Masuk Pintu Keluar berdua!";
                bannerTimer_ = 2.0f;
                break;

            case LabirinEventType::ButtonToggled:
                if (ev.value == 1) {
                    particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 6, 30.0f, 90.0f, 2.5f, 5.0f, 0.3f, ParticleShape::Star);
                    AudioManager::PlaySfx(SfxType::SwitchClick);
                }
                break;

            case LabirinEventType::LevelRestarted:
                restartFlash_ = 0.85f;
                particles_.EmitBurst(ev.pos, Palette::UI_RED, 16, 60.0f, 210.0f, 3.5f, 7.0f, 0.45f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                break;

            case LabirinEventType::LevelCleared:
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 26, 70.0f, 230.0f, 4.0f, 8.5f, 0.65f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelClear);
                bannerText_ = sim_.GetLevelName();
                bannerTimer_ = 2.1f;
                break;

            case LabirinEventType::AllLevelsCleared:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 32, 80.0f, 260.0f, 4.5f, 9.5f, 0.8f, ParticleShape::Star);
                break;
        }
    }
}

void LabirinScene::UpdateVictoryMenu(const InputManager& input, SceneManager& manager) {
    int prev = victorySelection_;
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        victorySelection_ = 1 - victorySelection_;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 110.0f, 660.0f, 500.0f};
    bool clicked = false;
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 110.0f, 418.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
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
            Reset();
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void LabirinScene::Draw(const InputManager& input) const {
    DrawDungeonBackground();
    DrawConduitWires();
    DrawSolids();
    DrawMechanismsAndButtons();
    DrawSpikes();
    DrawKeyAndExit();
    DrawCrates();
    DrawPlayers();
    particles_.Draw();

    // Instant restart crimson flash feedback
    if (restartFlash_ > 0.01f) {
        DrawRectangle(0, static_cast<int>(ROOM_TOP), SCREEN_WIDTH,
                      static_cast<int>(ROOM_BOTTOM - ROOM_TOP),
                      ColorAlpha(Palette::UI_RED, restartFlash_ * 0.42f));
    }

    // Level transition / Key collected floating banner
    if (bannerTimer_ > 0.01f && !sim_.IsAllCleared()) {
        float alpha = std::min(1.0f, bannerTimer_ * 1.4f);
        Rectangle pill{SCREEN_WIDTH * 0.5f - 290.0f, 102.0f, 580.0f, 42.0f};
        UIHelper::DrawPanel(pill, ColorAlpha(Palette::UI_PANEL, 0.88f * alpha),
                            ColorAlpha(Palette::UI_GOLD, alpha), 0.45f, 2.0f);
        UIHelper::DrawCenteredText(bannerText_.c_str(), SCREEN_WIDTH / 2, 113, 19, ColorAlpha(Palette::UI_GOLD, alpha));
    }

    DrawHUD(input);

    if (sim_.IsAllCleared()) {
        DrawVictoryOverlay();
    }
}

void LabirinScene::DrawDungeonBackground() const {
    ClearBackground({24, 34, 42, 255});

    // Subtle stone dungeon brick grid
    constexpr int bw = 80;
    constexpr int bh = 48;
    for (int row = 0; row < 14; ++row) {
        int y = static_cast<int>(ROOM_TOP) + row * bh;
        int offset = (row % 2 == 0) ? 0 : bw / 2;
        for (int x = -bw; x < SCREEN_WIDTH + bw; x += bw) {
            Rectangle brick{static_cast<float>(x + offset + 2), static_cast<float>(y + 2),
                            static_cast<float>(bw - 4), static_cast<float>(bh - 4)};
            Color col = ((row + x / bw) % 3 == 0) ? Color{32, 46, 56, 255} : Color{28, 40, 50, 255};
            DrawRectangleRec(brick, col);
        }
    }

    // Warm atmospheric wall torches
    const float torchXs[4] = {180.0f, 500.0f, 780.0f, 1100.0f};
    for (int i = 0; i < 4; ++i) {
        Vector2 t{torchXs[i], 210.0f};
        float flicker = 1.0f + 0.08f * std::sin(visualTime_ * 12.0f + i * 1.7f);
        DrawCircleV(t, 76.0f * flicker, ColorAlpha({255, 168, 62, 255}, 0.08f));
        DrawCircleV(t, 34.0f * flicker, ColorAlpha({255, 196, 84, 255}, 0.14f));
        DrawRectangle(static_cast<int>(t.x - 4), static_cast<int>(t.y + 4), 8, 22, Palette::WOOD_DARK);
        DrawCircleV({t.x, t.y}, 7.0f * flicker, Palette::TUPI_PRIMARY);
        DrawCircleV({t.x, t.y - 2.0f}, 4.0f * flicker, Palette::UI_GOLD);
    }

    // Dark abyss glow at bottom pit edge
    DrawRectangleGradientV(0, static_cast<int>(ROOM_BOTTOM - 36), SCREEN_WIDTH, 36,
                           ColorAlpha(BLACK, 0.0f), ColorAlpha({140, 24, 34, 255}, 0.45f));
}

void LabirinScene::DrawConduitWires() const {
    // Visual dotted link from each button to mechanisms on the same channel
    for (const auto& btn : sim_.GetButtons()) {
        Color col = LabirinSimulation::GetChannelColor(btn.channel);
        Vector2 bPos{btn.rect.x + btn.rect.width * 0.5f, btn.rect.y + btn.rect.height * 0.5f};

        for (const auto& m : sim_.GetMechanisms()) {
            if (m.channel != btn.channel) continue;
            Vector2 mPos{m.rect.x + m.rect.width * 0.5f, m.rect.y + m.rect.height * 0.5f};

            Color lineCol = ColorAlpha(col, btn.pressed ? 0.72f : 0.22f);
            float thick = btn.pressed ? 3.5f : 2.0f;
            Vector2 mid{mPos.x, bPos.y};
            DrawLineEx(bPos, mid, thick, lineCol);
            DrawLineEx(mid, mPos, thick, lineCol);
            DrawCircleV(mid, btn.pressed ? 5.0f : 3.5f, lineCol);
        }
    }
}

void LabirinScene::DrawSolids() const {
    for (const auto& s : sim_.GetSolids()) {
        // Chunky cartoon stone block body + ink outline
        DrawRectangleRounded(s, 0.08f, 4, {84, 106, 126, 255});
        // Subtle lighter top-left brick highlight
        if (s.width >= 40.0f && s.height >= 20.0f) {
            DrawRectangle(static_cast<int>(s.x + 3), static_cast<int>(s.y + 3),
                          static_cast<int>(s.width - 6), 5, ColorAlpha(WHITE, 0.12f));
        }
        DrawRectangleRoundedLinesEx(s, 0.08f, 4, 2.8f, Palette::INK);

        // Lush scalloped cartoon moss cap on walkable horizontal platforms!
        if (s.width >= 80.0f && s.height <= 60.0f) {
            Rectangle mossCap{s.x, s.y, s.width, 9.0f};
            DrawRectangleRounded(mossCap, 0.45f, 4, {92, 206, 126, 255});
            // Scalloped hanging cartoon moss tufts
            for (float mx = s.x + 12.0f; mx < s.x + s.width - 10.0f; mx += 22.0f) {
                DrawCircleV({mx, s.y + 9.0f}, 6.5f, Palette::INK);
            }
            for (float mx = s.x + 12.0f; mx < s.x + s.width - 10.0f; mx += 22.0f) {
                DrawCircleV({mx, s.y + 8.5f}, 4.8f, {74, 186, 110, 255});
            }
            DrawRectangleRounded(mossCap, 0.45f, 4, {92, 206, 126, 255});
            DrawRectangle(static_cast<int>(s.x + 5), static_cast<int>(s.y + 2),
                          static_cast<int>(s.width - 10), 3, ColorAlpha(WHITE, 0.35f));
            DrawRectangleRoundedLinesEx(mossCap, 0.45f, 4, 2.2f, Palette::INK);
        }
    }
}

void LabirinScene::DrawMechanismsAndButtons() const {
    // Mechanisms (Gates & Bridges)
    for (const auto& m : sim_.GetMechanisms()) {
        Color col = LabirinSimulation::GetChannelColor(m.channel);

        if (m.kind == MechanismKind::Gate) {
            DrawRectangleLinesEx(m.rect, 2.0f, ColorAlpha(col, 0.35f));
            float curH = m.rect.height * (1.0f - m.openAmount);
            if (curH > 3.0f) {
                Rectangle door{m.rect.x, m.rect.y, m.rect.width, curH};
                DrawRectangleRounded(door, 0.18f, 4, ColorBrightness(col, -0.25f));
                // Vertical chunky bars
                for (float bx = door.x + 7.0f; bx < door.x + door.width - 4.0f; bx += 7.0f) {
                    DrawLineEx({bx, door.y + 3.0f}, {bx, door.y + door.height - 3.0f}, 2.4f, ColorAlpha(WHITE, 0.65f));
                }
                DrawRectangleRoundedLinesEx(door, 0.18f, 4, 3.0f, Palette::INK);
                DrawRectangleRoundedLinesEx({door.x + 2.0f, door.y + 2.0f, door.width - 4.0f, std::max(1.0f, door.height - 4.0f)},
                                            0.14f, 4, 1.5f, col);
            }
        } else {
            // Cartoon glowing energy bridge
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

    // Chunky cartoon Floor Pressure Buttons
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
            DrawCircleV({btn.rect.x + btn.rect.width * 0.5f, btn.rect.y + 2.0f}, 22.0f, ColorAlpha(col, 0.30f));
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
            // Thick comic ink outline behind each spike tooth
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
        float jitter = (c.nudgeShake > 0.01f) ? std::sin(visualTime_ * 55.0f) * 2.5f : 0.0f;
        Rectangle r{c.rect.x + jitter, c.rect.y, c.rect.width, c.rect.height};

        // Ground shadow
        DrawRectangleRounded({r.x + 3.0f, r.y + 4.0f, r.width, r.height}, 0.18f, 6, ColorAlpha(Palette::INK, 0.35f));

        // Storybook chunky wooden crate with bold comic ink!
        DrawRectangleRounded(r, 0.18f, 6, Palette::WOOD_LIGHT);
        DrawRectangleRounded({r.x + 5.0f, r.y + 4.0f, r.width - 10.0f, 8.0f}, 0.5f, 4, ColorAlpha(WHITE, 0.24f));

        // Cross-brace planks with ink borders
        DrawLineEx({r.x + 7.0f, r.y + 7.0f}, {r.x + r.width - 7.0f, r.y + r.height - 7.0f}, 6.5f, Palette::INK);
        DrawLineEx({r.x + r.width - 7.0f, r.y + 7.0f}, {r.x + 7.0f, r.y + r.height - 7.0f}, 6.5f, Palette::INK);
        DrawLineEx({r.x + 7.0f, r.y + 7.0f}, {r.x + r.width - 7.0f, r.y + r.height - 7.0f}, 3.8f, Palette::WOOD_DARK);
        DrawLineEx({r.x + r.width - 7.0f, r.y + 7.0f}, {r.x + 7.0f, r.y + r.height - 7.0f}, 3.8f, Palette::WOOD_DARK);

        DrawRectangleRoundedLinesEx(r, 0.18f, 6, 3.2f, Palette::INK);

        // Shiny cartoon corner rivets
        Color bolt = c.beingPushed ? Palette::UI_GOLD : Color{236, 206, 146, 255};
        Vector2 bolts[4] = {
            {r.x + 9.0f, r.y + 9.0f},
            {r.x + r.width - 9.0f, r.y + 9.0f},
            {r.x + 9.0f, r.y + r.height - 9.0f},
            {r.x + r.width - 9.0f, r.y + r.height - 9.0f}
        };
        for (const auto& b : bolts) {
            DrawCircleV(b, 4.5f, Palette::INK);
            DrawCircleV(b, 3.0f, bolt);
        }

        if (c.nudgeShake > 0.05f) {
            UIHelper::DrawCenteredOutlinedText("Aksi 2 / Dorong Berdua!",
                                               static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(r.y - 24.0f), 12, Palette::UI_GOLD, Palette::INK, 1);
        }
    }
}

void LabirinScene::DrawKeyAndExit() const {
    // 1. Storybook Cartoon Exit Archway
    Rectangle door = sim_.GetExitDoor();
    bool unlocked = sim_.IsKeyCollected();

    Rectangle archOuter{door.x - 9.0f, door.y - 9.0f, door.width + 18.0f, door.height + 9.0f};
    DrawRectangleRounded(archOuter, 0.38f, 8, {118, 138, 158, 255});
    DrawRectangleRoundedLinesEx(archOuter, 0.38f, 8, 3.2f, Palette::INK);

    if (unlocked) {
        float pulse = 0.65f + 0.35f * std::sin(visualTime_ * 6.5f);
        DrawRectangleRounded(door, 0.36f, 8, Palette::UI_GREEN);
        Vector2 portalCenter{door.x + door.width * 0.5f, door.y + door.height * 0.54f};
        UIHelper::DrawComicStarburst(portalCenter, 12.0f * pulse, 24.0f * pulse, 8, visualTime_ * 60.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.65f), ColorAlpha(WHITE, 0.5f));
        DrawRectangleRoundedLinesEx(door, 0.36f, 8, 3.0f, Palette::INK);
        DrawRectangleRoundedLinesEx({door.x + 2.0f, door.y + 2.0f, door.width - 4.0f, door.height - 4.0f},
                                    0.34f, 8, 2.0f, Palette::UI_GOLD);

        UIHelper::DrawCenteredOutlinedText("KELUAR!", static_cast<int>(door.x + door.width * 0.5f),
                                           static_cast<int>(door.y - 28.0f), 15, Palette::UI_GREEN, Palette::INK, 2);
    } else {
        DrawRectangleRounded(door, 0.36f, 8, {92, 62, 44, 255});
        DrawRectangleRoundedLinesEx(door, 0.36f, 8, 3.0f, Palette::INK);
        // Chunky cartoon golden padlock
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

    // Player ready stickers inside Exit Door when unlocked
    if (unlocked) {
        bool p1In = sim_.GetPlayer(PlayerId::Tupi).inExitDoor;
        bool p2In = sim_.GetPlayer(PlayerId::Rara).inExitDoor;
        DrawCircleV({door.x + 18.0f, door.y + 16.0f}, 8.0f, Palette::INK);
        DrawCircleV({door.x + 18.0f, door.y + 16.0f}, 6.0f, p1In ? Palette::TUPI_PRIMARY : Color{56, 70, 62, 255});
        DrawCircleV({door.x + door.width - 18.0f, door.y + 16.0f}, 8.0f, Palette::INK);
        DrawCircleV({door.x + door.width - 18.0f, door.y + 16.0f}, 6.0f, p2In ? Palette::RARA_PRIMARY : Color{56, 70, 62, 255});
    }

    // 2. Gleaming Oversized Cartoon Golden Key (if not yet collected)
    if (!unlocked) {
        float bob = std::sin(visualTime_ * 5.0f) * 5.5f;
        Vector2 k{sim_.GetKeyPos().x, sim_.GetKeyPos().y + bob};
        UIHelper::DrawComicStarburst(k, 14.0f, 24.0f, 8, visualTime_ * 45.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.28f), ColorAlpha(Palette::UI_GOLD, 0.12f));
        // Thick ink silhouette behind key
        DrawCircleV({k.x - 9.0f, k.y}, 11.5f, Palette::INK);
        DrawLineEx({k.x - 1.0f, k.y}, {k.x + 19.0f, k.y}, 9.0f, Palette::INK);
        DrawLineEx({k.x + 10.0f, k.y}, {k.x + 10.0f, k.y + 10.0f}, 7.5f, Palette::INK);
        DrawLineEx({k.x + 16.0f, k.y}, {k.x + 16.0f, k.y + 9.0f}, 7.5f, Palette::INK);
        // Shiny gold fill
        DrawCircleV({k.x - 9.0f, k.y}, 8.8f, Palette::UI_GOLD);
        DrawCircleV({k.x - 9.0f, k.y}, 3.8f, {32, 46, 56, 255});
        DrawLineEx({k.x - 1.0f, k.y}, {k.x + 17.5f, k.y}, 5.0f, Palette::UI_GOLD);
        DrawLineEx({k.x + 10.0f, k.y}, {k.x + 10.0f, k.y + 8.5f}, 3.8f, Palette::UI_GOLD);
        DrawLineEx({k.x + 16.0f, k.y}, {k.x + 16.0f, k.y + 7.5f}, 3.8f, Palette::UI_GOLD);
        DrawCircleV({k.x - 11.5f, k.y - 3.0f}, 2.2f, WHITE);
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
    // Top HUD bar
    DrawRectangle(0, 0, SCREEN_WIDTH, static_cast<int>(ROOM_TOP), {20, 28, 38, 245});
    DrawLineEx({0.0f, ROOM_TOP}, {static_cast<float>(SCREEN_WIDTH), ROOM_TOP}, 2.0f, ColorAlpha(Palette::UI_GREEN, 0.55f));

    // Level badge on left
    char lvlBuf[48];
    std::snprintf(lvlBuf, sizeof(lvlBuf), "LEVEL %d / %d", sim_.GetCurrentLevelIndex() + 1, LEVEL_COUNT);
    Rectangle lvlPill{18.0f, 12.0f, 146.0f, 42.0f};
    UIHelper::DrawGlossyRect(lvlPill, {58, 204, 134, 255}, {28, 146, 92, 255}, {140, 246, 186, 255}, 0.35f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(lvlBuf, static_cast<int>(lvlPill.x + lvlPill.width * 0.5f), 24, 19, WHITE, Palette::INK, 1);

    // Level Name & Hint in center
    UIHelper::DrawOutlinedText(sim_.GetLevelName().c_str(), 184, 10, 20, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawTextSmooth(sim_.GetLevelHint().c_str(), 184, 38, 14, Palette::UI_TEXT);

    // Key Status + Timer + Restart count on right
    Rectangle keyPill{SCREEN_WIDTH - 344.0f, 12.0f, 154.0f, 42.0f};
    bool hasKey = sim_.IsKeyCollected();
    if (hasKey) {
        UIHelper::DrawGlossyRect(keyPill, {255, 206, 56, 255}, {214, 146, 22, 255}, WHITE, 0.35f, 2.0f);
    } else {
        UIHelper::DrawPanel(keyPill, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.35f, 2.0f);
    }
    UIHelper::DrawCenteredOutlinedText(hasKey ? "KUNCI: SIAP!" : "KUNCI: BELUM",
                                       static_cast<int>(keyPill.x + keyPill.width * 0.5f), 25, 15,
                                       hasKey ? WHITE : Palette::UI_MUTED, Palette::INK, 1);

    Rectangle statPill{SCREEN_WIDTH - 178.0f, 12.0f, 160.0f, 42.0f};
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
        ? "P1 [GP0]: Jalan (otomatis dorong) | A: Lompat | X: Tarik Kotak"
        : "P1 [KB]: A/D Jalan (dorong) | F: Lompat | G: Tarik Kotak";
    std::string p2Hint = p2.gamepadConnected
        ? "P2 [GP1]: Jalan (otomatis dorong) | A: Lompat | X: Tarik Kotak"
        : "P2 [KB]: Panah Jalan (dorong) | K: Lompat | L: Tarik Kotak";

    UIHelper::DrawTextSmooth(p1Hint.c_str(), 24, SCREEN_HEIGHT - 34, 14, Palette::TUPI_SECONDARY);
    int p2W = UIHelper::MeasureTextSmooth(p2Hint.c_str(), 14);
    UIHelper::DrawTextSmooth(p2Hint.c_str(), SCREEN_WIDTH - 24 - p2W, SCREEN_HEIGHT - 34, 14, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Lompat ke kepala rekan (Saling Injak) | Kotak jatuh otomatis respawn | Start/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 16, 12, Palette::UI_MUTED);
}

void LabirinScene::DrawVictoryOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 108.0f, 660.0f, 504.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GREEN, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow("BERHASIL KABUR DARI LABIRIN!", SCREEN_WIDTH / 2, 136, 30, Palette::UI_GREEN);
    UIHelper::DrawCenteredText("Kerja sama luar biasa! Semua 3 level selesai!", SCREEN_WIDTH / 2, 180, 18, Palette::UI_GOLD);

    CharacterVisualState tVS;
    tVS.pos = {SCREEN_WIDTH * 0.5f - 82.0f, 302.0f};
    tVS.facing = {1.0f, 0.0f};
    tVS.walkPhase = visualTime_;
    tVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 16.0f;
    tVS.emoteTimer = 1.0f;
    tVS.scale = 1.30f;
    tVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tVS);

    CharacterVisualState rVS;
    rVS.pos = {SCREEN_WIDTH * 0.5f + 82.0f, 302.0f};
    rVS.facing = {-1.0f, 0.0f};
    rVS.walkPhase = visualTime_ + 0.5f;
    rVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f + 0.8f)) * 16.0f;
    rVS.emoteTimer = 1.0f;
    rVS.scale = 1.30f;
    rVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, rVS);

    int secs = static_cast<int>(sim_.GetTotalTime());
    char timeVal[16], restartVal[16];
    std::snprintf(timeVal, sizeof(timeVal), "%02d:%02d", secs / 60, secs % 60);
    std::snprintf(restartVal, sizeof(restartVal), "%d", sim_.GetRestartCount());

    float pillW = 180.0f;
    float pillGap = 18.0f;
    float pillX = modal.x + (modal.width - (pillW * 3.0f + pillGap * 2.0f)) * 0.5f;
    UIHelper::DrawStatPill({pillX, 342.0f, pillW, 48.0f}, "LEVEL SELESAI", "3 / 3", Palette::UI_GREEN);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap), 342.0f, pillW, 48.0f}, "TOTAL WAKTU", timeVal, Palette::UI_GOLD);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap) * 2.0f, 342.0f, pillW, 48.0f}, "RESTART LEVEL", restartVal, Palette::TUPI_ACCENT);

    const char* opts[2] = {"Main Lagi (Level 1)", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 110.0f, 418.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == victorySelection_, Palette::UI_GREEN, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
