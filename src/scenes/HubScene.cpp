#include "scenes/HubScene.hpp"

#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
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
    // 3 Attraction Zones arranged around the upper/side playground plaza
    zones_[0] = AttractionZone{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur",
        {135.0f, 170.0f, 275.0f, 168.0f},
        {244, 152, 52, 255},
        {252, 232, 192, 255},
        0.0f, false, false, 0.0f
    };

    zones_[1] = AttractionZone{
        SceneType::PertahankanBenteng,
        "PERTAHANKAN BENTENG",
        "Co-op Survivor",
        {492.0f, 148.0f, 296.0f, 168.0f},
        {64, 156, 236, 255},
        {206, 230, 252, 255},
        0.0f, false, false, 0.0f
    };

    zones_[2] = AttractionZone{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle",
        {870.0f, 170.0f, 275.0f, 168.0f},
        {66, 196, 134, 255},
        {206, 246, 224, 255},
        0.0f, false, false, 0.0f
    };

    // Decorative corner trees outside the fence
    trees_ = {
        {{36.0f, 145.0f}, 34.0f, {64, 148, 72, 255}},
        {{30.0f, 355.0f}, 30.0f, {56, 138, 68, 255}},
        {{38.0f, 555.0f}, 36.0f, {70, 156, 76, 255}},
        {{1244.0f, 145.0f}, 34.0f, {64, 148, 72, 255}},
        {{1250.0f, 360.0f}, 30.0f, {56, 138, 68, 255}},
        {{1242.0f, 555.0f}, 36.0f, {70, 156, 76, 255}}
    };

    // Cheerful grass flowers
    flowers_ = {
        {{122.0f, 430.0f}, {255, 224, 90, 255}},
        {{168.0f, 520.0f}, {255, 138, 174, 255}},
        {{315.0f, 535.0f}, {255, 255, 255, 255}},
        {{430.0f, 385.0f}, {255, 224, 90, 255}},
        {{850.0f, 385.0f}, {162, 224, 255, 255}},
        {{965.0f, 535.0f}, {255, 138, 174, 255}},
        {{1115.0f, 515.0f}, {255, 224, 90, 255}},
        {{1150.0f, 425.0f}, {255, 255, 255, 255}},
        {{448.0f, 156.0f}, {255, 170, 102, 255}},
        {{832.0f, 156.0f}, {255, 224, 90, 255}}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    Reset();
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {SCREEN_WIDTH * 0.5f - 85.0f, 465.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {SCREEN_WIDTH * 0.5f + 85.0f, 465.0f};
    players_[1].facing = {0.0f, 1.0f};

    for (auto& z : zones_) {
        z.activationTimer = 0.0f;
        z.p1Inside = false;
        z.p2Inside = false;
        z.sparkleTimer = 0.0f;
    }

    particles_.Clear();
    ambientTimer_ = 0.0f;
    zoneTriggered_ = false;
}

void HubScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    elapsedTime_ += dt;

    // Gentle floating dandelion/sunbeam particles drifting across the playground
    ambientTimer_ -= dt;
    if (ambientTimer_ <= 0.0f) {
        Particle p;
        p.pos = {static_cast<float>(GetRandomValue(90, SCREEN_WIDTH - 90)),
                 static_cast<float>(GetRandomValue(130, 580))};
        p.vel = {static_cast<float>(GetRandomValue(8, 22)), static_cast<float>(GetRandomValue(-16, -6))};
        p.size = 3.0f;
        p.endSize = 0.5f;
        p.maxLife = 2.4f;
        p.life = p.maxLife;
        p.drag = 0.99f;
        p.color = ColorAlpha(WHITE, 0.55f);
        p.shape = ParticleShape::Circle;
        particles_.Spawn(p);
        ambientTimer_ = 0.45f;
    }

    UpdatePlayer(players_[0], input.GetState(PlayerId::Tupi), dt);
    UpdatePlayer(players_[1], input.GetState(PlayerId::Rara), dt);
    ResolvePlayerSeparation();
    UpdateZones(dt, manager);

    particles_.Update(dt);
}

void HubScene::UpdatePlayer(HubPlayer& player, const PlayerInputState& input, float dt) {
    constexpr float moveSpeed = 265.0f;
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

    // Action 1: Joyful Hop (lets players test A / F / K in the Hub)
    if (input.action1Pressed && player.hopHeight <= 0.5f) {
        player.hopVel = hopImpulse;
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

    // Action 2: Cheer / Emote burst (lets players test X / G / L in the Hub)
    if (input.action2Pressed) {
        player.emoteTimer = 0.75f;
        Color burstColor = (player.id == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        particles_.EmitBurst({player.pos.x, player.pos.y - 26.0f}, burstColor, 10, 45.0f, 130.0f, 4.0f, 7.5f, 0.5f, ParticleShape::Star);
        particles_.EmitRing({player.pos.x, player.pos.y - 12.0f}, burstColor, 8.0f, 44.0f, 0.35f);
    }
    if (player.emoteTimer > 0.0f) {
        player.emoteTimer = std::max(0.0f, player.emoteTimer - dt);
    }

    // Keep player inside playground fence
    player.pos.x = std::clamp(player.pos.x, playBounds_.x + 24.0f, playBounds_.x + playBounds_.width - 24.0f);
    player.pos.y = std::clamp(player.pos.y, playBounds_.y + 38.0f, playBounds_.y + playBounds_.height - 14.0f);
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

void HubScene::UpdateZones(float dt, SceneManager& manager) {
    if (zoneTriggered_) {
        return;
    }

    for (auto& zone : zones_) {
        zone.p1Inside = CheckCollisionPointRec(players_[0].pos, zone.bounds);
        zone.p2Inside = CheckCollisionPointRec(players_[1].pos, zone.bounds);

        if (zone.p1Inside && zone.p2Inside) {
            zone.activationTimer += dt;
            zone.sparkleTimer -= dt;
            if (zone.sparkleTimer <= 0.0f) {
                Vector2 sparkPos{
                    zone.bounds.x + static_cast<float>(GetRandomValue(20, static_cast<int>(zone.bounds.width) - 20)),
                    zone.bounds.y + static_cast<float>(GetRandomValue(20, static_cast<int>(zone.bounds.height) - 20))
                };
                particles_.EmitBurst(sparkPos, Palette::UI_GOLD, 3, 20.0f, 65.0f, 3.0f, 5.5f, 0.4f, ParticleShape::Star);
                zone.sparkleTimer = 0.14f;
            }

            if (zone.activationTimer >= HUB_ZONE_ACTIVATION_TIME) {
                zone.activationTimer = HUB_ZONE_ACTIVATION_TIME;
                zoneTriggered_ = true;
                Vector2 center{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + zone.bounds.height * 0.5f};
                particles_.EmitBurst(center, Palette::UI_GOLD, 26, 70.0f, 220.0f, 4.0f, 9.0f, 0.65f, ParticleShape::Star);
                manager.RequestSceneChange(zone.targetScene);
                return;
            }
        } else {
            zone.activationTimer = std::max(0.0f, zone.activationTimer - dt * 2.2f);
        }
    }
}

void HubScene::Draw(const InputManager& input) const {
    DrawPlaygroundBackground();

    // Draw the 3 attraction zones
    for (const auto& zone : zones_) {
        DrawZone(zone);
    }

    // Draw particles behind/around characters
    particles_.Draw();

    // Y-sort Tupi and Rara so depth looks natural
    std::array<int, 2> order = {0, 1};
    if (players_[0].pos.y > players_[1].pos.y) {
        order = {1, 0};
    }

    for (int idx : order) {
        const auto& p = players_[idx];
        CharacterVisualState vs;
        vs.pos = p.pos;
        vs.facing = p.facing;
        vs.walkPhase = p.walkPhase;
        vs.isMoving = p.isMoving;
        vs.hopHeight = p.hopHeight;
        vs.emoteTimer = p.emoteTimer;
        vs.scale = 1.05f;
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter(p.id, vs);
    }

    DrawHeaderAndHUD(input);
}

void HubScene::DrawPlaygroundBackground() const {
    // Base grass with soft checkered park tiles
    ClearBackground(Palette::GRASS_DARK);
    constexpr int tileSize = 64;
    for (int y = 0; y < SCREEN_HEIGHT; y += tileSize) {
        for (int x = 0; x < SCREEN_WIDTH; x += tileSize) {
            if (((x / tileSize) + (y / tileSize)) % 2 == 0) {
                DrawRectangle(x, y, tileSize, tileSize, Palette::GRASS_LIGHT);
            }
        }
    }

    // Warm sandy pathways connecting central plaza to all 3 zones
    Vector2 plazaCenter{SCREEN_WIDTH * 0.5f, 468.0f};
    for (const auto& zone : zones_) {
        Vector2 zCenter{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + zone.bounds.height * 0.65f};
        DrawLineEx(plazaCenter, zCenter, 56.0f, Palette::PATH_BORDER);
        DrawLineEx(plazaCenter, zCenter, 46.0f, Palette::PATH_BASE);
    }

    // Central plaza stone circle
    DrawCircleV(plazaCenter, 96.0f, Palette::PATH_BORDER);
    DrawCircleV(plazaCenter, 88.0f, Palette::PATH_BASE);
    DrawCircleLinesV(plazaCenter, 66.0f, ColorAlpha(Palette::WOOD_LIGHT, 0.35f));
    UIHelper::DrawCenteredText("PLAYGROUND", static_cast<int>(plazaCenter.x),
                               static_cast<int>(plazaCenter.y - 8), 16, ColorAlpha(Palette::WOOD_DARK, 0.45f));

    // Cheerful park flowers
    for (const auto& f : flowers_) {
        float sway = std::sin(elapsedTime_ * 2.5f + f.pos.x * 0.05f) * 1.5f;
        Vector2 p{f.pos.x + sway, f.pos.y};
        DrawCircleV({p.x - 4.0f, p.y}, 3.5f, f.petalColor);
        DrawCircleV({p.x + 4.0f, p.y}, 3.5f, f.petalColor);
        DrawCircleV({p.x, p.y - 4.0f}, 3.5f, f.petalColor);
        DrawCircleV({p.x, p.y + 4.0f}, 3.5f, f.petalColor);
        DrawCircleV(p, 2.8f, Palette::UI_GOLD);
    }

    // Wooden fence perimeter around playBounds_
    Rectangle fenceOuter{playBounds_.x - 8.0f, playBounds_.y - 8.0f, playBounds_.width + 16.0f, playBounds_.height + 16.0f};
    DrawRectangleRoundedLinesEx(fenceOuter, 0.04f, 10, 7.0f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(playBounds_, 0.035f, 10, 4.0f, Palette::WOOD_LIGHT);

    // Fence posts along top and bottom
    for (float x = playBounds_.x + 20.0f; x <= playBounds_.x + playBounds_.width - 20.0f; x += 92.0f) {
        DrawRectangleRounded({x - 5.0f, playBounds_.y - 12.0f, 10.0f, 18.0f}, 0.3f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRounded({x - 5.0f, playBounds_.y + playBounds_.height - 6.0f, 10.0f, 18.0f}, 0.3f, 4, Palette::WOOD_LIGHT);
    }

    // Swaying side trees
    for (const auto& tree : trees_) {
        float sway = std::sin(elapsedTime_ * 1.8f + tree.pos.y * 0.03f) * 2.0f;
        DrawCircleV({tree.pos.x + 4.0f, tree.pos.y + 8.0f}, tree.radius, ColorAlpha(BLACK, 0.18f));
        DrawCircleV({tree.pos.x + sway, tree.pos.y}, tree.radius, tree.tint);
        DrawCircleV({tree.pos.x + sway - tree.radius * 0.25f, tree.pos.y - tree.radius * 0.2f},
                    tree.radius * 0.65f, ColorBrightness(tree.tint, 0.18f));
    }
}

void HubScene::DrawZone(const AttractionZone& zone) const {
    bool anyInside = zone.p1Inside || zone.p2Inside;
    bool bothInside = zone.p1Inside && zone.p2Inside;
    float pulse = 0.5f + 0.5f * std::sin(elapsedTime_ * (bothInside ? 9.0f : 4.0f));

    // Outer highlight glow when occupied
    if (anyInside) {
        Rectangle glow{
            zone.bounds.x - 6.0f - pulse * 3.0f,
            zone.bounds.y - 6.0f - pulse * 3.0f,
            zone.bounds.width + 12.0f + pulse * 6.0f,
            zone.bounds.height + 12.0f + pulse * 6.0f
        };
        DrawRectangleRounded(glow, 0.18f, 12, ColorAlpha(bothInside ? Palette::UI_GOLD : zone.accentColor, 0.26f));
    }

    // Zone pad
    Color bg = ColorAlpha(zone.padColor, bothInside ? 0.96f : 0.88f);
    Color border = bothInside ? Palette::UI_GOLD : zone.accentColor;
    UIHelper::DrawPanel(zone.bounds, bg, border, 0.16f, bothInside ? 4.0f : 3.0f);

    // Header ribbon at top of zone
    Rectangle banner{zone.bounds.x + 10.0f, zone.bounds.y - 16.0f, zone.bounds.width - 20.0f, 34.0f};
    UIHelper::DrawPanel(banner, zone.accentColor, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredTextShadow(zone.title.c_str(),
                                     static_cast<int>(banner.x + banner.width * 0.5f),
                                     static_cast<int>(banner.y + 8.0f), 17, WHITE);

    // Subtitle
    UIHelper::DrawCenteredText(zone.subtitle.c_str(),
                               static_cast<int>(zone.bounds.x + zone.bounds.width * 0.5f),
                               static_cast<int>(zone.bounds.y + 24.0f), 14, ColorAlpha(Palette::UI_PANEL, 0.82f));

    // Thematic procedural emblem in center of pad
    DrawZoneIcon(zone.targetScene, {zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + 84.0f});

    // Player presence dots (P1 & P2) in top corners inside pad
    auto drawSlot = [&](float x, const char* tag, bool inside, Color col) {
        Rectangle r{x, zone.bounds.y + 44.0f, 38.0f, 20.0f};
        DrawRectangleRounded(r, 0.5f, 6, inside ? col : ColorAlpha(Palette::UI_PANEL, 0.18f));
        UIHelper::DrawCenteredText(tag, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 4.0f),
                                   12, inside ? WHITE : ColorAlpha(Palette::UI_PANEL, 0.5f));
    };
    drawSlot(zone.bounds.x + 14.0f, "P1", zone.p1Inside, Palette::TUPI_PRIMARY);
    drawSlot(zone.bounds.x + zone.bounds.width - 52.0f, "P2", zone.p2Inside, Palette::RARA_PRIMARY);

    // Bottom status area: 1.5s progress bar or waiting message
    Rectangle barRect{zone.bounds.x + 18.0f, zone.bounds.y + zone.bounds.height - 34.0f, zone.bounds.width - 36.0f, 24.0f};
    if (bothInside || zone.activationTimer > 0.01f) {
        float progress = zone.activationTimer / HUB_ZONE_ACTIVATION_TIME;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "Mulai... %.1fs", std::max(0.0f, HUB_ZONE_ACTIVATION_TIME - zone.activationTimer));
        UIHelper::DrawProgressBar(barRect, progress, Palette::UI_GREEN, ColorAlpha(Palette::UI_PANEL, 0.78f), WHITE, buf);
    } else if (zone.p1Inside && !zone.p2Inside) {
        DrawRectangleRounded(barRect, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.72f));
        UIHelper::DrawCenteredText("Menunggu Rara...", static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 14, Palette::RARA_SECONDARY);
    } else if (!zone.p1Inside && zone.p2Inside) {
        DrawRectangleRounded(barRect, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.72f));
        UIHelper::DrawCenteredText("Menunggu Tupi...", static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 14, Palette::TUPI_SECONDARY);
    } else {
        UIHelper::DrawCenteredText("Masuk berdua (1.5 dtk)",
                                   static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 13, ColorAlpha(Palette::UI_PANEL, 0.65f));
    }

    // Session score / trophy pill neatly tucked beneath each zone once played
    char recordBuf[64] = "";
    bool hasTrophy = false;
    if (zone.targetScene == SceneType::AduSapi &&
        (sessionStats_.aduSapiTupiWins > 0 || sessionStats_.aduSapiRaraWins > 0)) {
        std::snprintf(recordBuf, sizeof(recordBuf), "Skor: Tupi %d - %d Rara",
                      sessionStats_.aduSapiTupiWins, sessionStats_.aduSapiRaraWins);
        hasTrophy = true;
    } else if (zone.targetScene == SceneType::PertahankanBenteng && sessionStats_.bentengWins > 0) {
        std::snprintf(recordBuf, sizeof(recordBuf), "Menang Co-op: %dx", sessionStats_.bentengWins);
        hasTrophy = true;
    } else if (zone.targetScene == SceneType::KaburLabirin && sessionStats_.labirinClears > 0) {
        int bestSec = static_cast<int>(sessionStats_.labirinBestTime);
        std::snprintf(recordBuf, sizeof(recordBuf), "Tamat %dx | Terbaik %02d:%02d",
                      sessionStats_.labirinClears, bestSec / 60, bestSec % 60);
        hasTrophy = true;
    }

    if (hasTrophy) {
        float pillW = static_cast<float>(MeasureText(recordBuf, 13) + 38);
        Rectangle recPill{
            zone.bounds.x + (zone.bounds.width - pillW) * 0.5f,
            zone.bounds.y + zone.bounds.height + 6.0f,
            pillW,
            24.0f
        };
        UIHelper::DrawPanel(recPill, ColorAlpha(Palette::UI_PANEL, 0.90f), Palette::UI_GOLD, 0.5f, 1.5f);
        UIHelper::DrawTrophyIcon({recPill.x + 15.0f, recPill.y + 12.0f}, 0.52f, Palette::UI_GOLD);
        DrawText(recordBuf, static_cast<int>(recPill.x + 28.0f), static_cast<int>(recPill.y + 5.0f), 13, Palette::UI_GOLD);
    }
}

void HubScene::DrawZoneIcon(SceneType type, Vector2 c) const {
    if (type == SceneType::AduSapi) {
        // Cute procedural cow face icon
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 4), 24, 18, WHITE);
        DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 4), 24, 18, {72, 54, 42, 255});
        // Spots
        DrawCircleV({c.x - 10, c.y - 3}, 6, {64, 54, 50, 255});
        DrawCircleV({c.x + 12, c.y + 2}, 5, {64, 54, 50, 255});
        // Horns & ears
        DrawTriangle({c.x - 20, c.y - 16}, {c.x - 14, c.y - 7}, {c.x - 9, c.y - 10}, {220, 190, 140, 255});
        DrawTriangle({c.x + 20, c.y - 16}, {c.x + 9, c.y - 10}, {c.x + 14, c.y - 7}, {220, 190, 140, 255});
        // Pink muzzle
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13), 15, 9, {248, 178, 188, 255});
        DrawCircleV({c.x - 5, c.y + 13}, 2.2f, {120, 56, 72, 255});
        DrawCircleV({c.x + 5, c.y + 13}, 2.2f, {120, 56, 72, 255});
        // Eyes
        DrawCircleV({c.x - 7, c.y + 1}, 2.8f, {36, 30, 34, 255});
        DrawCircleV({c.x + 7, c.y + 1}, 2.8f, {36, 30, 34, 255});
    } else if (type == SceneType::PertahankanBenteng) {
        // Cute procedural fortress tower icon
        Color stone = {112, 134, 164, 255};
        Color stoneDark = {72, 90, 118, 255};
        DrawRectangleRounded({c.x - 24, c.y - 8, 48, 30}, 0.15f, 4, stone);
        DrawRectangleLinesEx({c.x - 24, c.y - 8, 48, 30}, 2.0f, stoneDark);
        // Battlements
        DrawRectangle(static_cast<int>(c.x - 26), static_cast<int>(c.y - 18), 12, 12, stone);
        DrawRectangle(static_cast<int>(c.x - 6), static_cast<int>(c.y - 18), 12, 12, stone);
        DrawRectangle(static_cast<int>(c.x + 14), static_cast<int>(c.y - 18), 12, 12, stone);
        // Gate
        DrawRectangleRounded({c.x - 8, c.y + 4, 16, 18}, 0.5f, 6, Palette::WOOD_DARK);
        // Flag on top
        DrawLineEx({c.x, c.y - 18}, {c.x, c.y - 32}, 2.5f, stoneDark);
        DrawTriangle({c.x, c.y - 32}, {c.x, c.y - 22}, {c.x + 14, c.y - 27}, Palette::UI_RED);
    } else {
        // Maze brick archway + golden key icon
        Color brick = {76, 142, 108, 255};
        DrawRectangleRounded({c.x - 24, c.y - 16, 48, 38}, 0.15f, 4, brick);
        DrawRectangleRounded({c.x - 13, c.y - 6, 26, 28}, 0.45f, 8, {34, 52, 46, 255});
        // Golden key hovering in front
        DrawCircleLinesV({c.x - 6, c.y + 8}, 6.5f, Palette::UI_GOLD);
        DrawLineEx({c.x, c.y + 8}, {c.x + 14, c.y + 8}, 3.5f, Palette::UI_GOLD);
        DrawLineEx({c.x + 9, c.y + 8}, {c.x + 9, c.y + 14}, 3.0f, Palette::UI_GOLD);
        DrawLineEx({c.x + 14, c.y + 8}, {c.x + 14, c.y + 13}, 3.0f, Palette::UI_GOLD);
    }
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Top title banner
    Rectangle topBar{260.0f, 14.0f, 760.0f, 78.0f};
    UIHelper::DrawPanel(topBar, Palette::UI_PANEL, ColorAlpha(Palette::UI_GOLD, 0.8f), 0.30f, 2.5f);

    UIHelper::DrawCenteredTextShadow("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, 24, 34, Palette::UI_GOLD);
    UIHelper::DrawCenteredText("Jalan bebas untuk tes joystick!  Berdiri berdua di zona wahana 1.5 detik untuk bermain.",
                               SCREEN_WIDTH / 2, 63, 15, Palette::UI_TEXT);

    // Top-right fullscreen hint badge
    Rectangle f11Badge{SCREEN_WIDTH - 178.0f, 22.0f, 156.0f, 34.0f};
    UIHelper::DrawPanel(f11Badge, ColorAlpha(Palette::UI_PANEL, 0.85f), Palette::UI_BORDER, 0.4f, 1.5f);
    UIHelper::DrawCenteredText("F11: Fullscreen", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                               static_cast<int>(f11Badge.y + 9.0f), 14, Palette::UI_MUTED);

    // Bottom Controller Status Cards (Tupi Left, Rara Right)
    UIHelper::DrawControllerStatusCard({22.0f, SCREEN_HEIGHT - 96.0f, 304.0f, 82.0f},
                                       PlayerId::Tupi, input.GetState(PlayerId::Tupi));
    UIHelper::DrawControllerStatusCard({SCREEN_WIDTH - 326.0f, SCREEN_HEIGHT - 96.0f, 304.0f, 82.0f},
                                       PlayerId::Rara, input.GetState(PlayerId::Rara));

    // Bottom-center quick interactive hub test hint
    Rectangle midHint{350.0f, SCREEN_HEIGHT - 76.0f, 580.0f, 54.0f};
    UIHelper::DrawPanel(midHint, ColorAlpha(Palette::UI_PANEL, 0.82f), Palette::UI_BORDER, 0.35f, 1.5f);
    UIHelper::DrawCenteredText("Tes Tombol di Hub:  Aksi 1 = Lompat   |   Aksi 2 = Sapa & Bintang",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 65, 14, Palette::UI_GOLD);
    UIHelper::DrawCenteredText("Gamepad 0 (Tupi) & Gamepad 1 (Rara) terdeteksi otomatis + Keyboard aktif bersamaan",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 44, 13, Palette::UI_MUTED);
}

} // namespace trp
