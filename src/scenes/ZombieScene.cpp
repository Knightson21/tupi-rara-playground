#include "scenes/ZombieScene.hpp"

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

using namespace zombie;

namespace {

Rectangle GetSeedCardRect(int index) {
    const float startX = 192.0f;
    const float cardW = 108.0f;
    const float gap = 8.0f;
    return {startX + index * (cardW + gap), 10.0f, cardW, 98.0f};
}

Rectangle GetModeCardRect(int idx) {
    const float cardW = 470.0f;
    const float cardH = 386.0f;
    const float gap = 44.0f;
    const float startX = (SCREEN_WIDTH - (cardW * 2.0f + gap)) * 0.5f;
    return {startX + idx * (cardW + gap), 146.0f, cardW, cardH};
}

} // namespace

ZombieScene::ZombieScene() {
    StartMatch(GameMode::Classic);
    uiState_ = UiState::ModeSelect;
}

void ZombieScene::OnEnter(SceneManager& manager) {
    (void)manager;
    uiState_ = UiState::ModeSelect;
    modeGuard_ = 0.25f;
    visualTime_ = 0.0f;
    particles_.Clear();
    floatingTexts_.clear();
}

void ZombieScene::Reset() {
    if (uiState_ == UiState::Playing) {
        StartMatch(activeMode_);
    } else {
        uiState_ = UiState::ModeSelect;
        modeGuard_ = 0.22f;
    }
}

void ZombieScene::StartMatch(GameMode mode) {
    activeMode_ = mode;
    uiState_ = UiState::Playing;
    sim_.Reset(0, mode);
    particles_.Clear();
    floatingTexts_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    waveBannerTimer_ = 2.6f;
    waveBannerText_ = (mode == GameMode::Endless)
        ? "SURVIVAL ENDLESS! BERTAHAN SELAMA MUNGKIN!"
        : "PERTAHANKAN KEBUN! TANAM & LAWAN ZOMBIE!";
    confettiTimer_ = 0.0f;
    endInputGuard_ = 0.45f;
    resultRecorded_ = false;
    endSelection_ = 0;
}

void ZombieScene::QuickShowcaseDemo(bool endless) {
    StartMatch(endless ? GameMode::Endless : GameMode::Classic);
    sim_.SetSun(650);
    // Plant a vibrant PvZ defense across all 5 rows!
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::Sunflower, 2, 0);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 1);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::SnowPea, 3, 1);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::Repeater, 2, 2);
    sim_.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 1, 4);
    sim_.TryPlantAt(PlayerId::Tupi, PlantType::WallNut, 3, 4);
    sim_.SetSun(endless ? 325 : 225);

    if (endless) {
        // Showcase mid-Endless Flag 3 action!
        sim_.ContinueToEndless();
        // Skip breather so progress bar & zombies show active Endless wave!
        sim_.SetSun(325);
    }

    // Position Tupi & Rara right in the action!
    sim_.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(1, 5);
    sim_.GetHeroMutable(PlayerId::Tupi).selectedPlant = static_cast<int>(PlantType::CherryBomb);
    sim_.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(3, 5);
    sim_.GetHeroMutable(PlayerId::Rara).selectedPlant = static_cast<int>(PlantType::SnowPea);

    // Spawn all 4 zombie archetypes + falling suns!
    sim_.SpawnZombieDirect(ZombieType::Basic, 0, 990.0f);
    sim_.SpawnZombieDirect(ZombieType::Conehead, 1, 825.0f);
    sim_.SpawnZombieDirect(ZombieType::Buckethead, 2, 920.0f);
    sim_.SpawnZombieDirect(ZombieType::Football, 3, 865.0f);
    sim_.SpawnZombieDirect(ZombieType::Basic, 4, 1030.0f);

    sim_.SpawnSunDirect({380.0f, 220.0f}, 260.0f, SUN_ORB_VALUE, false);
    sim_.SpawnSunDirect({580.0f, 440.0f}, 460.0f, SUN_ORB_VALUE, false);

    // Step frames so Peashooter/SnowPea/Repeater fire peas mid-flight & Tupi/Rara strike!
    GardenerCommand p1Atk{};
    p1Atk.attackPressed = true;
    GardenerCommand p2Atk{};
    p2Atk.attackPressed = true;
    for (int i = 0; i < 42; ++i) {
        sim_.Update(1.0f / 60.0f, (i == 34) ? p1Atk : GardenerCommand{}, (i == 34) ? p2Atk : GardenerCommand{});
    }
    waveBannerTimer_ = 2.4f;
    waveBannerText_ = endless
        ? "SURVIVAL ENDLESS - GELOMBANG BENDERA 3!"
        : "GELOMBANG ZOMBIE BESAR MENDEKAT!";
}

void ZombieScene::UpdateModeSelect(const InputManager& input, SceneManager& manager) {
    Rectangle backBtn{22.0f, 22.0f, 178.0f, 46.0f};
    if (input.IsAnyCancelPressed() || input.IsAnyPausePressed() || input.IsMouseClicked(backBtn)) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    int prev = modeSelection_;
    if (input.IsAnyLeftPressed() || input.IsAnyRightPressed() ||
        input.IsAnyUpPressed() || input.IsAnyDownPressed()) {
        modeSelection_ = 1 - modeSelection_;
    }

    bool clicked = false;
    for (int i = 0; i < 2; ++i) {
        Rectangle card = GetModeCardRect(i);
        if (input.IsMouseMoved() && input.IsMouseHovered(card)) {
            modeSelection_ = i;
        }
        if (input.IsMouseClicked(card)) {
            modeSelection_ = i;
            clicked = true;
        }
    }

    Rectangle startBtn{SCREEN_WIDTH * 0.5f - 235.0f, 574.0f, 470.0f, 60.0f};
    if (input.IsMouseClicked(startBtn)) {
        clicked = true;
    }

    if (modeSelection_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        StartMatch(modeSelection_ == 0 ? GameMode::Classic : GameMode::Endless);
    }
}

void ZombieScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    particles_.Update(dt);

    if (uiState_ == UiState::ModeSelect) {
        if (modeGuard_ > 0.0f) {
            modeGuard_ = std::max(0.0f, modeGuard_ - dt);
            return;
        }
        UpdateModeSelect(input, manager);
        return;
    }

    if (shakeTimer_ > 0.0f) shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    if (waveBannerTimer_ > 0.0f) waveBannerTimer_ = std::max(0.0f, waveBannerTimer_ - dt);

    for (auto& ft : floatingTexts_) {
        ft.life -= dt;
        ft.pos.x += ft.vel.x * dt;
        ft.pos.y += ft.vel.y * dt;
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end());

    if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        if (!resultRecorded_) {
            if (sim_.GetPhase() == MatchPhase::Victory) {
                manager.RecordZombieWin();
                AudioManager::PlaySfx(SfxType::MatchVictory);
            } else {
                if (sim_.IsEndless()) {
                    manager.RecordZombieEndlessBest(sim_.GetFlagsSurvived());
                }
                AudioManager::PlaySfx(SfxType::HazardBuzz);
            }
            resultRecorded_ = true;
            endInputGuard_ = 0.45f;
            endSelection_ = 0;
        }
        if (sim_.GetPhase() == MatchPhase::Victory) {
            confettiTimer_ -= dt;
            if (confettiTimer_ <= 0.0f) {
                Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
                Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 120.0f};
                particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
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

    // Build P1 & P2 GardenerCommands (Keyboard + Gamepad + Mouse seed-card / sun click!)
    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        bool isP1 = (pid == PlayerId::Tupi);
        GardenerCommand cmd;
        cmd.move = s.move;
        cmd.plantPressed = s.action1Pressed;
        cmd.attackPressed = s.action2Pressed;

        if (isP1) {
            cmd.prevSeedPressed = IsKeyPressed(KEY_Q);
            cmd.nextSeedPressed = IsKeyPressed(KEY_E);
            for (int k = 0; k < PLANT_COUNT; ++k) {
                if (IsKeyPressed(KEY_ONE + k)) cmd.directSelectSeed = k;
            }
            if (s.gamepadConnected) {
                if (IsGamepadButtonPressed(s.gamepadIndex, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) cmd.prevSeedPressed = true;
                if (IsGamepadButtonPressed(s.gamepadIndex, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) cmd.nextSeedPressed = true;
            }
        } else {
            cmd.prevSeedPressed = IsKeyPressed(KEY_U) || IsKeyPressed(KEY_COMMA);
            cmd.nextSeedPressed = IsKeyPressed(KEY_O) || IsKeyPressed(KEY_PERIOD);
            if (s.gamepadConnected) {
                if (IsGamepadButtonPressed(s.gamepadIndex, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) cmd.prevSeedPressed = true;
                if (IsGamepadButtonPressed(s.gamepadIndex, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) cmd.nextSeedPressed = true;
            }
        }
        return cmd;
    };

    GardenerCommand c1 = makeCmd(PlayerId::Tupi);
    GardenerCommand c2 = makeCmd(PlayerId::Rara);

    // Mouse helper: Left-click seed card picks for P1, Right-click picks for P2; clicking Sun collects it!
    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        if (input.IsMouseClicked(card)) {
            c1.directSelectSeed = i;
            AudioManager::PlaySfx(SfxType::UiMove);
        } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && input.IsMouseHovered(card)) {
            c2.directSelectSeed = i;
            AudioManager::PlaySfx(SfxType::UiMove);
        }
    }
    if (input.IsMouseLeftPressed()) {
        if (sim_.CollectSunAtPoint(input.GetMouseVirtualPos(), 42.0f)) {
            AudioManager::PlaySfx(SfxType::GemCollect);
        }
    }

    int prevSeed0 = sim_.GetHero(PlayerId::Tupi).selectedPlant;
    int prevSeed1 = sim_.GetHero(PlayerId::Rara).selectedPlant;

    sim_.Update(dt, c1, c2);

    if (sim_.GetHero(PlayerId::Tupi).selectedPlant != prevSeed0 ||
        sim_.GetHero(PlayerId::Rara).selectedPlant != prevSeed1) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    ProcessSimEvents(manager);

    if (std::fmod(visualTime_, 0.11f) < dt) {
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            PlayerId pid = static_cast<PlayerId>(i);
            const auto& h = sim_.GetHero(pid);
            if (h.dizzyTimer <= 0.0f && h.isMoving) {
                CharacterRenderer::EmitTrailParticle(particles_, pid, h.pos, visualTime_);
            }
        }
    }
}

void ZombieScene::ProcessSimEvents(SceneManager& manager) {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case ZombieEventType::PlantPlaced:
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 10, 35.0f, 110.0f, 3.0f, 6.0f, 0.35f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::SwitchClick);
                break;

            case ZombieEventType::PlantEaten:
                particles_.EmitBurst(ev.pos, {104, 186, 72, 255}, 10, 35.0f, 120.0f, 3.0f, 6.0f, 0.4f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::CherryExploded: {
                particles_.EmitBurst(ev.pos, {255, 76, 62, 255}, 34, 80.0f, 280.0f, 5.0f, 11.0f, 0.65f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 16.0f, 155.0f, 0.50f);
                AudioManager::PlaySfx(SfxType::BarnImpact);
                shakeTimer_ = 0.30f;
                shakeIntensity_ = 8.5f;
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 24.0f};
                ft.text = "KABOOM!!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 28;
                ft.maxLife = 1.0f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::PeaFired:
                AudioManager::PlaySfx(SfxType::LaserPew);
                break;

            case ZombieEventType::HeroAttacked:
                AudioManager::PlaySfx(SfxType::FightHitLight);
                break;

            case ZombieEventType::ZombieHit:
                particles_.EmitBurst(ev.pos, {132, 224, 96, 255}, 4, 30.0f, 95.0f, 2.5f, 4.5f, 0.22f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyHit);
                break;

            case ZombieEventType::ZombieKilled:
                particles_.EmitBurst(ev.pos, {118, 178, 108, 255}, 12, 40.0f, 155.0f, 3.5f, 6.5f, 0.45f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyPop);
                break;

            case ZombieEventType::SunCollected: {
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 8, 35.0f, 115.0f, 3.0f, 5.5f, 0.35f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::GemCollect);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 16.0f};
                ft.text = "+" + std::to_string(ev.value) + " SUN";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 16;
                ft.maxLife = 0.75f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::MowerTriggered:
                particles_.EmitBurst(ev.pos, Palette::UI_AMBER, 16, 50.0f, 170.0f, 4.0f, 7.0f, 0.5f, ParticleShape::Square);
                AudioManager::PlaySfx(SfxType::CowBoost);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 6.0f;
                break;

            case ZombieEventType::MowerRestored: {
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 20, 45.0f, 155.0f, 4.0f, 7.5f, 0.65f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::ReviveChime);
                FloatingText ft;
                ft.pos = {LAWN_LEFT + 70.0f, LAWN_TOP + ROWS * CELL_H * 0.5f};
                ft.text = "PEMOTONG RUMPUT DIPERBAIKI!";
                ft.color = Palette::UI_GREEN;
                ft.fontSize = 20;
                ft.maxLife = 1.4f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case ZombieEventType::HugeWaveStarted: {
                if (sim_.IsEndless()) {
                    waveBannerText_ = "SURVIVAL ENDLESS - GELOMBANG BENDERA " + std::to_string(ev.value) + "!!";
                } else {
                    waveBannerText_ = (ev.value >= 2) ? "GELOMBANG TERAKHIR ZOMBIE!!" : "GELOMBANG ZOMBIE BESAR MENDEKAT!";
                }
                waveBannerTimer_ = 3.2f;
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.22f;
                shakeIntensity_ = 5.0f;
                break;
            }

            case ZombieEventType::EndlessFlagCleared: {
                manager.RecordZombieEndlessBest(ev.value);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 28, 70.0f, 220.0f, 4.5f, 9.0f, 0.8f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelClear);
                waveBannerText_ = "BENDERA " + std::to_string(ev.value) + " SELESAI! BONUS +100 SUN!";
                waveBannerTimer_ = 3.2f;
                break;
            }

            case ZombieEventType::HeroDizzy:
                AudioManager::PlaySfx(SfxType::HeroHurt);
                break;

            case ZombieEventType::HeroRecovered:
                AudioManager::PlaySfx(SfxType::ReviveChime);
                break;
        }
    }
}

void ZombieScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    constexpr int count = 3;
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + count - 1) % count;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % count;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 84.0f, 680.0f, 552.0f};
    bool clicked = false;
    for (int i = 0; i < count; ++i) {
        Rectangle btn{modal.x + 110.0f, 386.0f + i * 62.0f, modal.width - 220.0f, 50.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    bool isWin = (sim_.GetPhase() == MatchPhase::Victory);
    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (isWin) {
            if (endSelection_ == 0) {
                // Seamlessly continue Classic Victory garden right into Survival Endless Flag 3!
                activeMode_ = GameMode::Endless;
                sim_.ContinueToEndless();
                resultRecorded_ = false;
                waveBannerText_ = "LANJUT SURVIVAL ENDLESS - BENDERA 3 (+100 SUN)!";
                waveBannerTimer_ = 3.2f;
            } else if (endSelection_ == 1) {
                StartMatch(GameMode::Classic);
            } else {
                manager.RequestSceneChange(SceneType::Hub);
            }
        } else {
            if (endSelection_ == 0) {
                StartMatch(activeMode_);
            } else if (endSelection_ == 1) {
                uiState_ = UiState::ModeSelect;
                modeGuard_ = 0.22f;
            } else {
                manager.RequestSceneChange(SceneType::Hub);
            }
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void ZombieScene::Draw(const InputManager& input) const {
    if (uiState_ == UiState::ModeSelect) {
        DrawModeSelect(input);
        return;
    }

    ClearBackground({44, 78, 48, 255});

    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.30f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    rlPushMatrix();
    rlTranslatef(shakeOffset.x, shakeOffset.y, 0.0f);
    DrawBackyard();
    DrawTileCursors();
    DrawMowers();
    DrawPlants();
    DrawZombies();
    DrawSlashArcs();
    DrawProjectiles();
    DrawHeroes();
    DrawSunOrbs();
    particles_.Draw();
    DrawFloatingTexts();
    rlPopMatrix();

    DrawHUD(input);

    if (waveBannerTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float a = std::min(1.0f, waveBannerTimer_ * 1.4f);
        Rectangle b{SCREEN_WIDTH * 0.5f - 310.0f, LAWN_BOTTOM - 68.0f, 620.0f, 52.0f};
        DrawRectangleRounded(b, 0.30f, 8, ColorAlpha({56, 20, 24, 255}, 0.92f * a));
        DrawRectangleRoundedLinesEx(b, 0.30f, 8, 2.8f, ColorAlpha(Palette::UI_GOLD, a));
        UIHelper::DrawCenteredOutlinedText(waveBannerText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(b.y + 14.0f),
                                           21, ColorAlpha(Palette::UI_GOLD, a), ColorAlpha(Palette::INK, a), 2);
    }

    if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        DrawEndOverlay();
    }
}

void ZombieScene::DrawModeSelect(const InputManager& input) const {
    // Render the lush sunny backyard gently dimmed behind the mode cards!
    ClearBackground({44, 78, 48, 255});
    DrawBackyard();
    DrawMowers();
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha({16, 26, 20, 255}, 0.72f));

    // Top-left Back to Playground button
    Rectangle backBtn{22.0f, 22.0f, 178.0f, 46.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{255, 168, 72, 255} : Color{234, 128, 52, 255},
                             backHover ? Color{212, 108, 34, 255} : Color{186, 86, 28, 255},
                             backHover ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 13.0f), 17, WHITE, Palette::INK, 1);

    // Top Wooden Header Banner
    Rectangle header{256.0f, 14.0f, 768.0f, 94.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("KEBUN ZOMBIE - PILIH MODE", SCREEN_WIDTH / 2, 24, 34,
                                       Palette::UI_GOLD, {62, 30, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Co-op PvZ PS3: Tanam Tanaman, Panen Matahari & Lawan Zombie Langsung Berdua!",
                                       SCREEN_WIDTH / 2, 70, 14, {255, 242, 208, 255}, Palette::INK, 1);

    const auto& stats = SaveManager::Get().stats;

    for (int i = 0; i < 2; ++i) {
        bool isEndlessCard = (i == 1);
        bool sel = (modeSelection_ == i);
        Rectangle base = GetModeCardRect(i);
        float lift = sel ? (-6.0f + std::sin(visualTime_ * 6.0f) * 2.0f) : 0.0f;
        Rectangle c{base.x, base.y + lift, base.width, base.height};

        Color accent = isEndlessCard ? Color{248, 124, 52, 255} : Palette::UI_GREEN;
        Color bg = sel ? (isEndlessCard ? Color{68, 42, 36, 248} : Color{36, 66, 48, 248})
                       : Color{30, 42, 56, 240};
        UIHelper::DrawPanel(c, bg, sel ? Palette::UI_GOLD : accent, 0.12f, sel ? 3.8f : 2.2f);

        // Top Ribbon Pill
        Rectangle tag{c.x + 26.0f, c.y + 20.0f, c.width - 52.0f, 34.0f};
        UIHelper::DrawGlossyRect(tag,
                                 isEndlessCard ? Color{248, 134, 52, 255} : Color{92, 210, 86, 255},
                                 isEndlessCard ? Color{198, 66, 40, 255} : Color{48, 152, 52, 255},
                                 sel ? Palette::UI_GOLD : WHITE, 0.45f, 2.0f);
        UIHelper::DrawCenteredOutlinedText(isEndlessCard ? "SURVIVAL ENDLESS (TANPA BATAS!)" : "MODE KLASIK (2 BENDERA)",
                                           static_cast<int>(c.x + c.width * 0.5f), static_cast<int>(tag.y + 7.0f),
                                           17, WHITE, Palette::INK, 2);

        // Illustrated Plant Preview Showcase inside each card!
        Rectangle artBox{c.x + 28.0f, c.y + 70.0f, c.width - 56.0f, 118.0f};
        DrawRectangleRounded(artBox, 0.16f, 6, ColorAlpha({76, 168, 64, 255}, 0.34f));
        DrawRectangleRoundedLinesEx(artBox, 0.16f, 6, 1.8f, ColorAlpha(accent, 0.65f));
        if (!isEndlessCard) {
            DrawPlantArt(PlantType::Sunflower,  {artBox.x + 86.0f,  artBox.y + 62.0f}, 1.08f, visualTime_ * 3.0f, 1.0f);
            DrawPlantArt(PlantType::Peashooter, {artBox.x + 206.0f, artBox.y + 62.0f}, 1.08f, visualTime_ * 3.4f, 1.0f);
            DrawPlantArt(PlantType::WallNut,    {artBox.x + 324.0f, artBox.y + 62.0f}, 1.08f, visualTime_ * 2.5f, 1.0f);
        } else {
            DrawPlantArt(PlantType::SnowPea,    {artBox.x + 86.0f,  artBox.y + 62.0f}, 1.08f, visualTime_ * 3.6f, 1.0f);
            DrawPlantArt(PlantType::CherryBomb, {artBox.x + 206.0f, artBox.y + 62.0f}, 1.08f, visualTime_ * 4.5f, 1.0f);
            DrawPlantArt(PlantType::Repeater,   {artBox.x + 324.0f, artBox.y + 62.0f}, 1.08f, visualTime_ * 3.8f, 1.0f);
        }

        // Bullet features
        if (!isEndlessCard) {
            UIHelper::DrawTextSmooth("- Tahan 2 Gelombang Besar Bendera untuk Menang", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 206.0f), 15, WHITE);
            UIHelper::DrawTextSmooth("- Modal Awal 150 Matahari + 5 Mesin Pemotong Rumput", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 234.0f), 15, WHITE);
            UIHelper::DrawTextSmooth("- Setelah Menang bisa langsung Lanjut ke Endless!", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 262.0f), 15, Palette::UI_GREEN);
        } else {
            UIHelper::DrawTextSmooth("- Gelombang Bendera tanpa batas & makin menantang!", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 206.0f), 15, WHITE);
            UIHelper::DrawTextSmooth("- Modal Awal 200 Matahari + Bonus +100 Sun tiap Bendera", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 234.0f), 15, WHITE);
            UIHelper::DrawTextSmooth("- Pemotong Rumput otomatis diperbaiki tiap 2 Bendera!", static_cast<int>(c.x + 30.0f), static_cast<int>(c.y + 262.0f), 15, Palette::UI_GOLD);
        }

        // Persistent Stat Pill at bottom of card
        Rectangle statPill{c.x + 36.0f, c.y + 306.0f, c.width - 72.0f, 52.0f};
        UIHelper::DrawPanel(statPill, ColorAlpha(Palette::INK, 0.55f), sel ? Palette::UI_GOLD : accent, 0.35f, 2.0f);
        char stBuf[64];
        if (!isEndlessCard) {
            std::snprintf(stBuf, sizeof(stBuf), "TOTAL KEMENANGAN KLASIK: %d", stats.zombieWins);
        } else {
            std::snprintf(stBuf, sizeof(stBuf), "REKOR TERBAIK ENDLESS: %d BENDERA", stats.zombieEndlessBestFlag);
        }
        UIHelper::DrawCenteredOutlinedText(stBuf, static_cast<int>(c.x + c.width * 0.5f),
                                           static_cast<int>(statPill.y + 16.0f), 16,
                                           sel ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
    }

    // Bottom Play CTA Button
    Rectangle startBtn{SCREEN_WIDTH * 0.5f - 235.0f, 574.0f, 470.0f, 60.0f};
    UIHelper::DrawMenuButton(startBtn,
                             modeSelection_ == 0 ? "MULAI MODE KLASIK ->" : "MULAI SURVIVAL ENDLESS ->",
                             true, modeSelection_ == 0 ? Palette::UI_GREEN : Color{244, 112, 46, 255}, visualTime_);

    // Bottom Helper Strip
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Kiri / Kanan atau Mouse: Pilih Mode  |  Klik / F / K / A / Enter: Mulai  |  Esc: Kembali ke Taman",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_TEXT);
}

void ZombieScene::DrawBackyard() const {
    // Cozy warm stone/wooden house porch on the left (x = 0..LAWN_LEFT)
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), static_cast<int>(LAWN_LEFT), static_cast<int>(ROWS * CELL_H + 28),
                  {186, 146, 102, 255});
    for (int y = static_cast<int>(LAWN_TOP); y < static_cast<int>(LAWN_BOTTOM); y += 26) {
        DrawLineEx({0.0f, static_cast<float>(y)}, {LAWN_LEFT, static_cast<float>(y)}, 1.6f, ColorAlpha(Palette::WOOD_DARK, 0.30f));
    }
    // Cozy house wall edge & doorway mat on far-left
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), 108, static_cast<int>(ROWS * CELL_H + 28), {242, 224, 188, 255});
    DrawLineEx({108.0f, LAWN_TOP - 14.0f}, {108.0f, LAWN_BOTTOM + 14.0f}, 4.0f, Palette::INK);
    // Warm roof trim on left edge
    DrawRectangle(0, static_cast<int>(LAWN_TOP - 14), 56, static_cast<int>(ROWS * CELL_H + 28), {224, 86, 76, 255});
    DrawLineEx({56.0f, LAWN_TOP - 14.0f}, {56.0f, LAWN_BOTTOM + 14.0f}, 3.0f, Palette::INK);
    // Cozy wooden house doorway & warm welcome mat on threshold (clear of Mower #2!)
    Rectangle door{64.0f, LAWN_TOP + 2 * CELL_H + 14.0f, 44.0f, 74.0f};
    DrawRectangleRounded(door, 0.16f, 4, Palette::WOOD_MID);
    DrawRectangleRoundedLinesEx(door, 0.16f, 4, 2.4f, Palette::INK);
    DrawCircleV({door.x + door.width - 10.0f, door.y + door.height * 0.5f}, 3.6f, Palette::UI_GOLD);
    Rectangle mat{112.0f, LAWN_TOP + 2 * CELL_H + 22.0f, 26.0f, 58.0f};
    DrawRectangleRounded(mat, 0.25f, 4, {178, 114, 58, 255});
    DrawRectangleRoundedLinesEx(mat, 0.25f, 4, 1.8f, Palette::INK);

    // Right-side cobblestone zombie sidewalk strip (LAWN_RIGHT..SCREEN_WIDTH)
    DrawRectangle(static_cast<int>(LAWN_RIGHT), static_cast<int>(LAWN_TOP - 14),
                  SCREEN_WIDTH - static_cast<int>(LAWN_RIGHT), static_cast<int>(ROWS * CELL_H + 28),
                  {156, 152, 142, 255});
    for (int y = static_cast<int>(LAWN_TOP); y < static_cast<int>(LAWN_BOTTOM); y += 48) {
        DrawLineEx({LAWN_RIGHT, static_cast<float>(y)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(y)},
                   2.0f, ColorAlpha(Palette::INK, 0.20f));
    }

    // 5x9 Checkered Sunny Backyard Grass Lawn!
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            Rectangle tile{LAWN_LEFT + c * CELL_W, LAWN_TOP + r * CELL_H, CELL_W, CELL_H};
            Color gCol = ((r + c) % 2 == 0) ? Color{116, 206, 82, 255} : Color{96, 186, 68, 255};
            DrawRectangleRec(tile, gCol);
            // Subtle cartoon grass tuft detail
            if ((r * 7 + c * 3) % 3 == 0) {
                Vector2 g{tile.x + 20.0f + ((c * 19) % 50), tile.y + 74.0f};
                DrawLineEx(g, {g.x - 4.0f, g.y - 7.0f}, 2.0f, Color{78, 162, 54, 255});
                DrawLineEx(g, {g.x + 3.0f, g.y - 8.0f}, 2.0f, Color{78, 162, 54, 255});
            }
        }
    }

    // Top & bottom white garden fence trim
    DrawRectangleRounded({LAWN_LEFT - 10.0f, LAWN_TOP - 12.0f, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, {246, 240, 224, 255});
    DrawRectangleRoundedLinesEx({LAWN_LEFT - 10.0f, LAWN_TOP - 12.0f, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, 2.2f, Palette::INK);
    DrawRectangleRounded({LAWN_LEFT - 10.0f, LAWN_BOTTOM, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, {246, 240, 224, 255});
    DrawRectangleRoundedLinesEx({LAWN_LEFT - 10.0f, LAWN_BOTTOM, COLS * CELL_W + 20.0f, 12.0f}, 0.4f, 4, 2.2f, Palette::INK);
}

void ZombieScene::DrawTileCursors() const {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& h = sim_.GetHero(static_cast<PlayerId>(i));
        if (h.dizzyTimer > 0.0f) continue;

        Rectangle cell{
            LAWN_LEFT + h.hoverCol * CELL_W + 4.0f,
            LAWN_TOP + h.hoverRow * CELL_H + 4.0f,
            CELL_W - 8.0f,
            CELL_H - 8.0f
        };
        Color teamCol = (i == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        PlantType sel = static_cast<PlantType>(h.selectedPlant);
        const auto& spec = GetPlantSpec(sel);
        bool canAfford = (sim_.GetSun() >= spec.sunCost && h.seedCooldowns[static_cast<size_t>(h.selectedPlant)] <= 0.0f);

        float pulse = 0.55f + 0.35f * std::sin(visualTime_ * 8.0f + i * 2.0f);
        DrawRectangleRounded(cell, 0.16f, 6, ColorAlpha(canAfford ? teamCol : Palette::UI_RED, 0.16f));
        DrawRectangleRoundedLinesEx(cell, 0.16f, 6, 3.2f, ColorAlpha(teamCol, pulse));

        // Translucent ghost preview of selected plant if tile is currently empty!
        bool occupied = false;
        for (const auto& pl : sim_.GetPlants()) {
            if (pl.row == h.hoverRow && pl.col == h.hoverCol) {
                occupied = true;
                break;
            }
        }
        if (!occupied && canAfford) {
            Vector2 c = ZombieSimulation::GetCellCenter(h.hoverRow, h.hoverCol);
            DrawCircleV(c, 22.0f, ColorAlpha(spec.accentColor, 0.22f));
            DrawPlantArt(sel, c, 0.65f, visualTime_ * 2.5f, 1.0f);
        }
    }
}

void ZombieScene::DrawMowers() const {
    for (const auto& m : sim_.GetMowers()) {
        if (m.state == MowerState::Spent) continue;
        float cy = ZombieSimulation::GetCellCenter(m.row, 0).y + 8.0f;
        float shake = (m.state == MowerState::Running) ? std::sin(visualTime_ * 45.0f) * 2.0f : 0.0f;
        Vector2 p{m.x, cy + shake};

        // Ground shadow
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 18.0f), 26.0f, 8.0f, ColorAlpha(Palette::INK, 0.28f));
        // Handle bar
        DrawLineEx({p.x - 14.0f, p.y - 4.0f}, {p.x - 28.0f, p.y - 24.0f}, 5.5f, Palette::INK);
        DrawLineEx({p.x - 14.0f, p.y - 4.0f}, {p.x - 28.0f, p.y - 24.0f}, 3.0f, {214, 222, 232, 255});
        // Red cartoon mower chassis
        Rectangle body{p.x - 22.0f, p.y - 10.0f, 44.0f, 22.0f};
        DrawRectangleRounded(body, 0.38f, 6, {236, 56, 66, 255});
        DrawRectangleRounded({body.x + 6.0f, body.y - 8.0f, 24.0f, 12.0f}, 0.4f, 4, {168, 178, 194, 255});
        DrawRectangleRoundedLinesEx(body, 0.38f, 6, 2.5f, Palette::INK);
        // Wheels
        DrawCircleV({p.x - 13.0f, p.y + 12.0f}, 8.5f, Palette::INK);
        DrawCircleV({p.x - 13.0f, p.y + 12.0f}, 4.5f, {226, 232, 240, 255});
        DrawCircleV({p.x + 14.0f, p.y + 12.0f}, 8.5f, Palette::INK);
        DrawCircleV({p.x + 14.0f, p.y + 12.0f}, 4.5f, {226, 232, 240, 255});
    }
}

void ZombieScene::DrawPlantArt(PlantType type, Vector2 c, float s, float animPhase, float hpRatio) {
    float bob = std::sin(animPhase) * 2.8f * s;
    Vector2 p{c.x, c.y + bob};

    switch (type) {
        case PlantType::Sunflower: {
            // Leafy stem
            DrawLineEx({c.x, c.y + 24.0f * s}, {p.x, p.y + 4.0f * s}, 7.0f * s, Palette::INK);
            DrawLineEx({c.x, c.y + 24.0f * s}, {p.x, p.y + 4.0f * s}, 4.2f * s, {68, 178, 62, 255});
            DrawEllipse(static_cast<int>(c.x - 12.0f * s), static_cast<int>(c.y + 19.0f * s), 11.0f * s, 5.5f * s, {78, 192, 68, 255});
            DrawEllipse(static_cast<int>(c.x + 12.0f * s), static_cast<int>(c.y + 19.0f * s), 11.0f * s, 5.5f * s, {78, 192, 68, 255});
            // 10 golden petals
            for (int i = 0; i < 10; ++i) {
                float a = (static_cast<float>(i) / 10.0f) * 2.0f * PI + std::sin(animPhase * 0.5f) * 0.1f;
                Vector2 pt{p.x + std::cos(a) * 19.0f * s, p.y - 6.0f * s + std::sin(a) * 19.0f * s};
                DrawCircleV(pt, 8.8f * s, Palette::INK);
                DrawCircleV(pt, 6.8f * s, {255, 214, 54, 255});
            }
            // Cheerful brown center face
            Vector2 fc{p.x, p.y - 6.0f * s};
            DrawCircleV(fc, 16.0f * s, Palette::INK);
            DrawCircleV(fc, 13.8f * s, {146, 86, 44, 255});
            DrawCircleV({fc.x - 4.8f * s, fc.y - 2.5f * s}, 2.4f * s, Palette::INK);
            DrawCircleV({fc.x + 4.8f * s, fc.y - 2.5f * s}, 2.4f * s, Palette::INK);
            DrawCircleV({fc.x - 5.4f * s, fc.y - 3.3f * s}, 0.9f * s, WHITE);
            DrawCircleV({fc.x + 4.2f * s, fc.y - 3.3f * s}, 0.9f * s, WHITE);
            DrawLineEx({fc.x - 5.5f * s, fc.y + 4.5f * s}, {fc.x, fc.y + 7.2f * s}, 2.2f * s, Palette::INK);
            DrawLineEx({fc.x, fc.y + 7.2f * s}, {fc.x + 5.5f * s, fc.y + 4.5f * s}, 2.2f * s, Palette::INK);
            break;
        }

        case PlantType::Peashooter:
        case PlantType::SnowPea:
        case PlantType::Repeater: {
            bool isSnow = (type == PlantType::SnowPea);
            bool isRep  = (type == PlantType::Repeater);
            Color headCol = isSnow ? Color{96, 212, 255, 255}
                          : (isRep ? Color{68, 194, 72, 255} : Color{116, 224, 78, 255});

            DrawLineEx({c.x - 2.0f * s, c.y + 24.0f * s}, {p.x - 2.0f * s, p.y + 2.0f * s}, 7.0f * s, Palette::INK);
            DrawLineEx({c.x - 2.0f * s, c.y + 24.0f * s}, {p.x - 2.0f * s, p.y + 2.0f * s}, 4.2f * s, {68, 178, 62, 255});
            DrawEllipse(static_cast<int>(c.x - 13.0f * s), static_cast<int>(c.y + 21.0f * s), 12.0f * s, 5.5f * s, {78, 192, 68, 255});
            DrawEllipse(static_cast<int>(c.x + 11.0f * s), static_cast<int>(c.y + 21.0f * s), 12.0f * s, 5.5f * s, {78, 192, 68, 255});

            // Back crest (ice crystals for SnowPea, spiky double leaves for Repeater)
            Vector2 hc{p.x - 3.0f * s, p.y - 8.0f * s};
            if (isSnow) {
                DrawTriangle({hc.x - 26.0f * s, hc.y - 6.0f * s}, {hc.x - 10.0f * s, hc.y + 2.0f * s}, {hc.x - 12.0f * s, hc.y - 14.0f * s}, {198, 244, 255, 255});
                DrawTriangle({hc.x - 22.0f * s, hc.y + 8.0f * s}, {hc.x - 10.0f * s, hc.y + 10.0f * s}, {hc.x - 12.0f * s, hc.y - 2.0f * s}, {154, 228, 255, 255});
            } else if (isRep) {
                DrawTriangle({hc.x - 26.0f * s, hc.y - 10.0f * s}, {hc.x - 10.0f * s, hc.y + 4.0f * s}, {hc.x - 10.0f * s, hc.y - 14.0f * s}, {52, 162, 58, 255});
            }

            // Pea cannon snout pointing right!
            Rectangle snout{hc.x + 8.0f * s, hc.y - 8.5f * s, 19.0f * s, 17.0f * s};
            DrawRectangleRounded(snout, 0.35f, 6, headCol);
            DrawRectangleRoundedLinesEx(snout, 0.35f, 6, 2.4f * s, Palette::INK);
            DrawEllipse(static_cast<int>(snout.x + snout.width), static_cast<int>(hc.y), 5.0f * s, 8.8f * s, Palette::INK);
            DrawEllipse(static_cast<int>(snout.x + snout.width), static_cast<int>(hc.y), 3.0f * s, 6.2f * s, {36, 62, 42, 255});

            // Round cartoon head
            DrawCircleV(hc, 17.5f * s, Palette::INK);
            DrawCircleV(hc, 15.2f * s, headCol);
            DrawCircleV({hc.x - 5.0f * s, hc.y - 6.0f * s}, 4.8f * s, ColorAlpha(WHITE, 0.38f));

            // Glossy cartoon eye
            DrawCircleV({hc.x + 4.5f * s, hc.y - 4.0f * s}, 4.5f * s, Palette::INK);
            DrawCircleV({hc.x + 3.6f * s, hc.y - 5.2f * s}, 1.6f * s, WHITE);
            if (isRep) {
                // Determined Repeater brow!
                DrawLineEx({hc.x - 2.0f * s, hc.y - 11.0f * s}, {hc.x + 10.0f * s, hc.y - 7.5f * s}, 3.0f * s, Palette::INK);
            }
            break;
        }

        case PlantType::WallNut: {
            Vector2 nc{p.x, p.y - 1.0f * s};
            DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y), 22.0f * s, 26.0f * s, Palette::INK);
            DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y), 19.5f * s, 23.5f * s, {206, 150, 86, 255});
            DrawEllipse(static_cast<int>(nc.x - 5.0f * s), static_cast<int>(nc.y - 9.0f * s), 7.5f * s, 9.5f * s, ColorAlpha(WHITE, 0.22f));
            // Cute wide cartoon eyes
            DrawCircleV({nc.x - 6.5f * s, nc.y - 4.5f * s}, 5.2f * s, Palette::INK);
            DrawCircleV({nc.x + 6.5f * s, nc.y - 4.5f * s}, 5.2f * s, Palette::INK);
            DrawCircleV({nc.x - 6.5f * s, nc.y - 4.5f * s}, 3.8f * s, WHITE);
            DrawCircleV({nc.x + 6.5f * s, nc.y - 4.5f * s}, 3.8f * s, WHITE);
            DrawCircleV({nc.x - 5.5f * s, nc.y - 4.5f * s}, 1.9f * s, Palette::INK);
            DrawCircleV({nc.x + 7.5f * s, nc.y - 4.5f * s}, 1.9f * s, Palette::INK);
            // Smile or worried expression based on HP!
            if (hpRatio > 0.6f) {
                DrawLineEx({nc.x - 6.0f * s, nc.y + 8.0f * s}, {nc.x + 6.0f * s, nc.y + 8.0f * s}, 2.4f * s, Palette::INK);
            } else {
                DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 9.5f * s), 5.0f * s, 3.2f * s, Palette::INK);
                DrawLineEx({nc.x - 14.0f * s, nc.y - 14.0f * s}, {nc.x - 6.0f * s, nc.y - 8.0f * s}, 2.2f * s, Palette::INK);
            }
            if (hpRatio < 0.35f) {
                DrawLineEx({nc.x + 12.0f * s, nc.y - 10.0f * s}, {nc.x + 5.0f * s, nc.y + 4.0f * s}, 2.4f * s, Palette::INK);
            }
            break;
        }

        case PlantType::CherryBomb: {
            float swell = 1.0f + 0.14f * std::fabs(std::sin(animPhase * 4.0f));
            float r = 14.0f * s * swell;
            Vector2 topStem{p.x, p.y - 24.0f * s};
            Vector2 c1{p.x - 12.5f * s, p.y + 4.0f * s};
            Vector2 c2{p.x + 12.5f * s, p.y + 6.0f * s};
            DrawLineEx(c1, topStem, 4.5f * s, Palette::INK);
            DrawLineEx(c2, topStem, 4.5f * s, Palette::INK);
            DrawLineEx(c1, topStem, 2.4f * s, {78, 192, 68, 255});
            DrawLineEx(c2, topStem, 2.4f * s, {78, 192, 68, 255});

            for (Vector2 cc : {c1, c2}) {
                DrawCircleV(cc, r + 2.4f * s, Palette::INK);
                DrawCircleV(cc, r, {236, 46, 62, 255});
                DrawCircleV({cc.x - 4.0f * s, cc.y - 4.5f * s}, 3.6f * s, ColorAlpha(WHITE, 0.45f));
                DrawCircleV({cc.x - 3.0f * s, cc.y}, 2.4f * s, WHITE);
                DrawCircleV({cc.x + 3.5f * s, cc.y}, 2.4f * s, WHITE);
                DrawLineEx({cc.x - 6.0f * s, cc.y - 4.0f * s}, {cc.x + 6.0f * s, cc.y - 2.0f * s}, 2.0f * s, Palette::INK);
            }
            break;
        }
    }
}

void ZombieScene::DrawPlants() const {
    for (const auto& pl : sim_.GetPlants()) {
        Vector2 c = ZombieSimulation::GetCellCenter(pl.row, pl.col);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 26.0f), 24.0f, 9.0f, ColorAlpha(Palette::INK, 0.24f));
        float hpRatio = std::clamp(pl.hp / std::max(1.0f, pl.maxHp), 0.0f, 1.0f);
        DrawPlantArt(pl.type, c, 1.0f, pl.animPhase, hpRatio);

        if (pl.hp < pl.maxHp && pl.type != PlantType::CherryBomb) {
            Rectangle hpBg{c.x - 24.0f, c.y + 32.0f, 48.0f, 6.0f};
            DrawRectangleRounded(hpBg, 0.5f, 4, Palette::INK);
            DrawRectangleRounded({hpBg.x + 1.0f, hpBg.y + 1.0f, (hpBg.width - 2.0f) * hpRatio, hpBg.height - 2.0f},
                                 0.5f, 4, (hpRatio > 0.4f) ? Palette::UI_GREEN : Palette::UI_RED);
        }
    }
}

void ZombieScene::DrawZombies() const {
    for (int r = 0; r < ROWS; ++r) {
        for (const auto& z : sim_.GetZombies()) {
            if (z.row == r) DrawZombie(z);
        }
    }
}

void ZombieScene::DrawZombie(const ZombieEntity& z) const {
    float wobble = std::sin(z.animPhase) * 3.0f;
    float bob = std::fabs(std::sin(z.animPhase)) * 3.5f;
    Vector2 p{z.x, z.y - bob};

    Color skin = (z.chillTimer > 0.0f) ? Color{118, 214, 246, 255} : Color{148, 186, 128, 255};
    Color coat = (z.type == ZombieType::Football) ? Color{206, 48, 56, 255} : Color{102, 78, 62, 255};
    if (z.hitFlash > 0.15f) {
        skin = ColorLerp(skin, WHITE, z.hitFlash * 0.75f);
        coat = ColorLerp(coat, WHITE, z.hitFlash * 0.75f);
    }

    // Ground shadow
    DrawEllipse(static_cast<int>(z.x), static_cast<int>(z.y + 28.0f), 22.0f, 8.5f, ColorAlpha(Palette::INK, 0.28f));

    // Legs
    float step = std::sin(z.animPhase) * 6.0f;
    DrawLineEx({p.x - 5.0f, p.y + 12.0f}, {p.x - 7.0f + step, p.y + 27.0f}, 8.0f, Palette::INK);
    DrawLineEx({p.x - 5.0f, p.y + 12.0f}, {p.x - 7.0f + step, p.y + 27.0f}, 4.5f, {64, 78, 108, 255});
    DrawLineEx({p.x + 6.0f, p.y + 12.0f}, {p.x + 8.0f - step, p.y + 27.0f}, 8.0f, Palette::INK);
    DrawLineEx({p.x + 6.0f, p.y + 12.0f}, {p.x + 8.0f - step, p.y + 27.0f}, 4.5f, {64, 78, 108, 255});

    // Outstretched zombie arms pointing left toward house!
    float armY = z.isBiting ? (std::sin(visualTime_ * 22.0f) * 5.0f) : 0.0f;
    DrawLineEx({p.x - 4.0f, p.y - 2.0f}, {p.x - 24.0f, p.y + 2.0f + armY}, 8.5f, Palette::INK);
    DrawLineEx({p.x - 4.0f, p.y - 2.0f}, {p.x - 24.0f, p.y + 2.0f + armY}, 5.0f, coat);
    DrawCircleV({p.x - 25.0f, p.y + 2.0f + armY}, 4.5f, skin);

    // Torso coat + comical red necktie
    Rectangle torso{p.x - 13.0f, p.y - 10.0f, 26.0f, 26.0f};
    DrawRectangleRounded(torso, 0.35f, 6, coat);
    DrawRectangleRoundedLinesEx(torso, 0.35f, 6, 2.5f, Palette::INK);
    if (z.type != ZombieType::Football) {
        DrawTriangle({p.x - 5.0f, p.y - 6.0f}, {p.x - 1.0f, p.y - 6.0f}, {p.x - 4.0f, p.y + 9.0f}, {226, 52, 62, 255});
    } else {
        // Football shoulder pads
        DrawCircleV({p.x - 12.0f, p.y - 6.0f}, 8.5f, WHITE);
        DrawCircleV({p.x + 12.0f, p.y - 6.0f}, 8.5f, WHITE);
    }

    // Big goofy cartoon zombie head
    Vector2 hd{p.x + wobble * 0.4f, p.y - 22.0f};
    DrawCircleV(hd, 16.5f, Palette::INK);
    DrawCircleV(hd, 14.2f, skin);
    // Big comical asymmetrical eyes!
    DrawCircleV({hd.x - 6.0f, hd.y - 2.0f}, 5.4f, Palette::INK);
    DrawCircleV({hd.x + 3.5f, hd.y - 2.5f}, 4.4f, Palette::INK);
    DrawCircleV({hd.x - 6.0f, hd.y - 2.0f}, 4.0f, {255, 248, 198, 255});
    DrawCircleV({hd.x + 3.5f, hd.y - 2.5f}, 3.1f, {255, 248, 198, 255});
    DrawCircleV({hd.x - 7.0f, hd.y - 2.0f}, 1.8f, Palette::INK);
    DrawCircleV({hd.x + 2.5f, hd.y - 2.5f}, 1.6f, Palette::INK);
    // Goofy toothy mouth
    DrawRectangleRounded({hd.x - 9.0f, hd.y + 4.5f, 13.0f, 5.5f}, 0.4f, 4, {92, 34, 44, 255});
    DrawRectangle(static_cast<int>(hd.x - 6.0f), static_cast<int>(hd.y + 5.0f), 3, 3, WHITE);
    DrawRectangle(static_cast<int>(hd.x - 1.0f), static_cast<int>(hd.y + 5.0f), 3, 3, WHITE);

    // Armor headwear (drops visually once armor HP breaks!)
    if (z.type == ZombieType::Conehead && z.hp > 95.0f) {
        DrawTriangle({hd.x - 15.0f, hd.y - 9.0f}, {hd.x + 15.0f, hd.y - 9.0f}, {hd.x + 2.0f, hd.y - 36.0f}, Palette::INK);
        DrawTriangle({hd.x - 12.5f, hd.y - 10.0f}, {hd.x + 12.5f, hd.y - 10.0f}, {hd.x + 2.0f, hd.y - 32.0f}, {252, 128, 36, 255});
        DrawLineEx({hd.x - 6.0f, hd.y - 19.0f}, {hd.x + 8.0f, hd.y - 19.0f}, 3.2f, WHITE);
    } else if (z.type == ZombieType::Buckethead && z.hp > 110.0f) {
        Rectangle bkt{hd.x - 15.0f, hd.y - 31.0f, 30.0f, 22.0f};
        DrawRectangleRounded(bkt, 0.25f, 4, {168, 178, 194, 255});
        DrawRectangleRoundedLinesEx(bkt, 0.25f, 4, 2.6f, Palette::INK);
        DrawLineEx({bkt.x + 4.0f, bkt.y + 5.0f}, {bkt.x + 4.0f, bkt.y + 17.0f}, 3.0f, ColorAlpha(WHITE, 0.55f));
    } else if (z.type == ZombieType::Football) {
        DrawCircleV({hd.x + 1.0f, hd.y - 5.0f}, 16.5f, Palette::INK);
        DrawCircleV({hd.x + 1.0f, hd.y - 5.0f}, 14.0f, {226, 46, 56, 255});
        DrawLineEx({hd.x - 13.0f, hd.y - 2.0f}, {hd.x - 4.0f, hd.y - 2.0f}, 3.0f, Palette::UI_GOLD);
        DrawLineEx({hd.x - 13.0f, hd.y + 3.0f}, {hd.x - 4.0f, hd.y + 3.0f}, 3.0f, Palette::UI_GOLD);
    }

    // Compact HP bar for damaged or armored zombies
    if (z.hp < z.maxHp) {
        float ratio = std::clamp(z.hp / std::max(1.0f, z.maxHp), 0.0f, 1.0f);
        Rectangle hpBg{z.x - 20.0f, hd.y - 38.0f, 40.0f, 6.0f};
        DrawRectangleRounded(hpBg, 0.5f, 4, Palette::INK);
        DrawRectangleRounded({hpBg.x + 1.0f, hpBg.y + 1.0f, (hpBg.width - 2.0f) * ratio, hpBg.height - 2.0f},
                             0.5f, 4, Palette::UI_RED);
    }
}

void ZombieScene::DrawSlashArcs() const {
    for (const auto& sl : sim_.GetSlashArcs()) {
        float t = std::clamp(sl.life / std::max(0.01f, sl.maxLife), 0.0f, 1.0f);
        float sDeg = (sl.angle - 1.1f) * RAD2DEG;
        float eDeg = (sl.angle + 1.1f) * RAD2DEG;
        DrawRing(sl.pos, sl.radius * 0.50f, sl.radius, sDeg, eDeg, 18, ColorAlpha(sl.color, 0.42f * t));
        DrawRing(sl.pos, sl.radius * 0.80f, sl.radius, sDeg, eDeg, 18, ColorAlpha(WHITE, 0.72f * t));
    }
}

void ZombieScene::DrawProjectiles() const {
    for (const auto& p : sim_.GetProjectiles()) {
        switch (p.kind) {
            case ProjKind::Pea:
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {118, 232, 72, 255});
                DrawCircleV({p.pos.x - 2.2f, p.pos.y - 2.2f}, 2.6f, WHITE);
                break;
            case ProjKind::FrostPea:
                DrawCircleV(p.pos, p.radius + 4.5f, ColorAlpha({112, 226, 255, 255}, 0.35f));
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {104, 222, 255, 255});
                DrawCircleV({p.pos.x - 2.2f, p.pos.y - 2.2f}, 2.8f, WHITE);
                break;
            case ProjKind::Acorn:
                DrawCircleV(p.pos, p.radius + 2.0f, Palette::INK);
                DrawCircleV(p.pos, p.radius, {222, 134, 58, 255});
                DrawCircleV({p.pos.x - 3.0f, p.pos.y - 2.0f}, 3.6f, {128, 72, 34, 255});
                break;
            case ProjKind::Carrot:
                DrawTriangle({p.pos.x + 12.0f, p.pos.y}, {p.pos.x - 8.0f, p.pos.y - 6.0f},
                             {p.pos.x - 8.0f, p.pos.y + 6.0f}, Palette::INK);
                DrawTriangle({p.pos.x + 9.5f, p.pos.y}, {p.pos.x - 6.5f, p.pos.y - 4.2f},
                             {p.pos.x - 6.5f, p.pos.y + 4.2f}, {252, 132, 42, 255});
                DrawCircleV({p.pos.x - 9.0f, p.pos.y}, 3.5f, {82, 206, 78, 255});
                break;
        }
    }
}

void ZombieScene::DrawHeroes() const {
    std::array<PlayerId, 2> order = {PlayerId::Tupi, PlayerId::Rara};
    if (sim_.GetHero(PlayerId::Tupi).pos.y > sim_.GetHero(PlayerId::Rara).pos.y) {
        order = {PlayerId::Rara, PlayerId::Tupi};
    }

    for (PlayerId pid : order) {
        const auto& h = sim_.GetHero(pid);
        bool isTupi = (pid == PlayerId::Tupi);

        CharacterVisualState vs;
        vs.pos = h.pos;
        vs.facing = h.facing;
        vs.walkPhase = h.walkPhase;
        vs.isMoving = h.isMoving;
        vs.hopHeight = (h.plantAnimTimer > 0.0f) ? (std::sin((h.plantAnimTimer / 0.28f) * PI) * 10.0f) : 0.0f;
        vs.emoteTimer = (h.swingTimer > 0.0f) ? 0.5f : 0.0f;
        vs.scale = 0.94f;
        vs.isDowned = (h.dizzyTimer > 0.0f);
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter(pid, vs);

        // Held gardening weapon! (Shovel for Tupi, Carrot Wand for Rara)
        if (h.dizzyTimer <= 0.0f) {
            float swingAng = (h.swingTimer > 0.0f) ? ((h.swingTimer / 0.22f - 0.5f) * 2.2f) : -0.35f;
            Vector2 hand{h.pos.x + 18.0f, h.pos.y - 12.0f};
            Vector2 tip{hand.x + std::cos(swingAng) * 24.0f, hand.y + std::sin(swingAng) * 24.0f};
            if (isTupi) {
                DrawLineEx(hand, tip, 6.5f, Palette::INK);
                DrawLineEx(hand, tip, 3.6f, Palette::WOOD_LIGHT);
                DrawCircleV(tip, 8.2f, Palette::INK);
                DrawCircleV(tip, 6.0f, {176, 188, 206, 255});
            } else {
                DrawLineEx(hand, tip, 6.5f, Palette::INK);
                DrawLineEx(hand, tip, 3.8f, {252, 138, 42, 255});
                DrawCircleV(tip, 6.5f, {82, 212, 86, 255});
            }
        } else {
            // Spinning dizzy stars overhead!
            for (int k = 0; k < 3; ++k) {
                float a = visualTime_ * 6.0f + k * (2.0f * PI / 3.0f);
                Vector2 st{h.pos.x + std::cos(a) * 18.0f, h.pos.y - 52.0f + std::sin(a) * 6.0f};
                UIHelper::DrawComicStarburst(st, 3.0f, 6.5f, 4, visualTime_ * 120.0f, Palette::UI_GOLD, Palette::INK);
            }
            UIHelper::DrawCenteredOutlinedText("PUSING!", static_cast<int>(h.pos.x),
                                               static_cast<int>(h.pos.y - 72.0f), 13, Palette::UI_AMBER, Palette::INK, 1);
        }

        // Compact HP bar above hero if damaged
        if (h.dizzyTimer <= 0.0f && h.hp < h.maxHp) {
            float hpPct = std::clamp(h.hp / std::max(1.0f, h.maxHp), 0.0f, 1.0f);
            Rectangle hpR{h.pos.x - 22.0f, h.pos.y - 66.0f, 44.0f, 6.5f};
            DrawRectangleRounded(hpR, 0.5f, 4, Palette::INK);
            DrawRectangleRounded({hpR.x + 1.0f, hpR.y + 1.0f, (hpR.width - 2.0f) * hpPct, hpR.height - 2.0f},
                                 0.5f, 4, (hpPct > 0.4f) ? Palette::UI_GREEN : Palette::UI_RED);
        }
    }
}

void ZombieScene::DrawSunOrbs() const {
    for (const auto& s : sim_.GetSunOrbs()) {
        float pulse = 1.0f + 0.10f * std::sin(visualTime_ * 8.0f + s.id);
        float alpha = (s.life < 2.2f) ? (0.45f + 0.55f * std::fabs(std::sin(visualTime_ * 14.0f))) : 1.0f;
        UIHelper::DrawComicStarburst(s.pos, 15.0f * pulse, 23.0f * pulse, 10, visualTime_ * 45.0f,
                                     ColorAlpha({255, 224, 66, 255}, alpha), ColorAlpha(Palette::INK, alpha));
        DrawCircleV(s.pos, 13.0f * pulse, ColorAlpha({255, 244, 152, 255}, alpha));
        DrawCircleV({s.pos.x - 3.5f, s.pos.y - 4.0f}, 4.0f, ColorAlpha(WHITE, 0.65f * alpha));
    }
}

void ZombieScene::DrawFloatingTexts() const {
    for (const auto& ft : floatingTexts_) {
        float a = std::clamp(ft.life / std::max(0.01f, ft.maxLife), 0.0f, 1.0f);
        UIHelper::DrawCenteredTextShadow(ft.text.c_str(), static_cast<int>(ft.pos.x), static_cast<int>(ft.pos.y),
                                         ft.fontSize, ColorAlpha(ft.color, a), ColorAlpha(BLACK, a * 0.7f));
    }
}

void ZombieScene::DrawHUD(const InputManager& input) const {
    // Top Wooden PvZ Seed-Bank Header Bar
    DrawRectangle(0, 0, SCREEN_WIDTH, 116, {64, 42, 26, 252});
    DrawLineEx({0.0f, 116.0f}, {static_cast<float>(SCREEN_WIDTH), 116.0f}, 3.5f, Palette::INK);

    // 1. Shared Co-op SUN Bank (Left)
    Rectangle sunBox{14.0f, 10.0f, 166.0f, 96.0f};
    UIHelper::DrawPanel(sunBox, {96, 62, 36, 255}, Palette::UI_GOLD, 0.16f, 2.8f);
    UIHelper::DrawComicStarburst({sunBox.x + 42.0f, sunBox.y + 48.0f}, 16.0f, 25.0f, 10, visualTime_ * 35.0f,
                                 Palette::UI_GOLD, Palette::INK);
    DrawCircleV({sunBox.x + 42.0f, sunBox.y + 48.0f}, 12.0f, {255, 244, 152, 255});
    UIHelper::DrawTextSmooth("MATAHARI", static_cast<int>(sunBox.x + 74.0f), static_cast<int>(sunBox.y + 18.0f), 12, {255, 232, 164, 255});
    char sunBuf[24];
    std::snprintf(sunBuf, sizeof(sunBuf), "%d", sim_.GetSun());
    UIHelper::DrawOutlinedText(sunBuf, static_cast<int>(sunBox.x + 76.0f), static_cast<int>(sunBox.y + 40.0f), 34, WHITE, Palette::INK, 2);

    // 2. 6 Classic PvZ Seed Packet Cards!
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    for (int i = 0; i < PLANT_COUNT; ++i) {
        Rectangle card = GetSeedCardRect(i);
        PlantType pt = static_cast<PlantType>(i);
        const auto& spec = GetPlantSpec(pt);
        bool p1Sel = (p1.selectedPlant == i);
        bool p2Sel = (p2.selectedPlant == i);
        bool affordable = (sim_.GetSun() >= spec.sunCost);

        Color border = (p1Sel && p2Sel) ? Palette::UI_GOLD
                     : (p1Sel ? Palette::TUPI_PRIMARY : (p2Sel ? Palette::RARA_PRIMARY : Color{138, 108, 76, 255}));
        Color bg = affordable ? Color{236, 224, 192, 255} : Color{154, 146, 132, 255};
        UIHelper::DrawPanel(card, bg, border, 0.14f, (p1Sel || p2Sel) ? 3.5f : 1.8f);

        DrawPlantArt(pt, {card.x + card.width * 0.5f, card.y + 44.0f}, 0.72f, visualTime_ * 2.0f + i, 1.0f);
        UIHelper::DrawCenteredText(spec.shortName, static_cast<int>(card.x + card.width * 0.5f),
                                   static_cast<int>(card.y + 6.0f), 11, Palette::INK);

        // Sun cost pill at bottom of card
        Rectangle costR{card.x + 16.0f, card.y + card.height - 23.0f, card.width - 32.0f, 18.0f};
        DrawRectangleRounded(costR, 0.4f, 4, affordable ? Color{76, 52, 32, 230} : Color{152, 42, 46, 230});
        char cBuf[16];
        std::snprintf(cBuf, sizeof(cBuf), "%d", spec.sunCost);
        UIHelper::DrawCenteredText(cBuf, static_cast<int>(costR.x + costR.width * 0.5f),
                                   static_cast<int>(costR.y + 2.0f), 13, Palette::UI_GOLD);

        // Cooldown recharge wipe (show min cooldown if both ready, or P1/P2 active cooldown)
        float cd = std::max(p1Sel ? p1.seedCooldowns[static_cast<size_t>(i)] : 0.0f,
                            p2Sel ? p2.seedCooldowns[static_cast<size_t>(i)] : 0.0f);
        if (cd > 0.05f) {
            float pct = std::clamp(cd / std::max(0.1f, spec.cooldown), 0.0f, 1.0f);
            DrawRectangleRounded({card.x + 2.0f, card.y + 2.0f, card.width - 4.0f, (card.height - 4.0f) * pct},
                                 0.14f, 4, ColorAlpha(BLACK, 0.55f));
        }

        // P1 & P2 badges on corners
        if (p1Sel) {
            DrawCircleV({card.x + 12.0f, card.y + 12.0f}, 9.5f, Palette::INK);
            DrawCircleV({card.x + 12.0f, card.y + 12.0f}, 7.8f, Palette::TUPI_PRIMARY);
            UIHelper::DrawCenteredText("1", static_cast<int>(card.x + 12.0f), static_cast<int>(card.y + 7.0f), 11, WHITE);
        }
        if (p2Sel) {
            DrawCircleV({card.x + card.width - 12.0f, card.y + 12.0f}, 9.5f, Palette::INK);
            DrawCircleV({card.x + card.width - 12.0f, card.y + 12.0f}, 7.8f, Palette::RARA_PRIMARY);
            UIHelper::DrawCenteredText("2", static_cast<int>(card.x + card.width - 12.0f), static_cast<int>(card.y + 7.0f), 11, WHITE);
        }
    }

    // 3. Classic PvZ 2-Flag OR Survival Endless Flag Progress Panel (Top-Right)
    bool endless = sim_.IsEndless();
    Rectangle progBox{896.0f, 10.0f, 370.0f, 96.0f};
    UIHelper::DrawPanel(progBox, Palette::UI_PANEL, endless ? Color{248, 128, 52, 255} : Palette::UI_GREEN, 0.16f, 2.2f);
    if (endless) {
        char eTitle[40];
        std::snprintf(eTitle, sizeof(eTitle), "ENDLESS - BENDERA %d", sim_.GetEndlessFlag());
        UIHelper::DrawOutlinedText(eTitle, static_cast<int>(progBox.x + 14.0f),
                                   static_cast<int>(progBox.y + 10.0f), 16, {255, 194, 82, 255}, Palette::INK, 1);
        int best = std::max(SaveManager::Get().stats.zombieEndlessBestFlag, sim_.GetFlagsSurvived());
        char bBuf[40];
        std::snprintf(bBuf, sizeof(bBuf), "KILL: %d | REKOR: B%d", sim_.GetTotalZombiesKilled(), best);
        UIHelper::DrawTextSmooth(bBuf, static_cast<int>(progBox.x + 208.0f), static_cast<int>(progBox.y + 12.0f), 12, Palette::UI_GOLD);
    } else {
        UIHelper::DrawOutlinedText("KEBUN ZOMBIE (CO-OP)", static_cast<int>(progBox.x + 14.0f),
                                   static_cast<int>(progBox.y + 10.0f), 16, Palette::UI_GOLD, Palette::INK, 1);
        char kBuf[32];
        std::snprintf(kBuf, sizeof(kBuf), "ZOMBIE KALAH: %d", sim_.GetTotalZombiesKilled());
        UIHelper::DrawTextSmooth(kBuf, static_cast<int>(progBox.x + 224.0f), static_cast<int>(progBox.y + 12.0f), 13, Palette::UI_GREEN);
    }

    // Flag Progress Bar (fills right -> left like classic PvZ!)
    Rectangle bar{progBox.x + 16.0f, progBox.y + 44.0f, progBox.width - 32.0f, 22.0f};
    float prog = sim_.GetWaveProgress();
    DrawRectangleRounded(bar, 0.45f, 6, {24, 34, 48, 240});
    if (prog > 0.01f) {
        float fillW = (bar.width - 4.0f) * prog;
        Color barCol = endless ? Color{248, 134, 54, 255} : Color{96, 224, 92, 255};
        DrawRectangleRounded({bar.x + bar.width - 2.0f - fillW, bar.y + 2.0f, fillW, bar.height - 4.0f},
                             0.42f, 6, barCol);
    }
    DrawRectangleRoundedLinesEx(bar, 0.45f, 6, 2.0f, Palette::UI_GOLD);

    // Red Flag marker(s) (CCW winding so flags render crisply!)
    auto drawFlag = [&](float fFrac) {
        float fx = bar.x + bar.width * (1.0f - fFrac);
        DrawLineEx({fx, bar.y - 8.0f}, {fx, bar.y + 12.0f}, 2.6f, WHITE);
        DrawTriangle({fx, bar.y - 8.0f}, {fx - 13.0f, bar.y - 3.0f}, {fx, bar.y + 2.0f}, Palette::UI_RED);
        DrawLineEx({fx, bar.y - 8.0f}, {fx - 13.0f, bar.y - 3.0f}, 1.4f, Palette::INK);
        DrawLineEx({fx - 13.0f, bar.y - 3.0f}, {fx, bar.y + 2.0f}, 1.4f, Palette::INK);
    };
    if (endless) {
        drawFlag(0.96f);
    } else {
        drawFlag(0.48f);
        drawFlag(0.96f);
    }
    // Mini Zombie head marker sliding along bar
    float zx = bar.x + bar.width - (bar.width * prog);
    DrawCircleV({zx, bar.y + bar.height * 0.5f}, 9.5f, Palette::INK);
    DrawCircleV({zx, bar.y + bar.height * 0.5f}, 7.6f, {148, 192, 126, 255});

    if (endless) {
        char subBuf[64];
        if (sim_.IsInEndlessBreather()) {
            std::snprintf(subBuf, sizeof(subBuf), "Istirahat %.1fs - Siapkan Tanaman untuk Bendera %d!",
                          sim_.GetEndlessBreatherTimer(), sim_.GetEndlessFlag());
        } else {
            std::snprintf(subBuf, sizeof(subBuf), "Bertahan %d Bendera | +100 Sun tiap Bendera selesai!",
                          sim_.GetFlagsSurvived());
        }
        UIHelper::DrawCenteredText(subBuf, static_cast<int>(progBox.x + progBox.width * 0.5f),
                                   static_cast<int>(progBox.y + 73.0f), 12,
                                   sim_.IsInEndlessBreather() ? Palette::UI_GREEN : Palette::UI_GOLD);
    } else {
        UIHelper::DrawCenteredText("Tahan 2 Gelombang Bendera untuk Menang!",
                                   static_cast<int>(progBox.x + progBox.width * 0.5f),
                                   static_cast<int>(progBox.y + 73.0f), 12, Palette::UI_MUTED);
    }

    // Bottom Controls Strip
    DrawRectangle(0, SCREEN_HEIGHT - 58, SCREEN_WIDTH, 58, {22, 30, 42, 248});
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? "P1 TUPI [GP0]: Gerak | LB/RB: Pilih Bibit | A: Tanam | X: Hantam Sekop!"
        : "P1 TUPI [KB]: WASD Gerak | Q/E (1-6): Bibit | F: Tanam | G: Hantam Sekop!";
    std::string h2 = s2.gamepadConnected
        ? "P2 RARA [GP1]: Gerak | LB/RB: Pilih Bibit | A: Tanam | X: Lempar Wortel!"
        : "P2 RARA [KB]: Panah Gerak | U/O: Bibit | K: Tanam | L: Lempar Wortel!";
    UIHelper::DrawTextSmooth(h1.c_str(), 20, SCREEN_HEIGHT - 48, 13, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 13);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 20 - w2, SCREEN_HEIGHT - 48, 13, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Jalan dekat Matahari (atau Klik Mouse) untuk panen Sun!  |  5 Mesin Pemotong Rumput siap siaga  |  Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 22, 13, Palette::UI_GOLD);
}

void ZombieScene::DrawEndOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.72f));

    bool isWin = (sim_.GetPhase() == MatchPhase::Victory);
    bool isEndless = sim_.IsEndless();
    Rectangle modal{SCREEN_WIDTH * 0.5f - 340.0f, 84.0f, 680.0f, 552.0f};
    Color borderCol = isWin ? Palette::UI_GOLD : (isEndless ? Color{248, 134, 54, 255} : Palette::UI_RED);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, borderCol, 0.08f, 3.2f);

    if (isWin) {
        UIHelper::DrawCenteredOutlinedText("KEBUN SELAMAT! KEMENANGAN!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 31, Palette::UI_GOLD, Palette::INK, 3);
        UIHelper::DrawCenteredText("Rumah Tupi & Rara selamat! Mau lanjut pertahankan kebun di Mode Endless?",
                                   SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_GREEN);
    } else if (isEndless) {
        UIHelper::DrawCenteredOutlinedText("SURVIVAL ENDLESS BERAKHIR!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 31, {255, 174, 72, 255}, Palette::INK, 3);
        char eSub[96];
        std::snprintf(eSub, sizeof(eSub), "Hebat! Bertahan %d Bendera (Tumbang di Bendera %d)  |  Rekor Terbaik: %d Bendera",
                      sim_.GetFlagsSurvived(), sim_.GetEndlessFlag(),
                      std::max(SaveManager::Get().stats.zombieEndlessBestFlag, sim_.GetFlagsSurvived()));
        UIHelper::DrawCenteredText(eSub, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_GOLD);
    } else {
        UIHelper::DrawCenteredOutlinedText("ZOMBIE MASUK KE RUMAH!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 22.0f), 31, Palette::UI_RED, Palette::INK, 3);
        UIHelper::DrawCenteredText("Tanam lebih banyak Bunga Matahari & Kacang Dinding, lalu bantu pukul zombie!",
                                   SCREEN_WIDTH / 2, static_cast<int>(modal.y + 62.0f), 15, Palette::UI_TEXT);
    }

    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {SCREEN_WIDTH * 0.5f - 110.0f, modal.y + 138.0f}, 34.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH * 0.5f + 110.0f, modal.y + 138.0f}, 34.0f);

    Rectangle statBox{modal.x + 42.0f, modal.y + 190.0f, modal.width - 84.0f, 88.0f};
    UIHelper::DrawPanel(statBox, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.16f, 1.8f);
    char s1[96], s2[96];
    std::snprintf(s1, sizeof(s1), "Zombie Kalah: %d   |   Tanaman Ditanam: %d   |   Sun Dipanen: %d",
                  sim_.GetTotalZombiesKilled(), sim_.GetTotalPlantsPlanted(), sim_.GetTotalSunCollected());
    std::snprintf(s2, sizeof(s2), "Tupi: %d Tanam / %d Kill   |   Rara: %d Tanam / %d Kill",
                  sim_.GetHero(PlayerId::Tupi).plantsPlanted, sim_.GetHero(PlayerId::Tupi).zombieKills,
                  sim_.GetHero(PlayerId::Rara).plantsPlanted, sim_.GetHero(PlayerId::Rara).zombieKills);
    UIHelper::DrawCenteredText(s1, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 18.0f), 15, WHITE);
    UIHelper::DrawCenteredText(s2, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 48.0f), 15, Palette::UI_GOLD);

    const char* winOpts[3]  = {"LANJUT SURVIVAL ENDLESS! (Bendera 3+)", "MAIN KLASIK LAGI", "KEMBALI KE PLAYGROUND"};
    const char* loseOpts[3] = {isEndless ? "MAIN ENDLESS LAGI" : "COBA LAGI", "PILIH MODE LAIN", "KEMBALI KE PLAYGROUND"};
    const Color winCols[3]  = {{248, 124, 52, 255}, Palette::UI_GREEN, Palette::TUPI_PRIMARY};
    const Color loseCols[3] = {Palette::UI_GREEN, Palette::UI_GOLD, Palette::TUPI_PRIMARY};

    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 110.0f, 386.0f + i * 62.0f, modal.width - 220.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, isWin ? winOpts[i] : loseOpts[i],
                                 endSelection_ == i, isWin ? winCols[i] : loseCols[i], visualTime_);
    }
}

} // namespace trp
