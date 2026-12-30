#include "scenes/SportScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace {

constexpr float kPi = 3.14159265358979323846f;

void DrawQuadFilled(Vector2 tl, Vector2 tr, Vector2 br, Vector2 bl, Color col) {
    DrawTriangle(tl, bl, br, col);
    DrawTriangle(tl, br, tr, col);
}

void DrawOlympicRings(Vector2 center, float radius, float thickness) {
    const Color colors[5] = {
        {32, 138, 232, 255},
        {42, 46, 56, 255},
        {236, 62, 74, 255},
        {248, 198, 42, 255},
        {58, 188, 92, 255}
    };
    const float dx = radius * 2.25f;
    const float dy = radius * 0.95f;
    const Vector2 offsets[5] = {
        {-dx, -dy * 0.35f},
        {0.0f, -dy * 0.35f},
        {dx, -dy * 0.35f},
        {-dx * 0.5f, dy * 0.65f},
        {dx * 0.5f, dy * 0.65f}
    };
    for (int i = 0; i < 5; ++i) {
        Vector2 p{center.x + offsets[i].x, center.y + offsets[i].y};
        DrawRing(p, radius - thickness, radius, 0.0f, 360.0f, 24, colors[i]);
    }
}

void DrawCartoonRacket(Vector2 handPos, float angleDeg, Color frameColor, bool smashGlow) {
    float rad = angleDeg * DEG2RAD;
    float cs = std::cos(rad);
    float sn = std::sin(rad);
    Vector2 handleEnd{handPos.x + cs * 18.0f, handPos.y + sn * 18.0f};
    Vector2 headCenter{handPos.x + cs * 34.0f, handPos.y + sn * 34.0f};

    if (smashGlow) {
        DrawCircleGradient(static_cast<int>(headCenter.x), static_cast<int>(headCenter.y), 30.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.62f), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }

    // Grip & shaft
    DrawLineEx(handPos, handleEnd, 6.0f, Palette::INK);
    DrawLineEx(handPos, handleEnd, 3.5f, {245, 245, 250, 255});

    // Racket head hoop & strings
    DrawCircleV(headCenter, 17.5f, Palette::INK);
    DrawCircleV(headCenter, 15.0f, frameColor);
    DrawCircleV(headCenter, 11.5f, ColorAlpha({246, 252, 255, 255}, 0.85f));
    for (int i = -1; i <= 1; ++i) {
        float off = static_cast<float>(i) * 4.5f;
        DrawLineEx({headCenter.x - 9.0f, headCenter.y + off}, {headCenter.x + 9.0f, headCenter.y + off},
                   1.2f, ColorAlpha(Palette::INK, 0.35f));
        DrawLineEx({headCenter.x + off, headCenter.y - 9.0f}, {headCenter.x + off, headCenter.y + 9.0f},
                   1.2f, ColorAlpha(Palette::INK, 0.35f));
    }
}

void DrawBowlingPinCartoon(Vector2 pos, float scale, float fallAngleDeg) {
    // Ground contact shadow
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * scale),
                11.0f * scale, 4.5f * scale, ColorAlpha(Palette::INK, 0.25f));

    float rad = fallAngleDeg * DEG2RAD;
    float cs = std::cos(rad);
    float sn = std::sin(rad);
    auto rot = [&](float lx, float ly) -> Vector2 {
        return {pos.x + (lx * cs - ly * sn) * scale, pos.y + (lx * sn + ly * cs) * scale};
    };

    // Pin body built from layered smooth circles along its tilted spine (100% crisp MSAA!)
    Vector2 base = rot(0.0f, -6.0f);
    Vector2 belly = rot(0.0f, -15.0f);
    Vector2 head = rot(0.0f, -34.0f);

    // Ink silhouette
    DrawCircleV(base, 8.6f * scale, Palette::INK);
    DrawCircleV(belly, 9.8f * scale, Palette::INK);
    DrawLineEx(belly, head, 10.6f * scale, Palette::INK);
    DrawCircleV(head, 6.2f * scale, Palette::INK);

    // Glossy ivory pin body
    const Color ivory{252, 250, 244, 255};
    const Color shade{226, 224, 218, 255};
    DrawCircleV(base, 6.8f * scale, shade);
    DrawCircleV(belly, 7.8f * scale, ivory);
    DrawLineEx(belly, head, 7.2f * scale, ivory);
    DrawCircleV(head, 4.4f * scale, ivory);

    // Iconic red neck rings
    Vector2 s1L = rot(-4.6f, -24.0f);
    Vector2 s1R = rot(4.6f, -24.0f);
    Vector2 s2L = rot(-4.2f, -27.5f);
    Vector2 s2R = rot(4.2f, -27.5f);
    DrawLineEx(s1L, s1R, 2.4f * scale, {236, 48, 58, 255});
    DrawLineEx(s2L, s2R, 2.0f * scale, {236, 48, 58, 255});

    // Specular highlight
    Vector2 hi = rot(-2.8f, -16.0f);
    DrawCircleV(hi, 2.2f * scale, WHITE);
}

void DrawOlympicTarget(Vector2 center, float radius) {
    // Wooden tripod stand behind target
    DrawLineEx({center.x, center.y}, {center.x - radius * 0.65f, center.y + radius * 1.38f}, 10.0f, Palette::INK);
    DrawLineEx({center.x, center.y}, {center.x - radius * 0.65f, center.y + radius * 1.38f}, 6.0f, Palette::WOOD_LIGHT);
    DrawLineEx({center.x, center.y}, {center.x + radius * 0.65f, center.y + radius * 1.38f}, 10.0f, Palette::INK);
    DrawLineEx({center.x, center.y}, {center.x + radius * 0.65f, center.y + radius * 1.38f}, 6.0f, Palette::WOOD_LIGHT);
    DrawLineEx({center.x, center.y - radius * 1.08f}, {center.x, center.y + radius * 1.25f}, 10.0f, Palette::INK);
    DrawLineEx({center.x, center.y - radius * 1.08f}, {center.x, center.y + radius * 1.25f}, 6.0f, Palette::WOOD_DARK);

    // Straw bale backing
    DrawCircleV({center.x + 4.0f, center.y + 6.0f}, radius * 1.09f, ColorAlpha(Palette::INK, 0.25f));
    DrawCircleV(center, radius * 1.07f, Palette::INK);
    DrawCircleV(center, radius * 1.03f, {226, 188, 108, 255});

    // 5 Olympic concentric rings matching EvaluateTargetScore thresholds (0.80, 0.63, 0.47, 0.31, 0.16)
    struct RingDef {
        float frac;
        Color fill;
    };
    const RingDef rings[5] = {
        {1.00f, {248, 250, 254, 255}}, // 2 pts (White)
        {0.79f, {52, 60, 74, 255}},    // 4 pts (Dark Slate)
        {0.59f, {56, 178, 246, 255}},  // 6 pts (Sky Blue)
        {0.39f, {240, 68, 76, 255}},   // 8 pts (Crimson Red)
        {0.20f, {255, 214, 48, 255}}   // 10 pts (Gold Bullseye)
    };
    for (int i = 0; i < 5; ++i) {
        DrawCircleV(center, radius * rings[i].frac, rings[i].fill);
        DrawCircleLinesV(center, radius * rings[i].frac, ColorAlpha(Palette::INK, 0.45f));
    }
    // Pinpoint bullseye cross
    DrawCircleV(center, 3.0f, {218, 128, 16, 255});
}

void DrawStuckArrow(Vector2 tip, Color fletchColor) {
    Vector2 tail{tip.x + 18.0f, tip.y - 24.0f};
    DrawLineEx({tip.x + 2.0f, tip.y + 3.0f}, {tail.x + 2.0f, tail.y + 3.0f}, 3.0f, ColorAlpha(Palette::INK, 0.3f));
    DrawLineEx(tip, tail, 4.8f, Palette::INK);
    DrawLineEx(tip, tail, 2.6f, {226, 186, 128, 255});
    // Feathers
    DrawTriangle(tail, {tail.x + 7.0f, tail.y - 4.0f}, {tail.x + 2.0f, tail.y + 5.0f}, fletchColor);
    DrawTriangle(tail, {tail.x - 5.0f, tail.y - 6.0f}, {tail.x + 2.0f, tail.y + 5.0f}, WHITE);
    DrawCircleV(tip, 3.2f, Palette::INK);
}

} // namespace

SportScene::SportScene() {
    Reset();
}

void SportScene::OnEnter(SceneManager& manager) {
    const auto& st = manager.GetStats();
    statTupiWins_ = st.sportTupiWins + st.bolaTupiWins;
    statRaraWins_ = st.sportRaraWins + st.bolaRaraWins;
    Reset();
}

void SportScene::Reset() {
    phase_ = SportPhase::Lobby;
    lobbyHoverIdx_ = static_cast<int>(selectedSport_);
    matchOverSelection_ = 0;
    tennis_.Reset();
    bowling_.Reset();
    archery_.Reset();
    particles_.Clear();
    inputGuard_ = 0.25f;
    bannerTimer_ = 0.0f;
    activeBanner_.clear();
    screenShake_ = 0.0f;
    matchSlowMoTimer_ = 0.0f;
    pendingMatchOver_ = false;
    bowlingStrikeStreak_ = {0, 0};
    matchWinner_ = -1;
    resultRecorded_ = false;
}

void SportScene::QuickStartSport(sport::SportEventType eventType, bool demoShowcase) {
    selectedSport_ = eventType;
    lobbyHoverIdx_ = static_cast<int>(eventType);
    StartSelectedSport(eventType);
    if (demoShowcase) {
        if (eventType == sport::SportEventType::Tennis) {
            tennis_.SetupDemoShowcase();
            activeBanner_ = "SMASH KILAT!!";
            activeBannerColor_ = Palette::UI_GOLD;
            bannerTimer_ = 1.4f;
        } else if (eventType == sport::SportEventType::Bowling) {
            bowling_.SetupDemoShowcase();
        } else if (eventType == sport::SportEventType::Archery) {
            archery_.SetupDemoShowcase();
        }
    }
}

sport::SportCommand SportScene::BuildCommand(const PlayerInputState& st) const {
    sport::SportCommand cmd;
    cmd.moveX = st.move.x;
    cmd.moveY = st.move.y;
    cmd.action1Pressed = st.action1Pressed;
    cmd.action1Down = st.action1Down;
    cmd.action2Pressed = st.action2Pressed;
    return cmd;
}

void SportScene::StartSelectedSport(sport::SportEventType eventType) {
    selectedSport_ = eventType;
    phase_ = SportPhase::Playing;
    matchWinner_ = -1;
    resultRecorded_ = false;
    matchSlowMoTimer_ = 0.0f;
    pendingMatchOver_ = false;
    bowlingStrikeStreak_ = {0, 0};
    matchOverSelection_ = 0;
    particles_.Clear();
    bannerTimer_ = 0.0f;
    activeBanner_.clear();
    inputGuard_ = 0.25f;

    if (eventType == sport::SportEventType::Tennis) {
        tennis_.Reset();
    } else if (eventType == sport::SportEventType::Bowling) {
        bowling_.Reset();
    } else {
        archery_.Reset();
    }
}

void SportScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    particles_.Update(dt);

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
    }
    if (bannerTimer_ > 0.0f) {
        bannerTimer_ = std::max(0.0f, bannerTimer_ - dt);
    }
    if (screenShake_ > 0.0f) {
        screenShake_ = std::max(0.0f, screenShake_ - dt * 24.0f);
    }

    if (phase_ == SportPhase::Lobby) {
        UpdateLobby(dt, input, manager);
    } else if (phase_ == SportPhase::Playing) {
        UpdatePlaying(dt, input, manager);
    } else {
        UpdateMatchOver(dt, input, manager);
    }
}

void SportScene::UpdateLobby(float dt, const InputManager& input, SceneManager& manager) {
    (void)dt;
    if (inputGuard_ > 0.0f) return;

    Rectangle backBtn{22.0f, 16.0f, 156.0f, 40.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    constexpr int kSportCardCount = 4;
    int prev = lobbyHoverIdx_;
    if (input.IsAnyLeftPressed()) {
        lobbyHoverIdx_ = (lobbyHoverIdx_ + kSportCardCount - 1) % kSportCardCount;
    }
    if (input.IsAnyRightPressed()) {
        lobbyHoverIdx_ = (lobbyHoverIdx_ + 1) % kSportCardCount;
    }

    // 4 balanced Wii-Sports card rectangles matching DrawLobby()
    const float cardW = 282.0f;
    const float cardH = 358.0f;
    const float gap = 20.0f;
    const float startX = SCREEN_WIDTH * 0.5f - (cardW * 4.0f + gap * 3.0f) * 0.5f;
    const float startY = 166.0f;

    bool clickedCard = false;
    for (int i = 0; i < kSportCardCount; ++i) {
        Rectangle r{startX + static_cast<float>(i) * (cardW + gap), startY, cardW, cardH};
        if (input.IsMouseMoved() && input.IsMouseHovered(r)) {
            lobbyHoverIdx_ = i;
        }
        if (input.IsMouseClicked(r)) {
            lobbyHoverIdx_ = i;
            clickedCard = true;
        }
    }

    if (lobbyHoverIdx_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyConfirmPressed() || clickedCard) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        if (lobbyHoverIdx_ == 3) {
            manager.RequestSceneChange(SceneType::BolaTaman);
        } else {
            StartSelectedSport(static_cast<sport::SportEventType>(lobbyHoverIdx_));
        }
    }
}

void SportScene::ProcessSportEvents(const std::vector<sport::SportEvent>& events, SceneManager& manager) {
    for (const auto& ev : events) {
        Color pCol = (ev.player == 0) ? Palette::TUPI_PRIMARY : (ev.player == 1 ? Palette::RARA_PRIMARY : Palette::UI_GOLD);
        Vector2 burstPos{SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT * 0.45f};
        if (selectedSport_ == sport::SportEventType::Tennis) {
            burstPos = ProjectTennisCourt(ev.x, ev.y);
        } else if (selectedSport_ == sport::SportEventType::Bowling && ev.player >= 0) {
            burstPos = ProjectBowlingLane(ev.player, ev.x, ev.y);
        } else if (selectedSport_ == sport::SportEventType::Archery && ev.player >= 0) {
            burstPos = ProjectArcheryTarget(ev.player, ev.x, ev.y);
        }

        switch (ev.type) {
            case sport::SportSfxEvent::Hit:
                AudioManager::PlaySfx(SfxType::BallKick);
                particles_.EmitBurst(burstPos, pCol, 10, 45.0f, 150.0f, 3.0f, 6.0f, 0.35f, ParticleShape::Star);
                break;
            case sport::SportSfxEvent::Smash:
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                screenShake_ = 7.5f;
                activeBanner_ = ev.callout;
                activeBannerColor_ = Palette::UI_GOLD;
                bannerTimer_ = 1.15f;
                particles_.EmitBurst(burstPos, Palette::UI_GOLD, 26, 85.0f, 275.0f, 4.0f, 8.8f, 0.48f, ParticleShape::Star);
                particles_.EmitRing(burstPos, Palette::UI_GOLD, 12.0f, 76.0f, 0.34f);
                particles_.EmitRing(burstPos, pCol, 8.0f, 54.0f, 0.26f);
                break;
            case sport::SportSfxEvent::Bounce:
                AudioManager::PlaySfx(SfxType::SpringBounce);
                particles_.EmitDust(burstPos, {255, 250, 225, 190}, 4);
                break;
            case sport::SportSfxEvent::Score:
                AudioManager::PlaySfx(SfxType::GoalWhistle);
                activeBanner_ = ev.callout;
                activeBannerColor_ = pCol;
                bannerTimer_ = 1.30f;
                particles_.EmitBurst(burstPos, pCol, 18, 60.0f, 200.0f, 3.5f, 7.5f, 0.55f, ParticleShape::Star);
                break;
            case sport::SportSfxEvent::Throw:
                AudioManager::PlaySfx(SfxType::PlayerDash);
                break;
            case sport::SportSfxEvent::PinHit:
                AudioManager::PlaySfx(SfxType::FightHitLight);
                particles_.EmitBurst(burstPos, WHITE, 8, 40.0f, 140.0f, 2.8f, 5.5f, 0.35f, ParticleShape::Circle);
                break;
            case sport::SportSfxEvent::Strike: {
                AudioManager::PlaySfx(SfxType::LevelClear);
                screenShake_ = 8.5f;
                int streak = 1;
                if (ev.player == 0 || ev.player == 1) {
                    bowlingStrikeStreak_[ev.player]++;
                    streak = bowlingStrikeStreak_[ev.player];
                }
                particles_.EmitBurst(burstPos, Palette::UI_GOLD, 28 + streak * 6, 70.0f, 250.0f, 4.5f, 9.5f, 0.68f, ParticleShape::Star);
                particles_.EmitRing(burstPos, pCol, 12.0f, 74.0f, 0.38f);
                if (streak >= 2) {
                    particles_.EmitBurst(burstPos, {255, 118, 34, 255}, 18, 80.0f, 260.0f, 4.0f, 8.5f, 0.62f, ParticleShape::Circle);
                    char sb[48];
                    std::snprintf(sb, sizeof(sb), streak >= 3 ? "TURKEY STRIKE x%d!!" : "STRIKE BERANTAI x%d!!", streak);
                    activeBanner_ = sb;
                    activeBannerColor_ = Palette::UI_GOLD;
                    bannerTimer_ = 1.6f;
                }
                break;
            }
            case sport::SportSfxEvent::Spare:
                if (ev.player == 0 || ev.player == 1) bowlingStrikeStreak_[ev.player] = 0;
                AudioManager::PlaySfx(SfxType::KeyChime);
                particles_.EmitBurst(burstPos, Palette::UI_GREEN, 20, 60.0f, 200.0f, 4.0f, 8.0f, 0.55f, ParticleShape::Star);
                break;
            case sport::SportSfxEvent::Gutter:
                if (ev.player == 0 || ev.player == 1) bowlingStrikeStreak_[ev.player] = 0;
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                break;
            case sport::SportSfxEvent::BowDraw:
                AudioManager::PlaySfx(SfxType::UiMove);
                break;
            case sport::SportSfxEvent::ArrowRelease:
                AudioManager::PlaySfx(SfxType::PlayerDash);
                break;
            case sport::SportSfxEvent::Bullseye:
                AudioManager::PlaySfx(SfxType::LevelClear);
                screenShake_ = 6.5f;
                activeBanner_ = "BULLSEYE CRITICAL +10!!";
                activeBannerColor_ = Palette::UI_GOLD;
                bannerTimer_ = 1.45f;
                particles_.EmitBurst(burstPos, Palette::UI_GOLD, 30, 75.0f, 250.0f, 4.5f, 9.5f, 0.65f, ParticleShape::Star);
                particles_.EmitRing(burstPos, Palette::UI_GOLD, 10.0f, 84.0f, 0.40f);
                break;
            case sport::SportSfxEvent::MatchWin:
                AudioManager::PlaySfx(SfxType::MatchVictory);
                matchWinner_ = ev.player;
                matchSlowMoTimer_ = 0.72f;
                pendingMatchOver_ = true;
                matchOverSelection_ = 0;
                inputGuard_ = 0.45f;
                if (!resultRecorded_) {
                    resultRecorded_ = true;
                    if (matchWinner_ == 0) {
                        manager.RecordSportWin(PlayerId::Tupi);
                    } else if (matchWinner_ == 1) {
                        manager.RecordSportWin(PlayerId::Rara);
                    } else {
                        SaveManager::AddPlaygroundStars(10);
                    }
                    const auto& st = manager.GetStats();
                    statTupiWins_ = st.sportTupiWins + st.bolaTupiWins;
                    statRaraWins_ = st.sportRaraWins + st.bolaRaraWins;
                }
                particles_.EmitBurst({SCREEN_WIDTH * 0.5f, 240.0f}, Palette::UI_GOLD, 42, 90.0f, 320.0f, 5.0f, 10.0f, 0.9f, ParticleShape::Star);
                break;
            default:
                break;
        }
    }
}

void SportScene::UpdatePlaying(float dt, const InputManager& input, SceneManager& manager) {
    // Dramatic Match-Point Slow-Mo finish before MatchOver modal opens!
    if (pendingMatchOver_) {
        matchSlowMoTimer_ = std::max(0.0f, matchSlowMoTimer_ - dt);
        if (matchSlowMoTimer_ <= 0.0f) {
            pendingMatchOver_ = false;
            phase_ = SportPhase::MatchOver;
        }
        return;
    }

    // Top-left clickable "Ganti Cabang" pill to return cleanly to the Sports Hall lobby
    Rectangle lobbyBtn{18.0f, 14.0f, 166.0f, 36.0f};
    if (inputGuard_ <= 0.0f && input.IsMouseClicked(lobbyBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        phase_ = SportPhase::Lobby;
        inputGuard_ = 0.25f;
        return;
    }

    sport::SportCommand c1 = BuildCommand(input.GetState(PlayerId::Tupi));
    sport::SportCommand c2 = BuildCommand(input.GetState(PlayerId::Rara));

    std::vector<sport::SportEvent> events;
    if (selectedSport_ == sport::SportEventType::Tennis) {
        tennis_.Step(dt, c1, c2, events);
    } else if (selectedSport_ == sport::SportEventType::Bowling) {
        bowling_.Step(dt, c1, c2, events);
    } else {
        archery_.Step(dt, c1, c2, events);
    }

    ProcessSportEvents(events, manager);
}

void SportScene::UpdateMatchOver(float dt, const InputManager& input, SceneManager& manager) {
    (void)dt;
    if (inputGuard_ > 0.0f) return;

    int prev = matchOverSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        matchOverSelection_ = (matchOverSelection_ + 2) % 3;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        matchOverSelection_ = (matchOverSelection_ + 1) % 3;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 310.0f, 88.0f, 620.0f, 544.0f};
    const Rectangle btns[3] = {
        {modal.x + 84.0f, modal.y + 332.0f, modal.width - 168.0f, 50.0f},
        {modal.x + 84.0f, modal.y + 394.0f, modal.width - 168.0f, 50.0f},
        {modal.x + 84.0f, modal.y + 456.0f, modal.width - 168.0f, 50.0f}
    };

    bool clicked = false;
    for (int i = 0; i < 3; ++i) {
        if (input.IsMouseMoved() && input.IsMouseHovered(btns[i])) {
            matchOverSelection_ = i;
        }
        if (input.IsMouseClicked(btns[i])) {
            matchOverSelection_ = i;
            clicked = true;
        }
    }

    if (matchOverSelection_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        phase_ = SportPhase::Lobby;
        inputGuard_ = 0.25f;
        return;
    }

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (matchOverSelection_ == 0) {
            StartSelectedSport(selectedSport_);
        } else if (matchOverSelection_ == 1) {
            phase_ = SportPhase::Lobby;
            inputGuard_ = 0.25f;
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    }
}

// ============================================================================
// PROJECTION HELPERS
// ============================================================================
Vector2 SportScene::ProjectTennisCourt(float nx, float ny) const {
    // 2.5D Wii Tennis perspective trapezoid: top sideline is slightly narrower than bottom baseline
    float topLeft = 178.0f;
    float topRight = 1102.0f;
    float botLeft = 94.0f;
    float botRight = 1186.0f;
    float topY = 186.0f;
    float botY = 618.0f;

    float y = topY + (botY - topY) * ny;
    float leftEdge = topLeft + (botLeft - topLeft) * ny;
    float rightEdge = topRight + (botRight - topRight) * ny;
    float x = leftEdge + (rightEdge - leftEdge) * nx;
    return {x, y};
}

Vector2 SportScene::ProjectBowlingLane(int laneIdx, float lx, float ly, float* outScale) const {
    // Dual side-by-side perspective wooden lanes!
    float centerX = (laneIdx == 0) ? 336.0f : 944.0f;
    float botY = 612.0f;
    float topY = 188.0f;

    // Perspective depth curve so pins at the far end feel cleanly recessed
    float depthT = std::clamp(ly, 0.0f, 1.12f);
    float perspY = botY - (botY - topY) * std::pow(depthT, 0.86f);
    float halfWidthBot = 172.0f;
    float halfWidthTop = 86.0f;
    float halfW = halfWidthBot + (halfWidthTop - halfWidthBot) * std::clamp(depthT, 0.0f, 1.0f);

    if (outScale) {
        *outScale = 1.08f - 0.42f * std::clamp(depthT, 0.0f, 1.0f);
    }
    return {centerX + lx * halfW, perspY};
}

Vector2 SportScene::ProjectArcheryTarget(int playerIdx, float tx, float ty) const {
    float cx = (playerIdx == 0) ? 336.0f : 944.0f;
    float cy = 374.0f;
    float targetR = 148.0f;
    return {cx + tx * (targetR / 0.80f), cy + ty * (targetR / 0.80f)};
}

// ============================================================================
// DRAWING
// ============================================================================
void SportScene::Draw(const InputManager& input) const {
    if (phase_ == SportPhase::Lobby) {
        DrawLobby(input);
        return;
    }

    float shakeX = (screenShake_ > 0.1f) ? std::sin(elapsedTime_ * 68.0f) * screenShake_ : 0.0f;
    float shakeY = (screenShake_ > 0.1f) ? std::cos(elapsedTime_ * 54.0f) * screenShake_ * 0.6f : 0.0f;
    (void)shakeX;
    (void)shakeY;

    if (selectedSport_ == sport::SportEventType::Tennis) {
        DrawTennis(input);
    } else if (selectedSport_ == sport::SportEventType::Bowling) {
        DrawBowling(input);
    } else {
        DrawArchery(input);
    }

    particles_.Draw();

    if (bannerTimer_ > 0.0f && !activeBanner_.empty() && selectedSport_ != sport::SportEventType::Tennis && !pendingMatchOver_) {
        Rectangle ban{SCREEN_WIDTH * 0.5f - 240.0f, 108.0f, 480.0f, 48.0f};
        UIHelper::DrawPanel(ban, ColorAlpha(Palette::UI_PANEL, 0.94f), activeBannerColor_, 0.45f, 2.8f);
        UIHelper::DrawCenteredOutlinedText(activeBanner_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(ban.y + 11.0f),
                                           23, activeBannerColor_, Palette::INK, 2);
    }

    if (pendingMatchOver_ && matchSlowMoTimer_ > 0.0f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(Palette::INK, 0.20f));
        Color winCol = (matchWinner_ == 0) ? Palette::TUPI_PRIMARY
                     : ((matchWinner_ == 1) ? Palette::RARA_PRIMARY : Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("MATCH POINT!!", SCREEN_WIDTH / 2,
                                           static_cast<int>(SCREEN_HEIGHT * 0.42f), 56, Palette::UI_GOLD, Palette::INK, 3);
        const char* sub = (matchWinner_ == 0) ? "TUPI MEMENANGKAN PERTANDINGAN!"
                        : ((matchWinner_ == 1) ? "RARA MEMENANGKAN PERTANDINGAN!" : "SKOR SERI YANG SENGIT!");
        UIHelper::DrawCenteredOutlinedText(sub, SCREEN_WIDTH / 2,
                                           static_cast<int>(SCREEN_HEIGHT * 0.53f), 26, winCol, Palette::INK, 2);
    }

    if (phase_ == SportPhase::MatchOver) {
        DrawMatchOver(input);
    }
}

void SportScene::DrawLobby(const InputManager& input) const {
    // Sunny Wii-Sports bright blue & crisp white sky-stadium backdrop!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 390, {76, 182, 250, 255}, {214, 242, 255, 255});
    DrawRectangleGradientV(0, 390, SCREEN_WIDTH, SCREEN_HEIGHT - 390, {226, 240, 248, 255}, {182, 214, 236, 255});

    // Subtle sunlit stadium dome ribs & skylight arcs
    for (int i = 0; i < 7; ++i) {
        float x = 80.0f + static_cast<float>(i) * 186.0f;
        DrawLineEx({x, 0.0f}, {x + (x - 640.0f) * 0.25f, 390.0f}, 4.0f, ColorAlpha(WHITE, 0.35f));
    }
    DrawCircleGradient(640, 110, 420.0f, ColorAlpha(WHITE, 0.38f), ColorAlpha(WHITE, 0.0f));

    // Cheerful stadium bunting flags across the ceiling
    const Color flagColors[5] = {
        {246, 98, 92, 255}, {252, 206, 56, 255}, {68, 204, 128, 255},
        {56, 178, 250, 255}, {244, 118, 182, 255}
    };
    DrawLineEx({0.0f, 82.0f}, {static_cast<float>(SCREEN_WIDTH), 82.0f}, 2.5f, ColorAlpha(Palette::INK, 0.35f));
    for (int i = 0; i < 18; ++i) {
        float fx = 28.0f + static_cast<float>(i) * 72.0f;
        float flutter = std::sin(elapsedTime_ * 3.8f + static_cast<float>(i) * 0.7f) * 4.0f;
        DrawTriangle({fx, 82.0f}, {fx + 34.0f, 82.0f}, {fx + 17.0f + flutter, 112.0f}, flagColors[i % 5]);
    }

    // Polished stadium floor shine
    DrawEllipse(SCREEN_WIDTH / 2, 650, 560.0f, 92.0f, ColorAlpha(WHITE, 0.52f));
    DrawLineEx({0.0f, 390.0f}, {static_cast<float>(SCREEN_WIDTH), 390.0f}, 3.0f, ColorAlpha({64, 146, 212, 255}, 0.35f));

    // Top-left back to playground button
    Rectangle backBtn{22.0f, 16.0f, 156.0f, 40.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{212, 134, 76, 255} : Color{168, 108, 62, 255},
                             {112, 68, 34, 255}, {250, 216, 158, 240}, 0.45f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 11.0f), 16, WHITE, Palette::INK, 1);

    // Top-right persistent Gedung Olahraga score pill
    Rectangle scorePill{SCREEN_WIDTH - 252.0f, 16.0f, 230.0f, 40.0f};
    UIHelper::DrawPanel(scorePill, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.45f, 2.2f);
    char recBuf[64];
    std::snprintf(recBuf, sizeof(recBuf), "Skor Sport: Tupi %d - %d Rara", statTupiWins_, statRaraWins_);
    UIHelper::DrawCenteredOutlinedText(recBuf, static_cast<int>(scorePill.x + scorePill.width * 0.5f),
                                       static_cast<int>(scorePill.y + 11.0f), 14, Palette::UI_GOLD, Palette::INK, 1);

    // Wii-Sports style curved header banner + Olympic rings
    Rectangle titlePlate{SCREEN_WIDTH * 0.5f - 340.0f, 12.0f, 680.0f, 88.0f};
    UIHelper::DrawGlossyRect(titlePlate, {255, 255, 255, 248}, {228, 242, 254, 248}, {52, 162, 238, 255}, 0.42f, 3.0f);
    DrawOlympicRings({titlePlate.x + 62.0f, titlePlate.y + 44.0f}, 10.5f, 2.8f);
    DrawOlympicRings({titlePlate.x + titlePlate.width - 62.0f, titlePlate.y + 44.0f}, 10.5f, 2.8f);
    UIHelper::DrawCenteredOutlinedText("GEDUNG OLAHRAGA", SCREEN_WIDTH / 2, 22, 32,
                                       {38, 136, 224, 255}, Palette::INK, 2);
    UIHelper::DrawCenteredText("Tupi & Rara Sports Club  -  4 Cabang Olahraga 2 Pemain!",
                               SCREEN_WIDTH / 2, 62, 14, {56, 86, 118, 255});

    // 4 Illustrated Sport Cards (Tenis, Boling, Panahan & Bola Taman!)
    struct SportCardInfo {
        const char* title;
        const char* badge;
        const char* desc1;
        const char* desc2;
        Color topCol;
        Color botCol;
        Color accent;
    };
    const SportCardInfo cards[4] = {
        {
            "TENIS TAMAN", "DUEL 2P - 7 POIN",
            "Ayun raket & SMASH KILAT!",
            "Gerak + F/K/[X] | G/L Lob",
            {76, 198, 124, 255}, {44, 146, 92, 255}, {252, 226, 62, 255}
        },
        {
            "BOLING CERIA", "2 JALUR - 5 FRAME",
            "Atur posisi, spin & lempar!",
            "A/D Posisi | W/S Spin | F/K",
            {242, 156, 62, 255}, {198, 102, 36, 255}, {255, 234, 152, 255}
        },
        {
            "PANAHAN TARGET", "5 RONDE - ANGIN",
            "Bidik santai & Bullseye 10!",
            "Gerak Bidik | Tahan F/K | G/L",
            {68, 168, 246, 255}, {38, 108, 192, 255}, {255, 212, 72, 255}
        },
        {
            "BOLA TAMAN", "SEPAK BOLA 1v1 - 5 GOL",
            "Duel bola 2P + Power-Up seru!",
            "Gerak | F/K Tendang | G/L Dash",
            {148, 96, 238, 255}, {92, 56, 182, 255}, {122, 240, 142, 255}
        }
    };

    const float cardW = 282.0f;
    const float cardH = 358.0f;
    const float gap = 20.0f;
    const float startX = SCREEN_WIDTH * 0.5f - (cardW * 4.0f + gap * 3.0f) * 0.5f;
    const float startY = 166.0f;

    for (int i = 0; i < 4; ++i) {
        bool sel = (lobbyHoverIdx_ == i);
        float lift = sel ? (-10.0f + std::sin(elapsedTime_ * 5.0f) * 2.5f) : 0.0f;
        Rectangle r{startX + static_cast<float>(i) * (cardW + gap), startY + lift, cardW, cardH};

        // Ground card shadow
        DrawRectangleRounded({r.x + 6.0f, startY + 12.0f, r.width, r.height}, 0.14f, 10, ColorAlpha(Palette::INK, sel ? 0.30f : 0.16f));

        // Crisp white Wii-style card outer shell
        UIHelper::DrawGlossyRect(r, WHITE, {236, 244, 252, 255},
                                 sel ? Palette::UI_GOLD : Color{168, 198, 224, 255}, 0.14f, sel ? 4.0f : 2.2f);

        // Illustrated hero artwork window inside top half of card
        Rectangle art{r.x + 12.0f, r.y + 12.0f, r.width - 24.0f, 174.0f};
        UIHelper::DrawGlossyRect(art, cards[i].topCol, cards[i].botCol, Palette::INK, 0.14f, 2.2f);

        Vector2 ac{art.x + art.width * 0.5f, art.y + art.height * 0.5f};
        if (i == 0) {
            // Tennis Court & Racket Hero Art
            DrawQuadFilled({art.x + 28.0f, art.y + 52.0f}, {art.x + art.width - 28.0f, art.y + 52.0f},
                           {art.x + art.width - 10.0f, art.y + art.height - 14.0f}, {art.x + 10.0f, art.y + art.height - 14.0f},
                           {44, 152, 212, 255});
            DrawLineEx({art.x + 28.0f, art.y + 52.0f}, {art.x + art.width - 28.0f, art.y + 52.0f}, 2.5f, WHITE);
            DrawLineEx({ac.x, art.y + 52.0f}, {ac.x, art.y + art.height - 14.0f}, 3.0f, WHITE);
            DrawLineEx({art.x + 18.0f, art.y + 104.0f}, {art.x + art.width - 18.0f, art.y + 104.0f}, 3.5f, WHITE);
            DrawCartoonRacket({ac.x - 46.0f, ac.y + 42.0f}, -52.0f, Palette::TUPI_PRIMARY, sel);
            DrawCartoonRacket({ac.x + 46.0f, ac.y + 42.0f}, -128.0f, Palette::RARA_PRIMARY, sel);
            float bY = ac.y - 24.0f + std::sin(elapsedTime_ * 5.5f) * 8.0f;
            DrawCircleV({ac.x, bY}, 14.5f, Palette::INK);
            DrawCircleV({ac.x, bY}, 12.0f, {226, 246, 52, 255});
            DrawCircleLinesV({ac.x - 4.5f, bY}, 7.5f, WHITE);
        } else if (i == 1) {
            // Bowling Alley & 6 mini pins + glossy blue ball
            DrawQuadFilled({ac.x - 46.0f, art.y + 18.0f}, {ac.x + 46.0f, art.y + 18.0f},
                           {ac.x + 98.0f, art.y + art.height - 10.0f}, {ac.x - 98.0f, art.y + art.height - 10.0f},
                           {236, 198, 134, 255});
            DrawBowlingPinCartoon({ac.x - 26.0f, art.y + 82.0f}, 0.80f, 0.0f);
            DrawBowlingPinCartoon({ac.x + 26.0f, art.y + 82.0f}, 0.80f, 0.0f);
            DrawBowlingPinCartoon({ac.x - 13.0f, art.y + 96.0f}, 0.88f, 0.0f);
            DrawBowlingPinCartoon({ac.x + 13.0f, art.y + 96.0f}, 0.88f, 0.0f);
            DrawBowlingPinCartoon({ac.x, art.y + 110.0f}, 0.96f, sel ? std::sin(elapsedTime_ * 7.0f) * 8.0f : 0.0f);
            Vector2 bPos{ac.x - 36.0f + std::sin(elapsedTime_ * 2.5f) * 8.0f, art.y + 140.0f};
            DrawCircleV(bPos, 22.0f, Palette::INK);
            DrawCircleV(bPos, 19.0f, {48, 128, 242, 255});
            DrawCircleV({bPos.x - 5.5f, bPos.y - 5.5f}, 5.5f, ColorAlpha(WHITE, 0.55f));
            DrawCircleV({bPos.x + 4.0f, bPos.y - 3.0f}, 2.4f, Palette::INK);
            DrawCircleV({bPos.x + 9.5f, bPos.y + 2.0f}, 2.4f, Palette::INK);
            DrawCircleV({bPos.x + 3.0f, bPos.y + 5.0f}, 2.4f, Palette::INK);
        } else if (i == 2) {
            // Olympic Archery Target & Bullseye Arrow
            DrawOlympicTarget({ac.x + 18.0f, ac.y + 2.0f}, 56.0f);
            DrawStuckArrow({ac.x + 18.0f, ac.y + 2.0f}, Palette::TUPI_PRIMARY);
            DrawStuckArrow({ac.x + 32.0f, ac.y - 14.0f}, Palette::RARA_PRIMARY);
            // Stylized curved wooden bow on left
            DrawRing({ac.x - 82.0f, ac.y + 6.0f}, 38.0f, 44.0f, -68.0f, 68.0f, 18, Palette::WOOD_LIGHT);
            DrawLineEx({ac.x - 66.0f, ac.y - 32.0f}, {ac.x - 66.0f, ac.y + 44.0f}, 2.0f, WHITE);
        } else {
            // Bola Taman Football Pitch + Twin Goals + Glossy Spinning Cartoon Soccer Ball!
            Rectangle pitch{art.x + 14.0f, art.y + 46.0f, art.width - 28.0f, art.height - 62.0f};
            DrawRectangleRounded(pitch, 0.14f, 6, {82, 186, 72, 255});
            for (int s = 0; s < 5; s += 2) {
                float sw = pitch.width / 5.0f;
                DrawRectangle(static_cast<int>(pitch.x + s * sw), static_cast<int>(pitch.y + 3.0f),
                              static_cast<int>(sw), static_cast<int>(pitch.height - 6.0f), ColorAlpha({124, 218, 92, 255}, 0.55f));
            }
            DrawRectangleRoundedLinesEx(pitch, 0.14f, 6, 2.4f, WHITE);
            DrawLineEx({ac.x, pitch.y}, {ac.x, pitch.y + pitch.height}, 2.4f, WHITE);
            DrawCircleLinesV({ac.x, pitch.y + pitch.height * 0.5f}, 24.0f, WHITE);
            // Left & Right Goals
            DrawRectangleRounded({pitch.x - 6.0f, pitch.y + 26.0f, 14.0f, 60.0f}, 0.2f, 4, ColorAlpha(Palette::TUPI_PRIMARY, 0.45f));
            DrawRectangleRoundedLinesEx({pitch.x - 6.0f, pitch.y + 26.0f, 14.0f, 60.0f}, 0.2f, 4, 2.2f, WHITE);
            DrawRectangleRounded({pitch.x + pitch.width - 8.0f, pitch.y + 26.0f, 14.0f, 60.0f}, 0.2f, 4, ColorAlpha(Palette::RARA_PRIMARY, 0.45f));
            DrawRectangleRoundedLinesEx({pitch.x + pitch.width - 8.0f, pitch.y + 26.0f, 14.0f, 60.0f}, 0.2f, 4, 2.2f, WHITE);
            // Bouncing glossy cartoon soccer ball
            float ballBounce = std::fabs(std::sin(elapsedTime_ * 4.5f)) * 16.0f;
            Vector2 bPos{ac.x, ac.y + 8.0f - ballBounce};
            DrawEllipse(static_cast<int>(ac.x), static_cast<int>(ac.y + 34.0f), 20.0f - ballBounce * 0.35f, 7.0f, ColorAlpha(Palette::INK, 0.28f));
            if (sel) {
                UIHelper::DrawComicStarburst(bPos, 24.0f, 34.0f, 8, elapsedTime_ * 90.0f,
                                             ColorAlpha(Palette::UI_GOLD, 0.45f), ColorAlpha(WHITE, 0.30f));
            }
            DrawCircleV(bPos, 23.0f, Palette::INK);
            DrawCircleV(bPos, 20.0f, WHITE);
            float spin = elapsedTime_ * 65.0f;
            DrawPoly(bPos, 5, 8.2f, spin, {42, 46, 56, 255});
            for (int k = 0; k < 5; ++k) {
                float a = (spin + static_cast<float>(k) * 72.0f) * DEG2RAD;
                DrawCircleV({bPos.x + std::cos(a) * 15.2f, bPos.y + std::sin(a) * 15.2f}, 4.5f, {42, 46, 56, 255});
            }
            DrawCircleV({bPos.x - 6.0f, bPos.y - 7.0f}, 5.0f, ColorAlpha(WHITE, 0.65f));
        }

        // Pill badge
        Rectangle badge{r.x + 18.0f, art.y + art.height + 10.0f, r.width - 36.0f, 24.0f};
        UIHelper::DrawPanel(badge, cards[i].botCol, Palette::INK, 0.45f, 1.6f);
        UIHelper::DrawCenteredOutlinedText(cards[i].badge, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(badge.y + 5.0f), 11, WHITE, Palette::INK, 1);

        UIHelper::DrawCenteredOutlinedText(cards[i].title, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(badge.y + 30.0f), 22,
                                           sel ? Palette::UI_GOLD : Color{38, 62, 92, 255}, Palette::INK, sel ? 2 : 1);

        UIHelper::DrawCenteredText(cards[i].desc1, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(badge.y + 62.0f), 13, {46, 66, 92, 255});
        UIHelper::DrawCenteredText(cards[i].desc2, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(badge.y + 82.0f), 11, {82, 108, 136, 255});

        Rectangle playBtn{r.x + 28.0f, r.y + r.height - 50.0f, r.width - 56.0f, 38.0f};
        UIHelper::DrawMenuButton(playBtn, sel ? "MAIN SEKARANG!" : "PILIH", sel,
                                 sel ? Palette::UI_GREEN : Color{96, 136, 178, 255}, elapsedTime_);
    }

    // Cheerful Tupi & Rara mascots cheering at the bottom of the Sports Hall lobby!
    CharacterVisualState tupiVis;
    tupiVis.pos = {138.0f, 646.0f};
    tupiVis.facing = {0.7f, 0.3f};
    tupiVis.walkPhase = elapsedTime_ * 2.4f;
    tupiVis.hopHeight = std::max(0.0f, std::sin(elapsedTime_ * 3.8f) * 10.0f);
    tupiVis.emoteTimer = 1.0f;
    tupiVis.scale = 1.25f;
    tupiVis.showNameTag = true;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tupiVis);

    CharacterVisualState raraVis;
    raraVis.pos = {SCREEN_WIDTH - 138.0f, 646.0f};
    raraVis.facing = {-0.7f, 0.3f};
    raraVis.walkPhase = elapsedTime_ * 2.4f + 1.2f;
    raraVis.hopHeight = std::max(0.0f, std::sin(elapsedTime_ * 3.8f + 1.6f) * 10.0f);
    raraVis.emoteTimer = 1.0f;
    raraVis.scale = 1.25f;
    raraVis.showNameTag = true;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, raraVis);

    // Bottom navigation strip
    Rectangle hint{SCREEN_WIDTH * 0.5f - 360.0f, SCREEN_HEIGHT - 64.0f, 720.0f, 44.0f};
    UIHelper::DrawPanel(hint, ColorAlpha(Palette::UI_PANEL, 0.90f), {72, 192, 248, 255}, 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Kiri/Kanan atau Mouse: Pilih Olahraga   |   Enter/F/K/[X]: Mulai   |   Esc/[Bulat]: Kembali",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 49, 14, Palette::UI_GOLD, Palette::INK, 1);
}

// ============================================================================
// 1. TENIS TAMAN RENDERING
// ============================================================================
void SportScene::DrawTennis(const InputManager& input) const {
    // Sunny outdoor garden tennis stadium
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 182, {94, 198, 252, 255}, {214, 244, 255, 255});
    DrawRectangleGradientV(0, 182, SCREEN_WIDTH, SCREEN_HEIGHT - 182, {104, 194, 96, 255}, {68, 154, 72, 255});

    // Stadium spectator canopy & colorful pennants in background
    DrawRectangle(0, 128, SCREEN_WIDTH, 54, {236, 244, 252, 255});
    DrawRectangle(0, 128, SCREEN_WIDTH, 12, {48, 142, 224, 255});
    DrawLineEx({0.0f, 182.0f}, {static_cast<float>(SCREEN_WIDTH), 182.0f}, 3.0f, Palette::INK);
    for (int i = 0; i < 20; ++i) {
        float sx = 34.0f + static_cast<float>(i) * 64.0f;
        float bob = std::sin(elapsedTime_ * 4.0f + static_cast<float>(i) * 0.9f) * 2.5f;
        Color shirt = (i % 3 == 0) ? Color{246, 118, 92, 255} : (i % 3 == 1 ? Color{86, 186, 248, 255} : Color{252, 212, 74, 255});
        DrawCircle(static_cast<int>(sx), static_cast<int>(166.0f + bob), 11.0f, shirt);
        DrawCircle(static_cast<int>(sx), static_cast<int>(152.0f + bob), 7.0f, {248, 214, 182, 255});
    }

    // Hard-court outer apron & crisp 2.5D blue tournament court
    Vector2 aTL = ProjectTennisCourt(-0.04f, -0.05f);
    Vector2 aTR = ProjectTennisCourt(1.04f, -0.05f);
    Vector2 aBR = ProjectTennisCourt(1.04f, 1.05f);
    Vector2 aBL = ProjectTennisCourt(-0.04f, 1.05f);
    DrawQuadFilled(aTL, aTR, aBR, aBL, {52, 134, 96, 255});

    Vector2 cTL = ProjectTennisCourt(0.0f, 0.0f);
    Vector2 cTR = ProjectTennisCourt(1.0f, 0.0f);
    Vector2 cBR = ProjectTennisCourt(1.0f, 1.0f);
    Vector2 cBL = ProjectTennisCourt(0.0f, 1.0f);
    DrawQuadFilled(cTL, cTR, cBR, cBL, {44, 138, 212, 255});

    // Subtle court mowing/texture stripes
    for (int i = 0; i < 8; i += 2) {
        float x0 = static_cast<float>(i) / 8.0f;
        float x1 = static_cast<float>(i + 1) / 8.0f;
        DrawQuadFilled(ProjectTennisCourt(x0, 0.0f), ProjectTennisCourt(x1, 0.0f),
                       ProjectTennisCourt(x1, 1.0f), ProjectTennisCourt(x0, 1.0f),
                       ColorAlpha(WHITE, 0.06f));
    }

    // Crisp white tennis court markings
    DrawLineEx(cTL, cTR, 4.0f, WHITE);
    DrawLineEx(cTR, cBR, 4.0f, WHITE);
    DrawLineEx(cBR, cBL, 4.0f, WHITE);
    DrawLineEx(cBL, cTL, 4.0f, WHITE);
    // Singles sidelines & service boxes
    DrawLineEx(ProjectTennisCourt(0.0f, 0.12f), ProjectTennisCourt(1.0f, 0.12f), 2.5f, WHITE);
    DrawLineEx(ProjectTennisCourt(0.0f, 0.88f), ProjectTennisCourt(1.0f, 0.88f), 2.5f, WHITE);
    DrawLineEx(ProjectTennisCourt(0.26f, 0.12f), ProjectTennisCourt(0.26f, 0.88f), 2.5f, WHITE);
    DrawLineEx(ProjectTennisCourt(0.74f, 0.12f), ProjectTennisCourt(0.74f, 0.88f), 2.5f, WHITE);
    DrawLineEx(ProjectTennisCourt(0.26f, 0.50f), ProjectTennisCourt(0.74f, 0.50f), 2.5f, WHITE);

    // Center Net (3D perspective tape & posts!)
    Vector2 netTop = ProjectTennisCourt(0.50f, -0.02f);
    Vector2 netBot = ProjectTennisCourt(0.50f, 1.02f);
    DrawLineEx({netTop.x + 8.0f, netTop.y}, {netBot.x + 12.0f, netBot.y}, 6.0f, ColorAlpha(Palette::INK, 0.22f));
    // Net mesh
    for (int i = 0; i <= 14; ++i) {
        float t = static_cast<float>(i) / 14.0f;
        Vector2 p = {netTop.x + (netBot.x - netTop.x) * t, netTop.y + (netBot.y - netTop.y) * t};
        DrawLineEx(p, {p.x, p.y - 34.0f}, 1.5f, ColorAlpha(WHITE, 0.55f));
    }
    for (int h = 1; h <= 3; ++h) {
        float dh = static_cast<float>(h) * 8.5f;
        DrawLineEx({netTop.x, netTop.y - dh}, {netBot.x, netBot.y - dh}, 1.5f, ColorAlpha(WHITE, 0.45f));
    }
    DrawLineEx({netTop.x, netTop.y - 34.0f}, {netBot.x, netBot.y - 34.0f}, 5.5f, WHITE);
    DrawLineEx({netTop.x, netTop.y}, {netTop.x, netTop.y - 40.0f}, 7.0f, {48, 62, 82, 255});
    DrawLineEx({netBot.x, netBot.y}, {netBot.x, netBot.y - 40.0f}, 8.0f, {48, 62, 82, 255});

    // Draw Tupi (P1 Left) & Rara (P2 Right) with expressive swinging tennis rackets!
    const auto& players = tennis_.GetPlayers();
    for (int i = 0; i < 2; ++i) {
        const auto& pl = players[i];
        Vector2 pos = ProjectTennisCourt(pl.x, pl.y);
        float depthScale = 0.88f + pl.y * 0.24f;

        if (pl.hitFlash > 0.0f) {
            DrawCircleGradient(static_cast<int>(pos.x), static_cast<int>(pos.y - 26.0f), 58.0f,
                               ColorAlpha(Palette::UI_GOLD, pl.hitFlash * 1.4f), ColorAlpha(Palette::UI_GOLD, 0.0f));
        }

        CharacterVisualState vs;
        vs.pos = pos;
        vs.facing = {(i == 0) ? 1.0f : -1.0f, 0.0f};
        vs.walkPhase = elapsedTime_ * 4.0f + static_cast<float>(i) * 1.5f;
        vs.isMoving = false;
        vs.hopHeight = (pl.swingTimer > 0.0f) ? std::sin((pl.swingTimer / 0.24f) * kPi) * 14.0f : 0.0f;
        vs.scale = depthScale * 1.08f;
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter((i == 0) ? PlayerId::Tupi : PlayerId::Rara, vs);

        // Animated Tennis Racket
        float swingT = pl.swingTimer / 0.24f;
        float baseAngle = (i == 0) ? -35.0f : -145.0f;
        float swingDelta = (i == 0) ? (120.0f * (1.0f - swingT)) : (-120.0f * (1.0f - swingT));
        float angle = (pl.swingTimer > 0.0f) ? (baseAngle - 55.0f + swingDelta) : baseAngle;
        Vector2 hand{pos.x + ((i == 0) ? 16.0f : -16.0f) * depthScale, pos.y - 26.0f * depthScale - vs.hopHeight};
        DrawCartoonRacket(hand, angle, (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY,
                          pl.hitFlash > 0.1f && tennis_.GetBall().isSmash);
    }

    // Draw Tennis Ball + ground shadow + smash glow trail
    const auto& ball = tennis_.GetBall();
    Vector2 ballShadow = ProjectTennisCourt(ball.x, ball.y);
    float bScale = 0.85f + ball.y * 0.28f;
    float heightPx = ball.z * 215.0f;
    Vector2 ballPos{ballShadow.x, ballShadow.y - heightPx};

    float shadowR = std::max(5.0f, (13.0f - ball.z * 14.0f) * bScale);
    DrawEllipse(static_cast<int>(ballShadow.x), static_cast<int>(ballShadow.y), shadowR, shadowR * 0.45f,
                ColorAlpha(Palette::INK, 0.34f));

    if (ball.isSmash) {
        for (int t = 1; t <= 4; ++t) {
            Vector2 prev = ProjectTennisCourt(ball.x - ball.vx * 0.022f * static_cast<float>(t),
                                              ball.y - ball.vy * 0.022f * static_cast<float>(t));
            prev.y -= std::max(0.0f, ball.z - ball.vz * 0.022f * static_cast<float>(t)) * 215.0f;
            DrawCircleV(prev, (13.0f - static_cast<float>(t) * 2.0f) * bScale,
                        ColorAlpha(Palette::UI_GOLD, 0.55f - static_cast<float>(t) * 0.10f));
        }
    }
    DrawCircleV(ballPos, 11.5f * bScale, Palette::INK);
    DrawCircleV(ballPos, 9.2f * bScale, ball.isSmash ? Palette::UI_GOLD : Color{226, 248, 54, 255});
    DrawCircleLinesV({ballPos.x - 3.5f * bScale, ballPos.y}, 6.0f * bScale, WHITE);

    // Serve prompt pill
    if (tennis_.IsServing() && tennis_.GetPointPauseTimer() <= 0.0f) {
        int srv = tennis_.GetServer();
        Vector2 sp = ProjectTennisCourt(players[srv].x, players[srv].y);
        Rectangle pBox{sp.x - 108.0f, sp.y - 108.0f, 216.0f, 34.0f};
        UIHelper::DrawPanel(pBox, ColorAlpha(Palette::UI_PANEL, 0.92f),
                            (srv == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY, 0.45f, 2.2f);
        const char* txt = (srv == 0) ? "TUPI SERVIS: F / [X]" : "RARA SERVIS: K / [X]";
        UIHelper::DrawCenteredOutlinedText(txt, static_cast<int>(sp.x), static_cast<int>(pBox.y + 9.0f),
                                           14, Palette::UI_GOLD, Palette::INK, 1);
    }

    // Wii-style Top Scoreboard HUD
    Rectangle lobbyBtn{18.0f, 14.0f, 166.0f, 36.0f};
    UIHelper::DrawGlossyRect(lobbyBtn, input.IsMouseHovered(lobbyBtn) ? Color{210, 132, 74, 255} : Color{162, 102, 58, 255},
                             {108, 66, 34, 255}, {246, 210, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Ganti Cabang", static_cast<int>(lobbyBtn.x + lobbyBtn.width * 0.5f),
                                       static_cast<int>(lobbyBtn.y + 9.0f), 14, WHITE, Palette::INK, 1);

    Rectangle sb{SCREEN_WIDTH * 0.5f - 260.0f, 10.0f, 520.0f, 68.0f};
    UIHelper::DrawGlossyRect(sb, WHITE, {226, 240, 252, 255}, {44, 152, 232, 255}, 0.35f, 3.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {sb.x + 42.0f, sb.y + 34.0f}, 22.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {sb.x + sb.width - 42.0f, sb.y + 34.0f}, 22.0f);

    char s0[8], s1[8], mid[40];
    std::snprintf(s0, sizeof(s0), "%d", players[0].score);
    std::snprintf(s1, sizeof(s1), "%d", players[1].score);
    std::snprintf(mid, sizeof(mid), "RALLY x%d", tennis_.GetRallyCount());
    UIHelper::DrawCenteredOutlinedText("TUPI", static_cast<int>(sb.x + 114.0f), static_cast<int>(sb.y + 10.0f), 14, Palette::TUPI_PRIMARY, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(s0, static_cast<int>(sb.x + 114.0f), static_cast<int>(sb.y + 28.0f), 32, Palette::TUPI_PRIMARY, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText("RARA", static_cast<int>(sb.x + sb.width - 114.0f), static_cast<int>(sb.y + 10.0f), 14, Palette::RARA_PRIMARY, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(s1, static_cast<int>(sb.x + sb.width - 114.0f), static_cast<int>(sb.y + 28.0f), 32, Palette::RARA_PRIMARY, Palette::INK, 2);

    UIHelper::DrawCenteredOutlinedText("TENIS TAMAN", SCREEN_WIDTH / 2, static_cast<int>(sb.y + 10.0f), 16, {38, 126, 212, 255}, Palette::INK, 1);
    UIHelper::DrawCenteredText(mid, SCREEN_WIDTH / 2, static_cast<int>(sb.y + 34.0f), 15, {54, 78, 108, 255});
    bool isMatchPoint = (players[0].score >= 6 || players[1].score >= 6);
    if (isMatchPoint) {
        UIHelper::DrawCenteredOutlinedText("MATCH POINT!", SCREEN_WIDTH / 2, static_cast<int>(sb.y + 50.0f), 12, Palette::UI_GOLD, Palette::INK, 1);
    } else {
        UIHelper::DrawCenteredText("Target 7 Poin (Selisih 2)", SCREEN_WIDTH / 2, static_cast<int>(sb.y + 51.0f), 11, {96, 118, 144, 255});
    }

    // Dynamic Wii Callout Banner (SMASH KILAT! / POIN TUPI!)
    if ((bannerTimer_ > 0.0f || tennis_.GetPointPauseTimer() > 0.0f) && !activeBanner_.empty()) {
        Rectangle ban{SCREEN_WIDTH * 0.5f - 230.0f, 94.0f, 460.0f, 48.0f};
        UIHelper::DrawPanel(ban, ColorAlpha(Palette::UI_PANEL, 0.92f), activeBannerColor_, 0.45f, 2.8f);
        UIHelper::DrawCenteredOutlinedText(activeBanner_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(ban.y + 11.0f),
                                           24, activeBannerColor_, Palette::INK, 2);
    }

    // Bottom Control Hint Bar
    Rectangle foot{SCREEN_WIDTH * 0.5f - 450.0f, SCREEN_HEIGHT - 54.0f, 900.0f, 40.0f};
    UIHelper::DrawPanel(foot, ColorAlpha(Palette::UI_PANEL, 0.90f), {72, 198, 248, 220}, 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("P1 TUPI: WASD + F/[X] Pukul/Smash + G/[Kotak] Lob   |   P2 RARA: Panah + K/[X] Pukul/Smash + L/[Kotak] Lob",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 41, 13, WHITE, Palette::INK, 1);
}

// ============================================================================
// 2. BOLING CERIA RENDERING (Dual-Lane Simultaneous 10-Pin)
// ============================================================================
void SportScene::DrawBowling(const InputManager& input) const {
    // Cozy sunlit Wii Bowling Lounge backdrop
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 210, {44, 82, 138, 255}, {76, 132, 192, 255});
    DrawRectangleGradientV(0, 210, SCREEN_WIDTH, SCREEN_HEIGHT - 210, {88, 62, 46, 255}, {58, 38, 28, 255});

    // Center dividing neon column between Tupi's Lane 1 & Rara's Lane 2
    DrawRectangle(SCREEN_WIDTH / 2 - 14, 150, 28, SCREEN_HEIGHT - 200, {42, 54, 76, 255});
    DrawLineEx({SCREEN_WIDTH * 0.5f, 150.0f}, {SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 50.0f}, 3.0f, {86, 206, 252, 180});

    const auto& lanes = bowling_.GetLanes();
    for (int i = 0; i < 2; ++i) {
        const auto& lane = lanes[i];
        Color pCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float laneCenterX = (i == 0) ? 336.0f : 944.0f;

        // Dark back pinsetter hood
        Rectangle hood{laneCenterX - 118.0f, 148.0f, 236.0f, 64.0f};
        UIHelper::DrawGlossyRect(hood, {54, 68, 96, 255}, {28, 36, 54, 255}, pCol, 0.25f, 2.4f);
        UIHelper::DrawCenteredOutlinedText((i == 0) ? "JALUR 1 - TUPI" : "JALUR 2 - RARA",
                                           static_cast<int>(laneCenterX), 156, 16, pCol, Palette::INK, 1);

        // Gutter channels
        Vector2 gLTL = ProjectBowlingLane(i, -1.0f, 1.0f);
        Vector2 gLTR = ProjectBowlingLane(i, -0.78f, 1.0f);
        Vector2 gLBR = ProjectBowlingLane(i, -0.78f, 0.0f);
        Vector2 gLBL = ProjectBowlingLane(i, -1.0f, 0.0f);
        DrawQuadFilled(gLTL, gLTR, gLBR, gLBL, {38, 44, 58, 255});

        Vector2 gRTL = ProjectBowlingLane(i, 0.78f, 1.0f);
        Vector2 gRTR = ProjectBowlingLane(i, 1.0f, 1.0f);
        Vector2 gRBR = ProjectBowlingLane(i, 1.0f, 0.0f);
        Vector2 gRBL = ProjectBowlingLane(i, 0.78f, 0.0f);
        DrawQuadFilled(gRTL, gRTR, gRBR, gRBL, {38, 44, 58, 255});

        // Polished Maple Wooden Lane Deck
        Vector2 lTL = ProjectBowlingLane(i, -0.78f, 1.0f);
        Vector2 lTR = ProjectBowlingLane(i, 0.78f, 1.0f);
        Vector2 lBR = ProjectBowlingLane(i, 0.78f, 0.0f);
        Vector2 lBL = ProjectBowlingLane(i, -0.78f, 0.0f);
        DrawQuadFilled(lTL, lTR, lBR, lBL, {236, 194, 128, 255});

        // Subtle maple plank grain lines
        for (int p = -3; p <= 3; ++p) {
            float fx = static_cast<float>(p) * 0.22f;
            DrawLineEx(ProjectBowlingLane(i, fx, 0.0f), ProjectBowlingLane(i, fx, 1.0f),
                       1.5f, ColorAlpha({186, 134, 68, 255}, 0.42f));
        }

        // Foul line & iconic aiming chevrons
        DrawLineEx(ProjectBowlingLane(i, -0.78f, 0.14f), ProjectBowlingLane(i, 0.78f, 0.14f), 4.0f, {228, 56, 66, 255});
        for (int c = -2; c <= 2; ++c) {
            float cx = static_cast<float>(c) * 0.24f;
            float cy = 0.34f + std::abs(c) * 0.025f;
            Vector2 tip = ProjectBowlingLane(i, cx, cy + 0.03f);
            Vector2 fl = ProjectBowlingLane(i, cx - 0.05f, cy - 0.01f);
            Vector2 fr = ProjectBowlingLane(i, cx + 0.05f, cy - 0.01f);
            DrawTriangle(tip, fl, fr, ColorAlpha({146, 92, 42, 255}, 0.65f));
        }

        // Physics-accurate Curved Aiming Guide Arrow (Wii Bowling style!) during Aim & Power phases
        if (lane.phase == sport::BowlingPhase::Aim || lane.phase == sport::BowlingPhase::Power) {
            float simX = lane.aimX;
            float simY = 0.10f;
            float simVx = lane.spin * 0.36f;
            float simVy = (lane.phase == sport::BowlingPhase::Power) ? (0.78f + lane.power * 0.50f) : 1.12f;
            Vector2 prevP = ProjectBowlingLane(i, simX, simY);
            Vector2 midP = prevP;
            constexpr float simDt = 0.042f;
            for (int s = 1; s <= 18; ++s) {
                if (simY > 0.16f) simVx += lane.spin * 1.95f * simDt;
                simX += simVx * simDt;
                simY += simVy * simDt;
                if (simY > 0.78f) simY = 0.78f;
                float clampedX = std::clamp(simX, -0.78f, 0.78f);
                Vector2 curP = ProjectBowlingLane(i, clampedX, simY);
                if (s == 7) midP = curP;
                float frac = static_cast<float>(s) / 18.0f;
                Color guideCol = (std::fabs(lane.spin) > 0.12f) ? Palette::UI_GOLD : pCol;
                DrawLineEx(prevP, curP, 6.4f - frac * 2.2f, ColorAlpha(guideCol, 0.92f));
                prevP = curP;
                if (simY >= 0.78f || std::fabs(simX) > 0.79f) break;
            }
            DrawCircleV(prevP, 7.2f, Palette::INK);
            DrawCircleV(prevP, 5.4f, Palette::UI_GOLD);

            // Live Hook Curve pill cleanly placed mid-lane (zero overlap with pins!)
            const char* hookTxt = (lane.spin > 0.12f) ? "HOOK KANAN >>" : ((lane.spin < -0.12f) ? "<< HOOK KIRI" : "LURUS");
            Rectangle hPill{midP.x - 62.0f, midP.y - 13.0f, 124.0f, 24.0f};
            UIHelper::DrawPanel(hPill, ColorAlpha(Palette::UI_PANEL, 0.88f),
                                (std::fabs(lane.spin) > 0.12f) ? Palette::UI_GOLD : pCol, 0.45f, 1.8f);
            UIHelper::DrawCenteredOutlinedText(hookTxt, static_cast<int>(midP.x), static_cast<int>(midP.y - 7.0f),
                                               12, (std::fabs(lane.spin) > 0.12f) ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
        }

        // Draw 10 Pins back-to-front (highest y first), clipping pins that fell into the back pit!
        std::array<int, sport::BowlingLane::kPinCount> order{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            return lane.pins[a].y > lane.pins[b].y;
        });
        for (int idx : order) {
            const auto& pin = lane.pins[idx];
            if (pin.x > 2.5f || pin.y > 0.99f) continue; // Cleared or dropped into back pit
            float pScale = 1.0f;
            Vector2 pp = ProjectBowlingLane(i, pin.x, pin.y, &pScale);
            DrawBowlingPinCartoon(pp, pScale * 1.15f, pin.fallAngle);
        }

        // Draw Bowling Ball (disappears cleanly into back pinsetter pit once ballY > 0.99f)
        if (lane.phase != sport::BowlingPhase::Done && lane.ballY <= 0.99f) {
            float bScale = 1.0f;
            Vector2 bp = ProjectBowlingLane(i, lane.ballX, lane.ballY, &bScale);
            float r = 22.0f * bScale;
            DrawEllipse(static_cast<int>(bp.x), static_cast<int>(bp.y + r * 0.65f), r * 0.9f, r * 0.38f, ColorAlpha(Palette::INK, 0.32f));
            DrawCircleV(bp, r + 2.5f, Palette::INK);
            DrawCircleV(bp, r, (i == 0) ? Color{242, 118, 38, 255} : Color{236, 72, 152, 255});
            DrawCircleV({bp.x - r * 0.3f, bp.y - r * 0.3f}, r * 0.28f, ColorAlpha(WHITE, 0.52f));
            float ang = lane.ballSpinAngle;
            DrawCircleV({bp.x + std::cos(ang) * r * 0.32f, bp.y + std::sin(ang) * r * 0.32f}, 2.8f * bScale, Palette::INK);
            DrawCircleV({bp.x + std::cos(ang + 0.6f) * r * 0.42f, bp.y + std::sin(ang + 0.6f) * r * 0.42f}, 2.8f * bScale, Palette::INK);
        }

        // Re-draw pinsetter top marquee strip cleanly above the pin deck back edge
        Rectangle topMarquee{laneCenterX - 118.0f, 148.0f, 236.0f, 36.0f};
        UIHelper::DrawGlossyRect(topMarquee, {54, 68, 96, 255}, {28, 36, 54, 255}, pCol, 0.25f, 2.4f);
        UIHelper::DrawCenteredOutlinedText((i == 0) ? "JALUR 1 - TUPI" : "JALUR 2 - RARA",
                                           static_cast<int>(laneCenterX), 156, 16, pCol, Palette::INK, 1);

        // Tupi / Rara Bowler standing neatly on the approach behind the foul line
        CharacterVisualState vs;
        vs.pos = {laneCenterX + lane.aimX * 126.0f - ((i == 0) ? 58.0f : -58.0f), 626.0f};
        vs.facing = {0.0f, -1.0f};
        vs.walkPhase = elapsedTime_ * 3.0f;
        vs.scale = 0.92f;
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter((i == 0) ? PlayerId::Tupi : PlayerId::Rara, vs);

        // Oscillating Wii Power Gauge beside the lane during Aim/Power
        float meterX = (i == 0) ? 62.0f : (SCREEN_WIDTH - 102.0f);
        Rectangle meterBg{meterX, 270.0f, 38.0f, 236.0f};
        UIHelper::DrawPanel(meterBg, {26, 36, 54, 235}, pCol, 0.35f, 2.4f);
        float fillFrac = (lane.phase == sport::BowlingPhase::Power) ? lane.power : 0.42f;
        float fillH = (meterBg.height - 12.0f) * fillFrac;
        Color fillCol = (fillFrac > 0.82f) ? Palette::UI_GOLD : (fillFrac > 0.55f ? Palette::UI_GREEN : Color{72, 186, 248, 255});
        DrawRectangleRounded({meterBg.x + 6.0f, meterBg.y + meterBg.height - 6.0f - fillH, meterBg.width - 12.0f, fillH},
                             0.30f, 6, fillCol);
        UIHelper::DrawCenteredOutlinedText("DAYA", static_cast<int>(meterBg.x + 19.0f), static_cast<int>(meterBg.y - 22.0f),
                                           13, WHITE, Palette::INK, 1);

        // Phase instruction pill tucked cleanly below the approach
        const char* phaseHint = "SELESAI!";
        if (lane.phase == sport::BowlingPhase::Aim) {
            phaseHint = (i == 0) ? "A/D Posisi | W/S/G Lengkung | F/[X] Kunci" : "Panah Posisi/Lengkung | L/K/[X] Kunci";
        } else if (lane.phase == sport::BowlingPhase::Power) {
            phaseHint = (i == 0) ? "A/D Atur Lengkung (Hook) | F/[X] LEMPAR!" : "Kiri/Kanan Hook | K/[X] LEMPAR!";
        } else if (lane.phase == sport::BowlingPhase::Rolling) {
            phaseHint = (i == 0) ? "A/D BELOKKAN SPIN BOLA!" : "KIRI/KANAN BELOKKAN SPIN BOLA!";
        } else if (lane.phase == sport::BowlingPhase::Settling) {
            phaseHint = "MENGHITUNG PIN...";
        }
        Rectangle phBox{laneCenterX - 196.0f, 668.0f, 392.0f, 30.0f};
        UIHelper::DrawPanel(phBox, ColorAlpha(Palette::UI_PANEL, 0.92f), pCol, 0.45f, 1.8f);
        UIHelper::DrawCenteredOutlinedText(phaseHint, static_cast<int>(laneCenterX), static_cast<int>(phBox.y + 7.0f),
                                           12, Palette::UI_GOLD, Palette::INK, 1);

        // 5-Frame Wii Bowling Overhead Scoreboard
        Rectangle sb{laneCenterX - 244.0f, 66.0f, 488.0f, 70.0f};
        UIHelper::DrawGlossyRect(sb, WHITE, {228, 240, 252, 255}, pCol, 0.24f, 2.6f);
        float cellW = 72.0f;
        for (int f = 0; f < sport::BowlingLane::kTotalFrames; ++f) {
            Rectangle cell{sb.x + 12.0f + static_cast<float>(f) * cellW, sb.y + 8.0f, cellW - 6.0f, 54.0f};
            bool activeF = (f == lane.currentFrame && lane.phase != sport::BowlingPhase::Done);
            UIHelper::DrawPanel(cell, activeF ? Color{255, 248, 214, 255} : Color{238, 244, 252, 255},
                                activeF ? Palette::UI_GOLD : Color{166, 188, 214, 255}, 0.16f, activeF ? 2.2f : 1.4f);
            char fNum[8];
            std::snprintf(fNum, sizeof(fNum), "F%d", f + 1);
            UIHelper::DrawCenteredText(fNum, static_cast<int>(cell.x + cell.width * 0.5f), static_cast<int>(cell.y + 3.0f), 11, {92, 112, 138, 255});

            const auto& fr = lane.frames[f];
            char rBuf[32] = "-  -";
            if (fr.isStrike) {
                std::snprintf(rBuf, sizeof(rBuf), "  X");
            } else if (fr.isSpare) {
                std::snprintf(rBuf, sizeof(rBuf), "%d  /", fr.roll1);
            } else if (fr.roll1 >= 0 && fr.roll2 >= 0) {
                std::snprintf(rBuf, sizeof(rBuf), "%d  %d", fr.roll1, fr.roll2);
            } else if (fr.roll1 >= 0) {
                std::snprintf(rBuf, sizeof(rBuf), "%d  -", fr.roll1);
            }
            UIHelper::DrawCenteredOutlinedText(rBuf, static_cast<int>(cell.x + cell.width * 0.5f),
                                               static_cast<int>(cell.y + 18.0f), 14,
                                               fr.isStrike ? Palette::UI_GOLD : (fr.isSpare ? Palette::UI_GREEN : Color{44, 62, 88, 255}),
                                               Palette::INK, fr.isStrike || fr.isSpare ? 1 : 0);
            if (fr.completed) {
                char ptsBuf[12];
                std::snprintf(ptsBuf, sizeof(ptsBuf), "+%d", fr.frameScore);
                UIHelper::DrawCenteredText(ptsBuf, static_cast<int>(cell.x + cell.width * 0.5f),
                                           static_cast<int>(cell.y + 36.0f), 12, {48, 128, 72, 255});
            }
        }
        // Total score box on right of scoreboard
        Rectangle totBox{sb.x + 12.0f + 5.0f * cellW + 4.0f, sb.y + 8.0f, 108.0f, 54.0f};
        UIHelper::DrawPanel(totBox, Palette::UI_PANEL, pCol, 0.18f, 2.0f);
        UIHelper::DrawCenteredText("TOTAL", static_cast<int>(totBox.x + totBox.width * 0.5f), static_cast<int>(totBox.y + 4.0f), 11, Palette::UI_MUTED);
        char totBuf[12];
        std::snprintf(totBuf, sizeof(totBuf), "%d", lane.totalScore);
        UIHelper::DrawCenteredOutlinedText(totBuf, static_cast<int>(totBox.x + totBox.width * 0.5f),
                                           static_cast<int>(totBox.y + 20.0f), 26, Palette::UI_GOLD, Palette::INK, 2);

        // Lane Callout Pop-up (STRIKE!! / SPARE!! / GUTTER!)
        if (lane.calloutTimer > 0.0f && !lane.callout.empty()) {
            Rectangle pop{laneCenterX - 134.0f, 232.0f, 268.0f, 48.0f};
            UIHelper::DrawPanel(pop, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.45f, 2.8f);
            UIHelper::DrawCenteredOutlinedText(lane.callout.c_str(), static_cast<int>(laneCenterX),
                                               static_cast<int>(pop.y + 11.0f), 24, Palette::UI_GOLD, Palette::INK, 2);
        }
    }

    // Top bar
    Rectangle lobbyBtn{18.0f, 14.0f, 166.0f, 36.0f};
    UIHelper::DrawGlossyRect(lobbyBtn, input.IsMouseHovered(lobbyBtn) ? Color{210, 132, 74, 255} : Color{162, 102, 58, 255},
                             {108, 66, 34, 255}, {246, 210, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Ganti Cabang", static_cast<int>(lobbyBtn.x + lobbyBtn.width * 0.5f),
                                       static_cast<int>(lobbyBtn.y + 9.0f), 14, WHITE, Palette::INK, 1);

    UIHelper::DrawCenteredOutlinedText("BOLING CERIA  -  DUAL LANE 10 PIN", SCREEN_WIDTH / 2, 16, 24,
                                       Palette::UI_GOLD, Palette::INK, 2);
}

// ============================================================================
// 3. PANAHAN TARGET RENDERING (Wii Sports Resort 2P Archery)
// ============================================================================
void SportScene::DrawArchery(const InputManager& input) const {
    // Sunny island archery range meadow
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 320, {84, 188, 252, 255}, {214, 246, 255, 255});
    // Rolling hills
    DrawEllipse(220, 340, 340.0f, 110.0f, {104, 198, 104, 255});
    DrawEllipse(660, 330, 390.0f, 125.0f, {88, 186, 94, 255});
    DrawEllipse(1120, 345, 340.0f, 110.0f, {104, 198, 104, 255});
    DrawRectangleGradientV(0, 310, SCREEN_WIDTH, SCREEN_HEIGHT - 310, {118, 206, 96, 255}, {76, 162, 68, 255});

    // Center dividing meadow banner
    DrawLineEx({SCREEN_WIDTH * 0.5f, 116.0f}, {SCREEN_WIDTH * 0.5f, SCREEN_HEIGHT - 64.0f}, 3.0f, ColorAlpha(WHITE, 0.45f));

    // Wind indicator widget at top-center!
    float wx = archery_.GetWindX();
    float wy = archery_.GetWindY();
    float windMag = std::sqrt(wx * wx + wy * wy);
    Rectangle windBox{SCREEN_WIDTH * 0.5f - 140.0f, 88.0f, 280.0f, 52.0f};
    UIHelper::DrawPanel(windBox, ColorAlpha(Palette::UI_PANEL, 0.92f), {96, 214, 255, 255}, 0.40f, 2.2f);
    char wTxt[48];
    std::snprintf(wTxt, sizeof(wTxt), "RONDE %d/5  |  ANGIN %.1f m/s", archery_.GetRound(), windMag * 12.0f);
    UIHelper::DrawCenteredOutlinedText(wTxt, SCREEN_WIDTH / 2, static_cast<int>(windBox.y + 6.0f), 13, Palette::UI_GOLD, Palette::INK, 1);

    // Visual wind vector arrow (double-sided crisp chevron lines!)
    Vector2 wc{SCREEN_WIDTH * 0.5f, windBox.y + 34.0f};
    if (windMag < 0.02f) {
        UIHelper::DrawCenteredText("TENANG (0 ANGIN)", SCREEN_WIDTH / 2, static_cast<int>(wc.y - 6.0f), 12, Palette::UI_GREEN);
    } else {
        float ang = std::atan2(wy, wx);
        float len = 34.0f + windMag * 74.0f;
        Vector2 tip{wc.x + std::cos(ang) * len * 0.5f, wc.y + std::sin(ang) * len * 0.5f};
        Vector2 base{wc.x - std::cos(ang) * len * 0.5f, wc.y - std::sin(ang) * len * 0.5f};
        DrawLineEx(base, tip, 4.5f, {104, 224, 255, 255});
        Vector2 wing1{tip.x - std::cos(ang - 0.58f) * 12.0f, tip.y - std::sin(ang - 0.58f) * 12.0f};
        Vector2 wing2{tip.x - std::cos(ang + 0.58f) * 12.0f, tip.y - std::sin(ang + 0.58f) * 12.0f};
        DrawLineEx(tip, wing1, 4.0f, Palette::UI_GOLD);
        DrawLineEx(tip, wing2, 4.0f, Palette::UI_GOLD);
        DrawCircleV(tip, 2.6f, Palette::UI_GOLD);
    }

    const auto& archers = archery_.GetArchers();
    for (int i = 0; i < 2; ++i) {
        const auto& a = archers[i];
        Color pCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Vector2 targetCenter = ProjectArcheryTarget(i, archery_.GetTargetX(), archery_.GetTargetY());

        // Draw Olympic Bullseye Target
        DrawOlympicTarget(targetCenter, 148.0f);

        // Draw all stuck arrows on this target!
        for (const auto& sa : a.stuckArrows) {
            Vector2 ap = ProjectArcheryTarget(i, archery_.GetTargetX() + sa.x, archery_.GetTargetY() + sa.y);
            DrawStuckArrow(ap, pCol);
        }

        // In-flight arcing arrow
        if (a.state == sport::ArcherState::ArrowInFlight) {
            float t = a.arrowFlightT;
            Vector2 startP = ProjectArcheryTarget(i, a.arrowStartX, a.arrowStartY + 0.45f);
            Vector2 endP = ProjectArcheryTarget(i, a.arrowTargetX, a.arrowTargetY);
            float arcLift = std::sin(t * kPi) * 62.0f;
            Vector2 cur{startP.x + (endP.x - startP.x) * t, startP.y + (endP.y - startP.y) * t - arcLift};
            float sc = 1.6f - 0.7f * t;
            DrawLineEx(cur, {cur.x + 14.0f * sc, cur.y - 18.0f * sc}, 5.0f * sc, Palette::INK);
            DrawLineEx(cur, {cur.x + 14.0f * sc, cur.y - 18.0f * sc}, 2.8f * sc, pCol);
            DrawCircleV(cur, 4.5f * sc, Palette::UI_GOLD);
        }

        // Crosshair Aim Reticle during Aiming & Drawing
        if (a.state == sport::ArcherState::Aiming || a.state == sport::ArcherState::Drawing) {
            Vector2 aimP = ProjectArcheryTarget(i, a.aimX, a.aimY);
            float ringR = (a.state == sport::ArcherState::Drawing) ? (32.0f - a.drawProgress * 18.0f) : 34.0f;
            Color retCol = (a.steadyTimer > 0.0f) ? Color{102, 246, 174, 255}
                                                  : ((a.drawProgress > 0.82f) ? Palette::UI_GOLD : pCol);
            DrawRing(aimP, ringR - 3.5f, ringR, 0.0f, 360.0f, 28, Palette::INK);
            DrawRing(aimP, ringR - 2.5f, ringR - 0.5f, 0.0f, 360.0f, 28, retCol);

            // Power progress arc + helpful subtle wind-drift preview dot while drawing!
            if (a.state == sport::ArcherState::Drawing) {
                DrawRing(aimP, ringR + 3.0f, ringR + 8.0f, -90.0f, -90.0f + a.drawProgress * 360.0f, 28, Palette::UI_GOLD);
                float pw = std::clamp(a.drawProgress, 0.25f, 1.0f);
                float wf = 0.92f - 0.35f * pw;
                float dr = (1.0f - pw) * 0.14f;
                float estX = a.aimX + wx * wf;
                float estY = a.aimY + wy * wf + dr;
                Vector2 estP = ProjectArcheryTarget(i, estX, estY);
                bool bullseyeLock = (estX * estX + estY * estY <= 0.16f * 0.16f);
                DrawLineEx(aimP, estP, 1.8f, ColorAlpha(Palette::UI_GOLD, 0.55f));
                DrawCircleV(estP, 5.2f, ColorAlpha(Palette::INK, 0.65f));
                DrawCircleV(estP, 3.6f, ColorAlpha(bullseyeLock ? Palette::UI_GREEN : Palette::UI_GOLD, 0.92f));
                if (bullseyeLock) {
                    float bp = 1.0f + 0.15f * std::sin(elapsedTime_ * 14.0f);
                    DrawRing(estP, 9.0f * bp, 12.5f * bp, 0.0f, 360.0f, 20, Palette::UI_GOLD);
                    UIHelper::DrawCenteredOutlinedText("CRITICAL +10!", static_cast<int>(estP.x),
                                                       static_cast<int>(estP.y - 24.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
                }
            }
            DrawLineEx({aimP.x - 10.0f, aimP.y}, {aimP.x + 10.0f, aimP.y}, 2.4f, retCol);
            DrawLineEx({aimP.x, aimP.y - 10.0f}, {aimP.x, aimP.y + 10.0f}, 2.4f, retCol);
            DrawCircleV(aimP, 3.0f, WHITE);
        }

        // Player Archer Scoreboard Card
        float panelX = (i == 0) ? 204.0f : (SCREEN_WIDTH - 468.0f);
        Rectangle pCard{panelX, 12.0f, 264.0f, 64.0f};
        UIHelper::DrawGlossyRect(pCard, WHITE, {230, 242, 252, 255}, pCol, 0.30f, 2.6f);
        CharacterRenderer::DrawPortrait((i == 0) ? PlayerId::Tupi : PlayerId::Rara, {pCard.x + 36.0f, pCard.y + 32.0f}, 22.0f);
        UIHelper::DrawOutlinedText((i == 0) ? "TUPI" : "RARA", static_cast<int>(pCard.x + 68.0f), static_cast<int>(pCard.y + 8.0f),
                                   18, pCol, Palette::INK, 1);
        const char* stTxt = (a.state == sport::ArcherState::Drawing) ? "TARIK BUSUR..."
                            : ((a.state == sport::ArcherState::Landed) ? "MENUNGGU..." : "BIDIK TARGET!");
        UIHelper::DrawTextSmooth(stTxt, static_cast<int>(pCard.x + 68.0f), static_cast<int>(pCard.y + 34.0f), 13, {72, 92, 118, 255});

        char scBuf[12];
        std::snprintf(scBuf, sizeof(scBuf), "%d", a.totalScore);
        UIHelper::DrawCenteredOutlinedText(scBuf, static_cast<int>(pCard.x + pCard.width - 36.0f),
                                           static_cast<int>(pCard.y + 16.0f), 30, Palette::UI_GOLD, Palette::INK, 2);

        // Standing archer mascot at lower corner
        CharacterVisualState vs;
        vs.pos = {(i == 0) ? 94.0f : (SCREEN_WIDTH - 94.0f), 620.0f};
        vs.facing = {(i == 0) ? 0.6f : -0.6f, -0.4f};
        vs.walkPhase = elapsedTime_ * 2.5f;
        vs.scale = 1.05f;
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter((i == 0) ? PlayerId::Tupi : PlayerId::Rara, vs);

        // Callout popup (BULLSEYE 10!! / TEPAT +8!)
        if (a.calloutTimer > 0.0f && !a.callout.empty()) {
            float cx = (i == 0) ? 336.0f : 944.0f;
            Rectangle pop{cx - 126.0f, 162.0f, 252.0f, 44.0f};
            UIHelper::DrawPanel(pop, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.45f, 2.6f);
            UIHelper::DrawCenteredOutlinedText(a.callout.c_str(), static_cast<int>(cx), static_cast<int>(pop.y + 10.0f),
                                               22, Palette::UI_GOLD, Palette::INK, 2);
        }
    }

    // Top-left back to sports hall lobby button
    Rectangle lobbyBtn{18.0f, 14.0f, 166.0f, 36.0f};
    UIHelper::DrawGlossyRect(lobbyBtn, input.IsMouseHovered(lobbyBtn) ? Color{210, 132, 74, 255} : Color{162, 102, 58, 255},
                             {108, 66, 34, 255}, {246, 210, 152, 240}, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Ganti Cabang", static_cast<int>(lobbyBtn.x + lobbyBtn.width * 0.5f),
                                       static_cast<int>(lobbyBtn.y + 9.0f), 14, WHITE, Palette::INK, 1);

    UIHelper::DrawCenteredOutlinedText("PANAHAN TARGET", SCREEN_WIDTH / 2, 18, 26, Palette::UI_GOLD, Palette::INK, 2);

    // Bottom hint
    Rectangle foot{SCREEN_WIDTH * 0.5f - 460.0f, SCREEN_HEIGHT - 54.0f, 920.0f, 40.0f};
    UIHelper::DrawPanel(foot, ColorAlpha(Palette::UI_PANEL, 0.90f), {96, 214, 255, 220}, 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("P1: WASD Bidik | Tahan & Lepas F/[X] Panah | G/[Kotak] Fokus   ||   P2: Panah Bidik | Tahan K/[X] | L/[Kotak] Fokus",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 41, 13, WHITE, Palette::INK, 1);
}

// ============================================================================
// MATCH OVER CELEBRATION OVERLAY
// ============================================================================
void SportScene::DrawMatchOver(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.66f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 310.0f, 88.0f, 620.0f, 544.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.10f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GOLD, 0.10f, 3.2f);

    const char* title = (matchWinner_ == 0) ? "TUPI JUARA OLAHRAGA!!"
                        : ((matchWinner_ == 1) ? "RARA JUARA OLAHRAGA!!" : "PERTANDINGAN SERI!!");
    Color titleCol = (matchWinner_ == 0) ? Palette::TUPI_PRIMARY
                     : ((matchWinner_ == 1) ? Palette::RARA_PRIMARY : Palette::UI_GOLD);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, modal.y + 44.0f}, 1.0f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, modal.y + 44.0f}, 1.0f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText(title, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 24.0f), 28, titleCol, Palette::INK, 2);

    if (matchWinner_ == 0 || matchWinner_ == 1) {
        CharacterRenderer::DrawPortrait((matchWinner_ == 0) ? PlayerId::Tupi : PlayerId::Rara,
                                        {SCREEN_WIDTH * 0.5f, modal.y + 112.0f}, 36.0f);
    } else {
        CharacterRenderer::DrawPortrait(PlayerId::Tupi, {SCREEN_WIDTH * 0.5f - 48.0f, modal.y + 112.0f}, 30.0f);
        CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH * 0.5f + 48.0f, modal.y + 112.0f}, 30.0f);
    }

    char scoreLine[96];
    if (selectedSport_ == sport::SportEventType::Tennis) {
        std::snprintf(scoreLine, sizeof(scoreLine), "Tenis Taman: Tupi %d - %d Rara  |  Reli Terbaik: %d",
                      tennis_.GetPlayers()[0].score, tennis_.GetPlayers()[1].score, tennis_.GetBestRally());
    } else if (selectedSport_ == sport::SportEventType::Bowling) {
        std::snprintf(scoreLine, sizeof(scoreLine), "Boling Ceria: Tupi %d Poin  -  Rara %d Poin",
                      bowling_.GetLanes()[0].totalScore, bowling_.GetLanes()[1].totalScore);
    } else {
        std::snprintf(scoreLine, sizeof(scoreLine), "Panahan Target: Tupi %d Poin  -  Rara %d Poin",
                      archery_.GetArchers()[0].totalScore, archery_.GetArchers()[1].totalScore);
    }
    UIHelper::DrawCenteredOutlinedText(scoreLine, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 168.0f),
                                       17, Palette::UI_GOLD, Palette::INK, 1);

    // Persistent 2P Rivalry Scoreboard + Shared Bintang Taman Reward Pill!
    const auto& save = SaveManager::Get();
    char rivalBuf[64], starBuf[64];
    std::snprintf(rivalBuf, sizeof(rivalBuf), "TUPI %d  -  %d RARA", statTupiWins_, statRaraWins_);
    int earned = (matchWinner_ == -1) ? 10 : 15;
    std::snprintf(starBuf, sizeof(starBuf), "+%d BINTANG! (Total: %d)", earned, save.playgroundStars);
    UIHelper::DrawStatPill({modal.x + 28.0f, modal.y + 216.0f, 276.0f, 48.0f}, "RIVALITAS OLAHRAGA", rivalBuf, titleCol);
    UIHelper::DrawStatPill({modal.x + 316.0f, modal.y + 216.0f, 276.0f, 48.0f}, "HADIAH BINTANG TAMAN", starBuf, Palette::UI_GOLD);

    const char* labels[3] = {"MAIN LAGI (REMATCH)", "PILIH OLAHRAGA LAIN", "KEMBALI KE TAMAN"};
    const Color accents[3] = {Palette::UI_GREEN, {66, 178, 248, 255}, Palette::TUPI_PRIMARY};
    for (int i = 0; i < 3; ++i) {
        Rectangle b{modal.x + 84.0f, modal.y + 332.0f + static_cast<float>(i) * 62.0f, modal.width - 168.0f, 50.0f};
        UIHelper::DrawMenuButton(b, labels[i], matchOverSelection_ == i, accents[i], elapsedTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 24.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
