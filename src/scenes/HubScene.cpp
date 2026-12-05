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
    // Sunny cartoon checkered meadow
    ClearBackground(Palette::GRASS_DARK);
    constexpr int tileSize = 64;
    for (int y = 0; y < SCREEN_HEIGHT; y += tileSize) {
        for (int x = 0; x < SCREEN_WIDTH; x += tileSize) {
            if (((x / tileSize) + (y / tileSize)) % 2 == 0) {
                DrawRectangle(x, y, tileSize, tileSize, Palette::GRASS_LIGHT);
            }
        }
    }

    // Playful little cartoon grass tufts scattered across lawn
    const Vector2 tufts[10] = {
        {118, 375}, {210, 495}, {375, 560}, {465, 360}, {815, 360},
        {905, 560}, {1070, 490}, {1162, 370}, {455, 220}, {825, 220}
    };
    for (const auto& t : tufts) {
        float sway = std::sin(elapsedTime_ * 3.0f + t.x * 0.04f) * 2.0f;
        Color blade = {78, 166, 68, 255};
        DrawLineEx({t.x, t.y}, {t.x - 6.0f + sway, t.y - 10.0f}, 3.0f, blade);
        DrawLineEx({t.x, t.y}, {t.x + sway, t.y - 13.0f}, 3.0f, blade);
        DrawLineEx({t.x, t.y}, {t.x + 6.0f + sway, t.y - 10.0f}, 3.0f, blade);
    }

    // Warm sandy cartoon pathways with comic border outline
    Vector2 plazaCenter{SCREEN_WIDTH * 0.5f, 468.0f};
    for (const auto& zone : zones_) {
        Vector2 zCenter{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + zone.bounds.height * 0.65f};
        DrawLineEx(plazaCenter, zCenter, 62.0f, ColorAlpha(Palette::INK, 0.25f));
        DrawLineEx(plazaCenter, zCenter, 56.0f, Palette::PATH_BORDER);
        DrawLineEx(plazaCenter, zCenter, 44.0f, Palette::PATH_BASE);
    }

    // Central cartoon plaza circle with compass star
    DrawCircleV(plazaCenter, 99.0f, ColorAlpha(Palette::INK, 0.28f));
    DrawCircleV(plazaCenter, 95.0f, Palette::PATH_BORDER);
    DrawCircleV(plazaCenter, 86.0f, Palette::PATH_BASE);
    UIHelper::DrawComicStarburst(plazaCenter, 42.0f, 64.0f, 8, elapsedTime_ * 6.0f,
                                 ColorAlpha(Palette::UI_GOLD, 0.22f), ColorAlpha(Palette::WOOD_LIGHT, 0.25f));
    UIHelper::DrawCenteredText("PLAYGROUND", static_cast<int>(plazaCenter.x),
                               static_cast<int>(plazaCenter.y - 8), 16, ColorAlpha(Palette::WOOD_DARK, 0.65f));

    // Cheerful comic-inked cartoon flowers
    for (const auto& f : flowers_) {
        float sway = std::sin(elapsedTime_ * 2.8f + f.pos.x * 0.05f) * 2.0f;
        Vector2 p{f.pos.x + sway, f.pos.y};
        DrawCircleV({p.x - 4.5f, p.y}, 5.2f, Palette::INK);
        DrawCircleV({p.x + 4.5f, p.y}, 5.2f, Palette::INK);
        DrawCircleV({p.x, p.y - 4.5f}, 5.2f, Palette::INK);
        DrawCircleV({p.x, p.y + 4.5f}, 5.2f, Palette::INK);
        DrawCircleV({p.x - 4.5f, p.y}, 3.8f, f.petalColor);
        DrawCircleV({p.x + 4.5f, p.y}, 3.8f, f.petalColor);
        DrawCircleV({p.x, p.y - 4.5f}, 3.8f, f.petalColor);
        DrawCircleV({p.x, p.y + 4.5f}, 3.8f, f.petalColor);
        DrawCircleV(p, 3.6f, Palette::INK);
        DrawCircleV(p, 2.5f, Palette::UI_GOLD);
    }

    // Chunky cartoon wooden fence perimeter with ink outlines
    Rectangle fenceOuter{playBounds_.x - 8.0f, playBounds_.y - 8.0f, playBounds_.width + 16.0f, playBounds_.height + 16.0f};
    DrawRectangleRoundedLinesEx(fenceOuter, 0.04f, 10, 11.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(fenceOuter, 0.04f, 10, 7.0f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(playBounds_, 0.035f, 10, 4.5f, Palette::WOOD_LIGHT);

    // Fence posts along top and bottom
    for (float x = playBounds_.x + 20.0f; x <= playBounds_.x + playBounds_.width - 20.0f; x += 92.0f) {
        Rectangle topPost{x - 6.0f, playBounds_.y - 14.0f, 12.0f, 20.0f};
        Rectangle botPost{x - 6.0f, playBounds_.y + playBounds_.height - 6.0f, 12.0f, 20.0f};
        DrawRectangleRounded(topPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(topPost, 0.35f, 4, 2.0f, Palette::INK);
        DrawRectangleRounded(botPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(botPost, 0.35f, 4, 2.0f, Palette::INK);
    }

    // Festive carnival bunting pennant flags strung along top fence!
    const Color flagColors[4] = {Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
    int flagIdx = 0;
    for (float x = playBounds_.x + 24.0f; x < playBounds_.x + playBounds_.width - 44.0f; x += 44.0f) {
        float sag = std::sin((x - playBounds_.x) / 92.0f * PI) * 5.0f;
        float sway = std::sin(elapsedTime_ * 3.5f + flagIdx * 0.5f) * 2.5f;
        Vector2 p1{x, playBounds_.y - 7.0f + sag};
        Vector2 p2{x + 28.0f, playBounds_.y - 7.0f + sag};
        Vector2 tip{x + 14.0f + sway, playBounds_.y + 13.0f + sag};
        DrawLineEx(p1, tip, 3.0f, Palette::INK);
        DrawLineEx(p2, tip, 3.0f, Palette::INK);
        DrawTriangle(p1, tip, p2, flagColors[flagIdx % 4]);
        flagIdx++;
    }

    // Fluffy multi-puff cartoon side trees with bold ink outlines!
    for (const auto& tree : trees_) {
        float sway = std::sin(elapsedTime_ * 2.0f + tree.pos.y * 0.03f) * 2.5f;
        Vector2 c{tree.pos.x + sway, tree.pos.y};
        float r = tree.radius;
        // Shadow
        DrawCircleV({tree.pos.x + 5.0f, tree.pos.y + 10.0f}, r * 1.02f, ColorAlpha(Palette::INK, 0.24f));
        // Multi-puff ink silhouette
        DrawCircleV(c, r + 3.0f, Palette::INK);
        DrawCircleV({c.x - r * 0.42f, c.y + r * 0.18f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x + r * 0.42f, c.y + r * 0.16f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x, c.y - r * 0.35f}, r * 0.68f + 3.0f, Palette::INK);
        // Base canopy fill
        DrawCircleV(c, r, tree.tint);
        DrawCircleV({c.x - r * 0.42f, c.y + r * 0.18f}, r * 0.65f, tree.tint);
        DrawCircleV({c.x + r * 0.42f, c.y + r * 0.16f}, r * 0.65f, tree.tint);
        DrawCircleV({c.x, c.y - r * 0.35f}, r * 0.68f, tree.tint);
        // Cel-shaded bright sunny highlight puff
        Color bright = ColorBrightness(tree.tint, 0.24f);
        DrawCircleV({c.x - r * 0.22f, c.y - r * 0.28f}, r * 0.56f, bright);
        DrawCircleV({c.x - r * 0.34f, c.y - r * 0.40f}, r * 0.22f, ColorAlpha(WHITE, 0.25f));
    }
}

void HubScene::DrawZone(const AttractionZone& zone) const {
    bool anyInside = zone.p1Inside || zone.p2Inside;
    bool bothInside = zone.p1Inside && zone.p2Inside;
    float pulse = 0.5f + 0.5f * std::sin(elapsedTime_ * (bothInside ? 9.0f : 4.0f));

    // Outer highlight glow when occupied
    if (anyInside) {
        Rectangle glow{
            zone.bounds.x - 7.0f - pulse * 3.0f,
            zone.bounds.y - 7.0f - pulse * 3.0f,
            zone.bounds.width + 14.0f + pulse * 6.0f,
            zone.bounds.height + 14.0f + pulse * 6.0f
        };
        DrawRectangleRounded(glow, 0.20f, 12, ColorAlpha(bothInside ? Palette::UI_GOLD : zone.accentColor, 0.32f));
    }

    // Sticker-style cartoon zone pad
    Color bg = ColorAlpha(zone.padColor, bothInside ? 0.98f : 0.92f);
    Color border = bothInside ? Palette::UI_GOLD : zone.accentColor;
    UIHelper::DrawPanel(zone.bounds, bg, border, 0.18f, bothInside ? 4.0f : 3.0f);

    // Comic starburst behind zone icon when BOTH players stand inside!
    Vector2 iconCenter{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + 84.0f};
    if (bothInside) {
        UIHelper::DrawComicStarburst(iconCenter, 28.0f, 46.0f + pulse * 5.0f, 10, elapsedTime_ * 45.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.55f), ColorAlpha(Palette::INK, 0.35f));
    }

    // Chunky cartoon header ribbon at top of zone
    Rectangle banner{zone.bounds.x + 10.0f, zone.bounds.y - 18.0f, zone.bounds.width - 20.0f, 36.0f};
    UIHelper::DrawPanel(banner, zone.accentColor, WHITE, 0.50f, 2.5f);
    UIHelper::DrawCenteredOutlinedText(zone.title.c_str(),
                                       static_cast<int>(banner.x + banner.width * 0.5f),
                                       static_cast<int>(banner.y + 9.0f), 17, WHITE, Palette::INK, 2);

    // Subtitle
    UIHelper::DrawCenteredText(zone.subtitle.c_str(),
                               static_cast<int>(zone.bounds.x + zone.bounds.width * 0.5f),
                               static_cast<int>(zone.bounds.y + 24.0f), 14, ColorAlpha(Palette::INK, 0.85f));

    // Thematic lively cartoon emblem in center of pad
    DrawZoneIcon(zone.targetScene, iconCenter);

    // Player presence sticker pills (P1 & P2)
    auto drawSlot = [&](float x, const char* tag, bool inside, Color col) {
        Rectangle r{x, zone.bounds.y + 44.0f, 40.0f, 22.0f};
        DrawRectangleRounded(r, 0.55f, 6, inside ? col : ColorAlpha(Palette::INK, 0.16f));
        DrawRectangleRoundedLinesEx(r, 0.55f, 6, 2.0f, inside ? Palette::INK : ColorAlpha(Palette::INK, 0.35f));
        UIHelper::DrawCenteredOutlinedText(tag, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 5.0f),
                                           12, inside ? WHITE : ColorAlpha(Palette::INK, 0.55f),
                                           inside ? Palette::INK : BLANK, 1);
    };
    drawSlot(zone.bounds.x + 14.0f, "P1", zone.p1Inside, Palette::TUPI_PRIMARY);
    drawSlot(zone.bounds.x + zone.bounds.width - 54.0f, "P2", zone.p2Inside, Palette::RARA_PRIMARY);

    // Bottom status area: 1.5s progress bar or waiting message
    Rectangle barRect{zone.bounds.x + 18.0f, zone.bounds.y + zone.bounds.height - 34.0f, zone.bounds.width - 36.0f, 24.0f};
    if (bothInside || zone.activationTimer > 0.01f) {
        float progress = zone.activationTimer / HUB_ZONE_ACTIVATION_TIME;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "Mulai... %.1fs", std::max(0.0f, HUB_ZONE_ACTIVATION_TIME - zone.activationTimer));
        UIHelper::DrawProgressBar(barRect, progress, Palette::UI_GREEN, ColorAlpha(Palette::UI_PANEL, 0.85f), WHITE, buf);
    } else if (zone.p1Inside && !zone.p2Inside) {
        DrawRectangleRounded(barRect, 0.50f, 8, ColorAlpha(Palette::UI_PANEL, 0.86f));
        DrawRectangleRoundedLinesEx(barRect, 0.50f, 8, 2.0f, Palette::INK);
        UIHelper::DrawCenteredText("Menunggu Rara...", static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 14, Palette::RARA_SECONDARY);
    } else if (!zone.p1Inside && zone.p2Inside) {
        DrawRectangleRounded(barRect, 0.50f, 8, ColorAlpha(Palette::UI_PANEL, 0.86f));
        DrawRectangleRoundedLinesEx(barRect, 0.50f, 8, 2.0f, Palette::INK);
        UIHelper::DrawCenteredText("Menunggu Tupi...", static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 14, Palette::TUPI_SECONDARY);
    } else {
        UIHelper::DrawCenteredText("Masuk berdua (1.5 dtk)",
                                   static_cast<int>(barRect.x + barRect.width * 0.5f),
                                   static_cast<int>(barRect.y + 5.0f), 13, ColorAlpha(Palette::INK, 0.72f));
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
        UIHelper::DrawPanel(recPill, ColorAlpha(Palette::UI_PANEL, 0.92f), Palette::UI_GOLD, 0.5f, 2.0f);
        UIHelper::DrawTrophyIcon({recPill.x + 15.0f, recPill.y + 12.0f}, 0.52f, Palette::UI_GOLD);
        DrawText(recordBuf, static_cast<int>(recPill.x + 28.0f), static_cast<int>(recPill.y + 5.0f), 13, Palette::UI_GOLD);
    }
}

void HubScene::DrawZoneIcon(SceneType type, Vector2 c) const {
    float bob = std::sin(elapsedTime_ * 3.8f + c.x * 0.01f) * 2.5f;
    c.y += bob;

    if (type == SceneType::AduSapi) {
        // Chunky cartoon cow face emblem with bold comic ink!
        // Ears
        DrawEllipse(static_cast<int>(c.x - 24), static_cast<int>(c.y - 3), 10, 6, Palette::INK);
        DrawEllipse(static_cast<int>(c.x + 24), static_cast<int>(c.y - 3), 10, 6, Palette::INK);
        DrawEllipse(static_cast<int>(c.x - 24), static_cast<int>(c.y - 3), 7.5f, 4, {248, 178, 192, 255});
        DrawEllipse(static_cast<int>(c.x + 24), static_cast<int>(c.y - 3), 7.5f, 4, {248, 178, 192, 255});
        // Horns with ink outline
        DrawTriangle({c.x - 22, c.y - 20}, {c.x - 16, c.y - 7}, {c.x - 7, c.y - 11}, Palette::INK);
        DrawTriangle({c.x + 22, c.y - 20}, {c.x + 7, c.y - 11}, {c.x + 16, c.y - 7}, Palette::INK);
        DrawTriangle({c.x - 19, c.y - 17}, {c.x - 14, c.y - 8}, {c.x - 9, c.y - 11}, Palette::UI_GOLD);
        DrawTriangle({c.x + 19, c.y - 17}, {c.x + 9, c.y - 11}, {c.x + 14, c.y - 8}, Palette::UI_GOLD);
        // Head
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 3), 26, 20, Palette::INK);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 3), 23.5f, 17.5f, WHITE);
        // Cow spot
        DrawCircleV({c.x - 11, c.y - 4}, 7.5f, {72, 54, 52, 255});
        // Big goofy cartoon eyes
        DrawCircleV({c.x - 8, c.y}, 5.0f, Palette::INK);
        DrawCircleV({c.x + 8, c.y}, 5.0f, Palette::INK);
        DrawCircleV({c.x - 8, c.y}, 3.8f, WHITE);
        DrawCircleV({c.x + 8, c.y}, 3.8f, WHITE);
        DrawCircleV({c.x - 7.5f, c.y + 0.5f}, 2.2f, Palette::INK);
        DrawCircleV({c.x + 7.5f, c.y + 0.5f}, 2.2f, Palette::INK);
        DrawCircleV({c.x - 8.5f, c.y - 0.8f}, 1.0f, WHITE);
        DrawCircleV({c.x + 6.5f, c.y - 0.8f}, 1.0f, WHITE);
        // Oversized pink muzzle
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13), 18, 11, Palette::INK);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13), 15.5f, 8.8f, {255, 172, 190, 255});
        DrawCircleV({c.x - 5.5f, c.y + 12.5f}, 2.5f, Palette::INK);
        DrawCircleV({c.x + 5.5f, c.y + 12.5f}, 2.5f, Palette::INK);
    } else if (type == SceneType::PertahankanBenteng) {
        // Storybook cartoon fortress tower icon with comic outline!
        Color stone = {138, 162, 198, 255};
        Rectangle body{c.x - 24, c.y - 8, 48, 30};
        DrawRectangleRounded(body, 0.18f, 4, stone);
        DrawRectangleRoundedLinesEx(body, 0.18f, 4, 2.8f, Palette::INK);
        // Chunky battlements
        for (int i = -1; i <= 1; ++i) {
            Rectangle b{c.x + i * 20.0f - 7.0f, c.y - 19.0f, 14.0f, 13.0f};
            DrawRectangleRounded(b, 0.25f, 4, stone);
            DrawRectangleRoundedLinesEx(b, 0.25f, 4, 2.4f, Palette::INK);
        }
        // Wooden arched gate
        Rectangle gate{c.x - 9, c.y + 3, 18, 19};
        DrawRectangleRounded(gate, 0.55f, 6, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(gate, 0.55f, 6, 2.4f, Palette::INK);
        // Fluttering cartoon red flag
        float wave = std::sin(elapsedTime_ * 7.0f) * 2.5f;
        DrawLineEx({c.x, c.y - 19}, {c.x, c.y - 36}, 3.2f, Palette::INK);
        DrawTriangle({c.x, c.y - 36}, {c.x, c.y - 23}, {c.x + 18, c.y - 29 + wave}, Palette::INK);
        DrawTriangle({c.x + 1.5f, c.y - 34}, {c.x + 1.5f, c.y - 25}, {c.x + 15, c.y - 29 + wave}, Palette::UI_RED);
    } else {
        // Cartoon brick archway + chunky gleaming golden key!
        Color brick = {82, 178, 126, 255};
        Rectangle arch{c.x - 24, c.y - 16, 48, 38};
        DrawRectangleRounded(arch, 0.20f, 4, brick);
        DrawRectangleRoundedLinesEx(arch, 0.20f, 4, 2.8f, Palette::INK);
        Rectangle hole{c.x - 13, c.y - 6, 26, 28};
        DrawRectangleRounded(hole, 0.45f, 8, {36, 48, 56, 255});
        DrawRectangleRoundedLinesEx(hole, 0.45f, 8, 2.2f, Palette::INK);
        // Chunky outlined golden key
        DrawCircleV({c.x - 8, c.y + 8}, 9.5f, Palette::INK);
        DrawLineEx({c.x - 1, c.y + 8}, {c.x + 17, c.y + 8}, 7.0f, Palette::INK);
        DrawLineEx({c.x + 10, c.y + 8}, {c.x + 10, c.y + 16}, 6.0f, Palette::INK);
        DrawLineEx({c.x + 15, c.y + 8}, {c.x + 15, c.y + 15}, 6.0f, Palette::INK);
        DrawCircleV({c.x - 8, c.y + 8}, 7.0f, Palette::UI_GOLD);
        DrawCircleV({c.x - 8, c.y + 8}, 3.0f, {36, 48, 56, 255});
        DrawLineEx({c.x - 1, c.y + 8}, {c.x + 16, c.y + 8}, 4.0f, Palette::UI_GOLD);
        DrawLineEx({c.x + 10, c.y + 8}, {c.x + 10, c.y + 15}, 3.2f, Palette::UI_GOLD);
        DrawLineEx({c.x + 15, c.y + 8}, {c.x + 15, c.y + 14}, 3.2f, Palette::UI_GOLD);
    }
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Chunky cartoon title banner
    Rectangle topBar{250.0f, 12.0f, 780.0f, 80.0f};
    UIHelper::DrawPanel(topBar, Palette::UI_PANEL, Palette::UI_GOLD, 0.34f, 3.0f);

    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, 21, 35, Palette::UI_GOLD, Palette::INK, 3);
    UIHelper::DrawCenteredText("Jalan bebas untuk tes joystick!  Berdiri berdua di zona wahana 1.5 detik untuk bermain.",
                               SCREEN_WIDTH / 2, 63, 15, Palette::UI_TEXT);

    // Top-right fullscreen hint badge
    Rectangle f11Badge{SCREEN_WIDTH - 178.0f, 22.0f, 156.0f, 36.0f};
    UIHelper::DrawPanel(f11Badge, Palette::UI_PANEL, Palette::UI_BORDER, 0.45f, 2.0f);
    UIHelper::DrawCenteredText("F11: Fullscreen", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                               static_cast<int>(f11Badge.y + 10.0f), 14, Palette::UI_MUTED);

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
