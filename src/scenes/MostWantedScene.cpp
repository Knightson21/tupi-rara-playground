#include "scenes/MostWantedScene.hpp"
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

using namespace mostwanted;

namespace {

void DrawStarShape(Vector2 c, float outerR, float innerR, int points, float rotDeg, Color fill, Color outline) {
    Vector2 pts[20];
    int total = std::min(points * 2, 20);
    for (int i = 0; i < total; ++i) {
        float ang = (rotDeg - 90.0f + i * (360.0f / static_cast<float>(total))) * DEG2RAD;
        float r = (i % 2 == 0) ? outerR : innerR;
        pts[i] = {c.x + std::cos(ang) * r, c.y + std::sin(ang) * r};
    }
    for (int i = 0; i < total; ++i) {
        int next = (i + 1) % total;
        DrawTriangle(c, pts[next], pts[i], fill);
    }
    for (int i = 0; i < total; ++i) {
        int next = (i + 1) % total;
        DrawLineEx(pts[i], pts[next], 2.0f, outline);
    }
}

void DrawSaguaroCactus(Vector2 base, float scale, float sway) {
    Color darkGreen = {58, 128, 72, 255};
    Color midGreen  = {84, 166, 94, 255};
    Color hiGreen   = {122, 202, 124, 255};
    Color shadow    = {142, 92, 52, 85};

    DrawEllipse(static_cast<int>(base.x + 4 * scale), static_cast<int>(base.y + 3 * scale),
                18.0f * scale, 6.5f * scale, shadow);

    // Main trunk
    Vector2 top = {base.x + sway * 3.0f * scale, base.y - 48.0f * scale};
    DrawLineEx(base, top, 16.0f * scale, Palette::INK);
    DrawLineEx(base, top, 12.0f * scale, darkGreen);
    DrawLineEx({base.x - 1.5f * scale, base.y}, {top.x - 1.5f * scale, top.y}, 6.0f * scale, midGreen);
    DrawCircleV(top, 8.0f * scale, Palette::INK);
    DrawCircleV(top, 6.0f * scale, midGreen);
    DrawCircleV({top.x - 1.5f * scale, top.y - 1.0f * scale}, 2.8f * scale, hiGreen);

    // Left arm
    Vector2 lStart = {base.x - 3.0f * scale + sway * 1.2f, base.y - 24.0f * scale};
    Vector2 lElbow = {lStart.x - 13.0f * scale, lStart.y};
    Vector2 lTip   = {lElbow.x, lElbow.y - 14.0f * scale};
    DrawLineEx(lStart, lElbow, 11.5f * scale, Palette::INK);
    DrawLineEx(lElbow, lTip,   11.5f * scale, Palette::INK);
    DrawLineEx(lStart, lElbow, 8.0f * scale, darkGreen);
    DrawLineEx(lElbow, lTip,   8.0f * scale, midGreen);
    DrawCircleV(lTip, 4.2f * scale, midGreen);

    // Right arm
    Vector2 rStart = {base.x + 3.0f * scale + sway * 1.5f, base.y - 30.0f * scale};
    Vector2 rElbow = {rStart.x + 12.0f * scale, rStart.y};
    Vector2 rTip   = {rElbow.x, rElbow.y - 12.0f * scale};
    DrawLineEx(rStart, rElbow, 11.0f * scale, Palette::INK);
    DrawLineEx(rElbow, rTip,   11.0f * scale, Palette::INK);
    DrawLineEx(rStart, rElbow, 7.5f * scale, darkGreen);
    DrawLineEx(rElbow, rTip,   7.5f * scale, midGreen);
    DrawCircleV(rTip, 4.0f * scale, midGreen);

    // Little pink desert blossom on top!
    DrawCircleV({top.x + 2.0f * scale, top.y - 6.0f * scale}, 3.6f * scale, {248, 122, 166, 255});
    DrawCircleV({top.x + 2.0f * scale, top.y - 6.0f * scale}, 1.5f * scale, Palette::UI_GOLD);
}

void DrawWoodenBarrel(Vector2 base, float scale) {
    DrawEllipse(static_cast<int>(base.x + 3 * scale), static_cast<int>(base.y + 4 * scale),
                16.0f * scale, 6.0f * scale, {128, 80, 44, 90});
    Rectangle body = {base.x - 13.0f * scale, base.y - 24.0f * scale, 26.0f * scale, 26.0f * scale};
    DrawRectangleRounded({body.x - 2, body.y - 2, body.width + 4, body.height + 4}, 0.35f, 8, Palette::INK);
    DrawRectangleRounded(body, 0.35f, 8, {156, 98, 52, 255});
    DrawRectangleRounded({body.x + 4 * scale, body.y + 2 * scale, body.width * 0.45f, body.height - 4 * scale},
                         0.3f, 6, {186, 124, 68, 255});
    // Iron bands
    DrawRectangle(static_cast<int>(body.x), static_cast<int>(body.y + 5 * scale),
                  static_cast<int>(body.width), static_cast<int>(3.2f * scale), {72, 76, 86, 255});
    DrawRectangle(static_cast<int>(body.x), static_cast<int>(body.y + 17 * scale),
                  static_cast<int>(body.width), static_cast<int>(3.2f * scale), {72, 76, 86, 255});
    // Top lid ellipse
    DrawEllipse(static_cast<int>(base.x), static_cast<int>(body.y + 2 * scale),
                11.5f * scale, 4.0f * scale, {198, 142, 84, 255});
    DrawEllipseLines(static_cast<int>(base.x), static_cast<int>(body.y + 2 * scale),
                     11.5f * scale, 4.0f * scale, Palette::INK);
}

} // namespace

MostWantedScene::MostWantedScene() {
    Reset();
}

void MostWantedScene::OnEnter(SceneManager& /*manager*/) {
    Reset();
}

void MostWantedScene::Reset() {
    const auto& save = SaveManager::Get();
    sim_.ResetToSaloonLobby(0, save.mostWantedUpgrades);
    particles_.Clear();
    floatingTexts_.clear();
    visualTime_ = 0.0f;
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    bossSlowMoTimer_ = 0.0f;
    confettiTimer_ = 0.0f;
    menuInputGuard_ = 0.25f;
    endInputGuard_ = 0.0f;
    waveBannerTimer_ = 0.0f;
    resultRecorded_ = false;
    newBountyRecord_ = false;
    lastStarsEarned_ = 0;
    prevPhase_ = MatchPhase::SaloonLobby;
    saloonUpgradeCursor_ = 0;
    endSelection_ = 0;
}

void MostWantedScene::QuickShowLobbyWithGold(long long bonusGold) {
    Reset();
    auto& save = SaveManager::GetMutable();
    if (save.mostWantedGold < bonusGold) {
        save.mostWantedGold = bonusGold;
    }
    if (save.mostWantedBestBounty < 14500) {
        save.mostWantedBestBounty = 14500;
    }
    if (save.mostWantedUpgrades[0] == 0) save.mostWantedUpgrades[0] = 2;
    if (save.mostWantedUpgrades[1] == 0) save.mostWantedUpgrades[1] = 1;
    if (save.mostWantedUpgrades[6] == 0) save.mostWantedUpgrades[6] = 2;
    sim_.ApplyMetaUpgrades(save.mostWantedUpgrades);
}

void MostWantedScene::QuickStartWave(int wave, bool triggerHighNoon) {
    const auto& save = SaveManager::Get();
    sim_.Reset(2026u + static_cast<uint32_t>(wave * 17),
               CowboyWeapon::TwinRevolver,
               CowboyWeapon::CowboyShotgun,
               save.mostWantedUpgrades);
    sim_.JumpToWave(wave);
    auto& p1 = sim_.GetHeroMutable(PlayerId::Tupi);
    auto& p2 = sim_.GetHeroMutable(PlayerId::Rara);
    sim_.ApplyRelicToHero(p1, RelicType::Multishot);
    sim_.ApplyRelicToHero(p1, RelicType::Ricochet);
    sim_.ApplyRelicToHero(p1, RelicType::AutoTurret);
    sim_.ApplyRelicToHero(p2, RelicType::ExplosiveCrit);
    sim_.ApplyRelicToHero(p2, RelicType::ChainZap);

    // Position heroes cleanly near center-left and plant P1 for Focus showcase!
    p1.pos = {470.0f, 360.0f};
    p2.pos = {565.0f, 415.0f};
    p1.isFocused = true;
    p1.focusRamp = 1.0f;
    p2.isFocused = true;
    p2.focusRamp = 0.85f;

    // Spawn lively Wild West showdown around the arena
    sim_.SpawnEnemyDirect(EnemyType::Bandit, {820.0f, 250.0f});
    sim_.SpawnEnemyDirect(EnemyType::Bandit, {860.0f, 470.0f});
    sim_.SpawnEnemyDirect(EnemyType::Gunslinger, {920.0f, 310.0f});
    sim_.SpawnEnemyDirect(EnemyType::Bomber, {880.0f, 430.0f});
    sim_.SpawnEnemyDirect(EnemyType::Marshal, {980.0f, 240.0f});
    sim_.SpawnPickupDirect(BountyPickup::Kind::Coin, {650.0f, 330.0f}, 25);
    sim_.SpawnPickupDirect(BountyPickup::Kind::ExpStar, {690.0f, 390.0f}, 4);
    sim_.SpawnPickupDirect(BountyPickup::Kind::RelicChest, {720.0f, 490.0f}, 1);

    if (triggerHighNoon) {
        sim_.SetHighNoonMeter(HIGH_NOON_MAX);
        OutlawCommand p1Cmd{};
        p1Cmd.specialPressed = true;
        OutlawCommand p2Cmd{};
        sim_.Update(0.05f, p1Cmd, p2Cmd);
    } else {
        sim_.SetHighNoonMeter(82.0f);
        // Step a few ticks so bullets, dynamite telegraphs, & focus glow populate cleanly!
        OutlawCommand idle{};
        for (int i = 0; i < 18; ++i) {
            sim_.Update(1.0f / 60.0f, idle, idle);
            ProcessSimEvents();
            particles_.Update(1.0f / 60.0f);
        }
    }

    waveBannerTimer_ = 0.0f; // Keep top clear for clean boss combat screenshot
    prevPhase_ = MatchPhase::Playing;
    resultRecorded_ = false;
}

void MostWantedScene::QuickOpenDraft() {
    QuickStartWave(3, false);
    sim_.OpenDraftForShowcase();
    prevPhase_ = MatchPhase::LevelUpDraft;
    menuInputGuard_ = 0.0f;
}

void MostWantedScene::RecordRunResults(SceneManager& manager, bool victory) {
    if (resultRecorded_) return;
    resultRecorded_ = true;

    const long long prevBest = SaveManager::Get().mostWantedBestBounty;
    newBountyRecord_ = (sim_.GetRunBounty() > prevBest);
    SaveManager::AddMostWantedProgress(sim_.GetRunGoldEarned(), sim_.GetRunBounty());

    if (victory) {
        manager.RecordBentengWin(); // Preserves backwards-compatible trophy & stat slot!
        lastStarsEarned_ = manager.GetLastStarsEarned();
        AudioManager::PlaySfx(SfxType::MatchVictory);
        confettiTimer_ = 3.2f;
    } else {
        lastStarsEarned_ = 0;
        AudioManager::PlaySfx(SfxType::UiBack);
    }
    endSelection_ = 0;
    endInputGuard_ = 0.45f;
}

void MostWantedScene::UpdateSaloonLobby(const InputManager& input, SceneManager& manager) {
    // Allow ESC / Back to return cleanly to Playground Hub
    Rectangle backBtn = {24.0f, 22.0f, 168.0f, 44.0f};
    if (menuInputGuard_ <= 0.0f &&
        (IsKeyPressed(KEY_ESCAPE) || input.IsMouseClicked(backBtn))) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    // Mouse weapon clicks for P1 & P2
    for (int p = 0; p < PLAYER_COUNT; ++p) {
        auto& hero = sim_.GetHeroMutable(static_cast<PlayerId>(p));
        float rowY = (p == 0) ? 162.0f : 416.0f;
        for (int w = 0; w < WEAPON_COUNT; ++w) {
            Rectangle card = {38.0f + w * 142.0f, rowY, 134.0f, 186.0f};
            if (menuInputGuard_ <= 0.0f && input.IsMouseClicked(card)) {
                hero.weaponCursor = w;
                hero.weapon = static_cast<CowboyWeapon>(w);
                hero.lobbyReady = true;
                AudioManager::PlaySfx(SfxType::UiConfirm);
            }
        }
    }

    // Keyboard & Mouse navigation for the 8 Permanent Saloon Upgrades!
    if (IsKeyPressed(KEY_Q)) {
        saloonUpgradeCursor_ = (saloonUpgradeCursor_ + META_UPGRADE_COUNT - 1) % META_UPGRADE_COUNT;
        AudioManager::PlaySfx(SfxType::UiMove);
    }
    if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_TAB)) {
        saloonUpgradeCursor_ = (saloonUpgradeCursor_ + 1) % META_UPGRADE_COUNT;
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    auto tryBuyUpgrade = [&](int idx) {
        if (idx < 0 || idx >= META_UPGRADE_COUNT) return;
        const auto& save = SaveManager::Get();
        const int curLv = save.mostWantedUpgrades[static_cast<size_t>(idx)];
        if (curLv >= META_MAX_LEVEL) {
            AudioManager::PlaySfx(SfxType::UiBack);
            return;
        }
        const long long cost = GetMetaUpgradeCost(static_cast<MetaUpgradeId>(idx), curLv);
        if (SaveManager::BuyMostWantedUpgrade(idx, cost, META_MAX_LEVEL)) {
            sim_.ApplyMetaUpgrades(SaveManager::Get().mostWantedUpgrades);
            AudioManager::PlaySfx(SfxType::LevelUp);
            // Celebratory gold sparks on upgrade card!
            int col = idx % 2;
            int row = idx / 2;
            Vector2 fxPos = {792.0f + col * 296.0f, 206.0f + row * 114.0f};
            particles_.EmitBurst(fxPos, Palette::UI_GOLD, 16, 65.0f, 190.0f, 3.0f, 6.0f, 0.45f, ParticleShape::Star);
        } else {
            AudioManager::PlaySfx(SfxType::UiBack);
        }
    };

    if (menuInputGuard_ <= 0.0f && (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_U))) {
        tryBuyUpgrade(saloonUpgradeCursor_);
    }

    for (int i = 0; i < META_UPGRADE_COUNT; ++i) {
        int col = i % 2;
        int row = i / 2;
        Rectangle card = {652.0f + col * 298.0f, 158.0f + row * 114.0f, 288.0f, 104.0f};
        if (input.IsMouseHovered(card) && input.IsMouseMoved()) {
            saloonUpgradeCursor_ = i;
        }
        if (menuInputGuard_ <= 0.0f && input.IsMouseClicked(card)) {
            saloonUpgradeCursor_ = i;
            tryBuyUpgrade(i);
        }
    }

    // Start Run button (Mouse click or ENTER)
    Rectangle startBtn = {430.0f, 642.0f, 420.0f, 56.0f};
    if (menuInputGuard_ <= 0.0f &&
        (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || input.IsMouseClicked(startBtn))) {
        sim_.StartRunFromLobby();
        AudioManager::PlaySfx(SfxType::AttractionEnter);
    }
}

void MostWantedScene::UpdateRelicDraft(const InputManager& input) {
    if (menuInputGuard_ > 0.0f) return;

    const bool enterConfirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);

    for (int p = 0; p < PLAYER_COUNT; ++p) {
        const PlayerId pid = static_cast<PlayerId>(p);
        auto& hero = sim_.GetHeroMutable(pid);
        if (hero.draftPicked) continue;

        float panelX = (p == 0) ? 44.0f : 664.0f;
        for (int c = 0; c < DRAFT_CHOICE_COUNT; ++c) {
            Rectangle card = {panelX + 18.0f, 174.0f + c * 144.0f, 536.0f, 128.0f};
            if (input.IsMouseHovered(card) && input.IsMouseMoved()) {
                hero.draftCursor = c;
            }
            if (input.IsMouseClicked(card)) {
                if (sim_.PickDraftChoice(pid, c)) {
                    AudioManager::PlaySfx(SfxType::LevelUp);
                }
                return;
            }
        }

        if (enterConfirm) {
            if (sim_.PickDraftChoice(pid, hero.draftCursor)) {
                AudioManager::PlaySfx(SfxType::LevelUp);
            }
            if (sim_.GetPhase() != MatchPhase::LevelUpDraft) return;
        }
    }
}

void MostWantedScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    if (endInputGuard_ > 0.0f) return;

    const bool isVictory = (sim_.GetPhase() == MatchPhase::Victory);
    const int optCount = isVictory ? 4 : 3;

    if (input.IsAnyUpPressed()) {
        endSelection_ = (endSelection_ + optCount - 1) % optCount;
        AudioManager::PlaySfx(SfxType::UiMove);
    }
    if (input.IsAnyDownPressed()) {
        endSelection_ = (endSelection_ + 1) % optCount;
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    auto triggerChoice = [&](int choice) {
        if (isVictory) {
            if (choice == 0) {
                AudioManager::PlaySfx(SfxType::AttractionEnter);
                resultRecorded_ = false;
                sim_.ContinueEndlessMode();
                waveBannerTitle_ = "MODE ENDLESS BURONAN!";
                waveBannerSub_ = "Kejar Bounty Tanpa Batas - $100,000+!";
                waveBannerColor_ = {255, 198, 64, 255};
                waveBannerTimer_ = 2.6f;
            } else if (choice == 1) {
                AudioManager::PlaySfx(SfxType::UiConfirm);
                Reset();
            } else if (choice == 2) {
                AudioManager::PlaySfx(SfxType::UiConfirm);
                auto p1W = sim_.GetHero(PlayerId::Tupi).weapon;
                auto p2W = sim_.GetHero(PlayerId::Rara).weapon;
                sim_.Reset(0, p1W, p2W, SaveManager::Get().mostWantedUpgrades);
                resultRecorded_ = false;
                prevPhase_ = MatchPhase::Playing;
            } else {
                AudioManager::PlaySfx(SfxType::UiBack);
                manager.RequestSceneChange(SceneType::Hub);
            }
        } else {
            if (choice == 0) {
                AudioManager::PlaySfx(SfxType::UiConfirm);
                Reset(); // Return straight to Saloon Upgrade Tree to spend newly earned $!
            } else if (choice == 1) {
                AudioManager::PlaySfx(SfxType::UiConfirm);
                auto p1W = sim_.GetHero(PlayerId::Tupi).weapon;
                auto p2W = sim_.GetHero(PlayerId::Rara).weapon;
                sim_.Reset(0, p1W, p2W, SaveManager::Get().mostWantedUpgrades);
                resultRecorded_ = false;
                prevPhase_ = MatchPhase::Playing;
            } else {
                AudioManager::PlaySfx(SfxType::UiBack);
                manager.RequestSceneChange(SceneType::Hub);
            }
        }
    };

    float btnStartY = isVictory ? 464.0f : 492.0f;
    float btnGap = 52.0f;
    for (int i = 0; i < optCount; ++i) {
        Rectangle btn = {448.0f, btnStartY + i * btnGap, 384.0f, 44.0f};
        if (input.IsMouseHovered(btn) && input.IsMouseMoved()) {
            endSelection_ = i;
        }
        if (input.IsMouseClicked(btn)) {
            triggerChoice(i);
            return;
        }
    }

    if (input.IsAnyConfirmPressed() || IsKeyPressed(KEY_ENTER)) {
        triggerChoice(endSelection_);
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

void MostWantedScene::ProcessSimEvents() {
    for (const auto& ev : sim_.GetFrameEvents()) {
        switch (ev.type) {
            case SimEventType::ShotFired:
                if (ev.value == 1) {
                    AudioManager::PlaySfx(SfxType::CowClash);
                } else {
                    AudioManager::PlaySfx(SfxType::LaserPew);
                }
                break;

            case SimEventType::EnemyHit:
                particles_.EmitBurst(ev.pos, {255, 224, 130, 255}, 4, 45.0f, 125.0f, 2.0f, 3.5f, 0.20f);
                if (ev.value > 0) {
                    FloatingText ft;
                    ft.pos = {ev.pos.x + static_cast<float>((ev.value * 7) % 15 - 7), ev.pos.y - 16.0f};
                    ft.vel = {0.0f, -42.0f};
                    ft.text = TextFormat("%d", ev.value);
                    ft.color = WHITE;
                    ft.fontSize = 15;
                    ft.life = 0.45f;
                    ft.maxLife = 0.45f;
                    floatingTexts_.push_back(ft);
                }
                break;

            case SimEventType::EnemyCrit: {
                AudioManager::PlaySfx(SfxType::EnemyHit);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 9, 60.0f, 175.0f, 2.5f, 5.0f, 0.28f, ParticleShape::Star);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 22.0f};
                ft.vel = {0.0f, -62.0f};
                ft.text = TextFormat("CRIT %d!", ev.value);
                ft.color = {255, 222, 68, 255};
                ft.fontSize = 20;
                ft.life = 0.68f;
                ft.maxLife = 0.68f;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::EnemyKilled:
                AudioManager::PlaySfx(SfxType::EnemyPop);
                if (ev.enemyType == EnemyType::Boss) {
                    particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 48, 80.0f, 320.0f, 4.0f, 8.5f, 0.95f, ParticleShape::Star);
                    particles_.EmitBurst(ev.pos, {245, 92, 68, 255}, 28, 60.0f, 240.0f, 3.5f, 6.5f, 0.75f);
                    shakeTimer_ = 0.45f;
                    shakeIntensity_ = 12.0f;
                    bossSlowMoTimer_ = 0.75f;
                    FloatingText ft;
                    ft.pos = {ev.pos.x, ev.pos.y - 36.0f};
                    ft.vel = {0.0f, -35.0f};
                    ft.text = TextFormat("BOSS TUMBANG! +%s", FormatMoney(ev.value).c_str());
                    ft.color = Palette::UI_GOLD;
                    ft.fontSize = 24;
                    ft.life = 1.4f;
                    ft.maxLife = 1.4f;
                    floatingTexts_.push_back(ft);
                } else {
                    particles_.EmitBurst(ev.pos, {246, 152, 74, 255}, 12, 50.0f, 165.0f, 2.5f, 5.2f, 0.36f);
                }
                break;

            case SimEventType::DynamiteExploded:
                AudioManager::PlaySfx(SfxType::BarnImpact);
                particles_.EmitBurst(ev.pos, {255, 118, 46, 255}, 24, 75.0f, 240.0f, 3.5f, 7.5f, 0.48f);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 12, 45.0f, 155.0f, 2.5f, 5.2f, 0.36f, ParticleShape::Star);
                shakeTimer_ = std::max(shakeTimer_, 0.22f);
                shakeIntensity_ = std::max(shakeIntensity_, 7.0f);
                break;

            case SimEventType::PlayerHurt:
                AudioManager::PlaySfx(SfxType::HeroHurt);
                particles_.EmitBurst(ev.pos, {245, 78, 86, 255}, 12, 60.0f, 170.0f, 2.5f, 5.2f, 0.34f);
                shakeTimer_ = std::max(shakeTimer_, 0.18f);
                shakeIntensity_ = std::max(shakeIntensity_, 6.0f);
                break;

            case SimEventType::PlayerDowned: {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 26.0f};
                ft.vel = {0.0f, -26.0f};
                ft.text = (ev.actor == PlayerId::Tupi) ? "TUPI PINGSAN! BANTU!" : "RARA PINGSAN! BANTU!";
                ft.color = {255, 110, 110, 255};
                ft.fontSize = 19;
                ft.life = 1.4f;
                ft.maxLife = 1.4f;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::PlayerRevived: {
                AudioManager::PlaySfx(SfxType::ReviveChime);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 26, 70.0f, 230.0f, 3.0f, 6.5f, 0.65f, ParticleShape::Star);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 30.0f};
                ft.vel = {0.0f, -45.0f};
                ft.text = "BANGKIT! +30% HIGH NOON!";
                ft.color = {112, 245, 152, 255};
                ft.fontSize = 20;
                ft.life = 1.1f;
                ft.maxLife = 1.1f;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::PlayerDashed:
                AudioManager::PlaySfx(SfxType::PlayerDash);
                particles_.EmitBurst(ev.pos, {242, 198, 128, 255}, 9, 35.0f, 120.0f, 2.5f, 4.8f, 0.28f);
                break;

            case SimEventType::CoinCollected:
                AudioManager::PlaySfx(SfxType::GemCollect);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 5, 30.0f, 90.0f, 2.0f, 3.5f, 0.22f, ParticleShape::Star);
                break;

            case SimEventType::ChestCollected: {
                AudioManager::PlaySfx(SfxType::KeyChime);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 22, 60.0f, 210.0f, 3.0f, 6.2f, 0.55f, ParticleShape::Star);
                FloatingText ft;
                ft.pos = {ev.pos.x, ev.pos.y - 24.0f};
                ft.vel = {0.0f, -42.0f};
                ft.text = "PETI RELIC BURONAN!";
                ft.color = Palette::UI_GOLD;
                ft.fontSize = 20;
                ft.life = 1.0f;
                ft.maxLife = 1.0f;
                floatingTexts_.push_back(ft);
                break;
            }

            case SimEventType::LevelUp:
                AudioManager::PlaySfx(SfxType::LevelUp);
                break;

            case SimEventType::WaveCleared:
                AudioManager::PlaySfx(SfxType::LevelClear);
                waveBannerTitle_ = TextFormat("WAVE %d - BURONAN MENINGKAT!", ev.value);
                waveBannerSub_ = (ev.value == 3 || ev.value == 5 || ev.value == 7)
                                     ? "SIAGA! BOSS WANTED AKAN MUNCUL!"
                                     : "Berdiri diam untuk FOCUS RAPID-FIRE 2.2x!";
                waveBannerColor_ = Palette::UI_GOLD;
                waveBannerTimer_ = 2.4f;
                break;

            case SimEventType::BossSpawned:
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.40f;
                shakeIntensity_ = 9.0f;
                waveBannerTitle_ = TextFormat("WANTED BOSS: %s!", GetBossDisplayName(ev.bossKind));
                waveBannerSub_ = TextFormat("Hadiah Buronan %s - Hati-hati Tembakan!",
                                            FormatMoney(ev.value).c_str());
                waveBannerColor_ = {255, 114, 92, 255};
                waveBannerTimer_ = 3.2f;
                break;

            case SimEventType::HighNoonTriggered:
                AudioManager::PlaySfx(SfxType::WhipCrack);
                particles_.EmitBurst(ev.pos, Palette::UI_GOLD, 34, 90.0f, 300.0f, 3.5f, 7.0f, 0.72f, ParticleShape::Star);
                shakeTimer_ = 0.35f;
                shakeIntensity_ = 9.5f;
                waveBannerTitle_ = "HIGH NOON! DUET 2P AKTIF!";
                waveBannerSub_ = "Musuh Slow-Mo 0.35x | 3x Rapid-Fire CRIT 100% | +25 HP!";
                waveBannerColor_ = {255, 224, 92, 255};
                waveBannerTimer_ = 2.3f;
                break;

            case SimEventType::RelicPicked:
                AudioManager::PlaySfx(SfxType::UiConfirm);
                break;
        }
    }
    sim_.ClearFrameEvents();
}

void MostWantedScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    menuInputGuard_ = std::max(0.0f, menuInputGuard_ - dt);
    endInputGuard_  = std::max(0.0f, endInputGuard_ - dt);
    waveBannerTimer_ = std::max(0.0f, waveBannerTimer_ - dt);
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);

    // Boss death slow-mo feel
    float simDt = dt;
    if (bossSlowMoTimer_ > 0.0f) {
        bossSlowMoTimer_ = std::max(0.0f, bossSlowMoTimer_ - dt);
        simDt = dt * 0.30f;
    }

    // Build OutlawCommands from P1 & P2 inputs
    auto buildCmd = [&](PlayerId pid) {
        const auto& st = input.GetState(pid);
        OutlawCommand cmd{};
        cmd.move = st.move;
        cmd.dashPressed = st.action1Pressed;
        cmd.specialPressed = st.action2Pressed;
        cmd.specialHeld = st.action2Down;
        cmd.leftPressed = st.leftPressed;
        cmd.rightPressed = st.rightPressed;
        cmd.upPressed = st.upPressed;
        cmd.downPressed = st.downPressed;
        cmd.confirmPressed = st.action1Pressed;
        cmd.cancelPressed = st.action2Pressed || st.cancelPressed;
        return cmd;
    };

    const OutlawCommand p1Cmd = buildCmd(PlayerId::Tupi);
    const OutlawCommand p2Cmd = buildCmd(PlayerId::Rara);

    const MatchPhase phase = sim_.GetPhase();
    if (phase == MatchPhase::SaloonLobby) {
        UpdateSaloonLobby(input, manager);
        if (sim_.GetPhase() == MatchPhase::SaloonLobby && menuInputGuard_ <= 0.0f) {
            sim_.Update(simDt, p1Cmd, p2Cmd);
        }
    } else if (phase == MatchPhase::LevelUpDraft) {
        UpdateRelicDraft(input);
        if (sim_.GetPhase() == MatchPhase::LevelUpDraft && menuInputGuard_ <= 0.0f) {
            sim_.Update(simDt, p1Cmd, p2Cmd);
        }
    } else if (phase == MatchPhase::Victory || phase == MatchPhase::Defeat) {
        RecordRunResults(manager, phase == MatchPhase::Victory);
        UpdateEndMenu(input, manager);
        if (confettiTimer_ > 0.0f) {
            confettiTimer_ -= dt;
            if (static_cast<int>(visualTime_ * 30.0f) % 3 == 0) {
                Vector2 cPos = {140.0f + static_cast<float>(GetRandomValue(0, 1000)), 40.0f};
                Color cCol = (GetRandomValue(0, 1) == 0) ? Palette::UI_GOLD : Palette::RARA_PRIMARY;
                particles_.EmitBurst(cPos, cCol, 4, 40.0f, 130.0f, 3.5f, 6.0f, 1.1f, ParticleShape::Star);
            }
        }
    } else {
        sim_.Update(simDt, p1Cmd, p2Cmd);
    }

    ProcessSimEvents();

    // Phase transition hook (e.g. Lobby -> Playing, Playing -> LevelUpDraft)
    if (prevPhase_ != sim_.GetPhase()) {
        if (prevPhase_ == MatchPhase::SaloonLobby && sim_.GetPhase() == MatchPhase::Playing) {
            waveBannerTitle_ = "WAVE 1 - PERBURUAN DIMULAI!";
            waveBannerSub_ = "Gerak untuk hindar, BERDIRI DIAM untuk FOCUS RAPID-FIRE 2.2x!";
            waveBannerColor_ = Palette::UI_GOLD;
            waveBannerTimer_ = 2.8f;
        } else if (sim_.GetPhase() == MatchPhase::LevelUpDraft) {
            menuInputGuard_ = 0.20f;
        } else if (sim_.GetPhase() == MatchPhase::Victory) {
            RecordRunResults(manager, true);
        } else if (sim_.GetPhase() == MatchPhase::Defeat) {
            RecordRunResults(manager, false);
        }
        prevPhase_ = sim_.GetPhase();
    }

    // Update particles & floating combat numbers
    particles_.Update(dt);
    for (auto& ft : floatingTexts_) {
        ft.pos.x += ft.vel.x * dt;
        ft.pos.y += ft.vel.y * dt;
        ft.vel.y *= (1.0f - 2.2f * dt);
        ft.life -= dt;
    }
    floatingTexts_.erase(
        std::remove_if(floatingTexts_.begin(), floatingTexts_.end(),
                       [](const FloatingText& ft) { return ft.life <= 0.0f; }),
        floatingTexts_.end());
}

void MostWantedScene::DrawArena() const {
    // 1. Sun-baked Wild West desert terracotta base
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                           {232, 184, 114, 255}, {204, 138, 76, 255});

    // Subtle organic sandy dunes & sunlit dust patches
    static const Vector2 sandPatches[8] = {
        {210, 210}, {520, 180}, {960, 220}, {1120, 420},
        {320, 480}, {680, 380}, {880, 560}, {180, 540}
    };
    for (int i = 0; i < 8; ++i) {
        Color col = (i % 2 == 0) ? Color{242, 198, 132, 85} : Color{186, 122, 64, 65};
        DrawEllipse(static_cast<int>(sandPatches[i].x), static_cast<int>(sandPatches[i].y),
                    135.0f + (i % 3) * 35.0f, 52.0f + (i % 2) * 18.0f, col);
    }

    // Curved wagon wheel tracks across the town square
    for (int s = 0; s < 22; ++s) {
        float x0 = 40.0f + s * 56.0f;
        float x1 = x0 + 56.0f;
        float y0 = 365.0f + std::sin(x0 * 0.005f) * 38.0f;
        float y1 = 365.0f + std::sin(x1 * 0.005f) * 38.0f;
        DrawLineEx({x0, y0 - 16.0f}, {x1, y1 - 16.0f}, 4.0f, {168, 108, 56, 70});
        DrawLineEx({x0, y0 + 16.0f}, {x1, y1 + 16.0f}, 4.0f, {168, 108, 56, 70});
    }

    // 2. Top Wild West Saloon Boardwalk & Rustic Town Facade (above ARENA_TOP=84)
    DrawRectangle(0, 62, SCREEN_WIDTH, 28, {126, 76, 42, 255});
    DrawRectangle(0, 64, SCREEN_WIDTH, 18, {168, 108, 60, 255});
    for (int px = 0; px < SCREEN_WIDTH; px += 48) {
        DrawLineEx({static_cast<float>(px), 64.0f}, {static_cast<float>(px), 90.0f}, 2.0f, {104, 60, 32, 170});
    }
    DrawLineEx({0.0f, 90.0f}, {static_cast<float>(SCREEN_WIDTH), 90.0f}, 3.0f, Palette::INK);

    // Hitching posts & glowing western lanterns along top boardwalk
    for (int lx = 150; lx <= 1130; lx += 245) {
        DrawRectangle(lx - 4, 62, 8, 28, {92, 52, 28, 255});
        float glowPulse = 0.85f + 0.15f * std::sin(visualTime_ * 4.5f + lx * 0.02f);
        DrawCircle(lx, 78, 20.0f * glowPulse, {255, 194, 72, 48});
        DrawCircle(lx, 78, 6.0f, {255, 224, 118, 255});
        DrawCircleLines(lx, 78, 6.0f, Palette::INK);
    }

    // Perimeter wooden corral fence (left, right, bottom)
    Color fenceWood = {148, 88, 46, 255};
    Color fenceHi   = {186, 120, 68, 255};
    DrawRectangle(8, 88, 14, 574, Palette::INK);
    DrawRectangle(10, 90, 10, 570, fenceWood);
    DrawRectangle(SCREEN_WIDTH - 22, 88, 14, 574, Palette::INK);
    DrawRectangle(SCREEN_WIDTH - 20, 90, 10, 570, fenceWood);
    DrawRectangle(10, 650, SCREEN_WIDTH - 20, 12, Palette::INK);
    DrawRectangle(12, 652, SCREEN_WIDTH - 24, 8, fenceHi);

    // Decorative Wild West cacti & wooden barrels near corners (kept outside hero pathing!)
    float sway = std::sin(visualTime_ * 1.9f);
    DrawSaguaroCactus({64.0f, 152.0f}, 0.92f, sway);
    DrawSaguaroCactus({1212.0f, 162.0f}, 0.88f, -sway);
    DrawSaguaroCactus({62.0f, 616.0f}, 0.85f, sway * 0.8f);
    DrawSaguaroCactus({1214.0f, 610.0f}, 0.95f, -sway * 0.8f);
    DrawWoodenBarrel({106.0f, 118.0f}, 0.9f);
    DrawWoodenBarrel({1174.0f, 118.0f}, 0.9f);

    // Gently rolling cartoon tumbleweed drifting across the desert!
    float twX = std::fmod(visualTime_ * 42.0f, 1360.0f) - 40.0f;
    float twY = 595.0f - std::abs(std::sin(visualTime_ * 3.2f)) * 12.0f;
    DrawEllipse(static_cast<int>(twX), 605, 13.0f, 4.5f, {128, 80, 44, 65});
    float twRot = visualTime_ * 4.5f;
    DrawCircleLines(static_cast<int>(twX), static_cast<int>(twY), 11.0f, {158, 106, 52, 165});
    for (int i = 0; i < 4; ++i) {
        float a = twRot + i * 0.78f;
        DrawLineEx({twX - std::cos(a) * 9.0f, twY - std::sin(a) * 9.0f},
                   {twX + std::cos(a) * 9.0f, twY + std::sin(a) * 9.0f},
                   1.8f, {136, 86, 40, 145});
    }

    // Center Town Sheriff Star emblem subtly inlaid into the dusty square
    DrawStarShape({640.0f, 368.0f}, 68.0f, 30.0f, 6, 0.0f, {192, 134, 72, 42}, {154, 100, 48, 60});
}

void MostWantedScene::DrawDynamiteAndFire() const {
    // FireDash burning oil/fire pools
    for (const auto& fp : sim_.GetFirePools()) {
        float ratio = std::clamp(fp.life / 2.4f, 0.0f, 1.0f);
        float pulse = 0.90f + 0.12f * std::sin(visualTime_ * 14.0f + fp.pos.x * 0.05f);
        DrawCircleV(fp.pos, fp.radius * pulse, {245, 96, 36, static_cast<unsigned char>(115 * ratio)});
        DrawCircleV(fp.pos, fp.radius * 0.62f * pulse, {255, 198, 56, static_cast<unsigned char>(155 * ratio)});
        DrawCircleLines(static_cast<int>(fp.pos.x), static_cast<int>(fp.pos.y),
                        fp.radius * pulse, {255, 224, 108, static_cast<unsigned char>(180 * ratio)});
    }

    // Telegraphed Bomber/Boss Dynamite Hazards!
    for (const auto& dh : sim_.GetDynamiteHazards()) {
        float progress = 1.0f - std::clamp(dh.fuse / std::max(0.01f, dh.maxFuse), 0.0f, 1.0f);
        Color ringCol = {245, 58, 58, 220};
        DrawCircleV(dh.pos, dh.radius, {245, 62, 54, 42});
        DrawCircleV(dh.pos, dh.radius * progress, {255, 96, 48, static_cast<unsigned char>(65 + 110 * progress)});
        DrawCircleLines(static_cast<int>(dh.pos.x), static_cast<int>(dh.pos.y), dh.radius, ringCol);
        DrawCircleLines(static_cast<int>(dh.pos.x), static_cast<int>(dh.pos.y), dh.radius - 2.0f, ringCol);

        // Red dynamite stick + sparkling fuse at center
        float wobble = std::sin(visualTime_ * 28.0f) * 3.0f;
        Rectangle stick = {dh.pos.x - 10.0f, dh.pos.y - 5.0f + wobble * 0.3f, 20.0f, 10.0f};
        DrawRectangleRounded({stick.x - 2, stick.y - 2, stick.width + 4, stick.height + 4}, 0.3f, 6, Palette::INK);
        DrawRectangleRounded(stick, 0.3f, 6, {226, 48, 48, 255});
        DrawRectangle(static_cast<int>(dh.pos.x - 2), static_cast<int>(stick.y), 4, 10, {48, 48, 56, 255});
        // Glowing spark at fuse tip
        Vector2 sparkPos = {dh.pos.x + 14.0f, dh.pos.y - 7.0f + wobble * 0.5f};
        DrawLineEx({dh.pos.x + 10.0f, dh.pos.y}, sparkPos, 2.0f, {228, 212, 182, 255});
        DrawCircleV(sparkPos, 4.5f + progress * 3.0f, Palette::UI_GOLD);
        DrawCircleV(sparkPos, 2.2f, WHITE);
    }
}

void MostWantedScene::DrawPickups() const {
    for (const auto& pk : sim_.GetPickups()) {
        float bob = std::sin(visualTime_ * 5.2f + pk.pos.x * 0.05f) * 3.0f;
        Vector2 p = {pk.pos.x, pk.pos.y + bob};
        DrawEllipse(static_cast<int>(pk.pos.x), static_cast<int>(pk.pos.y + 8.0f), 8.0f, 3.5f, {120, 74, 38, 95});

        switch (pk.kind) {
            case BountyPickup::Kind::Coin:
                DrawCircleV(p, 8.5f, Palette::INK);
                DrawCircleV(p, 6.8f, {248, 198, 48, 255});
                DrawCircleV({p.x - 1.5f, p.y - 1.5f}, 3.0f, {255, 240, 148, 255});
                UIHelper::DrawCenteredText("$", static_cast<int>(p.x), static_cast<int>(p.y - 6.0f), 11, {128, 76, 16, 255});
                break;

            case BountyPickup::Kind::ExpStar:
                DrawStarShape(p, 9.5f, 4.6f, 5, visualTime_ * 45.0f, {96, 224, 255, 255}, Palette::INK);
                break;

            case BountyPickup::Kind::RelicChest: {
                float glow = 18.0f + 4.0f * std::sin(visualTime_ * 6.0f);
                DrawCircleV(p, glow, {255, 206, 66, 75});
                Rectangle box = {p.x - 14.0f, p.y - 10.0f, 28.0f, 20.0f};
                DrawRectangleRounded({box.x - 2, box.y - 2, box.width + 4, box.height + 4}, 0.22f, 6, Palette::INK);
                DrawRectangleRounded(box, 0.22f, 6, {168, 92, 42, 255});
                DrawRectangle(static_cast<int>(box.x), static_cast<int>(p.y - 2), 28, 4, Palette::UI_GOLD);
                DrawCircleV({p.x, p.y}, 4.0f, Palette::UI_GOLD);
                UIHelper::DrawCenteredOutlinedText("RELIC!", static_cast<int>(p.x), static_cast<int>(p.y - 26.0f),
                                                   12, Palette::UI_GOLD, Palette::INK, 1);
                break;
            }

            case BountyPickup::Kind::HealthTonic: {
                Rectangle bottle = {p.x - 6.5f, p.y - 8.0f, 13.0f, 16.0f};
                DrawRectangleRounded({bottle.x - 2, bottle.y - 2, bottle.width + 4, bottle.height + 4}, 0.35f, 6, Palette::INK);
                DrawRectangleRounded(bottle, 0.35f, 6, {86, 222, 118, 255});
                DrawRectangle(static_cast<int>(p.x - 3.5f), static_cast<int>(p.y - 12.0f), 7, 5, {220, 178, 128, 255});
                UIHelper::DrawCenteredText("+", static_cast<int>(p.x), static_cast<int>(p.y - 6.0f), 12, WHITE);
                break;
            }
        }
    }
}

void MostWantedScene::DrawEnemy(const EnemyEntity& e) const {
    const float r = e.radius;
    const float bob = std::sin(e.animPhase * 2.2f) * 2.4f;
    const Vector2 c = {e.pos.x, e.pos.y + bob};
    const bool flash = e.hitFlash > 0.0f;

    // Ground contact shadow
    DrawEllipse(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y + r * 0.85f),
                r * 1.05f, r * 0.38f, {104, 62, 32, 115});

    if (e.type == EnemyType::Bandit) {
        // Cartoon Desert Outlaw Bandit with red bandana
        Color bodyCol = flash ? WHITE : Color{216, 132, 74, 255};
        DrawCircleV(c, r + 2.5f, Palette::INK);
        DrawCircleV(c, r, bodyCol);
        // Red outlaw bandana over lower face
        DrawRectangleRounded({c.x - r * 0.85f, c.y + 1.0f, r * 1.7f, r * 0.72f}, 0.4f, 6,
                             flash ? WHITE : Color{214, 52, 56, 255});
        // Scowling eyes
        DrawCircleV({c.x - 4.5f, c.y - 3.0f}, 2.6f, Palette::INK);
        DrawCircleV({c.x + 4.5f, c.y - 3.0f}, 2.6f, Palette::INK);
        // Small slouch cowboy hat
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.78f), r * 1.15f, 4.5f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.82f), r * 1.05f, 3.6f, {120, 74, 42, 255});
        DrawRectangleRounded({c.x - r * 0.58f, c.y - r * 1.38f, r * 1.16f, r * 0.65f}, 0.35f, 6, {102, 62, 34, 255});
    } else if (e.type == EnemyType::Gunslinger) {
        // Red-poncho Gunslinger with wide black hat
        Color cloak = flash ? WHITE : Color{186, 46, 56, 255};
        DrawCircleV(c, r + 2.5f, Palette::INK);
        DrawCircleV(c, r, cloak);
        DrawCircleV({c.x, c.y - 3.0f}, r * 0.62f, flash ? WHITE : Color{242, 206, 168, 255});
        DrawCircleV({c.x - 4.0f, c.y - 4.0f}, 2.5f, Palette::INK);
        DrawCircleV({c.x + 4.0f, c.y - 4.0f}, 2.5f, Palette::INK);
        // Wide black outlaw hat + golden band
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.72f), r * 1.38f, 5.2f, {36, 32, 38, 255});
        DrawRectangleRounded({c.x - r * 0.65f, c.y - r * 1.45f, r * 1.3f, r * 0.78f}, 0.35f, 6, {46, 42, 52, 255});
        DrawRectangle(static_cast<int>(c.x - r * 0.62f), static_cast<int>(c.y - r * 0.88f),
                      static_cast<int>(r * 1.24f), 3, Palette::UI_GOLD);
    } else if (e.type == EnemyType::Bomber) {
        // Dynamite Bomber wearing bandolier & holding TNT stick overhead
        Color coat = flash ? WHITE : Color{138, 66, 42, 255};
        DrawCircleV(c, r + 2.5f, Palette::INK);
        DrawCircleV(c, r, coat);
        DrawLineEx({c.x - r * 0.7f, c.y - r * 0.4f}, {c.x + r * 0.7f, c.y + r * 0.5f}, 4.5f, Palette::UI_GOLD);
        // Glowing red TNT bundle on top
        DrawRectangleRounded({c.x - 8.0f, c.y - r - 12.0f, 16.0f, 10.0f}, 0.3f, 6, {236, 54, 48, 255});
        DrawCircleV({c.x + 9.0f, c.y - r - 11.0f}, 3.5f, Palette::UI_GOLD);
        DrawCircleV({c.x - 4.0f, c.y - 3.0f}, 2.6f, Palette::INK);
        DrawCircleV({c.x + 4.0f, c.y - 3.0f}, 2.6f, Palette::INK);
    } else if (e.type == EnemyType::Marshal) {
        // Golden Aura indicating Relic Chest drop!
        DrawCircleV(c, r + 8.0f + std::sin(visualTime_ * 6.0f) * 2.0f, {255, 206, 66, 65});
        Color armor = flash ? WHITE : Color{86, 98, 124, 255};
        DrawCircleV(c, r + 3.0f, Palette::INK);
        DrawCircleV(c, r, armor);
        // Big golden Marshal star on chest + handlebar mustache
        DrawStarShape({c.x, c.y + 4.0f}, 8.5f, 4.0f, 5, 0.0f, Palette::UI_GOLD, Palette::INK);
        DrawCircleV({c.x - 5.5f, c.y - 5.5f}, 3.0f, Palette::INK);
        DrawCircleV({c.x + 5.5f, c.y - 5.5f}, 3.0f, Palette::INK);
        // Wide sheriff hat
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.80f), r * 1.32f, 6.0f, {62, 46, 34, 255});
        DrawRectangleRounded({c.x - r * 0.65f, c.y - r * 1.48f, r * 1.30f, r * 0.72f}, 0.3f, 6, {86, 62, 42, 255});
    } else {
        // ICONIC WANTED POSTER BOSSES!
        DrawCircleV(c, r + 12.0f + std::sin(visualTime_ * 5.0f) * 3.5f, {255, 92, 64, 58});
        if (e.bossKind == BossKind::KaptenKaktus) {
            // Towering armed Saguaro Cactus Boss with red captain poncho & gold star!
            Color body = flash ? WHITE : Color{72, 158, 86, 255};
            DrawCircleV(c, r + 3.5f, Palette::INK);
            DrawCircleV(c, r, body);
            // Cactus arms flexing on left & right
            DrawCircleV({c.x - r * 0.92f, c.y - 6.0f}, 14.0f, Palette::INK);
            DrawCircleV({c.x - r * 0.92f, c.y - 6.0f}, 11.0f, body);
            DrawCircleV({c.x + r * 0.92f, c.y - 6.0f}, 14.0f, Palette::INK);
            DrawCircleV({c.x + r * 0.92f, c.y - 6.0f}, 11.0f, body);
            // Red captain bandana poncho
            DrawTriangle({c.x - r * 0.78f, c.y + 4.0f}, {c.x + r * 0.78f, c.y + 4.0f},
                         {c.x, c.y + r * 0.95f}, {216, 48, 56, 255});
            // Giant Sheriff Hat
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.78f), r * 1.25f, 8.0f, Palette::INK);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.84f), r * 1.15f, 6.5f, {146, 86, 44, 255});
            DrawRectangleRounded({c.x - r * 0.62f, c.y - r * 1.45f, r * 1.24f, r * 0.70f}, 0.3f, 6, {122, 70, 34, 255});
            DrawStarShape({c.x, c.y - r * 1.12f}, 9.0f, 4.2f, 5, 0.0f, Palette::UI_GOLD, Palette::INK);
        } else if (e.bossKind == BossKind::DinamitBill) {
            // Explosive Outlaw Boss carrying twin lit TNT barrels!
            Color body = flash ? WHITE : Color{186, 56, 46, 255};
            DrawCircleV(c, r + 3.5f, Palette::INK);
            DrawCircleV(c, r, body);
            // Twin side dynamite packs
            DrawRectangleRounded({c.x - r - 10.0f, c.y - 12.0f, 16.0f, 24.0f}, 0.3f, 6, {236, 62, 54, 255});
            DrawRectangleRounded({c.x + r - 6.0f, c.y - 12.0f, 16.0f, 24.0f}, 0.3f, 6, {236, 62, 54, 255});
            DrawCircleV({c.x - r - 2.0f, c.y - 16.0f}, 5.0f, Palette::UI_GOLD);
            DrawCircleV({c.x + r + 2.0f, c.y - 16.0f}, 5.0f, Palette::UI_GOLD);
            // Wide black desperado hat
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.76f), r * 1.32f, 8.5f, {32, 28, 34, 255});
            DrawRectangleRounded({c.x - r * 0.65f, c.y - r * 1.48f, r * 1.30f, r * 0.76f}, 0.3f, 6, {48, 42, 52, 255});
        } else {
            // SHERIFF BANTENG BESI — Iron-Plated Bull Sheriff Boss!
            Color iron = flash ? WHITE : Color{82, 92, 114, 255};
            Color gold = {252, 198, 56, 255};
            // Curved metallic bull horns!
            DrawLineEx({c.x - r * 0.55f, c.y - r * 0.65f}, {c.x - r * 1.25f, c.y - r * 1.15f}, 11.0f, Palette::INK);
            DrawLineEx({c.x - r * 0.55f, c.y - r * 0.65f}, {c.x - r * 1.22f, c.y - r * 1.12f}, 7.0f, {236, 224, 198, 255});
            DrawLineEx({c.x + r * 0.55f, c.y - r * 0.65f}, {c.x + r * 1.25f, c.y - r * 1.15f}, 11.0f, Palette::INK);
            DrawLineEx({c.x + r * 0.55f, c.y - r * 0.65f}, {c.x + r * 1.22f, c.y - r * 1.12f}, 7.0f, {236, 224, 198, 255});

            DrawCircleV(c, r + 4.0f, Palette::INK);
            DrawCircleV(c, r, iron);
            DrawCircleV({c.x, c.y + 8.0f}, r * 0.58f, {118, 128, 152, 255});
            // Golden nose ring & giant star badge
            DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y + 10.0f), 8.5f, gold);
            DrawStarShape({c.x, c.y + 24.0f}, 12.0f, 5.5f, 5, 0.0f, gold, Palette::INK);
            // Glowing angry golden eyes
            DrawCircleV({c.x - 12.0f, c.y - 6.0f}, 5.5f, Palette::INK);
            DrawCircleV({c.x + 12.0f, c.y - 6.0f}, 5.5f, Palette::INK);
            DrawCircleV({c.x - 12.0f, c.y - 6.0f}, 3.2f, {255, 212, 62, 255});
            DrawCircleV({c.x + 12.0f, c.y - 6.0f}, 3.2f, {255, 212, 62, 255});
            // Iron sheriff hat on top
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - r * 0.80f), r * 1.18f, 7.5f, {48, 52, 64, 255});
            DrawRectangleRounded({c.x - r * 0.56f, c.y - r * 1.42f, r * 1.12f, r * 0.68f}, 0.25f, 6, {66, 72, 88, 255});
        }

        // Angry boss eyes (for KaptenKaktus & DinamitBill)
        if (e.bossKind != BossKind::SheriffBanteng) {
            DrawCircleV({c.x - 11.0f, c.y - 6.0f}, 5.0f, WHITE);
            DrawCircleV({c.x + 11.0f, c.y - 6.0f}, 5.0f, WHITE);
            DrawCircleV({c.x - 11.0f, c.y - 6.0f}, 2.6f, Palette::INK);
            DrawCircleV({c.x + 11.0f, c.y - 6.0f}, 2.6f, Palette::INK);
            DrawLineEx({c.x - 17.0f, c.y - 13.0f}, {c.x - 5.0f, c.y - 9.0f}, 3.0f, Palette::INK);
            DrawLineEx({c.x + 17.0f, c.y - 13.0f}, {c.x + 5.0f, c.y - 9.0f}, 3.0f, Palette::INK);
        }
    }

    // Mini HP bar above damaged non-boss enemies
    if (e.type != EnemyType::Boss && e.hp < e.maxHp) {
        float bw = r * 2.1f;
        float ratio = std::clamp(e.hp / std::max(1.0f, e.maxHp), 0.0f, 1.0f);
        DrawRectangle(static_cast<int>(c.x - bw * 0.5f), static_cast<int>(c.y - r - 14.0f),
                      static_cast<int>(bw), 5, Palette::INK);
        DrawRectangle(static_cast<int>(c.x - bw * 0.5f + 1.0f), static_cast<int>(c.y - r - 13.0f),
                      static_cast<int>((bw - 2.0f) * ratio), 3, {244, 78, 86, 255});
    }

    // High Noon Dead-Eye lock-on crosshair on every living enemy!
    if (sim_.IsHighNoonActive()) {
        float cr = r + 7.0f + std::sin(visualTime_ * 14.0f) * 2.0f;
        DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), cr, {255, 220, 72, 225});
        DrawLineEx({c.x - cr - 5.0f, c.y}, {c.x - cr + 4.0f, c.y}, 2.2f, {255, 76, 62, 235});
        DrawLineEx({c.x + cr - 4.0f, c.y}, {c.x + cr + 5.0f, c.y}, 2.2f, {255, 76, 62, 235});
        DrawLineEx({c.x, c.y - cr - 5.0f}, {c.x, c.y - cr + 4.0f}, 2.2f, {255, 76, 62, 235});
        DrawLineEx({c.x, c.y + cr - 4.0f}, {c.x, c.y + cr + 5.0f}, 2.2f, {255, 76, 62, 235});
    }
}

void MostWantedScene::DrawEnemies() const {
    for (const auto& e : sim_.GetEnemies()) {
        DrawEnemy(e);
    }
}

void MostWantedScene::DrawProjectiles() const {
    // Player Wild West bullets (Revolver slugs, Shotgun pellets, Dynamite sticks, Frontier arrows)
    for (const auto& b : sim_.GetPlayerBullets()) {
        float ang = std::atan2(b.vel.y, b.vel.x);
        Vector2 tail = {b.pos.x - std::cos(ang) * (b.radius * 2.4f),
                        b.pos.y - std::sin(ang) * (b.radius * 2.4f)};
        Color trailCol = b.isCrit ? Color{255, 226, 92, 180} : Color{b.color.r, b.color.g, b.color.b, 150};
        DrawLineEx(tail, b.pos, b.radius * 1.15f, trailCol);

        if (b.weapon == CowboyWeapon::DynamiteToss) {
            DrawCircleV(b.pos, b.radius + 2.0f, Palette::INK);
            DrawCircleV(b.pos, b.radius, {236, 64, 54, 255});
            DrawCircleV({b.pos.x + 3.0f, b.pos.y - 3.0f}, 3.2f, Palette::UI_GOLD);
        } else if (b.weapon == CowboyWeapon::FrontierBow) {
            Vector2 tip = {b.pos.x + std::cos(ang) * 11.0f, b.pos.y + std::sin(ang) * 11.0f};
            Vector2 back = {b.pos.x - std::cos(ang) * 12.0f, b.pos.y - std::sin(ang) * 12.0f};
            DrawLineEx(back, tip, 4.5f, Palette::INK);
            DrawLineEx(back, tip, 2.5f, {138, 240, 146, 255});
            DrawCircleV(tip, 3.5f, Palette::UI_GOLD);
        } else {
            DrawCircleV(b.pos, b.radius + 1.8f, Palette::INK);
            DrawCircleV(b.pos, b.radius, b.isCrit ? Color{255, 232, 92, 255} : b.color);
            DrawCircleV({b.pos.x - 1.2f, b.pos.y - 1.2f}, b.radius * 0.42f, WHITE);
        }
    }

    // Enemy bullet-hell glowing red outlaw orbs (high visibility!)
    for (const auto& eb : sim_.GetEnemyBullets()) {
        DrawCircleV(eb.pos, eb.radius + 3.5f, {255, 68, 68, 82});
        DrawCircleV(eb.pos, eb.radius + 1.5f, Palette::INK);
        DrawCircleV(eb.pos, eb.radius, eb.color);
        DrawCircleV({eb.pos.x - 1.5f, eb.pos.y - 1.5f}, eb.radius * 0.45f, {255, 236, 206, 255});
    }
}

void MostWantedScene::DrawLightningArcs() const {
    for (const auto& arc : sim_.GetLightningArcs()) {
        Vector2 mid = {(arc.a.x + arc.b.x) * 0.5f + std::sin(visualTime_ * 40.0f) * 9.0f,
                       (arc.a.y + arc.b.y) * 0.5f + std::cos(visualTime_ * 36.0f) * 9.0f};
        DrawLineEx(arc.a, mid, 5.0f, {126, 224, 255, 160});
        DrawLineEx(mid, arc.b, 5.0f, {126, 224, 255, 160});
        DrawLineEx(arc.a, mid, 2.2f, WHITE);
        DrawLineEx(mid, arc.b, 2.2f, WHITE);
    }
}

void MostWantedScene::DrawCowboyHat(Vector2 headTop, bool isTupi, float scale, float tiltDeg) const {
    Color brimCol  = isTupi ? Color{154, 92, 46, 255}  : Color{234, 198, 146, 255};
    Color crownCol = isTupi ? Color{182, 114, 58, 255} : Color{248, 218, 168, 255};
    Color bandCol  = isTupi ? Color{226, 68, 56, 255}  : Color{246, 108, 144, 255};

    float tiltOff = tiltDeg * 0.15f;
    // Wide cowboy hat brim
    DrawEllipse(static_cast<int>(headTop.x + tiltOff), static_cast<int>(headTop.y + 1.0f),
                20.0f * scale, 5.5f * scale, Palette::INK);
    DrawEllipse(static_cast<int>(headTop.x + tiltOff), static_cast<int>(headTop.y),
                18.0f * scale, 4.4f * scale, brimCol);
    // Pinched cowboy crown
    Rectangle crown = {headTop.x - 10.5f * scale + tiltOff, headTop.y - 11.0f * scale,
                       21.0f * scale, 11.5f * scale};
    DrawRectangleRounded({crown.x - 2, crown.y - 2, crown.width + 4, crown.height + 4}, 0.45f, 6, Palette::INK);
    DrawRectangleRounded(crown, 0.45f, 6, crownCol);
    // Hat band + mini gold sheriff pin
    DrawRectangle(static_cast<int>(crown.x + 1), static_cast<int>(headTop.y - 3.5f * scale),
                  static_cast<int>(crown.width - 2), static_cast<int>(3.5f * scale), bandCol);
    DrawCircleV({headTop.x + tiltOff, headTop.y - 2.0f * scale}, 2.4f * scale, Palette::UI_GOLD);
}

void MostWantedScene::DrawHeroes() const {
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);

    // 1. Buddy Link sunset tether when P1 & P2 stay close together!
    if (sim_.IsBuddyLinkActive()) {
        float pulse = 0.72f + 0.28f * std::sin(visualTime_ * 8.0f);
        DrawLineEx(p1.pos, p2.pos, 7.0f * pulse, {255, 204, 72, 95});
        DrawLineEx(p1.pos, p2.pos, 2.8f, {255, 238, 152, 220});
        Vector2 mid = {(p1.pos.x + p2.pos.x) * 0.5f, (p1.pos.y + p2.pos.y) * 0.5f - 18.0f};
        UIHelper::DrawCenteredOutlinedText("DUET +15%", static_cast<int>(mid.x), static_cast<int>(mid.y),
                                           12, {255, 232, 128, 255}, Palette::INK, 1);
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& h = sim_.GetHero(static_cast<PlayerId>(i));
        const bool isTupi = (h.id == PlayerId::Tupi);
        Color pCol = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        // 2. Hybrid FOCUS RAPID-FIRE golden reticle ring when standing still!
        if (!h.downed && h.focusRamp > 0.08f) {
            float alpha = h.focusRamp;
            float ringR = 27.0f + std::sin(visualTime_ * 10.0f) * 2.0f;
            Color auraCol = {255, 212, 68, static_cast<unsigned char>(195 * alpha)};
            DrawCircleV(h.pos, ringR, {255, 206, 56, static_cast<unsigned char>(45 * alpha)});
            DrawRing(h.pos, ringR - 2.6f, ringR, 0.0f, 360.0f, 32, auraCol);
            // 4 rotating crosshair ticks
            for (int t = 0; t < 4; ++t) {
                float a = visualTime_ * 2.2f + t * (PI * 0.5f);
                Vector2 inner = {h.pos.x + std::cos(a) * (ringR - 4.0f), h.pos.y + std::sin(a) * (ringR - 4.0f)};
                Vector2 outer = {h.pos.x + std::cos(a) * (ringR + 5.0f), h.pos.y + std::sin(a) * (ringR + 5.0f)};
                DrawLineEx(inner, outer, 2.5f, auraCol);
            }
            if (h.isFocused) {
                UIHelper::DrawCenteredOutlinedText("FOCUS 2.2x!", static_cast<int>(h.pos.x),
                                                   static_cast<int>(h.pos.y + 24.0f),
                                                   11, {255, 232, 92, 255}, Palette::INK, 1);
            }
        }

        // 3. Co-op Revive Wanted Star circle if downed
        if (h.downed) {
            float pulse = 0.88f + 0.12f * std::sin(visualTime_ * 7.5f);
            DrawCircleV(h.pos, REVIVE_RADIUS * pulse, {255, 204, 68, 42});
            DrawCircleLines(static_cast<int>(h.pos.x), static_cast<int>(h.pos.y),
                            REVIVE_RADIUS * pulse, Palette::UI_GOLD);
            if (h.reviveProgress > 0.01f) {
                DrawRing(h.pos, REVIVE_RADIUS - 6.0f, REVIVE_RADIUS, -90.0f,
                         -90.0f + 360.0f * h.reviveProgress, 36, {104, 242, 134, 235});
            }
            float bounce = std::sin(visualTime_ * 8.0f) * 4.0f;
            UIHelper::DrawCenteredOutlinedText("BANTU! TAHAN [G]/[L]", static_cast<int>(h.pos.x),
                                               static_cast<int>(h.pos.y - 46.0f + bounce),
                                               13, Palette::UI_GOLD, Palette::INK, 1);
        }

        // 4. Draw Tupi or Rara via CharacterRenderer (preserves authentic Squirrel & Bunny identity!)
        CharacterVisualState cvs{};
        cvs.pos = h.pos;
        cvs.facing = h.facing;
        cvs.walkPhase = h.walkPhase;
        cvs.isMoving = h.isMoving;
        cvs.hopHeight = (h.dashTimer > 0.0f) ? 8.0f : 0.0f;
        cvs.scale = 0.84f;
        cvs.isDowned = h.downed;
        cvs.showNameTag = false;
        CharacterRenderer::DrawCharacter(h.id, cvs);

        // 5. Wild West Cowboy Hat perched cleanly atop head (above eyes & between ears!)
        if (!h.downed) {
            float hatBob = h.isMoving ? std::abs(std::sin(h.walkPhase * 2.0f)) * 2.2f : std::sin(visualTime_ * 3.0f) * 1.0f;
            DrawCowboyHat({h.pos.x, h.pos.y - 38.0f - hatBob}, isTupi, 0.88f, h.facing.x * 4.0f);

            // Weapon held at aimAngle + bright muzzle flash when shooting!
            const auto& wp = GetWeaponProfile(h.weapon);
            Vector2 wPos = {h.pos.x + std::cos(h.aimAngle) * 20.0f,
                            h.pos.y - 6.0f + std::sin(h.aimAngle) * 14.0f};
            DrawWeaponIcon(h.weapon, wPos, 0.72f, h.aimAngle, wp.accentColor);
            if (h.muzzleFlash > 0.0f) {
                Vector2 mPos = {wPos.x + std::cos(h.aimAngle) * 13.0f, wPos.y + std::sin(h.aimAngle) * 13.0f};
                DrawStarShape(mPos, 11.0f, 4.5f, 6, visualTime_ * 300.0f, {255, 242, 136, 235}, pCol);
            }

            // Orbiting Brass Auto-Turret if Relic > 0!
            int turretStacks = h.relicStacks[static_cast<size_t>(RelicType::AutoTurret)];
            if (turretStacks > 0) {
                float orbitAng = visualTime_ * 2.4f + (isTupi ? 0.0f : PI);
                Vector2 tPos = {h.pos.x + std::cos(orbitAng) * 34.0f,
                                h.pos.y - 12.0f + std::sin(orbitAng) * 24.0f};
                DrawCircleV(tPos, 8.5f, Palette::INK);
                DrawCircleV(tPos, 6.5f, {218, 174, 72, 255});
                DrawLineEx(tPos, {tPos.x + std::cos(h.aimAngle) * 11.0f, tPos.y + std::sin(h.aimAngle) * 11.0f},
                           4.0f, {72, 76, 88, 255});
                DrawCircleV(tPos, 2.8f, {255, 232, 128, 255});
            }
        }
    }
}

void MostWantedScene::DrawFloatingTexts() const {
    for (const auto& ft : floatingTexts_) {
        float alpha = std::clamp(ft.life / std::max(0.01f, ft.maxLife), 0.0f, 1.0f);
        Color c = ft.color;
        c.a = static_cast<unsigned char>(255 * alpha);
        Color out = Palette::INK;
        out.a = static_cast<unsigned char>(220 * alpha);
        UIHelper::DrawCenteredOutlinedText(ft.text.c_str(),
                                           static_cast<int>(ft.pos.x),
                                           static_cast<int>(ft.pos.y),
                                           ft.fontSize, c, out, 1);
    }
}

void MostWantedScene::DrawHighNoonOverlay() const {
    if (!sim_.IsHighNoonActive()) return;
    // Warm golden sepia western showdown tint + subtle cinematic top/bottom accent bars
    DrawRectangle(0, 74, SCREEN_WIDTH, SCREEN_HEIGHT - 134, {255, 196, 68, 32});
    DrawRectangleLinesEx({2.0f, 74.0f, SCREEN_WIDTH - 4.0f, SCREEN_HEIGHT - 134.0f}, 4.0f, {255, 218, 76, 200});
}

void MostWantedScene::DrawHUD(const InputManager& input) const {
    // Top Wild West Wood Header Strip (y=0..72)
    DrawRectangle(0, 0, SCREEN_WIDTH, 72, {54, 34, 22, 242});
    DrawLineEx({0.0f, 72.0f}, {static_cast<float>(SCREEN_WIDTH), 72.0f}, 3.0f, Palette::UI_GOLD);

    // P1 & P2 Compact Hero Cards (Left & Right)
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& h = sim_.GetHero(static_cast<PlayerId>(i));
        const bool isP1 = (i == 0);
        const float x = isP1 ? 14.0f : 954.0f;
        Color accent = isP1 ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;

        UIHelper::DrawPanel({x, 8.0f, 312.0f, 56.0f}, {74, 46, 30, 245}, accent, 0.25f, 2.2f);
        CharacterRenderer::DrawPortrait(h.id, {x + 28.0f, 36.0f}, 20.0f);

        const auto& wp = GetWeaponProfile(h.weapon);
        UIHelper::DrawTextSmooth(isP1 ? "P1 TUPI" : "P2 RARA", static_cast<int>(x + 56.0f), 13, 14, accent);
        UIHelper::DrawTextSmooth(wp.name, static_cast<int>(x + 132.0f), 14, 12, {244, 226, 188, 255});

        // HP bar
        float hpRatio = std::clamp(h.hp / std::max(1.0f, h.maxHp), 0.0f, 1.0f);
        const char* hpTxt = h.downed ? "PINGSAN!" : TextFormat("%d/%d HP", static_cast<int>(h.hp), static_cast<int>(h.maxHp));
        UIHelper::DrawProgressBar({x + 56.0f, 31.0f, 178.0f, 16.0f}, hpRatio,
                                  h.downed ? Color{226, 62, 62, 255} : Color{92, 214, 108, 255},
                                  {36, 22, 16, 255}, Palette::INK, hpTxt);

        // Focus / Relic / Dash pill on right side of hero card
        const char* statusTag = h.isFocused ? "FOCUS!" : (h.dashCooldown <= 0.0f ? "DASH OK" : "DASH...");
        Color statusCol = h.isFocused ? Palette::UI_GOLD : (h.dashCooldown <= 0.0f ? Color{134, 232, 255, 255} : Color{168, 154, 138, 255});
        UIHelper::DrawCenteredOutlinedText(statusTag, static_cast<int>(x + 272.0f), 20, 12, statusCol, Palette::INK, 1);
        UIHelper::DrawCenteredText(TextFormat("Relic:%d", h.totalRelics), static_cast<int>(x + 272.0f), 39, 12, {236, 216, 166, 255});
    }

    // Center Wild West Bounty & Wave Panel (x=338..942)
    UIHelper::DrawPanel({338.0f, 6.0f, 604.0f, 60.0f}, {72, 44, 26, 248}, Palette::UI_GOLD, 0.22f, 2.2f);

    const char* waveTxt = sim_.IsEndlessMode()
                              ? TextFormat("ENDLESS W-%d", sim_.GetCurrentWave())
                              : TextFormat("WAVE %d/%d", sim_.GetCurrentWave(), TARGET_WAVES);
    UIHelper::DrawOutlinedText(waveTxt, 354, 12, 17, Palette::UI_GOLD, Palette::INK, 1);

    int secs = std::max(0, static_cast<int>(std::ceil(sim_.GetWaveTimeRemaining())));
    UIHelper::DrawOutlinedText(TextFormat("WAKTU %02ds", secs), 488, 13, 15, WHITE, Palette::INK, 1);

    std::string bountyStr = "WANTED: " + FormatMoney(sim_.GetRunBounty());
    UIHelper::DrawOutlinedText(bountyStr.c_str(), 604, 11, 18, {255, 214, 78, 255}, Palette::INK, 1);

    std::string goldStr = "KOIN: +" + FormatMoney(sim_.GetRunGoldEarned());
    UIHelper::DrawOutlinedText(goldStr.c_str(), 806, 13, 15, {122, 242, 148, 255}, Palette::INK, 1);

    // Team Level & EXP Bar
    float expRatio = static_cast<float>(sim_.GetTeamExp()) / static_cast<float>(std::max(1, sim_.GetExpToNextLevel()));
    UIHelper::DrawProgressBar({354.0f, 40.0f, 572.0f, 18.0f}, expRatio,
                              {84, 206, 252, 255}, {36, 22, 16, 255}, Palette::INK,
                              TextFormat("LEVEL TIM %d  |  EXP %d / %d  |  KILL: %d",
                                         sim_.GetTeamLevel(), sim_.GetTeamExp(),
                                         sim_.GetExpToNextLevel(), sim_.GetTotalKills()));

    // Bottom Strip (y=662..716): 2P HIGH NOON Ulti Gauge + compact 2P couch controls
    DrawRectangle(0, 662, SCREEN_WIDTH, 58, {46, 28, 18, 242});
    DrawLineEx({0.0f, 662.0f}, {static_cast<float>(SCREEN_WIDTH), 662.0f}, 2.5f, {178, 124, 64, 255});

    // Left P1 hint
    const auto& p1In = input.GetState(PlayerId::Tupi);
    const auto& p2In = input.GetState(PlayerId::Rara);
    UIHelper::DrawTextSmooth(
        p1In.gamepadConnected ? "P1 [STIK]: Gerak | Diam=FOCUS | [X] Dash | [Kotak] High Noon"
                              : "P1: WASD Gerak | Diam=FOCUS 2.2x | F Dash | G High Noon",
        16, 682, 13, {255, 202, 142, 255});
    UIHelper::DrawTextSmooth(
        p2In.gamepadConnected ? "P2 [STIK]: Gerak | Diam=FOCUS | [X] Dash | [Kotak] High Noon"
                              : "P2: Panah Gerak | Diam=FOCUS 2.2x | K Dash | L High Noon",
        878, 682, 13, {255, 178, 198, 255});

    // Center 2P HIGH NOON Ulti Gauge (x=426..854)
    float hnProgress = sim_.IsHighNoonActive()
                           ? std::clamp(sim_.GetHighNoonTimer() / HIGH_NOON_DURATION, 0.0f, 1.0f)
                           : std::clamp(sim_.GetHighNoonMeter() / HIGH_NOON_MAX, 0.0f, 1.0f);
    Color hnColor = sim_.IsHighNoonActive()
                        ? Color{255, 118, 52, 255}
                        : (sim_.IsHighNoonReady() ? Color{255, 224, 64, 255} : Color{232, 168, 52, 255});
    const char* hnLabel = sim_.IsHighNoonActive()
                              ? "HIGH NOON AKTIF! 3x RAPID CRIT!"
                              : (sim_.IsHighNoonReady()
                                     ? "HIGH NOON SIAP! TEKAN [G] / [L]!"
                                     : TextFormat("DUET HIGH NOON: %d%%", static_cast<int>(sim_.GetHighNoonMeter())));
    if (sim_.IsHighNoonReady()) {
        float glow = 3.0f + std::sin(visualTime_ * 10.0f) * 2.0f;
        DrawRectangleRoundedLinesEx({426.0f - glow, 672.0f - glow, 428.0f + glow * 2.0f, 36.0f + glow * 2.0f},
                                    0.35f, 8, 2.5f, Palette::UI_GOLD);
    }
    UIHelper::DrawProgressBar({426.0f, 674.0f, 428.0f, 32.0f}, hnProgress,
                              hnColor, {32, 18, 12, 255}, Palette::INK, hnLabel);
}

void MostWantedScene::DrawBossBar() const {
    const EnemyEntity* boss = sim_.GetActiveBoss();
    if (!boss) return;

    Rectangle barPanel = {340.0f, 78.0f, 600.0f, 48.0f};
    UIHelper::DrawPanel(barPanel, {68, 24, 22, 232}, {255, 188, 62, 255}, 0.25f, 2.4f);
    std::string bossTitle = std::string("WANTED BOSS: ") + GetBossDisplayName(boss->bossKind)
                          + "  (" + FormatMoney(boss->bountyValue) + ")";
    UIHelper::DrawCenteredOutlinedText(bossTitle.c_str(), 640, 82, 15, Palette::UI_GOLD, Palette::INK, 1);
    float hpRatio = std::clamp(boss->hp / std::max(1.0f, boss->maxHp), 0.0f, 1.0f);
    UIHelper::DrawProgressBar({358.0f, 102.0f, 564.0f, 18.0f}, hpRatio,
                              {234, 62, 54, 255}, {36, 14, 14, 255}, Palette::INK,
                              TextFormat("%d / %d HP", static_cast<int>(boss->hp), static_cast<int>(boss->maxHp)));
}

void MostWantedScene::DrawWaveBanner() const {
    if (waveBannerTimer_ <= 0.0f) return;
    float alpha = std::clamp(waveBannerTimer_ * 1.4f, 0.0f, 1.0f);
    Rectangle box = {280.0f, 144.0f, 720.0f, 76.0f};
    Color bg = {52, 28, 18, static_cast<unsigned char>(225 * alpha)};
    Color bd = waveBannerColor_;
    bd.a = static_cast<unsigned char>(255 * alpha);
    UIHelper::DrawPanel(box, bg, bd, 0.28f, 3.0f);
    UIHelper::DrawCenteredOutlinedText(waveBannerTitle_.c_str(), 640, 155, 24, bd, Palette::INK, 2);
    Color subC = {252, 240, 212, static_cast<unsigned char>(245 * alpha)};
    UIHelper::DrawCenteredText(waveBannerSub_.c_str(), 640, 188, 15, subC);
}

void MostWantedScene::DrawSaloonLobbyOverlay(const InputManager& input) const {
    // Rich dark western wood saloon overlay
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {36, 20, 12, 224});

    const auto& save = SaveManager::Get();

    // Top Saloon Header (y=12..82)
    UIHelper::DrawWoodBanner({204.0f, 12.0f, 872.0f, 66.0f}, 0.24f);
    UIHelper::DrawCenteredOutlinedText("MOST WANTED - SALOON BURONAN 2P", 640, 21, 26, Palette::UI_GOLD, Palette::INK, 2);
    std::string walletLine = "DOMPET SALOON: " + FormatMoney(save.mostWantedGold)
                           + "   |   REKOR BOUNTY: " + FormatMoney(save.mostWantedBestBounty)
                           + "   |   MENANG: " + std::to_string(save.stats.bentengWins);
    UIHelper::DrawCenteredText(walletLine.c_str(), 640, 52, 15, {252, 238, 198, 255});

    // Back button top-left
    Rectangle backBtn = {24.0f, 22.0f, 168.0f, 44.0f};
    UIHelper::DrawMenuButton(backBtn, "[ESC] Kembali", input.IsMouseHovered(backBtn), {214, 98, 72, 255}, visualTime_);

    // === LEFT PANEL: PILIH SENJATA 2P (x=24..622, y=90..626) ===
    UIHelper::DrawPanel({24.0f, 90.0f, 598.0f, 536.0f}, {62, 38, 24, 242}, {214, 156, 78, 255}, 0.08f, 2.5f);
    UIHelper::DrawCenteredOutlinedText("PILIH SENJATA KOBOI (2P)", 323, 102, 20, Palette::UI_GOLD, Palette::INK, 2);

    for (int p = 0; p < PLAYER_COUNT; ++p) {
        const auto& hero = sim_.GetHero(static_cast<PlayerId>(p));
        const bool isP1 = (p == 0);
        Color pCol = isP1 ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float headerY = isP1 ? 132.0f : 386.0f;
        float rowY = isP1 ? 162.0f : 416.0f;

        CharacterRenderer::DrawPortrait(hero.id, {54.0f, headerY + 10.0f}, 15.0f);
        UIHelper::DrawOutlinedText(
            isP1 ? "P1 TUPI  (A/D Pilih | F Siap)" : "P2 RARA  (Kiri/Kanan Pilih | K Siap)",
            78, static_cast<int>(headerY + 2.0f), 15, pCol, Palette::INK, 1);

        if (hero.lobbyReady) {
            UIHelper::DrawPanel({522.0f, headerY - 2.0f, 86.0f, 24.0f}, {56, 162, 82, 255}, WHITE, 0.4f, 1.5f);
            UIHelper::DrawCenteredText("SIAP!", 565, static_cast<int>(headerY + 3.0f), 13, WHITE);
        }

        for (int w = 0; w < WEAPON_COUNT; ++w) {
            const auto& wp = GetWeaponProfile(static_cast<CowboyWeapon>(w));
            Rectangle card = {38.0f + w * 142.0f, rowY, 134.0f, 186.0f};
            const bool selected = (hero.weaponCursor == w);
            const bool hovered = input.IsMouseHovered(card);
            Color bg = selected ? Color{102, 62, 34, 252} : (hovered ? Color{86, 52, 30, 245} : Color{48, 28, 18, 236});
            Color bd = selected ? pCol : Color{138, 96, 56, 220};
            UIHelper::DrawPanel(card, bg, bd, 0.14f, selected ? 3.2f : 1.8f);

            // Weapon icon badge
            DrawCircleV({card.x + 67.0f, card.y + 38.0f}, 24.0f, {36, 20, 14, 220});
            DrawWeaponIcon(wp.type, {card.x + 67.0f, card.y + 38.0f}, 1.05f, -0.25f, wp.accentColor);

            UIHelper::DrawCenteredOutlinedText(wp.name, static_cast<int>(card.x + 67.0f),
                                               static_cast<int>(card.y + 70.0f), 13, wp.accentColor, Palette::INK, 1);
            UIHelper::DrawCenteredText(wp.tag, static_cast<int>(card.x + 67.0f),
                                       static_cast<int>(card.y + 88.0f), 11, {236, 218, 182, 255});

            // Compact stat bars (DMG / SPD / RNG)
            const char* sLbl[3] = {"DMG", "SPD", "RNG"};
            const int sVal[3] = {wp.statDmg, wp.statSpd, wp.statRng};
            for (int s = 0; s < 3; ++s) {
                float sy = card.y + 110.0f + s * 17.0f;
                UIHelper::DrawTextSmooth(sLbl[s], static_cast<int>(card.x + 10.0f), static_cast<int>(sy), 11, {218, 198, 168, 255});
                for (int pip = 0; pip < 5; ++pip) {
                    Color pipCol = (pip < sVal[s]) ? wp.accentColor : Color{62, 42, 28, 255};
                    DrawRectangleRounded({card.x + 48.0f + pip * 15.0f, sy + 2.0f, 12.0f, 8.0f}, 0.35f, 4, pipCol);
                }
            }
            if (selected) {
                UIHelper::DrawCenteredText(isP1 ? "[PILIHAN P1]" : "[PILIHAN P2]",
                                           static_cast<int>(card.x + 67.0f),
                                           static_cast<int>(card.y + 165.0f), 11, Palette::UI_GOLD);
            }
        }
    }

    // === RIGHT PANEL: POHON UPGRADE SALOON PERMANEN (x=638..1256, y=90..626) ===
    UIHelper::DrawPanel({638.0f, 90.0f, 618.0f, 536.0f}, {56, 34, 20, 244}, Palette::UI_GOLD, 0.08f, 2.5f);
    UIHelper::DrawCenteredOutlinedText("TOKO UPGRADE SALOON (PERMANEN)", 947, 102, 20, Palette::UI_GOLD, Palette::INK, 2);
    UIHelper::DrawCenteredText("Klik kartu atau tekan [Q/E] + [SPASI] untuk upgrade selamanya!", 947, 128, 13, {242, 224, 188, 255});

    for (int i = 0; i < META_UPGRADE_COUNT; ++i) {
        const auto id = static_cast<MetaUpgradeId>(i);
        const auto& prof = GetMetaUpgradeProfile(id);
        const int lv = save.mostWantedUpgrades[static_cast<size_t>(i)];
        const bool isMax = (lv >= META_MAX_LEVEL);
        const long long cost = GetMetaUpgradeCost(id, lv);
        const bool canAfford = (!isMax && save.mostWantedGold >= cost);

        int col = i % 2;
        int row = i / 2;
        Rectangle card = {652.0f + col * 298.0f, 158.0f + row * 114.0f, 288.0f, 104.0f};
        const bool focused = (saloonUpgradeCursor_ == i) || input.IsMouseHovered(card);

        Color bg = focused ? Color{94, 58, 32, 250} : Color{46, 28, 18, 238};
        Color bd = focused ? Palette::UI_GOLD : (canAfford ? Color{144, 214, 118, 220} : Color{116, 82, 52, 200});
        UIHelper::DrawPanel(card, bg, bd, 0.16f, focused ? 2.8f : 1.8f);

        // Upgrade icon
        DrawCircleV({card.x + 28.0f, card.y + 34.0f}, 18.0f, {32, 18, 12, 225});
        DrawMetaUpgradeIcon(id, {card.x + 28.0f, card.y + 34.0f}, 0.9f, prof.accentColor);

        // Name & Level
        UIHelper::DrawOutlinedText(prof.name, static_cast<int>(card.x + 54.0f), static_cast<int>(card.y + 10.0f),
                                   15, prof.accentColor, Palette::INK, 1);
        UIHelper::DrawTextSmooth(TextFormat("Lv.%d/%d", lv, META_MAX_LEVEL),
                                 static_cast<int>(card.x + 216.0f), static_cast<int>(card.y + 11.0f), 13, Palette::UI_GOLD);

        // Bonus description
        UIHelper::DrawTextSmooth(prof.bonusText, static_cast<int>(card.x + 54.0f), static_cast<int>(card.y + 30.0f),
                                 12, {242, 228, 204, 255});

        // Segmented 10-pip progress bar
        for (int p = 0; p < META_MAX_LEVEL; ++p) {
            Color pc = (p < lv) ? prof.accentColor : Color{36, 22, 14, 255};
            DrawRectangleRounded({card.x + 14.0f + p * 15.0f, card.y + 62.0f, 12.0f, 10.0f}, 0.3f, 4, pc);
        }

        // Price pill on bottom right
        Rectangle priceRect = {card.x + 172.0f, card.y + 56.0f, 106.0f, 36.0f};
        Color priceBg = isMax ? Color{68, 118, 78, 255}
                              : (canAfford ? Color{62, 158, 76, 255} : Color{86, 52, 42, 255});
        UIHelper::DrawPanel(priceRect, priceBg, isMax ? Palette::UI_GOLD : (canAfford ? WHITE : Color{148, 106, 86, 255}), 0.3f, 1.6f);
        std::string priceTxt = isMax ? "MAKS!" : ("BELI " + FormatMoney(cost));
        UIHelper::DrawCenteredText(priceTxt.c_str(), static_cast<int>(priceRect.x + priceRect.width * 0.5f),
                                   static_cast<int>(priceRect.y + 10.0f), 13, WHITE);
    }

    // Bottom Start Action Bar (y=634..708)
    Rectangle startBtn = {430.0f, 642.0f, 420.0f, 56.0f};
    UIHelper::DrawMenuButton(startBtn, "[ENTER / KLIK] MULAI BURONAN!",
                             input.IsMouseHovered(startBtn) || true, {246, 174, 48, 255}, visualTime_);

    UIHelper::DrawTextSmooth("TIPS: Gerak = hindar | Berdiri diam = FOCUS 2.2x!", 24, 662, 13, {248, 224, 168, 255});
    UIHelper::DrawTextSmooth("Bos: Wave 3, 5, 7 + Endless Buronan!", 898, 662, 13, {248, 214, 152, 255});
}

void MostWantedScene::DrawRelicDraftOverlay(const InputManager& input) const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {28, 16, 10, 206});

    UIHelper::DrawWoodBanner({220.0f, 20.0f, 840.0f, 68.0f}, 0.25f);
    UIHelper::DrawCenteredOutlinedText(
        TextFormat("PILIH RELIC BURONAN!  (LEVEL TIM %d)", sim_.GetTeamLevel()),
        640, 30, 24, Palette::UI_GOLD, Palette::INK, 2);
    UIHelper::DrawCenteredText("Relic bisa ditumpuk TANPA BATAS! P1 dan P2 memilih secara independen.",
                               640, 60, 14, {252, 236, 196, 255});

    for (int p = 0; p < PLAYER_COUNT; ++p) {
        const auto& hero = sim_.GetHero(static_cast<PlayerId>(p));
        const bool isP1 = (p == 0);
        Color pCol = isP1 ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        float panelX = isP1 ? 44.0f : 664.0f;

        UIHelper::DrawPanel({panelX, 106.0f, 572.0f, 558.0f}, {58, 36, 22, 244}, pCol, 0.08f, 2.8f);
        CharacterRenderer::DrawPortrait(hero.id, {panelX + 42.0f, 138.0f}, 20.0f);
        UIHelper::DrawOutlinedText(
            isP1 ? "P1 TUPI (W/S + F atau Klik)" : "P2 RARA (Atas/Bawah + K atau Klik)",
            static_cast<int>(panelX + 74.0f), 128, 17, pCol, Palette::INK, 1);

        if (hero.draftPicked) {
            UIHelper::DrawPanel({panelX + 66.0f, 310.0f, 440.0f, 124.0f}, {44, 114, 62, 245}, Palette::UI_GOLD, 0.2f, 2.8f);
            UIHelper::DrawCenteredOutlinedText("RELIC DIPILIH!", static_cast<int>(panelX + 286.0f), 344, 24, Palette::UI_GOLD, Palette::INK, 2);
            UIHelper::DrawCenteredText("Menunggu teman memilih...", static_cast<int>(panelX + 286.0f), 382, 16, WHITE);
            continue;
        }

        for (int c = 0; c < DRAFT_CHOICE_COUNT; ++c) {
            const RelicType rt = hero.draftChoices[static_cast<size_t>(c)];
            const auto& rp = GetRelicProfile(rt);
            const int curStack = hero.relicStacks[static_cast<size_t>(rt)];

            Rectangle card = {panelX + 18.0f, 174.0f + c * 144.0f, 536.0f, 128.0f};
            const bool selected = (hero.draftCursor == c) || input.IsMouseHovered(card);
            Color bg = selected ? Color{98, 60, 34, 252} : Color{46, 28, 18, 238};
            Color bd = selected ? Palette::UI_GOLD : Color{138, 96, 56, 210};
            UIHelper::DrawPanel(card, bg, bd, 0.16f, selected ? 3.2f : 1.8f);

            // Relic icon
            DrawCircleV({card.x + 52.0f, card.y + 64.0f}, 34.0f, {32, 18, 12, 235});
            DrawCircleLines(static_cast<int>(card.x + 52.0f), static_cast<int>(card.y + 64.0f), 34.0f, rp.accentColor);
            DrawRelicIcon(rt, {card.x + 52.0f, card.y + 64.0f}, 1.35f, rp.accentColor);

            // Name & Stack transition badge
            UIHelper::DrawOutlinedText(rp.name, static_cast<int>(card.x + 102.0f), static_cast<int>(card.y + 16.0f),
                                       20, rp.accentColor, Palette::INK, 1);
            const char* stackBadge = (curStack == 0)
                                         ? "BARU! (x1)"
                                         : TextFormat("TUMPUK! x%d -> x%d", curStack, curStack + 1);
            UIHelper::DrawPanel({card.x + 368.0f, card.y + 14.0f, 152.0f, 28.0f},
                                {62, 42, 22, 240}, Palette::UI_GOLD, 0.35f, 1.5f);
            UIHelper::DrawCenteredText(stackBadge, static_cast<int>(card.x + 444.0f),
                                       static_cast<int>(card.y + 21.0f), 13, Palette::UI_GOLD);

            UIHelper::DrawTextSmooth(rp.shortEffect, static_cast<int>(card.x + 102.0f),
                                     static_cast<int>(card.y + 46.0f), 16, WHITE);
            DrawWrappedText(rp.desc, card.x + 102.0f, card.y + 72.0f, 416.0f, 13, {236, 218, 186, 255});
        }
    }
}

void MostWantedScene::DrawEndOverlay(const InputManager& input) const {
    const bool isVictory = (sim_.GetPhase() == MatchPhase::Victory);
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {24, 14, 10, 212});

    // Vintage Hand-Drawn Parchment WANTED POSTER!
    Rectangle poster = {310.0f, 34.0f, 660.0f, 652.0f};
    UIHelper::DrawPanel(poster, {238, 212, 162, 255}, {92, 54, 28, 255}, 0.04f, 4.5f);
    DrawRectangleLinesEx({poster.x + 12.0f, poster.y + 12.0f, poster.width - 24.0f, poster.height - 24.0f},
                         2.5f, {138, 86, 46, 220});

    UIHelper::DrawCenteredOutlinedText(
        isVictory ? "MOST WANTED - BURONAN LEGENDARIS!" : "TERTANGKAP! - POSTER BURONAN",
        640, 56, 28, isVictory ? Color{255, 206, 54, 255} : Color{236, 72, 62, 255}, Palette::INK, 2);

    // Side-by-side cowboy portraits
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {552.0f, 152.0f}, 42.0f);
    DrawCowboyHat({552.0f, 114.0f}, true, 1.15f, -4.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {728.0f, 152.0f}, 42.0f);
    DrawCowboyHat({728.0f, 114.0f}, false, 1.15f, 4.0f);

    // Giant Bounty Number
    std::string bountyStr = "BOUNTY RUN: " + FormatMoney(sim_.GetRunBounty());
    UIHelper::DrawCenteredOutlinedText(bountyStr.c_str(), 640, 212, 34, {218, 52, 38, 255}, Palette::INK, 2);
    if (newBountyRecord_) {
        UIHelper::DrawCenteredOutlinedText("REKOR BOUNTY BARU!", 640, 252, 16, {246, 156, 24, 255}, Palette::INK, 1);
    }

    // Persistent Saloon Gold Saved Pill + Playground Stars!
    UIHelper::DrawPanel({366.0f, 278.0f, 548.0f, 44.0f}, {72, 44, 22, 245}, Palette::UI_GOLD, 0.35f, 2.2f);
    std::string goldSaved = "+" + FormatMoney(sim_.GetRunGoldEarned()) + " KOIN BURONAN TERSIMPAN KE SALOON!";
    UIHelper::DrawCenteredText(goldSaved.c_str(), 640, 292, 16, {132, 248, 154, 255});

    if (isVictory && lastStarsEarned_ > 0) {
        UIHelper::DrawPanel({454.0f, 330.0f, 372.0f, 34.0f}, {56, 112, 66, 245}, Palette::UI_GOLD, 0.35f, 2.0f);
        UIHelper::DrawCenteredText(TextFormat("+%d BINTANG TAMAN! (Total: %d)",
                                              lastStarsEarned_, SaveManager::Get().playgroundStars),
                                   640, 339, 15, Palette::UI_GOLD);
    }

    // Stats summary strip
    const auto& p1 = sim_.GetHero(PlayerId::Tupi);
    const auto& p2 = sim_.GetHero(PlayerId::Rara);
    std::string statsLine = TextFormat("Wave: %d  |  Kill Tupi: %d  |  Kill Rara: %d  |  Total Relic: %d",
                                       sim_.GetCurrentWave(), p1.kills, p2.kills, p1.totalRelics + p2.totalRelics);
    UIHelper::DrawCenteredText(statsLine.c_str(), 640, 384, 16, {74, 42, 22, 255});
    std::string totalWallet = "Total Dompet Saloon: " + FormatMoney(SaveManager::Get().mostWantedGold);
    UIHelper::DrawCenteredText(totalWallet.c_str(), 640, 412, 16, {126, 74, 26, 255});

    // Buttons
    const char* vicOpts[4] = {
        "LANJUT ENDLESS BURONAN!",
        "KE SALOON UPGRADE ($)",
        "MAIN LAGI (WAVE 1)",
        "KEMBALI KE PLAYGROUND"
    };
    const char* defOpts[3] = {
        "KE SALOON UPGRADE ($)",
        "COBA LAGI (WAVE 1)",
        "KEMBALI KE PLAYGROUND"
    };
    const int optCount = isVictory ? 4 : 3;
    float btnStartY = isVictory ? 464.0f : 492.0f;
    float btnGap = 52.0f;
    for (int i = 0; i < optCount; ++i) {
        Rectangle btn = {448.0f, btnStartY + i * btnGap, 384.0f, 44.0f};
        bool sel = (endSelection_ == i) || input.IsMouseHovered(btn);
        Color accent = (i == 0) ? Palette::UI_GOLD : ((i == optCount - 1) ? Color{212, 92, 74, 255} : Color{112, 186, 98, 255});
        UIHelper::DrawMenuButton(btn, isVictory ? vicOpts[i] : defOpts[i], sel, accent, visualTime_);
    }
}

void MostWantedScene::Draw(const InputManager& input) const {
    Vector2 shakeOff{0.0f, 0.0f};
    if (shakeTimer_ > 0.0f) {
        float mag = shakeIntensity_ * std::clamp(shakeTimer_ * 3.0f, 0.0f, 1.0f);
        shakeOff.x = std::sin(visualTime_ * 95.0f) * mag;
        shakeOff.y = std::cos(visualTime_ * 112.0f) * mag;
    }

    rlPushMatrix();
    rlTranslatef(shakeOff.x, shakeOff.y, 0.0f);
    DrawArena();
    DrawDynamiteAndFire();
    DrawPickups();
    DrawEnemies();
    DrawHeroes();
    DrawProjectiles();
    DrawLightningArcs();
    particles_.Draw();
    DrawFloatingTexts();
    rlPopMatrix();

    DrawHighNoonOverlay();

    const MatchPhase phase = sim_.GetPhase();
    if (phase == MatchPhase::Playing || phase == MatchPhase::LevelUpDraft) {
        DrawHUD(input);
        DrawBossBar();
        DrawWaveBanner();
    }

    if (phase == MatchPhase::SaloonLobby) {
        DrawSaloonLobbyOverlay(input);
    } else if (phase == MatchPhase::LevelUpDraft) {
        DrawRelicDraftOverlay(input);
    } else if (phase == MatchPhase::Victory || phase == MatchPhase::Defeat) {
        DrawEndOverlay(input);
    }
}

// ============================================================================
// Procedural Wild West Icon Renderers
// ============================================================================

void MostWantedScene::DrawWeaponIcon(CowboyWeapon type, Vector2 c, float s, float ang, Color accent) {
    float ca = std::cos(ang);
    float sa = std::sin(ang);
    auto rot = [&](float x, float y) -> Vector2 {
        return {c.x + (x * ca - y * sa) * s, c.y + (x * sa + y * ca) * s};
    };

    switch (type) {
        case CowboyWeapon::TwinRevolver:
            // Gleaming cowboy revolver
            DrawLineEx(rot(-6, 5), rot(-10, 12), 5.5f * s, {146, 86, 42, 255});
            DrawLineEx(rot(-6, 2), rot(16, 2), 6.5f * s, Palette::INK);
            DrawLineEx(rot(-5, 2), rot(15, 2), 4.0f * s, {218, 224, 236, 255});
            DrawCircleV(rot(1, 2), 4.8f * s, accent);
            break;

        case CowboyWeapon::CowboyShotgun:
            // Double-barrel frontier shotgun
            DrawLineEx(rot(-14, 4), rot(-5, 2), 7.0f * s, {142, 78, 38, 255});
            DrawLineEx(rot(-5, 0), rot(17, 0), 8.0f * s, Palette::INK);
            DrawLineEx(rot(-4, -1.5f), rot(16, -1.5f), 3.0f * s, {178, 186, 198, 255});
            DrawLineEx(rot(-4, 1.8f), rot(16, 1.8f), 3.0f * s, accent);
            break;

        case CowboyWeapon::DynamiteToss:
            // Red TNT dynamite stick with sparkling golden fuse
            DrawLineEx(rot(-9, 0), rot(9, 0), 10.5f * s, Palette::INK);
            DrawLineEx(rot(-8, 0), rot(8, 0), 7.5f * s, {236, 56, 48, 255});
            DrawLineEx(rot(-2, -4), rot(-2, 4), 2.5f * s, {48, 48, 56, 255});
            DrawLineEx(rot(9, 0), rot(15, -5), 2.2f * s, {236, 218, 182, 255});
            DrawCircleV(rot(15, -5), 4.2f * s, Palette::UI_GOLD);
            break;

        case CowboyWeapon::FrontierBow:
            // Curved frontier recurve bow + arrow
            DrawLineEx(rot(-4, -13), rot(4, 0), 4.0f * s, {168, 106, 54, 255});
            DrawLineEx(rot(4, 0), rot(-4, 13), 4.0f * s, {168, 106, 54, 255});
            DrawLineEx(rot(-4, -13), rot(-4, 13), 1.6f * s, {246, 238, 218, 255});
            DrawLineEx(rot(-8, 0), rot(14, 0), 3.0f * s, accent);
            DrawCircleV(rot(14, 0), 3.5f * s, Palette::UI_GOLD);
            break;
    }
}

void MostWantedScene::DrawRelicIcon(RelicType type, Vector2 c, float s, Color accent) {
    switch (type) {
        case RelicType::Ricochet:
            DrawLineEx({c.x - 10 * s, c.y + 8 * s}, {c.x, c.y - 8 * s}, 3.5f * s, accent);
            DrawLineEx({c.x, c.y - 8 * s}, {c.x + 11 * s, c.y + 6 * s}, 3.5f * s, accent);
            DrawCircleV({c.x, c.y - 8 * s}, 4.5f * s, Palette::UI_GOLD);
            break;
        case RelicType::Multishot:
            DrawCircleV({c.x - 7 * s, c.y - 6 * s}, 4.5f * s, accent);
            DrawCircleV({c.x + 6 * s, c.y}, 5.0f * s, Palette::UI_GOLD);
            DrawCircleV({c.x - 7 * s, c.y + 7 * s}, 4.5f * s, accent);
            break;
        case RelicType::ExplosiveCrit:
            DrawStarShape(c, 13.0f * s, 6.0f * s, 7, 15.0f, accent, Palette::UI_GOLD);
            break;
        case RelicType::FireDash:
            DrawCircleV({c.x, c.y + 3 * s}, 9.5f * s, accent);
            DrawTriangle({c.x - 8 * s, c.y + 1 * s}, {c.x + 8 * s, c.y + 1 * s}, {c.x, c.y - 13 * s}, {255, 224, 82, 255});
            break;
        case RelicType::VampireFangs:
            DrawCircleV({c.x - 5 * s, c.y - 3 * s}, 6.5f * s, accent);
            DrawCircleV({c.x + 5 * s, c.y - 3 * s}, 6.5f * s, accent);
            DrawTriangle({c.x - 11 * s, c.y - 1 * s}, {c.x + 11 * s, c.y - 1 * s}, {c.x, c.y + 12 * s}, accent);
            break;
        case RelicType::AutoTurret:
            DrawCircleV(c, 9.0f * s, accent);
            DrawLineEx(c, {c.x + 13 * s, c.y - 4 * s}, 5.0f * s, {226, 232, 242, 255});
            DrawCircleV(c, 3.8f * s, Palette::UI_GOLD);
            break;
        case RelicType::LuckyDice:
            DrawRectangleRounded({c.x - 10 * s, c.y - 10 * s, 20 * s, 20 * s}, 0.25f, 6, accent);
            DrawCircleV({c.x - 4 * s, c.y - 4 * s}, 2.2f * s, Palette::INK);
            DrawCircleV({c.x + 4 * s, c.y + 4 * s}, 2.2f * s, Palette::INK);
            DrawCircleV(c, 2.2f * s, Palette::INK);
            break;
        case RelicType::ChainZap:
            DrawLineEx({c.x + 4 * s, c.y - 12 * s}, {c.x - 4 * s, c.y}, 4.0f * s, accent);
            DrawLineEx({c.x - 4 * s, c.y}, {c.x + 4 * s, c.y}, 4.0f * s, WHITE);
            DrawLineEx({c.x + 4 * s, c.y}, {c.x - 5 * s, c.y + 12 * s}, 4.0f * s, accent);
            break;
        case RelicType::GiantBullets:
            DrawCircleV(c, 12.0f * s, Palette::INK);
            DrawCircleV(c, 9.5f * s, accent);
            DrawCircleV({c.x - 3 * s, c.y - 3 * s}, 3.5f * s, WHITE);
            break;
        case RelicType::QuickdrawBoots:
            DrawRectangleRounded({c.x - 9 * s, c.y - 8 * s, 11 * s, 14 * s}, 0.25f, 6, accent);
            DrawRectangleRounded({c.x - 9 * s, c.y + 2 * s, 19 * s, 8 * s}, 0.35f, 6, accent);
            DrawStarShape({c.x - 10 * s, c.y + 5 * s}, 4.5f * s, 2.0f * s, 5, 0.0f, Palette::UI_GOLD, Palette::INK);
            break;
    }
}

void MostWantedScene::DrawMetaUpgradeIcon(MetaUpgradeId id, Vector2 c, float s, Color accent) {
    switch (id) {
        case MetaUpgradeId::GoldBullets:
            DrawCircleV(c, 9.5f * s, accent);
            DrawCircleV({c.x - 2.5f * s, c.y - 2.5f * s}, 3.2f * s, WHITE);
            break;
        case MetaUpgradeId::QuickTrigger:
            DrawStarShape(c, 11.5f * s, 5.0f * s, 6, 0.0f, accent, Palette::INK);
            break;
        case MetaUpgradeId::Sharpshooter:
            DrawCircleLines(static_cast<int>(c.x), static_cast<int>(c.y), 10.0f * s, accent);
            DrawLineEx({c.x - 12 * s, c.y}, {c.x + 12 * s, c.y}, 2.2f * s, accent);
            DrawLineEx({c.x, c.y - 12 * s}, {c.x, c.y + 12 * s}, 2.2f * s, accent);
            break;
        case MetaUpgradeId::CowboyVest:
            DrawRectangleRounded({c.x - 9 * s, c.y - 10 * s, 18 * s, 20 * s}, 0.28f, 6, accent);
            DrawCircleV({c.x, c.y}, 3.5f * s, Palette::UI_GOLD);
            break;
        case MetaUpgradeId::SpurBoots:
            DrawRelicIcon(RelicType::QuickdrawBoots, c, s * 0.9f, accent);
            break;
        case MetaUpgradeId::GoldMagnet:
            DrawRing(c, 5.5f * s, 10.0f * s, 180.0f, 360.0f, 16, accent);
            DrawRectangle(static_cast<int>(c.x - 10 * s), static_cast<int>(c.y), static_cast<int>(4.5f * s), static_cast<int>(8 * s), WHITE);
            DrawRectangle(static_cast<int>(c.x + 5.5f * s), static_cast<int>(c.y), static_cast<int>(4.5f * s), static_cast<int>(8 * s), WHITE);
            break;
        case MetaUpgradeId::WantedPoster:
            DrawRectangleRounded({c.x - 8 * s, c.y - 11 * s, 16 * s, 22 * s}, 0.15f, 4, {236, 208, 152, 255});
            UIHelper::DrawCenteredText("$", static_cast<int>(c.x), static_cast<int>(c.y - 7 * s), static_cast<int>(15 * s), accent);
            break;
        case MetaUpgradeId::RelicSatchel:
            DrawRectangleRounded({c.x - 10 * s, c.y - 7 * s, 20 * s, 15 * s}, 0.3f, 6, accent);
            DrawCircleV({c.x, c.y + 1 * s}, 3.2f * s, Palette::UI_GOLD);
            break;
    }
}

void MostWantedScene::DrawWrappedText(const char* text, float x, float y, float maxWidth, int fontSize, Color color) {
    if (!text) return;
    std::string str(text);
    std::string line;
    float curY = y;
    size_t pos = 0;
    while (pos < str.size()) {
        size_t nextSpace = str.find(' ', pos);
        if (nextSpace == std::string::npos) nextSpace = str.size();
        std::string word = str.substr(pos, nextSpace - pos);
        std::string candidate = line.empty() ? word : (line + " " + word);
        if (!line.empty() && UIHelper::MeasureTextSmooth(candidate.c_str(), fontSize) > static_cast<int>(maxWidth)) {
            UIHelper::DrawTextSmooth(line.c_str(), static_cast<int>(x), static_cast<int>(curY), fontSize, color);
            curY += static_cast<float>(fontSize + 4);
            line = word;
        } else {
            line = candidate;
        }
        pos = nextSpace + 1;
    }
    if (!line.empty()) {
        UIHelper::DrawTextSmooth(line.c_str(), static_cast<int>(x), static_cast<int>(curY), fontSize, color);
    }
}

} // namespace trp
