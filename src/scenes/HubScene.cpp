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
    // 6 Attraction Zones arranged cleanly in 2 rows (3 top + 3 bottom) around the center plaza!
    zones_[0] = AttractionZone{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur",
        {122.0f, 142.0f, 266.0f, 144.0f},
        {244, 152, 52, 255},
        {252, 232, 192, 255},
        0.0f, false, false, 0.0f
    };

    zones_[1] = AttractionZone{
        SceneType::PertahankanBenteng,
        "PERTAHANKAN BENTENG",
        "Co-op Survivor",
        {496.0f, 136.0f, 288.0f, 144.0f},
        {64, 156, 236, 255},
        {206, 230, 252, 255},
        0.0f, false, false, 0.0f
    };

    zones_[2] = AttractionZone{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle",
        {892.0f, 142.0f, 266.0f, 144.0f},
        {66, 196, 134, 255},
        {206, 246, 224, 255},
        0.0f, false, false, 0.0f
    };

    zones_[3] = AttractionZone{
        SceneType::DuelTaman,
        "DUEL TAMAN",
        "Versus - Fighting",
        {122.0f, 434.0f, 266.0f, 144.0f},
        {240, 74, 92, 255},
        {255, 212, 218, 255},
        0.0f, false, false, 0.0f
    };

    zones_[4] = AttractionZone{
        SceneType::RumahKostum,
        "RUMAH TUPI & RARA",
        "Ganti Kostum & Acc",
        {504.0f, 438.0f, 272.0f, 140.0f},
        {248, 108, 166, 255},
        {255, 224, 238, 255},
        0.0f, false, false, 0.0f
    };

    zones_[5] = AttractionZone{
        SceneType::BolaTaman,
        "BOLA TAMAN",
        "Versus - Sepak Bola",
        {892.0f, 434.0f, 266.0f, 144.0f},
        {158, 92, 246, 255},
        {228, 212, 255, 255},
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
        {{122.0f, 358.0f}, {255, 224, 90, 255}},
        {{220.0f, 362.0f}, {255, 138, 174, 255}},
        {{345.0f, 350.0f}, {255, 255, 255, 255}},
        {{430.0f, 368.0f}, {255, 224, 90, 255}},
        {{850.0f, 368.0f}, {162, 224, 255, 255}},
        {{935.0f, 350.0f}, {255, 138, 174, 255}},
        {{1060.0f, 362.0f}, {255, 224, 90, 255}},
        {{1150.0f, 358.0f}, {255, 255, 255, 255}},
        {{442.0f, 156.0f}, {255, 170, 102, 255}},
        {{838.0f, 156.0f}, {255, 224, 90, 255}}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    Reset();
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {SCREEN_WIDTH * 0.5f - 78.0f, 366.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {SCREEN_WIDTH * 0.5f + 78.0f, 366.0f};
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
    // Sunny checkered meadow (matching reference Hub)
    ClearBackground(Palette::GRASS_DARK);
    constexpr int tileSize = 64;
    for (int y = 0; y < SCREEN_HEIGHT; y += tileSize) {
        for (int x = 0; x < SCREEN_WIDTH; x += tileSize) {
            if (((x / tileSize) + (y / tileSize)) % 2 == 0) {
                DrawRectangle(x, y, tileSize, tileSize, Palette::GRASS_LIGHT);
            }
        }
    }

    // Subtle soft sunlit glow across upper center meadow
    DrawCircleGradient(SCREEN_WIDTH / 2, 260, 480.0f, ColorAlpha({255, 252, 188, 255}, 0.12f), ColorAlpha(WHITE, 0.0f));

    // Gentle twinkling firefly sparkles on the grass (like reference image!)
    const Vector2 sparkles[10] = {
        {108, 300}, {148, 358}, {455, 420}, {845, 412}, {1165, 285},
        {1180, 385}, {255, 520}, {1018, 515}, {445, 210}, {835, 210}
    };
    for (int i = 0; i < 10; ++i) {
        float tw = 0.35f + 0.65f * std::fabs(std::sin(elapsedTime_ * 2.6f + i * 1.1f));
        DrawCircleV(sparkles[i], 3.8f * tw, ColorAlpha({255, 252, 156, 255}, 0.45f * tw));
        DrawCircleV(sparkles[i], 1.8f * tw, ColorAlpha(WHITE, 0.85f * tw));
    }

    // Warm sandy dirt pathways branching from central plaza to all 6 zones
    Vector2 plazaCenter{SCREEN_WIDTH * 0.5f, 358.0f};
    for (const auto& zone : zones_) {
        Vector2 zCenter{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + zone.bounds.height * 0.5f};
        DrawLineEx(plazaCenter, zCenter, 54.0f, ColorAlpha(Palette::INK, 0.16f));
        DrawLineEx(plazaCenter, zCenter, 48.0f, Palette::PATH_BORDER);
        DrawLineEx(plazaCenter, zCenter, 38.0f, Palette::PATH_BASE);
    }

    // Central sandy plaza circle + iconic 8-point brown/gold PLAYGROUND starburst (like reference!)
    DrawCircleV(plazaCenter, 78.0f, ColorAlpha(Palette::INK, 0.22f));
    DrawCircleV(plazaCenter, 74.0f, Palette::PATH_BORDER);
    DrawCircleV(plazaCenter, 66.0f, Palette::PATH_BASE);
    UIHelper::DrawComicStarburst(plazaCenter, 32.0f, 54.0f, 8, 12.0f + std::sin(elapsedTime_ * 0.6f) * 3.0f,
                                 {176, 134, 82, 255}, {104, 68, 36, 255});
    UIHelper::DrawCenteredOutlinedText("PLAYGROUND", static_cast<int>(plazaCenter.x),
                                       static_cast<int>(plazaCenter.y - 7), 14, {66, 42, 22, 255},
                                       ColorAlpha(Palette::PATH_BASE, 0.65f), 1);

    // Cheerful comic-inked meadow flowers
    for (const auto& f : flowers_) {
        float sway = std::sin(elapsedTime_ * 2.8f + f.pos.x * 0.05f) * 1.8f;
        Vector2 p{f.pos.x + sway, f.pos.y};
        DrawCircleV({p.x - 4.8f, p.y}, 5.2f, Palette::INK);
        DrawCircleV({p.x + 4.8f, p.y}, 5.2f, Palette::INK);
        DrawCircleV({p.x, p.y - 4.8f}, 5.2f, Palette::INK);
        DrawCircleV({p.x, p.y + 4.8f}, 5.2f, Palette::INK);
        DrawCircleV({p.x - 4.8f, p.y}, 3.8f, f.petalColor);
        DrawCircleV({p.x + 4.8f, p.y}, 3.8f, f.petalColor);
        DrawCircleV({p.x, p.y - 4.8f}, 3.8f, f.petalColor);
        DrawCircleV({p.x, p.y + 4.8f}, 3.8f, f.petalColor);
        DrawCircleV(p, 3.6f, Palette::INK);
        DrawCircleV(p, 2.5f, Palette::UI_GOLD);
    }

    // Lush layered cartoon corner bushes inside bottom-left & bottom-right fence (like reference!)
    auto drawCornerBushes = [&](bool rightSide) {
        float dir = rightSide ? -1.0f : 1.0f;
        float bx = rightSide ? (playBounds_.x + playBounds_.width - 8.0f) : (playBounds_.x + 8.0f);
        float by = playBounds_.y + playBounds_.height - 6.0f;
        const Vector3 puffs[5] = {
            {0.0f, -12.0f, 38.0f},
            {dir * 38.0f, -6.0f, 32.0f},
            {dir * 78.0f, 4.0f, 24.0f},
            {dir * 18.0f, -44.0f, 26.0f},
            {dir * 112.0f, 10.0f, 18.0f}
        };
        for (const auto& pf : puffs) {
            DrawCircleV({bx + pf.x, by + pf.y}, pf.z + 3.0f, Palette::INK);
        }
        for (const auto& pf : puffs) {
            DrawCircleV({bx + pf.x, by + pf.y}, pf.z, {58, 134, 62, 255});
            DrawCircleV({bx + pf.x - 4.0f, by + pf.y - 6.0f}, pf.z * 0.68f, {84, 174, 76, 255});
        }
    };
    drawCornerBushes(false);
    drawCornerBushes(true);

    // Chunky cartoon wooden fence perimeter with ink outlines
    Rectangle fenceOuter{playBounds_.x - 8.0f, playBounds_.y - 8.0f, playBounds_.width + 16.0f, playBounds_.height + 16.0f};
    DrawRectangleRoundedLinesEx(fenceOuter, 0.04f, 10, 11.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(fenceOuter, 0.04f, 10, 7.5f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(playBounds_, 0.035f, 10, 4.5f, Palette::WOOD_LIGHT);

    // Wooden fence posts along top and bottom
    for (float x = playBounds_.x + 24.0f; x <= playBounds_.x + playBounds_.width - 24.0f; x += 88.0f) {
        Rectangle topPost{x - 6.5f, playBounds_.y - 14.0f, 13.0f, 20.0f};
        Rectangle botPost{x - 6.5f, playBounds_.y + playBounds_.height - 6.0f, 13.0f, 20.0f};
        DrawRectangleRounded(topPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(topPost, 0.35f, 4, 2.0f, Palette::INK);
        DrawRectangleRounded(botPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(botPost, 0.35f, 4, 2.0f, Palette::INK);
    }

    // Festive carnival bunting pennant flags strung along top fence!
    const Color flagColors[4] = {Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
    int flagIdx = 0;
    for (float x = playBounds_.x + 24.0f; x < playBounds_.x + playBounds_.width - 42.0f; x += 42.0f) {
        float sag = std::sin((x - playBounds_.x) / 88.0f * PI) * 5.0f;
        float sway = std::sin(elapsedTime_ * 3.5f + flagIdx * 0.5f) * 2.2f;
        Vector2 p1{x, playBounds_.y - 7.0f + sag};
        Vector2 p2{x + 28.0f, playBounds_.y - 7.0f + sag};
        Vector2 tip{x + 14.0f + sway, playBounds_.y + 15.0f + sag};
        DrawLineEx(p1, tip, 3.0f, Palette::INK);
        DrawLineEx(p2, tip, 3.0f, Palette::INK);
        DrawTriangle(p1, tip, p2, flagColors[flagIdx % 4]);
        flagIdx++;
    }

    // Lush round shaded side trees along left & right border (matching reference!)
    for (const auto& tree : trees_) {
        float sway = std::sin(elapsedTime_ * 2.0f + tree.pos.y * 0.03f) * 2.0f;
        Vector2 c{tree.pos.x + sway, tree.pos.y};
        float r = tree.radius;
        DrawCircleV({tree.pos.x + 5.0f, tree.pos.y + 10.0f}, r * 1.05f, ColorAlpha(Palette::INK, 0.28f));
        DrawCircleV(c, r + 3.0f, Palette::INK);
        DrawCircleV({c.x - r * 0.38f, c.y + r * 0.16f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x + r * 0.38f, c.y + r * 0.16f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x, c.y - r * 0.32f}, r * 0.68f + 3.0f, Palette::INK);
        // Dark foliage shade
        Color deepShade = ColorBrightness(tree.tint, -0.20f);
        DrawCircleV(c, r, deepShade);
        DrawCircleV({c.x - r * 0.38f, c.y + r * 0.16f}, r * 0.65f, deepShade);
        DrawCircleV({c.x + r * 0.38f, c.y + r * 0.16f}, r * 0.65f, deepShade);
        DrawCircleV({c.x, c.y - r * 0.32f}, r * 0.68f, tree.tint);
        // Sunny top-left highlight puff
        Color bright = ColorBrightness(tree.tint, 0.28f);
        DrawCircleV({c.x - r * 0.18f, c.y - r * 0.28f}, r * 0.56f, bright);
        DrawCircleV({c.x - r * 0.30f, c.y - r * 0.42f}, r * 0.22f, ColorAlpha({240, 255, 190, 255}, 0.45f));
    }
}

void HubScene::DrawZone(const AttractionZone& zone) const {
    bool anyInside = zone.p1Inside || zone.p2Inside;
    bool bothInside = zone.p1Inside && zone.p2Inside;
    float pulse = 0.5f + 0.5f * std::sin(elapsedTime_ * (bothInside ? 9.0f : 4.0f));

    // Soft outer glow under/around card
    Rectangle glow{
        zone.bounds.x - 6.0f - (anyInside ? pulse * 3.0f : 0.0f),
        zone.bounds.y - 6.0f - (anyInside ? pulse * 3.0f : 0.0f),
        zone.bounds.width + 12.0f + (anyInside ? pulse * 6.0f : 0.0f),
        zone.bounds.height + 12.0f + (anyInside ? pulse * 6.0f : 0.0f)
    };
    DrawRectangleRounded(glow, 0.16f, 12, ColorAlpha(bothInside ? Palette::UI_GOLD : zone.accentColor, anyInside ? 0.38f : 0.14f));

    // Drop shadow
    DrawRectangleRounded({zone.bounds.x + 3.0f, zone.bounds.y + 6.0f, zone.bounds.width, zone.bounds.height},
                         0.14f, 12, ColorAlpha(Palette::INK, 0.42f));

    // Thematic glossy gradient card body (closely matching Reference Image 2 & 3!)
    Color topBg, botBg, glowCenter, tabTop, tabBot, borderCol;
    bool isDarkCard = false;
    if (zone.targetScene == SceneType::AduSapi) {
        topBg      = {255, 228, 152, 255};
        botBg      = {224, 126, 46, 255};
        glowCenter = {255, 248, 212, 235};
        tabTop     = {255, 174, 42, 255};
        tabBot     = {220, 114, 22, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{255, 206, 94, 255};
    } else if (zone.targetScene == SceneType::PertahankanBenteng) {
        topBg      = {156, 234, 255, 255};
        botBg      = {96, 146, 246, 255};
        glowCenter = {216, 248, 255, 220};
        tabTop     = {66, 176, 255, 255};
        tabBot     = {38, 122, 224, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{118, 212, 255, 255};
    } else if (zone.targetScene == SceneType::KaburLabirin) {
        topBg      = {28, 72, 64, 255};
        botBg      = {14, 44, 42, 255};
        glowCenter = {46, 168, 134, 110};
        tabTop     = {48, 206, 136, 255};
        tabBot     = {24, 152, 98, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{72, 232, 168, 255};
        isDarkCard = true;
    } else if (zone.targetScene == SceneType::DuelTaman) {
        topBg      = {255, 178, 166, 255};
        botBg      = {214, 58, 78, 255};
        glowCenter = {255, 236, 210, 225};
        tabTop     = {252, 92, 102, 255};
        tabBot     = {196, 38, 58, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{255, 146, 146, 255};
    } else if (zone.targetScene == SceneType::RumahKostum) {
        // Warm rosy-cream storybook cottage card for Rumah Tupi & Rara!
        topBg      = {255, 226, 238, 255};
        botBg      = {242, 118, 172, 255};
        glowCenter = {255, 246, 252, 235};
        tabTop     = {252, 114, 172, 255};
        tabBot     = {206, 58, 122, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{255, 174, 212, 255};
    } else {
        // Bola Taman: vibrant royal violet-indigo glossy stadium card
        topBg      = {206, 178, 255, 255};
        botBg      = {112, 74, 218, 255};
        glowCenter = {242, 228, 255, 220};
        tabTop     = {166, 104, 255, 255};
        tabBot     = {114, 56, 206, 255};
        borderCol  = bothInside ? Palette::UI_GOLD : Color{204, 168, 255, 255};
    }

    // Base rounded card + vertical glossy gradient interior
    DrawRectangleRounded(zone.bounds, 0.14f, 12, botBg);
    DrawRectangleGradientV(static_cast<int>(zone.bounds.x + 4), static_cast<int>(zone.bounds.y + 4),
                           static_cast<int>(zone.bounds.width - 8), static_cast<int>(zone.bounds.height - 8),
                           topBg, botBg);

    // Radiant center spotlight glow inside card
    Vector2 iconCenter{zone.bounds.x + zone.bounds.width * 0.5f, zone.bounds.y + 76.0f};
    DrawCircleGradient(static_cast<int>(iconCenter.x), static_cast<int>(iconCenter.y - 6.0f),
                       zone.bounds.width * 0.44f, glowCenter, ColorAlpha(glowCenter, 0.0f));

    // Geometric glowing maze pattern inside Kabur dari Labirin card (just like Reference Image 2!)
    if (zone.targetScene == SceneType::KaburLabirin) {
        Color mazeCol = ColorAlpha({64, 226, 172, 255}, 0.24f);
        float mx = zone.bounds.x + 24.0f;
        float my = zone.bounds.y + 38.0f;
        float mw = zone.bounds.width - 48.0f;
        float mh = zone.bounds.height - 70.0f;
        DrawRectangleLinesEx({mx, my, mw, mh}, 5.0f, mazeCol);
        DrawRectangleLinesEx({mx + 22.0f, my + 16.0f, mw - 44.0f, mh - 32.0f}, 5.0f, mazeCol);
        DrawLineEx({mx + 22.0f, my + mh * 0.5f}, {mx + 56.0f, my + mh * 0.5f}, 5.0f, mazeCol);
        DrawLineEx({mx + mw - 56.0f, my + mh * 0.5f}, {mx + mw - 22.0f, my + mh * 0.5f}, 5.0f, mazeCol);
        DrawLineEx({mx + mw * 0.5f, my}, {mx + mw * 0.5f, my + 20.0f}, 5.0f, mazeCol);
        DrawLineEx({mx + mw * 0.5f, my + mh - 20.0f}, {mx + mw * 0.5f, my + mh}, 5.0f, mazeCol);
    }

    // Diagonal curved glass reflection sheen across top-left of card
    Rectangle glassTop{zone.bounds.x + 8.0f, zone.bounds.y + 6.0f, zone.bounds.width - 16.0f, 28.0f};
    DrawRectangleRounded(glassTop, 0.55f, 8, ColorAlpha(WHITE, isDarkCard ? 0.10f : 0.28f));

    // Crisp outer dark rim + glowing inner border
    DrawRectangleRoundedLinesEx(zone.bounds, 0.14f, 12, bothInside ? 5.5f : 4.2f, Palette::INK);
    DrawRectangleRoundedLinesEx(zone.bounds, 0.14f, 12, bothInside ? 3.2f : 2.2f, borderCol);

    // Comic starburst behind zone icon when BOTH players stand inside!
    if (bothInside) {
        UIHelper::DrawComicStarburst(iconCenter, 28.0f, 46.0f + pulse * 5.0f, 10, elapsedTime_ * 45.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.55f), ColorAlpha(Palette::INK, 0.35f));
    }

    // Glossy protruding header tab at top of card (matching Reference Image 2 & 3!)
    Rectangle banner{zone.bounds.x + 12.0f, zone.bounds.y - 18.0f, zone.bounds.width - 24.0f, 36.0f};
    UIHelper::DrawGlossyRect(banner, tabTop, tabBot, ColorAlpha(WHITE, 0.65f), 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(zone.title.c_str(),
                                       static_cast<int>(banner.x + banner.width * 0.5f),
                                       static_cast<int>(banner.y + 9.0f), 17, WHITE, Palette::INK, 2);

    // Subtitle
    if (isDarkCard) {
        UIHelper::DrawCenteredOutlinedText(zone.subtitle.c_str(),
                                           static_cast<int>(zone.bounds.x + zone.bounds.width * 0.5f),
                                           static_cast<int>(zone.bounds.y + 24.0f), 14, Palette::UI_TEXT, Palette::INK, 1);
    } else {
        UIHelper::DrawCenteredText(zone.subtitle.c_str(),
                                   static_cast<int>(zone.bounds.x + zone.bounds.width * 0.5f),
                                   static_cast<int>(zone.bounds.y + 24.0f), 14, Palette::INK);
    }

    // Thematic cartoon emblem in center of card
    DrawZoneIcon(zone.targetScene, iconCenter);

    // Player presence glossy badges (P1 & P2)
    auto drawSlot = [&](float x, const char* tag, bool inside, Color activeTop, Color activeBot) {
        Rectangle r{x, zone.bounds.y + 46.0f, 42.0f, 24.0f};
        if (inside) {
            UIHelper::DrawGlossyRect(r, activeTop, activeBot, WHITE, 0.42f, 1.8f);
            UIHelper::DrawCenteredOutlinedText(tag, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 6.0f),
                                               13, WHITE, Palette::INK, 1);
        } else {
            Color idleBg = isDarkCard ? Color{68, 86, 86, 210} : ColorAlpha({216, 212, 206, 255}, 0.85f);
            DrawRectangleRounded(r, 0.42f, 6, idleBg);
            DrawRectangleRoundedLinesEx(r, 0.42f, 6, 1.8f, ColorAlpha(Palette::INK, 0.48f));
            UIHelper::DrawCenteredText(tag, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 6.0f),
                                       13, isDarkCard ? Color{198, 222, 216, 220} : ColorAlpha(Palette::INK, 0.65f));
        }
    };
    drawSlot(zone.bounds.x + 14.0f, "P1", zone.p1Inside, Palette::TUPI_PRIMARY, Palette::TUPI_DARK);
    drawSlot(zone.bounds.x + zone.bounds.width - 56.0f, "P2", zone.p2Inside, Palette::RARA_PRIMARY, Palette::RARA_DARK);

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
        UIHelper::DrawCenteredOutlinedText("Masuk berdua (1.5 dtk)",
                                           static_cast<int>(barRect.x + barRect.width * 0.5f),
                                           static_cast<int>(barRect.y + 5.0f), 14, WHITE, Palette::INK, 1);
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
    } else if (zone.targetScene == SceneType::DuelTaman &&
               (sessionStats_.duelTupiWins > 0 || sessionStats_.duelRaraWins > 0)) {
        std::snprintf(recordBuf, sizeof(recordBuf), "Skor: Tupi %d - %d Rara",
                      sessionStats_.duelTupiWins, sessionStats_.duelRaraWins);
        hasTrophy = true;
    } else if (zone.targetScene == SceneType::BolaTaman &&
               (sessionStats_.bolaTupiWins > 0 || sessionStats_.bolaRaraWins > 0)) {
        std::snprintf(recordBuf, sizeof(recordBuf), "Skor: Tupi %d - %d Rara",
                      sessionStats_.bolaTupiWins, sessionStats_.bolaRaraWins);
        hasTrophy = true;
    }

    if (hasTrophy) {
        float pillW = static_cast<float>(MeasureText(recordBuf, 13) + 38);
        Rectangle recPill{
            zone.bounds.x + (zone.bounds.width - pillW) * 0.5f,
            zone.bounds.y + zone.bounds.height + 5.0f,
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
        // Cute chibi cow head icon (matching Reference Image 2 & 3!)
        DrawEllipse(static_cast<int>(c.x - 27), static_cast<int>(c.y - 3), 11, 6.5f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x + 27), static_cast<int>(c.y - 3), 11, 6.5f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x - 27), static_cast<int>(c.y - 3), 8.2f, 4.2f, {255, 192, 206, 255});
        DrawEllipse(static_cast<int>(c.x + 27), static_cast<int>(c.y - 3), 8.2f, 4.2f, {255, 192, 206, 255});
        // Horns
        DrawTriangle({c.x - 23, c.y - 22}, {c.x - 16, c.y - 8}, {c.x - 7, c.y - 12}, Palette::INK);
        DrawTriangle({c.x + 23, c.y - 22}, {c.x + 7, c.y - 12}, {c.x + 16, c.y - 8}, Palette::INK);
        DrawTriangle({c.x - 20, c.y - 19}, {c.x - 14, c.y - 9}, {c.x - 9, c.y - 12}, {255, 228, 152, 255});
        DrawTriangle({c.x + 20, c.y - 19}, {c.x + 9, c.y - 12}, {c.x + 14, c.y - 9}, {255, 228, 152, 255});
        // Head
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 3), 28, 22, Palette::INK);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 3), 25.2f, 19.2f, WHITE);
        // Cow spot
        DrawCircleV({c.x - 12, c.y - 4}, 8.5f, {82, 58, 56, 255});
        // Big glossy eyes
        DrawCircleV({c.x - 9, c.y - 1}, 5.2f, Palette::INK);
        DrawCircleV({c.x + 9, c.y - 1}, 5.2f, Palette::INK);
        DrawCircleV({c.x - 9, c.y - 1}, 3.9f, WHITE);
        DrawCircleV({c.x + 9, c.y - 1}, 3.9f, WHITE);
        DrawCircleV({c.x - 8.5f, c.y - 0.5f}, 2.4f, Palette::INK);
        DrawCircleV({c.x + 8.5f, c.y - 0.5f}, 2.4f, Palette::INK);
        DrawCircleV({c.x - 9.8f, c.y - 2.0f}, 1.1f, WHITE);
        DrawCircleV({c.x + 7.2f, c.y - 2.0f}, 1.1f, WHITE);
        // Oversized cute pink muzzle
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13), 19.5f, 12.0f, Palette::INK);
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13), 17.0f, 9.6f, {255, 174, 194, 255});
        DrawCircleV({c.x - 6.0f, c.y + 12.5f}, 2.6f, Palette::INK);
        DrawCircleV({c.x + 6.0f, c.y + 12.5f}, 2.6f, Palette::INK);
    } else if (type == SceneType::PertahankanBenteng) {
        // Storybook stone fortress icon with waving red flag (matching Reference Image 2 & 3!)
        Color stone = {152, 174, 206, 255};
        Color stoneLight = {184, 202, 228, 255};
        Rectangle body{c.x - 26, c.y - 8, 52, 32};
        DrawRectangleRounded(body, 0.16f, 4, stone);
        DrawRectangle(static_cast<int>(body.x + 4), static_cast<int>(body.y + 4), 12, 24, ColorAlpha(stoneLight, 0.45f));
        DrawRectangleRoundedLinesEx(body, 0.16f, 4, 2.8f, Palette::INK);
        for (int i = -1; i <= 1; ++i) {
            Rectangle b{c.x + i * 21.0f - 7.5f, c.y - 20.0f, 15.0f, 14.0f};
            DrawRectangleRounded(b, 0.22f, 4, stoneLight);
            DrawRectangleRoundedLinesEx(b, 0.22f, 4, 2.5f, Palette::INK);
        }
        // Wooden arched gate
        Rectangle gate{c.x - 9.5f, c.y + 4, 19, 20};
        DrawRectangleRounded(gate, 0.55f, 6, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(gate, 0.55f, 6, 2.4f, Palette::INK);
        // Fluttering red pennant flag
        float wave = std::sin(elapsedTime_ * 7.0f) * 2.5f;
        DrawLineEx({c.x, c.y - 20}, {c.x, c.y - 38}, 3.2f, Palette::INK);
        DrawTriangle({c.x, c.y - 38}, {c.x, c.y - 24}, {c.x + 20, c.y - 31 + wave}, Palette::INK);
        DrawTriangle({c.x + 1.5f, c.y - 36}, {c.x + 1.5f, c.y - 26}, {c.x + 17, c.y - 31 + wave}, Palette::UI_RED);
    } else if (type == SceneType::KaburLabirin) {
        // Big gleaming golden key centered over the glowing maze card (matching Reference Image 2 & 3!)
        DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y + 4), 32.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.30f), ColorAlpha(Palette::UI_GOLD, 0.0f));
        DrawCircleV({c.x - 14, c.y + 4}, 13.5f, Palette::INK);
        DrawLineEx({c.x - 3, c.y + 4}, {c.x + 25, c.y + 4}, 10.5f, Palette::INK);
        DrawLineEx({c.x + 13, c.y + 4}, {c.x + 13, c.y + 16}, 8.5f, Palette::INK);
        DrawLineEx({c.x + 21, c.y + 4}, {c.x + 21, c.y + 14}, 8.5f, Palette::INK);

        DrawCircleV({c.x - 14, c.y + 4}, 10.2f, Palette::UI_GOLD);
        DrawCircleV({c.x - 14, c.y + 4}, 4.5f, {20, 56, 52, 255});
        DrawLineEx({c.x - 3, c.y + 4}, {c.x + 23.5f, c.y + 4}, 6.2f, Palette::UI_GOLD);
        DrawLineEx({c.x + 13, c.y + 4}, {c.x + 13, c.y + 14.5f}, 4.5f, Palette::UI_GOLD);
        DrawLineEx({c.x + 21, c.y + 4}, {c.x + 21, c.y + 12.5f}, 4.5f, Palette::UI_GOLD);
        // Specular shine
        DrawCircleV({c.x - 17, c.y}, 2.4f, WHITE);
        DrawLineEx({c.x, c.y + 2.2f}, {c.x + 19, c.y + 2.2f}, 1.8f, ColorAlpha(WHITE, 0.65f));
    } else if (type == SceneType::DuelTaman) {
        // Comic clash starburst + twin cartoon boxing gloves!
        UIHelper::DrawComicStarburst(c, 16.0f, 30.0f, 9, elapsedTime_ * 35.0f, Palette::UI_GOLD, Palette::INK);
        auto drawGlove = [&](Vector2 gPos, Color col, float dir) {
            DrawCircleV(gPos, 15.5f, Palette::INK);
            DrawCircleV({gPos.x - dir * 8.0f, gPos.y + 7.0f}, 8.0f, Palette::INK);
            DrawCircleV(gPos, 12.8f, col);
            DrawCircleV({gPos.x - dir * 8.0f, gPos.y + 7.0f}, 5.5f, col);
            DrawCircleV({gPos.x - 3.5f, gPos.y - 4.5f}, 3.6f, ColorAlpha(WHITE, 0.55f));
            Rectangle cuff{gPos.x - dir * 18.0f - 5.0f, gPos.y - 5.0f, 10.0f, 16.0f};
            DrawRectangleRounded(cuff, 0.35f, 4, WHITE);
            DrawRectangleRoundedLinesEx(cuff, 0.35f, 4, 2.0f, Palette::INK);
        };
        drawGlove({c.x - 16.0f, c.y + 1.0f}, Palette::TUPI_PRIMARY, 1.0f);
        drawGlove({c.x + 16.0f, c.y + 1.0f}, Palette::RARA_PRIMARY, -1.0f);
    } else if (type == SceneType::RumahKostum) {
        // Cozy storybook cartoon house with red roof, chimney, arched door & glowing window!
        // Chimney
        Rectangle chim{c.x + 12.0f, c.y - 26.0f, 9.0f, 15.0f};
        DrawRectangleRounded(chim, 0.2f, 4, {168, 92, 68, 255});
        DrawRectangleRoundedLinesEx(chim, 0.2f, 4, 2.2f, Palette::INK);
        // House walls
        Rectangle walls{c.x - 22.0f, c.y - 6.0f, 44.0f, 28.0f};
        DrawRectangleRounded(walls, 0.14f, 4, {255, 240, 214, 255});
        DrawRectangleRoundedLinesEx(walls, 0.14f, 4, 2.6f, Palette::INK);
        // Cute arched wooden door
        Rectangle door{c.x - 14.0f, c.y + 4.0f, 14.0f, 18.0f};
        DrawRectangleRounded(door, 0.55f, 6, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(door, 0.55f, 6, 2.0f, Palette::INK);
        DrawCircleV({door.x + 10.0f, door.y + 10.0f}, 1.8f, Palette::UI_GOLD);
        // Round warm glowing window
        DrawCircleV({c.x + 10.0f, c.y + 8.0f}, 7.5f, Palette::INK);
        DrawCircleV({c.x + 10.0f, c.y + 8.0f}, 5.5f, {126, 216, 255, 255});
        DrawLineEx({c.x + 10.0f, c.y + 3.0f}, {c.x + 10.0f, c.y + 13.0f}, 1.5f, WHITE);
        DrawLineEx({c.x + 5.0f, c.y + 8.0f}, {c.x + 15.0f, c.y + 8.0f}, 1.5f, WHITE);
        // Pitched cartoon red roof
        Vector2 rTop{c.x, c.y - 28.0f};
        Vector2 rL{c.x - 29.0f, c.y - 4.0f};
        Vector2 rR{c.x + 29.0f, c.y - 4.0f};
        DrawLineEx(rTop, rL, 5.2f, Palette::INK);
        DrawLineEx(rTop, rR, 5.2f, Palette::INK);
        DrawLineEx(rL, rR, 5.2f, Palette::INK);
        DrawTriangle(rTop, rL, rR, {236, 76, 94, 255});
        // Heart emblem on roof gable
        DrawCircleV({c.x, c.y - 13.0f}, 4.0f, Palette::UI_GOLD);
    } else {
        // Classic spinning cartoon soccer ball icon for Bola Taman!
        float spin = elapsedTime_ * 45.0f;
        DrawCircleV(c, 26.5f, Palette::INK);
        DrawCircleV(c, 23.5f, WHITE);
        DrawPoly(c, 5, 9.5f, spin, {44, 48, 60, 255});
        for (int i = 0; i < 5; ++i) {
            float ang = (spin + i * 72.0f) * DEG2RAD;
            Vector2 p{c.x + std::cos(ang) * 18.2f, c.y + std::sin(ang) * 18.2f};
            DrawCircleV(p, 5.5f, {44, 48, 60, 255});
        }
        DrawCircleV({c.x - 7.0f, c.y - 8.0f}, 5.0f, ColorAlpha(WHITE, 0.65f));
    }
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Warm wooden signboard banner at top-center (matching Reference Image 2 & 3!)
    Rectangle topBar{246.0f, 8.0f, 788.0f, 84.0f};
    UIHelper::DrawWoodBanner(topBar, 0.24f);

    // Bold 3D-feel golden title text
    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, 18, 36, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Jalan bebas untuk tes joystick!  Berdiri berdua di zona wahana 1.5 detik untuk bermain.",
                                       SCREEN_WIDTH / 2, 62, 15, {255, 240, 206, 255}, Palette::INK, 1);

    // Glossy blue F11 Fullscreen pill button on top-right (matching Reference Image 2 & 3!)
    Rectangle f11Badge{SCREEN_WIDTH - 178.0f, 18.0f, 156.0f, 38.0f};
    UIHelper::DrawGlossyRect(f11Badge, {78, 128, 188, 255}, {44, 78, 126, 255}, {148, 206, 255, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("F11: Fullscreen", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                                       static_cast<int>(f11Badge.y + 11.0f), 15, WHITE, Palette::INK, 1);

    // Bottom Controller Status Cards (Tupi Left, Rara Right)
    UIHelper::DrawControllerStatusCard({22.0f, SCREEN_HEIGHT - 96.0f, 304.0f, 84.0f},
                                       PlayerId::Tupi, input.GetState(PlayerId::Tupi));
    UIHelper::DrawControllerStatusCard({SCREEN_WIDTH - 326.0f, SCREEN_HEIGHT - 96.0f, 304.0f, 84.0f},
                                       PlayerId::Rara, input.GetState(PlayerId::Rara));

    // Bottom-center glowing cyan info panel (matching Reference Image 2!)
    Rectangle midHint{348.0f, SCREEN_HEIGHT - 80.0f, 584.0f, 60.0f};
    DrawRectangleRounded({midHint.x - 3.0f, midHint.y - 3.0f, midHint.width + 6.0f, midHint.height + 6.0f},
                         0.38f, 12, ColorAlpha({72, 204, 244, 255}, 0.22f));
    UIHelper::DrawPanel(midHint, {24, 38, 56, 240}, {82, 212, 246, 255}, 0.36f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("Tes Tombol di Hub:  Aksi 1 = Lompat   |   Aksi 2 = Sapa & Bintang",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 68, 14, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText("Gamepad 0 (Tupi) & Gamepad 1 (Rara) terdeteksi otomatis + Keyboard aktif bersamaan",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 44, 13, Palette::UI_TEXT);
}

} // namespace trp
