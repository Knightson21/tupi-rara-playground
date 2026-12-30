#include "scenes/AduSapiScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "core/SettingsManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/CowRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace adusapi;

namespace {

CowSizeClass MapCowTypeToClass(CowType type) {
    switch (type) {
        case CowType::Small:  return CowSizeClass::Small;
        case CowType::Medium: return CowSizeClass::Medium;
        case CowType::Large:  return CowSizeClass::Large;
        case CowType::Rocket: return CowSizeClass::Rocket;
        case CowType::Golden: return CowSizeClass::Golden;
    }
    return CowSizeClass::Medium;
}

} // namespace

AduSapiScene::AduSapiScene() {
    Reset();
}

void AduSapiScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void AduSapiScene::Reset() {
    sim_.Reset(0);
    p2Bot_.Reset(static_cast<uint32_t>(GetRandomValue(1, 999999)));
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
    hitStopTimer_ = 0.0f;
    finishSlowMoTimer_ = 0.0f;
    stampedeBannerTimer_ = 0.0f;
    stampedeBannerActor_ = PlayerId::Tupi;
    crowdExcitementTimer_ = 0.65f;
    hoofDustTimer_ = 0.0f;
    clashSparkTimer_ = 0.0f;
    suddenDeathBannerTimer_ = 0.0f;
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    victorySelection_ = 0;
}

void AduSapiScene::QuickShowcaseDemo() {
    Reset();
    sim_.SetMatchTime(SUDDEN_DEATH_TIME + 0.5f);
    sim_.GetPlayerMutable(PlayerId::Tupi).currentCow = CowType::Rocket;
    sim_.GetPlayerMutable(PlayerId::Tupi).nextCow = CowType::Golden;
    sim_.GetPlayerMutable(PlayerId::Tupi).stampedeCharge = 100.0f;
    sim_.GetPlayerMutable(PlayerId::Rara).currentCow = CowType::Golden;
    sim_.GetPlayerMutable(PlayerId::Rara).nextCow = CowType::Rocket;
    sim_.GetPlayerMutable(PlayerId::Rara).stampedeCharge = 76.0f;
    sim_.GetPlayerMutable(PlayerId::Tupi).boostTimer = 2.4f;
    sim_.SpawnMudDirect(1, 610.0f, 14.0f);

    sim_.SpawnCowDirect(PlayerId::Tupi, CowType::Rocket, 0, 380.0f);
    sim_.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 0, 820.0f);
    sim_.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 1, 590.0f);
    sim_.SpawnCowDirect(PlayerId::Tupi, CowType::Golden, 2, 580.0f);
    sim_.SpawnCowDirect(PlayerId::Rara, CowType::Large, 2, 665.0f);
    sim_.SpawnCowDirect(PlayerId::Rara, CowType::Rocket, 4, 860.0f);
    sim_.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 4, 340.0f);
    suddenDeathBannerTimer_ = 2.6f;
    crowdExcitementTimer_ = 2.6f;
}

void AduSapiScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    // Dramatic finish slow-mo right before displaying the Victory Overlay!
    float simDt = dt;
    if (finishSlowMoTimer_ > 0.0f) {
        finishSlowMoTimer_ = std::max(0.0f, finishSlowMoTimer_ - dt);
        simDt = dt * 0.25f;
    }

    elapsedTime_ += simDt;
    particles_.Update(simDt);

    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    }
    if (suddenDeathBannerTimer_ > 0.0f) {
        suddenDeathBannerTimer_ = std::max(0.0f, suddenDeathBannerTimer_ - dt);
    }
    if (stampedeBannerTimer_ > 0.0f) {
        stampedeBannerTimer_ = std::max(0.0f, stampedeBannerTimer_ - dt);
    }
    if (crowdExcitementTimer_ > 0.0f) {
        crowdExcitementTimer_ = std::max(0.0f, crowdExcitementTimer_ - dt);
    }

    // Update floating texts
    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos.x += ft.vel.x * simDt;
        ft.pos.y += ft.vel.y * simDt;
        ft.vel.y *= std::pow(0.92f, simDt * 60.0f);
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
            AudioManager::PlaySfx(SfxType::MatchVictory);
            resultRecorded_ = true;
            finishSlowMoTimer_ = 0.85f;
            endInputGuard_ = 0.45f;
            crowdExcitementTimer_ = 6.0f;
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
        if (finishSlowMoTimer_ > 0.0f) {
            return;
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateVictoryMenu(input, manager);
        return;
    }

    // Crisp micro hit-stop on heavy impacts (keeps animations punchy without feeling laggy!)
    if (hitStopTimer_ > 0.0f) {
        hitStopTimer_ = std::max(0.0f, hitStopTimer_ - dt);
        return;
    }

    // Pure 2P Couch Controls (with hidden F2 dev-testing bot fallback if manually toggled)
    const bool p2UseAi = SettingsManager::Get().p2AiEnabled;
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        if (i == 1 && p2UseAi) {
            bot::AduSapiBotAction botAct = p2Bot_.Update(dt, sim_, SettingsManager::Get().aiDifficulty);
            if (botAct.laneMoveDelta != 0) {
                sim_.MoveLaneSelection(pid, botAct.laneMoveDelta);
            }
            if (botAct.spawnCow && sim_.TrySpawnCow(pid)) {
                charHop_[i] = 16.0f;
            }
            if (botAct.activateBoost && sim_.TryActivateBoost(pid)) {
                charEmoteTimer_[i] = 1.0f;
            }
        } else {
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
        }

        // Animate side character smoothly to selected lane
        float targetY = AduSapiSimulation::GetLaneCenterY(sim_.GetPlayer(pid).selectedLane) + 18.0f;
        charDisplayY_[i] += (targetY - charDisplayY_[i]) * std::min(1.0f, dt * 16.0f);
        charAnimPhase_[i] += dt * 1.6f;
        charEmoteTimer_[i] = std::max(0.0f, charEmoteTimer_[i] - dt);
        charHop_[i] = std::max(0.0f, charHop_[i] - dt * 95.0f);
    }

    sim_.Update(dt);
    ProcessSimEvents();

    // Dynamic hoof dust / mud splashes for running cows + Rocket flame & Golden star trails!
    hoofDustTimer_ -= dt;
    if (hoofDustTimer_ <= 0.0f) {
        for (const auto& cow : sim_.GetCows()) {
            float laneY = AduSapiSimulation::GetLaneCenterY(cow.lane);
            float dir = (cow.owner == PlayerId::Tupi) ? 1.0f : -1.0f;
            if (!cow.isClashing && std::fabs(cow.velX) > 45.0f) {
                bool inMud = sim_.IsCowSlowedByMud(cow);
                Color puffCol = inMud ? Color{118, 78, 42, 215} : Color{232, 212, 174, 150};
                particles_.EmitDust({cow.x - dir * cow.halfWidth * 0.65f, laneY + 24.0f}, puffCol, inMud ? 2 : 1);
            }
            if (cow.type == CowType::Rocket) {
                particles_.EmitBurst({cow.x - dir * cow.halfWidth, laneY - 2.0f},
                                     {255, 146, 48, 255}, 3, 25.0f, 85.0f, 3.0f, 6.0f, 0.24f, ParticleShape::Circle);
            } else if (cow.type == CowType::Golden) {
                particles_.EmitBurst({cow.x, laneY - 12.0f},
                                     Palette::UI_GOLD, 2, 18.0f, 55.0f, 2.5f, 5.5f, 0.38f, ParticleShape::Star);
            }
        }
        hoofDustTimer_ = 0.075f;
    }

    // Emit clash dust/sparks & shockwave rings on active pushing collisions
    clashSparkTimer_ -= dt;
    if (clashSparkTimer_ <= 0.0f && !sim_.GetActiveClashes().empty()) {
        for (const auto& clash : sim_.GetActiveClashes()) {
            Vector2 p{clash.seamX, AduSapiSimulation::GetLaneCenterY(clash.lane)};
            Color sparkCol = (clash.pushDir > 0) ? Palette::TUPI_PRIMARY
                           : (clash.pushDir < 0) ? Palette::RARA_PRIMARY
                                                 : Palette::UI_GOLD;
            particles_.EmitBurst(p, sparkCol, 4, 42.0f, 128.0f, 2.5f, 5.5f, 0.30f, ParticleShape::Star);
            particles_.EmitDust({p.x, p.y + 18.0f}, {226, 206, 174, 185}, 2);
            if (clash.tupiEffectiveWeight + clash.raraEffectiveWeight >= 5) {
                particles_.EmitRing(p, ColorAlpha(sparkCol, 0.85f), 8.0f, 38.0f, 0.24f);
                crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 0.65f);
            }
        }
        AudioManager::PlaySfx(SfxType::CowClash);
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
                particles_.EmitDust({ev.x, laneY + 14.0f}, {244, 232, 204, 215}, 6);
                if (ev.cowType == CowType::Small) {
                    AudioManager::PlaySfx(SfxType::CowMooSmall);
                } else if (ev.cowType == CowType::Medium) {
                    AudioManager::PlaySfx(SfxType::CowMooMedium);
                } else if (ev.cowType == CowType::Rocket) {
                    AudioManager::PlaySfx(SfxType::PlayerDash);
                } else if (ev.cowType == CowType::Golden) {
                    AudioManager::PlaySfx(SfxType::LevelUp);
                    crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 1.2f);
                } else {
                    AudioManager::PlaySfx(SfxType::CowMooLarge);
                }
                break;

            case SimEventType::GoalBreached: {
                particles_.EmitBurst({ev.x, laneY}, actorCol, 22, 70.0f, 250.0f, 4.0f, 9.0f, 0.58f, ParticleShape::Star);
                particles_.EmitRing({ev.x, laneY}, Palette::UI_RED, 12.0f, 76.0f, 0.42f);
                AudioManager::PlaySfx(SfxType::BarnImpact);

                FloatingText ft;
                ft.pos = {ev.x + (ev.victim == PlayerId::Rara ? -36.0f : 36.0f), laneY - 24.0f};
                ft.vel = {0.0f, -72.0f};
                ft.text = "-" + std::to_string(ev.value) + " HP!";
                ft.color = Palette::UI_RED;
                ft.fontSize = (ev.value >= 30) ? 32 : 25;
                ft.maxLife = 1.05f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);

                shakeTimer_ = (ev.value >= 30) ? 0.34f : 0.22f;
                shakeIntensity_ = (ev.value >= 30) ? 10.0f : 6.0f;
                if (ev.value >= 20) {
                    hitStopTimer_ = 0.045f;
                }
                crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 1.85f);
                break;
            }

            case SimEventType::CowEjected:
                particles_.EmitDust({ev.x, laneY}, {235, 224, 198, 225}, 9);
                AudioManager::PlaySfx(SfxType::Hop);
                break;

            case SimEventType::BoostActivated: {
                particles_.EmitBurst({ev.x, laneY}, Palette::UI_GOLD, 24, 70.0f, 220.0f, 4.0f, 8.5f, 0.62f, ParticleShape::Star);
                particles_.EmitRing({ev.x, laneY}, Palette::UI_GOLD, 12.0f, 78.0f, 0.46f);
                AudioManager::PlaySfx(SfxType::CowBoost);

                FloatingText ft;
                ft.pos = {ev.x + (isTupi ? 75.0f : -75.0f), laneY - 38.0f};
                ft.vel = {0.0f, -55.0f};
                ft.text = "BOOST +3!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 26;
                ft.maxLife = 1.1f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 1.6f);
                break;
            }

            case SimEventType::StampedeTriggered: {
                for (int k = -1; k <= 1; ++k) {
                    int ln = std::clamp(ev.lane + k, 0, LANE_COUNT - 1);
                    float ly = AduSapiSimulation::GetLaneCenterY(ln);
                    particles_.EmitBurst({ev.x, ly}, Palette::UI_GOLD, 18, 75.0f, 240.0f, 4.5f, 9.0f, 0.65f, ParticleShape::Star);
                    particles_.EmitRing({ev.x, ly}, actorCol, 14.0f, 88.0f, 0.48f);
                }
                AudioManager::PlaySfx(SfxType::FightBell);
                AudioManager::PlaySfx(SfxType::CowBoost);
                stampedeBannerTimer_ = 2.0f;
                stampedeBannerActor_ = ev.actor;
                shakeTimer_ = 0.34f;
                shakeIntensity_ = 8.5f;
                hitStopTimer_ = 0.055f;
                crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 2.8f);
                break;
            }

            case SimEventType::MudSpawned:
                particles_.EmitDust({ev.x, laneY}, {122, 82, 46, 225}, 14);
                AudioManager::PlaySfx(SfxType::Hop);
                break;

            case SimEventType::SuddenDeathStarted:
                suddenDeathBannerTimer_ = 3.2f;
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 7.0f;
                crowdExcitementTimer_ = std::max(crowdExcitementTimer_, 3.0f);
                AudioManager::PlaySfx(SfxType::FightBell);
                break;
        }
    }
}

void AduSapiScene::UpdateVictoryMenu(const InputManager& input, SceneManager& manager) {
    int prev = victorySelection_;
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        victorySelection_ = 1 - victorySelection_;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 320.0f, 82.0f, 640.0f, 562.0f};
    bool clicked = false;
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 100.0f, 474.0f + i * 64.0f, modal.width - 200.0f, 50.0f};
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

void AduSapiScene::Draw(const InputManager& input) const {
    ClearBackground({34, 46, 54, 255});

    // Subtle camera shake offset on heavy barn impact (preserves outer 16:9 viewport scaling!)
    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.32f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    rlPushMatrix();
    rlTranslatef(shakeOffset.x, shakeOffset.y, 0.0f);
    DrawArena();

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
    rlPopMatrix();

    DrawHUD(input);

    if (stampedeBannerTimer_ > 0.0f && !sim_.IsGameOver()) {
        float a = std::min(1.0f, stampedeBannerTimer_ * 1.8f);
        bool tupiUlt = (stampedeBannerActor_ == PlayerId::Tupi);
        Color actorCol = tupiUlt ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const char* ultTitle = tupiUlt ? "TUPI SUPER STAMPEDE!!" : "RARA SUPER STAMPEDE!!";
        Rectangle ultBox{SCREEN_WIDTH * 0.5f - 260.0f, LANE_TOP_Y + 76.0f, 520.0f, 56.0f};
        DrawRectangleRounded(ultBox, 0.28f, 8, ColorAlpha({44, 28, 14, 255}, 0.94f * a));
        DrawRectangleRoundedLinesEx(ultBox, 0.28f, 8, 3.2f, ColorAlpha(Palette::UI_GOLD, a));
        UIHelper::DrawCenteredOutlinedText(ultTitle, SCREEN_WIDTH / 2,
                                           static_cast<int>(ultBox.y + 8.0f), 24, ColorAlpha(actorCol, a),
                                           ColorAlpha(Palette::INK, a), 2);
        UIHelper::DrawCenteredText("3 Sapi Menerjang Sekaligus + Boost Dorong Aktif!",
                                   SCREEN_WIDTH / 2, static_cast<int>(ultBox.y + 35.0f), 13, ColorAlpha(Palette::UI_GOLD, a));
    }

    if (suddenDeathBannerTimer_ > 0.0f && !sim_.IsGameOver()) {
        float a = std::min(1.0f, suddenDeathBannerTimer_ * 1.5f);
        Rectangle sdBox{SCREEN_WIDTH * 0.5f - 250.0f, LANE_TOP_Y + 12.0f, 500.0f, 58.0f};
        DrawRectangleRounded(sdBox, 0.25f, 8, ColorAlpha({48, 16, 22, 255}, 0.92f * a));
        DrawRectangleRoundedLinesEx(sdBox, 0.25f, 8, 2.8f, ColorAlpha(Palette::UI_GOLD, a));
        UIHelper::DrawCenteredOutlinedText("SUDDEN DEATH! COOLDOWN 2x CEPAT!", SCREEN_WIDTH / 2,
                                           static_cast<int>(sdBox.y + 8.0f), 22, ColorAlpha(Palette::UI_RED, a),
                                           ColorAlpha(Palette::INK, a), 2);
        UIHelper::DrawCenteredText("Kirim sapi lebih cepat & Boost terisi 1.5x lebih kencang!",
                                   SCREEN_WIDTH / 2, static_cast<int>(sdBox.y + 34.0f), 13, ColorAlpha(Palette::UI_GOLD, a));
    }

    if (sim_.IsGameOver() && finishSlowMoTimer_ > 0.0f) {
        // Dramatic finish slow-motion impact splash before Victory modal pops in
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(Palette::INK, 0.22f));
        Color winCol = (sim_.GetWinner() == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawCenteredOutlinedText("KANDANG JEBOL!!", SCREEN_WIDTH / 2,
                                           static_cast<int>(SCREEN_HEIGHT * 0.44f), 54, Palette::UI_GOLD, Palette::INK, 3);
        UIHelper::DrawCenteredOutlinedText(sim_.GetWinner() == PlayerId::Tupi ? "TUPI JUARA RODEO!" : "RARA JUARA RODEO!",
                                           SCREEN_WIDTH / 2, static_cast<int>(SCREEN_HEIGHT * 0.54f), 28, winCol, Palette::INK, 2);
    } else if (sim_.IsGameOver()) {
        DrawVictoryOverlay();
    }
}

void AduSapiScene::DrawStadiumCrowdRow(float yBase, int count, int seedOffset, bool upperRow) const {
    const float startX = LANE_LEFT_X + 18.0f;
    const float spanW  = (LANE_RIGHT_X - LANE_LEFT_X) - 36.0f;
    const float hype   = std::clamp(crowdExcitementTimer_, 0.0f, 1.0f);
    const Color shirtPalette[6] = {
        {246, 114, 62, 255}, {244, 108, 166, 255}, {74, 186, 246, 255},
        {96, 212, 116, 255}, {252, 206, 64, 255},  {178, 116, 244, 255}
    };
    const Color furPalette[4] = {
        {246, 178, 116, 255}, {254, 216, 232, 255},
        {248, 224, 146, 255}, {198, 152, 118, 255}
    };

    for (int i = 0; i < count; ++i) {
        int h = (i * 37 + seedOffset * 13) & 255;
        float t = (count > 1) ? static_cast<float>(i) / static_cast<float>(count - 1) : 0.5f;
        float cx = startX + t * spanW + static_cast<float>((h % 7) - 3) * 1.4f;
        float bounceSpeed = 3.6f + static_cast<float>(h % 5) * 0.65f + hype * 6.5f;
        float bounceAmp   = (1.4f + hype * 4.8f);
        float bob = std::fabs(std::sin(elapsedTime_ * bounceSpeed + static_cast<float>(i) * 0.9f)) * bounceAmp;
        float cy  = yBase - bob;

        Color shirt = shirtPalette[h % 6];
        Color fur   = furPalette[(h >> 3) % 4];
        bool isBunny = ((h % 3) == 0);

        // Little torso peeking over bleacher rail
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy + 9.0f), 9.0f, 7.0f, Palette::INK);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy + 9.0f), 7.5f, 5.5f, shirt);

        // Cartoon animal ears
        if (isBunny) {
            DrawEllipse(static_cast<int>(cx - 3.5f), static_cast<int>(cy - 8.5f), 2.8f, 6.2f, Palette::INK);
            DrawEllipse(static_cast<int>(cx + 3.5f), static_cast<int>(cy - 8.5f), 2.8f, 6.2f, Palette::INK);
            DrawEllipse(static_cast<int>(cx - 3.5f), static_cast<int>(cy - 8.5f), 1.8f, 4.8f, fur);
            DrawEllipse(static_cast<int>(cx + 3.5f), static_cast<int>(cy - 8.5f), 1.8f, 4.8f, fur);
        } else {
            DrawCircleV({cx - 5.2f, cy - 5.0f}, 3.6f, Palette::INK);
            DrawCircleV({cx + 5.2f, cy - 5.0f}, 3.6f, Palette::INK);
            DrawCircleV({cx - 5.2f, cy - 5.0f}, 2.4f, fur);
            DrawCircleV({cx + 5.2f, cy - 5.0f}, 2.4f, fur);
        }

        // Cute head & dot eyes
        DrawCircleV({cx, cy}, 7.0f, Palette::INK);
        DrawCircleV({cx, cy}, 5.6f, fur);
        float eyeOffY = upperRow ? 0.8f : -0.8f;
        DrawCircleV({cx - 2.2f, cy + eyeOffY}, 1.15f, Palette::INK);
        DrawCircleV({cx + 2.2f, cy + eyeOffY}, 1.15f, Palette::INK);

        // Waving cheering pom-poms / little pennant during hype!
        if (hype > 0.15f && ((i + seedOffset) % 2 == 0)) {
            float wave = std::sin(elapsedTime_ * 14.0f + static_cast<float>(i)) * 3.0f;
            Color pomCol = (i % 4 == 0) ? Palette::UI_GOLD : ((i % 2 == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY);
            DrawCircleV({cx + 8.5f, cy - 3.5f + wave}, 3.6f, Palette::INK);
            DrawCircleV({cx + 8.5f, cy - 3.5f + wave}, 2.5f, pomCol);
        }
    }
}

void AduSapiScene::DrawBarnInterior(bool isLeft, Color bgTint, float boostTimer) const {
    const float arenaH = LANE_COUNT * LANE_HEIGHT;
    const float x0 = isLeft ? 0.0f : LANE_RIGHT_X;
    const float w  = isLeft ? LANE_LEFT_X : (SCREEN_WIDTH - LANE_RIGHT_X);

    // Warm hand-painted wooden barn floor planks
    Color plankA = isLeft ? Color{144, 96, 56, 255} : Color{138, 86, 102, 255};
    Color plankB = isLeft ? Color{130, 84, 48, 255} : Color{122, 74, 90, 255};
    if (bgTint.r > 180 && bgTint.g < 100) {
        plankA = ColorLerp(plankA, Palette::UI_RED, 0.45f);
        plankB = ColorLerp(plankB, Palette::UI_RED, 0.45f);
    }

    const int plankCount = 15;
    float plankH = arenaH / static_cast<float>(plankCount);
    for (int i = 0; i < plankCount; ++i) {
        float py = LANE_TOP_Y + i * plankH;
        DrawRectangle(static_cast<int>(x0), static_cast<int>(py),
                      static_cast<int>(w), static_cast<int>(plankH + 1.0f),
                      (i % 2 == 0) ? plankA : plankB);
        DrawLineEx({x0, py}, {x0 + w, py}, 1.5f, ColorAlpha(Palette::INK, 0.24f));
        // Subtle nail rivets on wood planks
        float nailX = isLeft ? (x0 + w - 18.0f) : (x0 + 18.0f);
        DrawCircleV({nailX, py + plankH * 0.5f}, 1.6f, ColorAlpha(Palette::INK, 0.35f));
    }

    // Outer shingled barn roof overhang strip (gives warm 2.5D storybook depth!)
    float roofW = 34.0f;
    float roofX = isLeft ? 0.0f : (SCREEN_WIDTH - roofW);
    Color roofBase = isLeft ? Color{178, 62, 42, 255} : Color{186, 62, 118, 255};
    Color roofHi   = isLeft ? Color{216, 92, 62, 255} : Color{226, 94, 152, 255};
    DrawRectangle(static_cast<int>(roofX), static_cast<int>(LANE_TOP_Y),
                  static_cast<int>(roofW), static_cast<int>(arenaH), roofBase);
    for (float sy = LANE_TOP_Y; sy < LANE_TOP_Y + arenaH; sy += 24.0f) {
        DrawRectangle(static_cast<int>(roofX + (isLeft ? 0.0f : 6.0f)), static_cast<int>(sy),
                      static_cast<int>(roofW - 6.0f), 11, roofHi);
        DrawLineEx({roofX, sy}, {roofX + roofW, sy}, 2.0f, ColorAlpha(Palette::INK, 0.40f));
    }
    // Roof overhang cast shadow onto barn wood floor
    float shX = isLeft ? roofW : (SCREEN_WIDTH - roofW - 14.0f);
    DrawRectangleGradientH(static_cast<int>(shX), static_cast<int>(LANE_TOP_Y), 14, static_cast<int>(arenaH),
                           ColorAlpha(Palette::INK, isLeft ? 0.34f : 0.0f),
                           ColorAlpha(Palette::INK, isLeft ? 0.0f : 0.34f));

    // Golden Hay Bales tucked cleanly into top & bottom corners of the barn!
    auto drawHayBale = [](Vector2 pos) {
        Rectangle r{pos.x - 24.0f, pos.y - 14.0f, 48.0f, 28.0f};
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 13.0f), 25.0f, 6.0f, ColorAlpha(Palette::INK, 0.26f));
        DrawRectangleRounded(r, 0.28f, 6, {236, 188, 72, 255});
        DrawRectangleRounded({r.x + 3.0f, r.y + 3.0f, r.width - 6.0f, 9.0f}, 0.25f, 4, {252, 218, 114, 255});
        DrawRectangleRoundedLinesEx(r, 0.28f, 6, 2.2f, Palette::INK);
        // Twine straps tying the hay bale
        DrawLineEx({pos.x - 10.0f, r.y + 2.0f}, {pos.x - 10.0f, r.y + r.height - 2.0f}, 2.4f, {158, 92, 42, 255});
        DrawLineEx({pos.x + 10.0f, r.y + 2.0f}, {pos.x + 10.0f, r.y + r.height - 2.0f}, 2.4f, {158, 92, 42, 255});
    };
    float hayX = isLeft ? 74.0f : (SCREEN_WIDTH - 74.0f);
    drawHayBale({hayX, LANE_TOP_Y + 26.0f});
    drawHayBale({hayX, LANE_TOP_Y + arenaH - 26.0f});

    // Subtle lane divider grooves inside barn
    for (int i = 1; i < LANE_COUNT; ++i) {
        float ly = LANE_TOP_Y + i * LANE_HEIGHT;
        DrawLineEx({x0 + (isLeft ? roofW : 0.0f), ly},
                   {x0 + w - (isLeft ? 0.0f : roofW), ly},
                   2.0f, ColorAlpha(Palette::INK, 0.18f));
    }

    // Golden rodeo glow border while Boost is active!
    if (boostTimer > 0.0f) {
        float pulse = 0.48f + 0.36f * std::sin(elapsedTime_ * 16.0f);
        Rectangle glowRect{x0 + 4.0f, LANE_TOP_Y + 4.0f, w - 8.0f, arenaH - 8.0f};
        DrawRectangleRoundedLinesEx(glowRect, 0.06f, 6, 5.5f, ColorAlpha(Palette::UI_GOLD, pulse));
    }
}

void AduSapiScene::DrawArena() const {
    const float arenaH = LANE_COUNT * LANE_HEIGHT;
    const float arenaW = LANE_RIGHT_X - LANE_LEFT_X;
    const bool isSD = sim_.IsSuddenDeath();

    // 1. Warm Sunlit Storybook Sky & Stadium Backdrop behind HUD + Lower Bleacher Deck!
    Color skyTop = isSD ? Color{68, 28, 44, 255} : Color{86, 152, 214, 255};
    Color skyBot = isSD ? Color{134, 52, 46, 255} : Color{162, 212, 242, 255};
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, static_cast<int>(LANE_TOP_Y), skyTop, skyBot);

    // Upper wooden bleacher deck just beneath the top HUD (y = 140..166)
    DrawRectangle(static_cast<int>(LANE_LEFT_X - 10), 140, static_cast<int>(arenaW + 20), 26, {108, 70, 42, 255});
    DrawLineEx({LANE_LEFT_X - 10.0f, 148.0f}, {LANE_RIGHT_X + 10.0f, 148.0f}, 2.0f, ColorAlpha(Palette::WOOD_LIGHT, 0.6f));
    DrawStadiumCrowdRow(157.0f, 19, 1, true);

    // Lower wooden bleacher deck between lane 4 bottom and footer (y = 646..720)
    DrawRectangleGradientV(0, static_cast<int>(LANE_TOP_Y + arenaH), SCREEN_WIDTH,
                           SCREEN_HEIGHT - static_cast<int>(LANE_TOP_Y + arenaH),
                           {118, 76, 46, 255}, {68, 44, 28, 255});
    DrawStadiumCrowdRow(LANE_TOP_Y + arenaH + 14.0f, 17, 7, false);

    // 2. Hand-Painted 2.5D Barns on Left (Tupi) and Right (Rara)
    const auto& tupi = sim_.GetPlayer(PlayerId::Tupi);
    const auto& rara = sim_.GetPlayer(PlayerId::Rara);
    Color tupiTint = (tupi.hurtFlash > 0.05f) ? Palette::UI_RED : WHITE;
    Color raraTint = (rara.hurtFlash > 0.05f) ? Palette::UI_RED : WHITE;
    DrawBarnInterior(true,  tupiTint, tupi.boostTimer);
    DrawBarnInterior(false, raraTint, rara.boostTimer);

    // 3. Lush 5-Lane Sunlit Rodeo Pasture
    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        float y = LANE_TOP_Y + lane * LANE_HEIGHT;
        Color grassA = (lane % 2 == 0) ? Color{118, 204, 88, 255} : Color{104, 190, 78, 255};
        Color grassB = (lane % 2 == 0) ? Color{108, 194, 80, 255} : Color{94, 180, 70, 255};
        if (isSD) {
            grassA = ColorLerp(grassA, {168, 134, 72, 255}, 0.22f);
            grassB = ColorLerp(grassB, {154, 120, 62, 255}, 0.22f);
        }

        DrawRectangle(static_cast<int>(LANE_LEFT_X), static_cast<int>(y),
                      static_cast<int>(arenaW), static_cast<int>(LANE_HEIGHT), grassA);

        // Crisp mowed vertical stadium turf stripes
        constexpr int stripeW = 90;
        for (int sx = static_cast<int>(LANE_LEFT_X); sx < static_cast<int>(LANE_RIGHT_X); sx += stripeW * 2) {
            int w = std::min(stripeW, static_cast<int>(LANE_RIGHT_X) - sx);
            DrawRectangle(sx, static_cast<int>(y), w, static_cast<int>(LANE_HEIGHT), grassB);
        }

        // Soft cast shadow beneath upper wooden fence rail (instant 2.5D depth!)
        DrawRectangleGradientV(static_cast<int>(LANE_LEFT_X), static_cast<int>(y),
                               static_cast<int>(arenaW), 11,
                               ColorAlpha(Palette::INK, 0.20f), ColorAlpha(Palette::INK, 0.0f));

        // Soft organic golden-dirt hoof runway down center of each lane
        DrawRectangle(static_cast<int>(LANE_LEFT_X), static_cast<int>(y + LANE_HEIGHT * 0.30f),
                      static_cast<int>(arenaW), static_cast<int>(LANE_HEIGHT * 0.40f),
                      ColorAlpha({224, 188, 132, 255}, 0.32f));
        DrawRectangle(static_cast<int>(LANE_LEFT_X), static_cast<int>(y + LANE_HEIGHT * 0.39f),
                      static_cast<int>(arenaW), static_cast<int>(LANE_HEIGHT * 0.22f),
                      ColorAlpha({210, 168, 112, 255}, 0.28f));

        // Little storybook grass blades & tiny clover flowers near rails
        for (int g = 0; g < 6; ++g) {
            float gx = LANE_LEFT_X + 68.0f + static_cast<float>(g) * 152.0f + static_cast<float>((lane * 29) % 34);
            float gy = y + 14.0f + ((g % 2 == 0) ? 0.0f : LANE_HEIGHT - 26.0f);
            DrawLineEx({gx, gy}, {gx - 3.0f, gy - 6.0f}, 1.8f, {64, 138, 48, 210});
            DrawLineEx({gx, gy}, {gx + 3.0f, gy - 5.5f}, 1.8f, {74, 152, 54, 210});
            if ((g + lane) % 3 == 0) {
                DrawCircleV({gx + 5.0f, gy - 3.0f}, 2.4f, (lane % 2 == 0) ? Color{255, 242, 138, 220} : Color{255, 198, 224, 220});
            }
        }

        // Active lane selection highlights & animated launch chevrons for Tupi & Rara
        if (tupi.selectedLane == lane) {
            DrawRectangleGradientH(static_cast<int>(LANE_LEFT_X), static_cast<int>(y + 4),
                                   250, static_cast<int>(LANE_HEIGHT - 8),
                                   ColorAlpha(Palette::TUPI_PRIMARY, 0.38f), ColorAlpha(Palette::TUPI_PRIMARY, 0.0f));
            float cy = y + LANE_HEIGHT * 0.5f;
            float pulse = std::sin(elapsedTime_ * 8.5f) * 3.8f;
            DrawTriangle({LANE_LEFT_X + 30.0f + pulse, cy},
                         {LANE_LEFT_X + 8.0f + pulse, cy - 15.0f},
                         {LANE_LEFT_X + 8.0f + pulse, cy + 15.0f}, Palette::INK);
            DrawTriangle({LANE_LEFT_X + 27.0f + pulse, cy},
                         {LANE_LEFT_X + 10.0f + pulse, cy - 12.0f},
                         {LANE_LEFT_X + 10.0f + pulse, cy + 12.0f}, Palette::TUPI_PRIMARY);
        }
        if (rara.selectedLane == lane) {
            DrawRectangleGradientH(static_cast<int>(LANE_RIGHT_X - 250), static_cast<int>(y + 4),
                                   250, static_cast<int>(LANE_HEIGHT - 8),
                                   ColorAlpha(Palette::RARA_PRIMARY, 0.0f), ColorAlpha(Palette::RARA_PRIMARY, 0.38f));
            float cy = y + LANE_HEIGHT * 0.5f;
            float pulse = std::sin(elapsedTime_ * 8.5f) * 3.8f;
            DrawTriangle({LANE_RIGHT_X - 30.0f - pulse, cy},
                         {LANE_RIGHT_X - 8.0f - pulse, cy + 15.0f},
                         {LANE_RIGHT_X - 8.0f - pulse, cy - 15.0f}, Palette::INK);
            DrawTriangle({LANE_RIGHT_X - 27.0f - pulse, cy},
                         {LANE_RIGHT_X - 10.0f - pulse, cy + 12.0f},
                         {LANE_RIGHT_X - 10.0f - pulse, cy - 12.0f}, Palette::RARA_PRIMARY);
        }

        // Crisp wooden lane number plaques
        char laneNum[8];
        std::snprintf(laneNum, sizeof(laneNum), "%d", lane + 1);
        UIHelper::DrawTextSmooth(laneNum, static_cast<int>(LANE_LEFT_X + 9), static_cast<int>(y + 9), 14, ColorAlpha(WHITE, 0.62f));
        UIHelper::DrawTextSmooth(laneNum, static_cast<int>(LANE_RIGHT_X - 19), static_cast<int>(y + 9), 14, ColorAlpha(WHITE, 0.62f));
    }

    // 4. Midfield Chalk Line & Storybook Rodeo Star Medallion!
    float midX = (LANE_LEFT_X + LANE_RIGHT_X) * 0.5f;
    float midY = LANE_TOP_Y + arenaH * 0.5f;
    DrawCircleV({midX, midY}, 56.0f, ColorAlpha(WHITE, 0.14f));
    DrawRing({midX, midY}, 50.0f, 55.0f, 0.0f, 360.0f, 32, ColorAlpha(WHITE, 0.30f));
    UIHelper::DrawComicStarburst({midX, midY}, 14.0f, 32.0f, 5, -18.0f,
                                 ColorAlpha(Palette::UI_GOLD, 0.24f), ColorAlpha(WHITE, 0.32f));
    for (float y = LANE_TOP_Y + 8.0f; y < LANE_TOP_Y + arenaH - 8.0f; y += 22.0f) {
        DrawRectangle(static_cast<int>(midX - 2), static_cast<int>(y), 4, 12, ColorAlpha(WHITE, 0.42f));
    }

    // 4b. Dynamic Rodeo Mud Patch Hazard (slows Small/Medium cows, Large/Rocket/Golden power through!)
    const MudPatch& mud = sim_.GetMudPatch();
    if (mud.active && mud.lane >= 0 && mud.lane < LANE_COUNT) {
        float mudY = AduSapiSimulation::GetLaneCenterY(mud.lane) + 4.0f;
        float fade = std::clamp(mud.timer / 1.5f, 0.0f, 1.0f);
        float rx = mud.halfWidth;
        float ry = LANE_HEIGHT * 0.37f;

        // Organic layered mud puddles with wet specular sheen
        DrawEllipse(static_cast<int>(mud.x), static_cast<int>(mudY + 3.0f),
                    rx + 6.0f, ry + 4.0f, ColorAlpha({56, 36, 20, 255}, 0.85f * fade));
        DrawEllipse(static_cast<int>(mud.x - rx * 0.42f), static_cast<int>(mudY - 4.0f),
                    rx * 0.56f, ry * 0.82f, ColorAlpha({88, 56, 30, 255}, 0.92f * fade));
        DrawEllipse(static_cast<int>(mud.x + rx * 0.38f), static_cast<int>(mudY + 4.0f),
                    rx * 0.58f, ry * 0.84f, ColorAlpha({88, 56, 30, 255}, 0.92f * fade));
        DrawEllipse(static_cast<int>(mud.x), static_cast<int>(mudY),
                    rx * 0.92f, ry * 0.88f, ColorAlpha({104, 68, 36, 255}, 0.94f * fade));
        DrawEllipse(static_cast<int>(mud.x - rx * 0.18f), static_cast<int>(mudY - ry * 0.25f),
                    rx * 0.46f, ry * 0.34f, ColorAlpha({148, 104, 60, 255}, 0.65f * fade));

        // Animated mud bubbles / wet ripples
        for (int b = 0; b < 3; ++b) {
            float phase = std::fmod(elapsedTime_ * 1.4f + b * 0.37f, 1.0f);
            float bx = mud.x + (b - 1) * (rx * 0.45f);
            float by = mudY + ((b % 2 == 0) ? -5.0f : 6.0f);
            float br = 3.0f + phase * 7.5f;
            DrawRing({bx, by}, br - 1.2f, br, 0.0f, 360.0f, 14,
                     ColorAlpha({178, 134, 86, 255}, (1.0f - phase) * 0.72f * fade));
        }

        // Crisp readable hazard tag tucked along top edge of mud puddle
        UIHelper::DrawCenteredOutlinedText("LUMPUR!", static_cast<int>(mud.x),
                                           static_cast<int>(mudY - ry - 4.0f), 11,
                                           ColorAlpha({255, 226, 152, 255}, fade),
                                           ColorAlpha(Palette::INK, fade), 1);
    }

    // 5. Sudden Death Volumetric Golden-Crimson Stadium Floodlight Beams!
    if (isSD) {
        float sweep = std::sin(elapsedTime_ * 2.2f) * 85.0f;
        DrawTriangle({LANE_LEFT_X + 60.0f, LANE_TOP_Y},
                     {LANE_LEFT_X + 180.0f + sweep, LANE_TOP_Y + arenaH},
                     {LANE_LEFT_X + 340.0f + sweep, LANE_TOP_Y + arenaH},
                     ColorAlpha(Palette::UI_GOLD, 0.075f));
        DrawTriangle({LANE_RIGHT_X - 60.0f, LANE_TOP_Y},
                     {LANE_RIGHT_X - 340.0f - sweep, LANE_TOP_Y + arenaH},
                     {LANE_RIGHT_X - 180.0f - sweep, LANE_TOP_Y + arenaH},
                     ColorAlpha(Palette::UI_RED, 0.075f));
    }

    // 6. 3D-Beveled Wooden Rodeo Fence Rails + Rounded Posts with Iron Studs!
    for (int i = 0; i <= LANE_COUNT; ++i) {
        float y = LANE_TOP_Y + i * LANE_HEIGHT;
        float thickness = (i == 0 || i == LANE_COUNT) ? 10.0f : 6.0f;
        DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(y - thickness * 0.5f + 2.0f),
                      static_cast<int>(arenaW + 12), static_cast<int>(thickness), ColorAlpha(Palette::INK, 0.35f));
        DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(y - thickness * 0.5f),
                      static_cast<int>(arenaW + 12), static_cast<int>(thickness), Palette::WOOD_DARK);
        DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(y - thickness * 0.5f + 1.0f),
                      static_cast<int>(arenaW + 12), static_cast<int>(thickness * 0.52f), Palette::WOOD_LIGHT);

        for (float px = LANE_LEFT_X; px <= LANE_RIGHT_X + 1.0f; px += 113.0f) {
            float postR = (i == 0 || i == LANE_COUNT) ? 6.5f : 4.6f;
            DrawCircleV({px, y}, postR + 1.4f, Palette::INK);
            DrawCircleV({px, y}, postR, Palette::WOOD_MID);
            DrawCircleV({px - 1.2f, y - 1.2f}, postR * 0.45f, {226, 174, 114, 255});
        }
    }

    // 7. Festive Swaying Rodeo Bunting Flags along the Top Arena Fence!
    const Color flagCols[5] = {
        Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY,
        Palette::TUPI_ACCENT,  Palette::UI_GREEN
    };
    const int flagCount = 24;
    float flagStep = arenaW / static_cast<float>(flagCount);
    for (int f = 0; f < flagCount; ++f) {
        float fx0 = LANE_LEFT_X + f * flagStep;
        float fx1 = fx0 + flagStep;
        float fxMid = (fx0 + fx1) * 0.5f;
        float sway = std::sin(elapsedTime_ * 3.8f + static_cast<float>(f) * 0.65f) * 2.2f;
        DrawTriangle({fx0 + 3.0f, LANE_TOP_Y + 3.0f},
                     {fxMid + sway, LANE_TOP_Y + 14.0f},
                     {fx1 - 3.0f, LANE_TOP_Y + 3.0f},
                     flagCols[f % 5]);
        DrawLineEx({fx0 + 3.0f, LANE_TOP_Y + 3.0f}, {fxMid + sway, LANE_TOP_Y + 14.0f}, 1.3f, ColorAlpha(Palette::INK, 0.55f));
        DrawLineEx({fx1 - 3.0f, LANE_TOP_Y + 3.0f}, {fxMid + sway, LANE_TOP_Y + 14.0f}, 1.3f, ColorAlpha(Palette::INK, 0.55f));
    }

    // 8. Heavy Iron-Banded Barn Goal Gates (with cast ground shadow onto pasture!)
    DrawRectangleGradientH(static_cast<int>(LANE_LEFT_X + 2), static_cast<int>(LANE_TOP_Y), 14, static_cast<int>(arenaH),
                           ColorAlpha(Palette::INK, 0.28f), ColorAlpha(Palette::INK, 0.0f));
    DrawRectangleGradientH(static_cast<int>(LANE_RIGHT_X - 16), static_cast<int>(LANE_TOP_Y), 14, static_cast<int>(arenaH),
                           ColorAlpha(Palette::INK, 0.0f), ColorAlpha(Palette::INK, 0.28f));

    DrawRectangle(static_cast<int>(LANE_LEFT_X - 8), static_cast<int>(LANE_TOP_Y), 11, static_cast<int>(arenaH), Palette::INK);
    DrawRectangle(static_cast<int>(LANE_LEFT_X - 6), static_cast<int>(LANE_TOP_Y + 2), 7, static_cast<int>(arenaH - 4), Palette::TUPI_PRIMARY);
    DrawRectangle(static_cast<int>(LANE_RIGHT_X - 3), static_cast<int>(LANE_TOP_Y), 11, static_cast<int>(arenaH), Palette::INK);
    DrawRectangle(static_cast<int>(LANE_RIGHT_X - 1), static_cast<int>(LANE_TOP_Y + 2), 7, static_cast<int>(arenaH - 4), Palette::RARA_PRIMARY);
}

void AduSapiScene::DrawCow(const CowEntity& cow, bool boosted) const {
    const bool isTupi = (cow.owner == PlayerId::Tupi);
    const float dir = isTupi ? 1.0f : -1.0f;
    const Vector2 cowPos{cow.x, AduSapiSimulation::GetLaneCenterY(cow.lane) + 5.0f};

    // Dynamic comic speed-lines for Sapi Roket & glowing aura ring for Sapi Emas!
    if (cow.type == CowType::Rocket && !cow.isClashing) {
        for (int s = 0; s < 3; ++s) {
            float oy = -14.0f + s * 11.0f;
            float len = 24.0f + 12.0f * std::sin(elapsedTime_ * 24.0f + s * 1.9f);
            Vector2 p0{cowPos.x - dir * (cow.halfWidth + 4.0f), cowPos.y + oy};
            Vector2 p1{p0.x - dir * len, p0.y};
            DrawLineEx(p0, p1, 3.0f, ColorAlpha({255, 212, 92, 255}, 0.85f));
            DrawLineEx(p0, {p0.x - dir * len * 0.55f, p0.y}, 1.8f, ColorAlpha(WHITE, 0.90f));
        }
    } else if (cow.type == CowType::Golden) {
        float pulse = 1.0f + 0.08f * std::sin(elapsedTime_ * 9.0f + cow.id);
        DrawEllipse(static_cast<int>(cowPos.x), static_cast<int>(cowPos.y + 4.0f),
                    cow.halfWidth * 1.18f * pulse, 28.0f * pulse, ColorAlpha(Palette::UI_GOLD, 0.22f));
    }

    CowDrawParams params{};
    params.pos = cowPos;
    params.halfWidth = cow.halfWidth;
    params.dir = dir;
    params.sizeClass = MapCowTypeToClass(cow.type);
    params.teamPrimary = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    params.teamAccent  = isTupi ? Palette::TUPI_ACCENT : Palette::RARA_ACCENT;
    params.spotColor   = isTupi ? Color{102, 54, 34, 255} : Color{82, 42, 74, 255};
    params.animPhase   = cow.animPhase;
    params.elapsedTime = elapsedTime_;
    params.idSeed      = static_cast<float>(cow.id);
    params.isClashing  = cow.isClashing;
    params.isBeingPushed = cow.isBeingPushed;
    params.boosted     = boosted;
    params.weightBadge = cow.weight;
    CowRenderer::DrawPremiumCow(params);
}

void AduSapiScene::DrawMiniCowIcon(Vector2 center, CowType type, PlayerId owner, float scale) const {
    bool isTupi = (owner == PlayerId::Tupi);
    Color teamCol = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    Color spotCol = isTupi ? Color{102, 54, 34, 255} : Color{82, 42, 74, 255};
    CowRenderer::DrawPremiumCowPortrait(center, MapCowTypeToClass(type), teamCol, spotCol, scale);
}

void AduSapiScene::DrawClashBadges() const {
    for (const auto& clash : sim_.GetActiveClashes()) {
        float laneY = AduSapiSimulation::GetLaneCenterY(clash.lane);
        float y = laneY - 36.0f;
        float x = std::clamp(clash.seamX, LANE_LEFT_X + 68.0f, LANE_RIGHT_X - 68.0f);

        // Comic-book spiky POW starburst pulsing right at the head-butt seam!
        float pulse = 1.0f + 0.15f * std::sin(elapsedTime_ * 22.0f + clash.lane);
        UIHelper::DrawComicStarburst({clash.seamX, laneY + 2.0f}, 9.0f * pulse, 18.0f * pulse, 8,
                                     elapsedTime_ * 120.0f, Palette::UI_GOLD, Palette::INK);
        UIHelper::DrawComicStarburst({clash.seamX, laneY + 2.0f}, 4.5f * pulse, 10.0f * pulse, 6,
                                     -elapsedTime_ * 90.0f, WHITE, Palette::UI_GOLD);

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

        int textW = UIHelper::MeasureTextSmooth(label.c_str(), 15);
        Rectangle pill{x - (textW + 24) * 0.5f, y - 14.0f, static_cast<float>(textW + 24), 26.0f};
        Color border = (clash.pushDir > 0) ? Palette::TUPI_PRIMARY
                     : (clash.pushDir < 0) ? Palette::RARA_PRIMARY
                                           : Palette::UI_GOLD;
        UIHelper::DrawPanel(pill, ColorAlpha(Palette::UI_PANEL, 0.94f), border, 0.55f, 2.5f);
        UIHelper::DrawCenteredOutlinedText(label.c_str(), static_cast<int>(x), static_cast<int>(y - 8.5f), 15, WHITE, Palette::INK, 1);
    }
}

void AduSapiScene::DrawSideCharacters() const {
    auto drawRodeoPedestal = [](Vector2 pos, Color teamCol) {
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 8.0f), 36.0f, 13.0f, ColorAlpha(Palette::INK, 0.34f));
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 4.0f), 33.0f, 11.0f, Palette::WOOD_DARK);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 1.0f), 30.0f, 9.5f, Palette::WOOD_LIGHT);
        DrawEllipseLines(static_cast<int>(pos.x), static_cast<int>(pos.y + 1.0f), 30.0f, 9.5f, teamCol);
    };

    // Tupi on the left barn rodeo cheer platform
    Vector2 tupiBase{104.0f, charDisplayY_[0]};
    drawRodeoPedestal(tupiBase, Palette::TUPI_PRIMARY);
    CharacterVisualState tupiVS;
    tupiVS.pos = tupiBase;
    tupiVS.facing = {1.0f, 0.0f};
    tupiVS.walkPhase = charAnimPhase_[0];
    tupiVS.hopHeight = charHop_[0];
    tupiVS.emoteTimer = (sim_.GetPlayer(PlayerId::Tupi).boostTimer > 0.0f) ? 0.5f : charEmoteTimer_[0];
    tupiVS.scale = 1.05f;
    tupiVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tupiVS);

    // Rara on the right barn rodeo cheer platform
    Vector2 raraBase{SCREEN_WIDTH - 104.0f, charDisplayY_[1]};
    drawRodeoPedestal(raraBase, Palette::RARA_PRIMARY);
    CharacterVisualState raraVS;
    raraVS.pos = raraBase;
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
    DrawPlayerHUD(PlayerId::Tupi, {14.0f, 8.0f, 526.0f, 134.0f}, false);
    DrawPlayerHUD(PlayerId::Rara, {SCREEN_WIDTH - 540.0f, 8.0f, 526.0f, 134.0f}, true);

    // Center title & match timer (carved rodeo wood-and-gold plaque!)
    Rectangle centerBox{556.0f, 8.0f, 168.0f, 132.0f};
    bool isSD = sim_.IsSuddenDeath();
    UIHelper::DrawPanel(centerBox, isSD ? Color{68, 22, 30, 246} : Color{44, 34, 28, 244},
                        isSD ? Palette::UI_RED : Palette::UI_GOLD, 0.18f, isSD ? 2.8f : 2.4f);
    UIHelper::DrawCenteredOutlinedText("ADU SAPI", SCREEN_WIDTH / 2, 16, 23, Palette::UI_GOLD, Palette::INK, 2);
    if (isSD) {
        UIHelper::DrawCenteredText("SUDDEN DEATH 2x!", SCREEN_WIDTH / 2, 44, 13, Palette::UI_RED);
    } else {
        UIHelper::DrawCenteredText("STADION RODEO", SCREEN_WIDTH / 2, 44, 12, Palette::TUPI_SECONDARY);
    }

    int totalSec = static_cast<int>(sim_.GetMatchTime());
    char timerBuf[16];
    std::snprintf(timerBuf, sizeof(timerBuf), "%02d:%02d", totalSec / 60, totalSec % 60);
    UIHelper::DrawCenteredOutlinedText(timerBuf, SCREEN_WIDTH / 2, 66, 28, isSD ? Palette::UI_GOLD : WHITE, Palette::INK, 2);

    UIHelper::DrawCenteredText("2P COUCH | Esc: Jeda", SCREEN_WIDTH / 2, 112, 11, Palette::UI_MUTED);

    // Bottom controls strip (Pure 2-Player Local Couch controls)
    const auto& p1 = input.GetState(PlayerId::Tupi);
    const auto& p2 = input.GetState(PlayerId::Rara);
    Rectangle footer{14.0f, SCREEN_HEIGHT - 48.0f, SCREEN_WIDTH - 28.0f, 40.0f};
    UIHelper::DrawPanel(footer, Color{34, 28, 24, 242}, ColorAlpha(Palette::UI_GOLD, 0.72f), 0.35f, 1.8f);

    std::string p1Hint = p1.gamepadConnected
        ? ("P1 TUPI " + p1.controllerTag + ": D-Pad Jalur | [X] Kirim | [Kotak] Boost/Stampede")
        : "P1 TUPI [KB]: W/S Jalur | F Kirim Sapi | G Boost / Stampede";
    std::string p2Hint = p2.gamepadConnected
        ? ("P2 RARA " + p2.controllerTag + ": D-Pad Jalur | [X] Kirim | [Kotak] Boost/Stampede")
        : "P2 RARA [KB]: Atas/Bawah Jalur | K Kirim Sapi | L Boost / Stampede";

    UIHelper::DrawTextSmooth(p1Hint.c_str(), 30, SCREEN_HEIGHT - 35, 13, Palette::TUPI_SECONDARY);
    int p2W = UIHelper::MeasureTextSmooth(p2Hint.c_str(), 13);
    UIHelper::DrawTextSmooth(p2Hint.c_str(), SCREEN_WIDTH - 30 - p2W, SCREEN_HEIGHT - 35, 13, Palette::RARA_SECONDARY);
}

void AduSapiScene::DrawPlayerHUD(PlayerId player, Rectangle area, bool alignRight) const {
    const int idx = static_cast<int>(player);
    const auto& p = sim_.GetPlayer(player);
    const bool isTupi = (player == PlayerId::Tupi);
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color lightAccent = isTupi ? Palette::TUPI_SECONDARY : Palette::RARA_SECONDARY;

    Color panelBorder = (p.hurtFlash > 0.1f) ? Palette::UI_RED : accent;
    UIHelper::DrawPanel(area, Color{32, 34, 46, 242}, panelBorder, 0.14f, 2.5f);

    // 1. Top row: Symmetric Name + HP Bar for both couch players
    const float hpBarW = 340.0f;
    float hpBarX = alignRight ? (area.x + 14.0f) : (area.x + area.width - hpBarW - 14.0f);
    Rectangle hpRect{hpBarX, area.y + 10.0f, hpBarW, 26.0f};

    const char* pTitle = isTupi ? "P1 TUPI" : "P2 RARA";
    if (!alignRight) {
        UIHelper::DrawOutlinedText(pTitle, static_cast<int>(area.x + 16), static_cast<int>(area.y + 12), 21, accent, Palette::INK, 2);
    } else {
        int tw = UIHelper::MeasureTextSmooth(pTitle, 21);
        UIHelper::DrawOutlinedText(pTitle, static_cast<int>(area.x + area.width - tw - 14), static_cast<int>(area.y + 12), 21, accent, Palette::INK, 2);
    }

    char hpBuf[32];
    std::snprintf(hpBuf, sizeof(hpBuf), "HP %d / %d", p.hp, MAX_HP);
    Color hpCol = (p.hp > 50) ? Palette::UI_GREEN : (p.hp > 25 ? Palette::UI_AMBER : Palette::UI_RED);
    UIHelper::DrawProgressBar(hpRect, displayHp_[idx] / static_cast<float>(MAX_HP),
                              hpCol, {20, 26, 36, 230}, WHITE, hpBuf);

    // 2. Bottom row: Current Cow + Next Cow + Boost & Stampede Ulti Box
    float rowY = area.y + 44.0f;
    float rowH = 80.0f;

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
    UIHelper::DrawTextSmooth("SEKARANG", static_cast<int>(curBox.x + 10), static_cast<int>(curBox.y + 6), 11, lightAccent);
    DrawMiniCowIcon({curBox.x + 38.0f, curBox.y + 46.0f}, p.currentCow, player, 0.92f);
    UIHelper::DrawTextSmooth(curSpec.name, static_cast<int>(curBox.x + 74), static_cast<int>(curBox.y + 22), 16, WHITE);
    char statBuf[48];
    std::snprintf(statBuf, sizeof(statBuf), "Bobot:%d  Dmg:%d", curSpec.weight, curSpec.damage);
    UIHelper::DrawTextSmooth(statBuf, static_cast<int>(curBox.x + 74), static_cast<int>(curBox.y + 43), 13, Palette::UI_GOLD);

    // Spawn cooldown mini-bar inside Current Cow Box
    float spawnReady = 1.0f - (p.spawnCooldown / std::max(0.01f, sim_.GetCurrentSpawnCooldownMax()));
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

    // Boost + Super Stampede Ulti Box
    bool stampedeReady = (p.stampedeCharge >= 100.0f);
    bool boostActive = (p.boostTimer > 0.0f);
    bool boostReady = (p.boostCooldown <= 0.0f);
    float pulse = 0.5f + 0.5f * std::sin(elapsedTime_ * 9.0f);

    Color boxBg = stampedeReady
        ? Color{static_cast<unsigned char>(92 + static_cast<int>(pulse * 26)),
                static_cast<unsigned char>(64 + static_cast<int>(pulse * 18)), 16, 244}
        : (boostActive ? Color{78, 62, 24, 235} : Palette::UI_PANEL_LIGHT);
    Color boxBorder = stampedeReady ? Palette::UI_GOLD
                    : (boostActive ? Palette::UI_GOLD : (boostReady ? Palette::UI_GREEN : Palette::UI_BORDER));
    UIHelper::DrawPanel(boostBox, boxBg, boxBorder, 0.18f, stampedeReady ? 2.8f : 2.0f);

    int boxCx = static_cast<int>(boostBox.x + boostBox.width * 0.5f);
    if (stampedeReady) {
        UIHelper::DrawCenteredOutlinedText("STAMPEDE SIAP!", boxCx, static_cast<int>(boostBox.y + 7), 12, Palette::UI_GOLD, Palette::INK, 1);
        UIHelper::DrawCenteredOutlinedText("3 JALUR!", boxCx, static_cast<int>(boostBox.y + 25), 18, WHITE, Palette::INK, 2);
        Rectangle ultBar{boostBox.x + 10.0f, boostBox.y + 51.0f, boostBox.width - 20.0f, 20.0f};
        UIHelper::DrawProgressBar(ultBar, 1.0f, Palette::UI_GOLD, {28, 20, 12, 230}, WHITE, "TEKAN AKSI 2!");
    } else {
        UIHelper::DrawCenteredText("BOOST & ULTI", boxCx, static_cast<int>(boostBox.y + 5), 10,
                                   boostActive ? Palette::UI_GOLD : Palette::UI_MUTED);
        Rectangle boostBar{boostBox.x + 10.0f, boostBox.y + 22.0f, boostBox.width - 20.0f, 18.0f};
        if (boostActive) {
            char buf[24];
            std::snprintf(buf, sizeof(buf), "+3 AKTIF %.1fs", p.boostTimer);
            UIHelper::DrawProgressBar(boostBar, p.boostTimer / BOOST_DURATION, Palette::UI_GOLD,
                                      {24, 28, 38, 220}, WHITE, buf);
        } else if (boostReady) {
            UIHelper::DrawProgressBar(boostBar, 1.0f, Palette::UI_GREEN,
                                      {24, 28, 38, 220}, WHITE, "BOOST SIAP!");
        } else {
            char buf[24];
            std::snprintf(buf, sizeof(buf), "CD %.1fs", p.boostCooldown);
            float pct = 1.0f - (p.boostCooldown / BOOST_COOLDOWN);
            UIHelper::DrawProgressBar(boostBar, pct, Palette::UI_AMBER,
                                      {24, 28, 38, 220}, ColorAlpha(WHITE, 0.45f), buf);
        }

        // Super Stampede Ulti charge bar at bottom of Boost Box
        char ultBuf[28];
        std::snprintf(ultBuf, sizeof(ultBuf), "STAMPEDE %d%%", static_cast<int>(p.stampedeCharge));
        Rectangle ultBar{boostBox.x + 10.0f, boostBox.y + 49.0f, boostBox.width - 20.0f, 20.0f};
        UIHelper::DrawProgressBar(ultBar, p.stampedeCharge / 100.0f, accent,
                                  {20, 22, 32, 230}, Palette::UI_GOLD, ultBuf);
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

    Rectangle modal{SCREEN_WIDTH * 0.5f - 320.0f, 82.0f, 640.0f, 562.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 68.0f, 134.0f}, 1.35f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 68.0f, 134.0f}, 1.35f, Palette::UI_GOLD);

    UIHelper::DrawCenteredTextShadow(title, SCREEN_WIDTH / 2, 108, 44, winColor);
    UIHelper::DrawCenteredText("Juara Adu Sapi Stadion Rodeo!", SCREEN_WIDTH / 2, 158, 17, Palette::UI_GOLD);

    // Winner character celebrating
    CharacterVisualState winChar;
    winChar.pos = {SCREEN_WIDTH * 0.5f, 272.0f};
    winChar.facing = {0.0f, 1.0f};
    winChar.walkPhase = elapsedTime_ * 1.4f;
    winChar.hopHeight = std::fabs(std::sin(elapsedTime_ * 6.0f)) * 18.0f;
    winChar.emoteTimer = 1.0f;
    winChar.scale = 1.36f;
    winChar.showNameTag = false;
    CharacterRenderer::DrawCharacter(winner, winChar);

    // Crisp match stat pills
    const auto& p1 = sim_.GetPlayer(PlayerId::Tupi);
    const auto& p2 = sim_.GetPlayer(PlayerId::Rara);
    char p1Val[32], p2Val[32], timeVal[32];
    std::snprintf(p1Val, sizeof(p1Val), "%d HP | %d Sapi", p1.hp, p1.cowsSent);
    std::snprintf(p2Val, sizeof(p2Val), "%d HP | %d Sapi", p2.hp, p2.cowsSent);
    int secs = static_cast<int>(sim_.GetMatchTime());
    std::snprintf(timeVal, sizeof(timeVal), "%02d:%02d", secs / 60, secs % 60);

    UIHelper::DrawStatPill({modal.x + 26.0f, 312.0f, 206.0f, 46.0f}, "P1 TUPI", p1Val, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + 242.0f, 312.0f, 156.0f, 46.0f}, "DURASI", timeVal, Palette::UI_GOLD);
    UIHelper::DrawStatPill({modal.x + 408.0f, 312.0f, 206.0f, 46.0f}, "P2 RARA", p2Val, Palette::RARA_PRIMARY);

    // Persistent 2P Rivalry Scoreboard + Shared Bintang Taman Reward Pill!
    const auto& save = SaveManager::Get();
    char rivalBuf[64], starBuf[64];
    std::snprintf(rivalBuf, sizeof(rivalBuf), "TUPI %d  -  %d RARA",
                  save.stats.aduSapiTupiWins, save.stats.aduSapiRaraWins);
    std::snprintf(starBuf, sizeof(starBuf), "+15 BINTANG! (Total: %d)", save.playgroundStars);

    UIHelper::DrawStatPill({modal.x + 26.0f, 370.0f, 314.0f, 48.0f}, "RIVALITAS ADU SAPI", rivalBuf, winColor);
    UIHelper::DrawStatPill({modal.x + 350.0f, 370.0f, 264.0f, 48.0f}, "HADIAH BINTANG TAMAN", starBuf, Palette::UI_GOLD);

    const char* options[2] = {"Main Lagi (Rematch)", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 100.0f, 474.0f + i * 64.0f, modal.width - 200.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, options[i], i == victorySelection_, winColor, elapsedTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 24.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
