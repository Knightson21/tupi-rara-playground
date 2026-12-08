#include "scenes/BolaScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace bola;

BolaScene::BolaScene() {
    Reset();
}

void BolaScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void BolaScene::Reset() {
    sim_.ResetMatch();
    particles_.Clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
}

void BolaScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    particles_.Update(dt);

    if (sim_.IsMatchOver()) {
        if (!resultRecorded_) {
            manager.RecordBolaWin(sim_.GetWinner());
            AudioManager::PlaySfx(SfxType::MatchVictory);
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
        }
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 110.0f};
            particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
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
        BolaCommand cmd;
        cmd.move = s.move;
        cmd.kickPressed = s.action1Pressed;
        cmd.dashPressed = s.action2Pressed;
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Sparkling trail when ball is power-kicked
    const auto& ball = sim_.GetBall();
    if (ball.powerGlow > 0.1f) {
        Color trailCol = (ball.lastTouch == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        particles_.EmitBurst(ball.pos, trailCol, 1, 10.0f, 55.0f, 3.0f, 6.0f, 0.22f, ParticleShape::Star);
    }

    if (std::fmod(visualTime_, 0.10f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& pl = sim_.GetPlayer(pid);
            if (pl.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid, pl.pos, visualTime_);
            }
        }
    }
}

void BolaScene::ProcessEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case BolaEventType::BallKicked: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 12, 60.0f, 200.0f, 3.5f, 7.5f, 0.4f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, col, 8.0f, 42.0f, 0.28f);
                AudioManager::PlaySfx(SfxType::BallKick);
                shakeTimer_ = 0.10f;
                break;
            }
            case BolaEventType::PlayerDashed: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_ACCENT : Palette::RARA_ACCENT;
                particles_.EmitDust(ev.pos, col, 6);
                AudioManager::PlaySfx(SfxType::PlayerDash);
                break;
            }
            case BolaEventType::GoalScored: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 28, 70.0f, 260.0f, 4.5f, 9.5f, 0.85f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, col, 20, 60.0f, 230.0f, 4.0f, 8.5f, 0.75f, ParticleShape::Square);
                AudioManager::PlaySfx(SfxType::GoalWhistle);
                shakeTimer_ = 0.28f;
                break;
            }
            case BolaEventType::MatchEnded:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 34, 80.0f, 280.0f, 5.0f, 10.0f, 0.9f, ParticleShape::Star);
                break;
        }
    }
}

void BolaScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        endSelection_ = 1 - endSelection_;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 320.0f, 110.0f, 640.0f, 500.0f};
    bool clicked = false;
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 110.0f, 418.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (endSelection_ == 0) {
            Reset();
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void BolaScene::Draw(const InputManager& input) const {
    Camera2D cam{};
    cam.zoom = 1.0f;
    if (shakeTimer_ > 0.0f) {
        cam.offset = {
            std::sin(visualTime_ * 78.0f) * 6.5f * (shakeTimer_ / 0.28f),
            std::cos(visualTime_ * 92.0f) * 6.5f * (shakeTimer_ / 0.28f)
        };
    }

    BeginMode2D(cam);
    DrawStadiumField();
    DrawGoals();
    particles_.Draw();
    DrawBall();
    DrawPlayers();
    EndMode2D();

    // Big comic GOOOL! celebration banner
    if (sim_.IsGoalCelebration() && !sim_.IsMatchOver()) {
        bool tupiScored = (sim_.GetLastScorer() == PlayerId::Tupi);
        Color col = tupiScored ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawComicStarburst({FIELD_CENTER_X, FIELD_CENTER_Y - 24.0f}, 92.0f, 136.0f, 12, visualTime_ * 30.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.42f), ColorAlpha(col, 0.45f));
        UIHelper::DrawCenteredOutlinedText("GOOOOL!!", SCREEN_WIDTH / 2, static_cast<int>(FIELD_CENTER_Y - 62.0f),
                                           52, Palette::UI_GOLD, Palette::INK, 3);
        UIHelper::DrawCenteredOutlinedText(tupiScored ? "Gol untuk TUPI!" : "Gol untuk RARA!",
                                           SCREEN_WIDTH / 2, static_cast<int>(FIELD_CENTER_Y + 4.0f),
                                           24, WHITE, Palette::INK, 2);
    }

    DrawHUD(input);

    if (sim_.IsMatchOver()) {
        DrawMatchOverOverlay();
    }
}

void BolaScene::DrawStadiumField() const {
    // Lush park grass outer border
    ClearBackground({64, 134, 58, 255});

    // Striped vibrant soccer pitch
    Rectangle pitch{FIELD_LEFT, FIELD_TOP, FIELD_RIGHT - FIELD_LEFT, FIELD_BOTTOM - FIELD_TOP};
    int stripes = 10;
    float stripeW = pitch.width / static_cast<float>(stripes);
    for (int i = 0; i < stripes; ++i) {
        Color c = (i % 2 == 0) ? Color{108, 198, 76, 255} : Color{92, 182, 66, 255};
        DrawRectangle(static_cast<int>(FIELD_LEFT + i * stripeW), static_cast<int>(FIELD_TOP),
                      static_cast<int>(stripeW) + 1, static_cast<int>(pitch.height), c);
    }

    // Crisp white pitch chalk markings
    Color chalk = ColorAlpha(WHITE, 0.85f);
    DrawRectangleLinesEx(pitch, 4.0f, chalk);
    DrawLineEx({FIELD_CENTER_X, FIELD_TOP}, {FIELD_CENTER_X, FIELD_BOTTOM}, 4.0f, chalk);
    DrawCircleLinesV({FIELD_CENTER_X, FIELD_CENTER_Y}, 84.0f, chalk);
    DrawCircleLinesV({FIELD_CENTER_X, FIELD_CENTER_Y}, 82.0f, chalk);
    DrawCircleV({FIELD_CENTER_X, FIELD_CENTER_Y}, 7.0f, chalk);

    // Penalty boxes
    Rectangle leftBox{FIELD_LEFT, FIELD_CENTER_Y - 140.0f, 128.0f, 280.0f};
    Rectangle rightBox{FIELD_RIGHT - 128.0f, FIELD_CENTER_Y - 140.0f, 128.0f, 280.0f};
    DrawRectangleLinesEx(leftBox, 3.5f, chalk);
    DrawRectangleLinesEx(rightBox, 3.5f, chalk);

    // Wooden fence trim around top & bottom of stadium
    DrawRectangleRounded({FIELD_LEFT - 12.0f, FIELD_TOP - 10.0f, pitch.width + 24.0f, 10.0f}, 0.5f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx({FIELD_LEFT - 12.0f, FIELD_TOP - 10.0f, pitch.width + 24.0f, 10.0f}, 0.5f, 4, 2.0f, Palette::INK);
    DrawRectangleRounded({FIELD_LEFT - 12.0f, FIELD_BOTTOM, pitch.width + 24.0f, 10.0f}, 0.5f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx({FIELD_LEFT - 12.0f, FIELD_BOTTOM, pitch.width + 24.0f, 10.0f}, 0.5f, 4, 2.0f, Palette::INK);
}

void BolaScene::DrawGoals() const {
    auto drawGoal = [&](Rectangle r, Color teamColor) {
        DrawRectangleRounded(r, 0.12f, 4, ColorAlpha(teamColor, 0.22f));
        // Net grid lines
        Color net = ColorAlpha(WHITE, 0.42f);
        for (float x = r.x + 12.0f; x < r.x + r.width; x += 14.0f) {
            DrawLineEx({x, r.y}, {x, r.y + r.height}, 1.5f, net);
        }
        for (float y = r.y + 14.0f; y < r.y + r.height; y += 16.0f) {
            DrawLineEx({r.x, y}, {r.x + r.width, y}, 1.5f, net);
        }
        DrawRectangleRoundedLinesEx(r, 0.12f, 4, 4.5f, Palette::INK);
        DrawRectangleRoundedLinesEx(r, 0.12f, 4, 2.5f, WHITE);
    };

    // Left goal (Tupi defends) & Right goal (Rara defends)
    drawGoal({FIELD_LEFT - GOAL_DEPTH, GOAL_TOP, GOAL_DEPTH, GOAL_BOTTOM - GOAL_TOP}, Palette::TUPI_PRIMARY);
    drawGoal({FIELD_RIGHT, GOAL_TOP, GOAL_DEPTH, GOAL_BOTTOM - GOAL_TOP}, Palette::RARA_PRIMARY);

    // Chunky goal posts
    Vector2 posts[4] = {
        {FIELD_LEFT, GOAL_TOP}, {FIELD_LEFT, GOAL_BOTTOM},
        {FIELD_RIGHT, GOAL_TOP}, {FIELD_RIGHT, GOAL_BOTTOM}
    };
    for (const auto& pt : posts) {
        DrawCircleV(pt, 9.0f, Palette::INK);
        DrawCircleV(pt, 6.5f, WHITE);
    }
}

void BolaScene::DrawBall() const {
    const auto& b = sim_.GetBall();

    // Ground shadow
    DrawEllipse(static_cast<int>(b.pos.x + 3.0f), static_cast<int>(b.pos.y + 12.0f),
                BALL_RADIUS * 0.95f, BALL_RADIUS * 0.45f, ColorAlpha(Palette::INK, 0.30f));

    // Power-kick golden starburst halo
    if (b.powerGlow > 0.05f) {
        UIHelper::DrawComicStarburst(b.pos, BALL_RADIUS * 0.9f, BALL_RADIUS * (1.5f + b.powerGlow * 0.5f),
                                     8, visualTime_ * 180.0f, ColorAlpha(Palette::UI_GOLD, b.powerGlow * 0.7f),
                                     ColorAlpha(Palette::TUPI_PRIMARY, b.powerGlow * 0.5f));
    }

    // Classic cartoon soccer ball with spinning pentagon patches
    DrawCircleV(b.pos, BALL_RADIUS + 2.5f, Palette::INK);
    DrawCircleV(b.pos, BALL_RADIUS, WHITE);

    // Center & orbiting dark soccer patches
    DrawPoly(b.pos, 5, BALL_RADIUS * 0.42f, b.spinAngle, {42, 46, 56, 255});
    for (int i = 0; i < 5; ++i) {
        float ang = (b.spinAngle + i * 72.0f) * DEG2RAD;
        Vector2 p{b.pos.x + std::cos(ang) * BALL_RADIUS * 0.78f,
                  b.pos.y + std::sin(ang) * BALL_RADIUS * 0.78f};
        DrawCircleV(p, BALL_RADIUS * 0.24f, {42, 46, 56, 255});
    }
    // Gloss highlight
    DrawCircleV({b.pos.x - 5.5f, b.pos.y - 6.0f}, 4.5f, ColorAlpha(WHITE, 0.65f));
}

void BolaScene::DrawPlayers() const {
    std::array<int, 2> order = {0, 1};
    if (sim_.GetPlayer(PlayerId::Tupi).pos.y > sim_.GetPlayer(PlayerId::Rara).pos.y) {
        order = {1, 0};
    }

    for (int idx : order) {
        PlayerId pid = static_cast<PlayerId>(idx);
        const auto& p = sim_.GetPlayer(pid);
        Color teamCol = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        // Team floor ring + kick range indicator when close to ball
        DrawEllipseLines(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 4.0f),
                         24.0f, 11.0f, ColorAlpha(teamCol, 0.75f));

        if (p.kickFlash > 0.01f) {
            DrawCircleV(p.pos, 32.0f, ColorAlpha(Palette::UI_GOLD, p.kickFlash * 1.5f));
        }

        CharacterVisualState vs;
        vs.pos = {p.pos.x, p.pos.y + 8.0f};
        vs.facing = p.facing;
        vs.walkPhase = p.walkPhase;
        vs.isMoving = p.isMoving;
        vs.hopHeight = (p.dashTimer > 0.0f) ? 8.0f : 0.0f;
        vs.emoteTimer = (sim_.IsGoalCelebration() && sim_.GetLastScorer() == pid) ? 0.6f : 0.0f;
        vs.scale = 0.96f;
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter(pid, vs);
    }
}

void BolaScene::DrawHUD(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, 88, ColorAlpha(Palette::UI_PANEL, 0.92f));
    DrawLineEx({0.0f, 88.0f}, {static_cast<float>(SCREEN_WIDTH), 88.0f}, 2.5f, Palette::INK);

    // Tupi Score & Dash Cooldown (Left)
    const auto& p1 = sim_.GetPlayer(PlayerId::Tupi);
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {48.0f, 44.0f}, 24.0f);
    UIHelper::DrawOutlinedText("TUPI", 82, 12, 20, Palette::TUPI_PRIMARY, Palette::INK, 1);
    float d1 = 1.0f - (p1.dashCooldown / DASH_COOLDOWN);
    UIHelper::DrawProgressBar({82.0f, 42.0f, 190.0f, 20.0f}, d1,
                              (d1 >= 0.99f) ? Palette::UI_GREEN : Palette::TUPI_ACCENT,
                              {32, 42, 58, 255}, WHITE, (d1 >= 0.99f) ? "DASH SIAP!" : "Dash...");

    // Center Scoreboard Banner
    Rectangle scoreBoard{SCREEN_WIDTH * 0.5f - 178.0f, 8.0f, 356.0f, 72.0f};
    UIHelper::DrawWoodBanner(scoreBoard, 0.28f);

    char s1[12], s2[12], clockBuf[24];
    std::snprintf(s1, sizeof(s1), "%d", sim_.GetScore(PlayerId::Tupi));
    std::snprintf(s2, sizeof(s2), "%d", sim_.GetScore(PlayerId::Rara));
    UIHelper::DrawCenteredOutlinedText(s1, SCREEN_WIDTH / 2 - 112, 20, 42, Palette::TUPI_PRIMARY, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText(s2, SCREEN_WIDTH / 2 + 112, 20, 42, Palette::RARA_PRIMARY, Palette::INK, 2);

    if (sim_.IsGoldenGoal()) {
        UIHelper::DrawCenteredOutlinedText("GOLDEN GOAL!", SCREEN_WIDTH / 2, 28, 18, Palette::UI_GOLD, Palette::INK, 2);
    } else {
        int secs = static_cast<int>(std::ceil(sim_.GetTimeRemaining()));
        std::snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", secs / 60, secs % 60);
        UIHelper::DrawCenteredOutlinedText(clockBuf, SCREEN_WIDTH / 2, 16, 28, WHITE, Palette::INK, 2);
        UIHelper::DrawCenteredText("Target: 5 Gol", SCREEN_WIDTH / 2, 52, 13, Palette::UI_GOLD);
    }

    // Rara Score & Dash Cooldown (Right)
    const auto& p2 = sim_.GetPlayer(PlayerId::Rara);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH - 48.0f, 44.0f}, 24.0f);
    int rW = UIHelper::MeasureTextSmooth("RARA", 20);
    UIHelper::DrawOutlinedText("RARA", SCREEN_WIDTH - 82 - rW, 12, 20, Palette::RARA_PRIMARY, Palette::INK, 1);
    float d2 = 1.0f - (p2.dashCooldown / DASH_COOLDOWN);
    UIHelper::DrawProgressBar({SCREEN_WIDTH - 272.0f, 42.0f, 190.0f, 20.0f}, d2,
                              (d2 >= 0.99f) ? Palette::UI_GREEN : Palette::RARA_ACCENT,
                              {32, 42, 58, 255}, WHITE, (d2 >= 0.99f) ? "DASH SIAP!" : "Dash...");

    // Bottom footer controls bar
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.94f));
    const auto& in1 = input.GetState(PlayerId::Tupi);
    const auto& in2 = input.GetState(PlayerId::Rara);
    std::string h1 = in1.gamepadConnected
        ? "P1 [GP0]: Gerak 8 Arah | A: Tendang Keras | X: Sprint Dash"
        : "P1 [KB]: WASD Gerak | F: Tendang Keras | G: Sprint Dash";
    std::string h2 = in2.gamepadConnected
        ? "P2 [GP1]: Gerak 8 Arah | A: Tendang Keras | X: Sprint Dash"
        : "P2 [KB]: Panah Gerak | K: Tendang Keras | L: Sprint Dash";
    UIHelper::DrawTextSmooth(h1.c_str(), 22, SCREEN_HEIGHT - 36, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 22 - w2, SCREEN_HEIGHT - 36, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Tupi jaga gawang KIRI  |  Rara jaga gawang KANAN  |  Start/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 17, 12, Palette::UI_MUTED);
}

void BolaScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

    Rectangle modal{SCREEN_WIDTH * 0.5f - 320.0f, 110.0f, 640.0f, 500.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 152.0f}, 1.25f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow(tupiWon ? "TUPI MENANG BOLA TAMAN!" : "RARA MENANG BOLA TAMAN!",
                                     SCREEN_WIDTH / 2, 136, 30, Palette::UI_GOLD);
    char scoreSub[64];
    std::snprintf(scoreSub, sizeof(scoreSub), "Skor Akhir: Tupi %d - %d Rara",
                  sim_.GetScore(PlayerId::Tupi), sim_.GetScore(PlayerId::Rara));
    UIHelper::DrawCenteredText(scoreSub, SCREEN_WIDTH / 2, 180, 19, winColor);

    CharacterVisualState winVS;
    winVS.pos = {SCREEN_WIDTH * 0.5f, 304.0f};
    winVS.facing = {0.0f, 1.0f};
    winVS.walkPhase = visualTime_;
    winVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 18.0f;
    winVS.emoteTimer = 1.0f;
    winVS.scale = 1.38f;
    winVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(sim_.GetWinner(), winVS);

    char tK[16], rK[16];
    std::snprintf(tK, sizeof(tK), "%d", sim_.GetPlayer(PlayerId::Tupi).kicks);
    std::snprintf(rK, sizeof(rK), "%d", sim_.GetPlayer(PlayerId::Rara).kicks);
    UIHelper::DrawStatPill({modal.x + 100.0f, 342.0f, 200.0f, 48.0f}, "TENDANGAN TUPI", tK, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + modal.width - 300.0f, 342.0f, 200.0f, 48.0f}, "TENDANGAN RARA", rK, Palette::RARA_PRIMARY);

    const char* opts[2] = {"Main Lagi", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 110.0f, 418.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, winColor, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
