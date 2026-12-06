#include "scenes/DuelScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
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
    sparks3D_.clear();
    pops_.clear();

    camTargetSmooth_ = {0.0f, 1.45f, 0.0f};
    camDistSmooth_ = 16.5f;
    camYawSmooth_ = 0.0f;

    cam3D_.position = {0.0f, 4.4f, 16.5f};
    cam3D_.target = camTargetSmooth_;
    cam3D_.up = {0.0f, 1.0f, 0.0f};
    cam3D_.fovy = 36.0f;
    cam3D_.projection = CAMERA_PERSPECTIVE;

    trailHp_ = {MAX_HP, MAX_HP};
    comboCount_ = {0, 0};
    comboBannerTimer_ = {0.0f, 0.0f};

    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    hitZoomKick_ = 0.0f;
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
}

void DuelScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    hitZoomKick_ = std::max(0.0f, hitZoomKick_ - dt * 4.5f);
    particles_.Update(dt);

    // Update 3D hit sparks & shockwave rings
    for (auto it = sparks3D_.begin(); it != sparks3D_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = sparks3D_.erase(it);
        } else {
            if (!it->isRing) {
                it->pos.x += it->vel.x * dt;
                it->pos.y += it->vel.y * dt;
                it->pos.z += it->vel.z * dt;
                it->vel.y -= 9.5f * dt;
            }
            ++it;
        }
    }

    // Update floating 3D-projected comic callouts
    for (auto it = pops_.begin(); it != pops_.end();) {
        it->life -= dt;
        it->worldPos.y += 1.25f * dt;
        if (it->life <= 0.0f) {
            it = pops_.erase(it);
        } else {
            ++it;
        }
    }

    // Delayed Tekken yellow damage drain trail + combo banner decay
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        float curHp = sim_.GetFighter(static_cast<PlayerId>(i)).hp;
        if (curHp > trailHp_[i]) {
            trailHp_[i] = curHp;
        } else if (trailHp_[i] > curHp) {
            trailHp_[i] = std::max(curHp, trailHp_[i] - dt * 28.0f);
        }
        comboBannerTimer_[i] = std::max(0.0f, comboBannerTimer_[i] - dt);
        if (comboBannerTimer_[i] <= 0.0f) {
            comboCount_[i] = 0;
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
        UpdateTekkenCamera(dt);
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
    UpdateTekkenCamera(dt);

    // Emit fiery 3D sparks during Tupi's Blazing Fox Dash!
    const auto& tupi = sim_.GetFighter(PlayerId::Tupi);
    if (tupi.dashTimer > 0.0f) {
        Vector3 w = Fighter3DRenderer::SimPosToWorld3D(tupi.rect.x + tupi.rect.width * 0.5f,
                                                       tupi.rect.y + tupi.rect.height * 0.5f);
        Spark3D sp;
        sp.pos = w;
        sp.vel = {static_cast<float>(GetRandomValue(-20, 20)) * 0.1f,
                  static_cast<float>(GetRandomValue(10, 35)) * 0.1f,
                  static_cast<float>(GetRandomValue(-20, 20)) * 0.1f};
        sp.color = (GetRandomValue(0, 1) == 0) ? Palette::TUPI_PRIMARY : Palette::UI_GOLD;
        sp.size = 0.16f;
        sp.maxLife = 0.28f;
        sp.life = sp.maxLife;
        sparks3D_.push_back(sp);
    }
}

void DuelScene::UpdateTekkenCamera(float dt) {
    const auto& p1 = sim_.GetFighter(PlayerId::Tupi);
    const auto& p2 = sim_.GetFighter(PlayerId::Rara);

    Vector3 w1 = Fighter3DRenderer::SimPosToWorld3D(p1.rect.x + p1.rect.width * 0.5f, p1.rect.y + p1.rect.height * 0.5f);
    Vector3 w2 = Fighter3DRenderer::SimPosToWorld3D(p2.rect.x + p2.rect.width * 0.5f, p2.rect.y + p2.rect.height * 0.5f);

    Vector3 mid{(w1.x + w2.x) * 0.5f, std::max(1.35f, (w1.y + w2.y) * 0.42f + 0.65f), 0.0f};
    float sepX = std::fabs(w1.x - w2.x);
    float sepY = std::fabs(w1.y - w2.y);

    // Dynamic Tekken camera distance: tight & dramatic in melee, wide & clear across stage!
    float targetDist = std::clamp(11.6f + sepX * 0.62f + sepY * 0.75f, 12.6f, 20.5f) - hitZoomKick_ * 0.9f;

    // Subtle Tekken dramatic oblique yaw orbit following the stage balance
    float targetYaw = std::clamp(-mid.x * 0.022f, -0.18f, 0.18f) + std::sin(visualTime_ * 0.55f) * 0.03f;

    // On round KO / victory, zoom dramatically closer onto the winner!
    if (sim_.IsRoundOver() || sim_.IsMatchOver()) {
        const auto& winF = sim_.GetFighter(sim_.IsMatchOver() ? sim_.GetMatchWinner() : sim_.GetRoundWinner());
        Vector3 winW = Fighter3DRenderer::SimPosToWorld3D(winF.rect.x + winF.rect.width * 0.5f,
                                                          winF.rect.y + winF.rect.height * 0.5f);
        mid = {winW.x * 0.65f, std::max(1.25f, winW.y + 0.45f), 0.0f};
        targetDist = 11.2f;
        targetYaw = std::sin(visualTime_ * 0.8f) * 0.24f;
    }

    float lerpRate = std::min(1.0f, dt * 6.5f);
    camTargetSmooth_.x += (mid.x - camTargetSmooth_.x) * lerpRate;
    camTargetSmooth_.y += (mid.y - camTargetSmooth_.y) * lerpRate;
    camDistSmooth_ += (targetDist - camDistSmooth_) * lerpRate;
    camYawSmooth_ += (targetYaw - camYawSmooth_) * lerpRate;

    float shakeX = 0.0f;
    float shakeY = 0.0f;
    if (shakeTimer_ > 0.0f) {
        float mag = shakeIntensity_ * 0.035f * (shakeTimer_ / 0.25f);
        shakeX = std::sin(visualTime_ * 74.0f) * mag;
        shakeY = std::cos(visualTime_ * 88.0f) * mag;
    }

    float camElevation = 2.45f + (camDistSmooth_ - 12.6f) * 0.14f;
    cam3D_.target = {camTargetSmooth_.x + shakeX * 0.5f, camTargetSmooth_.y + shakeY * 0.5f, 0.0f};
    cam3D_.position = {
        camTargetSmooth_.x + std::sin(camYawSmooth_) * camDistSmooth_ + shakeX,
        camElevation + camTargetSmooth_.y * 0.30f + shakeY,
        std::cos(camYawSmooth_) * camDistSmooth_
    };
}

void DuelScene::ProcessEvents() {
    auto spawnBurst3D = [&](Vector3 wPos, Color col, int count, float speed, bool withRing) {
        for (int i = 0; i < count; ++i) {
            Spark3D sp;
            sp.pos = wPos;
            float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            float elev = static_cast<float>(GetRandomValue(-30, 75)) * DEG2RAD;
            float spd = speed * (0.55f + static_cast<float>(GetRandomValue(0, 100)) * 0.008f);
            sp.vel = {std::cos(a) * std::cos(elev) * spd,
                      std::sin(elev) * spd + 1.8f,
                      std::sin(a) * std::cos(elev) * spd};
            sp.color = (i % 3 == 0) ? WHITE : col;
            sp.size = 0.10f + static_cast<float>(GetRandomValue(0, 10)) * 0.012f;
            sp.maxLife = 0.32f + static_cast<float>(GetRandomValue(0, 20)) * 0.01f;
            sp.life = sp.maxLife;
            sparks3D_.push_back(sp);
        }
        if (withRing) {
            Spark3D ring;
            ring.pos = wPos;
            ring.color = col;
            ring.isRing = true;
            ring.startRadius = 0.25f;
            ring.endRadius = 1.85f;
            ring.maxLife = 0.26f;
            ring.life = ring.maxLife;
            sparks3D_.push_back(ring);
        }
    };

    for (const auto& ev : sim_.GetFrameEvents()) {
        Vector3 wPos = Fighter3DRenderer::SimPosToWorld3D(ev.pos.x, ev.pos.y, 0.0f);
        switch (ev.type) {
            case DuelEventType::HitLanded: {
                int atkIdx = static_cast<int>(ev.actor);
                comboCount_[atkIdx]++;
                comboBannerTimer_[atkIdx] = 1.35f;

                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                spawnBurst3D(wPos, Palette::UI_GOLD, ev.value >= 16 ? 16 : 10, ev.value >= 16 ? 6.5f : 4.5f, true);
                spawnBurst3D(wPos, col, 6, 4.0f, false);

                shakeTimer_ = (ev.value >= 16) ? 0.24f : 0.12f;
                shakeIntensity_ = (ev.value >= 16) ? 9.5f : 4.5f;
                hitZoomKick_ = (ev.value >= 16) ? 1.0f : 0.45f;

                ComicPop pop;
                pop.worldPos = {wPos.x, wPos.y + 0.85f, 0.0f};
                pop.text = (ev.value >= 20) ? "SUPER HIT!" : (ev.value >= 16 ? "CRITICAL!" : "POW!");
                pop.color = (ev.value >= 16) ? Palette::UI_GOLD : WHITE;
                pop.life = 0.58f;
                pop.maxLife = 0.58f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::HitBlocked: {
                spawnBurst3D(wPos, {108, 224, 255, 255}, 8, 3.8f, true);
                ComicPop pop;
                pop.worldPos = {wPos.x, wPos.y + 0.80f, 0.0f};
                pop.text = "GUARD!";
                pop.color = {120, 228, 255, 255};
                pop.life = 0.48f;
                pop.maxLife = 0.48f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::SpecialUsed: {
                Color col = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_ACCENT;
                spawnBurst3D(wPos, col, 14, 5.2f, true);
                break;
            }
            case DuelEventType::PowerupCollected: {
                Color col = (ev.value == 1) ? Palette::UI_GREEN : Palette::UI_GOLD;
                spawnBurst3D(wPos, col, 14, 4.8f, true);
                ComicPop pop;
                pop.worldPos = {wPos.x, wPos.y + 0.85f, 0.0f};
                pop.text = (ev.value == 1) ? "+18 HP!" : "RAGE FULL!";
                pop.color = col;
                pop.life = 0.72f;
                pop.maxLife = 0.72f;
                pops_.push_back(pop);
                break;
            }
            case DuelEventType::RoundEnded:
                shakeTimer_ = 0.34f;
                shakeIntensity_ = 11.5f;
                hitZoomKick_ = 1.25f;
                spawnBurst3D(wPos, Palette::UI_GOLD, 24, 7.5f, true);
                break;
            case DuelEventType::MatchEnded:
                spawnBurst3D(wPos, Palette::UI_GOLD, 32, 8.5f, true);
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

void DuelScene::DrawSunsetSkyBackdrop() const {
    // Rich Tekken sunset temple sky gradient (deep twilight indigo -> warm amber sunset horizon!)
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 430, {42, 68, 134, 255}, {252, 148, 92, 255});
    DrawRectangleGradientV(0, 430, SCREEN_WIDTH, SCREEN_HEIGHT - 430, {252, 148, 92, 255}, {122, 62, 68, 255});

    // Dramatic glowing golden sunset sun behind the 3D Torii gate
    Vector2 sun{SCREEN_WIDTH * 0.5f, 254.0f};
    DrawCircleV(sun, 132.0f, ColorAlpha({255, 224, 134, 255}, 0.22f));
    DrawCircleV(sun, 94.0f, ColorAlpha({255, 236, 164, 255}, 0.40f));
    DrawCircleV(sun, 66.0f, {255, 244, 198, 255});

    // Soft layered sunset clouds drifting lazily
    for (int i = 0; i < 4; ++i) {
        float cx = std::fmod(i * 340.0f + visualTime_ * (8.0f + i * 2.5f), SCREEN_WIDTH + 240.0f) - 120.0f;
        float cy = 128.0f + (i % 2) * 44.0f;
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 96.0f, 18.0f, ColorAlpha({255, 214, 174, 255}, 0.34f));
        DrawEllipse(static_cast<int>(cx + 38.0f), static_cast<int>(cy - 8.0f), 64.0f, 15.0f, ColorAlpha({255, 232, 202, 255}, 0.32f));
    }

    // Distant silhouetted misty mountain ridge framing the sunset temple vista
    DrawTriangle({-40, 440}, {260, 290}, {560, 440}, ColorAlpha({88, 62, 92, 255}, 0.55f));
    DrawTriangle({340, 440}, {640, 272}, {940, 440}, ColorAlpha({76, 54, 86, 255}, 0.62f));
    DrawTriangle({720, 440}, {1040, 298}, {1340, 440}, ColorAlpha({88, 62, 92, 255}, 0.55f));
}

void DuelScene::Draw(const InputManager& input) const {
    // Compute exact 16:9 viewport matching main.cpp so 3D and 2D align identically at 720p, 1080p, or resized windows
    int winW = GetScreenWidth();
    int winH = GetScreenHeight();
    float scale = std::min(static_cast<float>(winW) / static_cast<float>(SCREEN_WIDTH),
                           static_cast<float>(winH) / static_cast<float>(SCREEN_HEIGHT));
    int destW = static_cast<int>(SCREEN_WIDTH * scale);
    int destH = static_cast<int>(SCREEN_HEIGHT * scale);
    int destX = (winW - destW) / 2;
    int destY = (winH - destH) / 2;

    Camera2D viewportCam{};
    viewportCam.offset = {static_cast<float>(destX), static_cast<float>(destY)};
    viewportCam.target = {0.0f, 0.0f};
    viewportCam.rotation = 0.0f;
    viewportCam.zoom = scale;

    // 1. Draw vibrant 2D sunset temple sky backdrop inside active 1280x720 virtual 2D mode
    DrawSunsetSkyBackdrop();

    // 2. Switch cleanly into native 3D Tekken perspective mode!
    EndMode2D();
    float dpiX = static_cast<float>(GetRenderWidth()) / static_cast<float>(std::max(1, winW));
    float dpiY = static_cast<float>(GetRenderHeight()) / static_cast<float>(std::max(1, winH));
    rlViewport(static_cast<int>(destX * dpiX),
               static_cast<int>((winH - destY - destH) * dpiY),
               static_cast<int>(destW * dpiX),
               static_cast<int>(destH * dpiY));

    BeginMode3D(cam3D_);
    Fighter3DRenderer::BeginLit3DFrame(cam3D_);
    Fighter3DRenderer::DrawTekken3DStage(sim_.GetPlatforms(), visualTime_);

    for (const auto& pu : sim_.GetPowerups()) {
        Fighter3DRenderer::Draw3DPowerup(pu, visualTime_);
    }

    bool roundOver = sim_.IsRoundOver();
    PlayerId rWin = sim_.GetRoundWinner();
    Fighter3DRenderer::Draw3DFighter(sim_.GetFighter(PlayerId::Tupi), roundOver && rWin == PlayerId::Tupi, visualTime_);
    Fighter3DRenderer::Draw3DFighter(sim_.GetFighter(PlayerId::Rara), roundOver && rWin == PlayerId::Rara, visualTime_);

    for (const auto& proj : sim_.GetProjectiles()) {
        Fighter3DRenderer::Draw3DProjectile(proj, visualTime_);
    }

    Fighter3DRenderer::Draw3DSparksAndPetals(sparks3D_, visualTime_);
    EndMode3D();

    // Restore full framebuffer viewport & 1280x720 virtual 2D mode for crisp Tekken HUD & overlays
    rlViewport(0, 0, GetRenderWidth(), GetRenderHeight());
    BeginMode2D(viewportCam);

    DrawFighterIndicators3DProjected(cam3D_, destW, destH);
    DrawComicPops(cam3D_, destW, destH);
    particles_.Draw();

    // Dramatic Tekken center Round / K.O. banners
    if (sim_.IsRoundOver() && !sim_.IsMatchOver()) {
        const char* winTxt = (sim_.GetRoundWinner() == PlayerId::Tupi) ? "K.O.! TUPI WINS!" : "K.O.! RARA WINS!";
        Color col = (sim_.GetRoundWinner() == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 240.0f}, 92.0f, 140.0f, 12, visualTime_ * 28.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.36f), ColorAlpha(col, 0.42f));
        UIHelper::DrawCenteredOutlinedText(winTxt, SCREEN_WIDTH / 2, 220, 42, Palette::UI_GOLD, Palette::INK, 3);
    } else if (sim_.GetRoundBannerTimer() > 0.01f && !sim_.IsMatchOver()) {
        char buf[36];
        std::snprintf(buf, sizeof(buf), "ROUND %d  -  FIGHT!", sim_.GetRoundNumber());
        UIHelper::DrawCenteredOutlinedText(buf, SCREEN_WIDTH / 2, 214, 42, Palette::UI_GOLD, Palette::INK, 3);
    }

    DrawTekkenHUD(input);

    if (sim_.IsMatchOver()) {
        DrawMatchOverOverlay();
    }
}

void DuelScene::DrawFighterIndicators3DProjected(const Camera3D& cam, int viewW, int viewH) const {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        PlayerId pid = static_cast<PlayerId>(i);
        const auto& f = sim_.GetFighter(pid);
        float headLift = (pid == PlayerId::Rara) ? 86.0f : 72.0f;
        Vector3 headTop = Fighter3DRenderer::SimPosToWorld3D(f.rect.x + f.rect.width * 0.5f,
                                                             f.rect.y - headLift, 0.0f);
        Vector2 pt = Fighter3DRenderer::World3DToVirtual2D(headTop, cam, viewW, viewH);
        Color col = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const char* label = (pid == PlayerId::Tupi) ? "P1 TUPI" : "P2 RARA";

        // Sleek floating arcade overhead marker triangle + pill
        DrawTriangle({pt.x, pt.y + 8.0f}, {pt.x + 6.0f, pt.y}, {pt.x - 6.0f, pt.y}, col);
        Rectangle pill{pt.x - 32.0f, pt.y - 20.0f, 64.0f, 18.0f};
        DrawRectangleRounded(pill, 0.6f, 6, ColorAlpha(Palette::UI_PANEL, 0.84f));
        DrawRectangleRoundedLinesEx(pill, 0.6f, 6, 1.6f, col);
        UIHelper::DrawCenteredOutlinedText(label, static_cast<int>(pt.x), static_cast<int>(pill.y + 3.0f),
                                           11, WHITE, Palette::INK, 1);
    }
}

void DuelScene::DrawComicPops(const Camera3D& cam, int viewW, int viewH) const {
    for (const auto& pop : pops_) {
        Vector2 pt = Fighter3DRenderer::World3DToVirtual2D(pop.worldPos, cam, viewW, viewH);
        float alpha = std::clamp(pop.life / pop.maxLife, 0.0f, 1.0f);
        UIHelper::DrawCenteredOutlinedText(pop.text.c_str(), static_cast<int>(pt.x), static_cast<int>(pt.y),
                                           24, ColorAlpha(pop.color, alpha), ColorAlpha(Palette::INK, alpha), 2);
    }
}

void DuelScene::DrawTekkenHUD(const InputManager& input) const {
    // Sleek translucent metallic Tekken top combat HUD header
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 102, ColorAlpha({14, 18, 30, 255}, 0.88f), ColorAlpha({14, 18, 30, 255}, 0.0f));

    auto drawTekkenBar = [&](Rectangle r, float hpRatio, float trailRatio, Color fillA, Color fillB, bool drainToRight) {
        // Metallic beveled outer frame
        DrawRectangleRounded({r.x - 3.0f, r.y - 3.0f, r.width + 6.0f, r.height + 6.0f}, 0.25f, 8, Palette::INK);
        DrawRectangleRounded(r, 0.22f, 8, {36, 26, 40, 245});

        float innerX = r.x + 3.0f;
        float innerY = r.y + 3.0f;
        float innerW = r.width - 6.0f;
        float innerH = r.height - 6.0f;

        float trW = innerW * std::clamp(trailRatio, 0.0f, 1.0f);
        float hpW = innerW * std::clamp(hpRatio, 0.0f, 1.0f);

        // Delayed yellow-crimson Tekken damage trail
        if (trW > 1.0f) {
            float tx = drainToRight ? (innerX + innerW - trW) : innerX;
            DrawRectangleRounded({tx, innerY, trW, innerH}, 0.2f, 6, {255, 212, 68, 255});
        }
        // Live health bar gradient
        if (hpW > 1.0f) {
            float hx = drainToRight ? (innerX + innerW - hpW) : innerX;
            DrawRectangleGradientH(static_cast<int>(hx), static_cast<int>(innerY),
                                   static_cast<int>(hpW), static_cast<int>(innerH), fillA, fillB);
            // Glossy top specular strip
            DrawRectangle(static_cast<int>(hx + 2), static_cast<int>(innerY + 2),
                          std::max(0, static_cast<int>(hpW - 4)), static_cast<int>(innerH * 0.30f),
                          ColorAlpha(WHITE, 0.30f));
        }
        DrawRectangleRoundedLinesEx(r, 0.22f, 8, 2.4f, Palette::UI_GOLD);
    };

    const auto& p1 = sim_.GetFighter(PlayerId::Tupi);
    const auto& p2 = sim_.GetFighter(PlayerId::Rara);

    // P1 TUPI (Left -> fills toward left edge, drains toward center like Tekken!)
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {48.0f, 48.0f}, 26.0f);
    UIHelper::DrawOutlinedText("TUPI", 86, 10, 20, Palette::TUPI_PRIMARY, Palette::INK, 2);
    drawTekkenBar({84.0f, 34.0f, 476.0f, 26.0f}, p1.hp / MAX_HP, trailHp_[0] / MAX_HP,
                  {255, 168, 48, 255}, {238, 76, 36, 255}, true);
    char hp1[20];
    std::snprintf(hp1, sizeof(hp1), "%d", static_cast<int>(std::ceil(p1.hp)));
    UIHelper::DrawOutlinedText(hp1, 94, 38, 16, WHITE, Palette::INK, 1);

    // P1 RAGE / SPECIAL BAR
    float sp1 = 1.0f - (p1.specialCooldown / SPECIAL_COOLDOWN);
    UIHelper::DrawProgressBar({84.0f, 66.0f, 252.0f, 16.0f}, sp1,
                              (sp1 >= 0.99f) ? Palette::UI_GOLD : Palette::TUPI_ACCENT,
                              {26, 34, 52, 235}, WHITE, (sp1 >= 0.99f) ? "FOX DASH SIAP! (Aksi 2)" : "Mengisi Jurus...");
    // P1 Round Win Gems
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Tupi);
        Vector2 c{540.0f - r * 28.0f, 18.0f};
        UIHelper::DrawComicStarburst(c, 5.5f, 11.0f, 5, 0.0f, won ? Palette::UI_GOLD : Color{62, 70, 88, 255}, Palette::INK);
    }

    // P2 RARA (Right -> drains toward center!)
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH - 48.0f, 48.0f}, 26.0f);
    int rNameW = UIHelper::MeasureTextSmooth("RARA", 20);
    UIHelper::DrawOutlinedText("RARA", SCREEN_WIDTH - 86 - rNameW, 10, 20, Palette::RARA_PRIMARY, Palette::INK, 2);
    drawTekkenBar({SCREEN_WIDTH - 560.0f, 34.0f, 476.0f, 26.0f}, p2.hp / MAX_HP, trailHp_[1] / MAX_HP,
                  {224, 52, 134, 255}, {255, 132, 194, 255}, false);
    char hp2[20];
    std::snprintf(hp2, sizeof(hp2), "%d", static_cast<int>(std::ceil(p2.hp)));
    int hp2W = UIHelper::MeasureTextSmooth(hp2, 16);
    UIHelper::DrawOutlinedText(hp2, SCREEN_WIDTH - 94 - hp2W, 38, 16, WHITE, Palette::INK, 1);

    float sp2 = 1.0f - (p2.specialCooldown / SPECIAL_COOLDOWN);
    UIHelper::DrawProgressBar({SCREEN_WIDTH - 336.0f, 66.0f, 252.0f, 16.0f}, sp2,
                              (sp2 >= 0.99f) ? Palette::UI_GOLD : Palette::RARA_ACCENT,
                              {26, 34, 52, 235}, WHITE, (sp2 >= 0.99f) ? "STAR WAVE SIAP! (Aksi 2)" : "Mengisi Jurus...");
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Rara);
        Vector2 c{SCREEN_WIDTH - 540.0f + r * 28.0f, 18.0f};
        UIHelper::DrawComicStarburst(c, 5.5f, 11.0f, 5, 0.0f, won ? Palette::UI_GOLD : Color{62, 70, 88, 255}, Palette::INK);
    }

    // Iconic Center Tekken Timer Medallion!
    Rectangle timerBox{SCREEN_WIDTH * 0.5f - 54.0f, 8.0f, 108.0f, 74.0f};
    UIHelper::DrawPanel(timerBox, {26, 30, 48, 248}, Palette::UI_GOLD, 0.28f, 3.0f);
    char rBuf[24], tBuf[16];
    std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
    std::snprintf(tBuf, sizeof(tBuf), "%02d", static_cast<int>(std::ceil(sim_.GetRoundTimer())));
    UIHelper::DrawCenteredOutlinedText(rBuf, SCREEN_WIDTH / 2, 15, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(tBuf, SCREEN_WIDTH / 2, 34, 34, WHITE, Palette::INK, 2);

    // Side Tekken COMBO HITS! callouts
    if (comboCount_[0] >= 2 && comboBannerTimer_[0] > 0.0f) {
        char cBuf[24];
        std::snprintf(cBuf, sizeof(cBuf), "%d HITS!", comboCount_[0]);
        UIHelper::DrawOutlinedText(cBuf, 34, 118, 30, Palette::UI_GOLD, Palette::INK, 2);
        UIHelper::DrawOutlinedText("COMBO!", 36, 150, 16, Palette::TUPI_PRIMARY, Palette::INK, 1);
    }
    if (comboCount_[1] >= 2 && comboBannerTimer_[1] > 0.0f) {
        char cBuf[24];
        std::snprintf(cBuf, sizeof(cBuf), "%d HITS!", comboCount_[1]);
        int cw = UIHelper::MeasureTextSmooth(cBuf, 30);
        UIHelper::DrawOutlinedText(cBuf, SCREEN_WIDTH - 34 - cw, 118, 30, Palette::UI_GOLD, Palette::INK, 2);
        int cw2 = UIHelper::MeasureTextSmooth("COMBO!", 16);
        UIHelper::DrawOutlinedText("COMBO!", SCREEN_WIDTH - 36 - cw2, 150, 16, Palette::RARA_PRIMARY, Palette::INK, 1);
    }

    // Bottom arcade controls strip
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha({14, 18, 30, 255}, 0.92f));
    DrawLineEx({0.0f, SCREEN_HEIGHT - 44.0f}, {static_cast<float>(SCREEN_WIDTH), SCREEN_HEIGHT - 44.0f}, 2.0f, ColorAlpha(Palette::UI_GOLD, 0.55f));
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? "P1 [GP0]: Kiri/Kanan | Atas: Lompat | Bawah: Tangkis | A: 3-Hit Combo | X: Fox Dash"
        : "P1 [KB]: A/D Jalan | W: Lompat | S: Tangkis | F: 3-Hit Combo | G: Fox Dash";
    std::string h2 = s2.gamepadConnected
        ? "P2 [GP1]: Kiri/Kanan | Atas: Lompat | Bawah: Tangkis | A: 3-Hit Combo | X: Star Wave"
        : "P2 [KB]: Panah Jalan | Atas: Lompat | Bawah: Tangkis | K: 3-Hit Combo | L: Star Wave";
    UIHelper::DrawTextSmooth(h1.c_str(), 18, SCREEN_HEIGHT - 36, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 18 - w2, SCREEN_HEIGHT - 36, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("DUEL TAMAN 3D - Best of 3 Ronde (Double Jump + 3-Hit Tekken Combo)  |  Start/Esc: Jeda",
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

    UIHelper::DrawCenteredTextShadow(tupiWon ? "TUPI JUARA DUEL 3D!" : "RARA JUARA DUEL 3D!",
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
