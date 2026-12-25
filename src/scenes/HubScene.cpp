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

    // 9 Physical Playground Park Attractions arranged organically & asymmetrically around the park
    attractions_[0] = PhysicalAttraction{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur Rodeo",
        {178.0f, 198.0f},
        {178.0f, 266.0f},
        216.0f,
        98.0f,
        {246, 152, 48, 255}
    };

    attractions_[1] = PhysicalAttraction{
        SceneType::PertahankanBenteng,
        "PERTAHANKAN BENTENG",
        "Co-op Survivor",
        {464.0f, 168.0f},
        {464.0f, 234.0f},
        194.0f,
        100.0f,
        {66, 162, 242, 255}
    };

    attractions_[2] = PhysicalAttraction{
        SceneType::KebunZombie,
        "KEBUN ZOMBIE",
        "PvZ Klasik: 50 Level + 11 Survival",
        {764.0f, 224.0f},
        {764.0f, 288.0f},
        244.0f,
        96.0f,
        {116, 218, 76, 255}
    };

    attractions_[3] = PhysicalAttraction{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle 15 Stage",
        {1074.0f, 178.0f},
        {1074.0f, 256.0f},
        220.0f,
        100.0f,
        {62, 204, 136, 255}
    };

    attractions_[4] = PhysicalAttraction{
        SceneType::GedungOlahraga,
        "GEDUNG OLAHRAGA",
        "Versus - Tenis, Boling & Panahan",
        {352.0f, 366.0f},
        {352.0f, 442.0f},
        388.0f,
        104.0f,
        {58, 178, 248, 255}
    };

    attractions_[5] = PhysicalAttraction{
        SceneType::DuelTaman,
        "DUEL TAMAN",
        "Versus - Duel Chibi 3D",
        {182.0f, 526.0f},
        {182.0f, 594.0f},
        520.0f,
        98.0f,
        {244, 82, 96, 255}
    };

    attractions_[6] = PhysicalAttraction{
        SceneType::RumahKostum,
        "RUMAH TUPI & RARA",
        "Kostum, Aksesoris & Trail",
        {508.0f, 534.0f},
        {508.0f, 606.0f},
        556.0f,
        96.0f,
        {248, 108, 166, 255}
    };

    attractions_[7] = PhysicalAttraction{
        SceneType::GerbangPetualangan,
        "EKSPEDISI LEGO",
        "Co-op 3D - 5 Stage & Boss",
        {782.0f, 524.0f},
        {782.0f, 596.0f},
        532.0f,
        98.0f,
        {246, 192, 46, 255}
    };

    attractions_[8] = PhysicalAttraction{
        SceneType::BolaTaman,
        "BOLA TAMAN",
        "Versus - Sepak Bola 1v1",
        {1048.0f, 502.0f},
        {1048.0f, 576.0f},
        498.0f,
        100.0f,
        {162, 102, 248, 255}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    SaveManager::EvaluateTrophies();
    Reset();
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {588.0f, 384.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {668.0f, 374.0f};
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

    // Clickable top HUD pills
    Rectangle menuBtn{18.0f, 12.0f, 158.0f, 36.0f};
    Rectangle f11Badge{SCREEN_WIDTH - 176.0f, 12.0f, 158.0f, 36.0f};
    if (inputGuard_ <= 0.0f) {
        if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(menuBtn)) {
            AudioManager::PlaySfx(SfxType::UiBack);
            manager.RequestSceneChange(SceneType::MainMenu);
            return;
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

    // Smoothly glide around the west lily pond so players stay on dry land
    Vector2 pond = mapRenderer_.GetPondCenter();
    float rx = mapRenderer_.GetPondCollisionRadiusX();
    float ry = mapRenderer_.GetPondCollisionRadiusY();
    float dx = (player.pos.x - pond.x) / rx;
    float dy = (player.pos.y - pond.y) / ry;
    float d2 = dx * dx + dy * dy;
    if (d2 < 1.0f && d2 > 0.0001f) {
        float invD = 1.0f / std::sqrt(d2);
        player.pos.x = pond.x + dx * invD * rx;
        player.pos.y = pond.y + dy * invD * ry;
    }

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
        case SceneType::PertahankanBenteng:
            if (sessionStats_.bentengWins > 0) {
                std::snprintf(buf, sizeof(buf), "Menang %d", sessionStats_.bentengWins);
                return buf;
            }
            break;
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
        case SceneType::GedungOlahraga:
            if (sessionStats_.sportTupiWins + sessionStats_.sportRaraWins > 0) {
                std::snprintf(buf, sizeof(buf), "%d - %d", sessionStats_.sportTupiWins, sessionStats_.sportRaraWins);
                return buf;
            }
            break;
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

    // Layer 0-2: Sunlit meadow, pond, seamlessly merged organic walking paths, plaza & attraction aprons
    mapRenderer_.DrawGroundAndPaths(attrInfos, elapsedTime_);

    // Layer 3: Depth-sorted (Y-sorted) attractions, trees, bushes, benches, lamps, signposts, AND Tupi & Rara
    mapRenderer_.DrawYSortedWorld(attrInfos, playerInfos, elapsedTime_);

    // Layer 3.5: Physical wooden Trophy Board Monument at Central Plaza East Edge
    DrawTrophyMonument(input);

    // Layer 4: Particles & fluttering butterflies
    particles_.Draw();
    mapRenderer_.DrawAmbientLife(elapsedTime_);

    // Layer 5: Grounded physical wooden attraction signboards & expanded interaction cards
    mapRenderer_.DrawAttractionSignboards(attrInfos, elapsedTime_);

    // Layer 6: Polished park-cohesive HUD
    DrawHeaderAndHUD(input);

    // Layer 7: Papan Trofi & Prestasi modal when opened
    if (trophyModalOpen_) {
        DrawTrophyModal(input);
    }
}

void HubScene::DrawTrophyMonument(const InputManager& input) const {
    Vector2 p = trophyMonumentPos_;
    Rectangle clickRect{p.x - 42.0f, p.y - 54.0f, 84.0f, 76.0f};
    bool hovered = input.IsMouseHovered(clickRect) || nearTrophyMonument_;
    float lift = trophyReact_ * 3.0f + (hovered ? std::sin(elapsedTime_ * 6.0f) * 1.5f : 0.0f);

    // Warm sunlit ground shadow & stone pedestal base
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 12.0f), 36.0f, 12.0f, ColorAlpha(Palette::INK, 0.28f));
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 9.0f), 31.0f, 10.0f, Palette::INK);
    DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 8.0f), 28.0f, 8.5f, {178, 172, 162, 255});

    if (hovered) {
        DrawCircleGradient(static_cast<int>(p.x), static_cast<int>(p.y - 16.0f), 54.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.30f), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }

    // Twin wooden signboard posts
    DrawRectangleRounded({p.x - 22.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx({p.x - 22.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, 2.0f, Palette::INK);
    DrawRectangleRounded({p.x + 14.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx({p.x + 14.0f, p.y - 24.0f, 8.0f, 34.0f}, 0.3f, 4, 2.0f, Palette::INK);

    // Carved wooden Trophy Board plaque
    Rectangle board{p.x - 38.0f, p.y - 50.0f - lift, 76.0f, 40.0f};
    UIHelper::DrawWoodBanner(board, 0.22f);
    if (hovered) {
        DrawRectangleRoundedLinesEx({board.x - 2.0f, board.y - 2.0f, board.width + 4.0f, board.height + 4.0f},
                                    0.24f, 6, 2.4f, Palette::UI_GOLD);
    }

    // Gleaming golden trophy perched atop the board
    UIHelper::DrawTrophyIcon({p.x, board.y - 4.0f}, 0.82f, Palette::UI_GOLD);

    int unlocked = SaveManager::CountUnlockedTrophies();
    constexpr int kTrophyTotal = static_cast<int>(TrophyId::Count);
    char cntBuf[24];
    std::snprintf(cntBuf, sizeof(cntBuf), "TROFI %d/%d", unlocked, kTrophyTotal);
    UIHelper::DrawCenteredOutlinedText(cntBuf, static_cast<int>(p.x), static_cast<int>(board.y + 15.0f),
                                       12, Palette::UI_GOLD, Palette::INK, 1);

    if (hovered) {
        Rectangle prompt{p.x - 76.0f, board.y - 36.0f, 152.0f, 24.0f};
        UIHelper::DrawPanel(prompt, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::UI_GOLD, 0.45f, 1.8f);
        UIHelper::DrawCenteredOutlinedText("Aksi 1 / Klik: Trofi", static_cast<int>(p.x),
                                           static_cast<int>(prompt.y + 5.0f), 11, WHITE, Palette::INK, 1);
    }
}

void HubScene::DrawTrophyModal(const InputManager& input) const {
    (void)input;
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    Rectangle modal{SCREEN_WIDTH * 0.5f - 390.0f, 66.0f, 780.0f, 588.0f};
    UIHelper::DrawWoodBanner({modal.x - 6.0f, modal.y - 6.0f, modal.width + 12.0f, modal.height + 12.0f}, 0.08f);
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, Palette::UI_GOLD, 0.08f, 3.0f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, modal.y + 38.0f}, 1.05f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, modal.y + 38.0f}, 1.05f, Palette::UI_GOLD);
    UIHelper::DrawCenteredOutlinedText("PAPAN TROFI & PRESTASI", SCREEN_WIDTH / 2, static_cast<int>(modal.y + 16.0f),
                                       30, Palette::UI_GOLD, Palette::INK, 2);

    const auto& save = SaveManager::Get();
    int totalStars = 0;
    for (int i = 0; i < 15; ++i) {
        if ((save.labirinStarsMask & (1u << i)) != 0u) ++totalStars;
    }

    constexpr int kTrophyTotal = static_cast<int>(TrophyId::Count);
    char subBuf[112];
    std::snprintf(subBuf, sizeof(subBuf), "Trofi Terbuka: %d / %d   |   Bintang Labirin: %d / 15   |   Stage Labirin: %d / 15",
                  SaveManager::CountUnlockedTrophies(), kTrophyTotal, totalStars, save.labirinMaxUnlockedLevel);
    UIHelper::DrawCenteredText(subBuf, SCREEN_WIDTH / 2, static_cast<int>(modal.y + 52.0f), 14, Palette::UI_GREEN);

    // 6 Trophy rows with live progress + secret costume reward!
    struct TrophyRowInfo {
        TrophyId id;
        const char* title;
        const char* req;
        const char* reward;
        int cur;
        int target;
        Color accent;
    };
    const auto& st = save.stats;
    const TrophyRowInfo rows[kTrophyTotal] = {
        {TrophyId::AduSapiChamp,   "Juara Rodeo Sapi",   "Menang 3x Adu Sapi",                "Hadiah: Topi Tanduk Sapi",
         st.aduSapiTupiWins + st.aduSapiRaraWins, 3, {246, 152, 48, 255}},
        {TrophyId::BentengHero,    "Ksatria Benteng",    "Menang Pertahankan Benteng",        "Hadiah: Helm Ksatria Benteng",
         st.bentengWins, 1, {66, 162, 242, 255}},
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

    float y0 = modal.y + 78.0f;
    for (int i = 0; i < kTrophyTotal; ++i) {
        const auto& r = rows[i];
        bool unlocked = (save.trophyMask & TrophyBit(r.id)) != 0u;
        Rectangle rowRect{modal.x + 28.0f, y0 + i * 50.0f, modal.width - 56.0f, 45.0f};
        UIHelper::DrawPanel(rowRect, unlocked ? Color{46, 72, 66, 245} : Color{34, 44, 64, 238},
                            unlocked ? Palette::UI_GOLD : ColorAlpha(r.accent, 0.55f), 0.18f, unlocked ? 2.4f : 1.6f);

        UIHelper::DrawTrophyIcon({rowRect.x + 30.0f, rowRect.y + 22.0f}, 0.72f,
                                 unlocked ? Palette::UI_GOLD : Color{84, 94, 112, 255});

        UIHelper::DrawOutlinedText(r.title, static_cast<int>(rowRect.x + 60.0f), static_cast<int>(rowRect.y + 4.0f),
                                   16, unlocked ? Palette::UI_GOLD : WHITE, Palette::INK, 1);
        UIHelper::DrawTextSmooth(r.req, static_cast<int>(rowRect.x + 60.0f), static_cast<int>(rowRect.y + 24.0f),
                                 11, Palette::UI_MUTED);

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
                                   static_cast<int>(rowRect.y + 15.0f), 12,
                                   unlocked ? Palette::UI_GREEN : Palette::UI_AMBER, Palette::INK, 1);
    }

    // Compact persistent scoreboard strip
    Rectangle recBar{modal.x + 28.0f, y0 + kTrophyTotal * 50.0f + 6.0f, modal.width - 56.0f, 42.0f};
    UIHelper::DrawPanel(recBar, Palette::UI_PANEL_LIGHT, Palette::UI_BORDER, 0.25f, 1.8f);
    char recTxt[192];
    std::snprintf(recTxt, sizeof(recTxt),
                  "Sapi %d-%d  |  Benteng %d  |  Labirin %d  |  Duel %d-%d  |  Bola %d-%d  |  Sport %d-%d  |  Kebun %d",
                  st.aduSapiTupiWins, st.aduSapiRaraWins, st.bentengWins, st.labirinClears,
                  st.duelTupiWins, st.duelRaraWins, st.bolaTupiWins, st.bolaRaraWins,
                  st.sportTupiWins, st.sportRaraWins, st.zombieWins);
    UIHelper::DrawCenteredText(recTxt, SCREEN_WIDTH / 2, static_cast<int>(recBar.y + 14.0f), 13, WHITE);

    Rectangle closeBtn{modal.x + 230.0f, modal.y + modal.height - 64.0f, modal.width - 460.0f, 44.0f};
    UIHelper::DrawMenuButton(closeBtn, "TUTUP PAPAN TROFI", true, Palette::UI_GREEN, elapsedTime_);
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Compact carved wooden park entrance signboard at top-center
    Rectangle topBar{364.0f, 6.0f, 552.0f, 58.0f};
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

    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, 13, 25,
                                       Palette::UI_GOLD, {62, 32, 16, 255}, 2);
    UIHelper::DrawCenteredOutlinedText("Dekati wahana di taman & tekan Aksi 1 (F/K/A) atau berdiri berdua!",
                                       SCREEN_WIDTH / 2, 42, 12, {255, 242, 208, 255}, Palette::INK, 1);

    // Top-left Back to Main Menu wooden pill
    Rectangle menuBtn{18.0f, 12.0f, 158.0f, 36.0f};
    UIHelper::DrawGlossyRect(menuBtn, {168, 112, 64, 255}, {114, 70, 36, 255}, {238, 196, 136, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Esc: Menu Utama", static_cast<int>(menuBtn.x + menuBtn.width * 0.5f),
                                       static_cast<int>(menuBtn.y + 10.0f), 14, WHITE, Palette::INK, 1);

    // Top-right Fullscreen glossy pill
    Rectangle f11Badge{SCREEN_WIDTH - 176.0f, 12.0f, 158.0f, 36.0f};
    UIHelper::DrawGlossyRect(f11Badge, {78, 130, 192, 255}, {44, 80, 128, 255}, {148, 208, 255, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("F11: Layar Penuh", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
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
