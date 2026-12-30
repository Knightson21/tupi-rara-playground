#include "scenes/BentengScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace trp {

using namespace benteng;

namespace {

constexpr Rectangle BACK_HUB_BTN{20.0f, 16.0f, 152.0f, 40.0f};

Rectangle GetPlayerPanelRect(int playerIndex) {
    return (playerIndex == 0)
        ? Rectangle{28.0f, 76.0f, 598.0f, 594.0f}
        : Rectangle{654.0f, 76.0f, 598.0f, 594.0f};
}

Rectangle GetWeaponSelectCardRect(int playerIndex, int weaponIdx) {
    Rectangle panel = GetPlayerPanelRect(playerIndex);
    int col = weaponIdx % 3;
    int row = weaponIdx / 3;
    const float cardW = 182.0f;
    const float cardH = 152.0f;
    const float gapX = 14.0f;
    const float gapY = 12.0f;
    float x = panel.x + 12.0f + col * (cardW + gapX);
    float y = panel.y + 174.0f + row * (cardH + gapY);
    return {x, y, cardW, cardH};
}

Rectangle GetWeaponSelectReadyRect(int playerIndex) {
    Rectangle panel = GetPlayerPanelRect(playerIndex);
    return {panel.x + 12.0f, panel.y + 506.0f, panel.width - 24.0f, 52.0f};
}

Rectangle GetShopOfferCardRect(int playerIndex, int offerIdx) {
    Rectangle panel = GetPlayerPanelRect(playerIndex);
    int col = offerIdx % 2;
    int row = offerIdx / 2;
    const float cardW = 280.0f;
    const float cardH = 166.0f;
    const float gapX = 14.0f;
    const float gapY = 12.0f;
    float x = panel.x + 12.0f + col * (cardW + gapX);
    float y = panel.y + 158.0f + row * (cardH + gapY);
    return {x, y, cardW, cardH};
}

Rectangle GetShopRerollRect(int playerIndex) {
    Rectangle panel = GetPlayerPanelRect(playerIndex);
    return {panel.x + 12.0f, panel.y + 514.0f, 236.0f, 50.0f};
}

Rectangle GetShopReadyRect(int playerIndex) {
    Rectangle panel = GetPlayerPanelRect(playerIndex);
    return {panel.x + 260.0f, panel.y + 514.0f, 326.0f, 50.0f};
}

bool WouldTriggerMerge(const HeroState& hero, WeaponType type, int tier) {
    if (tier >= MAX_WEAPON_TIER) return false;
    for (const auto& w : hero.weapons) {
        if (w.type == type && w.tier == tier) return true;
    }
    return false;
}

} // namespace

BentengScene::BentengScene() {
    Reset();
}

void BentengScene::OnEnter(SceneManager& manager) {
    (void)manager;
    Reset();
}

void BentengScene::Reset() {
    sim_.ResetToWeaponSelect(0);
    particles_.Clear();
    floatingTexts_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    bossSlowMoTimer_ = 0.0f;
    confettiTimer_ = 0.0f;
    menuInputGuard_ = 0.22f;
    endInputGuard_ = 0.45f;
    waveBannerTimer_ = 0.0f;
    waveBannerTitle_.clear();
    waveBannerSub_.clear();
    resultRecorded_ = false;
    lastStarsEarned_ = 0;
    prevPhase_ = MatchPhase::WeaponSelect;
    endSelection_ = 0;
}

void BentengScene::QuickStartWave(int wave) {
    sim_.Reset(777, WeaponType::Slingshot, WeaponType::StarSMG);
    auto& p1 = sim_.GetHeroMutable(PlayerId::Tupi);
    auto& p2 = sim_.GetHeroMutable(PlayerId::Rara);
    // Give both heroes a vivid multi-weapon Brotato loadout for showcase/QA
    sim_.AddOrMergeWeapon(p1, WeaponType::Slingshot, 1); // Merges to Tier II!
    sim_.AddOrMergeWeapon(p1, WeaponType::WoodSword, 1);
    sim_.AddOrMergeWeapon(p1, WeaponType::ZapWand, 1);
    p1.materials = 34;

    sim_.AddOrMergeWeapon(p2, WeaponType::StarSMG, 1); // Merges to Tier II!
    sim_.AddOrMergeWeapon(p2, WeaponType::BubbleShotgun, 1);
    sim_.AddOrMergeWeapon(p2, WeaponType::FortHammer, 1);
    p2.materials = 29;

    sim_.JumpToWave(wave);
    // Position Tupi & Rara within Buddy Link range & showcase Kombo Berdua ready!
    p1.pos = {FORTRESS_POS.x - 94.0f, FORTRESS_POS.y + 42.0f};
    p2.pos = {FORTRESS_POS.x + 94.0f, FORTRESS_POS.y + 42.0f};
    sim_.SetBuddyComboMeter(wave >= TARGET_WAVES ? BUDDY_COMBO_MAX : 72.0f);

    // Spawn extra enemies around arena so live combat looks immediately lively
    sim_.SpawnEnemyDirect(EnemyType::Swarm, {300.0f, 260.0f});
    sim_.SpawnEnemyDirect(EnemyType::Raider, {960.0f, 250.0f});
    sim_.SpawnEnemyDirect(EnemyType::Spitter, {260.0f, 480.0f});
    sim_.SpawnEnemyDirect(EnemyType::Spitter, {1010.0f, 470.0f});
    sim_.SpawnEnemyDirect(EnemyType::Brute, {450.0f, 540.0f});
    sim_.SpawnMaterialGemDirect({520.0f, 420.0f}, 3);
    sim_.SpawnMaterialGemDirect({760.0f, 410.0f}, 4);

    prevPhase_ = MatchPhase::Playing;
    menuInputGuard_ = 0.0f;
    waveBannerTimer_ = 2.4f;
    if (wave == TARGET_WAVES) {
        waveBannerTitle_ = "WAVE 6 - BOS RAJA KEPUNG!";
        waveBannerSub_ = "Kalahkan Boss & gunakan KOMBO BERDUA (G/L)!";
        waveBannerColor_ = Palette::UI_RED;
    } else {
        waveBannerTitle_ = "WAVE " + std::to_string(wave) + " / " + std::to_string(TARGET_WAVES);
        waveBannerSub_ = "Pertahankan Benteng Tupi & Rara!";
        waveBannerColor_ = Palette::UI_GOLD;
    }
}

void BentengScene::QuickOpenShop() {
    sim_.Reset(888, WeaponType::Slingshot, WeaponType::WoodSword);
    auto& p1 = sim_.GetHeroMutable(PlayerId::Tupi);
    auto& p2 = sim_.GetHeroMutable(PlayerId::Rara);
    sim_.AddOrMergeWeapon(p1, WeaponType::ZapWand, 1);
    sim_.AddOrMergeWeapon(p2, WeaponType::FortHammer, 1);
    p1.materials = 46;
    p2.materials = 42;
    // Fast-forward Wave 1 timer to trigger authentic Shop phase
    sim_.SetAutoSpawnEnabled(false);
    sim_.SetWaveTimeRemaining(0.01f);
    sim_.Update(0.05f, {}, {});
    // Guarantee at least one matching weapon offer on P1 to demonstrate GABUNG TIER badge
    p1.shopOffers[0].kind = ShopOfferKind::Weapon;
    p1.shopOffers[0].weaponType = WeaponType::Slingshot;
    p1.shopOffers[0].weaponTier = 1;
    p1.shopOffers[0].title = GetWeaponProfile(WeaponType::Slingshot).name;
    p1.shopOffers[0].desc = GetWeaponProfile(WeaponType::Slingshot).desc;
    p1.shopOffers[0].cost = 16;
    p1.shopOffers[0].accentColor = GetTierColor(1);

    prevPhase_ = MatchPhase::Shop;
    menuInputGuard_ = 0.0f;
}

void BentengScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;

    if (shakeTimer_ > 0.0f) {
        shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    }
    if (waveBannerTimer_ > 0.0f) {
        waveBannerTimer_ = std::max(0.0f, waveBannerTimer_ - dt);
    }
    float simDt = dt;
    if (bossSlowMoTimer_ > 0.0f) {
        bossSlowMoTimer_ = std::max(0.0f, bossSlowMoTimer_ - dt);
        simDt = dt * 0.28f;
    }

    // Detect phase transitions for input guards, banners & audio
    if (sim_.GetPhase() != prevPhase_) {
        MatchPhase now = sim_.GetPhase();
        if (now == MatchPhase::Playing) {
            int w = sim_.GetCurrentWave();
            if (w == TARGET_WAVES && !sim_.IsEndlessMode()) {
                waveBannerTitle_ = "WAVE 6 - BOS RAJA KEPUNG!";
                waveBannerSub_ = "Kalahkan Boss atau bertahan hingga waktu habis!";
                waveBannerColor_ = Palette::UI_RED;
                AudioManager::PlaySfx(SfxType::FightBell);
            } else if (sim_.IsEndlessMode()) {
                waveBannerTitle_ = "ENDLESS WAVE " + std::to_string(w) + "!";
                waveBannerSub_ = (w % 3 == 0) ? "BOS RAJA KEPUNG KEMBALI!" : "Uji batas ketahanan Benteng!";
                waveBannerColor_ = {196, 118, 255, 255};
                AudioManager::PlaySfx(SfxType::AttractionEnter);
            } else {
                waveBannerTitle_ = "WAVE " + std::to_string(w) + " / " + std::to_string(TARGET_WAVES);
                waveBannerSub_ = (w == 3) ? "Waspada! Musuh Penembak Spitter muncul!" : "Auto-Attack aktif! Dekat rekan = Ikatan Sahabat!";
                waveBannerColor_ = Palette::UI_GOLD;
                AudioManager::PlaySfx(SfxType::AttractionEnter);
            }
            waveBannerTimer_ = 2.6f;
        } else if (now == MatchPhase::Shop) {
            menuInputGuard_ = 0.30f;
            AudioManager::PlaySfx(SfxType::LevelClear);
        } else if (now == MatchPhase::Victory || now == MatchPhase::Defeat) {
            endInputGuard_ = 0.45f;
            endSelection_ = 0;
        }
        prevPhase_ = now;
    }

    // Update particles & floating texts during Playing, Victory, Defeat
    if (sim_.GetPhase() != MatchPhase::Shop) {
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
                lastStarsEarned_ = manager.GetLastStarsEarned();
                AudioManager::PlaySfx(SfxType::MatchVictory);
            } else {
                lastStarsEarned_ = 0;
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

    bool blockMenuConfirm = false;
    if ((sim_.GetPhase() == MatchPhase::WeaponSelect || sim_.GetPhase() == MatchPhase::Shop) && menuInputGuard_ > 0.0f) {
        menuInputGuard_ = std::max(0.0f, menuInputGuard_ - dt);
        blockMenuConfirm = true;
    }

    if (sim_.GetPhase() == MatchPhase::WeaponSelect) {
        // Esc / Cancel when neither player is ready returns to Playground Hub
        if (!blockMenuConfirm && (IsKeyPressed(KEY_ESCAPE) || input.IsMouseClicked(BACK_HUB_BTN))) {
            AudioManager::PlaySfx(SfxType::UiBack);
            manager.RequestSceneChange(SceneType::Hub);
            return;
        }
        // Enter quick-starts immediately with currently selected weapons!
        if (!blockMenuConfirm && IsKeyPressed(KEY_ENTER)) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
            sim_.StartWaveFromSelectedWeapons();
            return;
        }
        if (!blockMenuConfirm) {
            UpdateWeaponSelectMouse(input, manager);
            if (sim_.GetPhase() != MatchPhase::WeaponSelect) return;
        }
    } else if (sim_.GetPhase() == MatchPhase::Shop) {
        if (!blockMenuConfirm) {
            UpdateShopMouse(input);
            if (sim_.GetPhase() != MatchPhase::Shop) return;
        }
    }

    // Track previous cursors to play crisp UI move SFX
    int prevW0 = sim_.GetHero(PlayerId::Tupi).weaponSelectCursor;
    int prevW1 = sim_.GetHero(PlayerId::Rara).weaponSelectCursor;
    bool prevWR0 = sim_.GetHero(PlayerId::Tupi).weaponSelectReady;
    bool prevWR1 = sim_.GetHero(PlayerId::Rara).weaponSelectReady;
    int prevS0 = sim_.GetHero(PlayerId::Tupi).shopCursor;
    int prevS1 = sim_.GetHero(PlayerId::Rara).shopCursor;
    bool prevSR0 = sim_.GetHero(PlayerId::Tupi).shopReady;
    bool prevSR1 = sim_.GetHero(PlayerId::Rara).shopReady;

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        HeroCommand cmd;
        cmd.move = s.move;
        cmd.dashPressed = s.action1Pressed;
        cmd.repairHeld = s.action2Down;
        cmd.comboPressed = s.action2Pressed;
        cmd.leftPressed = s.leftPressed;
        cmd.rightPressed = s.rightPressed;
        cmd.upPressed = s.upPressed;
        cmd.downPressed = s.downPressed;
        cmd.confirmPressed = blockMenuConfirm ? false : s.action1Pressed;
        cmd.cancelPressed = blockMenuConfirm ? false : (s.action2Pressed || s.cancelPressed);
        return cmd;
    };

    MatchPhase phaseBefore = sim_.GetPhase();
    sim_.Update(simDt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));

    if (phaseBefore == MatchPhase::WeaponSelect) {
        if (sim_.GetHero(PlayerId::Tupi).weaponSelectCursor != prevW0 ||
            sim_.GetHero(PlayerId::Rara).weaponSelectCursor != prevW1) {
            AudioManager::PlaySfx(SfxType::UiMove);
        }
        if (sim_.GetHero(PlayerId::Tupi).weaponSelectReady != prevWR0 ||
            sim_.GetHero(PlayerId::Rara).weaponSelectReady != prevWR1) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
        }
    } else if (phaseBefore == MatchPhase::Shop) {
        if (sim_.GetHero(PlayerId::Tupi).shopCursor != prevS0 ||
            sim_.GetHero(PlayerId::Rara).shopCursor != prevS1) {
            AudioManager::PlaySfx(SfxType::UiMove);
        }
        if (sim_.GetHero(PlayerId::Tupi).shopReady != prevSR0 ||
            sim_.GetHero(PlayerId::Rara).shopReady != prevSR1) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
        }
    }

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

void BentengScene::UpdateWeaponSelectMouse(const InputManager& input, SceneManager& manager) {
    (void)manager;
    for (int p = 0; p < PLAYER_COUNT; ++p) {
        PlayerId pid = static_cast<PlayerId>(p);
        auto& h = sim_.GetHeroMutable(pid);

        for (int w = 0; w < WEAPON_COUNT; ++w) {
            Rectangle card = GetWeaponSelectCardRect(p, w);
            if (!h.weaponSelectReady && input.IsMouseMoved() && input.IsMouseHovered(card)) {
                if (h.weaponSelectCursor != w) {
                    h.weaponSelectCursor = w;
                    AudioManager::PlaySfx(SfxType::UiMove);
                }
            }
            if (input.IsMouseClicked(card)) {
                h.weaponSelectCursor = w;
                h.weaponSelectReady = false;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }

        Rectangle readyBtn = GetWeaponSelectReadyRect(p);
        if (input.IsMouseClicked(readyBtn)) {
            h.weaponSelectReady = !h.weaponSelectReady;
            AudioManager::PlaySfx(h.weaponSelectReady ? SfxType::UiConfirm : SfxType::UiBack);
            if (sim_.GetHero(PlayerId::Tupi).weaponSelectReady &&
                sim_.GetHero(PlayerId::Rara).weaponSelectReady) {
                sim_.StartWaveFromSelectedWeapons();
                return;
            }
        }
    }
}

void BentengScene::UpdateShopMouse(const InputManager& input) {
    for (int p = 0; p < PLAYER_COUNT; ++p) {
        PlayerId pid = static_cast<PlayerId>(p);
        auto& h = sim_.GetHeroMutable(pid);

        for (int i = 0; i < SHOP_OFFER_COUNT; ++i) {
            Rectangle card = GetShopOfferCardRect(p, i);
            if (!h.shopReady && input.IsMouseMoved() && input.IsMouseHovered(card)) {
                if (h.shopCursor != i) {
                    h.shopCursor = i;
                    AudioManager::PlaySfx(SfxType::UiMove);
                }
            }
            if (!h.shopReady && input.IsMouseClicked(card)) {
                h.shopCursor = i;
                if (!sim_.BuyShopOffer(pid, i)) {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                } else {
                    ProcessSimEvents();
                }
            }
        }

        Rectangle rerollBtn = GetShopRerollRect(p);
        if (!h.shopReady && input.IsMouseMoved() && input.IsMouseHovered(rerollBtn)) {
            if (h.shopCursor != 4) {
                h.shopCursor = 4;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
        if (!h.shopReady && input.IsMouseClicked(rerollBtn)) {
            h.shopCursor = 4;
            if (!sim_.RerollShop(pid)) {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
            } else {
                ProcessSimEvents();
            }
        }

        Rectangle readyBtn = GetShopReadyRect(p);
        if (!h.shopReady && input.IsMouseMoved() && input.IsMouseHovered(readyBtn)) {
            if (h.shopCursor != 5) {
                h.shopCursor = 5;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
        if (input.IsMouseClicked(readyBtn)) {
            h.shopCursor = 5;
            bool nextReady = !h.shopReady;
            AudioManager::PlaySfx(nextReady ? SfxType::UiConfirm : SfxType::UiBack);
            sim_.SetShopReady(pid, nextReady);
            if (sim_.GetPhase() != MatchPhase::Shop) return;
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

            case SimEventType::MeleeSwung:
                particles_.EmitBurst(ev.pos, actorCol, 5, 40.0f, 120.0f, 2.5f, 4.5f, 0.20f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                break;

            case SimEventType::EnemyHit:
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 4, 40.0f, 110.0f, 2.0f, 4.0f, 0.22f, ParticleShape::Circle);
                AudioManager::PlaySfx(SfxType::EnemyHit);
                break;

            case SimEventType::EnemyCrit: {
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 9, 55.0f, 165.0f, 3.0f, 6.0f, 0.30f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 24.0f};
                ft.text = "CRIT " + std::to_string(ev.value) + "!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 18;
                ft.maxLife = 0.65f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::EnemyKilled: {
                Color col = (ev.enemyType == EnemyType::Swarm) ? Color{102, 224, 118, 255}
                          : (ev.enemyType == EnemyType::Raider ? Color{242, 92, 108, 255}
                          : (ev.enemyType == EnemyType::Spitter ? Color{220, 74, 232, 255}
                          : (ev.enemyType == EnemyType::Boss ? Palette::UI_GOLD
                                                              : Color{154, 118, 238, 255})));
                int cnt = (ev.enemyType == EnemyType::Boss) ? 40 : (ev.enemyType == EnemyType::Brute ? 18 : 10);
                particles_.EmitBurst(ev.pos, col, cnt, 45.0f, 220.0f, 3.0f, 7.5f, 0.55f, ParticleShape::Circle);
                if (ev.enemyType == EnemyType::Boss) {
                    particles_.EmitRing(ev.pos, Palette::UI_GOLD, 20.0f, 195.0f, 0.75f);
                    particles_.EmitRing(ev.pos, Palette::RARA_PRIMARY, 14.0f, 145.0f, 0.55f);
                    shakeTimer_ = 0.42f;
                    shakeIntensity_ = 11.0f;
                    bossSlowMoTimer_ = 0.85f;
                    AudioManager::PlaySfx(SfxType::MatchVictory);
                } else {
                    AudioManager::PlaySfx(SfxType::EnemyPop);
                }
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
                particles_.EmitBurst(ev.pos, Palette::UI_GREEN, 24, 60.0f, 220.0f, 4.0f, 8.5f, 0.65f, ParticleShape::Star);
                particles_.EmitRing(ev.pos, Palette::UI_GREEN, 12.0f, 130.0f, 0.50f);
                AudioManager::PlaySfx(SfxType::ReviveChime);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 44.0f};
                ft.text = "BANGKIT! (+35 KOMBO)";
                ft.color = Palette::UI_GREEN;
                ft.fontSize = 20;
                ft.maxLife = 1.1f;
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

            case SimEventType::MaterialCollected:
                particles_.EmitBurst(ev.pos, {82, 242, 136, 255}, 4, 30.0f, 95.0f, 2.5f, 4.5f, 0.25f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::GemCollect);
                break;

            case SimEventType::LevelUp: {
                particles_.EmitRing(FORTRESS_POS, Palette::UI_GOLD, 20.0f, 140.0f, 0.6f);
                particles_.EmitBurst(FORTRESS_POS, Palette::UI_GOLD, 26, 70.0f, 240.0f, 4.0f, 8.0f, 0.7f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelUp);
                FloatingText ft;
                ft.pos = {FORTRESS_POS.x, FORTRESS_POS.y - 74.0f};
                ft.text = "TIM LEVEL UP! (+8% DMG & +10 HP)";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 20;
                ft.maxLife = 1.4f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::WaveCleared:
                particles_.EmitRing(FORTRESS_POS, Palette::UI_GREEN, 20.0f, 200.0f, 0.7f);
                break;

            case SimEventType::BossSpawned:
                particles_.EmitRing(ev.pos, Palette::UI_RED, 20.0f, 160.0f, 0.7f);
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 7.0f;
                break;

            case SimEventType::ItemPurchased:
                AudioManager::PlaySfx(SfxType::UiConfirm);
                break;

            case SimEventType::WeaponMerged:
                AudioManager::PlaySfx(SfxType::LevelUp);
                break;

            case SimEventType::BuddyComboTriggered: {
                particles_.EmitRing(ev.pos, Palette::UI_GOLD, 24.0f, BUDDY_NOVA_RADIUS, 0.65f);
                particles_.EmitRing(ev.pos, Palette::RARA_PRIMARY, 18.0f, BUDDY_NOVA_RADIUS * 0.78f, 0.50f);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 34, 80.0f, 320.0f, 4.5f, 9.5f, 0.75f, ParticleShape::Star);
                particles_.EmitBurst(ev.pos, Palette::TUPI_PRIMARY, 20, 70.0f, 260.0f, 4.0f, 8.0f, 0.65f, ParticleShape::Star);
                AudioManager::PlaySfx(SfxType::LevelUp);
                shakeTimer_ = 0.36f;
                shakeIntensity_ = 9.5f;
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 46.0f};
                ft.text = "KOMBO BERDUA! NOVA SAHABAT!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 24;
                ft.maxLife = 1.45f;
                ft.life = ft.maxLife;
                floatingTexts_.push_back(ft);
                break;
            }
        }
    }
}

void BentengScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    bool isVictory = (sim_.GetPhase() == MatchPhase::Victory);
    int optCount = isVictory ? 3 : 2;
    int prev = endSelection_;

    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + optCount - 1) % optCount;
    } else if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % optCount;
    }

    Rectangle modal = isVictory
        ? Rectangle{SCREEN_WIDTH * 0.5f - 350.0f, 82.0f, 700.0f, 556.0f}
        : Rectangle{SCREEN_WIDTH * 0.5f - 340.0f, 108.0f, 680.0f, 504.0f};
    float btnStartY = isVictory ? 392.0f : 424.0f;
    float btnStep = isVictory ? 62.0f : 68.0f;
    float btnH = isVictory ? 50.0f : 52.0f;

    bool clicked = false;
    for (int i = 0; i < optCount; ++i) {
        Rectangle btn{modal.x + 110.0f, btnStartY + i * btnStep, modal.width - 220.0f, btnH};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (isVictory) {
            if (endSelection_ == 0) {
                resultRecorded_ = false;
                sim_.ContinueEndlessMode();
            } else if (endSelection_ == 1) {
                Reset();
            } else {
                manager.RequestSceneChange(SceneType::Hub);
            }
        } else {
            if (endSelection_ == 0) {
                Reset();
            } else {
                manager.RequestSceneChange(SceneType::Hub);
            }
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void BentengScene::Draw(const InputManager& input) const {
    ClearBackground({24, 34, 44, 255});

    Vector2 shakeOffset{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f && sim_.GetPhase() == MatchPhase::Playing) {
        float mag = shakeIntensity_ * (shakeTimer_ / 0.25f);
        shakeOffset.x = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
        shakeOffset.y = static_cast<float>(GetRandomValue(-100, 100)) / 100.0f * mag;
    }

    rlPushMatrix();
    rlTranslatef(shakeOffset.x, shakeOffset.y, 0.0f);
    DrawArena();
    DrawMaterialGems();
    DrawFortress();
    DrawEnemies();
    DrawMeleeSlashes();
    DrawProjectiles();
    DrawHeroes();
    particles_.Draw();
    DrawFloatingTexts();
    rlPopMatrix();

    if (sim_.GetPhase() == MatchPhase::Playing ||
        sim_.GetPhase() == MatchPhase::Victory ||
        sim_.GetPhase() == MatchPhase::Defeat) {
        DrawHUD(input);
        if (sim_.GetPhase() == MatchPhase::Playing) {
            DrawBossBar();
            DrawWaveBanner();
        }
    }

    if (sim_.GetPhase() == MatchPhase::WeaponSelect) {
        DrawWeaponSelectOverlay(input);
    } else if (sim_.GetPhase() == MatchPhase::Shop) {
        DrawShopOverlay(input);
    } else if (sim_.GetPhase() == MatchPhase::Victory || sim_.GetPhase() == MatchPhase::Defeat) {
        DrawEndOverlay(input);
    }
}

void BentengScene::DrawArena() const {
    Rectangle arena{ARENA_LEFT, ARENA_TOP, ARENA_RIGHT - ARENA_LEFT, ARENA_BOTTOM - ARENA_TOP};

    // 1. Hand-painted 2.5D storybook castle meadow gradient + soft organic moss patches
    DrawRectangleGradientV(static_cast<int>(arena.x), static_cast<int>(arena.y),
                           static_cast<int>(arena.width), static_cast<int>(arena.height),
                           {68, 122, 76, 255}, {52, 102, 64, 255});

    constexpr int tile = 64;
    for (int y = static_cast<int>(ARENA_TOP); y < static_cast<int>(ARENA_BOTTOM); y += tile) {
        for (int x = static_cast<int>(ARENA_LEFT); x < static_cast<int>(ARENA_RIGHT); x += tile) {
            int tx = x / tile;
            int ty = y / tile;
            if ((tx + ty) % 2 == 0) {
                int w = std::min(tile, static_cast<int>(ARENA_RIGHT) - x);
                int h = std::min(tile, static_cast<int>(ARENA_BOTTOM) - y);
                DrawRectangle(x, y, w, h, ColorAlpha({84, 144, 88, 255}, 0.36f));
            }
            // Subtle grass blades & pebble accents in courtyard meadow
            if (((tx * 13 + ty * 7) % 5) == 0 && x > ARENA_LEFT + 40 && x < ARENA_RIGHT - 40) {
                float gx = static_cast<float>(x + 22);
                float gy = static_cast<float>(y + 34);
                float sway = std::sin(visualTime_ * 2.2f + gx * 0.04f) * 1.8f;
                DrawLineEx({gx, gy}, {gx - 4.0f + sway, gy - 8.0f}, 2.0f, ColorAlpha({126, 198, 104, 255}, 0.45f));
                DrawLineEx({gx, gy}, {gx + 3.5f + sway, gy - 7.0f}, 2.0f, ColorAlpha({104, 174, 88, 255}, 0.45f));
            }
        }
    }

    // 2. Cardinal Hand-Painted Castle Cobblestone Roads with Curbstone Borders!
    Color roadBorder = {92, 88, 80, 210};
    Color roadFill   = {148, 142, 128, 185};
    Color flagLight  = {174, 168, 152, 140};
    // Vertical stone causeway
    DrawRectangle(static_cast<int>(FORTRESS_POS.x - 35), static_cast<int>(ARENA_TOP), 70, static_cast<int>(arena.height), roadBorder);
    DrawRectangle(static_cast<int>(FORTRESS_POS.x - 30), static_cast<int>(ARENA_TOP), 60, static_cast<int>(arena.height), roadFill);
    // Horizontal stone causeway
    DrawRectangle(static_cast<int>(ARENA_LEFT), static_cast<int>(FORTRESS_POS.y - 35), static_cast<int>(arena.width), 70, roadBorder);
    DrawRectangle(static_cast<int>(ARENA_LEFT), static_cast<int>(FORTRESS_POS.y - 30), static_cast<int>(arena.width), 60, roadFill);
    // Individual flagstone slabs along cardinal causeways
    for (int y = static_cast<int>(ARENA_TOP) + 12; y < static_cast<int>(ARENA_BOTTOM) - 12; y += 34) {
        if (std::fabs(static_cast<float>(y) - FORTRESS_POS.y) < REPAIR_RADIUS - 8.0f) continue;
        DrawRectangleRounded({FORTRESS_POS.x - 24.0f, static_cast<float>(y), 21.0f, 24.0f}, 0.22f, 4, flagLight);
        DrawRectangleRounded({FORTRESS_POS.x + 3.0f, static_cast<float>(y + 8), 21.0f, 22.0f}, 0.22f, 4, flagLight);
    }
    for (int x = static_cast<int>(ARENA_LEFT) + 16; x < static_cast<int>(ARENA_RIGHT) - 16; x += 38) {
        if (std::fabs(static_cast<float>(x) - FORTRESS_POS.x) < REPAIR_RADIUS - 8.0f) continue;
        DrawRectangleRounded({static_cast<float>(x), FORTRESS_POS.y - 24.0f, 28.0f, 20.0f}, 0.22f, 4, flagLight);
        DrawRectangleRounded({static_cast<float>(x + 10), FORTRESS_POS.y + 3.0f, 26.0f, 20.0f}, 0.22f, 4, flagLight);
    }

    // 3. Central Stone Courtyard Circle & Glowing Carved Protective Rune Circle!
    DrawCircleV({FORTRESS_POS.x + 3.0f, FORTRESS_POS.y + 5.0f}, REPAIR_RADIUS + 6.0f, ColorAlpha(Palette::INK, 0.22f));
    DrawCircleV(FORTRESS_POS, REPAIR_RADIUS + 4.0f, {108, 106, 98, 220});
    DrawCircleV(FORTRESS_POS, REPAIR_RADIUS, {164, 160, 146, 215});
    DrawCircleV(FORTRESS_POS, REPAIR_RADIUS - 14.0f, {146, 144, 134, 180});

    // Rotating glowing magical protective rune ring around the Fortress!
    bool anyRepairing = sim_.GetHero(PlayerId::Tupi).isRepairing || sim_.GetHero(PlayerId::Rara).isRepairing;
    bool fortDamaged = sim_.GetFortressHp() < sim_.GetFortressMaxHp();
    float runePulse = 0.42f + 0.28f * std::sin(visualTime_ * (anyRepairing ? 10.0f : 3.2f));
    Color runeCol = anyRepairing ? Palette::UI_GREEN : (fortDamaged ? Palette::UI_GOLD : Color{96, 204, 255, 255});
    DrawRing(FORTRESS_POS, REPAIR_RADIUS - 10.0f, REPAIR_RADIUS - 7.0f, 0.0f, 360.0f, 48, ColorAlpha(runeCol, runePulse * 0.65f));
    for (int k = 0; k < 12; ++k) {
        float ang = visualTime_ * 0.35f + static_cast<float>(k) * (2.0f * PI / 12.0f);
        Vector2 rp{FORTRESS_POS.x + std::cos(ang) * (REPAIR_RADIUS - 8.5f),
                   FORTRESS_POS.y + std::sin(ang) * (REPAIR_RADIUS - 8.5f)};
        DrawCircleV(rp, 4.2f, ColorAlpha(runeCol, runePulse * 0.90f));
    }
    if (fortDamaged) {
        DrawRing(FORTRESS_POS, REPAIR_RADIUS - 3.5f, REPAIR_RADIUS, 0.0f, 360.0f, 48, ColorAlpha(runeCol, runePulse));
    }

    // 4. Expanding Golden-Pink Nova Sahabat Shockwave Flash!
    if (sim_.GetBuddyNovaFlash() > 0.01f) {
        float fl = sim_.GetBuddyNovaFlash();
        float expand = 1.0f - fl;
        Vector2 nc = sim_.GetBuddyNovaPos();
        float curR = 42.0f + expand * BUDDY_NOVA_RADIUS;
        DrawCircleGradient(static_cast<int>(nc.x), static_cast<int>(nc.y), curR,
                           ColorAlpha(Palette::UI_GOLD, 0.28f * fl), ColorAlpha(Palette::RARA_PRIMARY, 0.0f));
        DrawRing(nc, std::max(0.0f, curR - 14.0f), curR, 0.0f, 360.0f, 48, ColorAlpha(Palette::UI_GOLD, 0.85f * fl));
        DrawRing(nc, std::max(0.0f, curR * 0.78f - 8.0f), curR * 0.78f, 0.0f, 360.0f, 48, ColorAlpha(Palette::RARA_PRIMARY, 0.75f * fl));
    }

    // 5. 2.5D Beveled Castle Stone Parapet Perimeter & Battlement Merlons
    DrawRectangleLinesEx({arena.x - 4.0f, arena.y - 4.0f, arena.width + 8.0f, arena.height + 8.0f}, 9.0f, {78, 92, 112, 255});
    DrawRectangleLinesEx(arena, 3.0f, Palette::INK);
    for (float bx = ARENA_LEFT + 28.0f; bx < ARENA_RIGHT - 36.0f; bx += 56.0f) {
        DrawRectangleRounded({bx, ARENA_TOP - 6.0f, 26.0f, 10.0f}, 0.25f, 4, {122, 138, 160, 255});
        DrawRectangleRoundedLinesEx({bx, ARENA_TOP - 6.0f, 26.0f, 10.0f}, 0.25f, 4, 1.6f, Palette::INK);
        DrawRectangleRounded({bx, ARENA_BOTTOM - 4.0f, 26.0f, 10.0f}, 0.25f, 4, {122, 138, 160, 255});
        DrawRectangleRoundedLinesEx({bx, ARENA_BOTTOM - 4.0f, 26.0f, 10.0f}, 0.25f, 4, 1.6f, Palette::INK);
    }

    // 6. Four Flickering Corner Wall Braziers / Torches casting warm golden courtyard light pools!
    const Vector2 torchPos[4] = {
        {ARENA_LEFT + 26.0f,  ARENA_TOP + 26.0f},
        {ARENA_RIGHT - 26.0f, ARENA_TOP + 26.0f},
        {ARENA_LEFT + 26.0f,  ARENA_BOTTOM - 26.0f},
        {ARENA_RIGHT - 26.0f, ARENA_BOTTOM - 26.0f}
    };
    for (int i = 0; i < 4; ++i) {
        Vector2 tp = torchPos[i];
        float flk = 0.90f + 0.12f * std::sin(visualTime_ * 13.0f + i * 1.9f);
        // Warm radial torch light glow across the courtyard corners
        DrawCircleGradient(static_cast<int>(tp.x), static_cast<int>(tp.y), 118.0f * flk,
                           ColorAlpha({255, 184, 72, 255}, 0.24f), ColorAlpha({255, 140, 42, 255}, 0.0f));
        // Iron brazier bowl & stone pedestal
        DrawCircleV({tp.x + 2.0f, tp.y + 4.0f}, 16.0f, ColorAlpha(Palette::INK, 0.35f));
        DrawCircleV(tp, 14.5f, Palette::INK);
        DrawCircleV(tp, 11.8f, {74, 82, 98, 255});
        DrawCircleV(tp, 8.2f, {168, 52, 24, 255});
        // Animated flickering flame tongue
        float tipOff = std::sin(visualTime_ * 16.0f + i * 2.3f) * 2.5f;
        DrawCircleV({tp.x + tipOff * 0.4f, tp.y - 2.0f}, 7.2f * flk, {255, 132, 34, 255});
        DrawCircleV({tp.x + tipOff * 0.7f, tp.y - 4.0f}, 4.5f * flk, Palette::UI_GOLD);
        DrawCircleV({tp.x, tp.y - 4.5f}, 2.2f, WHITE);
    }
}

void BentengScene::DrawFortress() const {
    Vector2 c = FORTRESS_POS;
    float r = FORTRESS_RADIUS;
    float hpRatio = sim_.GetFortressHp() / std::max(1.0f, sim_.GetFortressMaxHp());

    DrawCircleV({c.x + 5.0f, c.y + 9.0f}, r + 6.0f, ColorAlpha(Palette::INK, 0.32f));

    Color stoneBase = (sim_.GetFortressHurtFlash() > 0.05f)
        ? ColorLerp({152, 170, 198, 255}, Palette::UI_RED, sim_.GetFortressHurtFlash() * 0.75f)
        : Color{152, 170, 198, 255};
    Color stoneInner = {118, 136, 166, 255};
    Color roofBlue   = {58, 152, 242, 255};

    DrawCircleV(c, r + 3.5f, Palette::INK);
    DrawCircleV(c, r, stoneBase);
    DrawCircleV(c, r - 9.0f, stoneInner);
    DrawCircleLinesV(c, r - 9.0f, ColorAlpha(Palette::INK, 0.55f));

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

    Rectangle keep{c.x - 25.0f, c.y - 25.0f, 50.0f, 50.0f};
    DrawRectangleRounded(keep, 0.30f, 6, roofBlue);
    DrawRectangleRounded({keep.x + 6.0f, keep.y + 5.0f, keep.width - 12.0f, 12.0f}, 0.6f, 6, ColorAlpha(WHITE, 0.25f));
    DrawRectangleRoundedLinesEx(keep, 0.30f, 6, 3.2f, Palette::INK);
    DrawRectangleRoundedLinesEx({keep.x + 3.0f, keep.y + 3.0f, keep.width - 6.0f, keep.height - 6.0f},
                                0.26f, 6, 1.8f, ColorAlpha(WHITE, 0.65f));

    if (hpRatio < 0.65f) {
        DrawLineEx({c.x - 30.0f, c.y - 10.0f}, {c.x - 14.0f, c.y + 4.0f}, 3.2f, Palette::INK);
        DrawLineEx({c.x - 14.0f, c.y + 4.0f}, {c.x - 22.0f, c.y + 18.0f}, 2.6f, Palette::INK);
    }
    if (hpRatio < 0.35f) {
        DrawLineEx({c.x + 28.0f, c.y - 16.0f}, {c.x + 12.0f, c.y - 2.0f}, 3.2f, Palette::INK);
        DrawLineEx({c.x + 12.0f, c.y - 2.0f}, {c.x + 24.0f, c.y + 14.0f}, 2.6f, Palette::INK);
    }

    float wave = std::sin(visualTime_ * 7.0f) * 3.5f;
    DrawLineEx({c.x, c.y + 5.0f}, {c.x, c.y - 29.0f}, 4.5f, Palette::INK);
    DrawLineEx({c.x, c.y + 4.0f}, {c.x, c.y - 28.0f}, 2.4f, WHITE);
    DrawTriangle({c.x, c.y - 29.0f}, {c.x, c.y - 11.0f}, {c.x + 24.0f, c.y - 20.0f + wave}, Palette::INK);
    DrawTriangle({c.x + 1.5f, c.y - 26.5f}, {c.x + 1.5f, c.y - 13.5f}, {c.x + 20.0f, c.y - 20.0f + wave}, Palette::UI_GOLD);

    Rectangle hpRect{c.x - 74.0f, c.y + r + 10.0f, 148.0f, 20.0f};
    Color hpCol = (hpRatio > 0.5f) ? Palette::UI_GREEN : (hpRatio > 0.25f ? Palette::UI_AMBER : Palette::UI_RED);
    char hpBuf[32];
    std::snprintf(hpBuf, sizeof(hpBuf), "BENTENG %d/%d",
                  static_cast<int>(std::ceil(sim_.GetFortressHp())),
                  static_cast<int>(std::round(sim_.GetFortressMaxHp())));
    UIHelper::DrawProgressBar(hpRect, hpRatio, hpCol, ColorAlpha(Palette::UI_PANEL, 0.90f), WHITE, hpBuf);
}

void BentengScene::DrawMaterialGems() const {
    for (const auto& gem : sim_.GetMaterialGems()) {
        float bob = std::sin(visualTime_ * 6.5f + gem.pos.x * 0.1f) * 3.0f;
        Vector2 p{gem.pos.x, gem.pos.y + bob};
        float r = (gem.value >= 5) ? 10.5f : (gem.value >= 3 ? 8.8f : 7.2f);
        Color col = (gem.value >= 5) ? Color{255, 212, 68, 255}
                  : (gem.value >= 3 ? Color{72, 242, 138, 255}
                                    : Color{102, 232, 122, 255});

        DrawCircleV(p, r * 1.55f, ColorAlpha(col, 0.28f));
        float ro = r + 2.2f;
        DrawTriangle({p.x, p.y - ro}, {p.x - ro * 0.80f, p.y}, {p.x + ro * 0.80f, p.y}, Palette::INK);
        DrawTriangle({p.x, p.y + ro}, {p.x + ro * 0.80f, p.y}, {p.x - ro * 0.80f, p.y}, Palette::INK);

        Vector2 top{p.x, p.y - r};
        Vector2 right{p.x + r * 0.78f, p.y};
        Vector2 bottom{p.x, p.y + r};
        Vector2 left{p.x - r * 0.78f, p.y};
        DrawTriangle(top, left, right, col);
        DrawTriangle(bottom, right, left, ColorBrightness(col, -0.20f));
        DrawCircleV({p.x - r * 0.20f, p.y - r * 0.28f}, r * 0.28f, WHITE);
    }
}

void BentengScene::DrawEnemies() const {
    for (const auto& e : sim_.GetEnemies()) {
        DrawEnemy(e);
    }
}

void BentengScene::DrawEnemy(const EnemyEntity& e) const {
    float bob = std::fabs(std::sin(e.animPhase)) * (e.type == EnemyType::Boss ? 6.0f : 4.5f);
    float squash = std::sin(e.animPhase * 2.0f) * 0.08f;
    float rx = e.radius * (1.0f + squash);
    float ry = e.radius * (1.0f - squash * 0.65f);
    Vector2 p{e.pos.x, e.pos.y - bob};
    float ink = (e.type == EnemyType::Boss) ? 4.2f : (e.type == EnemyType::Brute ? 3.2f : 2.6f);

    DrawEllipse(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y + e.radius * 0.55f),
                e.radius * 0.95f, e.radius * 0.45f, ColorAlpha(Palette::INK, 0.30f));

    Color bodyCol;
    switch (e.type) {
        case EnemyType::Swarm:   bodyCol = {104, 224, 96, 255}; break;
        case EnemyType::Raider:  bodyCol = {248, 82, 102, 255}; break;
        case EnemyType::Spitter: bodyCol = {216, 76, 232, 255}; break;
        case EnemyType::Boss:    bodyCol = {108, 46, 152, 255}; break;
        case EnemyType::Brute:
        default:                 bodyCol = {144, 102, 212, 255}; break;
    }

    if (e.hitFlash > 0.1f) {
        bodyCol = ColorLerp(bodyCol, WHITE, e.hitFlash * 0.85f);
    }

    if (e.type == EnemyType::Swarm) {
        DrawTriangle({p.x - rx - 7.0f, p.y - 5.0f}, {p.x - rx + 4.0f, p.y - 9.0f}, {p.x - rx + 4.0f, p.y + 4.0f}, Palette::INK);
        DrawTriangle({p.x + rx + 7.0f, p.y - 5.0f}, {p.x + rx - 4.0f, p.y + 4.0f}, {p.x + rx - 4.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x - rx - 4.5f, p.y - 4.5f}, {p.x - rx + 3.0f, p.y - 7.0f}, {p.x - rx + 3.0f, p.y + 2.5f}, bodyCol);
        DrawTriangle({p.x + rx + 4.5f, p.y - 4.5f}, {p.x + rx - 3.0f, p.y + 2.5f}, {p.x + rx - 3.0f, p.y - 7.0f}, bodyCol);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        DrawEllipse(static_cast<int>(p.x - rx * 0.28f), static_cast<int>(p.y - ry * 0.35f), rx * 0.35f, ry * 0.22f, ColorAlpha(WHITE, 0.42f));

        DrawCircleV({p.x - 5.2f, p.y - 2.0f}, 4.8f, Palette::INK);
        DrawCircleV({p.x + 5.2f, p.y - 2.0f}, 4.8f, Palette::INK);
        DrawCircleV({p.x - 5.2f, p.y - 2.0f}, 3.6f, Palette::UI_GOLD);
        DrawCircleV({p.x + 5.2f, p.y - 2.0f}, 3.6f, Palette::UI_GOLD);
        DrawCircleV({p.x - 4.8f, p.y - 2.0f}, 1.9f, Palette::INK);
        DrawCircleV({p.x + 5.6f, p.y - 2.0f}, 1.9f, Palette::INK);
        DrawCircleV({p.x - 6.0f, p.y - 3.2f}, 1.0f, WHITE);
        DrawCircleV({p.x + 4.4f, p.y - 3.2f}, 1.0f, WHITE);
        DrawLineEx({p.x - 5.0f, p.y + 5.5f}, {p.x + 5.0f, p.y + 5.5f}, 2.2f, Palette::INK);
        DrawTriangle({p.x - 3.5f, p.y + 5.5f}, {p.x - 1.5f, p.y + 9.2f}, {p.x - 0.5f, p.y + 5.5f}, WHITE);
    } else if (e.type == EnemyType::Raider) {
        DrawTriangle({p.x - 12.0f, p.y - ry - 9.0f}, {p.x - 13.0f, p.y - 4.0f}, {p.x - 2.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x + 12.0f, p.y - ry - 9.0f}, {p.x + 2.0f, p.y - 9.0f}, {p.x + 13.0f, p.y - 4.0f}, Palette::INK);
        DrawTriangle({p.x - 10.0f, p.y - ry - 6.5f}, {p.x - 11.0f, p.y - 5.5f}, {p.x - 4.0f, p.y - 8.5f}, Palette::UI_GOLD);
        DrawTriangle({p.x + 10.0f, p.y - ry - 6.5f}, {p.x + 4.0f, p.y - 8.5f}, {p.x + 11.0f, p.y - 5.5f}, Palette::UI_GOLD);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        DrawEllipse(static_cast<int>(p.x - rx * 0.25f), static_cast<int>(p.y - ry * 0.35f), rx * 0.32f, ry * 0.18f, ColorAlpha(WHITE, 0.32f));

        DrawCircleV({p.x - 5.5f, p.y - 1.5f}, 4.8f, Palette::INK);
        DrawCircleV({p.x + 5.5f, p.y - 1.5f}, 4.8f, Palette::INK);
        DrawCircleV({p.x - 5.5f, p.y - 1.5f}, 3.6f, WHITE);
        DrawCircleV({p.x + 5.5f, p.y - 1.5f}, 3.6f, WHITE);
        DrawCircleV({p.x - 5.0f, p.y - 1.2f}, 2.0f, Palette::INK);
        DrawCircleV({p.x + 5.0f, p.y - 1.2f}, 2.0f, Palette::INK);
        DrawLineEx({p.x - 10.0f, p.y - 8.0f}, {p.x - 1.8f, p.y - 4.2f}, 3.0f, Palette::INK);
        DrawLineEx({p.x + 10.0f, p.y - 8.0f}, {p.x + 1.8f, p.y - 4.2f}, 3.0f, Palette::INK);
        DrawRectangleRounded({p.x - 6.0f, p.y + 5.0f, 12.0f, 4.5f}, 0.5f, 4, WHITE);
        DrawRectangleRoundedLinesEx({p.x - 6.0f, p.y + 5.0f, 12.0f, 4.5f}, 0.5f, 4, 1.6f, Palette::INK);
    } else if (e.type == EnemyType::Spitter) {
        // Ranged violet-magenta Spitter Imp with pulsing plasma cheeks & antenna!
        float chargeGlow = (e.shootCooldown < 0.55f) ? (1.0f - e.shootCooldown / 0.55f) : 0.0f;
        if (chargeGlow > 0.05f) {
            DrawCircleV(p, rx + 6.0f + chargeGlow * 6.0f, ColorAlpha({255, 76, 152, 255}, 0.30f * chargeGlow));
        }
        // Antennae
        DrawLineEx({p.x - 5.0f, p.y - ry + 2.0f}, {p.x - 11.0f, p.y - ry - 10.0f}, 3.5f, Palette::INK);
        DrawLineEx({p.x + 5.0f, p.y - ry + 2.0f}, {p.x + 11.0f, p.y - ry - 10.0f}, 3.5f, Palette::INK);
        DrawCircleV({p.x - 11.0f, p.y - ry - 10.0f}, 4.0f, Palette::UI_GOLD);
        DrawCircleV({p.x + 11.0f, p.y - ry - 10.0f}, 4.0f, Palette::UI_GOLD);

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        // Glowing orange eyes
        DrawCircleV({p.x - 5.8f, p.y - 4.0f}, 4.4f, Palette::INK);
        DrawCircleV({p.x + 5.8f, p.y - 4.0f}, 4.4f, Palette::INK);
        DrawCircleV({p.x - 5.8f, p.y - 4.0f}, 3.0f, {255, 226, 78, 255});
        DrawCircleV({p.x + 5.8f, p.y - 4.0f}, 3.0f, {255, 226, 78, 255});
        // O-shaped plasma spitter mouth!
        DrawCircleV({p.x, p.y + 5.5f}, 6.2f + chargeGlow * 2.2f, Palette::INK);
        DrawCircleV({p.x, p.y + 5.5f}, 4.2f + chargeGlow * 1.8f, {255, 78, 122, 255});
        DrawCircleV({p.x, p.y + 5.5f}, 2.0f + chargeGlow * 1.0f, {255, 232, 160, 255});
    } else if (e.type == EnemyType::Boss) {
        // WAVE 6 BOSS: RAJA KEPUNG (Giant Crowned Fortress Ogre!)
        float novaCharge = (e.specialTimer < 0.7f) ? (1.0f - e.specialTimer / 0.7f) : 0.0f;
        DrawRing(p, rx + 8.0f, rx + 13.0f + novaCharge * 8.0f, 0.0f, 360.0f, 36,
                 ColorAlpha(novaCharge > 0.1f ? Palette::UI_RED : Palette::UI_GOLD, 0.35f + 0.35f * novaCharge));

        // Royal cape behind body
        DrawTriangle({p.x - rx * 1.1f, p.y + ry * 0.85f}, {p.x + rx * 1.1f, p.y + ry * 0.85f}, {p.x, p.y - ry * 0.4f}, Palette::INK);
        DrawTriangle({p.x - rx * 0.96f, p.y + ry * 0.76f}, {p.x + rx * 0.96f, p.y + ry * 0.76f}, {p.x, p.y - ry * 0.3f}, {188, 36, 62, 255});

        // Massive torso
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);
        DrawEllipse(static_cast<int>(p.x - rx * 0.25f), static_cast<int>(p.y - ry * 0.30f), rx * 0.36f, ry * 0.22f, ColorAlpha(WHITE, 0.20f));

        // Giant gold-spiked shoulder pauldrons
        for (int side : {-1, 1}) {
            Vector2 sh{p.x + side * rx * 0.84f, p.y - 4.0f};
            DrawCircleV(sh, 17.0f, Palette::INK);
            DrawCircleV(sh, 13.5f, {86, 98, 126, 255});
            DrawCircleV({sh.x + side * 4.0f, sh.y - 11.0f}, 5.5f, Palette::INK);
            DrawCircleV({sh.x + side * 4.0f, sh.y - 11.0f}, 3.6f, Palette::UI_GOLD);
        }

        // Golden King's Crown on top!
        float cy = p.y - ry + 4.0f;
        Rectangle crownBase{p.x - 24.0f, cy - 12.0f, 48.0f, 14.0f};
        DrawTriangle({p.x - 24.0f, cy - 10.0f}, {p.x - 16.0f, cy - 28.0f}, {p.x - 6.0f, cy - 10.0f}, Palette::INK);
        DrawTriangle({p.x - 10.0f, cy - 10.0f}, {p.x, cy - 34.0f}, {p.x + 10.0f, cy - 10.0f}, Palette::INK);
        DrawTriangle({p.x + 6.0f, cy - 10.0f}, {p.x + 16.0f, cy - 28.0f}, {p.x + 24.0f, cy - 10.0f}, Palette::INK);
        DrawTriangle({p.x - 21.0f, cy - 10.0f}, {p.x - 15.0f, cy - 24.0f}, {p.x - 8.0f, cy - 10.0f}, Palette::UI_GOLD);
        DrawTriangle({p.x - 8.0f, cy - 10.0f}, {p.x, cy - 29.0f}, {p.x + 8.0f, cy - 10.0f}, Palette::UI_GOLD);
        DrawTriangle({p.x + 8.0f, cy - 10.0f}, {p.x + 15.0f, cy - 24.0f}, {p.x + 21.0f, cy - 10.0f}, Palette::UI_GOLD);
        DrawRectangleRounded(crownBase, 0.35f, 4, Palette::UI_GOLD);
        DrawRectangleRoundedLinesEx(crownBase, 0.35f, 4, 2.8f, Palette::INK);
        DrawCircleV({p.x, cy - 5.0f}, 4.2f, Palette::UI_RED);

        // Fierce magma eyes + armored jaw tusks
        DrawCircleV({p.x - 12.0f, p.y - 4.0f}, 7.5f, Palette::INK);
        DrawCircleV({p.x + 12.0f, p.y - 4.0f}, 7.5f, Palette::INK);
        DrawCircleV({p.x - 12.0f, p.y - 4.0f}, 5.5f, Palette::UI_RED);
        DrawCircleV({p.x + 12.0f, p.y - 4.0f}, 5.5f, Palette::UI_RED);
        DrawCircleV({p.x - 12.0f, p.y - 4.0f}, 2.6f, Palette::UI_GOLD);
        DrawCircleV({p.x + 12.0f, p.y - 4.0f}, 2.6f, Palette::UI_GOLD);
        DrawLineEx({p.x - 22.0f, p.y - 15.0f}, {p.x, p.y - 8.0f}, 5.0f, Palette::INK);
        DrawLineEx({p.x + 22.0f, p.y - 15.0f}, {p.x, p.y - 8.0f}, 5.0f, Palette::INK);

        DrawLineEx({p.x - 16.0f, p.y + 14.0f}, {p.x + 16.0f, p.y + 14.0f}, 4.0f, Palette::INK);
        DrawTriangle({p.x - 13.0f, p.y + 4.0f}, {p.x - 17.0f, p.y + 15.0f}, {p.x - 9.0f, p.y + 15.0f}, WHITE);
        DrawTriangle({p.x + 13.0f, p.y + 4.0f}, {p.x + 9.0f, p.y + 15.0f}, {p.x + 17.0f, p.y + 15.0f}, WHITE);
    } else {
        // Brute
        DrawTriangle({p.x - 18.0f, p.y - ry - 12.0f}, {p.x - 16.0f, p.y - 9.0f}, {p.x - 3.0f, p.y - 14.0f}, Palette::INK);
        DrawTriangle({p.x + 18.0f, p.y - ry - 12.0f}, {p.x + 3.0f, p.y - 14.0f}, {p.x + 16.0f, p.y - 9.0f}, Palette::INK);
        DrawTriangle({p.x - 15.5f, p.y - ry - 9.0f}, {p.x - 13.5f, p.y - 10.0f}, {p.x - 5.5f, p.y - 13.5f}, {244, 234, 210, 255});
        DrawTriangle({p.x + 15.5f, p.y - ry - 9.0f}, {p.x + 5.5f, p.y - 13.5f}, {p.x + 13.5f, p.y - 10.0f}, {244, 234, 210, 255});

        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx + ink, ry + ink, Palette::INK);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), rx, ry, bodyCol);

        DrawCircleV({p.x - rx * 0.78f, p.y - 3.0f}, 11.0f, Palette::INK);
        DrawCircleV({p.x + rx * 0.78f, p.y - 3.0f}, 11.0f, Palette::INK);
        DrawCircleV({p.x - rx * 0.78f, p.y - 3.0f}, 8.5f, {118, 134, 160, 255});
        DrawCircleV({p.x + rx * 0.78f, p.y - 3.0f}, 8.5f, {118, 134, 160, 255});
        DrawCircleV({p.x - rx * 0.82f, p.y - 5.5f}, 2.8f, ColorAlpha(WHITE, 0.6f));
        DrawCircleV({p.x + rx * 0.74f, p.y - 5.5f}, 2.8f, ColorAlpha(WHITE, 0.6f));

        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 5.5f, Palette::INK);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 5.5f, Palette::INK);
        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 4.0f, Palette::UI_RED);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 4.0f, Palette::UI_RED);
        DrawCircleV({p.x - 7.5f, p.y - 3.0f}, 1.8f, Palette::UI_GOLD);
        DrawCircleV({p.x + 7.5f, p.y - 3.0f}, 1.8f, Palette::UI_GOLD);
        DrawLineEx({p.x - 14.0f, p.y - 10.5f}, {p.x, p.y - 6.0f}, 4.0f, Palette::INK);
        DrawLineEx({p.x + 14.0f, p.y - 10.5f}, {p.x, p.y - 6.0f}, 4.0f, Palette::INK);

        DrawLineEx({p.x - 10.0f, p.y + 9.0f}, {p.x + 10.0f, p.y + 9.0f}, 3.2f, Palette::INK);
        DrawTriangle({p.x - 8.0f, p.y + 2.0f}, {p.x - 11.0f, p.y + 9.5f}, {p.x - 5.0f, p.y + 9.5f}, WHITE);
        DrawTriangle({p.x + 8.0f, p.y + 2.0f}, {p.x + 5.0f, p.y + 9.5f}, {p.x + 11.0f, p.y + 9.5f}, WHITE);
    }

    // Mini HP bar for Brutes or damaged non-boss enemies (Boss gets top-center Boss Bar!)
    if (e.type != EnemyType::Boss && (e.type == EnemyType::Brute || e.hp < e.maxHp)) {
        float w = e.radius * 2.2f;
        float ratio = std::clamp(e.hp / std::max(1.0f, e.maxHp), 0.0f, 1.0f);
        Rectangle bg{e.pos.x - w * 0.5f, p.y - e.radius - 13.0f, w, 7.0f};
        DrawRectangleRounded(bg, 0.5f, 4, Palette::INK);
        if (ratio > 0.02f) {
            DrawRectangleRounded({bg.x + 1.5f, bg.y + 1.5f, (bg.width - 3.0f) * ratio, bg.height - 3.0f},
                                 0.5f, 4, Palette::UI_RED);
        }
    }
}

void BentengScene::DrawMeleeSlashes() const {
    for (const auto& sl : sim_.GetMeleeSlashes()) {
        float t = std::clamp(sl.life / std::max(0.01f, sl.maxLife), 0.0f, 1.0f);
        float startDeg = (sl.angle - sl.arcHalfAngle) * RAD2DEG;
        float endDeg = (sl.angle + sl.arcHalfAngle) * RAD2DEG;

        DrawRing(sl.pos, sl.range * 0.52f, sl.range, startDeg, endDeg, 20, ColorAlpha(sl.color, 0.36f * t));
        DrawRing(sl.pos, sl.range * 0.82f, sl.range, startDeg, endDeg, 20, ColorAlpha(WHITE, 0.65f * t));

        if (sl.shockwaveRadius > 1.0f) {
            float expand = sl.shockwaveRadius * (1.15f - t * 0.65f);
            DrawRing(sl.pos, std::max(4.0f, expand - 10.0f), expand, 0.0f, 360.0f, 32, ColorAlpha(Palette::UI_GOLD, 0.60f * t));
        }
    }
}

void BentengScene::DrawProjectiles() const {
    for (const auto& proj : sim_.GetProjectiles()) {
        Vector2 tail{proj.pos.x - proj.vel.x * 0.028f, proj.pos.y - proj.vel.y * 0.028f};
        switch (proj.weaponType) {
            case WeaponType::Slingshot:
                DrawLineEx(tail, proj.pos, proj.radius * 1.1f, ColorAlpha(proj.color, 0.45f));
                DrawCircleV(proj.pos, proj.radius + 2.0f, Palette::INK);
                DrawCircleV(proj.pos, proj.radius, proj.color);
                DrawCircleV({proj.pos.x - 1.5f, proj.pos.y - 1.5f}, proj.radius * 0.38f, WHITE);
                break;

            case WeaponType::StarSMG:
                DrawLineEx(tail, proj.pos, 4.5f, ColorAlpha(Palette::UI_GOLD, 0.50f));
                UIHelper::DrawComicStarburst(proj.pos, proj.radius * 0.55f, proj.radius * 1.45f, 4,
                                             visualTime_ * 360.0f, proj.isCrit ? WHITE : Palette::UI_GOLD, Palette::INK);
                break;

            case WeaponType::BubbleShotgun:
                DrawCircleV(proj.pos, proj.radius + 1.8f, ColorAlpha({40, 120, 210, 255}, 0.75f));
                DrawCircleV(proj.pos, proj.radius, ColorAlpha({120, 224, 255, 255}, 0.82f));
                DrawCircleLinesV(proj.pos, proj.radius, WHITE);
                DrawCircleV({proj.pos.x - proj.radius * 0.32f, proj.pos.y - proj.radius * 0.32f}, proj.radius * 0.30f, WHITE);
                break;

            case WeaponType::ZapWand: {
                Vector2 mid{(tail.x + proj.pos.x) * 0.5f + std::sin(visualTime_ * 55.0f) * 5.0f,
                            (tail.y + proj.pos.y) * 0.5f + std::cos(visualTime_ * 55.0f) * 5.0f};
                DrawLineEx(tail, mid, 6.5f, ColorAlpha({186, 114, 255, 255}, 0.7f));
                DrawLineEx(mid, proj.pos, 6.5f, ColorAlpha({186, 114, 255, 255}, 0.7f));
                DrawLineEx(tail, mid, 3.0f, WHITE);
                DrawLineEx(mid, proj.pos, 3.0f, WHITE);
                DrawCircleV(proj.pos, proj.radius + 2.0f, {186, 114, 255, 255});
                DrawCircleV(proj.pos, proj.radius * 0.55f, WHITE);
                break;
            }

            default:
                DrawCircleV(proj.pos, proj.radius + 2.0f, Palette::INK);
                DrawCircleV(proj.pos, proj.radius, proj.color);
                break;
        }
    }

    // Enemy crimson plasma orbs (Spitter & Boss nova!)
    for (const auto& ep : sim_.GetEnemyProjectiles()) {
        DrawCircleV(ep.pos, ep.radius + 4.0f, ColorAlpha({255, 62, 112, 255}, 0.35f));
        DrawCircleV(ep.pos, ep.radius + 2.0f, Palette::INK);
        DrawCircleV(ep.pos, ep.radius, {248, 56, 98, 255});
        DrawCircleV(ep.pos, ep.radius * 0.48f, {255, 224, 132, 255});
    }
}

void BentengScene::DrawHeroWeapons(const HeroState& h) const {
    if (h.downed) return;
    for (const auto& slot : h.weapons) {
        Vector2 p = slot.worldPos;
        if (p.x == 0.0f && p.y == 0.0f) {
            p = {h.pos.x + 36.0f, h.pos.y - 12.0f};
        }
        const auto& prof = GetWeaponProfile(slot.type);
        Color tierCol = GetTierColor(slot.tier);

        // Kickback for ranged or wide sweep lunge for melee
        float thrust = prof.isMelee ? (slot.swingAnim * 18.0f) : (-slot.swingAnim * 8.0f);
        float sweepOff = prof.isMelee ? ((slot.swingAnim - 0.5f) * 1.4f) : 0.0f;
        float drawAngle = slot.aimAngle + sweepOff;
        Vector2 drawPos{p.x + std::cos(slot.aimAngle) * thrust, p.y + std::sin(slot.aimAngle) * thrust};

        // Soft Tier aura disc behind orbiting weapon
        DrawCircleV(drawPos, 14.5f, ColorAlpha(tierCol, slot.tier >= 2 ? 0.34f : 0.18f));
        if (slot.tier >= 2) {
            DrawCircleLinesV(drawPos, 14.5f, ColorAlpha(tierCol, 0.85f));
        }

        DrawWeaponIcon(slot.type, drawPos, 0.74f, drawAngle, prof.accentColor);

        // Tiny tier pip dot for Tier II-IV
        if (slot.tier >= 2) {
            DrawCircleV({drawPos.x + 10.0f, drawPos.y - 10.0f}, 5.5f, Palette::INK);
            DrawCircleV({drawPos.x + 10.0f, drawPos.y - 10.0f}, 4.0f, tierCol);
        }
    }
}

void BentengScene::DrawHeroes() const {
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    // 1. Glowing 2P Ikatan Sahabat (Buddy Link +15% Attack Speed!) energy tether between Tupi & Rara!
    if (sim_.IsBuddyLinkActive()) {
        Vector2 a{p1.pos.x, p1.pos.y - 16.0f};
        Vector2 b{p2.pos.x, p2.pos.y - 16.0f};
        float pulse = 0.65f + 0.35f * std::sin(visualTime_ * 7.5f);
        Color linkCol = sim_.IsBuddyComboReady() ? Palette::UI_GOLD : Color{255, 168, 214, 255};
        DrawLineEx(a, b, 9.0f * pulse, ColorAlpha(linkCol, 0.22f));
        DrawLineEx(a, b, 3.6f, ColorAlpha(linkCol, 0.72f));
        DrawLineEx(a, b, 1.6f, ColorAlpha(WHITE, 0.85f));

        // Animated energy spark gliding back and forth along the Buddy Link!
        float u = 0.5f + 0.42f * std::sin(visualTime_ * 4.5f);
        Vector2 sp{a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u};
        DrawCircleV(sp, 5.2f, ColorAlpha(Palette::UI_GOLD, 0.85f));
        DrawCircleV(sp, 2.6f, WHITE);

        Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f - 18.0f};
        float dxF = mid.x - FORTRESS_POS.x;
        float dyF = mid.y - FORTRESS_POS.y;
        if (dxF * dxF + dyF * dyF < (FORTRESS_RADIUS + 46.0f) * (FORTRESS_RADIUS + 46.0f)) {
            mid.y = FORTRESS_POS.y + FORTRESS_RADIUS + 36.0f;
        }
        if (sim_.IsBuddyComboReady()) {
            UIHelper::DrawCenteredOutlinedText("KOMBO BERDUA SIAP! (G/L)",
                                               static_cast<int>(mid.x), static_cast<int>(mid.y),
                                               12, Palette::UI_GOLD, Palette::INK, 1);
        } else {
            UIHelper::DrawCenteredOutlinedText("IKATAN SAHABAT +15%",
                                               static_cast<int>(mid.x), static_cast<int>(mid.y),
                                               11, Color{255, 224, 240, 255}, Palette::INK, 1);
        }
    }

    std::array<PlayerId, 2> order = {PlayerId::Tupi, PlayerId::Rara};
    if (p1.pos.y > p2.pos.y) {
        order = {PlayerId::Rara, PlayerId::Tupi};
    }

    for (PlayerId pid : order) {
        const auto& h = sim_.GetHero(pid);
        Color accent = (pid == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        if (h.dashTimer > 0.0f) {
            Vector2 ghost{h.pos.x - h.dashDir.x * 22.0f, h.pos.y - h.dashDir.y * 22.0f};
            DrawCircleV({ghost.x, ghost.y - 16.0f}, 18.0f, ColorAlpha(accent, 0.35f));
        }

        if (h.downed) {
            float pulse = 0.5f + 0.5f * std::sin(visualTime_ * 9.0f);
            Color ringCol = h.beingRevived ? Palette::UI_GREEN : Palette::UI_RED;
            DrawCircleGradient(static_cast<int>(h.pos.x), static_cast<int>(h.pos.y), REVIVE_RADIUS,
                               ColorAlpha(ringCol, 0.16f + 0.10f * pulse), ColorAlpha(ringCol, 0.0f));
            DrawRing(h.pos, REVIVE_RADIUS - 4.0f, REVIVE_RADIUS, 0.0f, 360.0f, 44,
                     ColorAlpha(ringCol, 0.48f + 0.36f * pulse));
            // Bouncing golden rescue beacon arrow above downed buddy!
            float bob = std::sin(visualTime_ * 10.0f) * 5.0f;
            Vector2 arrowTip{h.pos.x, h.pos.y - 78.0f + bob};
            DrawTriangle({arrowTip.x, arrowTip.y},
                         {arrowTip.x + 11.0f, arrowTip.y - 14.0f},
                         {arrowTip.x - 11.0f, arrowTip.y - 14.0f},
                         h.beingRevived ? Palette::UI_GREEN : Palette::UI_GOLD);
        }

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

        // Orbiting Brotato-style weapons!
        DrawHeroWeapons(h);

        if (h.downed) {
            if (h.reviveProgress > 0.01f) {
                Rectangle rBar{h.pos.x - 54.0f, h.pos.y - 68.0f, 108.0f, 17.0f};
                char buf[28];
                std::snprintf(buf, sizeof(buf), "BANTU %.1fs", std::max(0.0f, REVIVE_DURATION - h.reviveProgress));
                UIHelper::DrawProgressBar(rBar, h.reviveProgress / REVIVE_DURATION,
                                          Palette::UI_GREEN, Palette::UI_PANEL, WHITE, buf);
            } else {
                UIHelper::DrawCenteredOutlinedText("TOLONG! (Aksi 2: Cepat)", static_cast<int>(h.pos.x),
                                                   static_cast<int>(h.pos.y - 68.0f), 13, Palette::UI_RED, Palette::INK, 1);
            }
        } else {
            float hpPct = std::clamp(h.hp / std::max(1.0f, h.maxHp), 0.0f, 1.0f);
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
        float a = std::clamp(ft.life / std::max(0.01f, ft.maxLife), 0.0f, 1.0f);
        UIHelper::DrawCenteredTextShadow(ft.text.c_str(), static_cast<int>(ft.pos.x), static_cast<int>(ft.pos.y),
                                         ft.fontSize, ColorAlpha(ft.color, a), ColorAlpha(BLACK, a * 0.7f));
    }
}

void BentengScene::DrawBossBar() const {
    const EnemyEntity* boss = sim_.GetActiveBoss();
    if (!boss) return;

    Rectangle barBg{SCREEN_WIDTH * 0.5f - 260.0f, ARENA_TOP + 10.0f, 520.0f, 30.0f};
    float pct = std::clamp(boss->hp / std::max(1.0f, boss->maxHp), 0.0f, 1.0f);

    DrawRectangleRounded({barBg.x - 3.0f, barBg.y - 3.0f, barBg.width + 6.0f, barBg.height + 6.0f},
                         0.40f, 8, Palette::INK);
    DrawRectangleRounded(barBg, 0.36f, 8, {36, 18, 48, 240});
    if (pct > 0.01f) {
        DrawRectangleRounded({barBg.x + 2.0f, barBg.y + 2.0f, (barBg.width - 4.0f) * pct, barBg.height - 4.0f},
                             0.34f, 8, {226, 54, 102, 255});
        DrawRectangleRounded({barBg.x + 4.0f, barBg.y + 4.0f, (barBg.width - 8.0f) * pct, 8.0f},
                             0.5f, 6, ColorAlpha(WHITE, 0.25f));
    }
    DrawRectangleRoundedLinesEx(barBg, 0.36f, 8, 2.4f, Palette::UI_GOLD);

    char buf[64];
    std::snprintf(buf, sizeof(buf), "BOS RAJA KEPUNG  |  HP %d / %d",
                  static_cast<int>(std::ceil(boss->hp)), static_cast<int>(std::round(boss->maxHp)));
    UIHelper::DrawCenteredOutlinedText(buf, SCREEN_WIDTH / 2, static_cast<int>(barBg.y + 6.0f), 16, WHITE, Palette::INK, 1);
}

void BentengScene::DrawWaveBanner() const {
    if (waveBannerTimer_ <= 0.0f) return;
    float alpha = std::min(1.0f, waveBannerTimer_ * 1.6f);
    Rectangle box{SCREEN_WIDTH * 0.5f - 255.0f, ARENA_BOTTOM - 70.0f, 510.0f, 56.0f};
    DrawRectangleRounded(box, 0.25f, 8, ColorAlpha(Palette::UI_PANEL, 0.90f * alpha));
    DrawRectangleRoundedLinesEx(box, 0.25f, 8, 2.5f, ColorAlpha(waveBannerColor_, alpha));
    UIHelper::DrawCenteredOutlinedText(waveBannerTitle_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(box.y + 7.0f),
                                       22, ColorAlpha(waveBannerColor_, alpha), ColorAlpha(Palette::INK, alpha), 2);
    UIHelper::DrawCenteredText(waveBannerSub_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(box.y + 33.0f),
                               13, ColorAlpha(WHITE, alpha));
}

void BentengScene::DrawHUD(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, static_cast<int>(ARENA_TOP), {22, 30, 42, 248});
    DrawLineEx({0.0f, ARENA_TOP}, {static_cast<float>(SCREEN_WIDTH), ARENA_TOP}, 2.5f, ColorAlpha(Palette::UI_GOLD, 0.55f));

    auto drawHeroHUD = [&](PlayerId pid, float x) {
        const auto& h = sim_.GetHero(pid);
        bool isTupi = (pid == PlayerId::Tupi);
        Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Rectangle box{x, 6.0f, 382.0f, 68.0f};
        UIHelper::DrawPanel(box, Palette::UI_PANEL_LIGHT, h.downed ? Palette::UI_RED : accent, 0.20f, 2.0f);

        UIHelper::DrawTextSmooth(isTupi ? "P1 TUPI" : "P2 RARA", static_cast<int>(box.x + 10), static_cast<int>(box.y + 7), 16, accent);

        // Green Material coin badge
        Vector2 coinC{box.x + 106.0f, box.y + 15.0f};
        DrawCircleV(coinC, 7.0f, Palette::INK);
        DrawCircleV(coinC, 5.2f, {84, 242, 138, 255});
        char matBuf[24];
        std::snprintf(matBuf, sizeof(matBuf), "%d", h.materials);
        UIHelper::DrawTextSmooth(matBuf, static_cast<int>(box.x + 118), static_cast<int>(box.y + 7), 16, {112, 248, 152, 255});

        char killBuf[24];
        std::snprintf(killBuf, sizeof(killBuf), "K:%d", h.kills);
        UIHelper::DrawTextSmooth(killBuf, static_cast<int>(box.x + 166), static_cast<int>(box.y + 9), 13, Palette::UI_MUTED);

        // 4 Mini Orbiting Weapon Slots on top-right of player HUD!
        float slotStartX = box.x + 236.0f;
        for (int s = 0; s < MAX_WEAPON_SLOTS; ++s) {
            Rectangle sr{slotStartX + s * 34.0f, box.y + 5.0f, 30.0f, 26.0f};
            if (s < static_cast<int>(h.weapons.size())) {
                const auto& ws = h.weapons[static_cast<size_t>(s)];
                Color tCol = GetTierColor(ws.tier);
                DrawRectangleRounded(sr, 0.25f, 4, {24, 34, 48, 240});
                DrawRectangleRoundedLinesEx(sr, 0.25f, 4, 2.0f, tCol);
                DrawWeaponIcon(ws.type, {sr.x + sr.width * 0.5f, sr.y + sr.height * 0.5f}, 0.42f, -0.4f,
                               GetWeaponProfile(ws.type).accentColor);
            } else {
                DrawRectangleRounded(sr, 0.25f, 4, ColorAlpha({18, 26, 38, 255}, 0.7f));
                DrawRectangleRoundedLinesEx(sr, 0.25f, 4, 1.2f, ColorAlpha(WHITE, 0.20f));
            }
        }

        // HP bar
        Rectangle hpBar{box.x + 10.0f, box.y + 38.0f, 212.0f, 22.0f};
        char hpTxt[32];
        if (h.downed) {
            std::snprintf(hpTxt, sizeof(hpTxt), "TUMBANG!");
        } else {
            std::snprintf(hpTxt, sizeof(hpTxt), "HP %d/%d", static_cast<int>(std::ceil(h.hp)), static_cast<int>(h.maxHp));
        }
        UIHelper::DrawProgressBar(hpBar, h.hp / std::max(1.0f, h.maxHp), h.downed ? Palette::UI_RED : Palette::UI_GREEN,
                                  {18, 24, 34, 230}, WHITE, hpTxt);

        // Dash pill
        Rectangle dashBar{box.x + 230.0f, box.y + 38.0f, 142.0f, 22.0f};
        bool dashReady = (h.dashCooldown <= 0.0f);
        float dashPct = dashReady ? 1.0f : (1.0f - h.dashCooldown / std::max(0.01f, h.dashCooldownMax));
        char dashTxt[24];
        if (dashReady) std::snprintf(dashTxt, sizeof(dashTxt), "DASH SIAP");
        else std::snprintf(dashTxt, sizeof(dashTxt), "DASH %.1fs", h.dashCooldown);
        UIHelper::DrawProgressBar(dashBar, dashPct, dashReady ? Palette::TUPI_ACCENT : Palette::UI_AMBER,
                                  {18, 24, 34, 230}, ColorAlpha(WHITE, 0.5f), dashTxt);
    };

    drawHeroHUD(PlayerId::Tupi, 14.0f);
    drawHeroHUD(PlayerId::Rara, SCREEN_WIDTH - 396.0f);

    // Center Wave + Countdown Timer + Team EXP
    int remSec = static_cast<int>(std::ceil(sim_.GetWaveTimeRemaining()));
    char timeBuf[24];
    std::snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", remSec / 60, remSec % 60);

    char waveBuf[40];
    if (sim_.IsEndlessMode()) {
        std::snprintf(waveBuf, sizeof(waveBuf), "ENDLESS WAVE %d", sim_.GetCurrentWave());
    } else {
        std::snprintf(waveBuf, sizeof(waveBuf), "WAVE %d / %d", sim_.GetCurrentWave(), TARGET_WAVES);
    }

    UIHelper::DrawCenteredOutlinedText(waveBuf, SCREEN_WIDTH / 2 - 74, 12, 20,
                                       sim_.IsEndlessMode() ? Color{210, 140, 255, 255} : Palette::UI_GOLD, Palette::INK, 2);
    UIHelper::DrawCenteredOutlinedText(timeBuf, SCREEN_WIDTH / 2 + 84, 8, 30,
                                       (remSec <= 6) ? Palette::UI_AMBER : WHITE, Palette::INK, 2);

    // Split center bar cleanly into Team EXP (left) + 2P Kombo Berdua Nova Sahabat (right)!
    Rectangle expBar{SCREEN_WIDTH * 0.5f - 224.0f, 48.0f, 214.0f, 22.0f};
    char expTxt[36];
    std::snprintf(expTxt, sizeof(expTxt), "LVL %d | EXP %d/%d",
                  sim_.GetTeamLevel(), sim_.GetTeamExp(), sim_.GetExpToNextLevel());
    float expPct = static_cast<float>(sim_.GetTeamExp()) / static_cast<float>(std::max(1, sim_.GetExpToNextLevel()));
    UIHelper::DrawProgressBar(expBar, expPct, {86, 206, 255, 255}, {18, 24, 34, 235}, WHITE, expTxt);

    Rectangle comboBar{SCREEN_WIDTH * 0.5f + 2.0f, 48.0f, 222.0f, 22.0f};
    float comboPct = sim_.GetBuddyComboMeter() / BUDDY_COMBO_MAX;
    bool comboReady = sim_.IsBuddyComboReady();
    Color comboFill = comboReady
        ? ColorLerp(Palette::UI_GOLD, Palette::RARA_PRIMARY, 0.5f + 0.5f * std::sin(visualTime_ * 9.0f))
        : Color{246, 128, 184, 255};
    char comboTxt[36];
    if (comboReady) {
        std::snprintf(comboTxt, sizeof(comboTxt), "KOMBO SIAP! (G/L)");
    } else {
        std::snprintf(comboTxt, sizeof(comboTxt), "KOMBO 2P %d%%", static_cast<int>(std::round(sim_.GetBuddyComboMeter())));
    }
    UIHelper::DrawProgressBar(comboBar, comboPct, comboFill, {26, 20, 38, 238},
                              comboReady ? Palette::UI_GOLD : WHITE, comboTxt);

    // Bottom footer controls bar
    DrawRectangle(0, static_cast<int>(ARENA_BOTTOM), SCREEN_WIDTH,
                  SCREEN_HEIGHT - static_cast<int>(ARENA_BOTTOM), {22, 30, 42, 248});
    const auto& p1 = input.GetState(PlayerId::Tupi);
    const auto& p2 = input.GetState(PlayerId::Rara);
    std::string p1Hint = p1.gamepadConnected
        ? ("P1 " + p1.controllerTag + ": Gerak | [X]: Dash | [Kotak]: Repair / Kombo 2P")
        : "P1 [KB]: WASD Gerak | F: Dash | G: Repair / Kombo 2P / Bantu Cepat";
    std::string p2Hint = p2.gamepadConnected
        ? ("P2 " + p2.controllerTag + ": Gerak | [X]: Dash | [Kotak]: Repair / Kombo 2P")
        : "P2 [KB]: Panah Gerak | K: Dash | L: Repair / Kombo 2P / Bantu Cepat";

    UIHelper::DrawTextSmooth(p1Hint.c_str(), 22, SCREEN_HEIGHT - 44, 14, Palette::TUPI_SECONDARY);
    int p2W = UIHelper::MeasureTextSmooth(p2Hint.c_str(), 14);
    UIHelper::DrawTextSmooth(p2Hint.c_str(), SCREEN_WIDTH - 22 - p2W, SCREEN_HEIGHT - 44, 14, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Dekat Rekan = Ikatan Sahabat (+15% SPD) | Kombo 100% + G/L = Nova Sahabat! | START/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 22, 13, Palette::UI_MUTED);
}

void BentengScene::DrawWeaponSelectOverlay(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha({14, 22, 34, 255}, 0.84f));

    // Top-left Back to Hub button
    bool backHov = input.IsMouseHovered(BACK_HUB_BTN);
    UIHelper::DrawGlossyRect(BACK_HUB_BTN,
                             backHov ? Color{226, 94, 86, 255} : Color{168, 66, 62, 255},
                             backHov ? Color{176, 56, 52, 255} : Color{122, 42, 44, 255},
                             backHov ? Palette::UI_GOLD : WHITE, 0.35f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE TAMAN", static_cast<int>(BACK_HUB_BTN.x + BACK_HUB_BTN.width * 0.5f),
                                       static_cast<int>(BACK_HUB_BTN.y + 11.0f), 16, WHITE, Palette::INK, 1);

    // Header
    UIHelper::DrawCenteredOutlinedText("PERTAHANKAN BENTENG - PILIH SENJATA AWAL", SCREEN_WIDTH / 2 + 24, 12,
                                       30, Palette::UI_GOLD, Palette::INK, 3);
    UIHelper::DrawCenteredText("Gaya Brotato Co-op: 6 Wave + Boss Raja Kepung  |  Kumpulkan hingga 4 Senjata & Gabung Tier I-IV!",
                               SCREEN_WIDTH / 2 + 24, 48, 14, Palette::UI_TEXT);

    for (int p = 0; p < PLAYER_COUNT; ++p) {
        PlayerId pid = static_cast<PlayerId>(p);
        const auto& h = sim_.GetHero(pid);
        Color accent = (p == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Rectangle panel = GetPlayerPanelRect(p);
        UIHelper::DrawPanel(panel, Palette::UI_PANEL, h.weaponSelectReady ? Palette::UI_GREEN : accent, 0.06f, 3.0f);

        // Top Character + Selected Weapon Showcase
        Rectangle showcase{panel.x + 12.0f, panel.y + 12.0f, panel.width - 24.0f, 150.0f};
        UIHelper::DrawPanel(showcase, Palette::UI_PANEL_LIGHT, ColorAlpha(accent, 0.65f), 0.14f, 1.8f);

        WeaponType selType = static_cast<WeaponType>(std::clamp(h.weaponSelectCursor, 0, WEAPON_COUNT - 1));
        const auto& prof = GetWeaponProfile(selType);

        // Live character preview on left of showcase with orbiting selected weapon!
        Vector2 heroCenter{showcase.x + 76.0f, showcase.y + 92.0f};
        DrawCircleV({heroCenter.x, heroCenter.y + 14.0f}, 34.0f, ColorAlpha(accent, 0.22f));
        CharacterVisualState vs;
        vs.pos = heroCenter;
        vs.facing = (p == 0) ? Vector2{1.0f, 0.0f} : Vector2{-1.0f, 0.0f};
        vs.walkPhase = visualTime_ * 4.5f;
        vs.isMoving = false;
        vs.emoteTimer = h.weaponSelectReady ? 1.0f : 0.0f;
        vs.scale = 1.08f;
        vs.showNameTag = false;
        CharacterRenderer::DrawCharacter(pid, vs);

        float orbAng = visualTime_ * 2.4f + p * PI;
        Vector2 wPos{heroCenter.x + std::cos(orbAng) * 44.0f, heroCenter.y - 16.0f + std::sin(orbAng) * 20.0f};
        DrawCircleV(wPos, 16.0f, ColorAlpha(prof.accentColor, 0.30f));
        DrawWeaponIcon(selType, wPos, 0.85f, orbAng * 0.25f, prof.accentColor);

        // Right side info: Player badge, Weapon Name, Tag, Description, 3 Stat Bars
        float infoX = showcase.x + 150.0f;
        UIHelper::DrawOutlinedText(p == 0 ? "P1 TUPI" : "P2 RARA", static_cast<int>(infoX),
                                   static_cast<int>(showcase.y + 10.0f), 16, accent, Palette::INK, 1);

        // Tag pill
        Rectangle tagRect{showcase.x + showcase.width - 178.0f, showcase.y + 8.0f, 166.0f, 24.0f};
        DrawRectangleRounded(tagRect, 0.45f, 6, ColorAlpha(prof.accentColor, 0.22f));
        DrawRectangleRoundedLinesEx(tagRect, 0.45f, 6, 1.5f, prof.accentColor);
        UIHelper::DrawCenteredText(prof.tag, static_cast<int>(tagRect.x + tagRect.width * 0.5f),
                                   static_cast<int>(tagRect.y + 5.0f), 12, WHITE);

        UIHelper::DrawOutlinedText(prof.name, static_cast<int>(infoX),
                                   static_cast<int>(showcase.y + 32.0f), 24, prof.accentColor, Palette::INK, 2);
        UIHelper::DrawTextSmooth(prof.desc, static_cast<int>(infoX),
                                 static_cast<int>(showcase.y + 62.0f), 13, Palette::UI_TEXT);

        // 3 Segmented stat bars: DMG / SPD / RNG
        const char* statLabels[3] = {"DMG", "SPD", "RNG"};
        int statVals[3] = {prof.statDmg, prof.statSpd, prof.statRng};
        Color statCols[3] = {{248, 108, 92, 255}, {255, 206, 62, 255}, {78, 206, 252, 255}};
        for (int s = 0; s < 3; ++s) {
            float sy = showcase.y + 86.0f + s * 19.0f;
            UIHelper::DrawTextSmooth(statLabels[s], static_cast<int>(infoX), static_cast<int>(sy), 12, Palette::UI_MUTED);
            for (int seg = 0; seg < 5; ++seg) {
                Rectangle segR{infoX + 44.0f + seg * 32.0f, sy + 2.0f, 26.0f, 10.0f};
                DrawRectangleRounded(segR, 0.4f, 4, (seg < statVals[s]) ? statCols[s] : Color{30, 42, 60, 255});
                DrawRectangleRoundedLinesEx(segR, 0.4f, 4, 1.0f, ColorAlpha(Palette::INK, 0.7f));
            }
        }

        // 3x2 Weapon Selection Grid
        for (int w = 0; w < WEAPON_COUNT; ++w) {
            Rectangle card = GetWeaponSelectCardRect(p, w);
            const auto& wp = GetWeaponProfile(static_cast<WeaponType>(w));
            bool isSel = (h.weaponSelectCursor == w);
            bool isHov = input.IsMouseHovered(card);
            float lift = isSel ? -4.0f : 0.0f;
            card.y += lift;

            Color bg = isSel ? Color{48, 66, 98, 255} : (isHov ? Color{40, 56, 84, 255} : Color{28, 40, 60, 245});
            Color border = isSel ? (h.weaponSelectReady ? Palette::UI_GREEN : Palette::UI_GOLD) : ColorAlpha(wp.accentColor, 0.45f);
            UIHelper::DrawPanel(card, bg, border, 0.14f, isSel ? 3.2f : 1.6f);

            // Soft spotlight behind icon
            Vector2 iconC{card.x + card.width * 0.5f, card.y + 56.0f};
            DrawCircleV(iconC, 34.0f, ColorAlpha(wp.accentColor, isSel ? 0.28f : 0.14f));
            DrawWeaponIcon(wp.type, iconC, isSel ? 1.18f : 1.04f, isSel ? std::sin(visualTime_ * 4.0f) * 0.12f : -0.18f, wp.accentColor);

            UIHelper::DrawCenteredOutlinedText(wp.name, static_cast<int>(card.x + card.width * 0.5f),
                                               static_cast<int>(card.y + 102.0f), 15, WHITE, Palette::INK, 1);
            UIHelper::DrawCenteredText(wp.tag, static_cast<int>(card.x + card.width * 0.5f),
                                       static_cast<int>(card.y + 124.0f), 11, wp.accentColor);
        }

        // Ready CTA Button
        Rectangle readyBtn = GetWeaponSelectReadyRect(p);
        bool readyHov = input.IsMouseHovered(readyBtn);
        Color btnTop = h.weaponSelectReady ? Color{78, 206, 108, 255} : (readyHov ? ColorBrightness(accent, 0.18f) : accent);
        Color btnBot = h.weaponSelectReady ? Color{42, 152, 72, 255} : ColorBrightness(accent, -0.25f);
        UIHelper::DrawGlossyRect(readyBtn, btnTop, btnBot,
                                 h.weaponSelectReady ? Palette::UI_GOLD : WHITE, 0.30f, 2.5f);
        const char* readyLabel = h.weaponSelectReady
            ? "[SIAP!] Menunggu Rekan... (Klik / [Kotak] / G-L: Batal)"
            : (p == 0 ? "SIAP BERTEMPUR!  (Tekan F / [X] / Klik)" : "SIAP BERTEMPUR!  (Tekan K / [X] / Klik)");
        UIHelper::DrawCenteredOutlinedText(readyLabel, static_cast<int>(readyBtn.x + readyBtn.width * 0.5f),
                                           static_cast<int>(readyBtn.y + 16.0f), 17, WHITE, Palette::INK, 2);

        // Panel micro hint
        const char* ctrlHint = (p == 0)
            ? "P1: D-Pad/WASD Pilih Senjata  |  [X]/F: Siap  |  [Kotak]/G: Batal"
            : "P2: D-Pad/Panah Pilih Senjata  |  [X]/K: Siap  |  [Kotak]/L: Batal";
        UIHelper::DrawCenteredText(ctrlHint, static_cast<int>(panel.x + panel.width * 0.5f),
                                   static_cast<int>(panel.y + panel.height - 24.0f), 12, Palette::UI_MUTED);
    }

    UIHelper::DrawCenteredText("Mouse: Klik kartu senjata & tombol SIAP di kedua panel  |  ENTER: Langsung Mulai Wave 1  |  ESC: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 14, Palette::UI_GOLD);
}

void BentengScene::DrawShopOverlay(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha({14, 22, 34, 255}, 0.88f));

    char titleBuf[80];
    if (sim_.IsEndlessMode()) {
        std::snprintf(titleBuf, sizeof(titleBuf), "TOKO ENDLESS MODE  -  WAVE %d SELESAI!", sim_.GetCurrentWave());
    } else {
        std::snprintf(titleBuf, sizeof(titleBuf), "TOKO ANTAR-WAVE  -  WAVE %d / %d SELESAI!", sim_.GetCurrentWave(), TARGET_WAVES);
    }
    UIHelper::DrawCenteredOutlinedText(titleBuf, SCREEN_WIDTH / 2, 10, 28, Palette::UI_GOLD, Palette::INK, 3);
    UIHelper::DrawCenteredText("Beli Senjata & Item dengan Material Hijau! Senjata + Tier sama otomatis GABUNG TIER I -> II -> III -> IV!",
                               SCREEN_WIDTH / 2, 44, 14, Palette::UI_TEXT);

    // Fortress HP summary pill on top-right
    Rectangle fortPill{SCREEN_WIDTH - 226.0f, 14.0f, 204.0f, 34.0f};
    UIHelper::DrawPanel(fortPill, Palette::UI_PANEL_LIGHT, Palette::UI_GREEN, 0.35f, 1.8f);
    char fortBuf[40];
    std::snprintf(fortBuf, sizeof(fortBuf), "BENTENG: %d / %d",
                  static_cast<int>(std::ceil(sim_.GetFortressHp())),
                  static_cast<int>(std::round(sim_.GetFortressMaxHp())));
    UIHelper::DrawCenteredText(fortBuf, static_cast<int>(fortPill.x + fortPill.width * 0.5f),
                               static_cast<int>(fortPill.y + 9.0f), 14, Palette::UI_GREEN);

    for (int p = 0; p < PLAYER_COUNT; ++p) {
        PlayerId pid = static_cast<PlayerId>(p);
        const auto& h = sim_.GetHero(pid);
        Color accent = (p == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        Rectangle panel = GetPlayerPanelRect(p);
        UIHelper::DrawPanel(panel, Palette::UI_PANEL, h.shopReady ? Palette::UI_GREEN : accent, 0.06f, 3.0f);

        // Header strip: Portrait + Name + Material Wallet + Stats
        Rectangle hdr{panel.x + 12.0f, panel.y + 10.0f, panel.width - 24.0f, 56.0f};
        UIHelper::DrawPanel(hdr, Palette::UI_PANEL_LIGHT, ColorAlpha(accent, 0.55f), 0.20f, 1.6f);
        CharacterRenderer::DrawPortrait(pid, {hdr.x + 30.0f, hdr.y + 28.0f}, 20.0f);
        UIHelper::DrawOutlinedText(p == 0 ? "P1 TUPI" : "P2 RARA", static_cast<int>(hdr.x + 58.0f),
                                   static_cast<int>(hdr.y + 8.0f), 18, accent, Palette::INK, 1);

        char statLine[64];
        std::snprintf(statLine, sizeof(statLine), "DMG %d%% | SPD %d%% | CRIT %d%%",
                      static_cast<int>(std::round(h.damageMult * 100.0f)),
                      static_cast<int>(std::round(h.attackSpeedMult * 100.0f)),
                      static_cast<int>(std::round(h.critChance * 100.0f)));
        UIHelper::DrawTextSmooth(statLine, static_cast<int>(hdr.x + 58.0f), static_cast<int>(hdr.y + 32.0f), 12, Palette::UI_MUTED);

        // Big Material Wallet pill
        Rectangle wallet{hdr.x + hdr.width - 178.0f, hdr.y + 10.0f, 166.0f, 36.0f};
        DrawRectangleRounded(wallet, 0.40f, 6, {20, 48, 34, 245});
        DrawRectangleRoundedLinesEx(wallet, 0.40f, 6, 2.0f, {82, 242, 138, 255});
        DrawCircleV({wallet.x + 22.0f, wallet.y + 18.0f}, 8.0f, Palette::INK);
        DrawCircleV({wallet.x + 22.0f, wallet.y + 18.0f}, 6.0f, {82, 242, 138, 255});
        char matTxt[32];
        std::snprintf(matTxt, sizeof(matTxt), "%d MATERIAL", h.materials);
        UIHelper::DrawTextSmooth(matTxt, static_cast<int>(wallet.x + 38.0f), static_cast<int>(wallet.y + 9.0f), 16, {124, 255, 166, 255});

        // Owned Weapons Strip (4 slots)
        char slotTitle[40];
        std::snprintf(slotTitle, sizeof(slotTitle), "SLOT SENJATA MENGORBIT (%d / %d):",
                      static_cast<int>(h.weapons.size()), MAX_WEAPON_SLOTS);
        UIHelper::DrawTextSmooth(slotTitle, static_cast<int>(panel.x + 14.0f), static_cast<int>(panel.y + 74.0f), 13, Palette::UI_GOLD);

        for (int s = 0; s < MAX_WEAPON_SLOTS; ++s) {
            Rectangle sr{panel.x + 12.0f + s * 145.0f, panel.y + 94.0f, 137.0f, 54.0f};
            if (s < static_cast<int>(h.weapons.size())) {
                const auto& ws = h.weapons[static_cast<size_t>(s)];
                const auto& wp = GetWeaponProfile(ws.type);
                Color tCol = GetTierColor(ws.tier);
                DrawRectangleRounded(sr, 0.18f, 6, {30, 42, 62, 245});
                DrawRectangleRoundedLinesEx(sr, 0.18f, 6, 2.2f, tCol);
                DrawWeaponIcon(ws.type, {sr.x + 24.0f, sr.y + 27.0f}, 0.62f, -0.35f, wp.accentColor);
                UIHelper::DrawTextSmooth(wp.name, static_cast<int>(sr.x + 46.0f), static_cast<int>(sr.y + 10.0f), 11, WHITE);
                UIHelper::DrawTextSmooth(GetTierName(ws.tier), static_cast<int>(sr.x + 46.0f), static_cast<int>(sr.y + 28.0f), 12, tCol);
            } else {
                DrawRectangleRounded(sr, 0.18f, 6, ColorAlpha({20, 28, 42, 255}, 0.75f));
                DrawRectangleRoundedLinesEx(sr, 0.18f, 6, 1.4f, ColorAlpha(WHITE, 0.22f));
                UIHelper::DrawCenteredText("+ KOSONG", static_cast<int>(sr.x + sr.width * 0.5f),
                                           static_cast<int>(sr.y + 20.0f), 12, Palette::UI_MUTED);
            }
        }

        // 2x2 Shop Offers Grid
        for (int i = 0; i < SHOP_OFFER_COUNT; ++i) {
            const auto& offer = h.shopOffers[static_cast<size_t>(i)];
            Rectangle card = GetShopOfferCardRect(p, i);
            bool isSel = (!h.shopReady && h.shopCursor == i);
            bool isHov = (!h.shopReady && input.IsMouseHovered(card));
            bool canAfford = (h.materials >= offer.cost);
            bool isWeapon = (offer.kind == ShopOfferKind::Weapon);
            bool willMerge = isWeapon && !offer.purchased && WouldTriggerMerge(h, offer.weaponType, offer.weaponTier);
            bool slotsFullNoMerge = isWeapon && !offer.purchased && !sim_.CanAcquireWeapon(h, offer.weaponType, offer.weaponTier);

            Color bg = offer.purchased ? Color{22, 32, 44, 210}
                     : (isSel ? Color{48, 66, 98, 255} : (isHov ? Color{40, 56, 82, 255} : Color{30, 42, 62, 245}));
            Color border = offer.purchased ? ColorAlpha(Palette::UI_GREEN, 0.45f)
                         : (isSel ? Palette::UI_GOLD : (willMerge ? Palette::UI_GOLD : ColorAlpha(offer.accentColor, 0.65f)));
            UIHelper::DrawPanel(card, bg, border, 0.12f, isSel ? 3.0f : 1.8f);

            // Icon circle on top-left
            Vector2 iconC{card.x + 36.0f, card.y + 36.0f};
            DrawCircleV(iconC, 24.0f, ColorAlpha(offer.accentColor, offer.purchased ? 0.12f : 0.24f));
            if (isWeapon) {
                DrawWeaponIcon(offer.weaponType, iconC, 0.85f, -0.3f, GetWeaponProfile(offer.weaponType).accentColor);
            } else {
                DrawPassiveIcon(offer.kind, iconC, 0.90f, offer.accentColor);
            }

            // Title & Tier / Merge badge
            UIHelper::DrawOutlinedText(offer.title, static_cast<int>(card.x + 68.0f),
                                       static_cast<int>(card.y + 12.0f), 16,
                                       offer.purchased ? Palette::UI_MUTED : WHITE, Palette::INK, 1);

            if (isWeapon) {
                char subTag[32];
                std::snprintf(subTag, sizeof(subTag), "SENJATA  -  %s", GetTierName(offer.weaponTier));
                UIHelper::DrawTextSmooth(subTag, static_cast<int>(card.x + 68.0f),
                                         static_cast<int>(card.y + 34.0f), 12, GetTierColor(offer.weaponTier));
            } else {
                UIHelper::DrawTextSmooth("ITEM PASIF", static_cast<int>(card.x + 68.0f),
                                         static_cast<int>(card.y + 34.0f), 12, offer.accentColor);
            }

            // Wrapped description cleanly inside card width
            DrawWrappedText(offer.desc, card.x + 14.0f, card.y + 68.0f, card.width - 28.0f, 13,
                            offer.purchased ? Palette::UI_MUTED : Palette::UI_TEXT);

            // Special status badge on bottom-left (GABUNG TIER! / SLOT PENUH)
            if (willMerge) {
                Rectangle mb{card.x + 12.0f, card.y + card.height - 38.0f, 128.0f, 26.0f};
                DrawRectangleRounded(mb, 0.45f, 6, Palette::UI_GOLD);
                DrawRectangleRoundedLinesEx(mb, 0.45f, 6, 1.5f, Palette::INK);
                UIHelper::DrawCenteredText("GABUNG TIER!", static_cast<int>(mb.x + mb.width * 0.5f),
                                           static_cast<int>(mb.y + 6.0f), 12, Palette::INK);
            } else if (slotsFullNoMerge) {
                UIHelper::DrawTextSmooth("SLOT PENUH", static_cast<int>(card.x + 14.0f),
                                         static_cast<int>(card.y + card.height - 30.0f), 12, Palette::UI_RED);
            }

            // Price pill or TERBELI badge on bottom-right
            Rectangle priceR{card.x + card.width - 118.0f, card.y + card.height - 38.0f, 106.0f, 26.0f};
            if (offer.purchased) {
                DrawRectangleRounded(priceR, 0.40f, 6, ColorAlpha(Palette::UI_GREEN, 0.25f));
                DrawRectangleRoundedLinesEx(priceR, 0.40f, 6, 1.5f, Palette::UI_GREEN);
                UIHelper::DrawCenteredText("TERBELI!", static_cast<int>(priceR.x + priceR.width * 0.5f),
                                           static_cast<int>(priceR.y + 6.0f), 12, Palette::UI_GREEN);
            } else {
                bool buyable = canAfford && !slotsFullNoMerge;
                DrawRectangleRounded(priceR, 0.40f, 6, buyable ? Color{36, 118, 62, 255} : Color{96, 36, 44, 255});
                DrawRectangleRoundedLinesEx(priceR, 0.40f, 6, 1.5f, buyable ? Color{112, 252, 154, 255} : Palette::UI_RED);
                char pBuf[24];
                std::snprintf(pBuf, sizeof(pBuf), "%d MAT", offer.cost);
                UIHelper::DrawCenteredText(pBuf, static_cast<int>(priceR.x + priceR.width * 0.5f),
                                           static_cast<int>(priceR.y + 6.0f), 13, WHITE);
            }
        }

        // Reroll Button (cursor == 4)
        Rectangle rerollBtn = GetShopRerollRect(p);
        bool rSel = (!h.shopReady && h.shopCursor == 4);
        bool rHov = (!h.shopReady && input.IsMouseHovered(rerollBtn));
        bool canReroll = (h.materials >= h.rerollCost);
        UIHelper::DrawGlossyRect(rerollBtn,
                                 canReroll ? (rSel || rHov ? Color{176, 116, 246, 255} : Color{134, 82, 198, 255})
                                           : Color{64, 58, 76, 255},
                                 canReroll ? Color{92, 52, 148, 255} : Color{42, 38, 52, 255},
                                 rSel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.5f), 0.30f, rSel ? 3.0f : 1.8f);
        char rrBuf[32];
        std::snprintf(rrBuf, sizeof(rrBuf), "ACAK TOKO (%d MAT)", h.rerollCost);
        UIHelper::DrawCenteredOutlinedText(rrBuf, static_cast<int>(rerollBtn.x + rerollBtn.width * 0.5f),
                                           static_cast<int>(rerollBtn.y + 15.0f), 15,
                                           canReroll ? WHITE : Palette::UI_MUTED, Palette::INK, 1);

        // Ready Next Wave Button (cursor == 5)
        Rectangle readyBtn = GetShopReadyRect(p);
        bool sSel = (!h.shopReady && h.shopCursor == 5);
        bool sHov = input.IsMouseHovered(readyBtn);
        Color topC = h.shopReady ? Palette::UI_GOLD : (sSel || sHov ? Color{86, 214, 116, 255} : Color{56, 174, 86, 255});
        Color botC = h.shopReady ? Color{198, 138, 28, 255} : Color{36, 126, 60, 255};
        UIHelper::DrawGlossyRect(readyBtn, topC, botC,
                                 (sSel || h.shopReady) ? WHITE : ColorAlpha(WHITE, 0.55f), 0.30f, (sSel || h.shopReady) ? 3.0f : 1.8f);
        char readyBuf[48];
        if (h.shopReady) {
            std::snprintf(readyBuf, sizeof(readyBuf), "[SIAP!] Menunggu Rekan...");
        } else {
            std::snprintf(readyBuf, sizeof(readyBuf), "LANJUT WAVE %d!", sim_.GetCurrentWave() + 1);
        }
        UIHelper::DrawCenteredOutlinedText(readyBuf, static_cast<int>(readyBtn.x + readyBtn.width * 0.5f),
                                           static_cast<int>(readyBtn.y + 14.0f), 17, WHITE, Palette::INK, 2);

        const char* shopHint = (p == 0)
            ? "P1: WASD Pilih  |  F: Beli / Siap  |  G: Acak Toko"
            : "P2: Panah Pilih  |  K: Beli / Siap  |  L: Acak Toko";
        UIHelper::DrawCenteredText(shopHint, static_cast<int>(panel.x + panel.width * 0.5f),
                                   static_cast<int>(panel.y + panel.height - 22.0f), 12, Palette::UI_MUTED);
    }

    UIHelper::DrawCenteredText("Kedua pemain harus menekan LANJUT WAVE untuk memulai pertempuran berikutnya!",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 28, 14, Palette::UI_GOLD);
}

void BentengScene::DrawEndOverlay(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.72f));

    bool isVictory = (sim_.GetPhase() == MatchPhase::Victory);
    Rectangle modal = isVictory
        ? Rectangle{SCREEN_WIDTH * 0.5f - 350.0f, 82.0f, 700.0f, 556.0f}
        : Rectangle{SCREEN_WIDTH * 0.5f - 340.0f, 108.0f, 680.0f, 504.0f};
    Color borderCol = isVictory ? Palette::UI_GOLD : Palette::UI_RED;
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, borderCol, 0.08f, 3.0f);

    if (isVictory) {
        UIHelper::DrawCenteredOutlinedText("BENTENG SELAMAT! KEMENANGAN!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 24.0f), 32, Palette::UI_GOLD, Palette::INK, 3);
        UIHelper::DrawCenteredText("Raja Kepung berhasil dikalahkan! Tupi & Rara penjaga legendaris!",
                                   SCREEN_WIDTH / 2, static_cast<int>(modal.y + 66.0f), 16, Palette::UI_GREEN);
    } else {
        UIHelper::DrawCenteredOutlinedText("PERTAHANAN RUNTUH!", SCREEN_WIDTH / 2,
                                           static_cast<int>(modal.y + 24.0f), 34, Palette::UI_RED, Palette::INK, 3);
        const char* reason = (sim_.GetDefeatReason() == DefeatReason::FortressDestroyed)
            ? "Benteng hancur diserbu musuh - jangan lupa gunakan Aksi 2 untuk Repair!"
            : "Tupi dan Rara tumbang bersamaan - berdirilah dekat rekan untuk Revive!";
        UIHelper::DrawCenteredText(reason, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 68.0f), 15, Palette::UI_TEXT);
    }

    // Portraits + Bintang Taman reward badge on Victory!
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {SCREEN_WIDTH * 0.5f - 148.0f, modal.y + 146.0f}, 34.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH * 0.5f + 148.0f, modal.y + 146.0f}, 34.0f);
    if (isVictory && lastStarsEarned_ > 0) {
        Rectangle starPill{SCREEN_WIDTH * 0.5f - 102.0f, modal.y + 126.0f, 204.0f, 38.0f};
        UIHelper::DrawGlossyRect(starPill, {248, 198, 56, 255}, {204, 134, 24, 255}, WHITE, 0.45f, 2.2f);
        char starBuf[40];
        std::snprintf(starBuf, sizeof(starBuf), "+%d BINTANG TAMAN!", lastStarsEarned_);
        UIHelper::DrawCenteredOutlinedText(starBuf, SCREEN_WIDTH / 2, static_cast<int>(starPill.y + 10.0f),
                                           15, WHITE, Palette::INK, 1);
    }

    // Match Stats Box
    Rectangle statBox{modal.x + 42.0f, modal.y + 200.0f, modal.width - 84.0f, 94.0f};
    UIHelper::DrawPanel(statBox, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.16f, 1.8f);

    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);
    char line1[96];
    std::snprintf(line1, sizeof(line1), "Wave Dicapai: %d   |   Total Musuh Kalah: %d   |   Tim Level: %d",
                  sim_.GetCurrentWave(), sim_.GetTotalKills(), sim_.GetTeamLevel());
    char line2[96];
    std::snprintf(line2, sizeof(line2), "Tupi: %d Kills (%d Senjata)   |   Rara: %d Kills (%d Senjata)",
                  p1.kills, static_cast<int>(p1.weapons.size()),
                  p2.kills, static_cast<int>(p2.weapons.size()));
    UIHelper::DrawCenteredText(line1, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 18.0f), 16, WHITE);
    UIHelper::DrawCenteredText(line2, SCREEN_WIDTH / 2, static_cast<int>(statBox.y + 52.0f), 15, Palette::UI_GOLD);

    if (isVictory) {
        const char* opts[3] = {
            "LANJUT ENDLESS MODE (WAVE 7+)",
            "GANTI SENJATA & MAIN LAGI",
            "KEMBALI KE PLAYGROUND"
        };
        const Color cols[3] = {{186, 108, 252, 255}, Palette::UI_GREEN, Palette::TUPI_PRIMARY};
        for (int i = 0; i < 3; ++i) {
            Rectangle btn{modal.x + 110.0f, 392.0f + i * 62.0f, modal.width - 220.0f, 50.0f};
            UIHelper::DrawMenuButton(btn, opts[i], endSelection_ == i, cols[i], visualTime_);
        }
    } else {
        const char* opts[2] = {"GANTI SENJATA & MAIN LAGI", "KEMBALI KE PLAYGROUND"};
        const Color cols[2] = {Palette::UI_GREEN, Palette::TUPI_PRIMARY};
        for (int i = 0; i < 2; ++i) {
            Rectangle btn{modal.x + 110.0f, 424.0f + i * 68.0f, modal.width - 220.0f, 52.0f};
            UIHelper::DrawMenuButton(btn, opts[i], endSelection_ == i, cols[i], visualTime_);
        }
    }
}

void BentengScene::DrawWeaponIcon(WeaponType type, Vector2 center, float scale, float angleRad, Color accent) {
    float c = std::cos(angleRad);
    float s = std::sin(angleRad);
    auto rot = [&](float x, float y) -> Vector2 {
        return {center.x + (x * c - y * s) * scale, center.y + (x * s + y * c) * scale};
    };

    switch (type) {
        case WeaponType::Slingshot: {
            // Wooden Y-fork slingshot with stretchy red band & lime seed!
            Vector2 base = rot(-14.0f, 0.0f);
            Vector2 fork = rot(-2.0f, 0.0f);
            Vector2 topProng = rot(12.0f, -11.0f);
            Vector2 botProng = rot(12.0f, 11.0f);
            Vector2 pouch = rot(3.0f, 0.0f);

            DrawLineEx(base, fork, 9.0f * scale, Palette::INK);
            DrawLineEx(fork, topProng, 8.0f * scale, Palette::INK);
            DrawLineEx(fork, botProng, 8.0f * scale, Palette::INK);
            DrawLineEx(base, fork, 5.2f * scale, {168, 108, 56, 255});
            DrawLineEx(fork, topProng, 4.4f * scale, {186, 124, 66, 255});
            DrawLineEx(fork, botProng, 4.4f * scale, {186, 124, 66, 255});

            DrawLineEx(topProng, pouch, 3.0f * scale, {236, 72, 72, 255});
            DrawLineEx(botProng, pouch, 3.0f * scale, {236, 72, 72, 255});
            DrawCircleV(pouch, 6.2f * scale, Palette::INK);
            DrawCircleV(pouch, 4.4f * scale, accent);
            break;
        }

        case WeaponType::StarSMG: {
            // Chunky cartoon star-blaster SMG
            Vector2 gripA = rot(-8.0f, 2.0f);
            Vector2 gripB = rot(-12.0f, 13.0f);
            Vector2 bodyA = rot(-14.0f, -2.0f);
            Vector2 bodyB = rot(14.0f, -2.0f);
            Vector2 muzzle = rot(18.0f, -2.0f);

            DrawLineEx(gripA, gripB, 9.0f * scale, Palette::INK);
            DrawLineEx(gripA, gripB, 5.5f * scale, {68, 136, 224, 255});
            DrawLineEx(bodyA, bodyB, 14.0f * scale, Palette::INK);
            DrawLineEx(bodyA, bodyB, 10.0f * scale, accent);
            DrawCircleV(muzzle, 5.5f * scale, Palette::INK);
            DrawCircleV(muzzle, 3.6f * scale, WHITE);
            UIHelper::DrawComicStarburst(rot(-1.0f, -2.0f), 2.5f * scale, 6.5f * scale, 4, angleRad * RAD2DEG, WHITE, Palette::INK);
            break;
        }

        case WeaponType::BubbleShotgun: {
            // Chunky sky-blue twin-barrel bubble cannon
            Vector2 stock = rot(-15.0f, 4.0f);
            Vector2 mid = rot(-4.0f, 0.0f);
            Vector2 barrelEnd = rot(14.0f, -2.0f);
            DrawLineEx(stock, mid, 10.0f * scale, Palette::INK);
            DrawLineEx(stock, mid, 6.0f * scale, {184, 118, 62, 255});
            DrawLineEx(mid, barrelEnd, 15.0f * scale, Palette::INK);
            DrawLineEx(mid, barrelEnd, 10.5f * scale, accent);
            DrawCircleV(rot(17.0f, -7.0f), 5.2f * scale, ColorAlpha(WHITE, 0.85f));
            DrawCircleV(rot(19.0f, 3.0f), 4.0f * scale, ColorAlpha({140, 232, 255, 255}, 0.90f));
            break;
        }

        case WeaponType::WoodSword: {
            // Heroic cartoon wooden broadsword!
            Vector2 pommel = rot(-16.0f, 0.0f);
            Vector2 guard = rot(-6.0f, 0.0f);
            Vector2 tip = rot(20.0f, 0.0f);
            Vector2 guardTop = rot(-6.0f, -11.0f);
            Vector2 guardBot = rot(-6.0f, 11.0f);

            DrawLineEx(pommel, guard, 8.0f * scale, Palette::INK);
            DrawLineEx(pommel, guard, 4.6f * scale, {196, 86, 48, 255});
            DrawLineEx(guard, tip, 12.0f * scale, Palette::INK);
            DrawLineEx(guard, rot(16.0f, 0.0f), 7.8f * scale, {236, 192, 118, 255});
            DrawLineEx(guard, rot(16.0f, 0.0f), 2.5f * scale, WHITE);
            DrawLineEx(guardTop, guardBot, 7.5f * scale, Palette::INK);
            DrawLineEx(guardTop, guardBot, 4.2f * scale, Palette::UI_GOLD);
            break;
        }

        case WeaponType::ZapWand: {
            // Enchanted purple lightning crystal wand
            Vector2 handle = rot(-16.0f, 0.0f);
            Vector2 head = rot(10.0f, 0.0f);
            DrawLineEx(handle, head, 8.0f * scale, Palette::INK);
            DrawLineEx(handle, head, 4.5f * scale, {126, 82, 178, 255});
            DrawCircleV(rot(13.0f, 0.0f), 9.5f * scale, Palette::INK);
            DrawCircleV(rot(13.0f, 0.0f), 7.2f * scale, accent);
            UIHelper::DrawComicStarburst(rot(13.0f, 0.0f), 2.8f * scale, 7.0f * scale, 4, angleRad * RAD2DEG + 20.0f, Palette::UI_GOLD, Palette::INK);
            break;
        }

        case WeaponType::FortHammer: {
            // Heavy crimson-iron Fortress Mallet!
            Vector2 handle = rot(-16.0f, 0.0f);
            Vector2 neck = rot(9.0f, 0.0f);
            Vector2 headTop = rot(10.0f, -13.0f);
            Vector2 headBot = rot(10.0f, 13.0f);

            DrawLineEx(handle, neck, 8.0f * scale, Palette::INK);
            DrawLineEx(handle, neck, 4.6f * scale, {178, 114, 58, 255});
            DrawLineEx(headTop, headBot, 16.0f * scale, Palette::INK);
            DrawLineEx(headTop, headBot, 11.5f * scale, accent);
            DrawCircleV(rot(10.0f, -7.0f), 2.8f * scale, Palette::UI_GOLD);
            DrawCircleV(rot(10.0f, 7.0f), 2.8f * scale, Palette::UI_GOLD);
            break;
        }
    }
}

void BentengScene::DrawPassiveIcon(ShopOfferKind kind, Vector2 center, float scale, Color accent) {
    float r = 14.0f * scale;
    switch (kind) {
        case ShopOfferKind::TurboBoots:
            DrawRectangleRounded({center.x - r, center.y - r * 0.2f, r * 1.9f, r * 0.9f}, 0.4f, 4, accent);
            DrawRectangleRounded({center.x - r, center.y - r * 0.9f, r * 0.95f, r * 1.1f}, 0.35f, 4, accent);
            DrawRectangleRoundedLinesEx({center.x - r, center.y - r * 0.2f, r * 1.9f, r * 0.9f}, 0.4f, 4, 2.0f, Palette::INK);
            DrawLineEx({center.x - r - 6.0f, center.y}, {center.x - r - 1.0f, center.y}, 2.5f, Palette::UI_GOLD);
            break;
        case ShopOfferKind::PowerGlove:
            DrawCircleV(center, r * 0.95f, Palette::INK);
            DrawCircleV(center, r * 0.78f, accent);
            DrawCircleV({center.x - r * 0.3f, center.y - r * 0.3f}, r * 0.26f, ColorAlpha(WHITE, 0.55f));
            break;
        case ShopOfferKind::RapidCog:
            UIHelper::DrawComicStarburst(center, r * 0.65f, r * 1.15f, 8, 0.0f, accent, Palette::INK);
            DrawCircleV(center, r * 0.38f, Palette::UI_PANEL);
            break;
        case ShopOfferKind::CritGlasses:
            DrawCircleV({center.x - r * 0.52f, center.y}, r * 0.52f, Palette::INK);
            DrawCircleV({center.x + r * 0.52f, center.y}, r * 0.52f, Palette::INK);
            DrawCircleV({center.x - r * 0.52f, center.y}, r * 0.36f, accent);
            DrawCircleV({center.x + r * 0.52f, center.y}, r * 0.36f, accent);
            DrawLineEx({center.x - r * 0.15f, center.y}, {center.x + r * 0.15f, center.y}, 3.0f, Palette::UI_GOLD);
            break;
        case ShopOfferKind::MagnetCharm:
            DrawRing(center, r * 0.45f, r * 0.95f, 180.0f, 360.0f, 16, accent);
            DrawRectangle(static_cast<int>(center.x - r * 0.95f), static_cast<int>(center.y), static_cast<int>(r * 0.5f), static_cast<int>(r * 0.65f), WHITE);
            DrawRectangle(static_cast<int>(center.x + r * 0.45f), static_cast<int>(center.y), static_cast<int>(r * 0.5f), static_cast<int>(r * 0.65f), WHITE);
            break;
        case ShopOfferKind::FortressPlate:
            DrawPoly(center, 6, r * 1.05f, 30.0f, Palette::INK);
            DrawPoly(center, 6, r * 0.86f, 30.0f, accent);
            DrawCircleV(center, r * 0.32f, Palette::UI_GOLD);
            break;
        case ShopOfferKind::BerryHeart:
        default:
            DrawCircleV({center.x - r * 0.36f, center.y - r * 0.15f}, r * 0.52f, accent);
            DrawCircleV({center.x + r * 0.36f, center.y - r * 0.15f}, r * 0.52f, accent);
            DrawTriangle({center.x - r * 0.85f, center.y + r * 0.02f},
                         {center.x + r * 0.85f, center.y + r * 0.02f},
                         {center.x, center.y + r * 0.96f}, accent);
            break;
    }
}

void BentengScene::DrawWrappedText(const char* text, float x, float y, float maxWidth, int fontSize, Color color) {
    if (!text || text[0] == '\0') return;
    std::istringstream iss(text);
    std::string word;
    std::string line;
    float curY = y;
    int lineCount = 0;

    while (iss >> word) {
        std::string test = line.empty() ? word : (line + " " + word);
        if (UIHelper::MeasureTextSmooth(test.c_str(), fontSize) > static_cast<int>(maxWidth) && !line.empty()) {
            UIHelper::DrawTextSmooth(line.c_str(), static_cast<int>(x), static_cast<int>(curY), fontSize, color);
            curY += static_cast<float>(fontSize + 4);
            line = word;
            lineCount++;
            if (lineCount >= 2) break;
        } else {
            line = test;
        }
    }
    if (!line.empty() && lineCount < 3) {
        UIHelper::DrawTextSmooth(line.c_str(), static_cast<int>(x), static_cast<int>(curY), fontSize, color);
    }
}

} // namespace trp
