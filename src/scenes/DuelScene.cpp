#include "scenes/DuelScene.hpp"

#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace duel;

DuelScene::DuelScene() {
    Reset();
}

void DuelScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void DuelScene::Reset() {
    sim_.ResetMatch();
    particles_.Clear();
    pops_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
}

void DuelScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    particles_.Update(dt);

    for (auto it = pops_.begin(); it != pops_.end();) {
        it->life -= dt;
        it->pos.y -= 42.0f * dt;
        if (it->life <= 0.0f) {
            it = pops_.erase(it);
        } else {
            ++it;
        }
    }

    if (sim_.IsMatchOver()) {
        if (!resultRecorded_) {
            manager.RecordDuelWin(sim_.GetMatchWinner());
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
        }
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 110.0f};
            particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 170.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
            confettiTimer_ = 0.22f;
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
        DuelCommand cmd;
        cmd.moveX = s.move.x;
        cmd.jumpPressed = s.upPressed;
        cmd.blockHeld = (s.move.y > 0.45f);
        cmd.attackPressed = s.action1Pressed;
        cmd.specialPressed = s.action2Pressed;
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Trail particles for Tupi's blazing dash
    const auto& tupi = sim_.GetFighter(PlayerId::Tupi);
    if (tupi.dashTimer > 0.0f) {
        Vector2 c{tupi.rect.x + tupi.rect.width * 0.5f, tupi.rect.y + tupi.rect.height * 0.55f};
        particles_.EmitBurst(c, Palette::TUPI_PRIMARY, 2, 20.0f, 90.0f, 4.0f, 8.0f, 0.25f, ParticleShape::Star);
    }
}

void DuelScene::ProcessEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case DuelEventType::HitLanded: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 12, 60.0f, 220.0f, 4.0f, 8.0f, 0.45f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, col, 8.0f, 48.0f, 0.28f);
                shakeTimer_ = (ev.value >= 16) ? 0.22f : 0.11f;
                shakeIntensity_ = (ev.value >= 16) ? 8.5f : 4.2f;

                ComicPop pop;
                pop.pos = {ev.pos.x, ev.pos.y - 24.0f};
                pop.text = (ev.value >= 20) ? "SUPER!" : (ev.value >= 16 ? "BAM!" : "POW!");
                pop.color = (ev.value >= 16) ? Palette::UI_GOLD : WHITE;
                pop.life = 0.55f;
                pop.maxLife = 0.55f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::HitBlocked: {
                particles_.EmitBurst(ev.pos, {104, 214, 255, 255}, 8, 40.0f, 140.0f, 3.0f, 6.0f, 0.3f, ParticleShape::Circle);
                ComicPop pop;
                pop.pos = {ev.pos.x, ev.pos.y - 22.0f};
                pop.text = "TANGKIS!";
                pop.color = {120, 224, 255, 255};
                pop.life = 0.48f;
                pop.maxLife = 0.48f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::SpecialUsed: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_ACCENT;
                particles_.EmitBurst(ev.pos, col, 16, 60.0f, 200.0f, 4.0f, 8.5f, 0.45f, ParticleShape::Star);
                break;
            }
            case DuelEventType::PowerupCollected: {
                Color col = (ev.value == 1) ? Palette::UI_GREEN : Palette::UI_GOLD;
                particles_.EmitBurst(ev.pos, col, 16, 50.0f, 180.0f, 4.0f, 8.0f, 0.5f, ParticleShape::Star);
                ComicPop pop;
                pop.pos = {ev.pos.x, ev.pos.y - 18.0f};
                pop.text = (ev.value == 1) ? "+18 HP!" : "JURUS SIAP!";
                pop.color = col;
                pop.life = 0.7f;
                pop.maxLife = 0.7f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::RoundEnded:
                shakeTimer_ = 0.30f;
                shakeIntensity_ = 10.0f;
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 28, 70.0f, 250.0f, 5.0f, 9.5f, 0.75f, ParticleShape::Star);
                break;
            case DuelEventType::MatchEnded:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 36, 80.0f, 280.0f, 5.0f, 10.0f, 0.85f, ParticleShape::Star);
                break;
        }
    }
}

void DuelScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        endSelection_ = 1 - endSelection_;
    }

    if (input.IsAnyConfirmPressed()) {
        if (endSelection_ == 0) {
            Reset();
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void DuelScene::Draw(const InputManager& input) const {
    Camera2D cam{};
    cam.zoom = 1.0f;
    if (shakeTimer_ > 0.0f) {
        cam.offset = {
            std::sin(visualTime_ * 72.0f) * shakeIntensity_ * (shakeTimer_ / 0.25f),
            std::cos(visualTime_ * 86.0f) * shakeIntensity_ * (shakeTimer_ / 0.25f)
        };
    }

    BeginMode2D(cam);
    DrawDojoBackground();
    DrawPlatforms();
    DrawPowerups();
    DrawFighters();
    DrawProjectiles();
    particles_.Draw();
    DrawComicPops();
    EndMode2D();

    // Round start / K.O. center comic banner
    if (sim_.IsRoundOver() && !sim_.IsMatchOver()) {
        const char* winTxt = (sim_.GetRoundWinner() == PlayerId::Tupi) ? "K.O.! RONDE UNTUK TUPI!" : "K.O.! RONDE UNTUK RARA!";
        Color col = (sim_.GetRoundWinner() == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 250.0f}, 86.0f, 128.0f, 12, visualTime_ * 22.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.35f), ColorAlpha(col, 0.35f));
        UIHelper::DrawCenteredOutlinedText(winTxt, SCREEN_WIDTH / 2, 232, 34, Palette::UI_GOLD, Palette::INK, 3);
    } else if (sim_.GetRoundBannerTimer() > 0.01f && !sim_.IsMatchOver()) {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "RONDE %d - MULAI!", sim_.GetRoundNumber());
        UIHelper::DrawCenteredOutlinedText(buf, SCREEN_WIDTH / 2, 220, 38, Palette::UI_GOLD, Palette::INK, 3);
    }

    DrawHUD(input);

    if (sim_.IsMatchOver()) {
        DrawMatchOverOverlay();
    }
}

void DuelScene::DrawDojoBackground() const {
    // Vibrant sunny sunset park dojo sky
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {88, 178, 250, 255}, {255, 214, 152, 255});

    // Cheerful cartoon sun with rotating rays
    Vector2 sun{640.0f, 185.0f};
    UIHelper::DrawComicStarburst(sun, 58.0f, 84.0f, 12, visualTime_ * 8.0f,
                                 ColorAlpha({255, 242, 166, 255}, 0.55f), ColorAlpha({255, 224, 120, 255}, 0.25f));
    DrawCircleV(sun, 54.0f, {255, 246, 194, 255});

    // Distant rolling green park hills
    DrawEllipse(220, 595, 360, 145, {108, 192, 92, 255});
    DrawEllipse(660, 610, 420, 155, {92, 178, 82, 255});
    DrawEllipse(1100, 595, 360, 145, {108, 192, 92, 255});

    // Decorative wooden dojo pillars on left & right arena edges
    auto drawPillar = [&](float x) {
        Rectangle post{x, 120.0f, 34.0f, FLOOR_Y - 110.0f};
        DrawRectangleRounded(post, 0.15f, 4, Palette::WOOD_MID);
        DrawRectangle(static_cast<int>(x + 5), 126, 8, static_cast<int>(FLOOR_Y - 122), ColorAlpha(Palette::WOOD_LIGHT, 0.45f));
        DrawRectangleRoundedLinesEx(post, 0.15f, 4, 3.0f, Palette::INK);
        // Festive hanging red lantern
        float sway = std::sin(visualTime_ * 2.5f + x * 0.01f) * 4.0f;
        Vector2 lc{x + 17.0f + sway, 186.0f};
        DrawLineEx({x + 17.0f, 156.0f}, lc, 2.5f, Palette::INK);
        DrawEllipse(static_cast<int>(lc.x), static_cast<int>(lc.y), 19.0f, 23.0f, Palette::INK);
        DrawEllipse(static_cast<int>(lc.x), static_cast<int>(lc.y), 16.5f, 20.5f, Palette::UI_RED);
        DrawEllipse(static_cast<int>(lc.x), static_cast<int>(lc.y), 8.0f, 16.0f, ColorAlpha(Palette::UI_GOLD, 0.45f));
    };
    drawPillar(34.0f);
    drawPillar(SCREEN_WIDTH - 68.0f);

    // Main wooden arena floor deck + lush grass base
    Rectangle floorDeck{ARENA_LEFT - 14.0f, FLOOR_Y, (ARENA_RIGHT - ARENA_LEFT) + 28.0f, 42.0f};
    UIHelper::DrawWoodBanner(floorDeck, 0.25f);
    DrawRectangle(0, static_cast<int>(FLOOR_Y + 38), SCREEN_WIDTH, SCREEN_HEIGHT - static_cast<int>(FLOOR_Y + 38), {64, 126, 58, 255});
}

void DuelScene::DrawPlatforms() const {
    for (const auto& p : sim_.GetPlatforms()) {
        // Wooden cartoon floating platform with lush green grass top
        DrawRectangleRounded({p.x + 3.0f, p.y + 5.0f, p.width, p.height}, 0.45f, 6, ColorAlpha(Palette::INK, 0.28f));
        DrawRectangleRounded(p, 0.45f, 6, Palette::WOOD_LIGHT);
        Rectangle grass{p.x, p.y, p.width, 8.0f};
        DrawRectangleRounded(grass, 0.55f, 6, Palette::GRASS_LIGHT);
        DrawRectangleRoundedLinesEx(p, 0.45f, 6, 2.6f, Palette::INK);
    }
}

void DuelScene::DrawPowerups() const {
    for (const auto& pu : sim_.GetPowerups()) {
        float bob = std::sin(visualTime_ * 5.0f + pu.pos.x * 0.05f) * 5.0f;
        Vector2 c{pu.pos.x, pu.pos.y + bob};
        Color col = (pu.kind == PowerupKind::Heal) ? Palette::UI_GREEN : Palette::UI_GOLD;
        UIHelper::DrawComicStarburst(c, 13.0f, 21.0f, 8, visualTime_ * 45.0f,
                                     ColorAlpha(col, 0.42f), ColorAlpha(WHITE, 0.35f));
        DrawCircleV(c, 15.0f, Palette::INK);
        DrawCircleV(c, 12.5f, col);
        const char* sym = (pu.kind == PowerupKind::Heal) ? "+" : "!";
        UIHelper::DrawCenteredOutlinedText(sym, static_cast<int>(c.x), static_cast<int>(c.y - 9), 18, WHITE, Palette::INK, 1);
    }
}

void DuelScene::DrawFighters() const {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        const auto& f = sim_.GetFighter(pid);
        Vector2 foot{f.rect.x + f.rect.width * 0.5f, f.rect.y + f.rect.height};
        Vector2 center{f.rect.x + f.rect.width * 0.5f, f.rect.y + f.rect.height * 0.5f};

        // Blazing Dash aura for Tupi
        if (f.dashTimer > 0.0f) {
            UIHelper::DrawComicStarburst(center, 22.0f, 40.0f, 9, visualTime_ * 140.0f,
                                         ColorAlpha(Palette::TUPI_PRIMARY, 0.72f), Palette::UI_GOLD);
        }

        // Character sprite
        CharacterVisualState vs;
        vs.pos = foot;
        vs.facing = {f.facing, 0.0f};
        vs.walkPhase = f.walkPhase;
        vs.isMoving = f.isMoving && f.onGround;
        vs.hopHeight = 0.0f;
        vs.emoteTimer = (sim_.IsRoundOver() && sim_.GetRoundWinner() == pid) ? 0.6f : 0.0f;
        vs.scale = 1.08f;
        vs.isDowned = (f.hp <= 0.0f);
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter(pid, vs);

        // Hit white flash ring
        if (f.hitFlashTimer > 0.01f) {
            DrawCircleV(center, 30.0f, ColorAlpha(WHITE, f.hitFlashTimer * 2.2f));
        }

        // Melee punch / kick cartoon swoosh arc!
        if (f.attackTimer > 0.0f) {
            float reach = (f.comboStep == 3) ? 54.0f : 42.0f;
            Vector2 hitC{center.x + f.facing * reach * 0.72f, center.y - 4.0f};
            Color col = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
            float rOuter = (f.comboStep == 3) ? 26.0f : 18.0f;
            UIHelper::DrawComicStarburst(hitC, rOuter * 0.5f, rOuter, 7, visualTime_ * 120.0f,
                                         (f.comboStep == 3) ? Palette::UI_GOLD : col, Palette::INK);
        }

        // Glossy blue Guard shield bubble when holding Down!
        if (f.blocking) {
            DrawCircleV(center, 36.0f, ColorAlpha({84, 206, 255, 255}, 0.28f));
            DrawCircleLinesV(center, 36.0f, {126, 232, 255, 255});
            DrawCircleLinesV(center, 33.5f, Palette::INK);
        }
    }
}

void DuelScene::DrawProjectiles() const {
    for (const auto& p : sim_.GetProjectiles()) {
        UIHelper::DrawComicStarburst(p.pos, 13.0f, 25.0f, 6, visualTime_ * 260.0f,
                                     Palette::RARA_ACCENT, Palette::INK);
        DrawCircleV(p.pos, 11.0f, Palette::RARA_PRIMARY);
        DrawCircleV(p.pos, 5.5f, WHITE);
    }
}

void DuelScene::DrawComicPops() const {
    for (const auto& pop : pops_) {
        float alpha = std::clamp(pop.life / pop.maxLife, 0.0f, 1.0f);
        UIHelper::DrawCenteredOutlinedText(pop.text.c_str(), static_cast<int>(pop.pos.x), static_cast<int>(pop.pos.y),
                                           22, ColorAlpha(pop.color, alpha), ColorAlpha(Palette::INK, alpha), 2);
    }
}

void DuelScene::DrawHUD(const InputManager& input) const {
    // Top fighting HUD bar
    DrawRectangle(0, 0, SCREEN_WIDTH, 92, ColorAlpha(Palette::UI_PANEL, 0.90f));
    DrawLineEx({0.0f, 92.0f}, {static_cast<float>(SCREEN_WIDTH), 92.0f}, 2.5f, Palette::INK);

    // P1 Tupi HP + Special + Rounds (Left)
    const auto& p1 = sim_.GetFighter(PlayerId::Tupi);
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {48.0f, 46.0f}, 24.0f);
    UIHelper::DrawOutlinedText("TUPI", 82, 10, 18, Palette::TUPI_PRIMARY, Palette::INK, 1);
    char hp1[24];
    std::snprintf(hp1, sizeof(hp1), "%d / %d", static_cast<int>(std::ceil(p1.hp)), static_cast<int>(MAX_HP));
    UIHelper::DrawProgressBar({82.0f, 34.0f, 420.0f, 24.0f}, p1.hp / MAX_HP,
                              Palette::TUPI_PRIMARY, {42, 32, 46, 255}, Palette::TUPI_SECONDARY, hp1);
    float sp1 = 1.0f - (p1.specialCooldown / SPECIAL_COOLDOWN);
    UIHelper::DrawProgressBar({82.0f, 64.0f, 240.0f, 16.0f}, sp1,
                              (sp1 >= 0.99f) ? Palette::UI_GOLD : Palette::TUPI_ACCENT,
                              {32, 40, 56, 255}, WHITE, (sp1 >= 0.99f) ? "JURUS SIAP! (Aksi 2)" : "Jurus...");
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Tupi);
        Vector2 c{468.0f - r * 30.0f, 18.0f};
        UIHelper::DrawComicStarburst(c, 6.0f, 11.0f, 5, 0.0f, won ? Palette::UI_GOLD : Color{68, 78, 96, 255}, Palette::INK);
    }

    // Center Round & Timer badge
    Rectangle timerBox{SCREEN_WIDTH * 0.5f - 66.0f, 10.0f, 132.0f, 72.0f};
    UIHelper::DrawWoodBanner(timerBox, 0.28f);
    char rBuf[24], tBuf[16];
    std::snprintf(rBuf, sizeof(rBuf), "RONDE %d", sim_.GetRoundNumber());
    std::snprintf(tBuf, sizeof(tBuf), "%02d", static_cast<int>(std::ceil(sim_.GetRoundTimer())));
    UIHelper::DrawCenteredOutlinedText(rBuf, SCREEN_WIDTH / 2, 16, 14, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(tBuf, SCREEN_WIDTH / 2, 36, 32, WHITE, Palette::INK, 2);

    // P2 Rara HP + Special + Rounds (Right)
    const auto& p2 = sim_.GetFighter(PlayerId::Rara);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH - 48.0f, 46.0f}, 24.0f);
    int rNameW = UIHelper::MeasureTextSmooth("RARA", 18);
    UIHelper::DrawOutlinedText("RARA", SCREEN_WIDTH - 82 - rNameW, 10, 18, Palette::RARA_PRIMARY, Palette::INK, 1);
    char hp2[24];
    std::snprintf(hp2, sizeof(hp2), "%d / %d", static_cast<int>(std::ceil(p2.hp)), static_cast<int>(MAX_HP));
    UIHelper::DrawProgressBar({SCREEN_WIDTH - 502.0f, 34.0f, 420.0f, 24.0f}, p2.hp / MAX_HP,
                              Palette::RARA_PRIMARY, {42, 32, 46, 255}, Palette::RARA_SECONDARY, hp2);
    float sp2 = 1.0f - (p2.specialCooldown / SPECIAL_COOLDOWN);
    UIHelper::DrawProgressBar({SCREEN_WIDTH - 322.0f, 64.0f, 240.0f, 16.0f}, sp2,
                              (sp2 >= 0.99f) ? Palette::UI_GOLD : Palette::RARA_ACCENT,
                              {32, 40, 56, 255}, WHITE, (sp2 >= 0.99f) ? "JURUS SIAP! (Aksi 2)" : "Jurus...");
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Rara);
        Vector2 c{SCREEN_WIDTH - 468.0f + r * 30.0f, 18.0f};
        UIHelper::DrawComicStarburst(c, 6.0f, 11.0f, 5, 0.0f, won ? Palette::UI_GOLD : Color{68, 78, 96, 255}, Palette::INK);
    }

    // Bottom footer controls bar
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.94f));
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? "P1 [GP0]: Kiri/Kanan | Atas: Lompat | Bawah: Tangkis | A: Pukul | X: Fox Dash"
        : "P1 [KB]: A/D Jalan | W: Lompat | S: Tangkis | F: Pukul | G: Fox Dash";
    std::string h2 = s2.gamepadConnected
        ? "P2 [GP1]: Kiri/Kanan | Atas: Lompat | Bawah: Tangkis | A: Pukul | X: Star Wave"
        : "P2 [KB]: Panah Jalan | Atas: Lompat | Bawah: Tangkis | K: Pukul | L: Star Wave";
    UIHelper::DrawTextSmooth(h1.c_str(), 18, SCREEN_HEIGHT - 36, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 18 - w2, SCREEN_HEIGHT - 36, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Best of 3 Ronde (Double Jump aktif!) | Start/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 17, 12, Palette::UI_MUTED);
}

void DuelScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetMatchWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

    Rectangle modal{SCREEN_WIDTH * 0.5f - 320.0f, 110.0f, 640.0f, 500.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow(tupiWon ? "TUPI JUARA DUEL TAMAN!" : "RARA JUARA DUEL TAMAN!",
                                     SCREEN_WIDTH / 2, 136, 30, Palette::UI_GOLD);
    char scoreSub[64];
    std::snprintf(scoreSub, sizeof(scoreSub), "Skor Ronde: Tupi %d - %d Rara",
                  sim_.GetRoundsWon(PlayerId::Tupi), sim_.GetRoundsWon(PlayerId::Rara));
    UIHelper::DrawCenteredText(scoreSub, SCREEN_WIDTH / 2, 180, 18, winColor);

    CharacterVisualState winVS;
    winVS.pos = {SCREEN_WIDTH * 0.5f, 304.0f};
    winVS.facing = {0.0f, 1.0f};
    winVS.walkPhase = visualTime_;
    winVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 18.0f;
    winVS.emoteTimer = 1.0f;
    winVS.scale = 1.38f;
    winVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(sim_.GetMatchWinner(), winVS);

    char tHits[16], rHits[16];
    std::snprintf(tHits, sizeof(tHits), "%d", sim_.GetFighter(PlayerId::Tupi).hitsLanded);
    std::snprintf(rHits, sizeof(rHits), "%d", sim_.GetFighter(PlayerId::Rara).hitsLanded);
    UIHelper::DrawStatPill({modal.x + 100.0f, 342.0f, 200.0f, 48.0f}, "PUKULAN TUPI", tHits, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + modal.width - 300.0f, 342.0f, 200.0f, 48.0f}, "PUKULAN RARA", rHits, Palette::RARA_PRIMARY);

    const char* opts[2] = {"Tanding Ulang", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 110.0f, 418.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, winColor, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
