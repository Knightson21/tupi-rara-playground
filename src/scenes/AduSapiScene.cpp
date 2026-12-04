#include "scenes/AduSapiScene.hpp"

#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace adusapi;

AduSapiScene::AduSapiScene() {
    Reset();
}

void AduSapiScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void AduSapiScene::Reset() {
    sim_.Reset(0);
    particles_.Clear();
    floatingTexts_.clear();

    float startY = AduSapiSimulation::GetLaneCenterY(2);
    charDisplayY_ = {startY, startY};
    charAnimPhase_ = {0.0f, 0.8f};
    charEmoteTimer_ = {0.0f, 0.0f};
    charHop_ = {0.0f, 0.0f};
    displayHp_ = {static_cast<float>(MAX_HP), static_cast<float>(MAX_HP)};

    elapsedTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    clashSparkTimer_ = 0.0f;
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    victorySelection_ = 0;
}

void AduSapiScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    particles_.Update(dt);

    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    }

    // Update floating texts
    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos.x += ft.vel.x * dt;
        ft.pos.y += ft.vel.y * dt;
        ft.vel.y *= std::pow(0.92f, dt * 60.0f);
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end());

    // Smooth HP bar interpolation
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        float targetHp = static_cast<float>(sim_.GetPlayer(static_cast<PlayerId>(i)).hp);
        displayHp_[i] += (targetHp - displayHp_[i]) * std::min(1.0f, dt * 10.0f);
    }

    if (sim_.IsGameOver()) {
        if (!resultRecorded_) {
            manager.RecordAduSapiWin(sim_.GetWinner());
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
        }
        // Celebratory confetti
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color confettiColors[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Color col = confettiColors[GetRandomValue(0, 3)];
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 140.0f};
            particles_.EmitBurst(pos, col, 6, 40.0f, 160.0f, 4.0f, 7.0f, 1.1f, ParticleShape::Square);
            confettiTimer_ = 0.22f;
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateVictoryMenu(input, manager);
        return;
    }

    // Handle player controls (both Gamepad and Keyboard fallback via InputManager)
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        const PlayerInputState& pIn = input.GetState(pid);

        if (pIn.upPressed) {
            sim_.MoveLaneSelection(pid, -1);
        }
        if (pIn.downPressed) {
            sim_.MoveLaneSelection(pid, +1);
        }
        if (pIn.action1Pressed) {
            if (sim_.TrySpawnCow(pid)) {
                charHop_[i] = 16.0f;
            }
        }
        if (pIn.action2Pressed) {
            if (sim_.TryActivateBoost(pid)) {
                charEmoteTimer_[i] = 1.0f;
            }
        }

        // Animate side character smoothly to selected lane
        float targetY = AduSapiSimulation::GetLaneCenterY(sim_.GetPlayer(pid).selectedLane) + 18.0f;
        charDisplayY_[i] += (targetY - charDisplayY_[i]) * std::min(1.0f, dt * 16.0f);
        charAnimPhase_[i] += dt * 1.4f;
        charEmoteTimer_[i] = std::max(0.0f, charEmoteTimer_[i] - dt);
        charHop_[i] = std::max(0.0f, charHop_[i] - dt * 95.0f);
    }

    sim_.Update(dt);
    ProcessSimEvents();

    // Emit clash dust/sparks on active pushing collisions
    clashSparkTimer_ -= dt;
    if (clashSparkTimer_ <= 0.0f && !sim_.GetActiveClashes().empty()) {
        for (const auto& clash : sim_.GetActiveClashes()) {
            Vector2 p{clash.seamX, AduSapiSimulation::GetLaneCenterY(clash.lane)};
            Color sparkCol = (clash.pushDir > 0) ? Palette::TUPI_PRIMARY
                           : (clash.pushDir < 0) ? Palette::RARA_PRIMARY
                                                 : Palette::UI_GOLD;
            particles_.EmitBurst(p, sparkCol, 3, 35.0f, 110.0f, 2.5f, 5.0f, 0.30f, ParticleShape::Star);
            particles_.EmitDust({p.x, p.y + 18.0f}, {226, 206, 174, 180}, 2);
        }
        clashSparkTimer_ = 0.11f;
    }
}

void AduSapiScene::ProcessSimEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        float laneY = AduSapiSimulation::GetLaneCenterY(ev.lane);
        bool isTupi = (ev.actor == PlayerId::Tupi);
        Color actorCol = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        switch (ev.type) {
            case SimEventType::CowSpawned:
                particles_.EmitDust({ev.x, laneY + 14.0f}, {244, 232, 204, 210}, 5);
                break;

            case SimEventType::GoalBreached: {
                particles_.EmitBurst({ev.x, laneY}, actorCol, 18, 60.0f, 230.0f, 4.0f, 8.5f, 0.55f, ParticleShape::Star);
                particles_.EmitRing({ev.x, laneY}, Palette::UI_RED, 10.0f, 64.0f, 0.4f);

                FloatingText ft;
                ft.pos = {ev.x + (ev.victim == PlayerId::Rara ? -36.0f : 36.0f), laneY - 24.0f};
                ft.vel = {0.0f, -72.0f};
                ft.text = "-" + std::to_string(ev.value) + " HP!";
                ft.color = Palette::UI_RED;
                ft.fontSize = (ev.value >= 35) ? 30 : 24;
                ft.maxLife = 1.0f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);

                shakeTimer_ = (ev.value >= 35) ? 0.32f : 0.20f;
                shakeIntensity_ = (ev.value >= 35) ? 9.0f : 5.5f;
                break;
            }

            case SimEventType::CowEjected:
                particles_.EmitDust({ev.x, laneY}, {235, 224, 198, 220}, 8);
                break;

            case SimEventType::BoostActivated: {
                particles_.EmitBurst({ev.x, laneY}, Palette::UI_GOLD, 22, 65.0f, 210.0f, 4.0f, 8.0f, 0.6f, ParticleShape::Star);
                particles_.EmitRing({ev.x, laneY}, Palette::UI_GOLD, 12.0f, 72.0f, 0.45f);

                FloatingText ft;
                ft.pos = {ev.x + (isTupi ? 75.0f : -75.0f), laneY - 38.0f};
                ft.vel = {0.0f, -55.0f};
                ft.text = "BOOST +3!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 26;
                ft.maxLife = 1.1f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }
        }
    }
}

void AduSapiScene::UpdateVictoryMenu(const InputManager& input, SceneManager& manager) {
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        victorySelection_ = 1 - victorySelection_;
    }

    if (input.IsAnyConfirmPressed()) {
        if (victorySelection_ == 0) {
            Reset();
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void AduSapiScene::Draw(const InputManager& input) const {
    ClearBackground({34, 46, 54, 255});

    // Subtle camera shake offset on heavy barn impact
    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.32f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    Camera2D cam{};
    cam.offset = shakeOffset;
    cam.zoom = 1.0f;

    BeginMode2D(cam);
    DrawArena();

    // Draw cows sorted by lane (top to bottom) so overlap looks layered cleanly
    bool tupiBoosted = sim_.GetPlayer(PlayerId::Tupi).boostTimer > 0.0f;
    bool raraBoosted = sim_.GetPlayer(PlayerId::Rara).boostTimer > 0.0f;
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        for (const auto& cow : sim_.GetCows()) {
            if (cow.lane == lane) {
                bool boosted = (cow.owner == PlayerId::Tupi) ? tupiBoosted : raraBoosted;
                DrawCow(cow, boosted);
            }
        }
    }

    DrawSideCharacters();
    particles_.Draw();
    DrawClashBadges();
    DrawFloatingTexts();
    EndMode2D();

    DrawHUD(input);

    if (sim_.IsGameOver()) {
        DrawVictoryOverlay();
    }
}

void AduSapiScene::DrawArena() const {
    const float arenaH = LANE_COUNT * LANE_HEIGHT;
    const float arenaW = LANE_RIGHT_X - LANE_LEFT_X;

    // Sky/top backdrop behind HUD
    DrawRectangle(0, 0, SCREEN_WIDTH, static_cast<int>(LANE_TOP_Y), {36, 52, 68, 255});
    // Bottom backdrop behind footer
    DrawRectangle(0, static_cast<int>(LANE_TOP_Y + arenaH), SCREEN_WIDTH,
                  SCREEN_HEIGHT - static_cast<int>(LANE_TOP_Y + arenaH), {32, 42, 54, 255});

    // Left (Tupi) and Right (Rara) barn pads
    const auto& tupi = sim_.GetPlayer(PlayerId::Tupi);
    const auto& rara = sim_.GetPlayer(PlayerId::Rara);

    Color tupiBarnBg = (tupi.hurtFlash > 0.05f)
        ? ColorLerp({76, 54, 42, 255}, Palette::UI_RED, tupi.hurtFlash * 0.7f)
        : Color{76, 54, 42, 255};
    Color raraBarnBg = (rara.hurtFlash > 0.05f)
        ? ColorLerp({74, 46, 66, 255}, Palette::UI_RED, rara.hurtFlash * 0.7f)
        : Color{74, 46, 66, 255};

    DrawRectangle(0, static_cast<int>(LANE_TOP_Y), static_cast<int>(LANE_LEFT_X), static_cast<int>(arenaH), tupiBarnBg);
    DrawRectangle(static_cast<int>(LANE_RIGHT_X), static_cast<int>(LANE_TOP_Y),
                  SCREEN_WIDTH - static_cast<int>(LANE_RIGHT_X), static_cast<int>(arenaH), raraBarnBg);

    // Subtle wooden plank lines inside barns
    for (int i = 0; i < LANE_COUNT; ++i) {
        float y = LANE_TOP_Y + i * LANE_HEIGHT;
        DrawLineEx({0.0f, y}, {LANE_LEFT_X, y}, 2.0f, ColorAlpha(BLACK, 0.2f));
        DrawLineEx({LANE_RIGHT_X, y}, {static_cast<float>(SCREEN_WIDTH), y}, 2.0f, ColorAlpha(BLACK, 0.2f));
    }

    // 5 Horizontal Pasture Lanes
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        float y = LANE_TOP_Y + lane * LANE_HEIGHT;
        Color grassA = (lane % 2 == 0) ? Color{118, 196, 102, 255} : Color{106, 184, 92, 255};
        Color grassB = (lane % 2 == 0) ? Color{110, 188, 96, 255} : Color{98, 176, 86, 255};

        DrawRectangle(static_cast<int>(LANE_LEFT_X), static_cast<int>(y),
                      static_cast<int>(arenaW), static_cast<int>(LANE_HEIGHT), grassA);

        // Subtle mowed vertical turf stripes
        constexpr int stripeW = 92;
        for (int sx = static_cast<int>(LANE_LEFT_X); sx < static_cast<int>(LANE_RIGHT_X); sx += stripeW * 2) {
            int w = std::min(stripeW, static_cast<int>(LANE_RIGHT_X) - sx);
            DrawRectangle(sx, static_cast<int>(y), w, static_cast<int>(LANE_HEIGHT), grassB);
        }

        // Dirt hooves track down center of lane
        DrawRectangle(static_cast<int>(LANE_LEFT_X), static_cast<int>(y + LANE_HEIGHT * 0.34f),
                      static_cast<int>(arenaW), static_cast<int>(LANE_HEIGHT * 0.32f),
                      ColorAlpha(Palette::PATH_BASE, 0.28f));

        // Selected lane highlights for Tupi & Rara
        if (tupi.selectedLane == lane) {
            DrawRectangleGradientH(static_cast<int>(LANE_LEFT_X), static_cast<int>(y + 4),
                                   240, static_cast<int>(LANE_HEIGHT - 8),
                                   ColorAlpha(Palette::TUPI_PRIMARY, 0.34f), ColorAlpha(Palette::TUPI_PRIMARY, 0.0f));
            // Arrow indicator on Tupi's gate
            float cy = y + LANE_HEIGHT * 0.5f;
            float pulse = std::sin(elapsedTime_ * 8.0f) * 3.5f;
            DrawTriangle({LANE_LEFT_X + 26.0f + pulse, cy},
                         {LANE_LEFT_X + 6.0f + pulse, cy - 14.0f},
                         {LANE_LEFT_X + 6.0f + pulse, cy + 14.0f}, Palette::TUPI_PRIMARY);
        }
        if (rara.selectedLane == lane) {
            DrawRectangleGradientH(static_cast<int>(LANE_RIGHT_X - 240), static_cast<int>(y + 4),
                                   240, static_cast<int>(LANE_HEIGHT - 8),
                                   ColorAlpha(Palette::RARA_PRIMARY, 0.0f), ColorAlpha(Palette::RARA_PRIMARY, 0.34f));
            float cy = y + LANE_HEIGHT * 0.5f;
            float pulse = std::sin(elapsedTime_ * 8.0f) * 3.5f;
            DrawTriangle({LANE_RIGHT_X - 26.0f - pulse, cy},
                         {LANE_RIGHT_X - 6.0f - pulse, cy + 14.0f},
                         {LANE_RIGHT_X - 6.0f - pulse, cy - 14.0f}, Palette::RARA_PRIMARY);
        }

        // Lane number markers subtly near edges
        char laneNum[8];
        std::snprintf(laneNum, sizeof(laneNum), "%d", lane + 1);
        DrawText(laneNum, static_cast<int>(LANE_LEFT_X + 8), static_cast<int>(y + 8), 14, ColorAlpha(WHITE, 0.45f));
        DrawText(laneNum, static_cast<int>(LANE_RIGHT_X - 18), static_cast<int>(y + 8), 14, ColorAlpha(WHITE, 0.45f));
    }

    // Midfield dashed line
    float midX = (LANE_LEFT_X + LANE_RIGHT_X) * 0.5f;
    for (float y = LANE_TOP_Y + 6.0f; y < LANE_TOP_Y + arenaH - 6.0f; y += 22.0f) {
        DrawRectangle(static_cast<int>(midX - 2), static_cast<int>(y), 4, 12, ColorAlpha(WHITE, 0.35f));
    }

    // Wooden fence rails separating all 5 lanes + top/bottom borders
    for (int i = 0; i <= LANE_COUNT; ++i) {
        float y = LANE_TOP_Y + i * LANE_HEIGHT;
        float thickness = (i == 0 || i == LANE_COUNT) ? 8.0f : 5.0f;
        DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(y - thickness * 0.5f),
                      static_cast<int>(arenaW + 12), static_cast<int>(thickness), Palette::WOOD_DARK);
        DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(y - thickness * 0.5f),
                      static_cast<int>(arenaW + 12), static_cast<int>(thickness * 0.55f), Palette::WOOD_LIGHT);

        // Fence posts
        for (float px = LANE_LEFT_X; px <= LANE_RIGHT_X + 1.0f; px += 113.0f) {
            DrawRectangle(static_cast<int>(px - 3), static_cast<int>(y - 6), 6, 12, Palette::WOOD_DARK);
        }
    }

    // Goal lines (Barn gates)
    DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(LANE_TOP_Y), 8, static_cast<int>(arenaH), Palette::TUPI_PRIMARY);
    DrawRectangle(static_cast<int>(LANE_RIGHT_X - 2), static_cast<int>(LANE_TOP_Y), 8, static_cast<int>(arenaH), Palette::RARA_PRIMARY);

    // Boost border glow along barn if player is currently boosting
    if (tupi.boostTimer > 0.0f) {
        float pulse = 0.45f + 0.35f * std::sin(elapsedTime_ * 16.0f);
        DrawRectangleLinesEx({4.0f, LANE_TOP_Y + 4.0f, LANE_LEFT_X - 10.0f, arenaH - 8.0f}, 5.0f, ColorAlpha(Palette::UI_GOLD, pulse));
    }
    if (rara.boostTimer > 0.0f) {
        float pulse = 0.45f + 0.35f * std::sin(elapsedTime_ * 16.0f);
        DrawRectangleLinesEx({LANE_RIGHT_X + 6.0f, LANE_TOP_Y + 4.0f, SCREEN_WIDTH - LANE_RIGHT_X - 10.0f, arenaH - 8.0f}, 5.0f, ColorAlpha(Palette::UI_GOLD, pulse));
    }
}

void AduSapiScene::DrawCow(const CowEntity& cow, bool boosted) const {
    const float dir = (cow.owner == PlayerId::Tupi) ? 1.0f : -1.0f;
    const bool isTupi = (cow.owner == PlayerId::Tupi);
    const Color teamPrimary = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color teamAccent  = isTupi ? Palette::TUPI_ACCENT : Palette::RARA_ACCENT;
    const Color spotColor   = isTupi ? Color{122, 68, 38, 255} : Color{76, 44, 72, 255};

    float laneY = AduSapiSimulation::GetLaneCenterY(cow.lane);
    float bodyW = cow.halfWidth * 1.78f;
    float bodyH = (cow.type == CowType::Small) ? 26.0f : (cow.type == CowType::Medium ? 36.0f : 48.0f);

    float bob = std::fabs(std::sin(cow.animPhase)) * (cow.isClashing ? 2.5f : 4.5f);
    float jitterX = cow.isBeingPushed ? std::sin(elapsedTime_ * 45.0f + cow.id) * 1.8f : 0.0f;
    Vector2 c{cow.x + jitterX, laneY + 6.0f - bob};

    // Boost golden aura behind cow
    if (boosted) {
        float pulse = 1.0f + 0.12f * std::sin(elapsedTime_ * 18.0f + cow.id);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - 4.0f),
                    cow.halfWidth * 1.18f * pulse, bodyH * 0.72f * pulse, ColorAlpha(Palette::UI_GOLD, 0.34f));
        // Speed lines behind boosted cow
        for (int s = -1; s <= 1; ++s) {
            float ly = c.y - 4.0f + s * (bodyH * 0.28f);
            DrawLineEx({c.x - dir * (cow.halfWidth + 4.0f), ly},
                       {c.x - dir * (cow.halfWidth + 20.0f), ly}, 2.5f, ColorAlpha(Palette::UI_GOLD, 0.75f));
        }
    }

    // Ground shadow
    DrawEllipse(static_cast<int>(cow.x), static_cast<int>(laneY + bodyH * 0.42f + 4.0f),
                cow.halfWidth * 0.92f, 7.5f, ColorAlpha(BLACK, 0.25f));

    // Animated legs
    float stride = std::sin(cow.animPhase) * 6.0f;
    float legH = (cow.type == CowType::Large) ? 14.0f : 11.0f;
    float legW = (cow.type == CowType::Large) ? 7.0f : 5.0f;
    Color hoofCol = {46, 38, 36, 255};
    float legY = c.y + bodyH * 0.28f;

    DrawRectangleRounded({c.x - bodyW * 0.34f + stride * 0.6f, legY, legW, legH}, 0.4f, 4, hoofCol);
    DrawRectangleRounded({c.x - bodyW * 0.16f - stride * 0.6f, legY, legW, legH}, 0.4f, 4, hoofCol);
    DrawRectangleRounded({c.x + bodyW * 0.12f - stride * 0.6f, legY, legW, legH}, 0.4f, 4, hoofCol);
    DrawRectangleRounded({c.x + bodyW * 0.28f + stride * 0.6f, legY, legW, legH}, 0.4f, 4, hoofCol);

    // Tail swishing at rear
    float tailX = c.x - dir * (bodyW * 0.48f);
    float tailWag = std::sin(cow.animPhase * 1.4f) * 5.0f;
    DrawLineEx({tailX, c.y - bodyH * 0.12f}, {tailX - dir * 10.0f, c.y + 4.0f + tailWag}, 3.0f, {235, 228, 218, 255});
    DrawCircleV({tailX - dir * 10.5f, c.y + 4.5f + tailWag}, 3.5f, spotColor);

    // Main cow torso
    Color bodyBase = (cow.type == CowType::Large) ? Color{248, 240, 226, 255} : Color{252, 249, 244, 255};
    Rectangle torso{c.x - bodyW * 0.5f, c.y - bodyH * 0.55f, bodyW, bodyH};
    DrawRectangleRounded(torso, 0.52f, 10, bodyBase);

    // Distinctive cow spots
    DrawCircleV({c.x - dir * bodyW * 0.15f, c.y - bodyH * 0.14f}, bodyH * 0.24f, spotColor);
    DrawCircleV({c.x + dir * bodyW * 0.08f, c.y + bodyH * 0.04f}, bodyH * 0.18f, spotColor);

    // Team saddle/bandana so Tupi vs Rara ownership is unmistakable at a glance!
    if (cow.type == CowType::Large) {
        // Battle saddle blanket on Big Bull
        Rectangle saddle{c.x - bodyW * 0.28f, c.y - bodyH * 0.55f, bodyW * 0.56f, bodyH * 0.55f};
        DrawRectangleRounded(saddle, 0.35f, 6, teamPrimary);
        DrawRectangleRoundedLinesEx(saddle, 0.35f, 6, 2.0f, Palette::UI_GOLD);
    } else if (cow.type == CowType::Medium) {
        // Team collar + cowbell
        DrawRectangleRounded({c.x + dir * bodyW * 0.18f - 4.0f, c.y - bodyH * 0.52f, 8.0f, bodyH * 0.92f}, 0.5f, 4, teamPrimary);
        DrawCircleV({c.x + dir * bodyW * 0.22f, c.y + bodyH * 0.38f}, 4.5f, Palette::UI_GOLD);
    } else {
        // Team scarf/bandana on Small Calf
        DrawRectangleRounded({c.x + dir * bodyW * 0.16f - 4.0f, c.y - bodyH * 0.46f, 8.0f, bodyH * 0.82f}, 0.5f, 4, teamPrimary);
    }

    DrawRectangleRoundedLinesEx(torso, 0.52f, 10, 2.0f, ColorAlpha(spotColor, 0.7f));

    // Head (lowered slightly forward when clashing!)
    float headScale = (cow.type == CowType::Small) ? 0.78f : (cow.type == CowType::Medium ? 1.0f : 1.24f);
    float headPushY = cow.isClashing ? 4.5f : -2.0f;
    Vector2 head{c.x + dir * (bodyW * 0.44f), c.y - bodyH * 0.12f + headPushY};

    // Horns (size reflects cow tier!)
    float hornLen = (cow.type == CowType::Small) ? 7.0f : (cow.type == CowType::Medium ? 12.0f : 18.0f);
    Color hornCol = (cow.type == CowType::Large) ? Palette::UI_GOLD : Color{226, 200, 152, 255};
    DrawTriangle(
        {head.x + dir * (hornLen * 0.9f), head.y - 12.0f * headScale - hornLen * 0.45f},
        {head.x - dir * 3.0f, head.y - 9.0f * headScale},
        {head.x + dir * 4.0f, head.y - 6.0f * headScale},
        hornCol);

    // Head base
    DrawCircleV(head, 12.5f * headScale, bodyBase);
    DrawCircleLinesV(head, 12.5f * headScale, ColorAlpha(spotColor, 0.7f));

    // Team ear
    DrawEllipse(static_cast<int>(head.x - dir * 6.5f * headScale), static_cast<int>(head.y - 5.5f * headScale),
                5.5f * headScale, 3.0f * headScale, teamAccent);

    // Pink muzzle
    Vector2 muzzle{head.x + dir * 7.5f * headScale, head.y + 4.0f * headScale};
    DrawEllipse(static_cast<int>(muzzle.x), static_cast<int>(muzzle.y),
                7.2f * headScale, 5.5f * headScale, {248, 174, 186, 255});
    DrawCircleV({muzzle.x + dir * 2.5f * headScale, muzzle.y - 0.5f}, 1.7f * headScale, {118, 52, 68, 255});

    // Brass nose ring on Sapi Besar!
    if (cow.type == CowType::Large) {
        DrawCircleLinesV({muzzle.x + dir * 4.0f, muzzle.y + 4.5f}, 4.5f, Palette::UI_GOLD);
    }

    // Expressive eye (determined brow when clashing, wide/worried when being pushed!)
    Vector2 eye{head.x + dir * 3.8f * headScale, head.y - 3.5f * headScale};
    DrawCircleV(eye, 3.2f * headScale, WHITE);
    DrawCircleV({eye.x + dir * 0.9f * headScale, eye.y}, 2.0f * headScale, {30, 26, 32, 255});
    if (cow.isClashing && !cow.isBeingPushed) {
        DrawLineEx({eye.x - dir * 4.0f, eye.y - 5.5f}, {eye.x + dir * 4.5f, eye.y - 2.5f}, 2.4f, spotColor);
    } else if (cow.isBeingPushed) {
        // Sweat drop!
        DrawCircleV({head.x - dir * 4.0f, head.y - 12.0f * headScale}, 3.0f, {110, 210, 255, 230});
    }

    // Compact Weight Badge centered on torso
    char wBuf[8];
    std::snprintf(wBuf, sizeof(wBuf), "%d", cow.weight);
    Vector2 badgePos{c.x - dir * 2.0f, c.y - bodyH * 0.20f};
    DrawCircleV(badgePos, 9.5f, teamPrimary);
    DrawCircleLinesV(badgePos, 9.5f, WHITE);
    UIHelper::DrawCenteredText(wBuf, static_cast<int>(badgePos.x), static_cast<int>(badgePos.y - 6.0f), 13, WHITE);
}

void AduSapiScene::DrawMiniCowIcon(Vector2 center, CowType type, PlayerId owner, float scale) const {
    const CowSpec& spec = GetCowSpec(type);
    CowEntity dummy;
    dummy.owner = owner;
    dummy.type = type;
    dummy.lane = 0;
    dummy.halfWidth = spec.halfWidth * scale;
    dummy.weight = spec.weight;
    dummy.animPhase = elapsedTime_ * 3.0f;

    bool isTupi = (owner == PlayerId::Tupi);
    Color teamCol = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    Color spotCol = isTupi ? Color{122, 68, 38, 255} : Color{76, 44, 72, 255};
    float r = (type == CowType::Small) ? 13.0f * scale : (type == CowType::Medium ? 16.5f * scale : 20.0f * scale);

    // Cute front-facing cow badge icon for HUD queue
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y), r * 1.15f, r * 0.9f, {252, 249, 244, 255});
    DrawEllipseLines(static_cast<int>(center.x), static_cast<int>(center.y), r * 1.15f, r * 0.9f, teamCol);
    // Spots
    DrawCircleV({center.x - r * 0.45f, center.y - r * 0.25f}, r * 0.30f, spotCol);
    // Horns
    float hSize = (type == CowType::Large) ? 1.35f : (type == CowType::Medium ? 1.0f : 0.65f);
    Color hornCol = (type == CowType::Large) ? Palette::UI_GOLD : Color{226, 200, 152, 255};
    DrawTriangle({center.x - r * 1.15f * hSize, center.y - r * 1.05f * hSize},
                 {center.x - r * 0.65f, center.y - r * 0.45f},
                 {center.x - r * 0.35f, center.y - r * 0.65f}, hornCol);
    DrawTriangle({center.x + r * 1.15f * hSize, center.y - r * 1.05f * hSize},
                 {center.x + r * 0.35f, center.y - r * 0.65f},
                 {center.x + r * 0.65f, center.y - r * 0.45f}, hornCol);
    // Muzzle
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + r * 0.42f),
                r * 0.75f, r * 0.45f, {248, 174, 186, 255});
    // Eyes
    DrawCircleV({center.x - r * 0.35f, center.y - r * 0.08f}, std::max(1.8f, r * 0.14f), {30, 26, 32, 255});
    DrawCircleV({center.x + r * 0.35f, center.y - r * 0.08f}, std::max(1.8f, r * 0.14f), {30, 26, 32, 255});
}

void AduSapiScene::DrawClashBadges() const {
    for (const auto& clash : sim_.GetActiveClashes()) {
        float y = AduSapiSimulation::GetLaneCenterY(clash.lane) - 34.0f;
        float x = std::clamp(clash.seamX, LANE_LEFT_X + 68.0f, LANE_RIGHT_X - 68.0f);

        std::string leftStr = std::to_string(clash.tupiEffectiveWeight);
        std::string rightStr = std::to_string(clash.raraEffectiveWeight);
        std::string arrow = (clash.pushDir > 0) ? " >>" : (clash.pushDir < 0 ? "<< " : " = ");

        std::string label;
        if (clash.pushDir > 0) {
            label = leftStr + " vs " + rightStr + arrow;
        } else if (clash.pushDir < 0) {
            label = arrow + leftStr + " vs " + rightStr;
        } else {
            label = leftStr + " = " + rightStr;
        }

        int textW = MeasureText(label.c_str(), 15);
        Rectangle pill{x - (textW + 22) * 0.5f, y - 13.0f, static_cast<float>(textW + 22), 24.0f};
        Color border = (clash.pushDir > 0) ? Palette::TUPI_PRIMARY
                     : (clash.pushDir < 0) ? Palette::RARA_PRIMARY
                                           : Palette::UI_GOLD;
        UIHelper::DrawPanel(pill, ColorAlpha(Palette::UI_PANEL, 0.90f), border, 0.5f, 2.0f);
        UIHelper::DrawCenteredText(label.c_str(), static_cast<int>(x), static_cast<int>(y - 8.0f), 15, WHITE);
    }
}

void AduSapiScene::DrawSideCharacters() const {
    // Tupi on the left barn side
    CharacterVisualState tupiVS;
    tupiVS.pos = {94.0f, charDisplayY_[0]};
    tupiVS.facing = {1.0f, 0.0f};
    tupiVS.walkPhase = charAnimPhase_[0];
    tupiVS.hopHeight = charHop_[0];
    tupiVS.emoteTimer = (sim_.GetPlayer(PlayerId::Tupi).boostTimer > 0.0f) ? 0.5f : charEmoteTimer_[0];
    tupiVS.scale = 1.05f;
    tupiVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tupiVS);

    // Rara on the right barn side
    CharacterVisualState raraVS;
    raraVS.pos = {SCREEN_WIDTH - 94.0f, charDisplayY_[1]};
    raraVS.facing = {-1.0f, 0.0f};
    raraVS.walkPhase = charAnimPhase_[1];
    raraVS.hopHeight = charHop_[1];
    raraVS.emoteTimer = (sim_.GetPlayer(PlayerId::Rara).boostTimer > 0.0f) ? 0.5f : charEmoteTimer_[1];
    raraVS.scale = 1.05f;
    raraVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, raraVS);
}

void AduSapiScene::DrawHUD(const InputManager& input) const {
    // Top player HUD panels
    DrawPlayerHUD(PlayerId::Tupi, {14.0f, 10.0f, 526.0f, 142.0f}, false);
    DrawPlayerHUD(PlayerId::Rara, {SCREEN_WIDTH - 540.0f, 10.0f, 526.0f, 142.0f}, true);

    // Center title & match timer
    Rectangle centerBox{556.0f, 12.0f, 168.0f, 136.0f};
    UIHelper::DrawPanel(centerBox, Palette::UI_PANEL, ColorAlpha(Palette::UI_GOLD, 0.75f), 0.18f, 2.0f);
    UIHelper::DrawCenteredTextShadow("ADU SAPI", SCREEN_WIDTH / 2, 24, 24, Palette::UI_GOLD);
    UIHelper::DrawCenteredText("5 JALUR", SCREEN_WIDTH / 2, 52, 13, Palette::UI_MUTED);

    int totalSec = static_cast<int>(sim_.GetMatchTime());
    char timerBuf[16];
    std::snprintf(timerBuf, sizeof(timerBuf), "%02d:%02d", totalSec / 60, totalSec % 60);
    UIHelper::DrawCenteredText(timerBuf, SCREEN_WIDTH / 2, 74, 28, WHITE);

    UIHelper::DrawCenteredText("Start/Esc: Jeda", SCREEN_WIDTH / 2, 118, 12, Palette::UI_MUTED);

    // Bottom controls strip
    const auto& p1 = input.GetState(PlayerId::Tupi);
    const auto& p2 = input.GetState(PlayerId::Rara);
    Rectangle footer{14.0f, SCREEN_HEIGHT - 56.0f, SCREEN_WIDTH - 28.0f, 44.0f};
    UIHelper::DrawPanel(footer, Palette::UI_PANEL, Palette::UI_BORDER, 0.35f, 1.5f);

    std::string p1Hint = p1.gamepadConnected
        ? "P1 TUPI [GP0]: Atas/Bawah Jalur | A Kirim Sapi | X Boost (+3 Bobot)"
        : "P1 TUPI [KB]: W/S Jalur | F Kirim Sapi | G Boost (+3 Bobot)";
    std::string p2Hint = p2.gamepadConnected
        ? "P2 RARA [GP1]: Atas/Bawah Jalur | A Kirim Sapi | X Boost (+3 Bobot)"
        : "P2 RARA [KB]: Atas/Bawah Jalur | K Kirim Sapi | L Boost (+3 Bobot)";

    DrawText(p1Hint.c_str(), 32, SCREEN_HEIGHT - 42, 14, Palette::TUPI_SECONDARY);
    int p2W = MeasureText(p2Hint.c_str(), 14);
    DrawText(p2Hint.c_str(), SCREEN_WIDTH - 32 - p2W, SCREEN_HEIGHT - 42, 14, Palette::RARA_SECONDARY);
}

void AduSapiScene::DrawPlayerHUD(PlayerId player, Rectangle area, bool alignRight) const {
    const int idx = static_cast<int>(player);
    const auto& p = sim_.GetPlayer(player);
    const bool isTupi = (player == PlayerId::Tupi);
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color lightAccent = isTupi ? Palette::TUPI_SECONDARY : Palette::RARA_SECONDARY;

    Color panelBorder = (p.hurtFlash > 0.1f) ? Palette::UI_RED : accent;
    UIHelper::DrawPanel(area, Palette::UI_PANEL, panelBorder, 0.14f, 2.5f);

    // 1. Top row: Name + HP Bar
    float hpBarW = 340.0f;
    float hpBarX = alignRight ? (area.x + 14.0f) : (area.x + area.width - hpBarW - 14.0f);
    Rectangle hpRect{hpBarX, area.y + 12.0f, hpBarW, 28.0f};

    const char* pTitle = isTupi ? "P1 TUPI" : "P2 RARA";
    if (!alignRight) {
        DrawText(pTitle, static_cast<int>(area.x + 16), static_cast<int>(area.y + 15), 22, accent);
    } else {
        int tw = MeasureText(pTitle, 22);
        DrawText(pTitle, static_cast<int>(area.x + area.width - tw - 16), static_cast<int>(area.y + 15), 22, accent);
    }

    char hpBuf[32];
    std::snprintf(hpBuf, sizeof(hpBuf), "HP %d / %d", p.hp, MAX_HP);
    Color hpCol = (p.hp > 50) ? Palette::UI_GREEN : (p.hp > 25 ? Palette::UI_AMBER : Palette::UI_RED);
    UIHelper::DrawProgressBar(hpRect, displayHp_[idx] / static_cast<float>(MAX_HP),
                              hpCol, {20, 26, 36, 230}, WHITE, hpBuf);

    // 2. Bottom row: Current Cow + Next Cow + Boost Cooldown
    float rowY = area.y + 50.0f;
    float rowH = 82.0f;

    const CowSpec& curSpec = GetCowSpec(p.currentCow);
    const CowSpec& nxtSpec = GetCowSpec(p.nextCow);

    Rectangle curBox, nxtBox, boostBox;
    if (!alignRight) {
        curBox   = {area.x + 14.0f,  rowY, 212.0f, rowH};
        nxtBox   = {area.x + 234.0f, rowY, 126.0f, rowH};
        boostBox = {area.x + 368.0f, rowY, 144.0f, rowH};
    } else {
        boostBox = {area.x + 14.0f,  rowY, 144.0f, rowH};
        nxtBox   = {area.x + 166.0f, rowY, 126.0f, rowH};
        curBox   = {area.x + 300.0f, rowY, 212.0f, rowH};
    }

    // Current Cow Box
    UIHelper::DrawPanel(curBox, Palette::UI_PANEL_LIGHT, accent, 0.18f, 2.0f);
    DrawText("SEKARANG", static_cast<int>(curBox.x + 10), static_cast<int>(curBox.y + 6), 11, lightAccent);
    DrawMiniCowIcon({curBox.x + 38.0f, curBox.y + 46.0f}, p.currentCow, player, 0.92f);
    DrawText(curSpec.name, static_cast<int>(curBox.x + 74), static_cast<int>(curBox.y + 22), 16, WHITE);
    char statBuf[48];
    std::snprintf(statBuf, sizeof(statBuf), "Bobot:%d  Dmg:%d", curSpec.weight, curSpec.damage);
    DrawText(statBuf, static_cast<int>(curBox.x + 74), static_cast<int>(curBox.y + 43), 13, Palette::UI_GOLD);

    // Spawn cooldown mini-bar inside Current Cow Box
    float spawnReady = 1.0f - (p.spawnCooldown / SPAWN_COOLDOWN);
    Rectangle cdBar{curBox.x + 74.0f, curBox.y + 64.0f, curBox.width - 84.0f, 10.0f};
    UIHelper::DrawProgressBar(cdBar, spawnReady, (p.spawnCooldown <= 0.0f) ? Palette::UI_GREEN : Palette::UI_AMBER,
                              {20, 26, 36, 220}, ColorAlpha(WHITE, 0.35f));

    // Next Cow Box
    UIHelper::DrawPanel(nxtBox, ColorAlpha(Palette::UI_PANEL_LIGHT, 0.72f), Palette::UI_BORDER, 0.18f, 1.5f);
    UIHelper::DrawCenteredText("BERIKUTNYA", static_cast<int>(nxtBox.x + nxtBox.width * 0.5f),
                               static_cast<int>(nxtBox.y + 6), 11, Palette::UI_MUTED);
    DrawMiniCowIcon({nxtBox.x + nxtBox.width * 0.5f, nxtBox.y + 40.0f}, p.nextCow, player, 0.74f);
    char nxtBuf[32];
    std::snprintf(nxtBuf, sizeof(nxtBuf), "B:%d | D:%d", nxtSpec.weight, nxtSpec.damage);
    UIHelper::DrawCenteredText(nxtBuf, static_cast<int>(nxtBox.x + nxtBox.width * 0.5f),
                               static_cast<int>(nxtBox.y + 64), 12, Palette::UI_TEXT);

    // Boost Box
    bool boostActive = (p.boostTimer > 0.0f);
    bool boostReady = (p.boostCooldown <= 0.0f);
    Color boostBorder = boostActive ? Palette::UI_GOLD : (boostReady ? Palette::UI_GREEN : Palette::UI_BORDER);
    UIHelper::DrawPanel(boostBox, boostActive ? Color{78, 62, 24, 235} : Palette::UI_PANEL_LIGHT, boostBorder, 0.18f, 2.0f);

    UIHelper::DrawCenteredText("BOOST DORONG", static_cast<int>(boostBox.x + boostBox.width * 0.5f),
                               static_cast<int>(boostBox.y + 8), 11, boostActive ? Palette::UI_GOLD : Palette::UI_MUTED);

    Rectangle boostBar{boostBox.x + 10.0f, boostBox.y + 46.0f, boostBox.width - 20.0f, 22.0f};
    if (boostActive) {
        char buf[24];
        std::snprintf(buf, sizeof(buf), "AKTIF %.1fs", p.boostTimer);
        UIHelper::DrawCenteredText("+3 BOBOT!", static_cast<int>(boostBox.x + boostBox.width * 0.5f),
                                   static_cast<int>(boostBox.y + 24), 15, Palette::UI_GOLD);
        UIHelper::DrawProgressBar(boostBar, p.boostTimer / BOOST_DURATION, Palette::UI_GOLD,
                                  {24, 28, 38, 220}, WHITE, buf);
    } else if (boostReady) {
        UIHelper::DrawCenteredText("SIAP!", static_cast<int>(boostBox.x + boostBox.width * 0.5f),
                                   static_cast<int>(boostBox.y + 24), 16, Palette::UI_GREEN);
        UIHelper::DrawProgressBar(boostBar, 1.0f, Palette::UI_GREEN,
                                  {24, 28, 38, 220}, WHITE, "AKSI 2");
    } else {
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%.1fs", p.boostCooldown);
        UIHelper::DrawCenteredText("COOLDOWN", static_cast<int>(boostBox.x + boostBox.width * 0.5f),
                                   static_cast<int>(boostBox.y + 25), 13, Palette::UI_MUTED);
        float pct = 1.0f - (p.boostCooldown / BOOST_COOLDOWN);
        UIHelper::DrawProgressBar(boostBar, pct, Palette::UI_AMBER,
                                  {24, 28, 38, 220}, ColorAlpha(WHITE, 0.4f), buf);
    }
}

void AduSapiScene::DrawFloatingTexts() const {
    for (const auto& ft : floatingTexts_) {
        float alpha = std::clamp(ft.life / ft.maxLife, 0.0f, 1.0f);
        UIHelper::DrawCenteredTextShadow(ft.text.c_str(),
                                         static_cast<int>(ft.pos.x),
                                         static_cast<int>(ft.pos.y),
                                         ft.fontSize,
                                         ColorAlpha(ft.color, alpha),
                                         ColorAlpha(BLACK, alpha * 0.7f));
    }
}

void AduSapiScene::DrawVictoryOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.66f));

    PlayerId winner = sim_.GetWinner();
    bool tupiWon = (winner == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const char* title = tupiWon ? "TUPI MENANG!" : "RARA MENANG!";

    Rectangle modal{SCREEN_WIDTH * 0.5f - 310.0f, 108.0f, 620.0f, 504.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 68.0f, 160.0f}, 1.35f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 68.0f, 160.0f}, 1.35f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow(title, SCREEN_WIDTH / 2, 136, 44, winColor);
    UIHelper::DrawCenteredText("Juara Adu Sapi 5 Jalur!", SCREEN_WIDTH / 2, 186, 18, Palette::UI_GOLD);

    // Winner character celebrating
    CharacterVisualState winChar;
    winChar.pos = {SCREEN_WIDTH * 0.5f, 306.0f};
    winChar.facing = {0.0f, 1.0f};
    winChar.walkPhase = elapsedTime_ * 1.4f;
    winChar.hopHeight = std::fabs(std::sin(elapsedTime_ * 6.0f)) * 18.0f;
    winChar.emoteTimer = 1.0f;
    winChar.scale = 1.42f;
    winChar.showNameTag = false;
    CharacterRenderer::DrawCharacter(winner, winChar);

    // Crisp stat pills
    const auto& p1 = sim_.GetPlayer(PlayerId::Tupi);
    const auto& p2 = sim_.GetPlayer(PlayerId::Rara);
    char p1Val[32], p2Val[32], timeVal[32];
    std::snprintf(p1Val, sizeof(p1Val), "%d HP | %d Sapi", p1.hp, p1.cowsSent);
    std::snprintf(p2Val, sizeof(p2Val), "%d HP | %d Sapi", p2.hp, p2.cowsSent);
    int secs = static_cast<int>(sim_.GetMatchTime());
    std::snprintf(timeVal, sizeof(timeVal), "%02d:%02d", secs / 60, secs % 60);

    UIHelper::DrawStatPill({modal.x + 28.0f, 344.0f, 198.0f, 48.0f}, "P1 TUPI", p1Val, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + 236.0f, 344.0f, 148.0f, 48.0f}, "DURASI", timeVal, Palette::UI_GOLD);
    UIHelper::DrawStatPill({modal.x + 394.0f, 344.0f, 198.0f, 48.0f}, "P2 RARA", p2Val, Palette::RARA_PRIMARY);

    const char* options[2] = {"Main Lagi (Rematch)", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 96.0f, 418.0f + i * 68.0f, modal.width - 192.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, options[i], i == victorySelection_, winColor, elapsedTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
