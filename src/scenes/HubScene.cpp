#include "scenes/HubScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Customization.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "core/SettingsManager.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

HubScene::HubScene() {
    InitEnvironment();
    Reset();
}

void HubScene::InitEnvironment() {
    mapRenderer_.BuildLayout(playBounds_);

    // 8 Physical Playground Park Attractions arranged neatly around a wide open Alun-Alun courtyard!
    //   North Row (3): Adu Sapi (NW), Most Wanted Saloon (N), Kabur dari Labirin (NE)
    //   Side Wings (2): Gedung Olahraga (W), Kebun Zombie (E)
    //   South Row (3): Duel Taman (SW), Rumah Tupi & Rara (S), Ekspedisi LEGO (SE)
    attractions_[0] = PhysicalAttraction{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur Rodeo",
        {284.0f, 152.0f},
        {284.0f, 214.0f},
        176.0f,
        96.0f,
        {246, 152, 48, 255}
    };

    attractions_[1] = PhysicalAttraction{
        SceneType::PertahankanBenteng,
        "MOST WANTED",
        "Co-op Survivor Incremental",
        {640.0f, 154.0f},
        {640.0f, 214.0f},
        176.0f,
        96.0f,
        {246, 176, 52, 255}
    };

    attractions_[2] = PhysicalAttraction{
        SceneType::KebunZombie,
        "KEBUN ZOMBIE",
        "PvZ Klasik: 50 Level + 11 Survival",
        {1122.0f, 356.0f},
        {1122.0f, 422.0f},
        382.0f,
        96.0f,
        {116, 218, 76, 255}
    };

    attractions_[3] = PhysicalAttraction{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle 15 Stage",
        {996.0f, 152.0f},
        {996.0f, 216.0f},
        186.0f,
        96.0f,
        {62, 204, 136, 255}
    };

    attractions_[4] = PhysicalAttraction{
        SceneType::GedungOlahraga,
        "GEDUNG OLAHRAGA",
        "4 Cabang: Tenis, Boling, Panahan & Bola",
        {154.0f, 356.0f},
        {154.0f, 422.0f},
        382.0f,
        96.0f,
        {58, 178, 248, 255}
    };

    attractions_[5] = PhysicalAttraction{
        SceneType::DuelTaman,
        "DUEL TAMAN",
        "Versus - Duel Chibi 3D",
        {284.0f, 524.0f},
        {284.0f, 590.0f},
        548.0f,
        96.0f,
        {244, 82, 96, 255}
    };

    attractions_[6] = PhysicalAttraction{
        SceneType::RumahKostum,
        "RUMAH TUPI & RARA",
        "Dekorasi 3 Ruang & Lemari 3D",
        {640.0f, 528.0f},
        {640.0f, 594.0f},
        554.0f,
        96.0f,
        {248, 108, 166, 255}
    };

    attractions_[7] = PhysicalAttraction{
        SceneType::GerbangPetualangan,
        "EKSPEDISI LEGO",
        "Co-op 3D - 5 Stage & Boss",
        {996.0f, 524.0f},
        {996.0f, 590.0f},
        548.0f,
        96.0f,
        {246, 192, 46, 255}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    SaveManager::EvaluateTrophies();
    Reset();
}

void HubScene::QuickSetGoldenHour() {
    worldEnv_.SetOverride(SeasonType::Spring, DayPeriod::Sore, WeatherType::Clear, true);
}

void HubScene::QuickSetEnvironment(SeasonType season, DayPeriod period, WeatherType weather) {
    worldEnv_.SetOverride(season, period, weather, true);
}

void HubScene::QuickOpenTrophyModal() {
    trophyModalOpen_ = true;
    inputGuard_ = 0.0f;
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {594.0f, 356.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {686.0f, 356.0f};
    players_[1].facing = {0.0f, 1.0f};

    for (auto& a : attractions_) {
        a.reactAmount = 0.0f;
        a.activationTimer = 0.0f;
        a.p1Near = false;
        a.p2Near = false;
        a.wasAnyNear = false;
        a.sparkleTimer = 0.0f;
    }

    nearTrophyMonument_ = false;
    trophyModalOpen_ = false;
    trophyReact_ = 0.0f;

    particles_.Clear();
    ambientTimer_ = 0.0f;
    inputGuard_ = 0.25f;
    zoneTriggered_ = false;
}

void HubScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;
    // Real-time local OS clock + Northern Hemisphere 4-season & probabilistic weather engine!
    worldEnv_.Update(dt);
    particles_.Update(dt);

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
    }

    // Handle Papan Trofi Modal when open
    if (trophyModalOpen_) {
        Rectangle modal{SCREEN_WIDTH * 0.5f - 390.0f, 66.0f, 780.0f, 588.0f};
        Rectangle closeBtn{modal.x + 230.0f, modal.y + modal.height - 68.0f, modal.width - 460.0f, 46.0f};
        bool clickedClose = input.IsMouseClicked(closeBtn) ||
                            (input.IsMouseLeftPressed() && !input.IsMouseHovered(modal));
        if (inputGuard_ <= 0.0f &&
            (input.IsAnyConfirmPressed() || input.IsAnyCancelPressed() || input.IsAnyPausePressed() || clickedClose)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            trophyModalOpen_ = false;
            inputGuard_ = 0.22f;
        }
        return;
    }

    // Clickable top HUD pills (Menu, Real-Time Clock/Season/Weather preview cycle, Fullscreen)
    Rectangle menuBtn{14.0f, 12.0f, 146.0f, 36.0f};
    Rectangle todPill{912.0f, 8.0f, 218.0f, 44.0f};
    Rectangle f11Badge{1138.0f, 12.0f, 128.0f, 36.0f};
    if (inputGuard_ <= 0.0f) {
        if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(menuBtn)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            manager.RequestSceneChange(SceneType::MainMenu);
            return;
        }
        if (input.IsMouseClicked(todPill)) {
            AudioManager::PlaySfx(SfxType::UiMove);
            worldEnv_.CyclePreviewPreset();
        }
        if (input.IsMouseClicked(f11Badge)) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
            SettingsManager::RequestFullscreenToggle();
        }
    }

    // Gentle sunlit meadow sparkles & drifting blossom petals
    const bool highAnim = (SettingsManager::Get().animQuality == AnimationQuality::High);
    ambientTimer_ -= dt;
    if (ambientTimer_ <= 0.0f) {
        Particle p;
        p.pos = {static_cast<float>(GetRandomValue(90, SCREEN_WIDTH - 90)),
                 static_cast<float>(GetRandomValue(112, 585))};
        p.vel = {static_cast<float>(GetRandomValue(8, 22)), static_cast<float>(GetRandomValue(-14, -4))};
        p.size = 3.2f;
        p.endSize = 0.6f;
        p.maxLife = 2.6f;
        p.life = p.maxLife;
        p.drag = 0.99f;
        bool isPetal = (GetRandomValue(0, 3) == 0);
        p.color = isPetal ? ColorAlpha({255, 198, 222, 255}, 0.72f)
                          : ColorAlpha({255, 250, 184, 255}, 0.56f);
        p.shape = ParticleShape::Circle;
        particles_.Spawn(p);
        ambientTimer_ = highAnim ? 0.38f : 0.90f;
    }

    UpdatePlayer(players_[0], input.GetState(PlayerId::Tupi), dt);
    UpdatePlayer(players_[1], input.GetState(PlayerId::Rara), dt);
    ResolvePlayerSeparation();

    // Check Trophy Board Monument proximity & click
    auto distToMonument = [&](Vector2 p) {
        float dx = p.x - trophyMonumentPos_.x;
        float dy = p.y - trophyMonumentPos_.y;
        return std::sqrt(dx * dx + dy * dy);
    };
    bool p1Mon = distToMonument(players_[0].pos) <= 64.0f;
    bool p2Mon = distToMonument(players_[1].pos) <= 64.0f;
    bool wasNearMon = nearTrophyMonument_;
    nearTrophyMonument_ = p1Mon || p2Mon;
    if (nearTrophyMonument_ && !wasNearMon) {
        AudioManager::PlaySfx(SfxType::AttractionHover);
    }
    trophyReact_ += ((nearTrophyMonument_ ? 1.0f : 0.0f) - trophyReact_) * std::min(1.0f, dt * 8.0f);

    Rectangle monClickRect{trophyMonumentPos_.x - 42.0f, trophyMonumentPos_.y - 54.0f, 84.0f, 76.0f};
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    if (inputGuard_ <= 0.0f &&
        ((p1Mon && s1.action1Pressed) || (p2Mon && s2.action1Pressed) || input.IsMouseClicked(monClickRect))) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        trophyModalOpen_ = true;
        inputGuard_ = 0.22f;
        return;
    }

    UpdateAttractions(dt, input, manager);
}

void HubScene::UpdatePlayer(HubPlayer& player, const PlayerInputState& input, float dt) {
    constexpr float moveSpeed = 270.0f;
    constexpr float gravity = 1100.0f;
    constexpr float hopImpulse = 340.0f;

    float moveMag = std::sqrt(input.move.x * input.move.x + input.move.y * input.move.y);
    player.isMoving = moveMag > 0.08f;

    if (player.isMoving) {
        player.pos.x += input.move.x * moveSpeed * dt;
        player.pos.y += input.move.y * moveSpeed * dt;
        player.facing = {input.move.x / moveMag, input.move.y / moveMag};
        player.walkPhase += dt * (0.75f + 0.5f * moveMag);

        player.dustTimer -= dt;
        if (player.dustTimer <= 0.0f) {
            if (player.hopHeight <= 1.0f) {
                particles_.EmitDust({player.pos.x, player.pos.y + 2.0f});
            }
            CharacterRenderer::EmitTrailParticle(particles_, player.id, player.pos, elapsedTime_);
            player.dustTimer = 0.11f;
        }
    } else {
        player.walkPhase += dt;
    }

    // Action 1: Hop when exploring open park (when near an attraction or trophy monument, Action 1 interacts!)
    if (input.action1Pressed && player.nearAttractionIdx < 0 && !nearTrophyMonument_ && player.hopHeight <= 0.5f) {
        player.hopVel = hopImpulse;
        AudioManager::PlaySfx(SfxType::Hop);
        particles_.EmitDust({player.pos.x, player.pos.y + 3.0f}, {255, 248, 224, 210}, 5);
    }

    if (player.hopHeight > 0.0f || player.hopVel > 0.0f) {
        player.hopHeight += player.hopVel * dt;
        player.hopVel -= gravity * dt;
        if (player.hopHeight <= 0.0f) {
            player.hopHeight = 0.0f;
            player.hopVel = 0.0f;
            particles_.EmitDust({player.pos.x, player.pos.y + 3.0f}, {235, 224, 198, 200}, 4);
        }
    }

    // Action 2: Joyful wave & star burst!
    if (input.action2Pressed) {
        player.emoteTimer = 0.75f;
        AudioManager::PlaySfx(SfxType::UiMove);
        Color burstColor = (player.id == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        particles_.EmitBurst({player.pos.x, player.pos.y - 26.0f}, burstColor, 10, 45.0f, 130.0f, 4.0f, 7.5f, 0.5f, ParticleShape::Star);
        particles_.EmitRing({player.pos.x, player.pos.y - 12.0f}, burstColor, 8.0f, 44.0f, 0.35f);
    }
    if (player.emoteTimer > 0.0f) {
        player.emoteTimer = std::max(0.0f, player.emoteTimer - dt);
    }

    // Smoothly glide around the west lily pond & central plaza fountain so players stay on dry land
    auto glideAroundEllipse = [&](Vector2 center, float rx, float ry) {
        if (rx <= 1.0f || ry <= 1.0f) return;
        float dx = (player.pos.x - center.x) / rx;
        float dy = (player.pos.y - center.y) / ry;
        float d2 = dx * dx + dy * dy;
        if (d2 < 1.0f && d2 > 0.0001f) {
            float invD = 1.0f / std::sqrt(d2);
            player.pos.x = center.x + dx * invD * rx;
            player.pos.y = center.y + dy * invD * ry;
        }
    };
    glideAroundEllipse(mapRenderer_.GetPondCenter(), mapRenderer_.GetPondCollisionRadiusX(), mapRenderer_.GetPondCollisionRadiusY());
    glideAroundEllipse(mapRenderer_.GetFountainCenter(), mapRenderer_.GetFountainCollisionRadiusX(), mapRenderer_.GetFountainCollisionRadiusY());

    player.pos.x = std::clamp(player.pos.x, playBounds_.x + 24.0f, playBounds_.x + playBounds_.width - 24.0f);
    player.pos.y = std::clamp(player.pos.y, playBounds_.y + 32.0f, playBounds_.y + playBounds_.height - 16.0f);
}

void HubScene::ResolvePlayerSeparation() {
    constexpr float minDist = 34.0f;
    Vector2 diff{players_[1].pos.x - players_[0].pos.x, players_[1].pos.y - players_[0].pos.y};
    float dist = std::sqrt(diff.x * diff.x + diff.y * diff.y);
    if (dist > 0.001f && dist < minDist) {
        float overlap = (minDist - dist) * 0.5f;
        float nx = diff.x / dist;
        float ny = diff.y / dist;
        players_[0].pos.x -= nx * overlap;
        players_[0].pos.y -= ny * overlap;
        players_[1].pos.x += nx * overlap;
        players_[1].pos.y += ny * overlap;
    }
}

void HubScene::LaunchAttraction(const PhysicalAttraction& attr, SceneManager& manager) {
    zoneTriggered_ = true;
    AudioManager::PlaySfx(SfxType::AttractionEnter);
    particles_.EmitBurst(attr.center, Palette::UI_GOLD, 28, 70.0f, 230.0f, 4.5f, 9.5f, 0.7f, ParticleShape::Star);
    manager.RequestSceneChange(attr.targetScene);
}

void HubScene::UpdateAttractions(float dt, const InputManager& input, SceneManager& manager) {
    if (zoneTriggered_) {
        return;
    }

    players_[0].nearAttractionIdx = -1;
    players_[1].nearAttractionIdx = -1;

    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);

    for (size_t i = 0; i < attractions_.size(); ++i) {
        auto& attr = attractions_[i];

        auto distTo = [&](Vector2 p) {
            float dx = p.x - attr.center.x;
            float dy = p.y - attr.center.y;
            return std::sqrt(dx * dx + dy * dy);
        };

        attr.p1Near = distTo(players_[0].pos) <= attr.interactionRadius;
        attr.p2Near = distTo(players_[1].pos) <= attr.interactionRadius;
        bool anyNear = attr.p1Near || attr.p2Near;
        bool bothNear = attr.p1Near && attr.p2Near;

        if (attr.p1Near) {
            players_[0].nearAttractionIdx = static_cast<int>(i);
            if (!players_[0].isMoving) {
                Vector2 to{attr.center.x - players_[0].pos.x, attr.center.y - players_[0].pos.y};
                float len = std::sqrt(to.x * to.x + to.y * to.y);
                if (len > 1.0f) players_[0].facing = {to.x / len, to.y / len};
            }
        }
        if (attr.p2Near) {
            players_[1].nearAttractionIdx = static_cast<int>(i);
            if (!players_[1].isMoving) {
                Vector2 to{attr.center.x - players_[1].pos.x, attr.center.y - players_[1].pos.y};
                float len = std::sqrt(to.x * to.x + to.y * to.y);
                if (len > 1.0f) players_[1].facing = {to.x / len, to.y / len};
            }
        }

        if (anyNear && !attr.wasAnyNear) {
            AudioManager::PlaySfx(SfxType::AttractionHover);
        }
        attr.wasAnyNear = anyNear;

        float targetReact = anyNear ? 1.0f : 0.0f;
        attr.reactAmount += (targetReact - attr.reactAmount) * std::min(1.0f, dt * 8.0f);

        if (anyNear) {
            attr.sparkleTimer -= dt;
            if (attr.sparkleTimer <= 0.0f) {
                float ang = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
                float r = static_cast<float>(GetRandomValue(22, 68));
                Vector2 sp{attr.center.x + std::cos(ang) * r, attr.center.y + std::sin(ang) * r * 0.65f};
                particles_.EmitBurst(sp, attr.accentColor, 2, 18.0f, 55.0f, 3.0f, 5.5f, 0.4f, ParticleShape::Star);
                attr.sparkleTimer = bothNear ? 0.14f : 0.30f;
            }
        }

        // Instant proximity interaction via Action 1 (F / K / A) OR automatic 1.5s dual-player stand!
        if (inputGuard_ <= 0.0f) {
            if ((attr.p1Near && s1.action1Pressed) || (attr.p2Near && s2.action1Pressed)) {
                LaunchAttraction(attr, manager);
                return;
            }
        }

        if (bothNear) {
            attr.activationTimer += dt;
            if (attr.activationTimer >= HUB_ZONE_ACTIVATION_TIME) {
                attr.activationTimer = HUB_ZONE_ACTIVATION_TIME;
                LaunchAttraction(attr, manager);
                return;
            }
        } else {
            attr.activationTimer = std::max(0.0f, attr.activationTimer - dt * 2.2f);
        }
    }
}

std::string HubScene::FormatAttractionStatBadge(SceneType scene) const {
    char buf[40];
    switch (scene) {
        case SceneType::AduSapi:
            if (sessionStats_.aduSapiTupiWins + sessionStats_.aduSapiRaraWins > 0) {
                std::snprintf(buf, sizeof(buf), "%d - %d", sessionStats_.aduSapiTupiWins, sessionStats_.aduSapiRaraWins);
                return buf;
            }
            break;
        case SceneType::PertahankanBenteng: {
            const auto& save = SaveManager::Get();
            if (save.mostWantedBestBounty > 0) {
                if (save.mostWantedBestBounty >= 1000) {
                    std::snprintf(buf, sizeof(buf), "$%.1fk", static_cast<double>(save.mostWantedBestBounty) / 1000.0);
                } else {
                    std::snprintf(buf, sizeof(buf), "$%lld", save.mostWantedBestBounty);
                }
                return buf;
            }
            if (sessionStats_.bentengWins > 0) {
                std::snprintf(buf, sizeof(buf), "Menang %d", sessionStats_.bentengWins);
                return buf;
            }
            break;
        }
        case SceneType::KaburLabirin:
            if (sessionStats_.labirinClears > 0) {
                std::snprintf(buf, sizeof(buf), "Clear %d", sessionStats_.labirinClears);
                return buf;
            }
            break;
        case SceneType::DuelTaman:
            if (sessionStats_.duelTupiWins + sessionStats_.duelRaraWins > 0) {
                std::snprintf(buf, sizeof(buf), "%d - %d", sessionStats_.duelTupiWins, sessionStats_.duelRaraWins);
                return buf;
            }
            break;
        case SceneType::BolaTaman:
            if (sessionStats_.bolaTupiWins + sessionStats_.bolaRaraWins > 0) {
                std::snprintf(buf, sizeof(buf), "%d - %d", sessionStats_.bolaTupiWins, sessionStats_.bolaRaraWins);
                return buf;
            }
            break;
        case SceneType::KebunZombie:
            if (sessionStats_.zombieEndlessBestFlag > 0 && sessionStats_.zombieWins > 0) {
                std::snprintf(buf, sizeof(buf), "M:%d | E:B%d", sessionStats_.zombieWins, sessionStats_.zombieEndlessBestFlag);
                return buf;
            } else if (sessionStats_.zombieEndlessBestFlag > 0) {
                std::snprintf(buf, sizeof(buf), "Endless B%d", sessionStats_.zombieEndlessBestFlag);
                return buf;
            } else if (sessionStats_.zombieWins > 0) {
                std::snprintf(buf, sizeof(buf), "Menang %d", sessionStats_.zombieWins);
                return buf;
            }
            break;
        case SceneType::GedungOlahraga: {
            int tWins = sessionStats_.sportTupiWins + sessionStats_.bolaTupiWins;
            int rWins = sessionStats_.sportRaraWins + sessionStats_.bolaRaraWins;
            if (tWins + rWins > 0) {
                std::snprintf(buf, sizeof(buf), "%d - %d", tWins, rWins);
                return buf;
            }
            break;
        }
        case SceneType::GerbangPetualangan: {
            const auto& save = SaveManager::Get();
            if (save.introAdventureCleared) {
                return "Tamat!";
            }
            if (save.adventureClearedMask != 0u || save.adventureUnlockedStage > 1) {
                std::snprintf(buf, sizeof(buf), "Stage %d/5", save.adventureUnlockedStage);
                return buf;
            }
            break;
        }
        default:
            break;
    }
    return {};
}

void HubScene::Draw(const InputManager& input) const {
    // Build lightweight render snapshots for PlaygroundMapRenderer
    std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT> attrInfos{};
    for (size_t i = 0; i < attractions_.size(); ++i) {
        const auto& a = attractions_[i];
        attrInfos[i] = AttractionRenderInfo{
            a.targetScene,
            a.title,
            a.description,
            FormatAttractionStatBadge(a.targetScene),
            a.center,
            a.signPos,
            a.sortY,
            a.interactionRadius,
            a.accentColor,
            a.reactAmount,
            a.activationTimer,
            a.p1Near,
            a.p2Near
        };
    }

    std::array<HubPlayerRenderInfo, PLAYER_COUNT> playerInfos{};
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& p = players_[i];
        CharacterVisualState vs;
        vs.pos = p.pos;
        vs.facing = p.facing;
        vs.walkPhase = p.walkPhase;
        vs.isMoving = p.isMoving;
        vs.hopHeight = p.hopHeight;
        vs.emoteTimer = p.emoteTimer;
        vs.scale = 1.06f;
        vs.showNameTag = true;
        playerInfos[i] = HubPlayerRenderInfo{p.id, vs};
    }

    const EnvironmentSnapshot& env = worldEnv_.GetSnapshot();

    // Layer 0-2: Seasonal meadow, Alun-Alun promenade ring, open lawn & attraction aprons
    mapRenderer_.DrawGroundAndPaths(attrInfos, elapsedTime_, env);

    // Layer 3: Depth-sorted (Y-sorted) attractions, seasonal trees/bushes, benches, lamps, AND Tupi & Rara
    mapRenderer_.DrawYSortedWorld(attrInfos, playerInfos, elapsedTime_, env);

    // Layer 3.5: Physical wooden Trophy & 2P Rivalry Board Monument at NE Garden Pocket
    DrawTrophyMonument(input);

    // Layer 4: Particles, butterflies, fireflies & silky crossfaded seasonal weather effects
    particles_.Draw();
    mapRenderer_.DrawAmbientLife(elapsedTime_, env);

    // Layer 4.5: Smooth Pagi/Siang/Sore/Malam lighting, twilight lantern halos, mist, frost & storm shimmer
    mapRenderer_.DrawAtmosphericOverlay(elapsedTime_, env);

    // Layer 5: Grounded physical wooden attraction signboards & expanded interaction cards
    mapRenderer_.DrawAttractionSignboards(attrInfos, elapsedTime_);

    // Layer 6: Polished park-cohesive HUD (with Bintang Taman & Time-of-Day pills)
    DrawHeaderAndHUD(input);

    // Layer 7: Papan Trofi, Bintang & Rivalitas 2P modal when opened
    if (trophyModalOpen_) {
        DrawTrophyModal(input);
    }
}

void HubScene::DrawTrophyMonument(const InputManager& input) const {
    Vector2 p = trophyMonumentPos_;
    Rectangle clickRect{p.x - 46.0f, p.y - 58.0f, 92.0f, 82.0f};
    bool hovered = input.IsMouseHovered(clickRect) || nearTrophyMonument_;
    float lift = trophyReact_ * 3.0f + (hovered ? std::sin(elapsedTime_ * 6.0f) * 1.5f : 0.0f);

    // Warm sunlit ground shadow & stone pedestal base
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 12.0f), 40.0f, 13.0f, ColorAlpha(Palette::INK, 0.28f));
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 9.0f), 35.0f, 11.0f, Palette::INK);
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 8.0f), 32.0f, 9.5f, {178, 172, 162, 255});

    if (hovered) {
        DrawCircleGradient(static_cast<int>(p.x), static_cast<int>(p.y - 16.0f), 58.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.32f), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }

    // Twin wooden signboard posts
    DrawRectangleRounded({p.x - 26.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx({p.x - 26.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, 2.0f, Palette::INK);
    DrawRectangleRounded({p.x + 18.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx({p.x + 18.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, 2.0f, Palette::INK);

    // Carved wooden Trophy & 2P Rivalry Board plaque
    Rectangle board{p.x - 46.0f, p.y - 54.0f - lift, 92.0f, 46.0f};
    UIHelper::DrawWoodBanner(board, 0.22f);
    if (hovered) {
        DrawRectangleRoundedLinesEx({board.x - 2.0f, board.y - 2.0f, board.width + 4.0f, board.height + 4.0f},
                                    0.24f, 6, 2.4f, Palette::UI_GOLD);
    }

    // Gleaming golden trophy perched atop the board
    UIHelper::DrawTrophyIcon({p.x, board.y - 4.0f}, 0.82f, Palette::UI_GOLD);

    const auto& st = SaveManager::Get().stats;
    int tupiTotal = st.aduSapiTupiWins + st.duelTupiWins + st.bolaTupiWins + st.sportTupiWins;
    int raraTotal = st.aduSapiRaraWins + st.duelRaraWins + st.bolaRaraWins + st.sportRaraWins;
    int unlocked = SaveManager::CountUnlockedTrophies();
    constexpr int kTrophyTotal = static_cast<int>(TrophyId::Count);

    char cntBuf[28];
    std::snprintf(cntBuf, sizeof(cntBuf), "TROFI %d/%d", unlocked, kTrophyTotal);
    UIHelper::DrawCenteredOutlinedText(cntBuf, static_cast<int>(p.x), static_cast<int>(board.y + 9.0f),
                                       11, Palette::UI_GOLD, Palette::INK, 1);

    char rivBuf[28];
    std::snprintf(rivBuf, sizeof(rivBuf), "2P: %d - %d", tupiTotal, raraTotal);
    UIHelper::DrawCenteredOutlinedText(rivBuf, static_cast<int>(p.x), static_cast<int>(board.y + 25.0f),
                                       11, {255, 240, 206, 255}, Palette::INK, 1);

    if (hovered) {
        Rectangle prompt{p.x - 94.0f, board.y - 36.0f, 188.0f, 24.0f};
        UIHelper::DrawPanel(prompt, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.45f, 1.8f);
        UIHelper::DrawCenteredOutlinedText("Aksi 1 / Klik: Trofi & Rivalitas 2P", static_cast<int>(p.x),
                                           static_cast<int>(prompt.y + 5.0f), 11, WHITE, Palette::INK, 1);
    }
}

void HubScene::DrawTrophyModal(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 405.0f, 52.0f, 810.0f, 616.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.08f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GOLD, 0.08f, 3.0f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, modal.y + 38.0f}, 1.05f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, modal.y + 38.0f}, 1.05f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText("PAPAN TROFI & RIVALITAS 2P", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 14.0f),
                                       28, Palette::UI_GOLD, Palette::INK, 2);

    const auto& save = SaveManager::Get();
    const auto& st = save.stats;
    int totalStars = 0;
    for (int i = 0; i < 15; ++i) {
        if ((save.labirinStarsMask & (1u << i)) != 0u) ++totalStars;
    }

    constexpr int kTrophyTotal = static_cast<int>(TrophyId::Count);
    char subBuf[144];
    std::snprintf(subBuf, sizeof(subBuf),
                  "Bintang Taman: %d   |   Trofi: %d/%d   |   Bintang Labirin: %d/15   |   Stage Labirin: %d/15",
                  save.playgroundStars, SaveManager::CountUnlockedTrophies(), kTrophyTotal, totalStars, save.labirinMaxUnlockedLevel);
    UIHelper::DrawCenteredText(subBuf, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 48.0f), 14, Palette::UI_GREEN);

    // Highlighted 2P Couch Rivalry Header Banner (Tupi vs Rara Head-to-Head!)
    int tupiWins = st.aduSapiTupiWins + st.duelTupiWins + st.bolaTupiWins + st.sportTupiWins;
    int raraWins = st.aduSapiRaraWins + st.duelRaraWins + st.bolaRaraWins + st.sportRaraWins;
    Rectangle rivPanel{modal.x + 28.0f, modal.y + 72.0f, modal.width - 56.0f, 54.0f};
    UIHelper::DrawPanel(rivPanel, {30, 42, 62, 245}, Palette::UI_GOLD, 0.20f, 2.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {rivPanel.x + 32.0f, rivPanel.y + 27.0f}, 20.0f);
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {rivPanel.x + rivPanel.width - 32.0f, rivPanel.y + 27.0f}, 20.0f);

    char rivHeadline[96];
    std::snprintf(rivHeadline, sizeof(rivHeadline), "RIVALITAS 2P:   TUPI  %d  -  %d  RARA", tupiWins, raraWins);
    UIHelper::DrawCenteredOutlinedText(rivHeadline, SCREEN_WIDTH / 2, static_cast<int>(rivPanel.y + 7.0f),
                                       18, Palette::UI_GOLD, Palette::INK, 2);
    char rivBreakdown[160];
    std::snprintf(rivBreakdown, sizeof(rivBreakdown),
                  "Sapi %d-%d  |  Duel %d-%d  |  Bola %d-%d  |  Sport %d-%d   ||   Co-op: Wanted %d, Labirin %d, Kebun %d",
                  st.aduSapiTupiWins, st.aduSapiRaraWins, st.duelTupiWins, st.duelRaraWins,
                  st.bolaTupiWins, st.bolaRaraWins, st.sportTupiWins, st.sportRaraWins,
                  st.bentengWins, st.labirinClears, st.zombieWins);
    UIHelper::DrawCenteredText(rivBreakdown, SCREEN_WIDTH / 2, static_cast<int>(rivPanel.y + 31.0f), 12, WHITE);

    // 7 Trophy rows with live progress + secret costume reward!
    struct TrophyRowInfo {
        TrophyId id;
        const char* title;
        const char* req;
        const char* reward;
        int cur;
        int target;
        Color accent;
    };
    const TrophyRowInfo rows[kTrophyTotal] = {
        {TrophyId::AduSapiChamp,   "Juara Rodeo Sapi",   "Menang 3x Adu Sapi",                "Hadiah: Topi Tanduk Sapi",
         st.aduSapiTupiWins + st.aduSapiRaraWins, 3, {246, 152, 48, 255}},
        {TrophyId::BentengHero,    "Buronan Legendaris", "Menang Most Wanted (Wave 7 Boss)",  "Hadiah: Helm Ksatria",
         st.bentengWins, 1, {246, 176, 52, 255}},
        {TrophyId::LabirinMaster,  "Detektif Labirin",   "Tamat Stage Labirin",               "Hadiah: Topi Detektif Labirin",
         st.labirinClears, 1, {62, 204, 136, 255}},
        {TrophyId::DuelSensei,     "Master Dojo Chibi",  "Menang 3x Duel Taman 3D",           "Hadiah: Ikat Kepala Dojo",
         st.duelTupiWins + st.duelRaraWins, 3, {244, 82, 96, 255}},
        {TrophyId::BolaCaptain,    "Kapten Bola Taman",  "Menang 3x Bola Taman",              "Hadiah: Jersey Kapten Bintang",
         st.bolaTupiWins + st.bolaRaraWins, 3, {162, 102, 248, 255}},
        {TrophyId::ZombieGardener, "Penjaga Kebun",      "Menang / Endless Bendera 5 Kebun",  "Hadiah: Overall Tukang Kebun",
         std::max(st.zombieWins, st.zombieEndlessBestFlag >= 5 ? 1 : 0), 1, {116, 218, 76, 255}},
        {TrophyId::ParkArchitect,  "Arsitek Ekspedisi",  "Tamat Ekspedisi Gerbang LEGO 5 Stage","Hadiah: Topi Fedora Indy",
         save.introAdventureCleared ? 1 : 0, 1, {252, 198, 52, 255}}
    };

    float y0 = modal.y + 136.0f;
    for (int i = 0; i < kTrophyTotal; ++i) {
        const auto& r = rows[i];
        bool unlocked = (save.trophyMask & TrophyBit(r.id)) != 0u;
        Rectangle rowRect{modal.x + 28.0f, y0 + i * 56.0f, modal.width - 56.0f, 50.0f};
        UIHelper::DrawPanel(rowRect, unlocked ? Color{46, 72, 66, 245} : Color{34, 44, 64, 238},
                            unlocked ? Palette::UI_GOLD : ColorAlpha(r.accent, 0.55f), 0.18f, unlocked ? 2.4f : 1.6f);

        UIHelper::DrawTrophyIcon({rowRect.x + 30.0f, rowRect.y + 25.0f}, 0.76f,
                                 unlocked ? Palette::UI_GOLD : Color{84, 94, 112, 255});

        UIHelper::DrawOutlinedText(r.title, static_cast<int>(rowRect.x + 60.0f), static_cast<int>(rowRect.y + 6.0f),
                                   16, unlocked ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
        UIHelper::DrawTextSmooth(r.req, static_cast<int>(rowRect.x + 60.0f), static_cast<int>(rowRect.y + 28.0f),
                                 12, Palette::UI_MUTED);

        // Reward pill on right
        int prog = std::min(r.cur, r.target);
        char progBuf[64];
        if (unlocked) {
            std::snprintf(progBuf, sizeof(progBuf), "TERBUKA! (%s)", r.reward);
        } else {
            std::snprintf(progBuf, sizeof(progBuf), "%d / %d  |  %s", prog, r.target, r.reward);
        }
        int pw = UIHelper::MeasureTextSmooth(progBuf, 12);
        UIHelper::DrawOutlinedText(progBuf, static_cast<int>(rowRect.x + rowRect.width - pw - 14.0f),
                                   static_cast<int>(rowRect.y + 17.0f), 12,
                                   unlocked ? Palette::UI_GREEN : Palette::UI_AMBER, Palette::INK, 1);
    }

    Rectangle closeBtn{modal.x + 240.0f, modal.y + modal.height - 64.0f, modal.width - 480.0f, 44.0f};
    UIHelper::DrawMenuButton(closeBtn, "TUTUP PAPAN", true, Palette::UI_GREEN, elapsedTime_);
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Compact carved wooden park entrance signboard at top-center
    Rectangle topBar{368.0f, 6.0f, 536.0f, 58.0f};
    UIHelper::DrawWoodBanner(topBar, 0.28f);

    // Decorative little park leaf sprigs tucked at top-banner corners
    auto drawLeafAccent = [&](float x, float y, float dir) {
        DrawEllipse(static_cast<int>(x), static_cast<int>(y), 9.0f, 5.0f, Palette::INK);
        DrawEllipse(static_cast<int>(x), static_cast<int>(y), 7.0f, 3.6f, {96, 198, 78, 255});
        DrawEllipse(static_cast<int>(x + dir * 7.0f), static_cast<int>(y + 5.0f), 7.0f, 4.2f, Palette::INK);
        DrawEllipse(static_cast<int>(x + dir * 7.0f), static_cast<int>(y + 5.0f), 5.2f, 3.0f, {128, 218, 92, 255});
    };
    drawLeafAccent(topBar.x + 12.0f, topBar.y + 10.0f, -1.0f);
    drawLeafAccent(topBar.x + topBar.width - 12.0f, topBar.y + 10.0f, 1.0f);

    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", static_cast<int>(topBar.x + topBar.width * 0.5f), 13, 25,
                                       Palette::UI_GOLD, {62, 32, 16, 255}, 2);
    UIHelper::DrawCenteredOutlinedText("Dekati wahana di taman & tekan Aksi 1 (F/K/A) atau berdiri berdua!",
                                       static_cast<int>(topBar.x + topBar.width * 0.5f), 42, 12, {255, 242, 208, 255}, Palette::INK, 1);

    // Top-left Back to Main Menu wooden pill
    Rectangle menuBtn{14.0f, 12.0f, 146.0f, 36.0f};
    UIHelper::DrawGlossyRect(menuBtn, {168, 112, 64, 255}, {114, 70, 36, 255}, {238, 196, 136, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Esc: Menu", static_cast<int>(menuBtn.x + menuBtn.width * 0.5f),
                                       static_cast<int>(menuBtn.y + 10.0f), 14, WHITE, Palette::INK, 1);

    // Top-left secondary Bintang Taman gold badge
    Rectangle starPill{168.0f, 12.0f, 154.0f, 36.0f};
    UIHelper::DrawPanel(starPill, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.48f, 2.0f);
    UIHelper::DrawComicStarburst({starPill.x + 21.0f, starPill.y + 18.0f}, 4.5f, 9.5f, 5,
                                 elapsedTime_ * 30.0f, Palette::UI_GOLD, Palette::INK);
    char starBuf[32];
    std::snprintf(starBuf, sizeof(starBuf), "Bintang: %d", SaveManager::Get().playgroundStars);
    UIHelper::DrawOutlinedText(starBuf, static_cast<int>(starPill.x + 36.0f), static_cast<int>(starPill.y + 10.0f),
                               14, Palette::UI_GOLD, Palette::INK, 1);

    // Top-right Live Local Clock + Northern Hemisphere 4-Season + Weather Pill (clickable to preview!)
    const EnvironmentSnapshot& env = worldEnv_.GetSnapshot();
    Rectangle todPill{912.0f, 8.0f, 218.0f, 44.0f};
    bool todHovered = input.IsMouseHovered(todPill);
    Color seasonBorder = {116, 214, 248, 255};
    if (env.season == SeasonType::Spring)      seasonBorder = {255, 162, 204, 255};
    else if (env.season == SeasonType::Summer) seasonBorder = {255, 208, 76, 255};
    else if (env.season == SeasonType::Autumn) seasonBorder = {246, 148, 66, 255};
    else                                       seasonBorder = {168, 224, 255, 255};
    if (env.nightFactor > 0.5f) {
        seasonBorder = ColorLerp(seasonBorder, {146, 178, 255, 255}, 0.45f);
    }
    UIHelper::DrawPanel(todPill, ColorAlpha(Palette::UI_PANEL, todHovered ? 0.98f : 0.91f), seasonBorder, 0.36f, todHovered ? 2.4f : 2.0f);

    // Procedural sun / crescent moon / snow / rain icon on left side of badge
    Vector2 ic{todPill.x + 22.0f, todPill.y + 22.0f};
    if (env.period == DayPeriod::Malam) {
        DrawCircleV(ic, 9.5f, ColorAlpha({148, 188, 255, 255}, 0.30f));
        DrawCircleV(ic, 6.8f, {252, 238, 152, 255});
        DrawCircleV({ic.x + 3.2f, ic.y - 2.2f}, 5.5f, Palette::UI_PANEL);
    } else {
        Color sunCol = (env.period == DayPeriod::Sore) ? Color{255, 156, 62, 255} : Color{255, 232, 96, 255};
        DrawCircleV(ic, 9.5f, ColorAlpha(sunCol, 0.32f));
        DrawCircleV(ic, 6.0f, sunCol);
    }
    if (env.weather == WeatherType::LightSnow || env.weather == WeatherType::SnowBlizzard) {
        DrawCircleV({ic.x + 6.0f, ic.y + 6.0f}, 3.0f, WHITE);
    } else if (env.weather == WeatherType::LightRain || env.weather == WeatherType::RainStorm) {
        DrawLineEx({ic.x + 5.0f, ic.y + 3.0f}, {ic.x + 3.0f, ic.y + 8.5f}, 2.0f, {136, 214, 255, 255});
    }

    char timeLine[48];
    std::snprintf(timeLine, sizeof(timeLine), "%02d:%02d | %s%s",
                  env.hour, env.minute, WorldEnvironment::GetPeriodLabel(env.period),
                  env.usingLiveClock ? "" : " *");
    char weatherLine[48];
    std::snprintf(weatherLine, sizeof(weatherLine), "%s - %s",
                  WorldEnvironment::GetSeasonLabel(env.season),
                  WorldEnvironment::GetWeatherLabel(env.weather));
    UIHelper::DrawOutlinedText(timeLine, static_cast<int>(todPill.x + 38.0f), static_cast<int>(todPill.y + 6.0f),
                               13, WHITE, Palette::INK, 1);
    UIHelper::DrawTextSmooth(weatherLine, static_cast<int>(todPill.x + 38.0f), static_cast<int>(todPill.y + 24.0f),
                             12, seasonBorder);

    // Top-right Fullscreen glossy pill
    Rectangle f11Badge{1138.0f, 12.0f, 128.0f, 36.0f};
    UIHelper::DrawGlossyRect(f11Badge, {78, 130, 192, 255}, {44, 80, 128, 255}, {148, 208, 255, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("F11: Penuh", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                                       static_cast<int>(f11Badge.y + 10.0f), 14, WHITE, Palette::INK, 1);

    // Compact P1 & P2 controller status cards tucked neatly in bottom corners
    UIHelper::DrawControllerStatusCard({18.0f, SCREEN_HEIGHT - 86.0f, 304.0f, 80.0f},
                                       PlayerId::Tupi, input.GetState(PlayerId::Tupi));
    UIHelper::DrawControllerStatusCard({SCREEN_WIDTH - 322.0f, SCREEN_HEIGHT - 86.0f, 304.0f, 80.0f},
                                       PlayerId::Rara, input.GetState(PlayerId::Rara));

    // Slim center hint ribbon between P1 & P2 cards
    Rectangle midHint{344.0f, SCREEN_HEIGHT - 60.0f, 592.0f, 44.0f};
    UIHelper::DrawPanel(midHint, ColorAlpha(Palette::UI_PANEL, 0.90f), {92, 212, 246, 220}, 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Aksi 1: Masuk Wahana / Trofi / Lompat   |   Aksi 2: Sapa & Bintang",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 51, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText("Stik PS3 / PS4 (P1 & P2) otomatis + Keyboard & Mouse aktif",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 32, 12, Palette::UI_MUTED);
}

} // namespace trp
