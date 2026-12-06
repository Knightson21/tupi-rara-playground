#include "scenes/HubScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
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

    // 6 Physical Playground Park Attractions arranged organically around the Central Plaza & Park Forks
    attractions_[0] = PhysicalAttraction{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur Rodeo",
        {208.0f, 206.0f},   // Northwest animal rodeo arena
        {208.0f, 276.0f},   // Grounded wooden plaque at south corral edge
        224.0f,             // Y-sort anchor (cow + paddock base)
        104.0f,
        {246, 152, 48, 255}
    };

    attractions_[1] = PhysicalAttraction{
        SceneType::PertahankanBenteng,
        "PERTAHANKAN BENTENG",
        "Co-op Survivor",
        {614.0f, 188.0f},   // North miniature castle playground
        {614.0f, 256.0f},   // Grounded wooden plaque cleanly below drawbridge
        214.0f,             // Y-sort anchor (castle gate base)
        106.0f,
        {66, 162, 242, 255}
    };

    attractions_[2] = PhysicalAttraction{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle 3 Level",
        {1038.0f, 224.0f},  // Northeast living topiary hedge maze
        {1038.0f, 304.0f},  // Grounded wooden plaque beside stone archway
        266.0f,             // Y-sort anchor (front archway base)
        106.0f,
        {62, 204, 136, 255}
    };

    attractions_[3] = PhysicalAttraction{
        SceneType::DuelTaman,
        "DUEL TAMAN",
        "Versus - 3D Fighting",
        {256.0f, 494.0f},   // Southwest outdoor battle/play arena
        {256.0f, 570.0f},   // Grounded wooden plaque at front arena edge
        488.0f,             // Y-sort anchor (ring posts & clashing gloves)
        104.0f,
        {244, 82, 96, 255}
    };

    attractions_[4] = PhysicalAttraction{
        SceneType::RumahKostum,
        "RUMAH TUPI & RARA",
        "Ganti Kostum & Aksesoris",
        {644.0f, 514.0f},   // South storybook cottage & garden
        {644.0f, 594.0f},   // Grounded wooden plaque at front garden gate
        536.0f,             // Y-sort anchor (cottage front wall & picket yard)
        104.0f,
        {248, 108, 166, 255}
    };

    attractions_[5] = PhysicalAttraction{
        SceneType::BolaTaman,
        "BOLA TAMAN",
        "Versus - Sepak Bola 1v1",
        {1026.0f, 488.0f},  // Southeast miniature outdoor football playground
        {1026.0f, 566.0f},  // Grounded wooden plaque along south touchline
        484.0f,             // Y-sort anchor (goals, corner flags & ball)
        106.0f,
        {162, 102, 248, 255}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    Reset();
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {576.0f, 372.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {672.0f, 372.0f};
    players_[1].facing = {0.0f, 1.0f};

    for (auto& a : attractions_) {
        a.reactAmount = 0.0f;
        a.activationTimer = 0.0f;
        a.p1Near = false;
        a.p2Near = false;
        a.wasAnyNear = false;
        a.sparkleTimer = 0.0f;
    }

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
    } else if (input.IsAnyPausePressed() || input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::MainMenu);
        return;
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
        if (player.dustTimer <= 0.0f && player.hopHeight <= 1.0f) {
            particles_.EmitDust({player.pos.x, player.pos.y + 2.0f});
            player.dustTimer = 0.14f;
        }
    } else {
        player.walkPhase += dt;
    }

    // Action 1: Hop when exploring open park (when near an attraction, Action 1 enters the attraction!)
    if (input.action1Pressed && player.nearAttractionIdx < 0 && player.hopHeight <= 0.5f) {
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
        default:
            break;
    }
    return {};
}

void HubScene::Draw(const InputManager& input) const {
    // Build lightweight render snapshots for PlaygroundMapRenderer
    std::array<AttractionRenderInfo, 6> attrInfos{};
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

    // Layer 4: Particles & fluttering butterflies
    particles_.Draw();
    mapRenderer_.DrawAmbientLife(elapsedTime_);

    // Layer 5: Grounded physical wooden attraction signboards & expanded interaction cards
    mapRenderer_.DrawAttractionSignboards(attrInfos, elapsedTime_);

    // Layer 6: Polished park-cohesive HUD
    DrawHeaderAndHUD(input);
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
    UIHelper::DrawCenteredOutlinedText("Aksi 1: Masuk Wahana / Lompat   |   Aksi 2: Sapa & Bintang",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 51, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText("Gamepad 0 (Tupi) & Gamepad 1 (Rara) otomatis + Keyboard aktif bersamaan",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 32, 12, Palette::UI_MUTED);
}

} // namespace trp
