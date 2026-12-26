#include "graphics/ZombieEnvArt.hpp"

#include "core/Constants.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace trp {

using namespace zombie;

namespace {

// Deterministic hash [0..1] for organic storybook scatter without per-frame jitter
float Hash01(int a, int b, int c = 0) {
    uint32_t h = static_cast<uint32_t>(a) * 374761393u +
                 static_cast<uint32_t>(b) * 668265263u +
                 static_cast<uint32_t>(c) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

Color MixCol(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

// ============================================================================
// LEFT SIDE: STORYBOOK HOUSE FACADE, WINDOWS, DOOR & TIMBER PORCH (OR ROOF RIDGE)
// ============================================================================
void DrawRoofLeftRidgeAndChimney(bool isNightStorm, float topY, float botY, float time) {
    // Deep warm timber eaves & terracotta ridge cap on left edge of Roof biome (moonlit slate on Boss 5-10 Night!)
    Color baseL = isNightStorm ? Color{48, 38, 62, 255}  : Color{118, 54, 42, 255};
    Color baseR = isNightStorm ? Color{68, 52, 78, 255}  : Color{162, 78, 54, 255};
    Color shinC = isNightStorm ? Color{86, 62, 86, 255}  : Color{184, 82, 54, 255};
    Color shinH = isNightStorm ? Color{154, 174, 224, 255} : Color{255, 186, 128, 255};
    Color deckL = isNightStorm ? Color{78, 64, 72, 255}  : Color{164, 102, 66, 255};
    Color deckR = isNightStorm ? Color{62, 50, 62, 255}  : Color{138, 82, 52, 255};

    DrawRectangleGradientH(0, static_cast<int>(topY), static_cast<int>(LAWN_LEFT), static_cast<int>(botY - topY),
                           baseL, baseR);

    // Sloped terracotta ridge tiles running vertically down the roof crest (x = 0..108)
    for (float y = topY - 4.0f; y < botY + 8.0f; y += 28.0f) {
        Rectangle shingle{8.0f, y, 92.0f, 24.0f};
        DrawRectangleRounded(shingle, 0.42f, 6, shinC);
        DrawRectangleRounded({shingle.x + 4.0f, shingle.y + 3.0f, shingle.width - 14.0f, 7.0f}, 0.5f, 4,
                             ColorAlpha(shinH, isNightStorm ? 0.24f : 0.42f));
        DrawRectangleRoundedLinesEx(shingle, 0.42f, 6, 1.8f, {52, 28, 36, 220});
    }

    // Thick roof ridge spine molding along x = 104
    DrawRectangle(98, static_cast<int>(topY), 16, static_cast<int>(botY - topY), isNightStorm ? Color{62, 46, 68, 255} : Color{136, 58, 42, 255});
    DrawLineEx({98.0f, topY}, {98.0f, botY}, 2.4f, Palette::INK);
    DrawLineEx({114.0f, topY}, {114.0f, botY}, 2.4f, Palette::INK);

    // Timber walkway strip where Roof Cleaners park (x = 114..204)
    DrawRectangleGradientH(114, static_cast<int>(topY), static_cast<int>(LAWN_LEFT - 114.0f),
                           static_cast<int>(botY - topY), deckL, deckR);
    for (float y = topY + 12.0f; y < botY; y += 24.0f) {
        DrawLineEx({115.0f, y}, {LAWN_LEFT, y}, 1.5f, ColorAlpha({44, 24, 24, 255}, 0.40f));
        DrawCircleV({124.0f, y - 10.0f}, 1.6f, ColorAlpha({44, 24, 20, 255}, 0.45f));
        DrawCircleV({194.0f, y - 10.0f}, 1.6f, ColorAlpha({44, 24, 20, 255}, 0.45f));
    }
    // Roof ridge drop shadow onto column 0
    DrawRectangleGradientH(static_cast<int>(LAWN_LEFT), static_cast<int>(topY), 18, static_cast<int>(botY - topY),
                           ColorAlpha(Palette::INK, 0.32f), ColorAlpha(Palette::INK, 0.0f));

    // Cozy Red-Brick Chimney (Upper-Left, Row 0..1)
    Rectangle chim{16.0f, topY + 34.0f, 76.0f, 92.0f};
    DrawRectangleRounded({chim.x + 6.0f, chim.y + 8.0f, chim.width, chim.height}, 0.14f, 6, ColorAlpha(Palette::INK, 0.38f));
    DrawRectangleRounded(chim, 0.12f, 6, isNightStorm ? Color{94, 54, 62, 255} : Color{168, 68, 54, 255});
    // Brick mortar courses
    Color mortarC = isNightStorm ? Color{56, 34, 44, 210} : Color{118, 48, 38, 200};
    for (int br = 0; br < 5; ++br) {
        float by = chim.y + 16.0f + br * 16.0f;
        DrawLineEx({chim.x + 3.0f, by}, {chim.x + chim.width - 3.0f, by}, 1.4f, mortarC);
        float off = (br % 2 == 0) ? 24.0f : 38.0f;
        DrawLineEx({chim.x + off, by - 16.0f}, {chim.x + off, by}, 1.4f, mortarC);
        if (br % 2 == 0) {
            DrawLineEx({chim.x + 54.0f, by - 16.0f}, {chim.x + 54.0f, by}, 1.4f, mortarC);
        }
    }
    DrawRectangleRoundedLinesEx(chim, 0.12f, 6, 2.6f, Palette::INK);
    // Chimney stone lip + dark flue opening
    Rectangle lip{chim.x - 5.0f, chim.y - 6.0f, chim.width + 10.0f, 18.0f};
    DrawRectangleRounded(lip, 0.35f, 6, isNightStorm ? Color{134, 138, 156, 255} : Color{206, 186, 162, 255});
    DrawRectangleRoundedLinesEx(lip, 0.35f, 6, 2.2f, Palette::INK);
    DrawEllipse(static_cast<int>(chim.x + chim.width * 0.5f), static_cast<int>(chim.y + 3.0f), 22.0f, 6.0f, {30, 26, 36, 255});

    // Soft drifting chimney smoke puffs
    for (int i = 0; i < 4; ++i) {
        float phase = std::fmod(time * 0.45f + i * 0.25f, 1.0f);
        float sx = chim.x + chim.width * 0.5f + std::sin(time * 1.4f + i * 2.1f) * (8.0f + phase * 12.0f) + phase * 18.0f;
        float sy = chim.y - 6.0f - phase * 48.0f;
        float sr = 9.0f + phase * 16.0f;
        DrawCircleV({sx, sy}, sr, ColorAlpha(isNightStorm ? Color{176, 188, 214, 255} : Color{255, 240, 224, 255}, (1.0f - phase) * 0.36f));
    }

    // Glowing Attic Dormer Window (Center-Left, Row 2)
    Rectangle dormer{20.0f, LAWN_TOP + 2.0f * CELL_H + 8.0f, 70.0f, 84.0f};
    if (isNightStorm) {
        DrawCircleGradient(static_cast<int>(dormer.x + 56.0f), static_cast<int>(dormer.y + 42.0f), 74.0f,
                           ColorAlpha({255, 218, 118, 255}, 0.28f), ColorAlpha({255, 218, 118, 255}, 0.0f));
    }
    DrawRectangleRounded({dormer.x + 5.0f, dormer.y + 6.0f, dormer.width, dormer.height}, 0.20f, 6, ColorAlpha(Palette::INK, 0.32f));
    DrawRectangleRounded(dormer, 0.18f, 6, isNightStorm ? Color{72, 54, 68, 255} : Color{126, 74, 48, 255});
    DrawRectangleRoundedLinesEx(dormer, 0.18f, 6, 2.6f, Palette::INK);
    Rectangle glass{dormer.x + 10.0f, dormer.y + 12.0f, dormer.width - 20.0f, dormer.height - 24.0f};
    DrawRectangleGradientV(static_cast<int>(glass.x), static_cast<int>(glass.y), static_cast<int>(glass.width),
                           static_cast<int>(glass.height), {255, 226, 134, 255}, {246, 152, 68, 255});
    DrawLineEx({glass.x + glass.width * 0.5f, glass.y}, {glass.x + glass.width * 0.5f, glass.y + glass.height}, 3.0f, {108, 60, 38, 255});
    DrawLineEx({glass.x, glass.y + glass.height * 0.5f}, {glass.x + glass.width, glass.y + glass.height * 0.5f}, 3.0f, {108, 60, 38, 255});
    DrawRectangleRoundedLinesEx(glass, 0.12f, 4, 2.0f, Palette::INK);
}

void DrawStorybookHouseAndPorch(bool isNight, float topY, float botY, float time) {
    // 1. Timber Wooden Porch Deck (x = 112..204)
    Color deckA = isNight ? Color{96, 82, 74, 255} : Color{198, 154, 102, 255};
    Color deckB = isNight ? Color{74, 64, 62, 255} : Color{168, 124, 78, 255};
    DrawRectangleGradientH(110, static_cast<int>(topY), static_cast<int>(LAWN_LEFT - 110.0f),
                           static_cast<int>(botY - topY), deckA, deckB);

    // Individual horizontal timber deck planks with woodgrain & nails
    int plankIdx = 0;
    for (float y = topY; y < botY; y += 22.0f, ++plankIdx) {
        Color tint = (plankIdx % 2 == 0) ? ColorAlpha(WHITE, isNight ? 0.04f : 0.08f)
                                         : ColorAlpha(Palette::WOOD_DARK, isNight ? 0.14f : 0.10f);
        DrawRectangle(112, static_cast<int>(y), static_cast<int>(LAWN_LEFT - 112.0f), 21, tint);
        // Subtle horizontal grain streak
        float gx = 122.0f + Hash01(plankIdx, 1) * 30.0f;
        DrawLineEx({gx, y + 8.0f}, {gx + 34.0f, y + 8.0f}, 1.2f, ColorAlpha(Palette::WOOD_DARK, 0.18f));
        // Seam between planks
        DrawLineEx({112.0f, y + 21.5f}, {LAWN_LEFT, y + 21.5f}, 1.5f, ColorAlpha(Palette::INK, 0.28f));
        // Brass/iron deck nails near outer edge
        DrawCircleV({120.0f, y + 11.0f}, 1.5f, ColorAlpha(Palette::INK, 0.35f));
        DrawCircleV({LAWN_LEFT - 8.0f, y + 11.0f}, 1.5f, ColorAlpha(Palette::INK, 0.35f));
    }

    // Crisp stone/timber porch step molding bordering the grass (x = LAWN_LEFT-5..LAWN_LEFT+2)
    DrawRectangle(static_cast<int>(LAWN_LEFT - 6.0f), static_cast<int>(topY), 7, static_cast<int>(botY - topY),
                  isNight ? Color{118, 114, 118, 255} : Color{226, 206, 174, 255});
    DrawLineEx({LAWN_LEFT - 6.0f, topY}, {LAWN_LEFT - 6.0f, botY}, 1.6f, ColorAlpha(Palette::INK, 0.45f));
    DrawLineEx({LAWN_LEFT + 1.0f, topY}, {LAWN_LEFT + 1.0f, botY}, 2.4f, Palette::INK);
    // Soft ambient shadow cast by porch onto column 0
    DrawRectangleGradientH(static_cast<int>(LAWN_LEFT + 1.0f), static_cast<int>(topY), 16, static_cast<int>(botY - topY),
                           ColorAlpha(Palette::INK, 0.24f), ColorAlpha(Palette::INK, 0.0f));

    // 2. Storybook Clapboard House Wall (x = 56..114)
    Color wallTop = isNight ? Color{128, 134, 152, 255} : Color{248, 232, 198, 255};
    Color wallBot = isNight ? Color{102, 108, 128, 255} : Color{226, 204, 166, 255};
    DrawRectangleGradientH(56, static_cast<int>(topY), 58, static_cast<int>(botY - topY), wallBot, wallTop);
    for (float y = topY + 14.0f; y < botY; y += 16.0f) {
        DrawLineEx({58.0f, y}, {112.0f, y}, 1.2f, ColorAlpha(Palette::WOOD_DARK, isNight ? 0.24f : 0.16f));
    }
    // Baseboard shadow cast onto porch
    DrawRectangleGradientH(114, static_cast<int>(topY), 18, static_cast<int>(botY - topY),
                           ColorAlpha(Palette::INK, 0.28f), ColorAlpha(Palette::INK, 0.0f));
    DrawLineEx({113.0f, topY}, {113.0f, botY}, 3.2f, Palette::INK);

    // 3. Two Cozy Storybook Windows with Flower Boxes (Upper Row 0-1 & Lower Row 3-4)
    auto drawWindow = [&](float wy) {
        Rectangle win{68.0f, wy, 36.0f, 68.0f};
        // Warm glow spilling on porch at Night/Fog
        if (isNight) {
            DrawCircleGradient(static_cast<int>(win.x + 48.0f), static_cast<int>(win.y + 34.0f), 64.0f,
                               ColorAlpha({255, 214, 112, 255}, 0.26f), ColorAlpha({255, 214, 112, 255}, 0.0f));
        }
        // Wooden shutters top/bottom trim
        DrawRectangleRounded({win.x - 4.0f, win.y - 4.0f, win.width + 8.0f, win.height + 8.0f}, 0.18f, 4,
                             isNight ? Color{68, 92, 116, 255} : Color{114, 174, 198, 255});
        DrawRectangleRoundedLinesEx({win.x - 4.0f, win.y - 4.0f, win.width + 8.0f, win.height + 8.0f}, 0.18f, 4, 2.0f, Palette::INK);
        // Glass pane
        Color gTop = isNight ? Color{255, 224, 118, 255} : Color{158, 224, 252, 255};
        Color gBot = isNight ? Color{242, 158, 62, 255} : Color{102, 182, 228, 255};
        DrawRectangleGradientV(static_cast<int>(win.x), static_cast<int>(win.y), static_cast<int>(win.width),
                               static_cast<int>(win.height), gTop, gBot);
        // Diagonal glass reflection shine
        DrawLineEx({win.x + 5.0f, win.y + 14.0f}, {win.x + 15.0f, win.y + 5.0f}, 2.4f, ColorAlpha(WHITE, 0.55f));
        DrawLineEx({win.x + 16.0f, win.y + 48.0f}, {win.x + 28.0f, win.y + 36.0f}, 2.0f, ColorAlpha(WHITE, 0.42f));
        // Mullions
        DrawLineEx({win.x + win.width * 0.5f, win.y}, {win.x + win.width * 0.5f, win.y + win.height}, 2.6f, {244, 238, 226, 255});
        DrawLineEx({win.x, win.y + win.height * 0.5f}, {win.x + win.width, win.y + win.height * 0.5f}, 2.6f, {244, 238, 226, 255});
        DrawRectangleLinesEx(win, 2.0f, Palette::INK);

        // Cute window flower box mounted on porch side
        Rectangle fbox{win.x + win.width - 2.0f, win.y + 8.0f, 12.0f, win.height - 16.0f};
        DrawRectangleRounded(fbox, 0.30f, 4, isNight ? Color{102, 68, 48, 255} : Color{174, 108, 66, 255});
        DrawRectangleRoundedLinesEx(fbox, 0.30f, 4, 1.6f, Palette::INK);
        for (int f = 0; f < 3; ++f) {
            float fy = fbox.y + 10.0f + f * 16.0f;
            DrawCircleV({fbox.x + 8.0f, fy}, 5.5f, isNight ? Color{48, 114, 66, 255} : Color{76, 184, 72, 255});
            Color pet = (f == 1) ? Color{255, 212, 74, 255} : Color{248, 116, 148, 255};
            if (isNight) pet = MixCol(pet, {96, 112, 168, 255}, 0.35f);
            DrawCircleV({fbox.x + 10.0f, fy}, 3.2f, pet);
        }
    };
    drawWindow(LAWN_TOP + 34.0f);
    drawWindow(LAWN_BOTTOM - 102.0f);

    // 4. Front Oak Door (Center Row 2) + Porch Light + Welcome Mat
    Rectangle door{64.0f, LAWN_TOP + 2.0f * CELL_H + 10.0f, 48.0f, 82.0f};
    // Cozy woven doormat right in front of the door on the porch
    Rectangle mat{116.0f, door.y + 14.0f, 24.0f, 54.0f};
    DrawRectangleRounded(mat, 0.18f, 4, isNight ? Color{118, 92, 68, 255} : Color{206, 158, 98, 255});
    DrawRectangleRoundedLinesEx(mat, 0.18f, 4, 1.8f, {118, 72, 42, 255});
    DrawLineEx({mat.x + 6.0f, mat.y + 8.0f}, {mat.x + 6.0f, mat.y + mat.height - 8.0f}, 1.4f, ColorAlpha(Palette::WOOD_DARK, 0.45f));
    DrawLineEx({mat.x + 18.0f, mat.y + 8.0f}, {mat.x + 18.0f, mat.y + mat.height - 8.0f}, 1.4f, ColorAlpha(Palette::WOOD_DARK, 0.45f));

    // Door frame + paneled oak door
    DrawRectangleRounded({door.x - 3.0f, door.y - 4.0f, door.width + 6.0f, door.height + 8.0f}, 0.16f, 6,
                         isNight ? Color{154, 156, 164, 255} : Color{250, 244, 232, 255});
    DrawRectangleRounded(door, 0.14f, 6, isNight ? Color{106, 68, 46, 255} : Color{168, 102, 54, 255});
    // Recessed panels
    DrawRectangleRounded({door.x + 8.0f, door.y + 9.0f, 30.0f, 28.0f}, 0.18f, 4,
                         isNight ? Color{86, 54, 36, 255} : Color{144, 84, 44, 255});
    DrawRectangleRounded({door.x + 8.0f, door.y + 44.0f, 30.0f, 28.0f}, 0.18f, 4,
                         isNight ? Color{86, 54, 36, 255} : Color{144, 84, 44, 255});
    DrawRectangleRoundedLinesEx(door, 0.14f, 6, 2.5f, Palette::INK);
    // Brass doorknob
    DrawCircleV({door.x + door.width - 9.0f, door.y + door.height * 0.5f}, 4.5f, Palette::INK);
    DrawCircleV({door.x + door.width - 9.0f, door.y + door.height * 0.5f}, 3.0f, Palette::UI_GOLD);

    // Warm Porch Lamp Sconce above door (flickers warmly at Night)
    Vector2 lampPos{114.0f, door.y - 12.0f};
    if (isNight) {
        float fl = 0.88f + 0.12f * std::sin(time * 5.0f);
        DrawCircleGradient(static_cast<int>(lampPos.x + 12.0f), static_cast<int>(lampPos.y), 54.0f * fl,
                           ColorAlpha({255, 224, 126, 255}, 0.34f), ColorAlpha({255, 224, 126, 255}, 0.0f));
    }
    DrawCircleV(lampPos, 6.5f, Palette::INK);
    DrawCircleV(lampPos, 4.6f, isNight ? Color{255, 232, 134, 255} : Color{236, 228, 206, 255});

    // 5. Shingled Storybook Roof Eaves Overhang (x = 0..60)
    Color roofBase = isNight ? Color{112, 54, 68, 255} : Color{216, 78, 66, 255};
    Color roofHi   = isNight ? Color{142, 74, 92, 255} : Color{246, 114, 94, 255};
    Color roofDark = isNight ? Color{76, 36, 48, 255} : Color{158, 48, 42, 255};
    DrawRectangleGradientH(0, static_cast<int>(topY), 58, static_cast<int>(botY - topY), roofDark, roofBase);

    // Overlapping scalloped shingle courses
    for (float y = topY; y < botY; y += 26.0f) {
        DrawRectangleRounded({-6.0f, y, 56.0f, 23.0f}, 0.40f, 4, roofBase);
        DrawRectangleRounded({4.0f, y + 3.0f, 38.0f, 6.0f}, 0.5f, 4, ColorAlpha(roofHi, 0.55f));
        DrawLineEx({0.0f, y + 23.0f}, {54.0f, y + 23.0f}, 1.6f, ColorAlpha(Palette::INK, 0.36f));
    }
    // Rain gutter edge along x = 56
    DrawRectangle(52, static_cast<int>(topY), 8, static_cast<int>(botY - topY),
                  isNight ? Color{148, 158, 174, 255} : Color{242, 236, 222, 255});
    DrawLineEx({52.0f, topY}, {52.0f, botY}, 2.0f, Palette::INK);
    DrawLineEx({60.0f, topY}, {60.0f, botY}, 2.8f, Palette::INK);
    // Drop shadow from roof overhang onto house wall
    DrawRectangleGradientH(60, static_cast<int>(topY), 10, static_cast<int>(botY - topY),
                           ColorAlpha(Palette::INK, 0.24f), ColorAlpha(Palette::INK, 0.0f));
}

// ============================================================================
// RIGHT SIDE: SIDEWALK, ASPHALT STREET & LAMP (OR SUNSET VISTA FOR ROOF)
// ============================================================================
void DrawRightEdgeWorld(LawnBiome biome, bool isNight, float topY, float botY, float time) {
    bool isRoof  = (biome == LawnBiome::Roof);
    float rx = LAWN_RIGHT;
    float rw = SCREEN_WIDTH - rx;
    float h  = botY - topY;

    if (isRoof) {
        if (isNight) {
            // Classic PvZ 5-10 Dr. Zomboss Stormy Night Roof Sky!
            DrawRectangleGradientV(static_cast<int>(rx), static_cast<int>(topY), static_cast<int>(rw), static_cast<int>(h),
                                   {14, 18, 42, 255}, {44, 48, 86, 255});
            // Silver crescent moon & starry night specks
            Vector2 moonP{rx + rw * 0.68f, topY + h * 0.24f};
            DrawCircleGradient(static_cast<int>(moonP.x), static_cast<int>(moonP.y), 68.0f,
                               ColorAlpha({186, 212, 255, 255}, 0.28f), ColorAlpha({186, 212, 255, 255}, 0.0f));
            DrawCircleV(moonP, 22.0f, {236, 242, 255, 255});
            DrawCircleV({moonP.x + 8.0f, moonP.y - 4.0f}, 19.0f, {20, 26, 54, 255});
            for (int st = 0; st < 14; ++st) {
                float sx = rx + 14.0f + Hash01(st, 31) * (rw - 24.0f);
                float sy = topY + 14.0f + Hash01(st, 41) * (h * 0.62f);
                float tw = 0.45f + 0.55f * std::fabs(std::sin(time * 2.5f + st));
                DrawCircleV({sx, sy}, 1.5f, ColorAlpha(WHITE, tw));
            }
            // Brooding storm clouds drifting across the night sky
            for (int c = 0; c < 3; ++c) {
                float cy = topY + 70.0f + c * 116.0f;
                float cx = rx + 24.0f + std::fmod(time * (7.5f + c * 2.0f) + c * 46.0f, rw + 36.0f) - 18.0f;
                DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 40.0f, 12.0f, ColorAlpha({56, 64, 98, 255}, 0.68f));
                DrawEllipse(static_cast<int>(cx + 12.0f), static_cast<int>(cy - 5.0f), 26.0f, 9.0f, ColorAlpha({84, 96, 134, 255}, 0.52f));
            }
            // Subtle periodic distant storm lightning glow
            float flashWave = std::sin(time * 0.9f) * std::sin(time * 3.7f);
            if (flashWave > 0.92f) {
                DrawRectangle(static_cast<int>(rx), static_cast<int>(topY), static_cast<int>(rw), static_cast<int>(h),
                              ColorAlpha({216, 232, 255, 255}, 0.25f));
            }
            // Distant dark neighborhood hills & glowing house windows in the night!
            Color hillFar{28, 30, 56, 230};
            Color hillNear{18, 20, 40, 248};
            DrawEllipse(static_cast<int>(rx + rw * 0.35f), static_cast<int>(botY - 12.0f), 96.0f, 68.0f, hillFar);
            DrawEllipse(static_cast<int>(rx + rw * 0.85f), static_cast<int>(botY - 4.0f), 88.0f, 76.0f, hillFar);
            Rectangle distHouse{rx + 34.0f, botY - 82.0f, 52.0f, 48.0f};
            DrawRectangleRec(distHouse, hillNear);
            DrawTriangle({distHouse.x - 8.0f, distHouse.y}, {distHouse.x + distHouse.width + 8.0f, distHouse.y},
                         {distHouse.x + distHouse.width * 0.5f, distHouse.y - 26.0f}, hillNear);
            DrawRectangle(static_cast<int>(distHouse.x + 12.0f), static_cast<int>(distHouse.y + 12.0f), 9, 10, {255, 226, 118, 240});
            DrawRectangle(static_cast<int>(distHouse.x + 31.0f), static_cast<int>(distHouse.y + 12.0f), 9, 10, {255, 226, 118, 240});
            DrawEllipse(static_cast<int>(rx + rw * 0.55f), static_cast<int>(botY + 8.0f), 110.0f, 44.0f, hillNear);

            DrawRectangle(static_cast<int>(rx), static_cast<int>(topY), 10, static_cast<int>(h), {64, 48, 72, 255});
            DrawLineEx({rx, topY}, {rx, botY}, 2.4f, Palette::INK);
            DrawLineEx({rx + 10.0f, topY}, {rx + 10.0f, botY}, 2.2f, Palette::INK);
            return;
        }

        // Dramatic Sunset Sky & Distant Storybook Neighborhood Silhouettes (Normal Roof 5-1..5-9)!
        DrawRectangleGradientV(static_cast<int>(rx), static_cast<int>(topY), static_cast<int>(rw), static_cast<int>(h),
                               {104, 62, 126, 255}, {248, 156, 86, 255});
        Vector2 sunP{rx + rw * 0.68f, topY + h * 0.34f};
        DrawCircleGradient(static_cast<int>(sunP.x), static_cast<int>(sunP.y), 76.0f,
                           ColorAlpha({255, 224, 128, 255}, 0.58f), ColorAlpha({255, 168, 78, 255}, 0.0f));
        DrawCircleV(sunP, 26.0f, {255, 240, 174, 255});

        for (int c = 0; c < 3; ++c) {
            float cy = topY + 62.0f + c * 116.0f;
            float cx = rx + 24.0f + std::fmod(time * (5.0f + c * 1.5f) + c * 46.0f, rw + 36.0f) - 18.0f;
            DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), 36.0f, 10.0f, ColorAlpha({255, 214, 178, 255}, 0.44f));
            DrawEllipse(static_cast<int>(cx + 12.0f), static_cast<int>(cy - 5.0f), 22.0f, 8.0f, ColorAlpha({255, 236, 206, 255}, 0.42f));
        }

        Color hillFar{98, 56, 102, 200};
        Color hillNear{66, 38, 76, 235};
        DrawEllipse(static_cast<int>(rx + rw * 0.35f), static_cast<int>(botY - 12.0f), 96.0f, 68.0f, hillFar);
        DrawEllipse(static_cast<int>(rx + rw * 0.85f), static_cast<int>(botY - 4.0f), 88.0f, 76.0f, hillFar);
        Rectangle distHouse{rx + 34.0f, botY - 82.0f, 52.0f, 48.0f};
        DrawRectangleRec(distHouse, hillNear);
        DrawTriangle({distHouse.x - 8.0f, distHouse.y}, {distHouse.x + distHouse.width + 8.0f, distHouse.y},
                     {distHouse.x + distHouse.width * 0.5f, distHouse.y - 26.0f}, hillNear);
        DrawRectangle(static_cast<int>(distHouse.x + 12.0f), static_cast<int>(distHouse.y + 12.0f), 9, 10, {255, 218, 118, 220});
        DrawRectangle(static_cast<int>(distHouse.x + 31.0f), static_cast<int>(distHouse.y + 12.0f), 9, 10, {255, 218, 118, 220});
        DrawEllipse(static_cast<int>(rx + rw * 0.55f), static_cast<int>(botY + 8.0f), 110.0f, 44.0f, hillNear);

        DrawRectangle(static_cast<int>(rx), static_cast<int>(topY), 10, static_cast<int>(h), {148, 66, 46, 255});
        DrawLineEx({rx, topY}, {rx, botY}, 2.4f, Palette::INK);
        DrawLineEx({rx + 10.0f, topY}, {rx + 10.0f, botY}, 2.2f, Palette::INK);
        return;
    }

    // 1. Stone Flagstone Sidewalk (x = LAWN_RIGHT .. LAWN_RIGHT + 56)
    float swW = 56.0f;
    Color walkA = isNight ? Color{96, 104, 122, 255} : Color{212, 206, 192, 255};
    Color walkB = isNight ? Color{82, 90, 108, 255} : Color{188, 182, 168, 255};
    DrawRectangleGradientH(static_cast<int>(rx), static_cast<int>(topY), static_cast<int>(swW), static_cast<int>(h), walkA, walkB);

    int slabIdx = 0;
    for (float y = topY; y < botY; y += 52.0f, ++slabIdx) {
        DrawLineEx({rx, y}, {rx + swW, y}, 2.0f, ColorAlpha(Palette::INK, 0.28f));
        DrawLineEx({rx + 2.0f, y + 2.0f}, {rx + swW - 2.0f, y + 2.0f}, 1.2f, ColorAlpha(WHITE, isNight ? 0.08f : 0.30f));
        if (slabIdx % 3 == 1) {
            DrawLineEx({rx + 12.0f, y + 18.0f}, {rx + 26.0f, y + 28.0f}, 1.3f, ColorAlpha(Palette::INK, 0.22f));
            DrawLineEx({rx + 26.0f, y + 28.0f}, {rx + 22.0f, y + 40.0f}, 1.2f, ColorAlpha(Palette::INK, 0.20f));
        }
        if (slabIdx % 2 == 0) {
            Color wc = isNight ? Color{46, 98, 68, 255} : Color{92, 178, 66, 255};
            DrawLineEx({rx + 3.0f, y + 10.0f}, {rx + 8.0f, y + 5.0f}, 1.8f, wc);
            DrawLineEx({rx + 3.0f, y + 10.0f}, {rx + 9.0f, y + 12.0f}, 1.6f, wc);
        }
    }

    float curbX = rx + swW;
    DrawRectangle(static_cast<int>(curbX - 6.0f), static_cast<int>(topY), 7, static_cast<int>(h),
                  isNight ? Color{112, 120, 138, 255} : Color{226, 222, 210, 255});
    DrawLineEx({curbX, topY}, {curbX, botY}, 2.5f, Palette::INK);

    // 2. Textured Asphalt Street (x = curbX .. SCREEN_WIDTH)
    float roadX = curbX + 1.0f;
    float roadW = SCREEN_WIDTH - roadX;
    Color roadA = isNight ? Color{52, 58, 74, 255} : Color{118, 120, 126, 255};
    Color roadB = isNight ? Color{42, 48, 62, 255} : Color{102, 104, 112, 255};
    DrawRectangleGradientH(static_cast<int>(roadX), static_cast<int>(topY), static_cast<int>(roadW), static_cast<int>(h), roadA, roadB);
    DrawRectangleGradientH(static_cast<int>(roadX), static_cast<int>(topY), 12, static_cast<int>(h),
                           ColorAlpha(Palette::INK, 0.28f), ColorAlpha(Palette::INK, 0.0f));

    for (int i = 0; i < 42; ++i) {
        float px = roadX + 6.0f + Hash01(i, 7) * (roadW - 12.0f);
        float py = topY + 8.0f + Hash01(i, 19) * (h - 16.0f);
        DrawCircleV({px, py}, 1.3f, ColorAlpha(i % 2 == 0 ? WHITE : BLACK, 0.12f));
    }

    float dashX = roadX + roadW * 0.56f;
    Color dashCol = isNight ? Color{168, 146, 76, 165} : Color{236, 202, 92, 190};
    for (float y = topY + 14.0f; y < botY - 12.0f; y += 54.0f) {
        DrawRectangleRounded({dashX, y, 5.5f, 30.0f}, 0.4f, 4, dashCol);
    }

    // Vintage Streetlamp Pole at Upper Sidewalk Corner (casts warm glow at Night/Pool/Fog)
    Vector2 post{rx + swW - 12.0f, topY + 26.0f};
    if (isNight) {
        float glowPulse = 0.90f + 0.10f * std::sin(time * 3.0f);
        DrawCircleGradient(static_cast<int>(post.x - 10.0f), static_cast<int>(post.y + 18.0f), 88.0f * glowPulse,
                           ColorAlpha({255, 226, 138, 255}, 0.24f), ColorAlpha({255, 226, 138, 255}, 0.0f));
    }
    DrawCircleV({post.x + 2.0f, post.y + 4.0f}, 9.0f, ColorAlpha(Palette::INK, 0.30f));
    DrawCircleV(post, 8.5f, Palette::INK);
    DrawCircleV(post, 6.2f, isNight ? Color{255, 232, 138, 255} : Color{86, 94, 108, 255});
    DrawCircleV(post, 3.0f, WHITE);
}

// ============================================================================
// TOP & BOTTOM GARDEN PICKET FENCE + HEDGEROW (OR ROOF GUTTER TRIM)
// ============================================================================
void DrawGardenTrim(LawnBiome biome, bool isNight, float time) {
    bool isRoof  = (biome == LawnBiome::Roof);

    if (isRoof) {
        Color beam = isNight ? Color{68, 48, 72, 255} : Color{138, 62, 42, 255};
        Color hi   = isNight ? Color{118, 126, 168, 255} : Color{188, 92, 62, 255};
        for (float fy : {LAWN_TOP - 13.0f, LAWN_BOTTOM}) {
            Rectangle r{LAWN_LEFT - 10.0f, fy, COLS * CELL_W + 20.0f, 13.0f};
            DrawRectangleRounded(r, 0.35f, 4, beam);
            DrawRectangleRounded({r.x + 4.0f, r.y + 2.0f, r.width - 8.0f, 4.0f}, 0.4f, 4, ColorAlpha(hi, 0.55f));
            DrawRectangleRoundedLinesEx(r, 0.35f, 4, 2.0f, Palette::INK);
            for (int c = 0; c <= COLS; ++c) {
                float bx = LAWN_LEFT + c * CELL_W;
                DrawRectangle(static_cast<int>(bx - 3.0f), static_cast<int>(fy + 1.0f), 6, 11,
                              isNight ? Color{46, 34, 52, 255} : Color{98, 44, 32, 255});
            }
        }
        return;
    }

    Color hedgeDark = isNight ? Color{28, 66, 56, 255} : Color{46, 132, 48, 255};
    Color hedgeMid  = isNight ? Color{42, 92, 74, 255} : Color{74, 174, 62, 255};
    Color hedgeHi   = isNight ? Color{68, 126, 98, 255} : Color{118, 214, 86, 255};
    Color fenceCol  = isNight ? Color{156, 168, 186, 255} : Color{250, 244, 228, 255};
    Color fenceShd  = isNight ? Color{116, 128, 148, 255} : Color{218, 206, 184, 255};

    DrawRectangleGradientV(static_cast<int>(LAWN_LEFT), static_cast<int>(LAWN_TOP), static_cast<int>(COLS * CELL_W), 14,
                           ColorAlpha(Palette::INK, 0.22f), ColorAlpha(Palette::INK, 0.0f));

    for (int i = 0; i < 24; ++i) {
        float sway = std::sin(time * 1.6f + i * 0.8f) * 1.2f;
        float bx = LAWN_LEFT + 14.0f + i * 39.5f + sway;
        float r = 13.0f + (i % 3) * 2.8f;
        DrawCircleV({bx, LAWN_TOP - 8.0f}, r + 1.8f, Palette::INK);
        DrawCircleV({bx, LAWN_TOP - 8.0f}, r, (i % 2 == 0) ? hedgeMid : hedgeDark);
        DrawCircleV({bx - 3.0f, LAWN_TOP - 11.0f}, r * 0.55f, hedgeHi);
        if (i % 4 == 1) {
            Color flw = isNight ? Color{184, 204, 255, 255} : Color{255, 226, 98, 255};
            DrawCircleV({bx + 4.0f, LAWN_TOP - 7.0f}, 2.8f, flw);
        }
    }

    for (int side = 0; side < 2; ++side) {
        float fy = (side == 0) ? (LAWN_TOP - 11.0f) : (LAWN_BOTTOM + 1.0f);
        Rectangle rail{LAWN_LEFT - 10.0f, fy, COLS * CELL_W + 20.0f, 11.0f};
        DrawRectangleRounded(rail, 0.35f, 4, fenceCol);
        DrawRectangle(static_cast<int>(rail.x + 2.0f), static_cast<int>(rail.y + 6.0f),
                      static_cast<int>(rail.width - 4.0f), 4, fenceShd);
        DrawRectangleRoundedLinesEx(rail, 0.35f, 4, 2.0f, Palette::INK);

        for (int c = 0; c <= COLS; ++c) {
            float px = LAWN_LEFT + c * CELL_W - 5.0f;
            Rectangle post{px, fy - 2.0f, 10.0f, 15.0f};
            DrawRectangleRounded(post, 0.25f, 4, fenceCol);
            DrawRectangleRoundedLinesEx(post, 0.25f, 4, 1.8f, Palette::INK);
        }
    }
}

// ============================================================================
// 5-BIOME HAND-PAINTED LAWN, FULL-HEIGHT 4-COL POOL & ROOF TILES
// ============================================================================
void DrawLawnAndPoolGrid(const ZombieSimulation& sim, float time) {
    LawnBiome biome = sim.GetBiome();
    bool isNight = sim.IsNightAtmosphere();
    bool isRoof  = (biome == LawnBiome::Roof);
    bool hasPool = sim.HasPoolLane();

    for (int r = 0; r < ROWS; ++r) {
        for (int c = 0; c < COLS; ++c) {
            Rectangle tile{LAWN_LEFT + c * CELL_W, LAWN_TOP + r * CELL_H, CELL_W, CELL_H};
            bool even = ((r + c) % 2 == 0);

            if (sim.IsPoolTile(r, c)) {
                // Full-height Nighttime Backyard Swimming Pool across first 4 columns (cols 0..3, all 5 rows)!
                Color wTop = even ? Color{28, 102, 148, 255} : Color{22, 90, 134, 255};
                Color wMid = even ? Color{40, 130, 174, 255} : Color{32, 116, 160, 255};
                DrawRectangleGradientV(static_cast<int>(tile.x), static_cast<int>(tile.y),
                                       static_cast<int>(tile.width), static_cast<int>(tile.height * 0.55f), wTop, wMid);
                DrawRectangleGradientV(static_cast<int>(tile.x), static_cast<int>(tile.y + tile.height * 0.50f),
                                       static_cast<int>(tile.width), static_cast<int>(tile.height * 0.50f) + 1, wMid, wTop);

                // Subtle submerged underwater pool mosaic tile lines
                Color mosaicC = ColorAlpha({12, 52, 86, 255}, 0.24f);
                DrawLineEx({tile.x + tile.width * 0.5f, tile.y + 4.0f}, {tile.x + tile.width * 0.5f, tile.y + tile.height - 4.0f}, 1.1f, mosaicC);
                DrawLineEx({tile.x + 4.0f, tile.y + tile.height * 0.5f}, {tile.x + tile.width - 4.0f, tile.y + tile.height * 0.5f}, 1.1f, mosaicC);

                // Soft moonlit underwater caustics & gentle wavy surface highlights
                float wave1 = std::sin(time * 2.0f + c * 1.15f + r * 0.7f) * 9.0f;
                float wave2 = std::cos(time * 1.6f + c * 0.85f + r * 1.1f) * 7.0f;
                DrawEllipse(static_cast<int>(tile.x + 38.0f + wave1), static_cast<int>(tile.y + 34.0f), 26.0f, 6.5f,
                            ColorAlpha({142, 224, 255, 255}, 0.14f));
                DrawEllipse(static_cast<int>(tile.x + 66.0f + wave2), static_cast<int>(tile.y + 70.0f), 24.0f, 6.0f,
                            ColorAlpha({142, 224, 255, 255}, 0.11f));

                float sx1 = tile.x + 18.0f + wave1;
                DrawLineEx({sx1, tile.y + 31.0f}, {sx1 + 16.0f, tile.y + 29.0f}, 2.0f, ColorAlpha({186, 240, 255, 255}, 0.28f));
                DrawLineEx({sx1 + 16.0f, tile.y + 29.0f}, {sx1 + 32.0f, tile.y + 31.5f}, 1.6f, ColorAlpha({186, 240, 255, 255}, 0.20f));
                float sx2 = tile.x + 46.0f + wave2;
                DrawLineEx({sx2, tile.y + 68.0f}, {sx2 + 18.0f, tile.y + 66.0f}, 1.8f, ColorAlpha({186, 240, 255, 255}, 0.22f));

                // Moonlit water sparkle
                float glint = 0.35f + 0.65f * std::fabs(std::sin(time * 2.8f + c * 2.1f + r * 1.4f));
                Vector2 gp{tile.x + 26.0f + Hash01(r, c, 5) * 54.0f + wave1 * 0.4f,
                           tile.y + 24.0f + Hash01(r, c, 9) * 52.0f};
                DrawLineEx({gp.x - 4.5f, gp.y}, {gp.x + 4.5f, gp.y}, 1.6f, ColorAlpha(WHITE, 0.42f * glint));
                DrawLineEx({gp.x, gp.y - 3.0f}, {gp.x, gp.y + 3.0f}, 1.3f, ColorAlpha(WHITE, 0.34f * glint));
                continue;
            }

            if (isRoof) {
                // Terracotta Roof Shingles (Warm Sunset for 5-1..5-9, Dramatic Moonlit Night Slate-Clay for Boss 5-10!)
                Color baseTop = isNight
                    ? (even ? Color{108, 66, 78, 255} : Color{94, 56, 68, 255})
                    : (even ? Color{208, 108, 70, 255} : Color{186, 90, 58, 255});
                Color baseBot = isNight
                    ? (even ? Color{88, 52, 66, 255} : Color{76, 44, 58, 255})
                    : (even ? Color{182, 86, 56, 255} : Color{162, 72, 46, 255});
                DrawRectangleGradientV(static_cast<int>(tile.x), static_cast<int>(tile.y),
                                       static_cast<int>(tile.width), static_cast<int>(tile.height), baseTop, baseBot);

                for (int sr = 0; sr < 3; ++sr) {
                    float sy = tile.y + sr * (tile.height / 3.0f);
                    float sh = tile.height / 3.0f;
                    DrawRectangleGradientV(static_cast<int>(tile.x), static_cast<int>(sy + sh - 7.0f),
                                           static_cast<int>(tile.width), 7, ColorAlpha(Palette::INK, 0.0f),
                                           ColorAlpha(isNight ? Color{20, 14, 34, 255} : Color{82, 30, 18, 255}, 0.32f));
                    DrawLineEx({tile.x, sy + sh}, {tile.x + tile.width, sy + sh}, 1.5f,
                               ColorAlpha(isNight ? Color{36, 24, 48, 255} : Color{96, 36, 22, 255}, 0.45f));

                    for (int sc = 0; sc < 3; ++sc) {
                        float sx = tile.x + sc * (tile.width / 3.0f);
                        float sw = tile.width / 3.0f;
                        DrawRectangleRounded({sx + 4.0f, sy + 4.0f, sw * 0.45f, sh - 10.0f}, 0.5f, 4,
                                             ColorAlpha(isNight ? Color{168, 194, 248, 255} : Color{255, 192, 134, 255},
                                                        isNight ? 0.13f : 0.18f));
                        DrawLineEx({sx + sw, sy + 2.0f}, {sx + sw, sy + sh - 1.0f}, 1.3f,
                                   ColorAlpha(isNight ? Color{34, 22, 46, 255} : Color{92, 34, 22, 255}, 0.34f));
                    }
                }
                if (Hash01(r, c, 31) > 0.68f) {
                    float mx = tile.x + 18.0f + Hash01(r, c, 41) * 62.0f;
                    float my = tile.y + 18.0f + Hash01(r, c, 43) * 62.0f;
                    DrawEllipse(static_cast<int>(mx), static_cast<int>(my), 7.0f, 3.5f,
                                ColorAlpha(isNight ? Color{68, 92, 74, 255} : Color{108, 136, 72, 255}, 0.32f));
                }
                continue;
            }

            // Lush Hand-Painted Storybook Grass Tile (Day / Night)
            Color gTop = isNight
                ? (even ? Color{56, 122, 82, 255} : Color{46, 106, 72, 255})
                : (even ? Color{128, 214, 88, 255} : Color{106, 194, 72, 255});
            Color gBot = isNight
                ? (even ? Color{44, 102, 70, 255} : Color{36, 88, 62, 255})
                : (even ? Color{108, 196, 74, 255} : Color{88, 176, 58, 255});

            DrawRectangleGradientV(static_cast<int>(tile.x), static_cast<int>(tile.y),
                                   static_cast<int>(tile.width), static_cast<int>(tile.height), gTop, gBot);

            for (int b = 0; b < 2; ++b) {
                float bx = tile.x + 18.0f + Hash01(r, c, b * 11 + 1) * (tile.width - 36.0f);
                float by = tile.y + 16.0f + Hash01(r, c, b * 11 + 2) * (tile.height - 32.0f);
                float brx = 16.0f + Hash01(r, c, b * 11 + 3) * 18.0f;
                float bry = 9.0f + Hash01(r, c, b * 11 + 4) * 10.0f;
                Color patchC = (b == 0)
                    ? (isNight ? ColorAlpha({88, 166, 118, 255}, 0.14f) : ColorAlpha({176, 238, 112, 255}, 0.22f))
                    : (isNight ? ColorAlpha({24, 62, 46, 255}, 0.18f) : ColorAlpha({64, 146, 46, 255}, 0.14f));
                DrawEllipse(static_cast<int>(bx), static_cast<int>(by), brx, bry, patchC);
            }

            DrawLineEx({tile.x + 2.0f, tile.y + 1.0f}, {tile.x + tile.width - 2.0f, tile.y + 1.0f},
                       1.0f, ColorAlpha(WHITE, isNight ? 0.06f : 0.16f));

            int tuftCount = (Hash01(r, c, 90) > 0.35f) ? 2 : 1;
            Color bladeDark = isNight ? Color{28, 72, 50, 255} : Color{62, 148, 44, 255};
            Color bladeHi   = isNight ? Color{76, 148, 106, 255} : Color{154, 232, 102, 255};
            for (int t = 0; t < tuftCount; ++t) {
                float gx = tile.x + 16.0f + Hash01(r, c, 100 + t * 5) * (tile.width - 32.0f);
                float gy = tile.y + 24.0f + Hash01(r, c, 101 + t * 5) * (tile.height - 34.0f);
                float breeze = std::sin(time * 2.2f + r * 0.9f + c * 0.6f + t) * 2.0f;
                DrawLineEx({gx, gy}, {gx - 5.0f + breeze, gy - 8.0f}, 2.0f, bladeDark);
                DrawLineEx({gx, gy}, {gx + 0.5f + breeze, gy - 11.0f}, 2.0f, bladeHi);
                DrawLineEx({gx, gy}, {gx + 5.5f + breeze, gy - 7.5f}, 1.8f, bladeDark);
            }

            float fRoll = Hash01(r, c, 211);
            if (fRoll > 0.72f) {
                float fx = tile.x + 14.0f + Hash01(r, c, 212) * (tile.width - 28.0f);
                float fy = tile.y + 16.0f + Hash01(r, c, 213) * (tile.height - 28.0f);
                if (fRoll > 0.87f && !isNight) {
                    DrawCircleV({fx, fy}, 3.6f, {255, 252, 240, 220});
                    DrawCircleV({fx, fy}, 1.6f, {252, 206, 56, 255});
                } else {
                    Color clov = isNight ? Color{52, 124, 84, 200} : Color{74, 174, 56, 210};
                    DrawCircleV({fx - 2.6f, fy}, 2.5f, clov);
                    DrawCircleV({fx + 2.6f, fy}, 2.5f, clov);
                    DrawCircleV({fx, fy - 2.6f}, 2.5f, clov);
                }
            }
        }
    }

    // Crisp Stone Travertine Coping, Dual Pool Ladders & Floating Beach Ball framing the full-height 4-col Pool (cols 0..3)!
    if (hasPool) {
        float poolW = POOL_COL_COUNT * CELL_W;
        float poolH = ROWS * CELL_H;
        float poolRight = LAWN_LEFT + poolW;
        Color stoneA = {138, 146, 162, 255};
        Color stoneB = {112, 120, 138, 255};

        // Inner deep-water shadow along top & right vertical stone wall of the 4-col pool
        DrawRectangleGradientV(static_cast<int>(LAWN_LEFT), static_cast<int>(LAWN_TOP + 6.0f),
                               static_cast<int>(poolW - 8.0f), 16,
                               ColorAlpha({10, 38, 66, 255}, 0.44f), ColorAlpha({10, 38, 66, 255}, 0.0f));
        DrawRectangleGradientH(static_cast<int>(poolRight - 24.0f), static_cast<int>(LAWN_TOP + 6.0f),
                               16, static_cast<int>(poolH - 12.0f),
                               ColorAlpha({10, 38, 66, 255}, 0.0f), ColorAlpha({10, 38, 66, 255}, 0.38f));

        // Subtle shimmering night waterline along inner pool perimeter
        float foamShift = std::sin(time * 2.4f) * 1.4f;
        DrawLineEx({LAWN_LEFT + 4.0f, LAWN_TOP + 8.0f + foamShift}, {poolRight - 10.0f, LAWN_TOP + 8.0f + foamShift},
                   1.8f, ColorAlpha({216, 246, 255, 255}, 0.30f));
        DrawLineEx({LAWN_LEFT + 4.0f, LAWN_BOTTOM - 8.0f - foamShift}, {poolRight - 10.0f, LAWN_BOTTOM - 8.0f - foamShift},
                   1.8f, ColorAlpha({216, 246, 255, 255}, 0.28f));
        DrawLineEx({poolRight - 10.0f - foamShift * 0.7f, LAWN_TOP + 8.0f}, {poolRight - 10.0f - foamShift * 0.7f, LAWN_BOTTOM - 8.0f},
                   2.0f, ColorAlpha({216, 246, 255, 255}, 0.34f));

        // Playful colorful beach ball bobbing gently in the lower-right corner of the 4-col pool!
        Vector2 ballP{poolRight - 42.0f + std::sin(time * 1.3f) * 3.5f,
                      LAWN_BOTTOM - 32.0f + std::cos(time * 2.1f) * 2.5f};
        DrawEllipse(static_cast<int>(ballP.x), static_cast<int>(ballP.y + 10.0f), 14.0f, 5.0f,
                    ColorAlpha({212, 248, 255, 255}, 0.30f));
        DrawCircleV(ballP, 12.0f, Palette::INK);
        DrawCircleV(ballP, 10.0f, {222, 232, 246, 255});
        DrawCircleSector(ballP, 10.0f, -35.0f, 35.0f, 8, {206, 68, 76, 255});
        DrawCircleSector(ballP, 10.0f, 105.0f, 175.0f, 8, {62, 148, 224, 255});
        DrawCircleSector(ballP, 10.0f, 225.0f, 295.0f, 8, {236, 198, 66, 255});
        DrawCircleV(ballP, 2.5f, WHITE);

        // Full-height Vertical Travertine Stone Coping dividing Col 3 (Pool) & Col 4 (Grass)!
        int vBlocks = ROWS * 3;
        float bh = poolH / static_cast<float>(vBlocks);
        for (int b = 0; b < vBlocks; ++b) {
            Rectangle rBlk{poolRight - 7.0f, LAWN_TOP + b * bh, 12.0f, bh};
            DrawRectangleRounded(rBlk, 0.25f, 4, (b % 2 == 0) ? stoneA : stoneB);
            DrawRectangleRoundedLinesEx(rBlk, 0.25f, 4, 1.4f, ColorAlpha(Palette::INK, 0.62f));
        }
        // Soft grass-side drop shadow east of the pool coping wall
        DrawRectangleGradientH(static_cast<int>(poolRight + 5.0f), static_cast<int>(LAWN_TOP),
                               12, static_cast<int>(poolH),
                               ColorAlpha(Palette::INK, 0.22f), ColorAlpha(Palette::INK, 0.0f));

        // Top & Bottom Stone Coping along cols 0..3
        for (int edge = 0; edge < 2; ++edge) {
            float ey = (edge == 0) ? (LAWN_TOP - 1.0f) : (LAWN_BOTTOM - 7.0f);
            for (int b = 0; b < POOL_COL_COUNT * 2; ++b) {
                float bx = LAWN_LEFT + b * (CELL_W * 0.5f);
                Rectangle blk{bx, ey, CELL_W * 0.5f, 9.0f};
                DrawRectangleRounded(blk, 0.25f, 4, (b % 2 == 0) ? stoneA : stoneB);
                DrawRectangleRoundedLinesEx(blk, 0.25f, 4, 1.4f, ColorAlpha(Palette::INK, 0.58f));
            }
        }

        // Two Chrome Swimming Pool Ladders (Row 0 & Row 3 along the right pool edge!)
        for (float ly : {LAWN_TOP + 26.0f, LAWN_TOP + 3.0f * CELL_H + 34.0f}) {
            DrawLineEx({poolRight + 2.0f, ly}, {poolRight - 22.0f, ly}, 5.2f, Palette::INK);
            DrawLineEx({poolRight + 2.0f, ly + 22.0f}, {poolRight - 22.0f, ly + 22.0f}, 5.2f, Palette::INK);
            DrawLineEx({poolRight + 2.0f, ly}, {poolRight - 22.0f, ly}, 2.8f, {224, 234, 246, 255});
            DrawLineEx({poolRight + 2.0f, ly + 22.0f}, {poolRight - 22.0f, ly + 22.0f}, 2.8f, {224, 234, 246, 255});
            DrawLineEx({poolRight - 14.0f, ly}, {poolRight - 14.0f, ly + 22.0f}, 2.4f, {194, 210, 226, 255});
        }
    }

    // Subtle Atmospheric Lighting Wash per Biome
    if (biome == LawnBiome::Day) {
        DrawRectangleGradientEx({LAWN_LEFT, LAWN_TOP, COLS * CELL_W, ROWS * CELL_H},
                                ColorAlpha({255, 246, 188, 255}, 0.10f),
                                ColorAlpha({255, 246, 188, 255}, 0.0f),
                                ColorAlpha({255, 246, 188, 255}, 0.0f),
                                ColorAlpha({255, 246, 188, 255}, 0.04f));
    } else if (isNight) {
        // Cool moonlit rim wash (Night, Pool, Fog, & Boss 5-10 Stormy Night Roof!)
        DrawRectangleGradientEx({LAWN_LEFT, LAWN_TOP, COLS * CELL_W, ROWS * CELL_H},
                                ColorAlpha({22, 32, 68, 255}, isRoof ? 0.24f : 0.16f),
                                ColorAlpha({22, 32, 68, 255}, isRoof ? 0.28f : 0.22f),
                                ColorAlpha({126, 162, 242, 255}, 0.14f),
                                ColorAlpha({146, 182, 255, 255}, 0.18f));
        if (isRoof) {
            // Subtle slanted night rain streaks during Boss 5-10 Dr. Zomboss battle!
            for (int i = 0; i < 24; ++i) {
                float rx = LAWN_LEFT + std::fmod(i * 61.0f + time * 140.0f, COLS * CELL_W);
                float ry = LAWN_TOP + std::fmod(i * 47.0f + time * 360.0f, ROWS * CELL_H);
                DrawLineEx({rx, ry}, {rx - 6.0f, ry + 16.0f}, 1.3f, ColorAlpha({194, 218, 255, 255}, 0.22f));
            }
        } else {
            // Gentle glowing night fireflies over Night / Pool / Fog!
            for (int i = 0; i < 12; ++i) {
                float fx = LAWN_LEFT + 60.0f + std::fmod(i * 113.0f + time * (10.0f + (i % 3) * 4.0f), COLS * CELL_W - 110.0f);
                float fy = LAWN_TOP + 54.0f + std::fmod(i * 79.0f, ROWS * CELL_H - 110.0f) + std::sin(time * 2.1f + i * 1.9f) * 22.0f;
                float a = 0.28f + 0.62f * std::fabs(std::sin(time * 3.2f + i * 1.3f));
                DrawCircleGradient(static_cast<int>(fx), static_cast<int>(fy), 14.0f,
                                   ColorAlpha({216, 255, 134, 255}, a * 0.48f), ColorAlpha({216, 255, 134, 255}, 0.0f));
                DrawCircleV({fx, fy}, 2.8f, ColorAlpha({244, 255, 198, 255}, a));
            }
        }
    } else if (isRoof) {
        DrawRectangleGradientEx({LAWN_LEFT, LAWN_TOP, COLS * CELL_W, ROWS * CELL_H},
                                ColorAlpha({84, 42, 92, 255}, 0.12f),
                                ColorAlpha({64, 34, 72, 255}, 0.10f),
                                ColorAlpha({255, 178, 92, 255}, 0.18f),
                                ColorAlpha({255, 206, 118, 255}, 0.22f));
    }
}

} // namespace

// ============================================================================
// PUBLIC API
// ============================================================================

void ZombieEnvArt::DrawBackyard(const ZombieSimulation& sim, float time) {
    LawnBiome biome = sim.GetBiome();
    bool isNight = sim.IsNightAtmosphere();
    bool isRoof  = (biome == LawnBiome::Roof);
    float topY = LAWN_TOP - 16.0f;
    float botY = LAWN_BOTTOM + 20.0f;

    // 1. Left house / porch (or roof ridge & chimney)
    if (isRoof) {
        DrawRoofLeftRidgeAndChimney(isNight, topY, botY, time);
    } else {
        DrawStorybookHouseAndPorch(isNight, topY, botY, time);
    }

    // 2. Right-side sidewalk / street / sunset or stormy night sky
    DrawRightEdgeWorld(biome, isNight, topY, botY, time);

    // 3. 5x9 Hand-painted lawn / 4-col pool / roof tile grid + biome lighting
    DrawLawnAndPoolGrid(sim, time);

    // 4. Top & bottom hedgerow picket fence / roof gutter trim
    DrawGardenTrim(biome, isNight, time);
}

void ZombieEnvArt::DrawGraves(const std::vector<GraveStone>& graves, LawnBiome biome, float time) {
    (void)biome;
    for (const auto& g : graves) {
        Vector2 c = ZombieSimulation::GetCellCenter(g.row, g.col);
        int st = std::abs(g.style) % 3;

        // Ambient shadow & freshly dug dark-earth mound
        DrawEllipse(static_cast<int>(c.x + 2.0f), static_cast<int>(c.y + 27.0f), 32.0f, 11.0f, ColorAlpha(Palette::INK, 0.42f));
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 28.0f, 10.0f, {74, 54, 42, 255});
        DrawEllipse(static_cast<int>(c.x - 10.0f), static_cast<int>(c.y + 24.0f), 11.0f, 5.5f, {92, 68, 52, 255});
        DrawEllipse(static_cast<int>(c.x + 12.0f), static_cast<int>(c.y + 23.0f), 10.0f, 5.0f, {62, 44, 34, 255});

        Color stoneBase = {126, 134, 148, 255};
        Color stoneDark = {86, 94, 108, 255};
        Color stoneHi   = {166, 176, 192, 255};
        Color mossCol   = {66, 134, 78, 255};
        Color mossHi    = {98, 172, 98, 255};

        if (st == 0) {
            // Style 0: Classic Arched Carved Tombstone with Overhanging Moss
            DrawCircleV({c.x, c.y - 10.0f}, 21.0f, Palette::INK);
            DrawRectangleRounded({c.x - 21.0f, c.y - 10.0f, 42.0f, 34.0f}, 0.14f, 4, Palette::INK);

            DrawCircleV({c.x, c.y - 10.0f}, 18.6f, stoneBase);
            DrawRectangleRounded({c.x - 18.6f, c.y - 10.0f, 37.2f, 31.6f}, 0.12f, 4, stoneBase);
            // Right bevel depth shadow
            DrawRectangle(static_cast<int>(c.x + 11.0f), static_cast<int>(c.y - 14.0f), 7, 35, ColorAlpha(stoneDark, 0.55f));
            // Left moonlight highlight rim
            DrawLineEx({c.x - 16.0f, c.y - 12.0f}, {c.x - 16.0f, c.y + 18.0f}, 2.2f, ColorAlpha(stoneHi, 0.72f));
            // Carved inner arch
            DrawRectangleRoundedLinesEx({c.x - 12.0f, c.y - 14.0f, 24.0f, 28.0f}, 0.42f, 6, 1.5f, ColorAlpha(stoneDark, 0.65f));
            // Small stone crack
            DrawLineEx({c.x + 6.0f, c.y - 22.0f}, {c.x + 2.0f, c.y - 14.0f}, 1.6f, Palette::INK);
            DrawLineEx({c.x + 2.0f, c.y - 14.0f}, {c.x + 5.0f, c.y - 9.0f}, 1.3f, Palette::INK);
            // Carved RIP
            UIHelper::DrawCenteredOutlinedText("RIP", static_cast<int>(c.x), static_cast<int>(c.y - 6.0f), 11, {62, 68, 82, 255}, stoneHi, 1);
            // Lush emerald moss patch on top-left shoulder
            DrawCircleV({c.x - 11.0f, c.y - 22.0f}, 6.5f, mossCol);
            DrawCircleV({c.x - 5.0f, c.y - 25.0f}, 5.0f, mossHi);
            DrawCircleV({c.x - 15.0f, c.y - 17.0f}, 4.2f, mossCol);
        } else if (st == 1) {
            // Style 1: Stepped Gothic Cross Stone with Ivy Vine
            Rectangle vBar{c.x - 10.0f, c.y - 32.0f, 20.0f, 56.0f};
            Rectangle hBar{c.x - 22.0f, c.y - 20.0f, 44.0f, 16.0f};
            DrawRectangleRounded({vBar.x - 2.0f, vBar.y - 2.0f, vBar.width + 4.0f, vBar.height + 4.0f}, 0.25f, 4, Palette::INK);
            DrawRectangleRounded({hBar.x - 2.0f, hBar.y - 2.0f, hBar.width + 4.0f, hBar.height + 4.0f}, 0.25f, 4, Palette::INK);
            DrawRectangleRounded(vBar, 0.22f, 4, stoneBase);
            DrawRectangleRounded(hBar, 0.22f, 4, stoneBase);
            DrawRectangle(static_cast<int>(vBar.x + 13.0f), static_cast<int>(vBar.y + 3.0f), 5, 50, ColorAlpha(stoneDark, 0.50f));
            DrawLineEx({vBar.x + 3.0f, vBar.y + 4.0f}, {vBar.x + 3.0f, vBar.y + 48.0f}, 2.0f, ColorAlpha(stoneHi, 0.70f));
            // Twisting ivy leaves climbing up right edge
            float sway = std::sin(time * 2.0f + g.col) * 1.0f;
            DrawLineEx({c.x + 8.0f, c.y + 18.0f}, {c.x + 4.0f + sway, c.y - 6.0f}, 2.0f, mossCol);
            DrawCircleV({c.x + 10.0f + sway, c.y + 8.0f}, 4.2f, mossHi);
            DrawCircleV({c.x + 2.0f + sway, c.y + 1.0f}, 3.8f, mossCol);
            DrawCircleV({c.x + 9.0f + sway, c.y - 6.0f}, 4.0f, mossHi);
        } else {
            // Style 2: Chipped Crooked Slab with Mini Carved Skull Motif
            Rectangle slab{c.x - 20.0f, c.y - 26.0f, 40.0f, 50.0f};
            DrawRectangleRounded(slab, 0.26f, 6, stoneBase);
            DrawRectangle(static_cast<int>(slab.x + 28.0f), static_cast<int>(slab.y + 4.0f), 10, 42, ColorAlpha(stoneDark, 0.55f));
            DrawRectangleRoundedLinesEx(slab, 0.26f, 6, 2.5f, Palette::INK);
            // Chipped notch top-right
            DrawTriangle({slab.x + 28.0f, slab.y - 1.0f}, {slab.x + 41.0f, slab.y - 1.0f}, {slab.x + 41.0f, slab.y + 12.0f}, {44, 96, 68, 255});
            // Mini carved skull relief
            DrawCircleV({c.x - 1.0f, c.y - 7.0f}, 8.0f, stoneDark);
            DrawCircleV({c.x - 4.0f, c.y - 8.0f}, 2.0f, {48, 54, 66, 255});
            DrawCircleV({c.x + 2.0f, c.y - 8.0f}, 2.0f, {48, 54, 66, 255});
            DrawRectangle(static_cast<int>(c.x - 4.0f), static_cast<int>(c.y - 1.0f), 6, 4, stoneDark);
            // Mossy base pebbles
            DrawCircleV({c.x - 14.0f, c.y + 19.0f}, 4.5f, mossCol);
            DrawCircleV({c.x + 15.0f, c.y + 20.0f}, 4.0f, stoneDark);
        }

        // Front soil clods overlapping bottom of stone so it feels planted in dirt
        DrawEllipse(static_cast<int>(c.x - 13.0f), static_cast<int>(c.y + 22.0f), 8.0f, 4.0f, {86, 62, 46, 255});
        DrawEllipse(static_cast<int>(c.x + 9.0f), static_cast<int>(c.y + 23.0f), 9.0f, 4.2f, {74, 52, 38, 255});
    }
}

void ZombieEnvArt::DrawMowers(const ZombieSimulation& sim, float time) {
    bool isRoof = (sim.GetBiome() == LawnBiome::Roof);
    bool hasPool = sim.HasPoolLane();

    for (const auto& m : sim.GetMowers()) {
        if (m.state == MowerState::Spent) continue;
        float cy = ZombieSimulation::GetCellCenter(m.row, 0).y + 8.0f;
        bool running = (m.state == MowerState::Running);
        float shake = running ? std::sin(time * 48.0f) * 2.2f : 0.0f;
        bool isPoolCleaner = hasPool;
        float bob = isPoolCleaner ? std::sin(time * 3.5f + m.row) * 2.0f : 0.0f;
        Vector2 p{m.x, cy + shake + bob};

        if (isPoolCleaner) {
            // Detailed Sky-Blue Inflatable Pool Cleaner Hydro-Craft!
            if (running) {
                for (int w = 0; w < 3; ++w) {
                    float wx = p.x - 24.0f - w * 11.0f;
                    DrawCircleV({wx, p.y + 10.0f + std::sin(time * 28.0f + w) * 3.0f}, 6.0f - w * 1.2f, ColorAlpha(WHITE, 0.65f));
                }
            }
            DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 16.0f), 28.0f, 9.5f, ColorAlpha({16, 66, 102, 255}, 0.35f));

            DrawLineEx({p.x - 14.0f, p.y - 2.0f}, {p.x - 28.0f, p.y - 24.0f}, 5.4f, Palette::INK);
            DrawLineEx({p.x - 14.0f, p.y - 2.0f}, {p.x - 28.0f, p.y - 24.0f}, 2.8f, {226, 236, 248, 255});
            DrawLineEx({p.x - 32.0f, p.y - 24.0f}, {p.x - 23.0f, p.y - 24.0f}, 5.2f, Palette::INK);

            DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 8.0f), 27.0f, 12.0f, Palette::INK);
            DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 8.0f), 24.5f, 9.8f, {246, 242, 224, 255});
            DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 6.0f), 20.0f, 6.5f, {52, 174, 242, 255});

            Rectangle hood{p.x - 15.0f, p.y - 12.0f, 30.0f, 18.0f};
            DrawRectangleRounded(hood, 0.45f, 6, {42, 162, 238, 255});
            DrawRectangleRounded({hood.x + 5.0f, hood.y + 3.0f, 16.0f, 5.0f}, 0.5f, 4, ColorAlpha(WHITE, 0.55f));
            DrawRectangleRoundedLinesEx(hood, 0.45f, 6, 2.2f, Palette::INK);
            DrawRectangle(static_cast<int>(p.x + 12.0f), static_cast<int>(p.y + 2.0f), 7, 10, Palette::UI_GOLD);
            float prop = std::sin(time * (running ? 40.0f : 6.0f)) * 5.0f;
            DrawLineEx({p.x - 26.0f, p.y + 8.0f - prop}, {p.x - 26.0f, p.y + 8.0f + prop}, 3.2f, Palette::UI_GOLD);
            continue;
        }

        DrawEllipse(static_cast<int>(p.x + 1.0f), static_cast<int>(p.y + 18.0f), 27.0f, 8.5f, ColorAlpha(Palette::INK, 0.30f));

        DrawLineEx({p.x - 14.0f, p.y - 2.0f}, {p.x - 29.0f, p.y - 26.0f}, 5.8f, Palette::INK);
        DrawLineEx({p.x - 14.0f, p.y - 2.0f}, {p.x - 29.0f, p.y - 26.0f}, 3.0f, {224, 232, 242, 255});
        DrawLineEx({p.x - 10.0f, p.y - 4.0f}, {p.x - 23.0f, p.y - 24.0f}, 4.0f, Palette::INK);
        DrawLineEx({p.x - 10.0f, p.y - 4.0f}, {p.x - 23.0f, p.y - 24.0f}, 1.8f, {194, 206, 222, 255});
        DrawRectangleRounded({p.x - 34.0f, p.y - 29.0f, 13.0f, 6.5f}, 0.45f, 4, {46, 50, 58, 255});

        Rectangle eng{p.x - 12.0f, p.y - 19.0f, 24.0f, 14.0f};
        DrawRectangleRounded(eng, 0.35f, 4, {178, 188, 204, 255});
        DrawLineEx({eng.x + 4.0f, eng.y + 4.0f}, {eng.x + eng.width - 4.0f, eng.y + 4.0f}, 1.4f, {118, 128, 144, 255});
        DrawLineEx({eng.x + 4.0f, eng.y + 8.0f}, {eng.x + eng.width - 4.0f, eng.y + 8.0f}, 1.4f, {118, 128, 144, 255});
        DrawRectangleRoundedLinesEx(eng, 0.35f, 4, 2.0f, Palette::INK);
        DrawCircleV({eng.x + 7.0f, eng.y - 2.0f}, 3.2f, Palette::UI_GOLD);

        Color bodyTop = isRoof ? Color{248, 142, 54, 255} : Color{242, 66, 72, 255};
        Color bodyBot = isRoof ? Color{198, 92, 32, 255} : Color{186, 36, 44, 255};
        Rectangle body{p.x - 23.0f, p.y - 9.0f, 47.0f, 21.0f};
        DrawRectangleRounded(body, 0.38f, 6, bodyBot);
        DrawRectangleRounded({body.x + 1.0f, body.y + 1.0f, body.width - 2.0f, body.height * 0.62f}, 0.38f, 6, bodyTop);
        DrawRectangleRounded({body.x + 6.0f, body.y + 3.0f, body.width - 14.0f, 4.5f}, 0.5f, 4, ColorAlpha(WHITE, 0.45f));
        DrawRectangle(static_cast<int>(body.x + body.width - 7.0f), static_cast<int>(body.y + 7.0f), 5, 10, Palette::UI_GOLD);
        DrawRectangleRoundedLinesEx(body, 0.38f, 6, 2.4f, Palette::INK);

        if (running) {
            float puffR = 5.0f + std::fabs(std::sin(time * 24.0f)) * 4.0f;
            DrawCircleV({p.x - 24.0f, p.y - 14.0f}, puffR, ColorAlpha({236, 240, 246, 255}, 0.65f));
        }

        float wheelAng = running ? (time * 18.0f) : 0.0f;
        for (float wx : {p.x - 13.0f, p.x + 14.0f}) {
            Vector2 wc{wx, p.y + 12.0f};
            DrawCircleV(wc, 9.2f, Palette::INK);
            DrawCircleV(wc, 7.2f, {58, 62, 72, 255});
            DrawCircleV(wc, 4.6f, {226, 232, 240, 255});
            DrawLineEx({wc.x - std::cos(wheelAng) * 3.8f, wc.y - std::sin(wheelAng) * 3.8f},
                       {wc.x + std::cos(wheelAng) * 3.8f, wc.y + std::sin(wheelAng) * 3.8f}, 1.5f, Palette::INK);
            DrawCircleV(wc, 1.8f, {196, 52, 58, 255});
        }
    }
}

void ZombieEnvArt::DrawTileCursorFrame(Rectangle cell, Color teamColor, bool canAfford, bool blocked,
                                       bool isPoolBonus, bool isTupi, float time, const char* actionBadge) {
    float breathe = std::sin(time * 6.5f + (isTupi ? 0.0f : 2.1f)) * 2.0f;
    Rectangle r{cell.x - breathe * 0.4f, cell.y - breathe * 0.4f, cell.width + breathe * 0.8f, cell.height + breathe * 0.8f};
    bool hasAction = (actionBadge != nullptr && actionBadge[0] != '\0');
    Color frameCol = blocked ? Palette::UI_RED
                   : (hasAction ? Palette::UI_GOLD : (canAfford ? teamColor : Color{216, 134, 86, 255}));

    DrawRectangleRounded(r, 0.16f, 6, ColorAlpha(frameCol, (canAfford || hasAction) ? 0.18f : 0.12f));

    float len = 18.0f;
    float thick = 4.0f;
    auto corner = [&](Vector2 c, float dx, float dy) {
        DrawLineEx(c, {c.x + dx * len, c.y}, thick + 2.0f, ColorAlpha(Palette::INK, 0.65f));
        DrawLineEx(c, {c.x, c.y + dy * len}, thick + 2.0f, ColorAlpha(Palette::INK, 0.65f));
        DrawLineEx(c, {c.x + dx * len, c.y}, thick, frameCol);
        DrawLineEx(c, {c.x, c.y + dy * len}, thick, frameCol);
    };
    corner({r.x + 2.0f, r.y + 2.0f}, 1.0f, 1.0f);
    corner({r.x + r.width - 2.0f, r.y + 2.0f}, -1.0f, 1.0f);
    corner({r.x + 2.0f, r.y + r.height - 2.0f}, 1.0f, -1.0f);
    corner({r.x + r.width - 2.0f, r.y + r.height - 2.0f}, -1.0f, -1.0f);

    Vector2 bPos = isTupi ? Vector2{r.x + 12.0f, r.y + 12.0f} : Vector2{r.x + r.width - 12.0f, r.y + 12.0f};
    DrawCircleV(bPos, 8.2f, Palette::INK);
    DrawCircleV(bPos, 6.4f, teamColor);
    UIHelper::DrawCenteredText(isTupi ? "1" : "2", static_cast<int>(bPos.x), static_cast<int>(bPos.y - 5.0f), 10, WHITE);

    if (blocked) {
        Rectangle pill{r.x + 12.0f, r.y + r.height - 22.0f, r.width - 24.0f, 16.0f};
        DrawRectangleRounded(pill, 0.5f, 4, ColorAlpha(Palette::UI_RED, 0.88f));
        UIHelper::DrawCenteredOutlinedText("BATU NISAN", static_cast<int>(pill.x + pill.width * 0.5f),
                                           static_cast<int>(pill.y + 2.0f), 9, WHITE, Palette::INK, 1);
    } else if (hasAction) {
        Rectangle pill{r.x + 6.0f, r.y + r.height - 23.0f, r.width - 12.0f, 18.0f};
        DrawRectangleRounded(pill, 0.5f, 4, ColorAlpha({196, 118, 22, 255}, 0.94f));
        DrawRectangleRoundedLinesEx(pill, 0.5f, 4, 1.4f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText(actionBadge, static_cast<int>(pill.x + pill.width * 0.5f),
                                           static_cast<int>(pill.y + 3.0f), 10, WHITE, Palette::INK, 1);
    } else if (isPoolBonus && canAfford) {
        Rectangle pill{r.x + 10.0f, r.y + r.height - 22.0f, r.width - 20.0f, 16.0f};
        DrawRectangleRounded(pill, 0.5f, 4, ColorAlpha({32, 108, 138, 255}, 0.90f));
        DrawRectangleRoundedLinesEx(pill, 0.5f, 4, 1.2f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("+25 Teratai", static_cast<int>(pill.x + pill.width * 0.5f),
                                           static_cast<int>(pill.y + 2.0f), 9, Palette::UI_GOLD, Palette::INK, 1);
    }
}

void ZombieEnvArt::DrawHeroSwimFloatieBack(PlayerId pid, Vector2 pos, bool inWater, bool isMoving, float time) {
    bool isTupi = (pid == PlayerId::Tupi);
    float bob = inWater ? (std::sin(time * 4.4f + (isTupi ? 0.0f : 1.7f)) * 2.4f) : 0.0f;
    Vector2 c{pos.x, pos.y - 3.0f + bob};
    float rx = 23.0f;
    float ry = 9.5f;
    float tubeR = 6.2f;

    if (inWater) {
        // Animated expanding concentric pool ripples around Tupi & Rara!
        for (int k = 0; k < 2; ++k) {
            float phase = std::fmod(time * (isMoving ? 1.35f : 0.72f) + k * 0.5f + (isTupi ? 0.0f : 0.25f), 1.0f);
            float rrx = 24.0f + phase * 18.0f;
            float rry = 10.0f + phase * 7.5f;
            DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 6.0f), rrx, rry,
                             ColorAlpha(WHITE, (1.0f - phase) * 0.58f));
        }
        // Soft turquoise water cushion glow under floatie
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 6.0f), 29.0f, 12.0f,
                    ColorAlpha({202, 248, 255, 255}, 0.34f));
    }

    Color mainC   = isTupi ? Color{255, 146, 38, 255} : Color{255, 118, 174, 255};
    Color stripeC = isTupi ? Color{255, 232, 86, 255} : Color{134, 238, 222, 255};

    // Upper/back arc of inflatable swim ring (PI .. 2*PI) rendered behind hero's body
    constexpr int kSteps = 14;
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i <= kSteps; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(kSteps);
            float ang = PI + t * PI;
            Vector2 pt{c.x + std::cos(ang) * rx, c.y + std::sin(ang) * ry};
            if (pass == 0) {
                DrawCircleV(pt, tubeR + 2.2f, Palette::INK);
            } else {
                bool isStripe = ((i / 3) % 2 == 1);
                Color col = MixCol(isStripe ? stripeC : mainC, Palette::INK, 0.14f);
                DrawCircleV(pt, tubeR, col);
            }
        }
    }
}

void ZombieEnvArt::DrawHeroSwimFloatieFront(PlayerId pid, Vector2 pos, bool inWater, bool isMoving, float time) {
    bool isTupi = (pid == PlayerId::Tupi);
    float bob = inWater ? (std::sin(time * 4.4f + (isTupi ? 0.0f : 1.7f)) * 2.4f) : 0.0f;
    Vector2 c{pos.x, pos.y - 3.0f + bob};
    float rx = 23.0f;
    float ry = 9.5f;
    float tubeR = 6.6f;

    Color mainC   = isTupi ? Color{255, 152, 42, 255} : Color{255, 122, 178, 255};
    Color stripeC = isTupi ? Color{255, 236, 92, 255} : Color{138, 242, 226, 255};
    Color creamC  = {255, 252, 242, 255};

    // If inside pool water, softly mask submerged lower feet with shimmering water lip right below the floatie!
    if (inWater) {
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 8.5f), 22.0f, 8.0f,
                    ColorAlpha({68, 198, 244, 255}, 0.72f));
    }

    // Front/lower arc of inflatable swim ring (0 .. PI) wrapping snugly around waist
    constexpr int kSteps = 18;
    // Pass 0: Crisp ink outline
    for (int i = 0; i <= kSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSteps);
        float ang = t * PI;
        Vector2 pt{c.x + std::cos(ang) * rx, c.y + std::sin(ang) * ry};
        DrawCircleV(pt, tubeR + 2.2f, Palette::INK);
    }
    // Pass 1: Striped inflatable vinyl fill
    for (int i = 0; i <= kSteps; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSteps);
        float ang = t * PI;
        Vector2 pt{c.x + std::cos(ang) * rx, c.y + std::sin(ang) * ry};
        int seg = (i * 5) / (kSteps + 1);
        Color col = (seg == 1 || seg == 3) ? stripeC : ((seg == 2) ? creamC : mainC);
        DrawCircleV(pt, tubeR, col);
        // Subtle lower-rim 3D shadow
        DrawCircleV({pt.x, pt.y + 2.2f}, tubeR * 0.65f, ColorAlpha(Palette::INK, 0.14f));
    }
    // Pass 2: Glossy vinyl specular highlights along top-front curve
    for (int i = 3; i <= kSteps - 3; i += 2) {
        float t = static_cast<float>(i) / static_cast<float>(kSteps);
        float ang = t * PI;
        Vector2 pt{c.x + std::cos(ang) * rx, c.y + std::sin(ang) * ry - 2.3f};
        DrawCircleV(pt, 2.2f, ColorAlpha(WHITE, 0.65f));
    }

    // Adorable character floatie mascot head perched on the side of the swim ring!
    if (isTupi) {
        // Cute Sunny Rubber Ducky Head on front-left of Tupi's floatie!
        Vector2 dk{c.x - rx + 2.0f, c.y - 4.0f};
        DrawCircleV(dk, 8.4f, Palette::INK);
        DrawCircleV(dk, 6.4f, {255, 224, 58, 255});
        DrawCircleV({dk.x - 1.5f, dk.y - 2.2f}, 2.0f, ColorAlpha(WHITE, 0.55f));
        // Little orange ducky bill
        DrawTriangle({dk.x - 12.0f, dk.y + 1.0f}, {dk.x - 5.0f, dk.y - 1.8f}, {dk.x - 5.0f, dk.y + 3.8f}, Palette::INK);
        DrawTriangle({dk.x - 10.2f, dk.y + 1.0f}, {dk.x - 5.5f, dk.y - 0.8f}, {dk.x - 5.5f, dk.y + 2.8f}, {252, 128, 32, 255});
        DrawCircleV({dk.x - 2.6f, dk.y - 1.2f}, 1.5f, Palette::INK);
    } else {
        // Cute Pastel Flamingo Head on front-right of Rara's floatie!
        Vector2 neckBase{c.x + rx - 2.0f, c.y + 1.0f};
        Vector2 flHead{c.x + rx + 2.0f, c.y - 9.5f};
        DrawLineEx(neckBase, flHead, 6.8f, Palette::INK);
        DrawLineEx(neckBase, flHead, 3.8f, {255, 134, 188, 255});
        DrawCircleV(flHead, 6.8f, Palette::INK);
        DrawCircleV(flHead, 5.0f, {255, 142, 194, 255});
        DrawTriangle({flHead.x + 9.2f, flHead.y + 2.2f}, {flHead.x + 3.5f, flHead.y - 1.5f},
                     {flHead.x + 3.5f, flHead.y + 2.5f}, Palette::INK);
        DrawTriangle({flHead.x + 7.5f, flHead.y + 1.6f}, {flHead.x + 3.8f, flHead.y - 0.6f},
                     {flHead.x + 3.8f, flHead.y + 1.8f}, {255, 224, 122, 255});
        DrawCircleV({flHead.x + 1.8f, flHead.y - 1.0f}, 1.4f, Palette::INK);
    }

    // Playful splashing water foam & droplets when swimming/playing inside the pool!
    if (inWater) {
        DrawLineEx({c.x - 16.0f, c.y + 11.0f}, {c.x + 16.0f, c.y + 11.0f}, 2.2f, ColorAlpha(WHITE, 0.72f));
        int dropCount = isMoving ? 5 : 3;
        for (int d = 0; d < dropCount; ++d) {
            float phase = std::fmod(time * (isMoving ? 3.4f : 1.9f) + d * 0.31f + (isTupi ? 0.0f : 0.4f), 1.0f);
            float side = (d % 2 == 0) ? -1.0f : 1.0f;
            float dx = c.x + side * (16.0f + d * 4.5f + phase * 8.0f);
            float dy = c.y + 6.0f - std::sin(phase * PI) * (isMoving ? 15.0f : 8.0f);
            float dr = (1.0f - phase * 0.5f) * (isMoving ? 3.2f : 2.3f);
            DrawCircleV({dx, dy}, dr, ColorAlpha({224, 252, 255, 255}, (1.0f - phase) * 0.85f));
        }
    }
}

void ZombieEnvArt::DrawBiomeThumb(LawnBiome biome, Rectangle r, float time) {
    bool isNight = (biome == LawnBiome::Night || biome == LawnBiome::Pool || biome == LawnBiome::Fog);
    bool isRoof  = (biome == LawnBiome::Roof);
    bool isPool  = (biome == LawnBiome::Pool || biome == LawnBiome::Fog);

    // Rich storybook sky gradient
    Color skyTop = isRoof ? Color{86, 48, 118, 255}
                 : (isNight ? Color{16, 24, 56, 255} : Color{86, 192, 252, 255});
    Color skyBot = isRoof ? Color{252, 156, 78, 255}
                 : (isNight ? Color{42, 62, 108, 255} : Color{196, 240, 255, 255});
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                           static_cast<int>(r.width), static_cast<int>(r.height * 0.56f), skyTop, skyBot);

    float gy = r.y + r.height * 0.50f;
    float gh = r.height * 0.50f;

    // Celestial accent (Sun / Crescent Moon / Sunset Sun) + drifting clouds
    if (isNight) {
        Vector2 m{r.x + r.width - 24.0f, r.y + 16.0f};
        DrawCircleGradient(static_cast<int>(m.x), static_cast<int>(m.y), 18.0f,
                           ColorAlpha({216, 232, 255, 255}, 0.25f), ColorAlpha({216, 232, 255, 255}, 0.0f));
        DrawCircleV(m, 9.5f, {248, 242, 198, 255});
        DrawCircleV({m.x + 3.5f, m.y - 2.0f}, 8.0f, skyTop);
        DrawCircleV({r.x + 28.0f, r.y + 12.0f}, 1.5f, WHITE);
        DrawCircleV({r.x + 62.0f, r.y + 9.0f}, 1.2f, WHITE);
        DrawCircleV({r.x + r.width * 0.55f, r.y + 14.0f}, 1.4f, {226, 238, 255, 220});
    } else if (isRoof) {
        DrawCircleGradient(static_cast<int>(r.x + r.width - 28.0f), static_cast<int>(r.y + r.height * 0.44f), 26.0f,
                           ColorAlpha({255, 212, 114, 255}, 0.42f), ColorAlpha({255, 212, 114, 255}, 0.0f));
        DrawCircleV({r.x + r.width - 28.0f, r.y + r.height * 0.44f}, 11.5f, {255, 234, 152, 255});
    } else {
        DrawCircleGradient(static_cast<int>(r.x + r.width - 24.0f), static_cast<int>(r.y + 15.0f), 20.0f,
                           ColorAlpha({255, 234, 114, 255}, 0.35f), ColorAlpha({255, 234, 114, 255}, 0.0f));
        DrawCircleV({r.x + r.width - 24.0f, r.y + 15.0f}, 9.0f, {255, 234, 114, 255});
        float cx = r.x + 38.0f + std::sin(time * 0.7f) * 4.0f;
        DrawCircleV({cx, r.y + 16.0f}, 7.0f, ColorAlpha(WHITE, 0.85f));
        DrawCircleV({cx + 9.0f, r.y + 14.0f}, 9.0f, ColorAlpha(WHITE, 0.85f));
        DrawCircleV({cx + 18.0f, r.y + 17.0f}, 6.5f, ColorAlpha(WHITE, 0.85f));
    }

    // Distant storybook tree canopy & cozy house roof silhouette along horizon!
    if (!isRoof) {
        Color treeCol = isNight ? Color{26, 56, 54, 255} : Color{62, 146, 56, 255};
        Color treeHi  = isNight ? Color{38, 76, 68, 255} : Color{92, 178, 68, 255};
        for (int t = 0; t < 4; ++t) {
            float tx = r.x + 28.0f + t * (r.width * 0.24f);
            float tr = 11.0f + (t % 2) * 4.0f;
            DrawCircleV({tx, gy - 6.0f}, tr, treeCol);
            DrawCircleV({tx - 2.0f, gy - 9.0f}, tr * 0.65f, treeHi);
        }
        // Cozy miniature house gable on far-left edge
        float hw = std::min(30.0f, r.width * 0.16f);
        DrawRectangle(static_cast<int>(r.x + 2.0f), static_cast<int>(gy - 18.0f),
                      static_cast<int>(hw), 18, isNight ? Color{154, 140, 128, 255} : Color{240, 222, 184, 255});
        DrawTriangle({r.x, gy - 17.0f}, {r.x + hw + 5.0f, gy - 17.0f}, {r.x + hw * 0.5f + 2.0f, gy - 28.0f},
                     isNight ? Color{122, 54, 62, 255} : Color{216, 78, 64, 255});
        DrawRectangle(static_cast<int>(r.x + hw * 0.35f), static_cast<int>(gy - 12.0f), 6, 7,
                      isNight ? Color{255, 214, 102, 255} : Color{168, 224, 252, 255});
    } else {
        // Brick chimney silhouette on left edge of Roof thumbnail
        DrawRectangle(static_cast<int>(r.x + 8.0f), static_cast<int>(gy - 18.0f), 14, 20, {128, 62, 52, 255});
        DrawRectangle(static_cast<int>(r.x + 6.0f), static_cast<int>(gy - 21.0f), 18, 4, {96, 46, 40, 255});
        float sm = std::sin(time * 2.0f) * 2.0f;
        DrawCircleV({r.x + 16.0f + sm, gy - 26.0f}, 4.5f, ColorAlpha(WHITE, 0.40f));
        DrawCircleV({r.x + 20.0f - sm, gy - 33.0f}, 5.5f, ColorAlpha(WHITE, 0.25f));
    }

    // Ground plane
    Color groundTop = isRoof ? Color{206, 102, 68, 255}
                    : (isNight ? Color{52, 114, 76, 255} : Color{118, 206, 82, 255});
    Color groundBot = isRoof ? Color{158, 70, 44, 255}
                    : (isNight ? Color{36, 82, 58, 255} : Color{86, 174, 58, 255});
    DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(gy),
                           static_cast<int>(r.width), static_cast<int>(gh), groundTop, groundBot);

    // Subtle mowed lawn stripes or tiled roof shingles
    if (!isRoof) {
        for (int s = 0; s < 3; ++s) {
            float sx = r.x + s * (r.width / 3.0f);
            if (s % 2 == 1) {
                DrawRectangle(static_cast<int>(sx), static_cast<int>(gy),
                              static_cast<int>(r.width / 3.0f), static_cast<int>(gh),
                              ColorAlpha(WHITE, isNight ? 0.05f : 0.08f));
            }
        }
        // Garden picket fence strip along horizon
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(gy - 4.0f), static_cast<int>(r.width), 5,
                      isNight ? Color{138, 152, 172, 225} : Color{246, 240, 224, 238});
        for (float px = r.x + 8.0f; px < r.x + r.width - 4.0f; px += 12.0f) {
            DrawLineEx({px, gy - 5.0f}, {px, gy + 1.0f}, 1.2f, ColorAlpha(Palette::INK, 0.35f));
        }
    } else {
        for (float sy = gy + 9.0f; sy < r.y + r.height; sy += 10.0f) {
            DrawLineEx({r.x + 2.0f, sy}, {r.x + r.width - 2.0f, sy}, 1.3f, ColorAlpha({96, 36, 22, 255}, 0.42f));
        }
    }

    if (isPool) {
        // Left 4-col full-height backyard night swimming pool inside mini-thumb!
        float pw = r.width * 0.46f;
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(gy), static_cast<int>(pw + 4.0f), static_cast<int>(gh),
                      {142, 154, 170, 255});
        DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(gy + 2.0f),
                               static_cast<int>(pw), static_cast<int>(gh - 4.0f),
                               {38, 128, 176, 255}, {22, 86, 132, 255});
        float rx = r.x + 10.0f + std::sin(time * 2.5f) * 4.0f;
        DrawLineEx({rx, gy + gh * 0.34f}, {rx + 18.0f, gy + gh * 0.34f}, 1.7f, ColorAlpha({216, 248, 255, 255}, 0.55f));
        DrawLineEx({rx + 6.0f, gy + gh * 0.68f}, {rx + 24.0f, gy + gh * 0.68f}, 1.6f, ColorAlpha(WHITE, 0.46f));
    }

    if (biome == LawnBiome::Night) {
        // Carved little tombstone silhouettes on right lawn
        DrawRectangleRounded({r.x + r.width - 34.0f, gy + 5.0f, 16.0f, 20.0f}, 0.45f, 4, {126, 134, 148, 255});
        DrawRectangleRoundedLinesEx({r.x + r.width - 34.0f, gy + 5.0f, 16.0f, 20.0f}, 0.45f, 4, 1.3f, Palette::INK);
        DrawRectangleRounded({r.x + r.width - 54.0f, gy + 12.0f, 12.0f, 15.0f}, 0.45f, 4, {108, 116, 132, 255});
        DrawRectangleRoundedLinesEx({r.x + r.width - 54.0f, gy + 12.0f, 12.0f, 15.0f}, 0.45f, 4, 1.1f, Palette::INK);
    } else if (biome == LawnBiome::Fog) {
        float drift = std::sin(time * 1.4f) * 5.0f;
        DrawCircleV({r.x + r.width * 0.68f + drift, r.y + r.height * 0.64f}, 24.0f, ColorAlpha({198, 224, 228, 255}, 0.56f));
        DrawCircleV({r.x + r.width * 0.86f - drift, r.y + r.height * 0.54f}, 22.0f, ColorAlpha({216, 238, 240, 255}, 0.52f));
        DrawCircleV({r.x + r.width * 0.78f + drift * 0.6f, r.y + r.height * 0.78f}, 20.0f, ColorAlpha({188, 218, 224, 255}, 0.48f));
    }

    DrawRectangleLinesEx(r, 1.8f, ColorAlpha(Palette::INK, 0.78f));
}

} // namespace trp
