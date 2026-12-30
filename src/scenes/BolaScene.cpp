#include "scenes/BolaScene.hpp"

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

using namespace bola;

namespace {

Color GetPowerUpColor(PowerUpType type) {
    switch (type) {
        case PowerUpType::GiantBall:  return {196, 118, 255, 255};
        case PowerUpType::TurboBoots: return Palette::UI_GOLD;
        case PowerUpType::IceFreeze:  return {92, 224, 255, 255};
        case PowerUpType::MagnetBall: return {255, 112, 168, 255};
        case PowerUpType::GoalShield: return {72, 232, 152, 255};
    }
    return Palette::UI_GOLD;
}

void DrawSpectatorHead(Vector2 pos, int seed, float hop) {
    static const Color furCols[6] = {
        {238, 164, 92, 255},  // Squirrel orange
        {246, 186, 208, 255}, // Bunny pink
        {172, 128, 86, 255},  // Bear brown
        {138, 212, 124, 255}, // Frog green
        {244, 224, 156, 255}, // Puppy cream
        {188, 174, 232, 255}  // Koala lavender
    };
    Color fur = furCols[seed % 6];
    Vector2 c{pos.x, pos.y - hop};

    // Cute ears based on species
    int kind = seed % 3;
    if (kind == 0) { // Bunny tall ears
        DrawEllipse(static_cast<int>(c.x - 4.0f), static_cast<int>(c.y - 11.0f), 3.2f, 6.2f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x - 4.0f), static_cast<int>(c.y - 11.0f), 2.0f, 4.8f, fur);
        DrawEllipse(static_cast<int>(c.x + 4.0f), static_cast<int>(c.y - 11.0f), 3.2f, 6.2f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x + 4.0f), static_cast<int>(c.y - 11.0f), 2.0f, 4.8f, fur);
    } else if (kind == 1) { // Round bear/koala ears
        DrawCircleV({c.x - 6.5f, c.y - 6.5f}, 4.2f, Palette::INK);
        DrawCircleV({c.x - 6.5f, c.y - 6.5f}, 2.8f, fur);
        DrawCircleV({c.x + 6.5f, c.y - 6.5f}, 4.2f, Palette::INK);
        DrawCircleV({c.x + 6.5f, c.y - 6.5f}, 2.8f, fur);
    } else { // Pointy squirrel/fox ears
        DrawTriangle({c.x - 8.0f, c.y - 4.0f}, {c.x - 2.0f, c.y - 5.0f}, {c.x - 6.0f, c.y - 12.0f}, Palette::INK);
        DrawTriangle({c.x + 2.0f, c.y - 5.0f}, {c.x + 8.0f, c.y - 4.0f}, {c.x + 6.0f, c.y - 12.0f}, Palette::INK);
        DrawTriangle({c.x - 6.8f, c.y - 4.8f}, {c.x - 3.2f, c.y - 5.4f}, {c.x - 5.8f, c.y - 10.2f}, fur);
        DrawTriangle({c.x + 3.2f, c.y - 5.4f}, {c.x + 6.8f, c.y - 4.8f}, {c.x + 5.8f, c.y - 10.2f}, fur);
    }

    DrawCircleV(c, 8.8f, Palette::INK);
    DrawCircleV(c, 7.2f, fur);
    // Tiny friendly eyes
    DrawCircleV({c.x - 2.6f, c.y - 1.0f}, 1.5f, Palette::INK);
    DrawCircleV({c.x + 2.6f, c.y - 1.0f}, 1.5f, Palette::INK);
    DrawCircleV({c.x - 3.0f, c.y - 1.5f}, 0.6f, WHITE);
    DrawCircleV({c.x + 2.2f, c.y - 1.5f}, 0.6f, WHITE);
}

} // namespace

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
    hitStopTimer_ = 0.0f;
    goalSlowMoTimer_ = 0.0f;
    crowdWaveTimer_ = 0.6f;
    superBannerTimer_ = 0.0f;
    superBannerActor_ = PlayerId::Tupi;
    netShakeTimer_ = {0.0f, 0.0f};
    netImpactY_ = {FIELD_CENTER_Y, FIELD_CENTER_Y};
    ballTrailCount_ = 0;
    powerUpBannerTimer_ = 0.0f;
    powerUpBannerText_.clear();
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
}

void BolaScene::QuickShowcaseDemo() {
    Reset();
    // Showcase 2.5D Mini-Stadium with Super Shot fire curve, Magnet Bola, Perisai Gawang & Stadium Crowd!
    auto& tupi = sim_.GetPlayerMutable(PlayerId::Tupi);
    auto& rara = sim_.GetPlayerMutable(PlayerId::Rara);
    tupi.pos = {FIELD_LEFT + 260.0f, FIELD_CENTER_Y + 46.0f};
    tupi.facing = {0.92f, -0.38f};
    tupi.magnetTimer = 4.6f;
    tupi.superMeter = 100.0f; // Blazing gold MEGA TENDANGAN SIAP! on HUD

    rara.pos = {FIELD_RIGHT - 220.0f, FIELD_CENTER_Y - 58.0f};
    rara.facing = {-0.95f, 0.30f};
    rara.shieldTimer = 6.2f;
    rara.shieldPhase = 0.45f;
    rara.superMeter = 74.0f;

    auto& ball = sim_.GetBallMutable();
    ball.pos = {FIELD_LEFT + 280.0f, FIELD_CENTER_Y + 42.0f};
    ball.vel = {520.0f, -110.0f};
    ball.curveAccelY = 165.0f;
    ball.powerGlow = 1.60f;
    ball.superShotTimer = 1.90f;
    ball.lastTouch = PlayerId::Tupi;

    // Populate initial curved ball trail behind the Super Shot
    ballTrailCount_ = kTrailLen;
    for (int i = 0; i < kTrailLen; ++i) {
        float t = static_cast<float>(i) * 0.022f;
        ballTrail_[i] = {
            ball.pos.x - t * 420.0f,
            ball.pos.y + t * 90.0f
        };
    }

    sim_.SpawnPowerUpDirect(PowerUpType::MagnetBall, {FIELD_CENTER_X - 115.0f, FIELD_CENTER_Y - 120.0f});
    crowdWaveTimer_ = 2.0f;
    superBannerActor_ = PlayerId::Tupi;
    superBannerTimer_ = 2.2f;
}

void BolaScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    powerUpBannerTimer_ = std::max(0.0f, powerUpBannerTimer_ - dt);
    superBannerTimer_ = std::max(0.0f, superBannerTimer_ - dt);
    crowdWaveTimer_ = std::max(0.0f, crowdWaveTimer_ - dt);
    for (int i = 0; i < 2; ++i) {
        netShakeTimer_[i] = std::max(0.0f, netShakeTimer_[i] - dt);
    }
    particles_.Update(dt);

    // Dramatic Goal / Match-End Slow-Mo timer
    if (goalSlowMoTimer_ > 0.0f) {
        goalSlowMoTimer_ = std::max(0.0f, goalSlowMoTimer_ - dt);
    }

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
        if (goalSlowMoTimer_ > 0.0f) {
            return;
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateEndMenu(input, manager);
        return;
    }

    // Micro hit-stop on Super Shot / Shield Block for crisp fighting-game impact feel!
    if (hitStopTimer_ > 0.0f) {
        hitStopTimer_ = std::max(0.0f, hitStopTimer_ - dt);
        return;
    }

    // Clickable "< Ganti Cabang" pill in top HUD to return smoothly to Gedung Olahraga lobby
    Rectangle sportBackBtn{326.0f, 26.0f, 126.0f, 36.0f};
    if (visualTime_ > 0.25f && input.IsMouseClicked(sportBackBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::GedungOlahraga);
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

    float simDt = (goalSlowMoTimer_ > 0.0f) ? (dt * 0.30f) : dt;
    sim_.Update(simDt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Update ball ribbon trail
    const auto& ball = sim_.GetBall();
    if (ball.superShotTimer > 0.0f || ball.powerGlow > 0.15f) {
        for (int i = std::min(ballTrailCount_, kTrailLen - 1); i > 0; --i) {
            ballTrail_[i] = ballTrail_[i - 1];
        }
        ballTrail_[0] = ball.pos;
        if (ballTrailCount_ < kTrailLen) ballTrailCount_++;

        Color trailCol = (ball.superShotTimer > 0.0f)
            ? Palette::UI_GOLD
            : ((ball.lastTouch == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY);
        particles_.EmitBurst(ball.pos, trailCol, ball.superShotTimer > 0.0f ? 2 : 1,
                             15.0f, 75.0f, 3.0f, 6.5f, 0.26f, ParticleShape::Star);
    } else if (ballTrailCount_ > 0) {
        ballTrailCount_--;
    }

    if (std::fmod(visualTime_, 0.10f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& pl = sim_.GetPlayer(pid);
            if (pl.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid, pl.pos, visualTime_);
            }
            if (pl.turboTimer > 0.0f) {
                particles_.EmitBurst(pl.pos, Palette::UI_GOLD, 2, 15.0f, 60.0f, 2.5f, 4.5f, 0.25f, ParticleShape::Star);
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
            case BolaEventType::SuperShotFired: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 26, 90.0f, 280.0f, 4.5f, 9.5f, 0.55f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, col, 16, 70.0f, 230.0f, 3.5f, 7.5f, 0.45f, ParticleShape::Circle);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 12.0f, 82.0f, 0.36f);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                hitStopTimer_ = 0.055f;
                shakeTimer_ = 0.24f;
                superBannerActor_ = ev.actor;
                superBannerTimer_ = 1.65f;
                crowdWaveTimer_ = std::max(crowdWaveTimer_, 1.2f);
                break;
            }
            case BolaEventType::ShieldBlocked: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                particles_.EmitBurst(ev.pos, {72, 232, 152, 255}, 18, 60.0f, 220.0f, 3.5f, 7.5f, 0.42f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, col, 10.0f, 58.0f, 0.32f);
                AudioManager::PlaySfx(SfxType::SpringBounce);
                hitStopTimer_ = 0.04f;
                shakeTimer_ = 0.15f;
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
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 32, 70.0f, 280.0f, 4.5f, 9.5f, 0.90f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, col, 24, 60.0f, 240.0f, 4.0f, 8.5f, 0.80f, ParticleShape::Square);
                AudioManager::PlaySfx(SfxType::GoalWhistle);
                shakeTimer_ = 0.30f;
                goalSlowMoTimer_ = 0.72f;
                crowdWaveTimer_ = 2.6f;
                int netSide = (ev.actor == PlayerId::Tupi) ? 1 : 0; // Tupi scores into right net (1)
                netShakeTimer_[netSide] = 0.90f;
                netImpactY_[netSide] = std::clamp(ev.pos.y, GOAL_TOP + 12.0f, GOAL_BOTTOM - 12.0f);
                break;
            }
            case BolaEventType::MatchEnded:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 36, 80.0f, 300.0f, 5.0f, 10.0f, 0.95f, ParticleShape::Star);
                goalSlowMoTimer_ = 0.75f;
                crowdWaveTimer_ = 4.0f;
                break;
            case BolaEventType::PowerUpSpawned:
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 8.0f, 48.0f, 0.4f);
                AudioManager::PlaySfx(SfxType::KeyChime);
                break;
            case BolaEventType::PowerUpCollected: {
                Color pCol = GetPowerUpColor(ev.powerUp);
                particles_.EmitBurst(ev.pos, pCol, 20, 50.0f, 190.0f, 3.5f, 7.5f, 0.55f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, pCol, 10.0f, 64.0f, 0.4f);
                AudioManager::PlaySfx(SfxType::LevelUp);
                powerUpBannerText_ = std::string(ev.actor == PlayerId::Tupi ? "TUPI DAPAT: " : "RARA DAPAT: ") + GetPowerUpName(ev.powerUp);
                powerUpBannerColor_ = pCol;
                powerUpBannerTimer_ = 2.4f;
                break;
            }
        }
    }
}

void BolaScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + 2) % 3;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % 3;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 68.0f, 660.0f, 588.0f};
    bool clicked = false;
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 110.0f, 442.0f + i * 58.0f, modal.width - 220.0f, 48.0f};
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
        } else if (endSelection_ == 1) {
            manager.RequestSceneChange(SceneType::GedungOlahraga);
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::GedungOlahraga);
    }
}

void BolaScene::Draw(const InputManager& input) const {
    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f) {
        shakeOffset = {
            std::sin(visualTime_ * 78.0f) * 6.5f * (shakeTimer_ / 0.30f),
            std::cos(visualTime_ * 92.0f) * 6.5f * (shakeTimer_ / 0.30f)
        };
    }

    rlPushMatrix();
    rlTranslatef(shakeOffset.x, shakeOffset.y, 0.0f);
    DrawStadiumField();
    DrawStadiumCrowd();
    DrawGoals();
    DrawFieldPowerUp();
    particles_.Draw();
    DrawBall();
    DrawPlayers();
    DrawFloodlights();
    rlPopMatrix();

    if (superBannerTimer_ > 0.0f && !sim_.IsGoalCelebration() && !sim_.IsMatchOver()) {
        float a = std::min(1.0f, superBannerTimer_ * 1.8f);
        bool tupiUlt = (superBannerActor_ == PlayerId::Tupi);
        Color actorCol = tupiUlt ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const char* title = tupiUlt ? "TUPI MEGA TENDANGAN!!" : "RARA MEGA TENDANGAN!!";
        Rectangle sBox{SCREEN_WIDTH * 0.5f - 235.0f, FIELD_TOP + 12.0f, 470.0f, 44.0f};
        DrawRectangleRounded(sBox, 0.45f, 8, ColorAlpha({48, 28, 14, 255}, 0.92f * a));
        DrawRectangleRoundedLinesEx(sBox, 0.45f, 8, 2.8f, ColorAlpha(Palette::UI_GOLD, a));
        UIHelper::DrawCenteredOutlinedText(title, SCREEN_WIDTH / 2, static_cast<int>(sBox.y + 10.0f),
                                           22, ColorAlpha(actorCol, a), ColorAlpha(Palette::INK, a), 2);
    } else if (powerUpBannerTimer_ > 0.0f && !sim_.IsGoalCelebration() && !sim_.IsMatchOver()) {
        float a = std::min(1.0f, powerUpBannerTimer_ * 1.6f);
        Rectangle bRect{SCREEN_WIDTH * 0.5f - 210.0f, FIELD_TOP + 10.0f, 420.0f, 40.0f};
        DrawRectangleRounded(bRect, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.90f * a));
        DrawRectangleRoundedLinesEx(bRect, 0.45f, 8, 2.5f, ColorAlpha(powerUpBannerColor_, a));
        UIHelper::DrawCenteredOutlinedText(powerUpBannerText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(bRect.y + 9.0f),
                                           20, ColorAlpha(powerUpBannerColor_, a), ColorAlpha(Palette::INK, a), 2);
    }

    if ((sim_.IsGoalCelebration() || (sim_.IsMatchOver() && goalSlowMoTimer_ > 0.0f))) {
        bool tupiScored = (sim_.GetLastScorer() == PlayerId::Tupi);
        Color col = tupiScored ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        if (goalSlowMoTimer_ > 0.0f) {
            DrawRectangle(0, 88, SCREEN_WIDTH, SCREEN_HEIGHT - 132, ColorAlpha(Palette::INK, 0.16f));
        }
        UIHelper::DrawComicStarburst({FIELD_CENTER_X, FIELD_CENTER_Y - 24.0f}, 96.0f, 146.0f, 12, visualTime_ * 32.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.45f), ColorAlpha(col, 0.48f));
        UIHelper::DrawCenteredOutlinedText(sim_.IsMatchOver() ? "GOL PENENTU!!" : "GOOOOL!!",
                                           SCREEN_WIDTH / 2, static_cast<int>(FIELD_CENTER_Y - 62.0f),
                                           54, Palette::UI_GOLD, Palette::INK, 3);
        UIHelper::DrawCenteredOutlinedText(tupiScored ? "Gol Spektakuler untuk TUPI!" : "Gol Spektakuler untuk RARA!",
                                           SCREEN_WIDTH / 2, static_cast<int>(FIELD_CENTER_Y + 4.0f),
                                           24, WHITE, Palette::INK, 2);
    }

    DrawHUD(input);

    if (sim_.IsMatchOver() && goalSlowMoTimer_ <= 0.0f) {
        DrawMatchOverOverlay();
    }
}

void BolaScene::DrawStadiumField() const {
    // Rich stadium turf apron surround
    DrawRectangleGradientV(0, 88, SCREEN_WIDTH, SCREEN_HEIGHT - 132, {48, 108, 46, 255}, {38, 88, 38, 255});

    // Subtle stadium concourse track border framing the pitch
    Rectangle pitch{FIELD_LEFT, FIELD_TOP, FIELD_RIGHT - FIELD_LEFT, FIELD_BOTTOM - FIELD_TOP};
    DrawRectangleRounded({pitch.x - 16.0f, pitch.y - 14.0f, pitch.width + 32.0f, pitch.height + 28.0f},
                         0.04f, 6, {64, 134, 58, 255});

    // 12 lush alternating emerald mowed turf stripes
    const int stripes = 12;
    float stripeW = pitch.width / static_cast<float>(stripes);
    for (int i = 0; i < stripes; ++i) {
        Color c = (i % 2 == 0) ? Color{102, 196, 74, 255} : Color{86, 178, 62, 255};
        DrawRectangle(static_cast<int>(FIELD_LEFT + i * stripeW), static_cast<int>(FIELD_TOP),
                      static_cast<int>(stripeW) + 1, static_cast<int>(pitch.height), c);
    }

    // Soft sunlit pitch center glow & hand-painted turf blade accents
    DrawCircleGradient(static_cast<int>(FIELD_CENTER_X), static_cast<int>(FIELD_CENTER_Y), 310.0f,
                       ColorAlpha({255, 252, 206, 255}, 0.10f), ColorAlpha(WHITE, 0.0f));
    for (int i = 0; i < 28; ++i) {
        float gx = FIELD_LEFT + 34.0f + static_cast<float>((i * 173) % static_cast<int>(pitch.width - 68.0f));
        float gy = FIELD_TOP + 28.0f + static_cast<float>((i * 97) % static_cast<int>(pitch.height - 56.0f));
        DrawLineEx({gx, gy}, {gx - 3.0f, gy - 6.0f}, 1.6f, ColorAlpha({62, 138, 44, 255}, 0.55f));
        DrawLineEx({gx, gy}, {gx + 3.0f, gy - 5.0f}, 1.6f, ColorAlpha({74, 152, 52, 255}, 0.55f));
    }

    // Crisp stadium chalk markings: sidelines, center circle, penalty boxes & penalty arcs!
    Color chalk = ColorAlpha(WHITE, 0.88f);
    DrawRectangleLinesEx(pitch, 4.0f, chalk);
    DrawLineEx({FIELD_CENTER_X, FIELD_TOP}, {FIELD_CENTER_X, FIELD_BOTTOM}, 4.0f, chalk);
    DrawCircleV({FIELD_CENTER_X, FIELD_CENTER_Y}, 84.0f, ColorAlpha(WHITE, 0.07f));
    DrawRing({FIELD_CENTER_X, FIELD_CENTER_Y}, 81.0f, 85.0f, 0.0f, 360.0f, 40, chalk);
    DrawCircleV({FIELD_CENTER_X, FIELD_CENTER_Y}, 7.5f, chalk);

    // Penalty boxes + inner 6-yard goal boxes + D-arcs
    Rectangle leftBox{FIELD_LEFT, FIELD_CENTER_Y - 142.0f, 132.0f, 284.0f};
    Rectangle rightBox{FIELD_RIGHT - 132.0f, FIELD_CENTER_Y - 142.0f, 132.0f, 284.0f};
    DrawRectangleLinesEx(leftBox, 3.5f, chalk);
    DrawRectangleLinesEx(rightBox, 3.5f, chalk);
    DrawRectangleLinesEx({FIELD_LEFT, GOAL_TOP - 16.0f, 48.0f, (GOAL_BOTTOM - GOAL_TOP) + 32.0f}, 2.4f, ColorAlpha(WHITE, 0.65f));
    DrawRectangleLinesEx({FIELD_RIGHT - 48.0f, GOAL_TOP - 16.0f, 48.0f, (GOAL_BOTTOM - GOAL_TOP) + 32.0f}, 2.4f, ColorAlpha(WHITE, 0.65f));
    DrawRing({FIELD_LEFT + 100.0f, FIELD_CENTER_Y}, 56.0f, 59.5f, -54.0f, 54.0f, 20, chalk);
    DrawRing({FIELD_RIGHT - 100.0f, FIELD_CENTER_Y}, 56.0f, 59.5f, 126.0f, 234.0f, 20, chalk);
    DrawCircleV({FIELD_LEFT + 94.0f, FIELD_CENTER_Y}, 4.5f, chalk);
    DrawCircleV({FIELD_RIGHT - 94.0f, FIELD_CENTER_Y}, 4.5f, chalk);

    // Swaying corner flags at the 4 corners of the pitch
    Vector2 corners[4] = {
        {FIELD_LEFT, FIELD_TOP}, {FIELD_RIGHT, FIELD_TOP},
        {FIELD_LEFT, FIELD_BOTTOM}, {FIELD_RIGHT, FIELD_BOTTOM}
    };
    for (int c = 0; c < 4; ++c) {
        Color fCol = (c % 2 == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float flutter = std::sin(visualTime_ * 6.5f + c * 1.4f) * 3.0f;
        float dirX = (c % 2 == 0) ? -1.0f : 1.0f;
        DrawLineEx(corners[c], {corners[c].x, corners[c].y - 18.0f}, 3.0f, Palette::INK);
        DrawLineEx(corners[c], {corners[c].x, corners[c].y - 18.0f}, 1.6f, WHITE);
        DrawTriangle({corners[c].x, corners[c].y - 18.0f},
                     {corners[c].x + dirX * 13.0f, corners[c].y - 14.0f + flutter},
                     {corners[c].x, corners[c].y - 10.0f}, fCol);
    }

    // 2.5D Wooden Stadium Perimeter Ad-Boards (top & bottom) with cast shadow onto grass!
    DrawRectangle(static_cast<int>(FIELD_LEFT), static_cast<int>(FIELD_TOP), static_cast<int>(pitch.width), 7, ColorAlpha(Palette::INK, 0.20f));
    Rectangle topBoard{FIELD_LEFT - 12.0f, FIELD_TOP - 13.0f, pitch.width + 24.0f, 13.0f};
    Rectangle botBoard{FIELD_LEFT - 12.0f, FIELD_BOTTOM, pitch.width + 24.0f, 13.0f};
    DrawRectangleRounded(topBoard, 0.4f, 4, Palette::WOOD_DARK);
    DrawRectangleRounded({topBoard.x + 2.0f, topBoard.y + 1.5f, topBoard.width - 4.0f, topBoard.height - 4.0f}, 0.4f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(topBoard, 0.4f, 4, 2.0f, Palette::INK);

    DrawRectangleRounded(botBoard, 0.4f, 4, Palette::WOOD_DARK);
    DrawRectangleRounded({botBoard.x + 2.0f, botBoard.y + 1.5f, botBoard.width - 4.0f, botBoard.height - 4.0f}, 0.4f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(botBoard, 0.4f, 4, 2.0f, Palette::INK);

    // Colorful hand-painted stadium signage plaques along top perimeter board (zero crowd overlap!)
    const char* signs[3] = {"TUPI & RARA CUP", "STADION TAMAN 2P", "SUPER SHOT ARENA"};
    const Color signCols[3] = {Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY};
    for (int s = 0; s < 3; ++s) {
        float sx = FIELD_LEFT + 115.0f + s * 335.0f;
        DrawRectangleRounded({sx, FIELD_TOP - 11.5f, 190.0f, 10.0f}, 0.4f, 4, signCols[s]);
        UIHelper::DrawCenteredText(signs[s], static_cast<int>(sx + 95.0f), static_cast<int>(FIELD_TOP - 12.0f), 9, Palette::INK);
    }
}

void BolaScene::DrawStadiumCrowd() const {
    const bool waveActive = (crowdWaveTimer_ > 0.0f);

    // Left & Right Sideline Wooden Bleachers flanking the two goal boxes
    auto drawSideBleacher = [&](float x, float yTop, float yBot, bool leftSide, int seedBase) {
        Rectangle bench{x, yTop, 56.0f, yBot - yTop};
        DrawRectangleRounded({bench.x + 3.0f, bench.y + 4.0f, bench.width, bench.height}, 0.14f, 6, ColorAlpha(Palette::INK, 0.30f));
        DrawRectangleRounded(bench, 0.14f, 6, Palette::WOOD_DARK);
        DrawRectangleRounded({bench.x + 4.0f, bench.y + 4.0f, bench.width - 8.0f, bench.height - 8.0f}, 0.12f, 6, Palette::WOOD_MID);
        DrawRectangleRoundedLinesEx(bench, 0.14f, 6, 2.2f, Palette::INK);

        // Two stepped bench planks
        DrawLineEx({bench.x + 28.0f, bench.y + 6.0f}, {bench.x + 28.0f, bench.y + bench.height - 6.0f}, 2.0f, Palette::WOOD_DARK);

        int rows = 5;
        float stepY = (bench.height - 26.0f) / static_cast<float>(rows - 1);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < 2; ++c) {
                float sx = bench.x + (leftSide ? (16.0f + c * 24.0f) : (40.0f - c * 24.0f));
                float sy = bench.y + 16.0f + r * stepY;
                float phase = visualTime_ * (waveActive ? 10.5f : 3.2f) + static_cast<float>(r + c) * 0.65f + (leftSide ? 0.0f : 2.0f);
                float hop = waveActive ? (std::max(0.0f, std::sin(phase)) * 9.5f) : (std::fabs(std::sin(phase)) * 1.8f);
                DrawSpectatorHead({sx, sy}, seedBase + r * 3 + c, hop);
            }
        }
    };

    drawSideBleacher(18.0f, FIELD_TOP + 6.0f, GOAL_TOP - 16.0f, true, 1);
    drawSideBleacher(18.0f, GOAL_BOTTOM + 16.0f, FIELD_BOTTOM - 6.0f, true, 17);
    drawSideBleacher(SCREEN_WIDTH - 74.0f, FIELD_TOP + 6.0f, GOAL_TOP - 16.0f, false, 33);
    drawSideBleacher(SCREEN_WIDTH - 74.0f, GOAL_BOTTOM + 16.0f, FIELD_BOTTOM - 6.0f, false, 49);

    // Bottom Cheer Row performing synchronized Mexican Stadium Wave left-to-right!
    const int botCount = 24;
    float startX = FIELD_LEFT + 28.0f;
    float spanW = (FIELD_RIGHT - FIELD_LEFT) - 56.0f;
    float stepX = spanW / static_cast<float>(botCount - 1);
    for (int i = 0; i < botCount; ++i) {
        float x = startX + static_cast<float>(i) * stepX;
        float waveArg = visualTime_ * (waveActive ? 11.5f : 3.0f) - static_cast<float>(i) * 0.36f;
        float hop = waveActive ? (std::max(0.0f, std::sin(waveArg)) * 10.0f) : (std::fabs(std::sin(waveArg)) * 1.6f);
        DrawSpectatorHead({x, FIELD_BOTTOM + 24.0f}, i * 5 + 3, hop);
    }
}

void BolaScene::DrawFloodlights() const {
    // 4 Corner Mini-Stadium Floodlight Towers with soft warm volumetric light cones!
    struct Tower {
        Vector2 head;
        Vector2 coneA;
        Vector2 coneB;
    };
    const Tower towers[4] = {
        {{FIELD_LEFT - 34.0f, FIELD_TOP - 6.0f},  {FIELD_LEFT + 190.0f, FIELD_TOP + 45.0f},   {FIELD_LEFT + 55.0f, FIELD_TOP + 185.0f}},
        {{FIELD_RIGHT + 34.0f, FIELD_TOP - 6.0f}, {FIELD_RIGHT - 55.0f, FIELD_TOP + 185.0f},  {FIELD_RIGHT - 190.0f, FIELD_TOP + 45.0f}},
        {{FIELD_LEFT - 34.0f, FIELD_BOTTOM + 6.0f}, {FIELD_LEFT + 55.0f, FIELD_BOTTOM - 185.0f}, {FIELD_LEFT + 190.0f, FIELD_BOTTOM - 45.0f}},
        {{FIELD_RIGHT + 34.0f, FIELD_BOTTOM + 6.0f}, {FIELD_RIGHT - 190.0f, FIELD_BOTTOM - 45.0f}, {FIELD_RIGHT - 55.0f, FIELD_BOTTOM - 185.0f}}
    };

    float coneAlpha = sim_.IsGoldenGoal() ? 0.105f : 0.062f;
    Color coneCol = sim_.IsGoldenGoal() ? Palette::UI_GOLD : Color{255, 248, 210, 255};
    for (int i = 0; i < 4; ++i) {
        DrawTriangle(towers[i].head, towers[i].coneA, towers[i].coneB, ColorAlpha(coneCol, coneAlpha));
        // Compact metallic stadium floodlight lamp head
        DrawCircleV(towers[i].head, 12.0f, Palette::INK);
        DrawCircleV(towers[i].head, 9.5f, {74, 84, 102, 255});
        DrawCircleV(towers[i].head, 6.2f, {255, 250, 204, 255});
        DrawCircleGradient(static_cast<int>(towers[i].head.x), static_cast<int>(towers[i].head.y),
                           24.0f, ColorAlpha(coneCol, 0.36f), ColorAlpha(coneCol, 0.0f));
    }
}

void BolaScene::DrawGoals() const {
    auto drawElasticGoal = [&](Rectangle r, Color teamColor, int side) {
        float shake = netShakeTimer_[side];
        float bulgeDir = (side == 0) ? -1.0f : 1.0f;
        float impactY = netImpactY_[side];

        auto netBackX = [&](float y) -> float {
            float baseBack = (side == 0) ? r.x : (r.x + r.width);
            if (shake <= 0.001f) return baseBack;
            float dy = (y - impactY) / (r.height * 0.5f);
            float bell = std::exp(-dy * dy * 2.4f);
            float osc = (0.55f + 0.45f * std::sin(visualTime_ * 40.0f)) * (shake / 0.90f);
            return baseBack + bulgeDir * 16.0f * bell * osc;
        };

        DrawRectangleRounded(r, 0.12f, 4, ColorAlpha(teamColor, 0.24f));

        // Elastic mesh vertical strands
        Color netCol = ColorAlpha(WHITE, 0.52f);
        for (int gx = 1; gx <= 4; ++gx) {
            float frac = static_cast<float>(gx) / 4.0f;
            Vector2 prev{0.0f, 0.0f};
            for (int seg = 0; seg <= 8; ++seg) {
                float y = r.y + (r.height * static_cast<float>(seg)) / 8.0f;
                float mouthX = (side == 0) ? (r.x + r.width) : r.x;
                float backX = netBackX(y);
                float x = mouthX + (backX - mouthX) * frac;
                if (seg > 0) DrawLineEx(prev, {x, y}, (gx == 4) ? 2.4f : 1.5f, netCol);
                prev = {x, y};
            }
        }
        // Horizontal net cords stretching cleanly to elastic back edge
        for (float y = r.y + 14.0f; y < r.y + r.height; y += 16.0f) {
            float mouthX = (side == 0) ? (r.x + r.width) : r.x;
            DrawLineEx({mouthX, y}, {netBackX(y), y}, 1.5f, netCol);
        }

        // Bold storybook goal frame
        DrawRectangleRoundedLinesEx(r, 0.12f, 4, 4.8f, Palette::INK);
        DrawRectangleRoundedLinesEx(r, 0.12f, 4, 2.6f, WHITE);
    };

    drawElasticGoal({FIELD_LEFT - GOAL_DEPTH, GOAL_TOP, GOAL_DEPTH, GOAL_BOTTOM - GOAL_TOP}, Palette::TUPI_PRIMARY, 0);
    drawElasticGoal({FIELD_RIGHT, GOAL_TOP, GOAL_DEPTH, GOAL_BOTTOM - GOAL_TOP}, Palette::RARA_PRIMARY, 1);

    Vector2 posts[4] = {
        {FIELD_LEFT, GOAL_TOP}, {FIELD_LEFT, GOAL_BOTTOM},
        {FIELD_RIGHT, GOAL_TOP}, {FIELD_RIGHT, GOAL_BOTTOM}
    };
    for (const auto& pt : posts) {
        DrawCircleV(pt, 9.2f, Palette::INK);
        DrawCircleV(pt, 6.6f, WHITE);
    }

    // Active Perisai Gawang (Goal Shield) mini blocker bar patrolling in front of goal!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        const auto& p = sim_.GetPlayer(pid);
        if (p.shieldTimer <= 0.0f) continue;

        Vector2 sp = sim_.GetGoalShieldPos(pid);
        Color teamCol = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float pulse = 0.65f + 0.35f * std::sin(visualTime_ * 10.0f);
        Rectangle shieldRect{sp.x - SHIELD_HALF_WIDTH, sp.y - SHIELD_HALF_HEIGHT,
                             SHIELD_HALF_WIDTH * 2.0f, SHIELD_HALF_HEIGHT * 2.0f};
        DrawRectangleRounded({shieldRect.x - 5.0f, shieldRect.y - 5.0f, shieldRect.width + 10.0f, shieldRect.height + 10.0f},
                             0.5f, 6, ColorAlpha({72, 232, 152, 255}, 0.34f * pulse));
        DrawRectangleRounded(shieldRect, 0.45f, 6, {72, 232, 152, 240});
        DrawRectangleRounded({shieldRect.x + 3.0f, shieldRect.y + 6.0f, shieldRect.width - 6.0f, shieldRect.height - 12.0f},
                             0.4f, 6, ColorAlpha(teamCol, 0.85f));
        DrawRectangleRoundedLinesEx(shieldRect, 0.45f, 6, 2.4f, Palette::INK);
        UIHelper::DrawCenteredOutlinedText("PERISAI", static_cast<int>(sp.x),
                                           static_cast<int>(sp.y - SHIELD_HALF_HEIGHT - 16.0f), 11, {120, 252, 184, 255}, Palette::INK, 1);
    }
}

void BolaScene::DrawFieldPowerUp() const {
    const auto& pu = sim_.GetFieldPowerUp();
    if (!pu.active) return;

    float bob = std::sin(visualTime_ * 5.5f) * 5.0f;
    Vector2 c{pu.pos.x, pu.pos.y + bob};
    Color col = GetPowerUpColor(pu.type);

    DrawEllipse(static_cast<int>(pu.pos.x), static_cast<int>(pu.pos.y + 22.0f), 20.0f, 8.0f, ColorAlpha(Palette::INK, 0.28f));
    UIHelper::DrawComicStarburst(c, 22.0f, 32.0f + std::sin(visualTime_ * 8.0f) * 3.0f, 8, visualTime_ * 50.0f,
                                 ColorAlpha(col, 0.45f), ColorAlpha(WHITE, 0.35f));
    DrawCircleV(c, 21.0f, Palette::INK);
    DrawCircleV(c, 18.0f, col);
    DrawCircleV({c.x - 5.0f, c.y - 6.0f}, 5.5f, ColorAlpha(WHITE, 0.45f));

    // Crisp cartoon power-up emblem inside orb
    if (pu.type == PowerUpType::GiantBall) {
        DrawCircleV(c, 10.5f, WHITE);
        DrawPoly(c, 5, 5.2f, visualTime_ * 90.0f, Palette::INK);
    } else if (pu.type == PowerUpType::TurboBoots) {
        DrawTriangle({c.x + 2.0f, c.y - 11.0f}, {c.x - 7.0f, c.y + 1.0f}, {c.x + 1.0f, c.y + 1.0f}, WHITE);
        DrawTriangle({c.x - 2.0f, c.y + 11.0f}, {c.x + 7.0f, c.y - 1.0f}, {c.x - 1.0f, c.y - 1.0f}, WHITE);
    } else if (pu.type == PowerUpType::IceFreeze) {
        for (int k = 0; k < 3; ++k) {
            float a = k * (PI / 3.0f);
            DrawLineEx({c.x - std::cos(a) * 11.0f, c.y - std::sin(a) * 11.0f},
                       {c.x + std::cos(a) * 11.0f, c.y + std::sin(a) * 11.0f}, 3.2f, WHITE);
        }
    } else if (pu.type == PowerUpType::MagnetBall) {
        // U-shaped Horseshoe Magnet emblem
        DrawRing(c, 5.2f, 10.2f, 180.0f, 360.0f, 16, WHITE);
        DrawRectangle(static_cast<int>(c.x - 10.2f), static_cast<int>(c.y - 1.0f), 5, 10, WHITE);
        DrawRectangle(static_cast<int>(c.x + 5.2f), static_cast<int>(c.y - 1.0f), 5, 10, WHITE);
        DrawRectangle(static_cast<int>(c.x - 10.2f), static_cast<int>(c.y + 5.0f), 5, 4, Palette::UI_GOLD);
        DrawRectangle(static_cast<int>(c.x + 5.2f), static_cast<int>(c.y + 5.0f), 5, 4, Palette::UI_GOLD);
    } else {
        // Perisai Gawang Shield crest emblem
        DrawTriangle({c.x - 9.0f, c.y - 8.0f}, {c.x + 9.0f, c.y - 8.0f}, {c.x, c.y + 11.0f}, WHITE);
        DrawTriangle({c.x - 6.0f, c.y - 5.5f}, {c.x + 6.0f, c.y - 5.5f}, {c.x, c.y + 7.5f}, {42, 168, 104, 255});
    }

    UIHelper::DrawCenteredOutlinedText(GetPowerUpName(pu.type), static_cast<int>(c.x),
                                       static_cast<int>(c.y - 36.0f), 12, WHITE, Palette::INK, 1);
}

void BolaScene::DrawBall() const {
    const auto& b = sim_.GetBall();
    float r = sim_.GetCurrentBallRadius();
    bool isGiant = (sim_.GetGiantBallTimer() > 0.0f);
    bool isSuper = (b.superShotTimer > 0.0f);

    // Blazing Super Shot / Power Kick tapered ribbon trail!
    if (ballTrailCount_ >= 2) {
        Color outerCol = isSuper ? Color{255, 128, 36, 255}
                                 : ((b.lastTouch == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY);
        Color innerCol = isSuper ? Palette::UI_GOLD : WHITE;
        for (int i = ballTrailCount_ - 1; i >= 1; --i) {
            float frac = 1.0f - static_cast<float>(i) / static_cast<float>(ballTrailCount_);
            float wOuter = r * (isSuper ? 1.85f : 1.15f) * frac;
            float wInner = r * (isSuper ? 1.05f : 0.55f) * frac;
            DrawLineEx(ballTrail_[i], ballTrail_[i - 1], wOuter, ColorAlpha(outerCol, 0.58f * frac));
            DrawLineEx(ballTrail_[i], ballTrail_[i - 1], wInner, ColorAlpha(innerCol, 0.72f * frac));
            if (isSuper && (i % 2 == 0)) {
                DrawCircleV(ballTrail_[i], wOuter * 0.45f, ColorAlpha(Palette::UI_GOLD, 0.45f * frac));
            }
        }
    }

    DrawEllipse(static_cast<int>(b.pos.x + 3.0f), static_cast<int>(b.pos.y + r * 0.68f),
                r * 0.98f, r * 0.46f, ColorAlpha(Palette::INK, 0.30f));

    if (isSuper || b.powerGlow > 0.05f || isGiant) {
        Color halo = isSuper ? Color{255, 118, 32, 255}
                             : (isGiant ? Color{196, 118, 255, 255} : Palette::UI_GOLD);
        UIHelper::DrawComicStarburst(b.pos, r * 0.95f, r * (isSuper ? 1.85f : (1.42f + b.powerGlow * 0.45f)),
                                     isSuper ? 10 : 8, visualTime_ * (isSuper ? 260.0f : 180.0f),
                                     ColorAlpha(halo, isSuper ? 0.75f : (isGiant ? 0.48f : b.powerGlow * 0.7f)),
                                     ColorAlpha(Palette::UI_GOLD, 0.45f));
    }

    // Dynamic velocity-aligned Squash-and-Stretch when kicked hard!
    float speed = std::sqrt(b.vel.x * b.vel.x + b.vel.y * b.vel.y);
    float stretch = std::clamp((speed - 340.0f) / 1800.0f, 0.0f, 0.24f);
    float angDeg = (speed > 20.0f) ? (std::atan2(b.vel.y, b.vel.x) * RAD2DEG) : 0.0f;

    rlPushMatrix();
    rlTranslatef(b.pos.x, b.pos.y, 0.0f);
    if (stretch > 0.01f) {
        rlRotatef(angDeg, 0.0f, 0.0f, 1.0f);
        rlScalef(1.0f + stretch, 1.0f - stretch * 0.65f, 1.0f);
        rlRotatef(-angDeg, 0.0f, 0.0f, 1.0f);
    }

    DrawCircleV({0.0f, 0.0f}, r + 2.6f, Palette::INK);
    DrawCircleV({0.0f, 0.0f}, r, isSuper ? Color{255, 246, 206, 255} : WHITE);

    DrawPoly({0.0f, 0.0f}, 5, r * 0.42f, b.spinAngle, {42, 46, 56, 255});
    for (int i = 0; i < 5; ++i) {
        float ang = (b.spinAngle + i * 72.0f) * DEG2RAD;
        Vector2 p{std::cos(ang) * r * 0.78f, std::sin(ang) * r * 0.78f};
        DrawCircleV(p, r * 0.24f, {42, 46, 56, 255});
    }
    DrawCircleV({-r * 0.30f, -r * 0.33f}, r * 0.25f, ColorAlpha(WHITE, 0.65f));
    rlPopMatrix();
}

void BolaScene::DrawPlayers() const {
    std::array<int, 2> order = {0, 1};
    if (sim_.GetPlayer(PlayerId::Tupi).pos.y > sim_.GetPlayer(PlayerId::Rara).pos.y) {
        order = {1, 0};
    }

    const auto& ball = sim_.GetBall();

    for (int idx : order) {
        PlayerId pid = static_cast<PlayerId>(idx);
        const auto& p = sim_.GetPlayer(pid);
        Color teamCol = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        // Super Shot Ready glowing gold foot aura!
        if (p.superMeter >= 100.0f) {
            float pulse = 1.0f + 0.12f * std::sin(visualTime_ * 10.0f);
            DrawRing({p.pos.x, p.pos.y + 4.0f}, 24.0f * pulse, 29.0f * pulse, 0.0f, 360.0f, 24,
                     ColorAlpha(Palette::UI_GOLD, 0.80f));
        }

        // Magnet Bola animated magnetic pull rings & dotted attract beam!
        if (p.magnetTimer > 0.0f) {
            float mPulse = std::fmod(visualTime_ * 1.8f, 1.0f);
            float mr = 54.0f * (1.0f - mPulse * 0.55f);
            DrawRing({p.pos.x, p.pos.y + 2.0f}, mr - 2.0f, mr, 0.0f, 360.0f, 24,
                     ColorAlpha({255, 112, 168, 255}, (1.0f - mPulse) * 0.78f));
            float dx = ball.pos.x - p.pos.x;
            float dy = ball.pos.y - p.pos.y;
            float dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 245.0f && dist > 20.0f) {
                for (int d = 1; d <= 5; ++d) {
                    float f = static_cast<float>(d) / 6.0f;
                    Vector2 dp{p.pos.x + dx * f, p.pos.y + dy * f};
                    DrawCircleV(dp, 3.2f, ColorAlpha({255, 148, 206, 255}, 0.72f));
                }
            }
        }

        if (p.turboTimer > 0.0f) {
            UIHelper::DrawComicStarburst({p.pos.x, p.pos.y + 4.0f}, 24.0f, 34.0f, 8, visualTime_ * 140.0f,
                                         ColorAlpha(Palette::UI_GOLD, 0.55f), ColorAlpha(teamCol, 0.35f));
        }

        DrawEllipse(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 8.0f),
                    24.0f, 10.5f, ColorAlpha(Palette::INK, 0.28f));
        DrawEllipseLines(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 4.0f),
                         24.0f, 11.0f, ColorAlpha(teamCol, 0.78f));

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

        // Status callout tag cleanly above head
        if (p.freezeTimer > 0.0f) {
            Rectangle iceBox{p.pos.x - 28.0f, p.pos.y - 44.0f, 56.0f, 60.0f};
            DrawRectangleRounded(iceBox, 0.18f, 6, ColorAlpha({120, 226, 255, 255}, 0.52f));
            DrawLineEx({iceBox.x + 8.0f, iceBox.y + 12.0f}, {iceBox.x + 22.0f, iceBox.y + 4.0f}, 3.5f, ColorAlpha(WHITE, 0.75f));
            DrawLineEx({iceBox.x + 12.0f, iceBox.y + 24.0f}, {iceBox.x + 32.0f, iceBox.y + 8.0f}, 2.2f, ColorAlpha(WHITE, 0.65f));
            DrawRectangleRoundedLinesEx(iceBox, 0.18f, 6, 3.0f, {212, 248, 255, 255});
            UIHelper::DrawCenteredOutlinedText("BEKU!", static_cast<int>(p.pos.x),
                                               static_cast<int>(p.pos.y - 78.0f), 14, {146, 236, 255, 255}, Palette::INK, 1);
        } else if (p.magnetTimer > 0.0f) {
            UIHelper::DrawCenteredOutlinedText("MAGNET!", static_cast<int>(p.pos.x),
                                               static_cast<int>(p.pos.y - 78.0f), 13, {255, 138, 194, 255}, Palette::INK, 1);
        } else if (p.turboTimer > 0.0f) {
            UIHelper::DrawCenteredOutlinedText("TURBO!", static_cast<int>(p.pos.x),
                                               static_cast<int>(p.pos.y - 78.0f), 13, Palette::UI_GOLD, Palette::INK, 1);
        }
    }
}

void BolaScene::DrawHUD(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, 88, Color{30, 34, 44, 244});
    DrawLineEx({0.0f, 88.0f}, {static_cast<float>(SCREEN_WIDTH), 88.0f}, 2.8f, Palette::INK);

    auto drawPlayerMiniHud = [&](PlayerId pid, bool alignRight) {
        const auto& p = sim_.GetPlayer(pid);
        bool isTupi = (pid == PlayerId::Tupi);
        Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float panelX = alignRight ? (SCREEN_WIDTH - 318.0f) : 14.0f;
        Rectangle box{panelX, 6.0f, 304.0f, 76.0f};
        bool superReady = (p.superMeter >= 100.0f);
        UIHelper::DrawPanel(box, superReady ? Color{68, 50, 18, 242} : Color{36, 40, 52, 236},
                            superReady ? Palette::UI_GOLD : accent, 0.18f, superReady ? 2.6f : 2.0f);

        Vector2 portPos{alignRight ? (box.x + box.width - 34.0f) : (box.x + 34.0f), box.y + 38.0f};
        CharacterRenderer::DrawPortrait(pid, portPos, 23.0f);

        float barX = alignRight ? (box.x + 12.0f) : (box.x + 68.0f);
        float barW = 224.0f;
        const char* name = isTupi ? "P1 TUPI" : "P2 RARA";
        if (!alignRight) {
            UIHelper::DrawOutlinedText(name, static_cast<int>(barX), static_cast<int>(box.y + 6.0f), 16, accent, Palette::INK, 1);
        } else {
            int nw = UIHelper::MeasureTextSmooth(name, 16);
            UIHelper::DrawOutlinedText(name, static_cast<int>(barX + barW - nw), static_cast<int>(box.y + 6.0f), 16, accent, Palette::INK, 1);
        }

        // Dash cooldown mini bar
        float dFrac = 1.0f - (p.dashCooldown / DASH_COOLDOWN);
        UIHelper::DrawProgressBar({barX, box.y + 27.0f, barW, 17.0f}, dFrac,
                                  (dFrac >= 0.99f) ? Palette::UI_GREEN : (isTupi ? Palette::TUPI_ACCENT : Palette::RARA_ACCENT),
                                  {24, 30, 42, 235}, WHITE, (dFrac >= 0.99f) ? "DASH SIAP!" : "Dash...");

        // Super Shot Ulti bar (0..100%)
        char supBuf[32];
        if (superReady) {
            std::snprintf(supBuf, sizeof(supBuf), "MEGA TENDANGAN SIAP!");
        } else {
            std::snprintf(supBuf, sizeof(supBuf), "SUPER SHOT %d%%", static_cast<int>(p.superMeter));
        }
        UIHelper::DrawProgressBar({barX, box.y + 49.0f, barW, 19.0f}, p.superMeter / 100.0f,
                                  superReady ? Palette::UI_GOLD : accent,
                                  {22, 24, 34, 240}, superReady ? WHITE : Palette::UI_GOLD, supBuf);
    };

    drawPlayerMiniHud(PlayerId::Tupi, false);
    drawPlayerMiniHud(PlayerId::Rara, true);

    // Clickable "< Ganti Cabang" pill cleanly tucked between Tupi HUD & Center Scoreboard
    Rectangle sportBackBtn{326.0f, 26.0f, 126.0f, 36.0f};
    UIHelper::DrawGlossyRect(sportBackBtn,
                             input.IsMouseHovered(sportBackBtn) ? Color{210, 132, 74, 255} : Color{162, 102, 58, 255},
                             {108, 66, 34, 255}, {246, 210, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Cabang", static_cast<int>(sportBackBtn.x + sportBackBtn.width * 0.5f),
                                       static_cast<int>(sportBackBtn.y + 9.0f), 14, WHITE, Palette::INK, 1);

    // Center Stadium LED-Wood Scoreboard Banner
    Rectangle scoreBoard{SCREEN_WIDTH * 0.5f - 172.0f, 6.0f, 344.0f, 76.0f};
    UIHelper::DrawWoodBanner(scoreBoard, 0.26f);
    // Crisp dark LED inset screen inside wooden scoreboard frame
    Rectangle ledInset{scoreBoard.x + 14.0f, scoreBoard.y + 8.0f, scoreBoard.width - 28.0f, scoreBoard.height - 16.0f};
    DrawRectangleRounded(ledInset, 0.22f, 6, {22, 28, 38, 238});
    DrawRectangleRoundedLinesEx(ledInset, 0.22f, 6, 1.8f, ColorAlpha(Palette::UI_GOLD, 0.72f));

    char s1[12], s2[12], clockBuf[24];
    std::snprintf(s1, sizeof(s1), "%d", sim_.GetScore(PlayerId::Tupi));
    std::snprintf(s2, sizeof(s2), "%d", sim_.GetScore(PlayerId::Rara));
    UIHelper::DrawCenteredOutlinedText(s1, SCREEN_WIDTH / 2 - 110, 17, 42, Palette::TUPI_PRIMARY, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText(s2, SCREEN_WIDTH / 2 + 110, 17, 42, Palette::RARA_PRIMARY, Palette::INK, 2);

    if (sim_.IsGoldenGoal()) {
        UIHelper::DrawCenteredOutlinedText("GOLDEN GOAL!", SCREEN_WIDTH / 2, 26, 18, Palette::UI_GOLD, Palette::INK, 2);
    } else {
        int secs = static_cast<int>(std::ceil(sim_.GetTimeRemaining()));
        std::snprintf(clockBuf, sizeof(clockBuf), "%02d:%02d", secs / 60, secs % 60);
        UIHelper::DrawCenteredOutlinedText(clockBuf, SCREEN_WIDTH / 2, 16, 28, WHITE, Palette::INK, 2);
        UIHelper::DrawCenteredText("Target: 5 Gol", SCREEN_WIDTH / 2, 50, 12, Palette::UI_GOLD);
    }

    // Bottom footer controls bar (Pure 2P Couch)
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, Color{26, 30, 38, 244});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 44)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 44)}, 2.0f, Palette::INK);
    const auto& in1 = input.GetState(PlayerId::Tupi);
    const auto& in2 = input.GetState(PlayerId::Rara);
    std::string h1 = in1.gamepadConnected
        ? ("P1 " + in1.controllerTag + ": Gerak 8 Arah | [X]: Tendang/Super | [Kotak]: Dash")
        : "P1 [KB]: WASD Gerak | F: Tendang / Super Shot | G: Sprint Dash";
    std::string h2 = in2.gamepadConnected
        ? ("P2 " + in2.controllerTag + ": Gerak 8 Arah | [X]: Tendang/Super | [Kotak]: Dash")
        : "P2 [KB]: Panah Gerak | K: Tendang / Super Shot | L: Sprint Dash";
    UIHelper::DrawTextSmooth(h1.c_str(), 22, SCREEN_HEIGHT - 36, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 22 - w2, SCREEN_HEIGHT - 36, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Tupi jaga gawang KIRI  |  Rara jaga gawang KANAN  |  2P COUCH | Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 17, 12, Palette::UI_MUTED);
}

void BolaScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 68.0f, 660.0f, 588.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 114.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 114.0f}, 1.25f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow(tupiWon ? "TUPI MENANG BOLA TAMAN!" : "RARA MENANG BOLA TAMAN!",
                                     SCREEN_WIDTH / 2, 92, 30, Palette::UI_GOLD);
    char scoreSub[64];
    std::snprintf(scoreSub, sizeof(scoreSub), "Skor Akhir: Tupi %d - %d Rara",
                  sim_.GetScore(PlayerId::Tupi), sim_.GetScore(PlayerId::Rara));
    UIHelper::DrawCenteredText(scoreSub, SCREEN_WIDTH / 2, 136, 19, winColor);

    CharacterVisualState winVS;
    winVS.pos = {SCREEN_WIDTH * 0.5f, 252.0f};
    winVS.facing = {0.0f, 1.0f};
    winVS.walkPhase = visualTime_;
    winVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 18.0f;
    winVS.emoteTimer = 1.0f;
    winVS.scale = 1.32f;
    winVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(sim_.GetWinner(), winVS);

    char tK[32], rK[32];
    std::snprintf(tK, sizeof(tK), "%d (%d Super)", sim_.GetPlayer(PlayerId::Tupi).kicks, sim_.GetPlayer(PlayerId::Tupi).superShotsUsed);
    std::snprintf(rK, sizeof(rK), "%d (%d Super)", sim_.GetPlayer(PlayerId::Rara).kicks, sim_.GetPlayer(PlayerId::Rara).superShotsUsed);
    UIHelper::DrawStatPill({modal.x + 34.0f, 294.0f, 286.0f, 46.0f}, "TENDANGAN TUPI", tK, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + modal.width - 320.0f, 294.0f, 286.0f, 46.0f}, "TENDANGAN RARA", rK, Palette::RARA_PRIMARY);

    // Persistent 2P Rivalry Scoreboard + Shared Bintang Taman Reward Pill!
    const auto& save = SaveManager::Get();
    char rivalBuf[64], starBuf[64];
    std::snprintf(rivalBuf, sizeof(rivalBuf), "TUPI %d  -  %d RARA",
                  save.stats.bolaTupiWins, save.stats.bolaRaraWins);
    std::snprintf(starBuf, sizeof(starBuf), "+15 BINTANG! (Total: %d)", save.playgroundStars);
    UIHelper::DrawStatPill({modal.x + 34.0f, 352.0f, 304.0f, 48.0f}, "RIVALITAS BOLA TAMAN", rivalBuf, winColor);
    UIHelper::DrawStatPill({modal.x + 350.0f, 352.0f, 276.0f, 48.0f}, "HADIAH BINTANG TAMAN", starBuf, Palette::UI_GOLD);

    const char* opts[3] = {"Main Lagi (Rematch)", "Pilih Olahraga Lain", "Kembali ke Playground"};
    const Color accents[3] = {Palette::UI_GREEN, {66, 178, 248, 255}, winColor};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 110.0f, 442.0f + i * 58.0f, modal.width - 220.0f, 48.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, accents[i], visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 24.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
