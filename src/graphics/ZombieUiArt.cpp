#include "graphics/ZombieUiArt.hpp"

#include "core/Constants.hpp"
#include "graphics/UIHelper.hpp"
#include "graphics/ZombieEnvArt.hpp"
#include "graphics/ZombiePlantArt.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace ZombieUiArt {

namespace {

using namespace zombie;

constexpr Color INK{34, 26, 22, 255};
constexpr Color BRASS{224, 178, 72, 255};
constexpr Color BRASS_HI{255, 234, 152, 255};

inline void DrawTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) {
        DrawTriangle(a, c, b, col);
    } else {
        DrawTriangle(a, b, c, col);
    }
}

void DrawBrassRivet(Vector2 pos, float r = 3.8f) {
    DrawCircleV(pos, r + 1.3f, INK);
    DrawCircleV(pos, r, BRASS);
    DrawCircleV({pos.x - r * 0.28f, pos.y - r * 0.28f}, r * 0.42f, BRASS_HI);
}

void DrawWoodGrainLines(Rectangle r, Color darkGrain, Color lightGrain) {
    int planks = std::max(2, static_cast<int>(r.height / 24.0f));
    for (int i = 1; i < planks; ++i) {
        float y = r.y + (r.height * i) / static_cast<float>(planks);
        DrawLineEx({r.x + 6.0f, y}, {r.x + r.width - 6.0f, y}, 1.4f, darkGrain);
        DrawLineEx({r.x + 8.0f, y + 1.8f}, {r.x + r.width - 8.0f, y + 1.8f}, 1.0f, lightGrain);
    }
    // Subtle curved wood knot hints
    if (r.width > 120.0f && r.height > 36.0f) {
        DrawEllipseLines(static_cast<int>(r.x + r.width * 0.22f), static_cast<int>(r.y + r.height * 0.35f),
                         14.0f, 3.5f, darkGrain);
        DrawEllipseLines(static_cast<int>(r.x + r.width * 0.78f), static_cast<int>(r.y + r.height * 0.68f),
                         18.0f, 4.0f, darkGrain);
    }
}

} // namespace

// ============================================================================
// REUSABLE TACTILE STORYBOOK MATERIALS (OAK WOOD + PARCHMENT)
// ============================================================================
void DrawOakWoodPlank(Rectangle r, float roundness, bool brassStuds, Color tint) {
    Color dark = ColorBrightness(tint, -0.32f);
    Color mid  = tint;
    Color lit  = ColorBrightness(tint, 0.24f);

    // Drop shadow
    DrawRectangleRounded({r.x + 3.0f, r.y + 4.0f, r.width, r.height}, roundness, 8, ColorAlpha(INK, 0.34f));
    // Outer frame bevel
    DrawRectangleRounded(r, roundness, 8, dark);
    Rectangle inner{r.x + 3.0f, r.y + 3.0f, r.width - 6.0f, r.height - 6.0f};
    DrawRectangleRounded(inner, roundness, 8, mid);
    // Warm top wood sheen
    DrawRectangleRounded({inner.x + 2.0f, inner.y + 1.5f, inner.width - 4.0f, std::min(16.0f, inner.height * 0.28f)},
                         roundness, 6, ColorAlpha(lit, 0.42f));
    // Wood grain lines
    DrawWoodGrainLines(inner, ColorAlpha(dark, 0.55f), ColorAlpha(lit, 0.22f));
    // Crisp dark ink outline
    DrawRectangleRoundedLinesEx(r, roundness, 8, 2.8f, INK);

    if (brassStuds && r.width > 36.0f && r.height > 32.0f) {
        float off = 10.0f;
        DrawBrassRivet({r.x + off, r.y + off}, 3.4f);
        DrawBrassRivet({r.x + r.width - off, r.y + off}, 3.4f);
        DrawBrassRivet({r.x + off, r.y + r.height - off}, 3.4f);
        DrawBrassRivet({r.x + r.width - off, r.y + r.height - off}, 3.4f);
    }
}

void DrawParchmentPanel(Rectangle r, Color borderCol, float borderThick, float roundness) {
    // Aged cream garden paper with soft warm bottom shadow
    DrawRectangleRounded({r.x + 2.0f, r.y + 3.0f, r.width, r.height}, roundness, 6, ColorAlpha(INK, 0.26f));
    DrawRectangleRounded(r, roundness, 6, {246, 236, 208, 252});
    DrawRectangleRounded({r.x + 3.0f, r.y + r.height - 16.0f, r.width - 6.0f, 13.0f}, roundness, 4,
                         ColorAlpha({186, 158, 112, 255}, 0.26f));
    DrawRectangleRoundedLinesEx(r, roundness, 6, borderThick, borderCol);
}

// ============================================================================
// MINI DETAILED PVZ ZOMBIE HEAD ICON (FOR WAVE METER & BADGES)
// ============================================================================
void DrawMiniZombieHeadIcon(Vector2 center, float radius) {
    float s = radius / 10.0f;
    // Ink outline + sage green zombie cranium
    DrawCircleV(center, 10.6f * s, INK);
    DrawCircleV(center, 8.8f * s, {146, 186, 122, 255});
    DrawCircleV({center.x - 1.8f * s, center.y - 3.2f * s}, 3.5f * s, {178, 214, 148, 255});
    // Stray hair wisps on top
    DrawLineEx({center.x - 1.5f * s, center.y - 8.5f * s}, {center.x - 4.2f * s, center.y - 12.5f * s}, 1.6f * s, INK);
    DrawLineEx({center.x + 1.5f * s, center.y - 8.5f * s}, {center.x + 4.0f * s, center.y - 12.2f * s}, 1.6f * s, INK);
    // Asymmetric big/small yellow PvZ eyes
    DrawCircleV({center.x - 3.4f * s, center.y - 1.2f * s}, 3.2f * s, INK);
    DrawCircleV({center.x - 3.4f * s, center.y - 1.2f * s}, 2.3f * s, {254, 246, 198, 255});
    DrawCircleV({center.x - 4.0f * s, center.y - 1.2f * s}, 1.0f * s, INK);

    DrawCircleV({center.x + 2.4f * s, center.y - 1.5f * s}, 2.4f * s, INK);
    DrawCircleV({center.x + 2.4f * s, center.y - 1.5f * s}, 1.7f * s, {254, 246, 198, 255});
    DrawCircleV({center.x + 1.9f * s, center.y - 1.5f * s}, 0.8f * s, INK);
    // Little jaw + crooked tooth
    DrawRectangleRounded({center.x - 4.8f * s, center.y + 3.0f * s, 8.4f * s, 3.6f * s}, 0.4f, 4, {82, 26, 36, 255});
    DrawRectangle(static_cast<int>(center.x - 3.0f * s), static_cast<int>(center.y + 3.3f * s),
                  static_cast<int>(2.2f * s), static_cast<int>(2.0f * s), {248, 240, 198, 255});
    DrawRectangle(static_cast<int>(center.x + 0.5f * s), static_cast<int>(center.y + 3.3f * s),
                  static_cast<int>(2.0f * s), static_cast<int>(1.8f * s), {248, 240, 198, 255});
}

// ============================================================================
// TACTILE CLASSIC IN-GAME HUD (OAK SEED BANK, SUN BANK, PACKETS, WAVE METER)
// ============================================================================
void DrawHudOakHeaderBg(float barHeight) {
    // Rich oak wood plank beam spanning top of screen!
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, static_cast<int>(barHeight), {112, 70, 38, 255}, {76, 46, 24, 255});
    // Horizontal plank seams & subtle grain
    DrawLineEx({0.0f, 34.0f}, {static_cast<float>(SCREEN_WIDTH), 34.0f}, 1.4f, ColorAlpha({44, 24, 12, 255}, 0.55f));
    DrawLineEx({0.0f, 78.0f}, {static_cast<float>(SCREEN_WIDTH), 78.0f}, 1.4f, ColorAlpha({44, 24, 12, 255}, 0.55f));
    DrawLineEx({0.0f, 3.0f}, {static_cast<float>(SCREEN_WIDTH), 3.0f}, 2.2f, ColorAlpha({182, 130, 82, 255}, 0.45f));
    // Lower bevel & crisp ink seam
    DrawRectangle(0, static_cast<int>(barHeight - 5.0f), SCREEN_WIDTH, 5, {52, 30, 16, 255});
    DrawLineEx({0.0f, barHeight}, {static_cast<float>(SCREEN_WIDTH), barHeight}, 3.6f, INK);

    // Decorative corner brass bolts on the wooden Seed-Bank beam
    DrawBrassRivet({6.0f, 6.0f}, 2.8f);
    DrawBrassRivet({6.0f, barHeight - 8.0f}, 2.8f);
    DrawBrassRivet({SCREEN_WIDTH - 6.0f, 6.0f}, 2.8f);
    DrawBrassRivet({SCREEN_WIDTH - 6.0f, barHeight - 8.0f}, 2.8f);
}

void DrawSunBankPanel(Rectangle r, int sunAmount, float popScale, float time) {
    // Curved carved oak tray with brass rivets + creamy recessed parchment counter!
    DrawOakWoodPlank(r, 0.18f, true, {126, 78, 42, 255});

    // Recessed parchment numeric tray on right half
    Rectangle counter{r.x + 64.0f, r.y + 34.0f, r.width - 74.0f, 48.0f};
    DrawRectangleRounded(counter, 0.25f, 6, {244, 232, 194, 255});
    DrawRectangleRoundedLinesEx(counter, 0.25f, 6, 2.0f, {86, 52, 26, 255});

    // Glowing golden spinning Sun Emblem on left!
    Vector2 sunC{r.x + 36.0f, r.y + 49.0f};
    float pulse = (1.0f + 0.05f * std::sin(time * 5.0f)) * popScale;
    DrawCircleGradient(static_cast<int>(sunC.x), static_cast<int>(sunC.y), 29.0f * pulse,
                       ColorAlpha({255, 224, 72, 255}, 0.48f), ColorAlpha({255, 224, 72, 255}, 0.0f));
    UIHelper::DrawComicStarburst(sunC, 15.0f * pulse, 23.0f * pulse, 10, time * 34.0f,
                                 {255, 214, 48, 255}, INK);
    DrawCircleV(sunC, 12.2f * pulse, {255, 244, 158, 255});
    DrawCircleV({sunC.x - 3.5f * pulse, sunC.y - 3.5f * pulse}, 3.6f * pulse, ColorAlpha(WHITE, 0.72f));

    UIHelper::DrawCenteredOutlinedText("MATAHARI", static_cast<int>(counter.x + counter.width * 0.5f),
                                       static_cast<int>(r.y + 13.0f), 11, {255, 234, 166, 255}, INK, 1);

    char sunBuf[24];
    std::snprintf(sunBuf, sizeof(sunBuf), "%d", sunAmount);
    int fontSize = static_cast<int>(std::round(28.0f * popScale));
    int yShift = static_cast<int>((popScale - 1.0f) * -12.0f);
    UIHelper::DrawCenteredOutlinedText(sunBuf, static_cast<int>(counter.x + counter.width * 0.5f),
                                       static_cast<int>(counter.y + 10.0f) + yShift,
                                       fontSize, {78, 42, 16, 255}, {255, 248, 220, 255}, 1);
}

void DrawSeedPacketCard(Rectangle card, zombie::PlantType type, int sunCost, const char* shortName,
                        bool affordable, bool p1Sel, bool p2Sel, float cooldownPct, float time, int idx,
                        bool fusionCompatible) {
    bool ready = affordable && cooldownPct <= 0.01f;
    bool selected = p1Sel || p2Sel;

    // Subtle lift when selected by P1 or P2
    Rectangle r{card.x, card.y + (selected ? -2.0f : 0.0f), card.width, card.height};

    // Classic paper seed envelope outer parchment border
    Color paperBg = ready ? Color{244, 234, 202, 255} : Color{168, 160, 144, 255};
    Color borderCol = (p1Sel && p2Sel) ? Palette::UI_GOLD
                    : (p1Sel ? Palette::TUPI_PRIMARY : (p2Sel ? Palette::RARA_PRIMARY : Color{96, 68, 42, 255}));

    DrawRectangleRounded({r.x + 1.5f, r.y + 2.5f, r.width, r.height}, 0.12f, 6, ColorAlpha(INK, 0.35f));
    DrawRectangleRounded(r, 0.12f, 6, paperBg);

    // Subtle serrated/crimped paper packet edge dots along top & bottom!
    Color crimpCol = ColorAlpha({126, 98, 64, 255}, 0.45f);
    for (float sx = r.x + 8.0f; sx <= r.x + r.width - 8.0f; sx += 7.0f) {
        DrawCircleV({sx, r.y + 2.5f}, 1.4f, crimpCol);
        DrawCircleV({sx, r.y + r.height - 2.5f}, 1.4f, crimpCol);
    }

    // Miniature biome-tinted sky window inside the seed packet!
    Rectangle artWin{r.x + 5.0f, r.y + 18.0f, r.width - 10.0f, r.height - 41.0f};
    Color winTop = {128, 204, 252, 255};
    Color winBot = {196, 238, 186, 255};
    if (type == PlantType::IceShroom || type == PlantType::SnowPea) {
        winTop = {76, 148, 224, 255};
        winBot = {184, 236, 252, 255};
    } else if (type == PlantType::Chomper) {
        winTop = {126, 86, 178, 255};
        winBot = {212, 168, 236, 255};
    } else if (type == PlantType::CherryBomb || type == PlantType::Jalapeno) {
        winTop = {184, 96, 78, 255};
        winBot = {246, 186, 118, 255};
    } else if (type == PlantType::PotatoMine || type == PlantType::WallNut) {
        winTop = {142, 188, 126, 255};
        winBot = {196, 166, 122, 255};
    }
    if (!ready) {
        winTop = ColorLerp(winTop, {94, 98, 106, 255}, 0.55f);
        winBot = ColorLerp(winBot, {118, 118, 124, 255}, 0.55f);
    }
    DrawRectangleGradientV(static_cast<int>(artWin.x), static_cast<int>(artWin.y),
                           static_cast<int>(artWin.width), static_cast<int>(artWin.height), winTop, winBot);
    // Tiny grassy patch at bottom of window
    DrawRectangle(static_cast<int>(artWin.x), static_cast<int>(artWin.y + artWin.height - 10.0f),
                  static_cast<int>(artWin.width), 10,
                  ready ? Color{102, 178, 72, 255} : Color{94, 112, 88, 255});
    DrawRectangleLinesEx(artWin, 1.3f, ColorAlpha(INK, 0.55f));

    // High-res Storybook Plant Portrait!
    ZombiePlantArt::PlantRenderParams pr;
    pr.type = type;
    pr.center = {r.x + r.width * 0.5f, r.y + 46.0f};
    pr.scale = 0.60f;
    pr.animPhase = time * 2.1f + idx * 0.9f;
    pr.hpRatio = 1.0f;
    pr.armed = true;
    pr.blinkSeed = static_cast<float>(idx) * 2.1f;
    pr.isPreview = true;
    ZombiePlantArt::DrawPlant(pr);

    // Subtle golden ready-glint shimmer sweeping diagonally when ready & selected
    if (ready && selected) {
        float sweep = std::fmod(time * 0.95f + idx * 0.17f, 1.6f);
        if (sweep < 0.7f) {
            float sx = artWin.x + (sweep / 0.7f) * artWin.width;
            DrawLineEx({sx - 8.0f, artWin.y + artWin.height}, {sx + 8.0f, artWin.y},
                       5.0f, ColorAlpha(WHITE, 0.34f));
        }
    }

    // Crisp plant name header at top of paper packet
    UIHelper::DrawCenteredText(shortName, static_cast<int>(r.x + r.width * 0.5f),
                               static_cast<int>(r.y + 5.0f), 10, INK);

    // Bottom tactile ribbon price tag
    Rectangle costR{r.x + 6.0f, r.y + r.height - 21.0f, r.width - 12.0f, 16.0f};
    DrawRectangleRounded(costR, 0.35f, 4, affordable ? Color{78, 50, 26, 245} : Color{148, 38, 42, 245});
    DrawRectangleRoundedLinesEx(costR, 0.35f, 4, 1.2f, INK);
    char cBuf[16];
    std::snprintf(cBuf, sizeof(cBuf), "%d", sunCost);
    UIHelper::DrawCenteredText(cBuf, static_cast<int>(costR.x + costR.width * 0.5f),
                               static_cast<int>(costR.y + 2.0f), 11, affordable ? Palette::UI_GOLD : Color{255, 206, 206, 255});

    // Vertical translucent cooldown curtain wipe
    if (cooldownPct > 0.01f) {
        float pct = std::clamp(cooldownPct, 0.0f, 1.0f);
        DrawRectangleRounded({r.x + 2.0f, r.y + 2.0f, r.width - 4.0f, (r.height - 4.0f) * pct},
                             0.12f, 4, ColorAlpha({18, 22, 30, 255}, 0.58f));
        float lineY = r.y + 2.0f + (r.height - 4.0f) * pct;
        DrawLineEx({r.x + 3.0f, lineY}, {r.x + r.width - 3.0f, lineY}, 2.0f, ColorAlpha(Palette::UI_GOLD, 0.72f));
    }

    // Crisp outer border (glowing P1 Orange / P2 Pink / Shared Gold when selected)
    DrawRectangleRoundedLinesEx(r, 0.12f, 6, selected ? 3.2f : 1.9f, borderCol);

    // P1 & P2 Player Selection Badges cleanly below the top title!
    if (p1Sel) {
        DrawCircleV({r.x + 11.0f, r.y + 27.0f}, 8.2f, INK);
        DrawCircleV({r.x + 11.0f, r.y + 27.0f}, 6.5f, Palette::TUPI_PRIMARY);
        UIHelper::DrawCenteredText("1", static_cast<int>(r.x + 11.0f), static_cast<int>(r.y + 22.0f), 10, WHITE);
    }
    if (p2Sel) {
        DrawCircleV({r.x + r.width - 11.0f, r.y + 27.0f}, 8.2f, INK);
        DrawCircleV({r.x + r.width - 11.0f, r.y + 27.0f}, 6.5f, Palette::RARA_PRIMARY);
        UIHelper::DrawCenteredText("2", static_cast<int>(r.x + r.width - 11.0f), static_cast<int>(r.y + 22.0f), 10, WHITE);
    }

    // Sparkling golden +F Fusion-Compatible Badge when Tupi or Rara stands on a fusible plant!
    if (fusionCompatible) {
        float pulse = 0.55f + 0.45f * std::sin(time * 9.0f + idx * 0.7f);
        Rectangle fBadge{r.x + r.width - 23.0f, r.y + r.height - 37.0f, 21.0f, 14.0f};
        DrawRectangleRounded(fBadge, 0.45f, 4, ColorLerp({232, 162, 22, 255}, {255, 232, 92, 255}, pulse));
        DrawRectangleRoundedLinesEx(fBadge, 0.45f, 4, 1.4f, INK);
        UIHelper::DrawCenteredText("+F", static_cast<int>(fBadge.x + fBadge.width * 0.5f),
                                   static_cast<int>(fBadge.y + 2.0f), 9, INK);
    }
}

void DrawShovelToolSlot(Rectangle r, bool active, bool hovered, float time) {
    Color woodTint = active ? Color{168, 106, 44, 255}
                   : (hovered ? Color{136, 90, 50, 255} : Color{102, 66, 38, 255});
    DrawOakWoodPlank(r, 0.16f, false, woodTint);
    if (active) {
        float glow = 0.55f + 0.45f * std::sin(time * 8.0f);
        DrawRectangleRoundedLinesEx(r, 0.16f, 6, 3.2f, ColorLerp(Palette::UI_GOLD, WHITE, glow * 0.4f));
    }

    // Recessed dark leather tool pocket inside slot
    Rectangle pocket{r.x + 5.0f, r.y + 18.0f, r.width - 10.0f, r.height - 41.0f};
    DrawRectangleRounded(pocket, 0.18f, 6, {48, 32, 20, 235});
    DrawRectangleRoundedLinesEx(pocket, 0.18f, 6, 1.4f, {146, 108, 68, 255});

    float cx = r.x + r.width * 0.5f;
    float cy = r.y + 44.0f + (active ? std::sin(time * 8.0f) * 2.0f : 0.0f);
    // Wooden handle + brass collar + glossy steel spade blade
    DrawLineEx({cx - 10.0f, cy + 14.0f}, {cx + 5.0f, cy - 9.0f}, 7.0f, INK);
    DrawLineEx({cx - 10.0f, cy + 14.0f}, {cx + 5.0f, cy - 9.0f}, 4.0f, {202, 146, 86, 255});
    DrawCircleV({cx - 12.0f, cy + 17.0f}, 5.5f, INK);
    DrawCircleV({cx - 12.0f, cy + 17.0f}, 3.2f, {226, 174, 102, 255});
    // Glossy steel spade head
    Vector2 bTip{cx + 15.0f, cy - 21.0f};
    Vector2 bL{cx + 1.0f, cy - 16.0f};
    Vector2 bR{cx + 13.0f, cy - 5.0f};
    DrawTri(bTip, bL, bR, INK);
    DrawTri({bTip.x - 1.8f, bTip.y + 2.4f}, {bL.x + 2.2f, bL.y + 1.4f}, {bR.x - 1.4f, bR.y - 1.8f}, {198, 212, 228, 255});
    DrawLineEx({cx + 5.0f, cy - 12.0f}, {cx + 11.5f, cy - 17.0f}, 2.0f, WHITE);

    UIHelper::DrawCenteredOutlinedText("SEKOP", static_cast<int>(r.x + r.width * 0.5f),
                                       static_cast<int>(r.y + 4.0f), 10, Palette::UI_GOLD, INK, 1);
    Rectangle refR{r.x + 6.0f, r.y + r.height - 21.0f, r.width - 12.0f, 16.0f};
    DrawRectangleRounded(refR, 0.35f, 4, active ? Color{216, 134, 34, 245} : Color{62, 42, 24, 240});
    DrawRectangleRoundedLinesEx(refR, 0.35f, 4, 1.2f, INK);
    UIHelper::DrawCenteredText("+25", static_cast<int>(refR.x + refR.width * 0.5f),
                               static_cast<int>(refR.y + 2.0f), 11, Palette::UI_GOLD);
}

void DrawWaveProgressPanel(Rectangle r, const char* headerTitle, int kills, float progress,
                           int totalFlags, bool isEndless, bool isBreather, const char* subLabel,
                           Color biomeAccent, float time) {
    // Oak wood & bronze framed Wave Meter panel!
    DrawOakWoodPlank(r, 0.16f, true, {104, 66, 38, 255});
    DrawRectangleRoundedLinesEx(r, 0.16f, 8, 2.4f, isEndless ? Color{248, 148, 52, 255} : biomeAccent);

    // Header title + Kill badge
    UIHelper::DrawOutlinedText(headerTitle, static_cast<int>(r.x + 14.0f),
                               static_cast<int>(r.y + 10.0f), 14, Palette::UI_GOLD, INK, 1);
    char kBuf[32];
    std::snprintf(kBuf, sizeof(kBuf), "KILL: %d", kills);
    int kw = UIHelper::MeasureTextSmooth(kBuf, 12);
    Rectangle killPill{r.x + r.width - kw - 26.0f, r.y + 8.0f, static_cast<float>(kw + 14), 19.0f};
    DrawRectangleRounded(killPill, 0.45f, 4, ColorAlpha({28, 40, 26, 255}, 0.85f));
    DrawRectangleRoundedLinesEx(killPill, 0.45f, 4, 1.2f, Palette::UI_GREEN);
    UIHelper::DrawTextSmooth(kBuf, static_cast<int>(killPill.x + 7.0f),
                             static_cast<int>(killPill.y + 3.0f), 12, Palette::UI_GREEN);

    // Metal-framed glass liquid tube!
    Rectangle bar{r.x + 16.0f, r.y + 42.0f, r.width - 32.0f, 22.0f};
    DrawRectangleRounded({bar.x - 2.0f, bar.y - 2.0f, bar.width + 4.0f, bar.height + 4.0f}, 0.48f, 6, INK);
    DrawRectangleRounded(bar, 0.45f, 6, {34, 42, 54, 250});

    float prog = std::clamp(progress, 0.0f, 1.0f);
    if (prog > 0.01f) {
        float fillW = (bar.width - 4.0f) * prog;
        Rectangle fRect{bar.x + bar.width - 2.0f - fillW, bar.y + 2.0f, fillW, bar.height - 4.0f};
        Color fTop = isEndless ? Color{255, 184, 62, 255} : Color{144, 242, 84, 255};
        Color fBot = isEndless ? Color{226, 98, 36, 255}  : Color{66, 176, 58, 255};
        DrawRectangleRounded(fRect, 0.42f, 6, fBot);
        DrawRectangleRounded({fRect.x, fRect.y, fRect.width, fRect.height * 0.55f}, 0.42f, 6, fTop);
        // Glossy liquid highlight ribbon
        DrawRectangleRounded({fRect.x + 3.0f, fRect.y + 2.0f, std::max(0.0f, fRect.width - 6.0f), 3.5f},
                             0.5f, 4, ColorAlpha(WHITE, 0.46f));
    }
    DrawRectangleRoundedLinesEx(bar, 0.45f, 6, 2.0f, BRASS);

    // Fluttering Red Huge-Wave Flags on brass poles!
    auto drawWavingFlag = [&](float fFrac, int idx) {
        float fx = bar.x + bar.width * (1.0f - fFrac);
        float wave = std::sin(time * 6.5f + idx * 1.4f) * 2.4f;
        DrawLineEx({fx, bar.y - 10.0f}, {fx, bar.y + 12.0f}, 3.6f, INK);
        DrawLineEx({fx, bar.y - 10.0f}, {fx, bar.y + 12.0f}, 1.8f, BRASS_HI);
        DrawCircleV({fx, bar.y - 10.5f}, 2.4f, BRASS_HI);
        Vector2 fTop{fx, bar.y - 10.0f};
        Vector2 fTip{fx - 14.0f, bar.y - 4.5f + wave};
        Vector2 fBot{fx, bar.y + 1.0f};
        DrawTri(fTop, fTip, fBot, {226, 44, 52, 255});
        DrawLineEx(fTop, fTip, 1.3f, INK);
        DrawLineEx(fTip, fBot, 1.3f, INK);
    };

    if (isEndless || totalFlags <= 1) {
        drawWavingFlag(0.96f, 0);
    } else {
        int markers = std::min(totalFlags, 5);
        for (int f = 1; f <= markers; ++f) {
            drawWavingFlag(static_cast<float>(f) / static_cast<float>(markers) * 0.96f, f);
        }
    }

    // Detailed Miniature PvZ Zombie Head advancing right-to-left!
    float zx = bar.x + bar.width - (bar.width * prog);
    DrawMiniZombieHeadIcon({zx, bar.y + bar.height * 0.5f}, 10.5f);

    UIHelper::DrawCenteredOutlinedText(subLabel, static_cast<int>(r.x + r.width * 0.5f),
                                       static_cast<int>(r.y + 72.0f), 11,
                                       isBreather ? Palette::UI_GREEN : Color{255, 238, 176, 255}, INK, 1);
}

// ============================================================================
// CLASSIC PVZ MAIN MENU: FULL BACKYARD PANORAMA + GRANITE TOMBSTONE MONUMENT
// ============================================================================
void DrawPvzMenuBackdrop(float time) {
    // 1) Storybook Afternoon-to-Twilight Sky Gradient
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, {72, 162, 242, 255}, {168, 224, 174, 255});
    // Subtle moody dusk vignette over right cemetery horizon
    DrawRectangleGradientH(SCREEN_WIDTH / 2 - 60, 0, SCREEN_WIDTH / 2 + 60, 440,
                           ColorAlpha({34, 42, 74, 255}, 0.0f), ColorAlpha({34, 42, 74, 255}, 0.48f));

    // Warm sun glow on upper-left sky
    DrawCircleGradient(180, 110, 160.0f, ColorAlpha({255, 244, 172, 255}, 0.42f), ColorAlpha({255, 244, 172, 255}, 0.0f));

    // 2) Soft Layered Drifting Storybook Clouds
    for (int i = 0; i < 5; ++i) {
        float cx = std::fmod(90.0f + i * 290.0f + time * (7.0f + (i % 3) * 2.5f), SCREEN_WIDTH + 240.0f) - 120.0f;
        float cy = 68.0f + (i % 2) * 44.0f + (i == 4 ? 22.0f : 0.0f);
        Color clCol = (cx > 680.0f) ? Color{216, 220, 232, 200} : Color{252, 254, 255, 220};
        DrawCircleV({cx, cy}, 34.0f, clCol);
        DrawCircleV({cx + 32.0f, cy + 7.0f}, 26.0f, clCol);
        DrawCircleV({cx - 28.0f, cy + 9.0f}, 24.0f, clCol);
        DrawCircleV({cx + 12.0f, cy - 10.0f}, 22.0f, clCol);
    }

    // 3) Distant Rolling Storybook Hills & Lush Tree Canopies
    DrawEllipse(420, 485, 420.0f, 150.0f, {84, 166, 74, 255});
    DrawEllipse(880, 495, 460.0f, 165.0f, {58, 108, 66, 255});

    // Background storybook leafy trees along the treeline
    const float treeX[5] = {245.0f, 365.0f, 520.0f, 645.0f, 1215.0f};
    const float treeR[5] = {54.0f, 44.0f, 60.0f, 48.0f, 58.0f};
    for (int t = 0; t < 5; ++t) {
        float sway = std::sin(time * 1.4f + t * 1.1f) * 3.0f;
        Color trunk = {98, 66, 44, 255};
        Color leafDark = (t >= 3) ? Color{44, 86, 56, 255} : Color{56, 134, 52, 255};
        Color leafLit  = (t >= 3) ? Color{64, 114, 72, 255} : Color{94, 178, 66, 255};
        DrawRectangle(static_cast<int>(treeX[t] - 9.0f), 350, 18, 90, trunk);
        DrawCircleV({treeX[t] + sway, 342.0f}, treeR[t], leafDark);
        DrawCircleV({treeX[t] - 18.0f + sway, 354.0f}, treeR[t] * 0.72f, leafDark);
        DrawCircleV({treeX[t] + 20.0f + sway, 356.0f}, treeR[t] * 0.68f, leafDark);
        DrawCircleV({treeX[t] - 8.0f + sway, 326.0f}, treeR[t] * 0.65f, leafLit);
    }

    // 4) Classic Wrought-Iron Cemetery Fence separating Lawn & Graveyard Hill!
    float fenceY = 426.0f;
    DrawLineEx({185.0f, fenceY + 12.0f}, {1260.0f, fenceY + 12.0f}, 4.5f, {42, 46, 56, 255});
    DrawLineEx({185.0f, fenceY + 46.0f}, {1260.0f, fenceY + 46.0f}, 4.5f, {42, 46, 56, 255});
    for (float fx = 200.0f; fx < 1255.0f; fx += 26.0f) {
        DrawLineEx({fx, fenceY - 6.0f}, {fx, fenceY + 62.0f}, 3.6f, {36, 40, 50, 255});
        // Pointed wrought-iron spearhead tip!
        DrawTri({fx - 5.0f, fenceY - 4.0f}, {fx + 5.0f, fenceY - 4.0f}, {fx, fenceY - 16.0f}, {36, 40, 50, 255});
    }

    // 5) Foreground Rolling Lawn (Left) & Mossy Cemetery Mound (Right)
    DrawEllipse(285, 625, 575.0f, 245.0f, {86, 178, 62, 255});
    DrawEllipse(285, 638, 550.0f, 220.0f, {104, 198, 74, 255});
    // Sunlit stone garden stepping stones curving from house door
    const Vector2 stones[4] = {{145.0f, 520.0f}, {225.0f, 562.0f}, {335.0f, 598.0f}, {470.0f, 628.0f}};
    for (const auto& st : stones) {
        DrawEllipse(static_cast<int>(st.x), static_cast<int>(st.y), 26.0f, 11.0f, INK);
        DrawEllipse(static_cast<int>(st.x), static_cast<int>(st.y), 23.5f, 9.0f, {206, 196, 172, 255});
    }

    // Moody mossy cemetery mound on right
    DrawEllipse(985, 645, 470.0f, 280.0f, {58, 108, 60, 255});
    DrawEllipse(965, 668, 435.0f, 220.0f, {48, 86, 52, 255});

    // Little decorative garden flowers along bottom-left grass
    const Vector2 flw[5] = {{175.0f, 626.0f}, {296.0f, 648.0f}, {516.0f, 616.0f}, {602.0f, 640.0f}, {208.0f, 492.0f}};
    const Color flwCol[5] = {{255, 224, 68, 255}, {255, 134, 178, 255}, {255, 250, 220, 255}, {148, 220, 255, 255}, {255, 168, 68, 255}};
    for (int f = 0; f < 5; ++f) {
        DrawCircleV(flw[f], 5.5f, flwCol[f]);
        DrawCircleV(flw[f], 2.2f, {246, 162, 34, 255});
    }

    // 6) Detailed Tupi & Rara Storybook House Silhouette on Far-Left!
    // Brick Chimney + drifting cozy hearth smoke
    DrawRectangleRounded({126.0f, 128.0f, 36.0f, 76.0f}, 0.08f, 4, {164, 78, 62, 255});
    DrawRectangleRoundedLinesEx({126.0f, 128.0f, 36.0f, 76.0f}, 0.08f, 4, 2.4f, INK);
    DrawRectangleRounded({120.0f, 122.0f, 48.0f, 12.0f}, 0.25f, 4, {128, 58, 46, 255});
    DrawRectangleRoundedLinesEx({120.0f, 122.0f, 48.0f, 12.0f}, 0.25f, 4, 2.2f, INK);
    for (int sm = 0; sm < 3; ++sm) {
        float cyc = std::fmod(time * 0.45f + sm * 0.33f, 1.0f);
        DrawCircleV({144.0f + std::sin(time * 1.8f + sm) * 8.0f + cyc * 14.0f, 114.0f - cyc * 58.0f},
                    7.0f + cyc * 10.0f, ColorAlpha(WHITE, (1.0f - cyc) * 0.46f));
    }

    // Warm cream clapboard house wall with horizontal wood siding lines
    Rectangle houseWall{-18.0f, 214.0f, 212.0f, 336.0f};
    DrawRectangleRounded(houseWall, 0.06f, 6, {244, 224, 186, 255});
    for (float wy = 236.0f; wy < 540.0f; wy += 22.0f) {
        DrawLineEx({0.0f, wy}, {192.0f, wy}, 1.3f, ColorAlpha({178, 148, 108, 255}, 0.45f));
    }
    DrawRectangleRoundedLinesEx(houseWall, 0.06f, 6, 3.2f, INK);

    // Pitched red terracotta shingle roof
    Vector2 rL{-42.0f, 226.0f};
    Vector2 rR{228.0f, 226.0f};
    Vector2 rT{92.0f, 124.0f};
    DrawTri(rL, rR, rT, {218, 78, 66, 255});
    DrawTri({92.0f, 124.0f}, rR, {92.0f, 226.0f}, {182, 58, 50, 255});
    DrawLineEx(rL, rT, 4.0f, INK);
    DrawLineEx(rT, rR, 4.0f, INK);
    DrawLineEx(rL, rR, 4.0f, INK);

    // Warm glowing storybook window + flower box on upper wall
    Rectangle win{24.0f, 254.0f, 56.0f, 58.0f};
    DrawRectangleRounded(win, 0.14f, 6, {255, 226, 126, 255});
    DrawLineEx({win.x + win.width * 0.5f, win.y}, {win.x + win.width * 0.5f, win.y + win.height}, 2.6f, Palette::WOOD_DARK);
    DrawLineEx({win.x, win.y + win.height * 0.5f}, {win.x + win.width, win.y + win.height * 0.5f}, 2.6f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(win, 0.14f, 6, 3.0f, INK);
    // Window flower box
    Rectangle fBox{win.x - 5.0f, win.y + win.height - 2.0f, win.width + 10.0f, 14.0f};
    DrawRectangleRounded(fBox, 0.2f, 4, {138, 86, 48, 255});
    DrawRectangleRoundedLinesEx(fBox, 0.2f, 4, 2.0f, INK);
    DrawCircleV({fBox.x + 14.0f, fBox.y - 2.0f}, 5.0f, {255, 112, 148, 255});
    DrawCircleV({fBox.x + 32.0f, fBox.y - 3.0f}, 5.5f, {255, 224, 72, 255});
    DrawCircleV({fBox.x + 50.0f, fBox.y - 2.0f}, 5.0f, {132, 214, 92, 255});

    // Arched oak front door with brass doorknob!
    Rectangle door{96.0f, 360.0f, 66.0f, 132.0f};
    DrawRectangleRounded(door, 0.22f, 6, {136, 86, 48, 255});
    DrawLineEx({door.x + 22.0f, door.y + 8.0f}, {door.x + 22.0f, door.y + door.height - 6.0f}, 1.6f, {92, 54, 28, 255});
    DrawLineEx({door.x + 44.0f, door.y + 8.0f}, {door.x + 44.0f, door.y + door.height - 6.0f}, 1.6f, {92, 54, 28, 255});
    DrawRectangleRoundedLinesEx(door, 0.22f, 6, 3.0f, INK);
    DrawBrassRivet({door.x + 52.0f, door.y + 72.0f}, 4.5f);
}

void DrawGraniteTombstoneMonument(Rectangle monument, float time) {
    // 1) Heavy Stone Drop Shadow & Mossy Base Pedestal
    DrawRectangleRounded({monument.x + 10.0f, monument.y + 12.0f, monument.width, monument.height},
                         0.16f, 10, ColorAlpha(INK, 0.42f));

    // Sculpted Arched Granite Crown rising gracefully above monument top!
    DrawEllipse(static_cast<int>(monument.x + monument.width * 0.5f), static_cast<int>(monument.y + 36.0f),
                monument.width * 0.44f, 62.0f, INK);
    DrawEllipse(static_cast<int>(monument.x + monument.width * 0.5f), static_cast<int>(monument.y + 36.0f),
                monument.width * 0.43f, 58.0f, {124, 130, 142, 255});
    DrawEllipse(static_cast<int>(monument.x + monument.width * 0.5f), static_cast<int>(monument.y + 32.0f),
                monument.width * 0.38f, 44.0f, {146, 152, 164, 255});

    // Main Chiseled Granite Body
    DrawRectangleRounded(monument, 0.14f, 10, {122, 128, 140, 255});
    Rectangle inner{monument.x + 12.0f, monument.y + 12.0f, monument.width - 24.0f, monument.height - 24.0f};
    DrawRectangleRounded(inner, 0.12f, 10, {92, 98, 112, 255});

    // Subtle speckled granite texture dots & chiseled stone cracks!
    for (int i = 0; i < 24; ++i) {
        float sx = inner.x + 16.0f + static_cast<float>((i * 73) % static_cast<int>(inner.width - 32.0f));
        float sy = inner.y + 18.0f + static_cast<float>((i * 119) % static_cast<int>(inner.height - 36.0f));
        DrawCircleV({sx, sy}, (i % 3 == 0) ? 2.4f : 1.5f,
                    (i % 2 == 0) ? ColorAlpha({168, 174, 186, 255}, 0.28f) : ColorAlpha(INK, 0.24f));
    }
    // Chiseled cracks at stone corners
    DrawLineEx({monument.x + 4.0f, monument.y + 128.0f}, {monument.x + 28.0f, monument.y + 142.0f}, 2.4f, INK);
    DrawLineEx({monument.x + 28.0f, monument.y + 142.0f}, {monument.x + 18.0f, monument.y + 160.0f}, 1.8f, INK);
    DrawLineEx({monument.x + monument.width - 4.0f, monument.y + 236.0f},
               {monument.x + monument.width - 28.0f, monument.y + 248.0f}, 2.4f, INK);
    DrawLineEx({monument.x + monument.width - 28.0f, monument.y + 248.0f},
               {monument.x + monument.width - 20.0f, monument.y + 266.0f}, 1.8f, INK);

    DrawRectangleRoundedLinesEx(monument, 0.14f, 10, 4.0f, INK);

    // Lush Hand-Painted Trailing Moss Clumps & Hanging Vines!
    auto drawMossClump = [&](Vector2 pos, float rx, float ry) {
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), rx + 2.5f, ry + 2.5f, INK);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), rx, ry, {66, 134, 58, 255});
        DrawEllipse(static_cast<int>(pos.x - rx * 0.18f), static_cast<int>(pos.y - ry * 0.25f),
                    rx * 0.65f, ry * 0.55f, {104, 178, 72, 255});
    };
    drawMossClump({monument.x + 76.0f, monument.y + 14.0f}, 44.0f, 13.0f);
    drawMossClump({monument.x + 36.0f, monument.y + 24.0f}, 24.0f, 10.0f);
    drawMossClump({monument.x + monument.width - 82.0f, monument.y + 16.0f}, 48.0f, 14.0f);
    drawMossClump({monument.x + monument.width - 34.0f, monument.y + 32.0f}, 22.0f, 11.0f);

    // Gently swaying little hanging moss vines along upper-left & upper-right
    float sway = std::sin(time * 2.2f) * 3.0f;
    DrawLineEx({monument.x + 48.0f, monument.y + 22.0f}, {monument.x + 44.0f + sway, monument.y + 62.0f}, 3.6f, {58, 126, 54, 255});
    DrawCircleV({monument.x + 44.0f + sway, monument.y + 62.0f}, 4.5f, {92, 168, 68, 255});
    DrawLineEx({monument.x + monument.width - 44.0f, monument.y + 28.0f},
               {monument.x + monument.width - 40.0f - sway, monument.y + 74.0f}, 3.6f, {58, 126, 54, 255});
    DrawCircleV({monument.x + monument.width - 40.0f - sway, monument.y + 74.0f}, 4.5f, {92, 168, 68, 255});

    // Carved Header Title on Tombstone Crown
    UIHelper::DrawCenteredOutlinedText("MENU KEBUN ZOMBIE", static_cast<int>(monument.x + monument.width * 0.5f),
                                       static_cast<int>(monument.y + 32.0f), 28, Palette::UI_GOLD, INK, 3);
    UIHelper::DrawCenteredText("Pilih mode seperti PvZ Klasik - Co-op 2 Pemain!",
                               static_cast<int>(monument.x + monument.width * 0.5f),
                               static_cast<int>(monument.y + 68.0f), 14, {226, 232, 240, 255});
}

void DrawCarvedTombSlab(Rectangle r, int idx, const char* title, const char* sub,
                        Color accent, bool selected, float time) {
    float shiftX = selected ? -6.0f : 0.0f;
    Rectangle br{r.x + shiftX, r.y, r.width, r.height};

    // Warm golden aura glow behind selected stone slab!
    if (selected) {
        float pulse = 0.65f + 0.35f * std::sin(time * 6.0f);
        DrawRectangleRounded({br.x - 4.0f, br.y - 4.0f, br.width + 8.0f, br.height + 8.0f},
                             0.24f, 8, ColorAlpha(Palette::UI_GOLD, 0.28f * pulse));
    }

    // Chiseled granite stone slab body (authentic matte carved stone with warm ember glow when selected!)
    Color stoneOuter = selected ? Color{112, 134, 96, 255} : Color{102, 108, 120, 255};
    Color stoneInner = selected ? Color{72, 98, 66, 255}   : Color{68, 74, 86, 255};
    DrawRectangleRounded({br.x + 2.0f, br.y + 3.0f, br.width, br.height}, 0.20f, 8, ColorAlpha(INK, 0.36f));
    DrawRectangleRounded(br, 0.20f, 8, stoneOuter);
    Rectangle face{br.x + 4.0f, br.y + 5.0f, br.width - 8.0f, br.height - 9.0f};
    DrawRectangleRounded(face, 0.17f, 8, stoneInner);
    // Subtle top chiseled rim highlight (stays clean above text!)
    DrawRectangleRounded({face.x + 6.0f, face.y + 2.0f, face.width - 12.0f, 5.0f}, 0.5f, 4,
                         ColorAlpha(selected ? Palette::UI_GOLD : WHITE, selected ? 0.32f : 0.14f));
    DrawRectangleRoundedLinesEx(br, 0.20f, 8, selected ? 3.6f : 2.6f, selected ? Palette::UI_GOLD : INK);

    // Subtle carved inner stone groove line
    DrawRectangleRoundedLinesEx({br.x + 6.0f, br.y + 6.0f, br.width - 12.0f, br.height - 12.0f},
                                0.16f, 6, 1.3f, ColorAlpha(selected ? Palette::UI_GOLD : INK, 0.35f));

    // Hand-crafted medallion icon on left of slab!
    Vector2 ic{br.x + 38.0f, br.y + br.height * 0.5f};
    DrawCircleV(ic, 21.0f, INK);
    DrawCircleV(ic, 18.0f, accent);
    DrawCircleV({ic.x - 4.0f, ic.y - 5.0f}, 6.0f, ColorAlpha(WHITE, 0.35f));

    if (idx == 0) {
        // Adventure: Golden Star + "50"
        UIHelper::DrawCenteredOutlinedText("50", static_cast<int>(ic.x), static_cast<int>(ic.y - 9.0f), 17, WHITE, INK, 2);
    } else if (idx == 1) {
        // Survival: Shield Crest + "11"
        UIHelper::DrawCenteredOutlinedText("11", static_cast<int>(ic.x), static_cast<int>(ic.y - 9.0f), 17, WHITE, INK, 2);
    } else if (idx == 2) {
        // Level Map: Mini Compass Diamond
        DrawTri({ic.x, ic.y - 11.0f}, {ic.x - 6.0f, ic.y}, {ic.x + 6.0f, ic.y}, Palette::UI_GOLD);
        DrawTri({ic.x, ic.y + 11.0f}, {ic.x + 6.0f, ic.y}, {ic.x - 6.0f, ic.y}, WHITE);
        DrawCircleV(ic, 2.5f, INK);
    } else {
        // Almanac: Mini Open Leather Book Icon
        DrawRectangleRounded({ic.x - 10.0f, ic.y - 8.0f, 20.0f, 16.0f}, 0.2f, 4, {246, 236, 206, 255});
        DrawRectangleRoundedLinesEx({ic.x - 10.0f, ic.y - 8.0f, 20.0f, 16.0f}, 0.2f, 4, 1.8f, INK);
        DrawLineEx({ic.x, ic.y - 8.0f}, {ic.x, ic.y + 8.0f}, 1.8f, {164, 48, 48, 255});
    }

    int titleSize = (idx == 0) ? 24 : 20;
    UIHelper::DrawOutlinedText(title, static_cast<int>(br.x + 70.0f),
                               static_cast<int>(br.y + (idx == 0 ? 22.0f : 14.0f)),
                               titleSize, selected ? Palette::UI_GOLD : WHITE, INK, 2);
    UIHelper::DrawTextSmooth(sub, static_cast<int>(br.x + 70.0f),
                             static_cast<int>(br.y + (idx == 0 ? 58.0f : 46.0f)), 13,
                             selected ? Color{236, 255, 224, 255} : Color{216, 224, 236, 255});
}

// ============================================================================
// OPEN LEATHER-BOUND GARDEN ALMANAC BOOK + RED RIBBON + POLAROID FRAME
// ============================================================================
void DrawAlmanacLeatherBook(Rectangle book, float spineX, float time) {
    // 1) Heavy Book Drop Shadow on Wooden Gardener's Workbench
    DrawRectangleRounded({book.x + 8.0f, book.y + 10.0f, book.width, book.height}, 0.04f, 8, ColorAlpha(INK, 0.48f));

    // 2) Thick Stitched Dark-Brown Leather Book Cover
    DrawRectangleRounded(book, 0.04f, 8, {92, 52, 28, 255});
    DrawRectangleRoundedLinesEx(book, 0.04f, 8, 3.6f, INK);
    // Dashed leather stitching inner trim
    DrawRectangleRoundedLinesEx({book.x + 6.0f, book.y + 6.0f, book.width - 12.0f, book.height - 12.0f},
                                0.03f, 8, 1.4f, ColorAlpha({216, 174, 114, 255}, 0.45f));

    // Ornate Brass Book Corner Protectors!
    float cs = 22.0f;
    DrawTri({book.x + 2.0f, book.y + 2.0f}, {book.x + cs, book.y + 2.0f}, {book.x + 2.0f, book.y + cs}, BRASS);
    DrawTri({book.x + book.width - 2.0f, book.y + 2.0f}, {book.x + book.width - cs, book.y + 2.0f},
            {book.x + book.width - 2.0f, book.y + cs}, BRASS);
    DrawTri({book.x + 2.0f, book.y + book.height - 2.0f}, {book.x + cs, book.y + book.height - 2.0f},
            {book.x + 2.0f, book.y + book.height - cs}, BRASS);
    DrawTri({book.x + book.width - 2.0f, book.y + book.height - 2.0f}, {book.x + book.width - cs, book.y + book.height - 2.0f},
            {book.x + book.width - 2.0f, book.y + book.height - cs}, BRASS);

    // 3) Stacked Cream Parchment Page Block Edge (3D paper thickness!)
    Rectangle pageStack{book.x + 14.0f, book.y + 12.0f, book.width - 28.0f, book.height - 22.0f};
    DrawRectangleRounded({pageStack.x, pageStack.y + 5.0f, pageStack.width, pageStack.height}, 0.025f, 6, {206, 192, 158, 255});
    DrawRectangleRounded(pageStack, 0.025f, 6, {246, 236, 208, 255});
    DrawRectangleRoundedLinesEx(pageStack, 0.025f, 6, 2.0f, {136, 108, 72, 255});

    // Subtle ruled notebook lines on right showcase page!
    for (float ly = pageStack.y + 266.0f; ly < pageStack.y + pageStack.height - 24.0f; ly += 28.0f) {
        DrawLineEx({spineX + 26.0f, ly}, {pageStack.x + pageStack.width - 24.0f, ly},
                   1.1f, ColorAlpha({164, 146, 114, 255}, 0.35f));
    }

    // 4) Central Stitched Book Spine Gutter Shadow
    DrawRectangleGradientH(static_cast<int>(spineX - 24.0f), static_cast<int>(pageStack.y), 24, static_cast<int>(pageStack.height),
                           ColorAlpha({98, 74, 44, 255}, 0.0f), ColorAlpha({98, 74, 44, 255}, 0.36f));
    DrawRectangleGradientH(static_cast<int>(spineX), static_cast<int>(pageStack.y), 24, static_cast<int>(pageStack.height),
                           ColorAlpha({98, 74, 44, 255}, 0.38f), ColorAlpha({98, 74, 44, 255}, 0.0f));
    DrawLineEx({spineX, pageStack.y}, {spineX, pageStack.y + pageStack.height}, 2.2f, {104, 72, 42, 255});

    // 5) Iconic Red Silk Bookmark Ribbon draping from top of spine!
    float sway = std::sin(time * 2.4f) * 2.2f;
    Vector2 ribTL{spineX - 7.0f, book.y - 6.0f};
    Vector2 ribTR{spineX + 7.0f, book.y - 6.0f};
    Vector2 ribBL{spineX - 7.0f + sway, book.y + 42.0f};
    Vector2 ribBR{spineX + 7.0f + sway, book.y + 42.0f};
    Vector2 ribNotch{spineX + sway, book.y + 32.0f};
    // Ribbon shadow + crimson silk fill
    DrawTri(ribTL, ribTR, ribBL, {196, 36, 44, 255});
    DrawTri(ribTR, ribBR, ribNotch, {196, 36, 44, 255});
    DrawTri(ribTL, ribNotch, ribBL, {164, 26, 34, 255});
    DrawLineEx(ribTL, ribBL, 1.6f, INK);
    DrawLineEx(ribTR, ribBR, 1.6f, INK);
    DrawLineEx(ribBL, ribNotch, 1.6f, INK);
    DrawLineEx(ribNotch, ribBR, 1.6f, INK);
}

void DrawPolaroidFrame(Rectangle stageBox, zombie::LawnBiome biome, float time) {
    // Polaroid snapshot outer white cardboard border + soft drop shadow!
    Rectangle polaroid{stageBox.x - 10.0f, stageBox.y - 10.0f, stageBox.width + 20.0f, stageBox.height + 28.0f};
    DrawRectangleRounded({polaroid.x + 4.0f, polaroid.y + 5.0f, polaroid.width, polaroid.height},
                         0.03f, 4, ColorAlpha(INK, 0.25f));
    DrawRectangleRounded(polaroid, 0.03f, 4, {254, 252, 246, 255});
    DrawRectangleRoundedLinesEx(polaroid, 0.03f, 4, 1.8f, {168, 152, 128, 255});

    // Rich Garden Biome Photo inside Polaroid!
    ZombieEnvArt::DrawBiomeThumb(biome, stageBox, time);

    // Translucent Cream Masking-Tape Strips taping top-left & top-right corners to the parchment!
    Color tape = ColorAlpha({236, 224, 178, 255}, 0.82f);
    DrawLineEx({polaroid.x - 6.0f, polaroid.y + 14.0f}, {polaroid.x + 28.0f, polaroid.y - 6.0f}, 11.0f, tape);
    DrawLineEx({polaroid.x + polaroid.width - 28.0f, polaroid.y - 6.0f},
               {polaroid.x + polaroid.width + 6.0f, polaroid.y + 14.0f}, 11.0f, tape);
}

} // namespace ZombieUiArt

} // namespace trp
