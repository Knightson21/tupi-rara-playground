#include "scenes/BentengScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace benteng;

BentengScene::BentengScene() {
    Reset();
}

void BentengScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void BentengScene::Reset() {
    sim_.Reset(0);
    particles_.Clear();
    floatingTexts_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    confettiTimer_ = 0.0f;
    upgradeInputGuard_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    prevPhase_ = MatchPhase::Playing;
    endSelection_ = 0;
}

void BentengScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;

    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    }

    // Detect transitions into UpgradeSelection or End screens to engage brief mash guards
    if (sim_.GetPhase() != prevPhase_) {
        if (sim_.GetPhase() == MatchPhase::UpgradeSelection) {
            upgradeInputGuard_ = 0.28f;
        } else if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
            endInputGuard_ = 0.45f;
        }
        prevPhase_ = sim_.GetPhase();
    }

    // Update particles & floating texts even during end screens (pause during upgrade selection)
    if (sim_.GetPhase() != MatchPhase::UpgradeSelection) {
        particles_.Update(dt);
        for (auto& ft : floatingTexts_) {
            ft.life -= dt;
            ft.pos.x += ft.vel.x * dt;
            ft.pos.y += ft.vel.y * dt;
        }
        floatingTexts_.erase(
            std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                           [](const FloatingText& ft) { return ft.life <= 0.0f; }),
            floatingTexts_.end());
    }

    if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        if (!resultRecorded_) {
            if (sim_.GetPhase() == MatchPhase::Victory) {
                manager.RecordBentengWin();
                AudioManager::PlaySfx(SfxType::MatchVictory);
            } else {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
            }
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
        }
        if (sim_.GetPhase() == MatchPhase::Victory) {
            confettiTimer_ -= dt;
            if (confettiTimer_ <= 0.0f) {
                Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
                Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 120.0f};
                particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 170.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
                confettiTimer_ = 0.22f;
            }
        }
        if (endInputGuard_ > 0.0f) {
            endInputGuard_ = std::max(0.0f, endInputGuard_ - dt);
            return;
        }
        UpdateEndMenu(input, manager);
        return;
    }

    bool blockUpgradeConfirm = false;
    if (sim_.GetPhase() == MatchPhase::UpgradeSelection && upgradeInputGuard_ > 0.0f) {
        upgradeInputGuard_ = std::max(0.0f, upgradeInputGuard_ - dt);
        blockUpgradeConfirm = true;
    }

    // Translate InputManager -> HeroCommand for both players
    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        HeroCommand cmd;
        cmd.move = s.move;
        cmd.dashPressed = s.action1Pressed;
        cmd.repairHeld = s.action2Down;
        cmd.leftPressed = s.leftPressed;
        cmd.rightPressed = s.rightPressed;
        cmd.confirmPressed = blockUpgradeConfirm ? false : s.action1Pressed;
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessSimEvents();

    if (sim_.GetPhase() == MatchPhase::Playing && std::fmod(visualTime_, 0.11f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& h = sim_.GetHero(pid);
            if (!h.downed && h.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid, h.pos, visualTime_);
            }
        }
    }
}

void BentengScene::ProcessSimEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        Color actorCol = (ev.actor == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        switch (ev.type) {
            case SimEventType::ShotFired:
                particles_.EmitDust(ev.pos, ColorAlpha(actorCol, 0.7f), 2);
                AudioManager::PlaySfx(SfxType::LaserPew);
                break;

            case SimEventType::EnemyHit:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 4, 40.0f, 110.0f, 2.0f, 4.0f, 0.22f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyHit);
                break;

            case SimEventType::EnemyKilled: {
                Color col = (ev.enemyType == EnemyType::Swarm) ? Color{102, 224, 118, 255}
                          : (ev.enemyType == EnemyType::Raider ? Color{242, 92, 108, 255}
                                                               : Color{154, 118, 238, 255});
                int cnt = (ev.enemyType == EnemyType::Brute) ? 18 : 10;
                particles_.EmitBurst(ev.pos, col, cnt, 45.0f, 170.0f, 3.0f, 6.5f, 0.45f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;
            }

            case SimEventType::PlayerDashed:
                particles_.EmitBurst(ev.pos, actorCol, 9, 40.0f, 140.0f, 3.5f, 6.0f, 0.30f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, actorCol, 6.0f, 34.0f, 0.25f);
                AudioManager::PlaySfx(SfxType::PlayerDash);
                break;

            case SimEventType::PlayerHurt: {
                particles_.EmitBurst(ev.pos, Palette::UI_RED, 10, 50.0f, 150.0f, 3.0f, 6.0f, 0.35f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::HeroHurt);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 36.0f};
                ft.text = "-" + std::to_string(ev.value);
                ft.color = Palette::UI_RED;
                ft.fontSize = 19;
                ft.maxLife = 0.75f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                shakeTimer_ = 0.16f;
                shakeIntensity_ = 4.5f;
                break;
            }

            case SimEventType::PlayerDowned: {
                particles_.EmitRing(ev.pos, Palette::UI_RED, 10.0f, 62.0f, 0.45f);
                AudioManager::PlaySfx(SfxType::HeroHurt);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 44.0f};
                ft.text = "TUMBANG!";
                ft.color = Palette::UI_RED;
                ft.fontSize = 22;
                ft.maxLife = 1.1f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                shakeTimer_ = 0.25f;
                shakeIntensity_ = 7.0f;
                break;
            }

            case SimEventType::PlayerRevived: {
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 20, 60.0f, 200.0f, 4.0f, 8.0f, 0.6f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GREEN, 10.0f, 64.0f, 0.45f);
                AudioManager::PlaySfx(SfxType::ReviveChime);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 44.0f};
                ft.text = "BANGKIT!";
                ft.color = Palette::UI_GREEN;
                ft.fontSize = 22;
                ft.maxLife = 1.0f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::FortressHit: {
                particles_.EmitBurst(ev.pos, Palette::UI_AMBER, 8, 40.0f, 130.0f, 3.0f, 5.5f, 0.35f, ParticleShape::Square);
                AudioManager::PlaySfx(SfxType::BarnImpact);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 18.0f};
                ft.text = "-" + std::to_string(ev.value);
                ft.color = Palette::UI_AMBER;
                ft.fontSize = 18;
                ft.maxLife = 0.7f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                shakeTimer_ = 0.14f;
                shakeIntensity_ = 4.0f;
                break;
            }

            case SimEventType::FortressRepaired: {
                Vector2 spark{
                    FORTRESS_POS.x + static_cast<float>(GetRandomValue(-36, 36)),
                    FORTRESS_POS.y + static_cast<float>(GetRandomValue(-36, 36))
                };
                particles_.EmitBurst(spark, Palette::UI_GREEN, 4, 25.0f, 80.0f, 3.0f, 5.5f, 0.4f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::HammerRepair);
                break;
            }

            case SimEventType::ExpCollected:
                particles_.EmitBurst(ev.pos, {94, 232, 255, 255}, 4, 30.0f, 95.0f, 2.5f, 4.5f, 0.25f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::GemCollect);
                break;

            case SimEventType::LevelUp:
                particles_.EmitRing(FORTRESS_POS, Palette::UI_GOLD, 20.0f, 140.0f, 0.6f);
                particles_.EmitBurst(FORTRESS_POS, Palette::UI_GOLD, 26, 70.0f, 240.0f, 4.0f, 8.0f, 0.7f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelUp);
                break;
        }
    }
}

void BentengScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyDownPressed() ||
        input.IsAnyLeftPressed() || input.IsAnyRightPressed()) {
        endSelection_ = 1 - endSelection_;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 108.0f, 680.0f, 504.0f};
    bool clicked = false;
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 120.0f, 418.0f + i * 68.0f, modal.width - 240.0f, 52.0f};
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

void BentengScene::Draw(const InputManager& input) const {
    ClearBackground({28, 38, 46, 255});

    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.25f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    Camera2D cam{};
    cam.offset = shakeOffset;
    cam.zoom = 1.0f;

    BeginMode2D(cam);
    DrawArena();
    DrawExpGems();
    DrawFortress();
    DrawEnemies();
    DrawProjectiles();
    DrawHeroes();
    particles_.Draw();
    DrawFloatingTexts();
    EndMode2D();

    DrawHUD(input);

    if (sim_.GetPhase() == MatchPhase::UpgradeSelection) {
        DrawUpgradeOverlay();
    } else if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        DrawEndOverlay();
    }
}

void BentengScene::DrawArena() const {
    // Rich dusk-meadow grass tiles inside arena
    Rectangle arena{ARENA_LEFT, ARENA_TOP, ARENA_RIGHT - ARENA_LEFT, ARENA_BOTTOM - ARENA_TOP};
    DrawRectangleRec(arena, {66, 118, 78, 255});

    constexpr int tile = 64;
    for (int y = static_cast<int>(ARENA_TOP); y < static_cast<int>(ARENA_BOTTOM); y += tile) {
        for (int x = static_cast<int>(ARENA_LEFT); x < static_cast<int>(ARENA_RIGHT); x += tile) {
            if (((x / tile) + (y / tile)) % 2 == 0) {
                int w = std::min(tile, static_cast<int>(ARENA_RIGHT) - x);
                int h = std::min(tile, static_cast<int>(ARENA_BOTTOM) - y);
                DrawRectangle(x, y, w, h, {74, 128, 84, 255});
            }
        }
    }

    // Four cardinal stone road approaches leading to the central Fortress
    Color roadCol = {144, 138, 122, 110};
    DrawRectangle(static_cast<int>(FORTRESS_POS.x - 30), static_cast<int>(ARENA_TOP), 60, static_cast<int>(arena.height), roadCol);
    DrawRectangle(static_cast<int>(ARENA_LEFT), static_cast<int>(FORTRESS_POS.y - 30), static_cast<int>(arena.width), 60, roadCol);

    // Central stone courtyard circle around Fortress
    DrawCircleV(FORTRESS_POS, REPAIR_RADIUS, ColorAlpha({178, 174, 158, 255}, 0.28f));
    DrawCircleLinesV(FORTRESS_POS, REPAIR_RADIUS, ColorAlpha(WHITE, 0.22f));

    // Highlight Repair Ring softly when Fortress is damaged
    if (sim_.GetFortressHp() < sim_.GetFortressMaxHp()) {
        bool anyRepairing = sim_.GetHero(PlayerId::Tupi).isRepairing || sim_.GetHero(PlayerId::Rara).isRepairing;
        float pulse = 0.35f + 0.25f * std::sin(visualTime_ * (anyRepairing ? 10.0f : 4.0f));
        Color ringCol = anyRepairing ? Palette::UI_GREEN : ColorAlpha(Palette::UI_GOLD, 0.7f);
        DrawRing(FORTRESS_POS, REPAIR_RADIUS - 3.0f, REPAIR_RADIUS, 0.0f, 360.0f, 48, ColorAlpha(ringCol, pulse));
    }

    // Subtle stone perimeter border
    DrawRectangleLinesEx(arena, 4.0f, {52, 68, 84, 255});
}

void BentengScene::DrawFortress() const {
    Vector2 c = FORTRESS_POS;
    float r = FORTRESS_RADIUS;
    float hpRatio = sim_.GetFortressHp() / sim_.GetFortressMaxHp();

    // Chunky cartoon ground shadow
    DrawCircleV({c.x + 5.0f, c.y + 9.0f}, r + 6.0f, ColorAlpha(Palette::INK, 0.32f));

    Color stoneBase = (sim_.GetFortressHurtFlash() > 0.05f)
        ? ColorLerp({152, 170, 198, 255}, Palette::UI_RED, sim_.GetFortressHurtFlash() * 0.75f)
        : Color{152, 170, 198, 255};
    Color stoneInner = {118, 136, 166, 255};
    Color roofBlue   = {58, 152, 242, 255};

    // Main circular citadel wall with thick comic ink outline!
    DrawCircleV(c, r + 3.5f, Palette::INK);
    DrawCircleV(c, r, stoneBase);
    DrawCircleV(c, r - 9.0f, stoneInner);
    DrawCircleLinesV(c, r - 9.0f, ColorAlpha(Palette::INK, 0.55f));

    // 4 Chunky Corner Stone Turrets with glossy cartoon roofs
    float off = r * 0.68f;
    Vector2 turrets[4] = {
        {c.x - off, c.y - off},
        {c.x + off, c.y - off},
        {c.x - off, c.y + off},
        {c.x + off, c.y + off}
    };
    for (const auto& t : turrets) {
        DrawCircleV(t, 19.0f, Palette::INK);
        DrawCircleV(t, 16.0f, stoneBase);
        DrawCircleV(t, 11.5f, Palette::INK);
        DrawCircleV(t, 9.5f, roofBlue);
        DrawCircleV({t.x - 3.0f, t.y - 3.0f}, 3.2f, ColorAlpha(WHITE, 0.55f));
    }

    // Storybook Inner Keep Roof with candy highlight
    Rectangle keep{c.x - 25.0f, c.y - 25.0f, 50.0f, 50.0f};
    DrawRectangleRounded(keep, 0.30f, 6, roofBlue);
    DrawRectangleRounded({keep.x + 6.0f, keep.y + 5.0f, keep.width - 12.0f, 12.0f}, 0.6f, 6, ColorAlpha(WHITE, 0.25f));
    DrawRectangleRoundedLinesEx(keep, 0.30f, 6, 3.2f, Palette::INK);
    DrawRectangleRoundedLinesEx({keep.x + 3.0f, keep.y + 3.0f, keep.width - 6.0f, keep.height - 6.0f},
                                0.26f, 6, 1.8f, ColorAlpha(WHITE, 0.65f));

    // Cartoon jagged cracks when Fortress HP drops
    if (hpRatio < 0.65f) {
        DrawLineEx({c.x - 30.0f, c.y - 10.0f}, {c.x - 14.0f, c.y + 4.0f}, 3.2f, Palette::INK);
        DrawLineEx({c.x - 14.0f, c.y + 4.0f}, {c.x - 22.0f, c.y + 18.0f}, 2.6f, Palette::INK);
    }
    if (hpRatio < 0.35f) {
        DrawLineEx({c.x + 28.0f, c.y - 16.0f}, {c.x + 12.0f, c.y - 2.0f}, 3.2f, Palette::INK);
        DrawLineEx({c.x + 12.0f, c.y - 2.0f}, {c.x + 24.0f, c.y + 14.0f}, 2.6f, Palette::INK);
    }

    // Fluttering cartoon gold pennant flag at center keep
    float wave = std::sin(visualTime_ * 7.0f) * 3.5f;
    DrawLineEx({c.x, c.y + 5.0f}, {c.x, c.y - 29.0f}, 4.5f, Palette::INK);
    DrawLineEx({c.x, c.y + 4.0f}, {c.x, c.y - 28.0f}, 2.4f, WHITE);
    DrawTriangle({c.x, c.y - 29.0f}, {c.x, c.y - 11.0f}, {c.x + 24.0f, c.y - 20.0f + wave}, Palette::INK);
    DrawTriangle({c.x + 1.5f, c.y - 26.5f}, {c.x + 1.5f, c.y - 13.5f}, {c.x + 20.0f, c.y - 20.0f + wave}, Palette::UI_GOLD);

    // Fortress HP bar right underneath
    Rectangle hpRect{c.x - 68.0f, c.y + r + 10.0f, 136.0f, 20.0f};
    Color hpCol = (hpRatio > 0.5f) ? Palette::UI_GREEN : (hpRatio > 0.25f ? Palette::UI_AMBER : Palette::UI_RED);
    char hpBuf[32];
    std::snprintf(hpBuf, sizeof(hpBuf), "BENTENG %d", static_cast<int>(std::ceil(sim_.GetFortressHp())));
    UIHelper::DrawProgressBar(hpRect, hpRatio, hpCol, ColorAlpha(Palette::UI_PANEL, 0.90f), WHITE, hpBuf);
}

void BentengScene::DrawExpGems() const {
    for (const auto& gem : sim_.GetExpGems()) {
        float bob = std::sin(visualTime_ * 6.5f + gem.pos.x * 0.1f) * 3.0f;
        Vector2 p{gem.pos.x, gem.pos.y + bob};
        float r = (gem.value >= 4) ? 10.5f : (gem.value >= 2 ? 8.5f : 6.8f);
        Color col = (gem.value >= 4) ? Color{206, 132, 255, 255}
                  : (gem.value >= 2 ? Color{86, 240, 204, 255}
                                    : Color{92, 218, 255, 255});

        DrawCircleV(p, r * 1.5f, ColorAlpha(col, 0.28f));
        // Thick ink diamond silhouette + candy gem fill
        float ro = r + 2.2f;
        DrawTriangle({p.x, p.y - ro}, {p.x - ro * 0.80f, p.y}, {p.x + ro * 0.80f, p.y}, Palette::INK);
        DrawTriangle({p.x, p.y + ro}, {p.x + ro * 0.80f, p.y}, {p.x - ro * 0.80f, p.y}, Palette::INK);

        Vector2 top{p.x, p.y - r};
        Vector2 right{p.x + r * 0.78f, p.y};
        Vector2 bottom{p.x, p.y + r};
        Vector2 left{p.x - r * 0.78f, p.y};
        DrawTriangle(top, left, right, col);
        DrawTriangle(bottom, right, left, ColorBrightness(col, -0.18f));
        DrawCircleV({p.x - r * 0.20f, p.y - r * 0.28f}, r * 0.28f, WHITE);
    }
}

void BentengScene::DrawEnemies() const {
    for (const auto& e : sim_.GetEnemies()) {
        DrawEnemy(e);
    }
}

void BentengScene::DrawEnemy(const EnemyEntity& e) const {
    float bob = std::fabs(std::sin(e.animPhase)) * 4.5f;
    float squash = std::sin(e.animPhase * 2.0f) * 0.09f;
    float rx = e.radius * (1.0f + squash);
    float ry = e.radius * (1.0f - squash * 0.7f);
    Vector2 p{e.pos.x, e.pos.y - bob};
    float ink = (e.type == EnemyType::Brute) ? 3.2f : 2.6f;

    // Ground shadow
    DrawEllipse(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y + e.radius * 0.55f),
                e.radius * 0.95f, e.radius * 0.45f, ColorAlpha(Palette::INK, 0.28f));

    Color bodyCol;
    if (e.type == EnemyType::Swarm) {
        bodyCol = {104, 224, 96, 255};
    } else if (e.type == EnemyType::Raider) {
        bodyCol = {248, 82, 102, 255};
    } else {
        bodyCol = {144, 102, 212, 255};
    }

    if (e.hitFlash > 0.1f) {
        bodyCol = ColorLerp(bodyCol, WHITE, e.hitFlash * 0.85f);
    }

    if (e.type == EnemyType::Swarm) {
        // Jiggly cartoon lime slime-goblin with thick ink outline & goofy fangs!
        DrawTriangle({p.x - rx - 7.0f, p.y - 5.0f}, {p.x - rx + 4.0f, p.y - 9.0f}, {p.x - rx + 4.0f, p.y + 4.0f}, Palette::INK);
        DrawTriangle({p.x + rx + 7.0f, p.y - 5.0f}, {p.x + rx - 4.0f, p.y + 4.0f}, {p.x + rx - 4.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x - rx - 4.5f, p.y - 4.5f}, {p.x - rx + 3.0f, p.y - 7.0f}, {p.x - rx + 3.0f, p.y + 2.5f}, bodyCol);
        DrawTriangle({p.x + rx + 4.5f, p.y - 4.5f}, {p.x + rx - 3.0f, p.y + 2.5f}, {p.x + rx - 3.0f, p.y - 7.0f}, bodyCol);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        DrawEllipse(static_cast<int>(p.x - rx * 0.28f), static_cast<int>(p.y - ry * 0.35f), rx * 0.35f, ry * 0.22f, ColorAlpha(WHITE, 0.42f));

        // Big goofy cartoon eyes
        DrawCircleV({p.x - 5.2f, p.y - 2.0f}, 4.8f, Palette::INK);
        DrawCircleV({p.x + 5.2f, p.y - 2.0f}, 4.8f, Palette::INK);
        DrawCircleV({p.x - 5.2f, p.y - 2.0f}, 3.6f, Palette::UI_GOLD);
        DrawCircleV({p.x + 5.2f, p.y - 2.0f}, 3.6f, Palette::UI_GOLD);
        DrawCircleV({p.x - 4.8f, p.y - 2.0f}, 1.9f, Palette::INK);
        DrawCircleV({p.x + 5.6f, p.y - 2.0f}, 1.9f, Palette::INK);
        DrawCircleV({p.x - 6.0f, p.y - 3.2f}, 1.0f, WHITE);
        DrawCircleV({p.x + 4.4f, p.y - 3.2f}, 1.0f, WHITE);
        // Cheeky fang smile
        DrawLineEx({p.x - 5.0f, p.y + 5.5f}, {p.x + 5.0f, p.y + 5.5f}, 2.2f, Palette::INK);
        DrawTriangle({p.x - 3.5f, p.y + 5.5f}, {p.x - 1.5f, p.y + 9.2f}, {p.x - 0.5f, p.y + 5.5f}, WHITE);
    } else if (e.type == EnemyType::Raider) {
        // Cheeky horned red cartoon devil-imp!
        DrawTriangle({p.x - 12.0f, p.y - ry - 9.0f}, {p.x - 13.0f, p.y - 4.0f}, {p.x - 2.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x + 12.0f, p.y - ry - 9.0f}, {p.x + 2.0f, p.y - 9.0f}, {p.x + 13.0f, p.y - 4.0f}, Palette::INK);
        DrawTriangle({p.x - 10.0f, p.y - ry - 6.5f}, {p.x - 11.0f, p.y - 5.5f}, {p.x - 4.0f, p.y - 8.5f}, Palette::UI_GOLD);
        DrawTriangle({p.x + 10.0f, p.y - ry - 6.5f}, {p.x + 4.0f, p.y - 8.5f}, {p.x + 11.0f, p.y - 5.5f}, Palette::UI_GOLD);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        DrawEllipse(static_cast<int>(p.x - rx * 0.25f), static_cast<int>(p.y - ry * 0.35f), rx * 0.32f, ry * 0.18f, ColorAlpha(WHITE, 0.32f));

        // Fierce big white eyes + V-brow
        DrawCircleV({p.x - 5.5f, p.y - 1.5f}, 4.8f, Palette::INK);
        DrawCircleV({p.x + 5.5f, p.y - 1.5f}, 4.8f, Palette::INK);
        DrawCircleV({p.x - 5.5f, p.y - 1.5f}, 3.6f, WHITE);
        DrawCircleV({p.x + 5.5f, p.y - 1.5f}, 3.6f, WHITE);
        DrawCircleV({p.x - 5.0f, p.y - 1.2f}, 2.0f, Palette::INK);
        DrawCircleV({p.x + 5.0f, p.y - 1.2f}, 2.0f, Palette::INK);
        DrawLineEx({p.x - 10.0f, p.y - 8.0f}, {p.x - 1.8f, p.y - 4.2f}, 3.0f, Palette::INK);
        DrawLineEx({p.x + 10.0f, p.y - 8.0f}, {p.x + 1.8f, p.y - 4.2f}, 3.0f, Palette::INK);
        // Mischievous toothy grin
        DrawRectangleRounded({p.x - 6.0f, p.y + 5.0f, 12.0f, 4.5f}, 0.5f, 4, WHITE);
        DrawRectangleRoundedLinesEx({p.x - 6.0f, p.y + 5.0f, 12.0f, 4.5f}, 0.5f, 4, 1.6f, Palette::INK);
    } else {
        // Hulking purple cartoon Siege Ogre Brute with underbite tusks & shiny iron pauldrons!
        // Curved horns
        DrawTriangle({p.x - 18.0f, p.y - ry - 12.0f}, {p.x - 16.0f, p.y - 9.0f}, {p.x - 3.0f, p.y - 14.0f}, Palette::INK);
        DrawTriangle({p.x + 18.0f, p.y - ry - 12.0f}, {p.x + 3.0f, p.y - 14.0f}, {p.x + 16.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x - 15.5f, p.y - ry - 9.0f}, {p.x - 13.5f, p.y - 10.0f}, {p.x - 5.5f, p.y - 13.5f}, {244, 234, 210, 255});
        DrawTriangle({p.x + 15.5f, p.y - ry - 9.0f}, {p.x + 5.5f, p.y - 13.5f}, {p.x + 13.5f, p.y - 10.0f}, {244, 234, 210, 255});

        // Body
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);

        // Shiny cartoon steel pauldrons
        DrawCircleV({p.x - rx * 0.78f, p.y - 3.0f}, 11.0f, Palette::INK);
        DrawCircleV({p.x + rx * 0.78f, p.y - 3.0f}, 11.0f, Palette::INK);
        DrawCircleV({p.x - rx * 0.78f, p.y - 3.0f}, 8.5f, {118, 134, 160, 255});
        DrawCircleV({p.x + rx * 0.78f, p.y - 3.0f}, 8.5f, {118, 134, 160, 255});
        DrawCircleV({p.x - rx * 0.82f, p.y - 5.5f}, 2.8f, ColorAlpha(WHITE, 0.6f));
        DrawCircleV({p.x + rx * 0.74f, p.y - 5.5f}, 2.8f, ColorAlpha(WHITE, 0.6f));

        // Glowing angry eyes + thick unibrow
        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 5.5f, Palette::INK);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 5.5f, Palette::INK);
        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 4.0f, Palette::UI_RED);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 4.0f, Palette::UI_RED);
        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 1.8f, Palette::UI_GOLD);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 1.8f, Palette::UI_GOLD);
        DrawLineEx({p.x - 14.0f, p.y - 10.5f}, {p.x, p.y - 6.0f}, 4.0f, Palette::INK);
        DrawLineEx({p.x + 14.0f, p.y - 10.5f}, {p.x, p.y - 6.0f}, 4.0f, Palette::INK);

        // Cartoon underbite tusks!
        DrawLineEx({p.x - 10.0f, p.y + 9.0f}, {p.x + 10.0f, p.y + 9.0f}, 3.2f, Palette::INK);
        DrawTriangle({p.x - 8.0f, p.y + 2.0f}, {p.x - 11.0f, p.y + 9.5f}, {p.x - 5.0f, p.y + 9.5f}, WHITE);
        DrawTriangle({p.x + 8.0f, p.y + 2.0f}, {p.x + 5.0f, p.y + 9.5f}, {p.x + 11.0f, p.y + 9.5f}, WHITE);
    }

    // Mini HP bar with comic outline for Brutes or any damaged enemy
    if (e.type == EnemyType::Brute || e.hp < e.maxHp) {
        float w = e.radius * 2.2f;
        float ratio = std::clamp(e.hp / e.maxHp, 0.0f, 1.0f);
        Rectangle bg{e.pos.x - w * 0.5f, p.y - e.radius - 13.0f, w, 7.0f};
        DrawRectangleRounded(bg, 0.5f, 4, Palette::INK);
        if (ratio > 0.02f) {
            DrawRectangleRounded({bg.x + 1.5f, bg.y + 1.5f, (bg.width - 3.0f) * ratio, bg.height - 3.0f},
                                 0.5f, 4, Palette::UI_RED);
        }
    }
}

void BentengScene::DrawProjectiles() const {
    for (const auto& proj : sim_.GetProjectiles()) {
        bool isTupi = (proj.owner == PlayerId::Tupi);
        Color core = WHITE;
        Color glow = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Vector2 tail{proj.pos.x - proj.vel.x * 0.025f, proj.pos.y - proj.vel.y * 0.025f};
        DrawLineEx(tail, proj.pos, proj.radius * 1.4f, ColorAlpha(glow, 0.55f));
        DrawCircleV(proj.pos, proj.radius * 1.35f, ColorAlpha(glow, 0.4f));
        DrawCircleV(proj.pos, proj.radius, glow);
        DrawCircleV(proj.pos, proj.radius * 0.5f, core);
    }
}

void BentengScene::DrawHeroes() const {
    std::array<PlayerId, 2> order = {PlayerId::Tupi, PlayerId::Rara};
    if (sim_.GetHero(PlayerId::Tupi).pos.y > sim_.GetHero(PlayerId::Rara).pos.y) {
        order = {PlayerId::Rara, PlayerId::Tupi};
    }

    for (PlayerId pid : order) {
        const auto& h = sim_.GetHero(pid);
        Color accent = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        // Dash ghost trail
        if (h.dashTimer > 0.0f) {
            Vector2 ghost{h.pos.x - h.dashDir.x * 22.0f, h.pos.y - h.dashDir.y * 22.0f};
            DrawCircleV({ghost.x, ghost.y - 16.0f}, 18.0f, ColorAlpha(accent, 0.35f));
        }

        // Downed SOS ring + Revive progress bar
        if (h.downed) {
            float pulse = 0.5f + 0.5f * std::sin(visualTime_ * 8.0f);
            DrawRing(h.pos, REVIVE_RADIUS - 3.0f, REVIVE_RADIUS, 0.0f, 360.0f, 40,
                     ColorAlpha(h.beingRevived ? Palette::UI_GREEN : Palette::UI_RED, 0.35f + 0.3f * pulse));
        }

        // Blink softly during i-frames
        bool blinkSkip = (!h.downed && h.invulnTimer > 0.0f && h.dashTimer <= 0.0f &&
                          static_cast<int>(visualTime_ * 20.0f) % 2 == 0);
        if (!blinkSkip) {
            CharacterVisualState vs;
            vs.pos = h.pos;
            vs.facing = h.facing;
            vs.walkPhase = h.walkPhase;
            vs.isMoving = h.isMoving;
            vs.hopHeight = (h.dashTimer > 0.0f) ? 8.0f : 0.0f;
            vs.emoteTimer = h.isRepairing ? 0.5f : 0.0f;
            vs.scale = 0.96f;
            vs.isDowned = h.downed;
            vs.showNameTag = false;
            CharacterRenderer::DrawCharacter(pid, vs);
        }

        // Overhead status indicators
        if (h.downed) {
            if (h.reviveProgress > 0.01f) {
                Rectangle rBar{h.pos.x - 48.0f, h.pos.y - 68.0f, 96.0f, 16.0f};
                char buf[24];
                std::snprintf(buf, sizeof(buf), "REVIVE %.1fs", std::max(0.0f, REVIVE_DURATION - h.reviveProgress));
                UIHelper::DrawProgressBar(rBar, h.reviveProgress / REVIVE_DURATION,
                                          Palette::UI_GREEN, Palette::UI_PANEL, WHITE, buf);
            } else {
                UIHelper::DrawCenteredTextShadow("TUMBANG! TOLONG!", static_cast<int>(h.pos.x),
                                                 static_cast<int>(h.pos.y - 68.0f), 14, Palette::UI_RED);
            }
        } else {
            // Compact HP bar above hero
            float hpPct = std::clamp(h.hp / h.maxHp, 0.0f, 1.0f);
            Rectangle hpBar{h.pos.x - 24.0f, h.pos.y - 58.0f, 48.0f, 7.0f};
            DrawRectangleRec(hpBar, ColorAlpha(BLACK, 0.65f));
            DrawRectangleRec({hpBar.x + 1.0f, hpBar.y + 1.0f, (hpBar.width - 2.0f) * hpPct, hpBar.height - 2.0f},
                             (hpPct > 0.45f) ? Palette::UI_GREEN : Palette::UI_RED);

            if (h.isRepairing) {
                UIHelper::DrawCenteredTextShadow("MEMPERBAIKI...", static_cast<int>(h.pos.x),
                                                 static_cast<int>(h.pos.y - 76.0f), 13, Palette::UI_GREEN);
            } else if (h.nearFortress && sim_.GetFortressHp() < sim_.GetFortressMaxHp()) {
                UIHelper::DrawCenteredTextShadow("AKSI 2: REPAIR", static_cast<int>(h.pos.x),
                                                 static_cast<int>(h.pos.y - 76.0f), 12, Palette::UI_GOLD);
            }
        }
    }
}

void BentengScene::DrawFloatingTexts() const {
    for (const auto& ft : floatingTexts_) {
        float a = std::clamp(ft.life / ft.maxLife, 0.0f, 1.0f);
        UIHelper::DrawCenteredTextShadow(ft.text.c_str(), static_cast<int>(ft.pos.x), static_cast<int>(ft.pos.y),
                                         ft.fontSize, ColorAlpha(ft.color, a), ColorAlpha(BLACK, a * 0.7f));
    }
}

void BentengScene::DrawHUD(const InputManager& input) const {
    // Top bar background
    DrawRectangle(0, 0, SCREEN_WIDTH, static_cast<int>(ARENA_TOP), {22, 30, 42, 245});
    DrawLineEx({0.0f, ARENA_TOP}, {static_cast<float>(SCREEN_WIDTH), ARENA_TOP}, 2.0f, ColorAlpha(Palette::UI_GOLD, 0.45f));

    auto drawHeroHUD = [&](PlayerId pid, float x) {
        const auto& h = sim_.GetHero(pid);
        bool isTupi = (pid == PlayerId::Tupi);
        Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Rectangle box{x, 8.0f, 344.0f, 64.0f};
        UIHelper::DrawPanel(box, Palette::UI_PANEL_LIGHT, h.downed ? Palette::UI_RED : accent, 0.22f, 2.0f);

        UIHelper::DrawTextSmooth(isTupi ? "P1 TUPI" : "P2 RARA", static_cast<int>(box.x + 12), static_cast<int>(box.y + 8), 16, accent);
        char statBuf[64];
        std::snprintf(statBuf, sizeof(statBuf), "K:%d  DMG:%d  x%d",
                      h.kills, static_cast<int>(std::round(h.damage)), h.projectileCount);
        UIHelper::DrawTextSmooth(statBuf, static_cast<int>(box.x + 96), static_cast<int>(box.y + 10), 13, Palette::UI_MUTED);

        // HP bar
        Rectangle hpBar{box.x + 12.0f, box.y + 32.0f, 186.0f, 22.0f};
        char hpTxt[32];
        if (h.downed) {
            std::snprintf(hpTxt, sizeof(hpTxt), "TUMBANG!");
        } else {
            std::snprintf(hpTxt, sizeof(hpTxt), "HP %d/%d", static_cast<int>(std::ceil(h.hp)), static_cast<int>(h.maxHp));
        }
        UIHelper::DrawProgressBar(hpBar, h.hp / h.maxHp, h.downed ? Palette::UI_RED : Palette::UI_GREEN,
                                  {18, 24, 34, 230}, WHITE, hpTxt);

        // Dash cooldown pill
        Rectangle dashBar{box.x + 208.0f, box.y + 32.0f, 124.0f, 22.0f};
        bool dashReady = (h.dashCooldown <= 0.0f);
        float dashPct = dashReady ? 1.0f : (1.0f - h.dashCooldown / h.dashCooldownMax);
        char dashTxt[24];
        if (dashReady) std::snprintf(dashTxt, sizeof(dashTxt), "DASH SIAP");
        else std::snprintf(dashTxt, sizeof(dashTxt), "DASH %.1fs", h.dashCooldown);
        UIHelper::DrawProgressBar(dashBar, dashPct, dashReady ? Palette::TUPI_ACCENT : Palette::UI_AMBER,
                                  {18, 24, 34, 230}, ColorAlpha(WHITE, 0.5f), dashTxt);
    };

    drawHeroHUD(PlayerId::Tupi, 18.0f);
    drawHeroHUD(PlayerId::Rara, SCREEN_WIDTH - 362.0f);

    // Center Countdown Timer + Wave + Team EXP bar
    int remSec = static_cast<int>(std::ceil(sim_.GetRemainingTime()));
    char timeBuf[32];
    std::snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", remSec / 60, remSec % 60);

    char waveBuf[32];
    std::snprintf(waveBuf, sizeof(waveBuf), "GELOMBANG %d / 4", sim_.GetCurrentWave());

    UIHelper::DrawCenteredTextShadow(timeBuf, SCREEN_WIDTH / 2 - 72, 10, 34,
                                     (remSec <= 20) ? Palette::UI_GOLD : WHITE);
    UIHelper::DrawCenteredText(waveBuf, SCREEN_WIDTH / 2 + 68, 18, 16, Palette::TUPI_ACCENT);

    // Team EXP bar
    Rectangle expBar{SCREEN_WIDTH * 0.5f - 230.0f, 48.0f, 460.0f, 22.0f};
    char expTxt[48];
    std::snprintf(expTxt, sizeof(expTxt), "TIM LEVEL %d   |   EXP %d / %d",
                  sim_.GetTeamLevel(), sim_.GetTeamExp(), sim_.GetExpToNextLevel());
    float expPct = static_cast<float>(sim_.GetTeamExp()) / static_cast<float>(std::max(1, sim_.GetExpToNextLevel()));
    UIHelper::DrawProgressBar(expBar, expPct, {86, 206, 255, 255}, {18, 24, 34, 235}, WHITE, expTxt);

    // Bottom footer controls bar
    DrawRectangle(0, static_cast<int>(ARENA_BOTTOM), SCREEN_WIDTH,
                  SCREEN_HEIGHT - static_cast<int>(ARENA_BOTTOM), {22, 30, 42, 245});
    const auto& p1 = input.GetState(PlayerId::Tupi);
    const auto& p2 = input.GetState(PlayerId::Rara);
    std::string p1Hint = p1.gamepadConnected
        ? "P1 [GP0]: Gerak 8-Arah | A: Dash | X (dekat Benteng): Repair"
        : "P1 [KB]: WASD Gerak | F: Dash | G (dekat Benteng): Repair";
    std::string p2Hint = p2.gamepadConnected
        ? "P2 [GP1]: Gerak 8-Arah | A: Dash | X (dekat Benteng): Repair"
        : "P2 [KB]: Arrows Gerak | K: Dash | L (dekat Benteng): Repair";

    UIHelper::DrawTextSmooth(p1Hint.c_str(), 26, SCREEN_HEIGHT - 44, 14, Palette::TUPI_SECONDARY);
    int p2W = UIHelper::MeasureTextSmooth(p2Hint.c_str(), 14);
    UIHelper::DrawTextSmooth(p2Hint.c_str(), SCREEN_WIDTH - 26 - p2W, SCREEN_HEIGHT - 44, 14, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Auto-Attack aktif otomatis!  |  Berdiri dekat rekan tumbang 2.5 dtk untuk Revive  |  Start/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 22, 13, Palette::UI_MUTED);
}

void BentengScene::DrawUpgradeOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.72f));

    char headBuf[64];
    std::snprintf(headBuf, sizeof(headBuf), "LEVEL UP!  TIM LEVEL %d", sim_.GetTeamLevel());
    UIHelper::DrawCenteredTextShadow(headBuf, SCREEN_WIDTH / 2, 74, 42, Palette::UI_GOLD);
    UIHelper::DrawCenteredText("Tupi & Rara masing-masing pilih 1 kartu upgrade dengan joystick/keyboard!",
                               SCREEN_WIDTH / 2, 126, 18, Palette::UI_TEXT);

    const auto& cards = sim_.GetUpgradeChoices();
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    const float cardW = 310.0f;
    const float cardH = 340.0f;
    const float gap = 36.0f;
    const float startX = (SCREEN_WIDTH - (cardW * 3.0f + gap * 2.0f)) * 0.5f;
    const float cardY = 178.0f;

    for (int i = 0; i < 3; ++i) {
        Rectangle r{startX + i * (cardW + gap), cardY, cardW, cardH};
        bool p1Here = (p1.cardCursor == i);
        bool p2Here = (p2.cardCursor == i);

        Color border = Palette::UI_BORDER;
        float thick = 2.0f;
        if (p1Here && p2Here) {
            border = Palette::UI_GOLD;
            thick = 4.5f;
        } else if (p1Here) {
            border = Palette::TUPI_PRIMARY;
            thick = 4.0f;
        } else if (p2Here) {
            border = Palette::RARA_PRIMARY;
            thick = 4.0f;
        }

        float lift = (p1Here || p2Here) ? -10.0f : 0.0f;
        r.y += lift;

        UIHelper::DrawPanel(r, Palette::UI_PANEL, border, 0.12f, thick);

        // Card top color band
        Rectangle topBand{r.x + 8.0f, r.y + 8.0f, r.width - 16.0f, 126.0f};
        DrawRectangleRounded(topBand, 0.14f, 8, ColorAlpha(cards[i].accentColor, 0.16f));

        DrawUpgradeIcon(cards[i].type, {r.x + r.width * 0.5f, r.y + 72.0f}, cards[i].accentColor);

        UIHelper::DrawCenteredTextShadow(cards[i].title, static_cast<int>(r.x + r.width * 0.5f),
                                         static_cast<int>(r.y + 152.0f), 26, cards[i].accentColor);
        UIHelper::DrawCenteredText(cards[i].desc, static_cast<int>(r.x + r.width * 0.5f),
                                   static_cast<int>(r.y + 196.0f), 15, Palette::UI_TEXT);

        // Player selection pills inside card
        if (p1Here) {
            Rectangle p1Tag{r.x + 16.0f, r.y + r.height - 54.0f, 130.0f, 36.0f};
            UIHelper::DrawPanel(p1Tag, p1.cardConfirmed ? Palette::UI_GREEN : Palette::TUPI_PRIMARY, WHITE, 0.4f, 2.0f);
            UIHelper::DrawCenteredText(p1.cardConfirmed ? "P1 SIAP!" : "P1 TUPI",
                                       static_cast<int>(p1Tag.x + p1Tag.width * 0.5f),
                                       static_cast<int>(p1Tag.y + 10.0f), 15, WHITE);
        }
        if (p2Here) {
            Rectangle p2Tag{r.x + r.width - 146.0f, r.y + r.height - 54.0f, 130.0f, 36.0f};
            UIHelper::DrawPanel(p2Tag, p2.cardConfirmed ? Palette::UI_GREEN : Palette::RARA_PRIMARY, WHITE, 0.4f, 2.0f);
            UIHelper::DrawCenteredText(p2.cardConfirmed ? "P2 SIAP!" : "P2 RARA",
                                       static_cast<int>(p2Tag.x + p2Tag.width * 0.5f),
                                       static_cast<int>(p2Tag.y + 10.0f), 15, WHITE);
        }
    }

    // Bottom status bar for upgrade confirmation
    Rectangle tipBar{210.0f, 560.0f, 860.0f, 58.0f};
    UIHelper::DrawPanel(tipBar, Palette::UI_PANEL, Palette::UI_BORDER, 0.3f, 1.5f);
    UIHelper::DrawCenteredText("P1 TUPI: A / D (atau Stick) + F / A untuk Pilih      |      P2 RARA: Kiri / Kanan (atau Stick) + K / A untuk Pilih",
                               SCREEN_WIDTH / 2, 574, 14, Palette::UI_TEXT);
    const char* waitMsg = (p1.cardConfirmed && !p2.cardConfirmed) ? "Tupi sudah memilih — Menunggu Rara..."
                        : (!p1.cardConfirmed && p2.cardConfirmed) ? "Rara sudah memilih — Menunggu Tupi..."
                                                                  : "Permainan otomatis lanjut setelah kedua pemain memilih!";
    UIHelper::DrawCenteredText(waitMsg, SCREEN_WIDTH / 2, 596, 14, Palette::UI_GOLD);
}

void BentengScene::DrawUpgradeIcon(UpgradeType type, Vector2 c, Color accent) const {
    switch (type) {
        case UpgradeType::AttackSpeed:
            // Lightning bolt
            DrawTriangle({c.x + 8, c.y - 34}, {c.x - 18, c.y + 4}, {c.x + 2, c.y + 4}, accent);
            DrawTriangle({c.x - 2, c.y - 4}, {c.x - 10, c.y + 34}, {c.x + 18, c.y - 4}, accent);
            break;
        case UpgradeType::Damage:
            // Bold blazing star/burst
            DrawCircleV(c, 22.0f, accent);
            DrawTriangle({c.x, c.y - 36}, {c.x - 12, c.y - 8}, {c.x + 12, c.y - 8}, WHITE);
            DrawTriangle({c.x, c.y + 36}, {c.x + 12, c.y + 8}, {c.x - 12, c.y + 8}, WHITE);
            DrawTriangle({c.x - 36, c.y}, {c.x - 8, c.y + 12}, {c.x - 8, c.y - 12}, WHITE);
            DrawTriangle({c.x + 36, c.y}, {c.x + 8, c.y - 12}, {c.x + 8, c.y + 12}, WHITE);
            break;
        case UpgradeType::MoveSpeed:
            // Double forward chevrons
            DrawTriangle({c.x + 2, c.y}, {c.x - 26, c.y - 24}, {c.x - 26, c.y + 24}, ColorAlpha(accent, 0.65f));
            DrawTriangle({c.x + 28, c.y}, {c.x, c.y - 24}, {c.x, c.y + 24}, accent);
            break;
        case UpgradeType::MultiShot:
            // 3 fanning glowing bolts
            for (int k = -1; k <= 1; ++k) {
                float ang = k * 0.45f - PI * 0.5f;
                Vector2 end{c.x + std::cos(ang) * 32.0f, c.y + 16.0f + std::sin(ang) * 32.0f};
                DrawLineEx({c.x, c.y + 22.0f}, end, 5.0f, accent);
                DrawCircleV(end, 6.5f, WHITE);
            }
            break;
        case UpgradeType::FortressReinforce:
            // Shield + green cross
            DrawCircleV(c, 28.0f, accent);
            DrawCircleLinesV(c, 28.0f, WHITE);
            DrawRectangle(static_cast<int>(c.x - 6), static_cast<int>(c.y - 16), 12, 32, WHITE);
            DrawRectangle(static_cast<int>(c.x - 16), static_cast<int>(c.y - 6), 32, 12, WHITE);
            break;
        case UpgradeType::TeamVitality:
            // Big heart emblem
            DrawCircleV({c.x - 12, c.y - 8}, 15.0f, accent);
            DrawCircleV({c.x + 12, c.y - 8}, 15.0f, accent);
            DrawTriangle({c.x - 26, c.y - 3}, {c.x, c.y + 28}, {c.x + 26, c.y - 3}, accent);
            break;
    }
}

void BentengScene::DrawEndOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool won = (sim_.GetPhase() == MatchPhase::Victory);
    Color accent = won ? Palette::UI_GREEN : Palette::UI_RED;
    const char* title = won ? "BENTENG BERHASIL DIPERTAHANKAN!" : "BENTENG TUMBANG!";
    const char* subtitle = won
        ? "Hebat! Tupi & Rara bertahan penuh selama 2 menit!"
        : (sim_.GetDefeatReason() == DefeatReason::BothPlayersDowned
               ? "Tupi dan Rara tumbang bersamaan!"
               : "HP Benteng telah habis diserang musuh!");

    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 108.0f, 680.0f, 504.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, accent, 0.10f, 3.5f);

    if (won) {
        UIHelper::DrawTrophyIcon({modal.x + 56.0f, 152.0f}, 1.2f, Palette::UI_GOLD);
        UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 152.0f}, 1.2f, Palette::UI_GOLD);
    }

    UIHelper::DrawCenteredTextShadow(title, SCREEN_WIDTH / 2, 138, 28, accent);
    UIHelper::DrawCenteredText(subtitle, SCREEN_WIDTH / 2, 180, 17, Palette::UI_GOLD);

    // Tupi & Rara portrait pose
    CharacterVisualState tVS;
    tVS.pos = {SCREEN_WIDTH * 0.5f - 82.0f, 302.0f};
    tVS.facing = {1.0f, 0.0f};
    tVS.walkPhase = visualTime_;
    tVS.hopHeight = won ? std::fabs(std::sin(visualTime_ * 6.0f)) * 16.0f : 0.0f;
    tVS.emoteTimer = won ? 1.0f : 0.0f;
    tVS.isDowned = !won && sim_.GetHero(PlayerId::Tupi).downed;
    tVS.scale = 1.28f;
    tVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Tupi, tVS);

    CharacterVisualState rVS;
    rVS.pos = {SCREEN_WIDTH * 0.5f + 82.0f, 302.0f};
    rVS.facing = {-1.0f, 0.0f};
    rVS.walkPhase = visualTime_ + 0.6f;
    rVS.hopHeight = won ? std::fabs(std::sin(visualTime_ * 6.0f + 0.8f)) * 16.0f : 0.0f;
    rVS.emoteTimer = won ? 1.0f : 0.0f;
    rVS.isDowned = !won && sim_.GetHero(PlayerId::Rara).downed;
    rVS.scale = 1.28f;
    rVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(PlayerId::Rara, rVS);

    // 4 Crisp Stat Pills
    int survived = static_cast<int>(sim_.GetElapsedTime());
    char timeVal[16], killsVal[16], lvlVal[16], fortVal[24];
    std::snprintf(timeVal, sizeof(timeVal), "%02d:%02d", survived / 60, survived % 60);
    std::snprintf(killsVal, sizeof(killsVal), "%d", sim_.GetTotalKills());
    std::snprintf(lvlVal, sizeof(lvlVal), "LV %d", sim_.GetTeamLevel());
    std::snprintf(fortVal, sizeof(fortVal), "%d / %d",
                  static_cast<int>(std::ceil(sim_.GetFortressHp())),
                  static_cast<int>(sim_.GetFortressMaxHp()));

    float pillW = 148.0f;
    float pillGap = 12.0f;
    float pillX = modal.x + (modal.width - (pillW * 4.0f + pillGap * 3.0f)) * 0.5f;
    UIHelper::DrawStatPill({pillX, 342.0f, pillW, 48.0f}, "BERTAHAN", timeVal, Palette::UI_GOLD);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap), 342.0f, pillW, 48.0f}, "MUSUH KALAH", killsVal, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap) * 2.0f, 342.0f, pillW, 48.0f}, "LEVEL TIM", lvlVal, Palette::TUPI_ACCENT);
    UIHelper::DrawStatPill({pillX + (pillW + pillGap) * 3.0f, 342.0f, pillW, 48.0f}, "HP BENTENG", fortVal, accent);

    const char* opts[2] = {"Main Lagi", "Kembali ke Playground"};
    for (int i = 0; i < 2; ++i) {
        Rectangle btn{modal.x + 120.0f, 418.0f + i * 68.0f, modal.width - 240.0f, 52.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, accent, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
