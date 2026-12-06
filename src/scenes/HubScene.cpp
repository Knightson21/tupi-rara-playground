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
    // 6 Physical Amusement Park Attractions distributed organically around the central park plaza!
    attractions_[0] = PhysicalAttraction{
        SceneType::AduSapi,
        "ADU SAPI",
        "Versus - 5 Jalur Rodeo",
        {242.0f, 224.0f},
        104.0f,
        {246, 152, 48, 255}
    };

    attractions_[1] = PhysicalAttraction{
        SceneType::PertahankanBenteng,
        "PERTAHANKAN BENTENG",
        "Co-op Survivor",
        {640.0f, 200.0f},
        106.0f,
        {66, 162, 242, 255}
    };

    attractions_[2] = PhysicalAttraction{
        SceneType::KaburLabirin,
        "KABUR DARI LABIRIN",
        "Co-op Puzzle 3 Level",
        {1038.0f, 224.0f},
        104.0f,
        {62, 204, 136, 255}
    };

    attractions_[3] = PhysicalAttraction{
        SceneType::DuelTaman,
        "DUEL TAMAN",
        "Versus - Fighting",
        {242.0f, 496.0f},
        104.0f,
        {244, 82, 96, 255}
    };

    attractions_[4] = PhysicalAttraction{
        SceneType::RumahKostum,
        "RUMAH TUPI & RARA",
        "Ganti Kostum & Aksesoris",
        {640.0f, 504.0f},
        104.0f,
        {248, 108, 166, 255}
    };

    attractions_[5] = PhysicalAttraction{
        SceneType::BolaTaman,
        "BOLA TAMAN",
        "Versus - Sepak Bola 1v1",
        {1038.0f, 496.0f},
        104.0f,
        {162, 102, 248, 255}
    };

    // Illustrated perimeter trees framing the amusement park
    trees_ = {
        {{34.0f, 136.0f}, 36.0f, {68, 154, 72, 255}},
        {{28.0f, 355.0f}, 32.0f, {58, 142, 68, 255}},
        {{36.0f, 560.0f}, 38.0f, {74, 162, 76, 255}},
        {{1246.0f, 136.0f}, 36.0f, {68, 154, 72, 255}},
        {{1252.0f, 355.0f}, 32.0f, {58, 142, 68, 255}},
        {{1244.0f, 560.0f}, 38.0f, {74, 162, 76, 255}}
    };

    // Cheerful scattered park flower beds
    flowers_ = {
        {{118.0f, 358.0f}, {255, 224, 90, 255}},
        {{216.0f, 366.0f}, {255, 138, 174, 255}},
        {{412.0f, 352.0f}, {255, 255, 255, 255}},
        {{436.0f, 256.0f}, {255, 224, 90, 255}},
        {{844.0f, 256.0f}, {162, 224, 255, 255}},
        {{868.0f, 352.0f}, {255, 138, 174, 255}},
        {{1064.0f, 366.0f}, {255, 224, 90, 255}},
        {{1162.0f, 358.0f}, {255, 255, 255, 255}},
        {{438.0f, 456.0f}, {255, 170, 102, 255}},
        {{842.0f, 456.0f}, {255, 224, 90, 255}}
    };
}

void HubScene::OnEnter(SceneManager& manager) {
    sessionStats_ = manager.GetStats();
    Reset();
}

void HubScene::Reset() {
    players_[0] = HubPlayer{};
    players_[0].id = PlayerId::Tupi;
    players_[0].pos = {SCREEN_WIDTH * 0.5f - 66.0f, 362.0f};
    players_[0].facing = {0.0f, 1.0f};

    players_[1] = HubPlayer{};
    players_[1].id = PlayerId::Rara;
    players_[1].pos = {SCREEN_WIDTH * 0.5f + 66.0f, 362.0f};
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

    // Gentle sunlit meadow sparkles
    const bool highAnim = (SettingsManager::Get().animQuality == AnimationQuality::High);
    ambientTimer_ -= dt;
    if (ambientTimer_ <= 0.0f) {
        Particle p;
        p.pos = {static_cast<float>(GetRandomValue(90, SCREEN_WIDTH - 90)),
                 static_cast<float>(GetRandomValue(120, 580))};
        p.vel = {static_cast<float>(GetRandomValue(8, 22)), static_cast<float>(GetRandomValue(-16, -6))};
        p.size = 3.0f;
        p.endSize = 0.5f;
        p.maxLife = 2.4f;
        p.life = p.maxLife;
        p.drag = 0.99f;
        p.color = ColorAlpha({255, 250, 180, 255}, 0.58f);
        p.shape = ParticleShape::Circle;
        particles_.Spawn(p);
        ambientTimer_ = highAnim ? 0.42f : 0.95f;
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

    player.pos.x = std::clamp(player.pos.x, playBounds_.x + 26.0f, playBounds_.x + playBounds_.width - 26.0f);
    player.pos.y = std::clamp(player.pos.y, playBounds_.y + 36.0f, playBounds_.y + playBounds_.height - 20.0f);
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
            // Character looks toward the nearby attraction when standing still!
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

        // Play friendly chime when first approaching an attraction
        if (anyNear && !attr.wasAnyNear) {
            AudioManager::PlaySfx(SfxType::AttractionHover);
        }
        attr.wasAnyNear = anyNear;

        // Smooth attraction reaction animation (0 = idle, 1 = actively reacting!)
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

void HubScene::Draw(const InputManager& input) const {
    DrawParkGroundAndScenery();

    // Draw all 6 physical amusement park attractions
    for (const auto& attr : attractions_) {
        DrawPhysicalAttraction(attr);
    }

    particles_.Draw();

    // Depth-sorted Tupi and Rara walking through the park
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
        vs.scale = 1.06f;
        vs.showNameTag = true;
        CharacterRenderer::DrawCharacter(p.id, vs);
    }

    // Floating hand-drawn wooden signboards / interaction prompts above attractions
    for (const auto& attr : attractions_) {
        DrawAttractionPrompt(attr);
    }

    DrawHeaderAndHUD(input);
}

void HubScene::DrawParkGroundAndScenery() const {
    // Hand-painted sunlit storybook meadow (smooth organic gradients — zero repetitive checkerboard tiles!)
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {118, 206, 82, 255}, {88, 178, 66, 255});

    // Organic soft painterly sunlit grass patches & subtle leaf shade
    DrawCircleGradient(250, 230, 240.0f, ColorAlpha({164, 232, 102, 255}, 0.36f), ColorAlpha(WHITE, 0.0f));
    DrawCircleGradient(1030, 230, 240.0f, ColorAlpha({164, 232, 102, 255}, 0.36f), ColorAlpha(WHITE, 0.0f));
    DrawCircleGradient(640, 360, 440.0f, ColorAlpha({246, 248, 158, 255}, 0.22f), ColorAlpha(WHITE, 0.0f));
    DrawCircleGradient(240, 510, 220.0f, ColorAlpha({70, 152, 56, 255}, 0.25f), ColorAlpha(WHITE, 0.0f));
    DrawCircleGradient(1040, 510, 220.0f, ColorAlpha({70, 152, 56, 255}, 0.25f), ColorAlpha(WHITE, 0.0f));

    // Delicate hand-drawn swaying grass tufts scattered naturally
    const Vector2 tufts[12] = {
        {146, 330}, {365, 315}, {445, 210}, {835, 210}, {915, 315}, {1135, 330},
        {145, 400}, {380, 412}, {455, 515}, {825, 515}, {900, 412}, {1135, 400}
    };
    for (int i = 0; i < 12; ++i) {
        float sw = std::sin(elapsedTime_ * 2.4f + i * 0.7f) * 2.2f;
        Vector2 t = tufts[i];
        Color blade = {72, 158, 60, 255};
        DrawLineEx(t, {t.x - 5.5f + sw, t.y - 10.0f}, 2.4f, blade);
        DrawLineEx(t, {t.x + sw, t.y - 13.0f}, 2.4f, blade);
        DrawLineEx(t, {t.x + 5.5f + sw, t.y - 10.0f}, 2.4f, blade);
    }

    // Organic sandy pathways connecting central park plaza to all 6 physical attractions!
    Vector2 plazaCenter{SCREEN_WIDTH * 0.5f, 360.0f};
    for (const auto& attr : attractions_) {
        DrawLineEx(plazaCenter, attr.center, 52.0f, ColorAlpha(Palette::INK, 0.14f));
        DrawLineEx(plazaCenter, attr.center, 46.0f, Palette::PATH_BORDER);
        DrawLineEx(plazaCenter, attr.center, 36.0f, Palette::PATH_BASE);
    }

    // Central Storybook Park Plaza Landmark (compass mosaic + warm cobblestone trim)
    DrawCircleV(plazaCenter, 76.0f, ColorAlpha(Palette::INK, 0.20f));
    DrawCircleV(plazaCenter, 72.0f, Palette::PATH_BORDER);
    DrawCircleV(plazaCenter, 64.0f, Palette::PATH_BASE);
    UIHelper::DrawComicStarburst(plazaCenter, 28.0f, 48.0f, 8, 12.0f + std::sin(elapsedTime_ * 0.5f) * 3.0f,
                                 {182, 140, 88, 255}, {108, 72, 38, 255});
    UIHelper::DrawCenteredOutlinedText("PLAYGROUND", static_cast<int>(plazaCenter.x),
                                       static_cast<int>(plazaCenter.y - 7), 13, {68, 42, 22, 255},
                                       ColorAlpha(Palette::PATH_BASE, 0.7f), 1);

    // Cute wooden park benches flanking the central plaza
    auto drawBench = [&](float x, float y) {
        Rectangle seat{x - 24.0f, y - 6.0f, 48.0f, 12.0f};
        DrawRectangleRounded({seat.x + 2, seat.y + 4, seat.width, seat.height}, 0.35f, 4, ColorAlpha(Palette::INK, 0.25f));
        DrawRectangleRounded(seat, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(seat, 0.35f, 4, 2.0f, Palette::INK);
        DrawLineEx({seat.x + 4, seat.y + 6}, {seat.x + seat.width - 4, seat.y + 6}, 1.5f, Palette::WOOD_DARK);
    };
    drawBench(482.0f, 360.0f);
    drawBench(798.0f, 360.0f);

    // Cheerful scattered flowers swaying gently
    for (const auto& f : flowers_) {
        float sway = std::sin(elapsedTime_ * 2.8f + f.pos.x * 0.05f) * 1.8f;
        Vector2 p{f.pos.x + sway, f.pos.y};
        DrawCircleV({p.x - 4.5f, p.y}, 5.0f, Palette::INK);
        DrawCircleV({p.x + 4.5f, p.y}, 5.0f, Palette::INK);
        DrawCircleV({p.x, p.y - 4.5f}, 5.0f, Palette::INK);
        DrawCircleV({p.x, p.y + 4.5f}, 5.0f, Palette::INK);
        DrawCircleV({p.x - 4.5f, p.y}, 3.6f, f.petalColor);
        DrawCircleV({p.x + 4.5f, p.y}, 3.6f, f.petalColor);
        DrawCircleV({p.x, p.y - 4.5f}, 3.6f, f.petalColor);
        DrawCircleV({p.x, p.y + 4.5f}, 3.6f, f.petalColor);
        DrawCircleV(p, 2.6f, Palette::UI_GOLD);
    }

    // Wooden park perimeter fence + bunting flags
    Rectangle fenceOuter{playBounds_.x - 8.0f, playBounds_.y - 8.0f, playBounds_.width + 16.0f, playBounds_.height + 16.0f};
    DrawRectangleRoundedLinesEx(fenceOuter, 0.035f, 10, 10.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(fenceOuter, 0.035f, 10, 6.5f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(playBounds_, 0.03f, 10, 4.0f, Palette::WOOD_LIGHT);

    for (float x = playBounds_.x + 26.0f; x <= playBounds_.x + playBounds_.width - 26.0f; x += 92.0f) {
        Rectangle topPost{x - 6.0f, playBounds_.y - 13.0f, 12.0f, 18.0f};
        Rectangle botPost{x - 6.0f, playBounds_.y + playBounds_.height - 5.0f, 12.0f, 18.0f};
        DrawRectangleRounded(topPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(topPost, 0.35f, 4, 2.0f, Palette::INK);
        DrawRectangleRounded(botPost, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(botPost, 0.35f, 4, 2.0f, Palette::INK);
    }

    const Color flagColors[4] = {Palette::TUPI_PRIMARY, Palette::UI_GOLD, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
    int flagIdx = 0;
    for (float x = playBounds_.x + 24.0f; x < playBounds_.x + playBounds_.width - 42.0f; x += 44.0f) {
        float sag = std::sin((x - playBounds_.x) / 92.0f * PI) * 4.5f;
        float sway = std::sin(elapsedTime_ * 3.5f + flagIdx * 0.5f) * 2.0f;
        Vector2 p1{x, playBounds_.y - 6.0f + sag};
        Vector2 p2{x + 26.0f, playBounds_.y - 6.0f + sag};
        Vector2 tip{x + 13.0f + sway, playBounds_.y + 13.0f + sag};
        DrawLineEx(p1, tip, 2.6f, Palette::INK);
        DrawLineEx(p2, tip, 2.6f, Palette::INK);
        DrawTriangle(p1, tip, p2, flagColors[flagIdx % 4]);
        flagIdx++;
    }

    // Lush shaded perimeter trees
    for (const auto& tree : trees_) {
        float sway = std::sin(elapsedTime_ * 2.0f + tree.pos.y * 0.03f) * 2.0f;
        Vector2 c{tree.pos.x + sway, tree.pos.y};
        float r = tree.radius;
        DrawCircleV({tree.pos.x + 5.0f, tree.pos.y + 10.0f}, r * 1.05f, ColorAlpha(Palette::INK, 0.25f));
        DrawCircleV(c, r + 3.0f, Palette::INK);
        DrawCircleV({c.x - r * 0.38f, c.y + r * 0.16f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x + r * 0.38f, c.y + r * 0.16f}, r * 0.65f + 3.0f, Palette::INK);
        DrawCircleV({c.x, c.y - r * 0.32f}, r * 0.68f + 3.0f, Palette::INK);
        Color deepShade = ColorBrightness(tree.tint, -0.20f);
        DrawCircleV(c, r, deepShade);
        DrawCircleV({c.x - r * 0.38f, c.y + r * 0.16f}, r * 0.65f, deepShade);
        DrawCircleV({c.x + r * 0.38f, c.y + r * 0.16f}, r * 0.65f, deepShade);
        DrawCircleV({c.x, c.y - r * 0.32f}, r * 0.68f, tree.tint);
        DrawCircleV({c.x - r * 0.18f, c.y - r * 0.28f}, r * 0.56f, ColorBrightness(tree.tint, 0.26f));
    }
}

void HubScene::DrawPhysicalAttraction(const PhysicalAttraction& attr) const {
    float r = attr.reactAmount;
    bool anyNear = attr.p1Near || attr.p2Near;
    bool bothNear = attr.p1Near && attr.p2Near;

    // Ground interaction aura ring (subtle when idle, glowing golden spotlight when approached!)
    float pulse = 0.5f + 0.5f * std::sin(elapsedTime_ * (bothNear ? 8.5f : 3.8f));
    DrawEllipse(static_cast<int>(attr.center.x), static_cast<int>(attr.center.y + 22.0f),
                attr.interactionRadius * 0.88f, attr.interactionRadius * 0.44f,
                ColorAlpha(bothNear ? Palette::UI_GOLD : attr.accentColor, 0.10f + r * 0.22f));
    if (anyNear) {
        DrawEllipseLines(static_cast<int>(attr.center.x), static_cast<int>(attr.center.y + 22.0f),
                         attr.interactionRadius * (0.86f + pulse * 0.05f),
                         attr.interactionRadius * (0.43f + pulse * 0.03f),
                         bothNear ? Palette::UI_GOLD : attr.accentColor);
    }

    switch (attr.targetScene) {
        case SceneType::AduSapi:            DrawRodeoCowAttraction(attr.center, r); break;
        case SceneType::PertahankanBenteng: DrawFortressAttraction(attr.center, r); break;
        case SceneType::KaburLabirin:       DrawHedgeMazeAttraction(attr.center, r); break;
        case SceneType::DuelTaman:          DrawFightingRingAttraction(attr.center, r); break;
        case SceneType::RumahKostum:        DrawCostumeHouseAttraction(attr.center, r); break;
        case SceneType::BolaTaman:          DrawMiniSoccerAttraction(attr.center, r); break;
        default: break;
    }
}

void HubScene::DrawRodeoCowAttraction(Vector2 c, float react) const {
    // 1. Circular wooden rodeo arena platform & fence
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 20.0f), 78.0f, 38.0f, Palette::INK);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f), 74.0f, 35.0f, Palette::PATH_BORDER);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 16.0f), 64.0f, 29.0f, {244, 212, 152, 255});

    // Mechanical spring pedestal in center
    float rock = std::sin(elapsedTime_ * (3.2f + react * 6.5f)) * (4.0f + react * 6.0f);
    float bounce = std::fabs(std::sin(elapsedTime_ * (2.6f + react * 5.0f))) * (3.0f + react * 6.0f);
    DrawLineEx({c.x, c.y + 14.0f}, {c.x + rock * 0.4f, c.y - 4.0f - bounce}, 7.0f, Palette::INK);
    DrawLineEx({c.x, c.y + 14.0f}, {c.x + rock * 0.4f, c.y - 4.0f - bounce}, 4.0f, {168, 178, 192, 255});

    // Big friendly cartoon rodeo cow mounted on platform!
    Vector2 cow{c.x + rock * 0.6f, c.y - 14.0f - bounce};
    // Body
    DrawEllipse(static_cast<int>(cow.x - 10.0f), static_cast<int>(cow.y + 8.0f), 34.0f, 22.0f, Palette::INK);
    DrawEllipse(static_cast<int>(cow.x - 10.0f), static_cast<int>(cow.y + 8.0f), 31.0f, 19.0f, WHITE);
    DrawCircleV({cow.x - 20.0f, cow.y + 4.0f}, 9.5f, {78, 56, 54, 255});
    // Saddle
    DrawRectangleRounded({cow.x - 20.0f, cow.y - 10.0f, 20.0f, 12.0f}, 0.5f, 4, Palette::TUPI_PRIMARY);
    DrawRectangleRoundedLinesEx({cow.x - 20.0f, cow.y - 10.0f, 20.0f, 12.0f}, 0.5f, 4, 2.0f, Palette::INK);
    // Cute cartoon cow head
    Vector2 h{cow.x + 22.0f, cow.y - 4.0f};
    DrawTriangle({h.x - 14, h.y - 18}, {h.x - 10, h.y - 6}, {h.x - 3, h.y - 10}, Palette::UI_GOLD);
    DrawTriangle({h.x + 14, h.y - 18}, {h.x + 3, h.y - 10}, {h.x + 10, h.y - 6}, Palette::UI_GOLD);
    DrawEllipse(static_cast<int>(h.x), static_cast<int>(h.y), 20.0f, 16.0f, Palette::INK);
    DrawEllipse(static_cast<int>(h.x), static_cast<int>(h.y), 17.5f, 13.5f, WHITE);
    DrawCircleV({h.x - 6, h.y - 2}, 2.6f, Palette::INK);
    DrawCircleV({h.x + 6, h.y - 2}, 2.6f, Palette::INK);
    DrawEllipse(static_cast<int>(h.x), static_cast<int>(h.y + 8), 14.0f, 8.5f, Palette::INK);
    DrawEllipse(static_cast<int>(h.x), static_cast<int>(h.y + 8), 11.8f, 6.6f, {255, 174, 194, 255});
    DrawCircleV({h.x - 4, h.y + 8}, 1.8f, Palette::INK);
    DrawCircleV({h.x + 4, h.y + 8}, 1.8f, Palette::INK);

    // Front wooden rodeo fence posts & rope
    for (int i = -2; i <= 2; ++i) {
        float px = c.x + i * 28.0f;
        float py = c.y + 34.0f - std::fabs(static_cast<float>(i)) * 4.5f;
        DrawRectangleRounded({px - 4.5f, py - 12.0f, 9.0f, 18.0f}, 0.3f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx({px - 4.5f, py - 12.0f, 9.0f, 18.0f}, 0.3f, 4, 2.0f, Palette::INK);
    }
}

void HubScene::DrawFortressAttraction(Vector2 c, float react) const {
    // Stone base courtyard
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 24.0f), 84.0f, 34.0f, ColorAlpha(Palette::INK, 0.25f));

    Color stone = {152, 174, 206, 255};
    Color stoneLight = {186, 204, 230, 255};

    // Main central castle keep
    Rectangle keep{c.x - 42.0f, c.y - 26.0f, 84.0f, 56.0f};
    DrawRectangleRounded(keep, 0.12f, 4, stone);
    DrawRectangleRoundedLinesEx(keep, 0.12f, 4, 3.0f, Palette::INK);

    // Left & right cylindrical cartoon towers with pointed blue roofs!
    auto drawTower = [&](float tx) {
        Rectangle tw{tx - 18.0f, c.y - 40.0f, 36.0f, 70.0f};
        DrawRectangleRounded(tw, 0.16f, 4, stoneLight);
        DrawRectangleRoundedLinesEx(tw, 0.16f, 4, 2.8f, Palette::INK);
        // Pointed blue roof
        Vector2 top{tx, c.y - 68.0f};
        DrawLineEx(top, {tx - 24.0f, c.y - 38.0f}, 5.0f, Palette::INK);
        DrawLineEx(top, {tx + 24.0f, c.y - 38.0f}, 5.0f, Palette::INK);
        DrawTriangle(top, {tx - 23.0f, c.y - 38.0f}, {tx + 23.0f, c.y - 38.0f}, {62, 152, 240, 255});
        // Fluttering pennant flag
        float wave = std::sin(elapsedTime_ * (5.5f + react * 6.0f) + tx) * (2.5f + react * 3.0f);
        DrawLineEx(top, {tx, top.y - 16.0f}, 2.6f, Palette::INK);
        DrawTriangle({tx, top.y - 16.0f}, {tx, top.y - 6.0f}, {tx + 16.0f, top.y - 11.0f + wave}, Palette::UI_RED);
    };
    drawTower(c.x - 46.0f);
    drawTower(c.x + 46.0f);

    // Center battlements
    for (int i = -1; i <= 1; ++i) {
        Rectangle b{c.x + i * 22.0f - 7.0f, c.y - 36.0f, 14.0f, 12.0f};
        DrawRectangleRounded(b, 0.2f, 4, stoneLight);
        DrawRectangleRoundedLinesEx(b, 0.2f, 4, 2.2f, Palette::INK);
    }

    // Arched castle gate that smoothly opens with warm golden light when approached!
    Rectangle gate{c.x - 16.0f, c.y + 2.0f, 32.0f, 28.0f};
    DrawRectangleRounded(gate, 0.55f, 6, react > 0.1f ? Color{255, 224, 118, 255} : Color{44, 34, 48, 255});
    float closedH = gate.height * (1.0f - react * 0.78f);
    if (closedH > 3.0f) {
        DrawRectangleRounded({gate.x, gate.y, gate.width, closedH}, 0.45f, 6, Palette::WOOD_LIGHT);
    }
    DrawRectangleRoundedLinesEx(gate, 0.55f, 6, 2.6f, Palette::INK);

    // Decorative golden shield crest above gate
    DrawCircleV({c.x, c.y - 12.0f}, 9.5f, Palette::INK);
    DrawCircleV({c.x, c.y - 12.0f}, 7.2f, Palette::UI_GOLD);
}

void HubScene::DrawHedgeMazeAttraction(Vector2 c, float react) const {
    // Stone garden entrance floor
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 80.0f, 34.0f, ColorAlpha(Palette::INK, 0.22f));

    float sway = std::sin(elapsedTime_ * (2.4f + react * 4.0f)) * (1.8f + react * 2.5f);

    // Tall layered cartoon garden hedge walls forming a whimsical maze!
    auto drawBushPuff = [&](Vector2 p, float r, Color col) {
        DrawCircleV(p, r + 2.8f, Palette::INK);
        DrawCircleV(p, r, col);
        DrawCircleV({p.x - r * 0.25f, p.y - r * 0.28f}, r * 0.48f, ColorBrightness(col, 0.22f));
    };
    drawBushPuff({c.x - 52.0f + sway, c.y + 4.0f}, 24.0f, {52, 152, 86, 255});
    drawBushPuff({c.x + 52.0f - sway, c.y + 4.0f}, 24.0f, {52, 152, 86, 255});
    drawBushPuff({c.x - 36.0f + sway, c.y - 20.0f}, 26.0f, {62, 174, 98, 255});
    drawBushPuff({c.x + 36.0f - sway, c.y - 20.0f}, 26.0f, {62, 174, 98, 255});
    drawBushPuff({c.x, c.y - 32.0f}, 28.0f, {72, 192, 108, 255});

    // Ornate stone archway entrance in center of hedge maze
    Rectangle arch{c.x - 26.0f, c.y - 18.0f, 52.0f, 48.0f};
    DrawRectangleRounded(arch, 0.42f, 8, {122, 146, 156, 255});
    DrawRectangleRoundedLinesEx(arch, 0.42f, 8, 2.8f, Palette::INK);
    Rectangle portal{c.x - 17.0f, c.y - 6.0f, 34.0f, 36.0f};
    Color portalBg = (react > 0.15f) ? Color{46, 184, 134, 255} : Color{26, 48, 52, 255};
    DrawRectangleRounded(portal, 0.42f, 8, portalBg);
    DrawRectangleRoundedLinesEx(portal, 0.42f, 8, 2.2f, Palette::INK);

    // Floating gleaming golden key right inside/above the maze archway!
    float keyBob = std::sin(elapsedTime_ * (4.0f + react * 4.0f)) * (3.5f + react * 3.0f);
    Vector2 k{c.x, c.y + 10.0f + keyBob};
    if (react > 0.1f) {
        UIHelper::DrawComicStarburst(k, 10.0f, 19.0f, 8, elapsedTime_ * 60.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.55f * react), BLANK);
    }
    DrawCircleV({k.x - 8, k.y}, 7.5f, Palette::INK);
    DrawLineEx({k.x - 2, k.y}, {k.x + 14, k.y}, 6.0f, Palette::INK);
    DrawCircleV({k.x - 8, k.y}, 5.4f, Palette::UI_GOLD);
    DrawCircleV({k.x - 8, k.y}, 2.2f, portalBg);
    DrawLineEx({k.x - 2, k.y}, {k.x + 13, k.y}, 3.5f, Palette::UI_GOLD);
    DrawLineEx({k.x + 7, k.y}, {k.x + 7, k.y + 6}, 3.0f, Palette::UI_GOLD);
    DrawLineEx({k.x + 11, k.y}, {k.x + 11, k.y + 5}, 3.0f, Palette::UI_GOLD);
}

void HubScene::DrawFightingRingAttraction(Vector2 c, float react) const {
    // Circular cartoon boxing ring mat
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 16.0f), 78.0f, 38.0f, Palette::INK);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 14.0f), 74.0f, 35.0f, {236, 76, 92, 255});
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.0f), 62.0f, 28.0f, {255, 240, 212, 255});
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 12.0f), 32.0f, 14.0f, ColorAlpha({236, 76, 92, 255}, 0.55f));

    // Corner ring posts & colorful ropes
    Vector2 posts[4] = {
        {c.x - 58.0f, c.y + 4.0f}, {c.x + 58.0f, c.y + 4.0f},
        {c.x - 42.0f, c.y - 20.0f}, {c.x + 42.0f, c.y - 20.0f}
    };
    // Back ropes
    DrawLineEx({posts[2].x, posts[2].y - 14}, {posts[3].x, posts[3].y - 14}, 3.0f, Palette::TUPI_ACCENT);
    DrawLineEx({posts[2].x, posts[2].y - 4}, {posts[3].x, posts[3].y - 4}, 3.0f, Palette::UI_RED);
    // Side ropes
    DrawLineEx({posts[0].x, posts[0].y - 14}, {posts[2].x, posts[2].y - 14}, 3.0f, Palette::TUPI_ACCENT);
    DrawLineEx({posts[1].x, posts[1].y - 14}, {posts[3].x, posts[3].y - 14}, 3.0f, Palette::TUPI_ACCENT);
    for (const auto& pt : posts) {
        DrawRectangleRounded({pt.x - 4.5f, pt.y - 22.0f, 9.0f, 24.0f}, 0.35f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx({pt.x - 4.5f, pt.y - 22.0f, 9.0f, 24.0f}, 0.35f, 4, 2.0f, Palette::INK);
        DrawCircleV({pt.x, pt.y - 22.0f}, 5.5f, Palette::UI_GOLD);
    }

    // Animated bouncing twin cartoon boxing gloves clashing in the center!
    float clash = std::fabs(std::sin(elapsedTime_ * (3.5f + react * 7.0f))) * (5.0f + react * 8.0f);
    Vector2 gCenter{c.x, c.y - 8.0f - react * 4.0f};
    if (react > 0.15f) {
        UIHelper::DrawComicStarburst(gCenter, 14.0f, 26.0f + clash * 0.5f, 9, elapsedTime_ * 80.0f,
                                     Palette::UI_GOLD, Palette::INK);
    }
    auto drawGlove = [&](Vector2 gPos, Color col, float dir) {
        DrawCircleV(gPos, 15.0f, Palette::INK);
        DrawCircleV(gPos, 12.2f, col);
        DrawCircleV({gPos.x - 3.0f, gPos.y - 4.0f}, 3.5f, ColorAlpha(WHITE, 0.55f));
        Rectangle cuff{gPos.x - dir * 16.0f - 4.0f, gPos.y - 4.0f, 9.0f, 14.0f};
        DrawRectangleRounded(cuff, 0.35f, 4, WHITE);
        DrawRectangleRoundedLinesEx(cuff, 0.35f, 4, 2.0f, Palette::INK);
    };
    drawGlove({gCenter.x - 14.0f - clash * 0.6f, gCenter.y}, Palette::TUPI_PRIMARY, 1.0f);
    drawGlove({gCenter.x + 14.0f + clash * 0.6f, gCenter.y}, Palette::RARA_PRIMARY, -1.0f);
}

void HubScene::DrawCostumeHouseAttraction(Vector2 c, float react) const {
    // Cozy flower garden lawn around the cottage
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 24.0f), 84.0f, 34.0f, ColorAlpha(Palette::INK, 0.22f));

    // Chimney with tiny gentle puff when approached
    Rectangle chim{c.x + 24.0f, c.y - 52.0f, 14.0f, 28.0f};
    DrawRectangleRounded(chim, 0.2f, 4, {176, 94, 72, 255});
    DrawRectangleRoundedLinesEx(chim, 0.2f, 4, 2.4f, Palette::INK);
    float puffY = std::fmod(elapsedTime_ * 18.0f, 24.0f);
    DrawCircleV({c.x + 31.0f + std::sin(elapsedTime_ * 3.0f) * 3.0f, c.y - 58.0f - puffY},
                5.5f + puffY * 0.12f, ColorAlpha(WHITE, 0.55f * (1.0f - puffY / 24.0f)));

    // Cream illustrated cottage walls
    Rectangle walls{c.x - 44.0f, c.y - 18.0f, 88.0f, 52.0f};
    DrawRectangleRounded(walls, 0.14f, 4, {255, 242, 218, 255});
    DrawRectangleRoundedLinesEx(walls, 0.14f, 4, 3.0f, Palette::INK);

    // Wooden arched door (opens with warm interior light when approached!)
    Rectangle door{c.x - 28.0f, c.y + 2.0f, 26.0f, 32.0f};
    DrawRectangleRounded(door, 0.55f, 6, react > 0.15f ? Color{255, 224, 128, 255} : Palette::WOOD_LIGHT);
    if (react < 0.7f) {
        float leafW = door.width * (1.0f - react * 0.75f);
        DrawRectangleRounded({door.x, door.y, leafW, door.height}, 0.45f, 6, Palette::WOOD_LIGHT);
    }
    DrawRectangleRoundedLinesEx(door, 0.55f, 6, 2.4f, Palette::INK);

    // Warm illuminated round cottage window
    Color winGlow = (react > 0.15f) ? Color{255, 236, 134, 255} : Color{138, 218, 255, 255};
    DrawCircleV({c.x + 18.0f, c.y + 8.0f}, 13.0f, Palette::INK);
    DrawCircleV({c.x + 18.0f, c.y + 8.0f}, 10.5f, winGlow);
    DrawLineEx({c.x + 18.0f, c.y - 2.0f}, {c.x + 18.0f, c.y + 18.0f}, 2.0f, WHITE);
    DrawLineEx({c.x + 8.0f, c.y + 8.0f}, {c.x + 28.0f, c.y + 8.0f}, 2.0f, WHITE);

    // Pitched rosy-red cartoon roof with heart gable emblem!
    Vector2 rTop{c.x, c.y - 56.0f};
    Vector2 rL{c.x - 56.0f, c.y - 14.0f};
    Vector2 rR{c.x + 56.0f, c.y - 14.0f};
    DrawLineEx(rTop, rL, 6.0f, Palette::INK);
    DrawLineEx(rTop, rR, 6.0f, Palette::INK);
    DrawLineEx(rL, rR, 6.0f, Palette::INK);
    DrawTriangle(rTop, rL, rR, {244, 92, 138, 255});
    DrawCircleV({c.x, c.y - 30.0f}, 7.0f, Palette::INK);
    DrawCircleV({c.x, c.y - 30.0f}, 5.0f, Palette::UI_GOLD);

    // Little outdoor costume hanger stand beside house!
    DrawLineEx({c.x - 56.0f, c.y + 30.0f}, {c.x - 56.0f, c.y + 2.0f}, 3.2f, Palette::WOOD_DARK);
    DrawLineEx({c.x - 66.0f, c.y + 4.0f}, {c.x - 46.0f, c.y + 4.0f}, 3.2f, Palette::WOOD_DARK);
    DrawCircleV({c.x - 56.0f, c.y + 12.0f}, 6.5f, Palette::TUPI_ACCENT);
}

void HubScene::DrawMiniSoccerAttraction(Vector2 c, float react) const {
    // Miniature striped green football pitch with chalk markings!
    Rectangle pitch{c.x - 68.0f, c.y - 24.0f, 136.0f, 66.0f};
    DrawRectangleRounded({pitch.x + 3, pitch.y + 5, pitch.width, pitch.height}, 0.16f, 6, ColorAlpha(Palette::INK, 0.28f));
    DrawRectangleRounded(pitch, 0.16f, 6, {86, 184, 68, 255});
    DrawRectangle(static_cast<int>(pitch.x + 24), static_cast<int>(pitch.y + 2), 26, static_cast<int>(pitch.height - 4), {104, 202, 82, 255});
    DrawRectangle(static_cast<int>(pitch.x + 86), static_cast<int>(pitch.y + 2), 26, static_cast<int>(pitch.height - 4), {104, 202, 82, 255});
    DrawRectangleRoundedLinesEx(pitch, 0.16f, 6, 3.0f, Palette::INK);
    DrawRectangleLinesEx({pitch.x + 6, pitch.y + 6, pitch.width - 12, pitch.height - 12}, 2.0f, ColorAlpha(WHITE, 0.85f));
    DrawLineEx({c.x, pitch.y + 6}, {c.x, pitch.y + pitch.height - 6}, 2.0f, ColorAlpha(WHITE, 0.85f));
    DrawCircleLinesV({c.x, pitch.y + pitch.height * 0.5f}, 14.0f, ColorAlpha(WHITE, 0.85f));

    // Mini goals on left & right ends
    Rectangle gL{pitch.x - 10.0f, pitch.y + 16.0f, 12.0f, 34.0f};
    Rectangle gR{pitch.x + pitch.width - 2.0f, pitch.y + 16.0f, 12.0f, 34.0f};
    DrawRectangleRounded(gL, 0.25f, 4, ColorAlpha(WHITE, 0.45f));
    DrawRectangleRoundedLinesEx(gL, 0.25f, 4, 2.2f, Palette::INK);
    DrawRectangleRounded(gR, 0.25f, 4, ColorAlpha(WHITE, 0.45f));
    DrawRectangleRoundedLinesEx(gR, 0.25f, 4, 2.2f, Palette::INK);

    // Corner waving flags
    float wave = std::sin(elapsedTime_ * (5.0f + react * 6.0f)) * 2.5f;
    DrawLineEx({pitch.x + 4, pitch.y}, {pitch.x + 4, pitch.y - 14}, 2.2f, Palette::INK);
    DrawTriangle({pitch.x + 4, pitch.y - 14}, {pitch.x + 4, pitch.y - 6}, {pitch.x + 15, pitch.y - 10 + wave}, Palette::TUPI_PRIMARY);
    DrawLineEx({pitch.x + pitch.width - 4, pitch.y}, {pitch.x + pitch.width - 4, pitch.y - 14}, 2.2f, Palette::INK);
    DrawTriangle({pitch.x + pitch.width - 4, pitch.y - 14}, {pitch.x + pitch.width - 4, pitch.y - 6},
                 {pitch.x + pitch.width + 7, pitch.y - 10 - wave}, Palette::RARA_PRIMARY);

    // Bouncing animated cartoon soccer ball in center of mini pitch!
    float bounce = std::fabs(std::sin(elapsedTime_ * (3.6f + react * 6.0f))) * (10.0f + react * 14.0f);
    float spin = elapsedTime_ * (45.0f + react * 140.0f);
    Vector2 ball{c.x, pitch.y + pitch.height * 0.5f - bounce};
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(pitch.y + pitch.height * 0.5f + 10.0f),
                12.0f * (1.0f - bounce * 0.015f), 5.0f, ColorAlpha(Palette::INK, 0.30f));
    DrawCircleV(ball, 15.5f, Palette::INK);
    DrawCircleV(ball, 13.0f, WHITE);
    DrawPoly(ball, 5, 5.5f, spin, {44, 48, 60, 255});
}

void HubScene::DrawAttractionPrompt(const PhysicalAttraction& attr) const {
    bool anyNear = attr.p1Near || attr.p2Near;
    bool bothNear = attr.p1Near && attr.p2Near;

    // Compact wooden attraction signboard always readable above each physical landmark
    int titleW = UIHelper::MeasureTextSmooth(attr.title.c_str(), 15);
    float signW = std::max(146.0f, static_cast<float>(titleW + 34));
    float baseLift = (attr.targetScene == SceneType::PertahankanBenteng) ? 98.0f : 88.0f;
    float signY = attr.center.y - baseLift - attr.reactAmount * 8.0f;

    if (!anyNear) {
        // Subtle painted wooden park plaque (clean & unobtrusive!)
        Rectangle sign{attr.center.x - signW * 0.5f, signY, signW, 28.0f};
        UIHelper::DrawWoodBanner(sign, 0.42f);
        UIHelper::DrawCenteredOutlinedText(attr.title.c_str(), static_cast<int>(attr.center.x),
                                           static_cast<int>(sign.y + 6.0f), 15, Palette::UI_GOLD, Palette::INK, 1);
        return;
    }

    // Expanded proximity interaction signboard when P1 or P2 approaches!
    float promptW = std::max(234.0f, signW + 34.0f);
    float promptH = bothNear ? 84.0f : 76.0f;
    Rectangle board{attr.center.x - promptW * 0.5f, signY - 38.0f, promptW, promptH};
    board.y = std::max(98.0f, board.y);

    UIHelper::DrawWoodBanner({board.x - 4.0f, board.y - 4.0f, board.width + 8.0f, board.height + 8.0f}, 0.24f);
    UIHelper::DrawPanel(board, ColorAlpha(Palette::UI_PANEL, 0.94f), bothNear ? Palette::UI_GOLD : attr.accentColor, 0.22f, 2.5f);

    UIHelper::DrawCenteredOutlinedText(attr.title.c_str(), static_cast<int>(attr.center.x),
                                       static_cast<int>(board.y + 7.0f), 16, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText(attr.description.c_str(), static_cast<int>(attr.center.x),
                               static_cast<int>(board.y + 26.0f), 13, Palette::UI_TEXT);

    // P1 / P2 presence dots on corners of signboard
    if (attr.p1Near) {
        DrawCircleV({board.x + 14.0f, board.y + 16.0f}, 7.0f, Palette::TUPI_PRIMARY);
        UIHelper::DrawCenteredText("1", static_cast<int>(board.x + 14.0f), static_cast<int>(board.y + 11.0f), 10, WHITE);
    }
    if (attr.p2Near) {
        DrawCircleV({board.x + board.width - 14.0f, board.y + 16.0f}, 7.0f, Palette::RARA_PRIMARY);
        UIHelper::DrawCenteredText("2", static_cast<int>(board.x + board.width - 14.0f), static_cast<int>(board.y + 11.0f), 10, WHITE);
    }

    Rectangle bar{board.x + 14.0f, board.y + board.height - 28.0f, board.width - 28.0f, 21.0f};
    if (bothNear || attr.activationTimer > 0.01f) {
        float progress = attr.activationTimer / HUB_ZONE_ACTIVATION_TIME;
        char buf[36];
        std::snprintf(buf, sizeof(buf), "F/K/A: MAIN! (%.1fs)", std::max(0.0f, HUB_ZONE_ACTIVATION_TIME - attr.activationTimer));
        UIHelper::DrawProgressBar(bar, progress, Palette::UI_GREEN, {28, 38, 52, 255}, WHITE, buf);
    } else {
        const char* prompt = attr.p1Near ? "F / A: MAIN SEKARANG!" : "K / A: MAIN SEKARANG!";
        UIHelper::DrawGlossyRect(bar, {96, 212, 78, 255}, {52, 156, 44, 255}, WHITE, 0.55f, 1.4f);
        UIHelper::DrawCenteredOutlinedText(prompt, static_cast<int>(attr.center.x),
                                           static_cast<int>(bar.y + 4.0f), 12, WHITE, Palette::INK, 1);
    }
}

void HubScene::DrawHeaderAndHUD(const InputManager& input) const {
    // Compact wooden park signboard at top-center
    Rectangle topBar{320.0f, 8.0f, 640.0f, 72.0f};
    UIHelper::DrawWoodBanner(topBar, 0.24f);
    UIHelper::DrawCenteredOutlinedText("TUPI & RARA PLAYGROUND", SCREEN_WIDTH / 2, 16, 30, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Dekati wahana fisik di taman & tekan Aksi 1 (F/K/A) atau berdiri berdua untuk bermain!",
                                       SCREEN_WIDTH / 2, 52, 13, {255, 240, 206, 255}, Palette::INK, 1);

    // Top-left Back to Main Menu wooden pill
    Rectangle menuBtn{22.0f, 18.0f, 168.0f, 38.0f};
    UIHelper::DrawGlossyRect(menuBtn, {164, 108, 62, 255}, {112, 68, 36, 255}, {238, 196, 136, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Esc: Menu Utama", static_cast<int>(menuBtn.x + menuBtn.width * 0.5f),
                                       static_cast<int>(menuBtn.y + 11.0f), 14, WHITE, Palette::INK, 1);

    // Top-right Fullscreen glossy pill
    Rectangle f11Badge{SCREEN_WIDTH - 190.0f, 18.0f, 168.0f, 38.0f};
    UIHelper::DrawGlossyRect(f11Badge, {78, 128, 188, 255}, {44, 78, 126, 255}, {148, 206, 255, 220}, 0.48f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("F11: Layar Penuh", static_cast<int>(f11Badge.x + f11Badge.width * 0.5f),
                                       static_cast<int>(f11Badge.y + 11.0f), 14, WHITE, Palette::INK, 1);

    // Compact P1 & P2 controller status cards tucked neatly in bottom corners
    UIHelper::DrawControllerStatusCard({20.0f, SCREEN_HEIGHT - 92.0f, 304.0f, 82.0f},
                                       PlayerId::Tupi, input.GetState(PlayerId::Tupi));
    UIHelper::DrawControllerStatusCard({SCREEN_WIDTH - 324.0f, SCREEN_HEIGHT - 92.0f, 304.0f, 82.0f},
                                       PlayerId::Rara, input.GetState(PlayerId::Rara));

    // Slim center hint ribbon between P1 & P2 cards
    Rectangle midHint{348.0f, SCREEN_HEIGHT - 64.0f, 584.0f, 44.0f};
    UIHelper::DrawPanel(midHint, ColorAlpha(Palette::UI_PANEL, 0.88f), {82, 212, 246, 220}, 0.42f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("Aksi 1: Masuk Wahana / Lompat   |   Aksi 2: Sapa & Bintang",
                                       SCREEN_WIDTH / 2, SCREEN_HEIGHT - 55, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText("Gamepad 0 (Tupi) & Gamepad 1 (Rara) otomatis + Keyboard aktif bersamaan",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 36, 12, Palette::UI_MUTED);
}

} // namespace trp
