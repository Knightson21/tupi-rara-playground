#include "graphics/UIHelper.hpp"

#include "graphics/EmbeddedFont.hpp"
#include <algorithm>
#include <cmath>
#include <string>

namespace trp {

namespace UIHelper {

namespace {
    Font gUiFont{};
    bool gFontLoaded = false;
    constexpr float FONT_SPACING = 0.8f;
}

void InitFonts() {
    if (gFontLoaded) return;
    gUiFont = LoadFontFromMemory(".ttf", EMBEDDED_FONT_DATA, static_cast<int>(EMBEDDED_FONT_SIZE), 64, nullptr, 256);
    if (gUiFont.texture.id != 0) {
        GenTextureMipmaps(&gUiFont.texture);
        SetTextureFilter(gUiFont.texture, TEXTURE_FILTER_TRILINEAR);
        gFontLoaded = true;
    }
}

void ShutdownFonts() {
    if (!gFontLoaded) return;
    UnloadFont(gUiFont);
    gUiFont = Font{};
    gFontLoaded = false;
}

void DrawTextSmooth(const char* text, int x, int y, int fontSize, Color color) {
    if (!text) return;
    if (gFontLoaded) {
        DrawTextEx(gUiFont, text, {static_cast<float>(x), static_cast<float>(y)},
                   static_cast<float>(fontSize), FONT_SPACING, color);
    } else {
        DrawText(text, x, y, fontSize, color);
    }
}

int MeasureTextSmooth(const char* text, int fontSize) {
    if (!text) return 0;
    if (gFontLoaded) {
        Vector2 sz = MeasureTextEx(gUiFont, text, static_cast<float>(fontSize), FONT_SPACING);
        return static_cast<int>(std::ceil(sz.x));
    }
    return MeasureText(text, fontSize);
}

void DrawPanel(Rectangle rect, Color bgColor, Color borderColor, float roundness, float borderThickness) {
    // Soft offset drop-shadow
    Rectangle shadow{rect.x + 2.5f, rect.y + 4.5f, rect.width, rect.height};
    DrawRectangleRounded(shadow, roundness, 16, ColorAlpha(Palette::INK, 0.40f));

    // Main panel fill
    DrawRectangleRounded(rect, roundness, 16, bgColor);

    // Glossy top sheen
    if (rect.height >= 24.0f && rect.width >= 40.0f) {
        Rectangle gloss{rect.x + 7.0f, rect.y + 3.0f, rect.width - 14.0f, std::min(12.0f, rect.height * 0.28f)};
        DrawRectangleRounded(gloss, 0.65f, 10, ColorAlpha(WHITE, 0.14f));
    }

    // Crisp dark outer rim + glowing accent inner rim
    if (borderThickness > 0.0f && borderColor.a > 0) {
        DrawRectangleRoundedLinesEx(rect, roundness, 16, borderThickness + 2.2f, Palette::INK);
        DrawRectangleRoundedLinesEx(rect, roundness, 16, borderThickness, borderColor);
    } else {
        DrawRectangleRoundedLinesEx(rect, roundness, 16, 2.0f, Palette::INK);
    }
}

void DrawWoodBanner(Rectangle rect, float roundness) {
    // Drop shadow
    DrawRectangleRounded({rect.x + 3.0f, rect.y + 5.0f, rect.width, rect.height}, roundness, 16, ColorAlpha(Palette::INK, 0.40f));

    // Outer wooden frame
    DrawRectangleRounded(rect, roundness, 16, Palette::WOOD_DARK);

    // Inner warm wood plank
    Rectangle inner{rect.x + 5.0f, rect.y + 5.0f, rect.width - 10.0f, rect.height - 10.0f};
    DrawRectangleRounded(inner, roundness * 0.85f, 14, Palette::WOOD_MID);

    // Subtle horizontal wood grain streaks
    for (int i = 1; i <= 3; ++i) {
        float gy = inner.y + (inner.height * static_cast<float>(i)) / 4.0f;
        DrawLineEx({inner.x + 12.0f, gy}, {inner.x + inner.width - 12.0f, gy}, 2.0f, ColorAlpha(Palette::WOOD_DARK, 0.35f));
    }

    // Warm sunlit top highlight & darker bottom bevel
    Rectangle topBevel{inner.x + 8.0f, inner.y + 2.0f, inner.width - 16.0f, std::min(12.0f, inner.height * 0.22f)};
    DrawRectangleRounded(topBevel, 0.6f, 8, ColorAlpha(Palette::WOOD_LIGHT, 0.42f));
    Rectangle botBevel{inner.x + 8.0f, inner.y + inner.height - 9.0f, inner.width - 16.0f, 7.0f};
    DrawRectangleRounded(botBevel, 0.6f, 8, ColorAlpha(Palette::INK, 0.22f));

    // Crisp cartoon ink outline + warm wood trim
    DrawRectangleRoundedLinesEx(inner, roundness * 0.85f, 14, 1.8f, ColorAlpha(Palette::WOOD_LIGHT, 0.55f));
    DrawRectangleRoundedLinesEx(rect, roundness, 16, 3.0f, Palette::INK);
}

void DrawGlossyRect(Rectangle rect, Color topColor, Color bottomColor, Color borderColor, float roundness, float borderThickness) {
    // 3D bottom bevel / shadow
    DrawRectangleRounded({rect.x, rect.y + 3.5f, rect.width, rect.height}, roundness, 14, ColorAlpha(Palette::INK, 0.42f));

    // Base fill + darker bottom half for rich 2-tone glossy gradient feel
    DrawRectangleRounded(rect, roundness, 14, bottomColor);
    Rectangle topHalf{rect.x + 1.5f, rect.y + 1.5f, rect.width - 3.0f, rect.height * 0.54f};
    DrawRectangleRounded(topHalf, roundness, 12, topColor);

    // Soft glass highlight pill near top edge
    if (rect.width > 18.0f && rect.height > 14.0f) {
        Rectangle shine{rect.x + 6.0f, rect.y + 2.5f, rect.width - 12.0f, std::max(3.5f, rect.height * 0.26f)};
        DrawRectangleRounded(shine, 0.75f, 8, ColorAlpha(WHITE, 0.34f));
    }

    // Subtle bottom inner rim glow
    if (rect.width > 20.0f && rect.height > 18.0f) {
        Rectangle botGlow{rect.x + 10.0f, rect.y + rect.height - 5.0f, rect.width - 20.0f, 2.5f};
        DrawRectangleRounded(botGlow, 0.5f, 6, ColorAlpha(WHITE, 0.16f));
    }

    // Outline
    DrawRectangleRoundedLinesEx(rect, roundness, 14, borderThickness + 1.5f, Palette::INK);
    if (borderColor.a > 0) {
        DrawRectangleRoundedLinesEx(rect, roundness, 14, borderThickness * 0.7f, borderColor);
    }
}

void DrawCenteredText(const char* text, int centerX, int y, int fontSize, Color color) {
    int width = MeasureTextSmooth(text, fontSize);
    DrawTextSmooth(text, centerX - width / 2, y, fontSize, color);
}

void DrawOutlinedText(const char* text, int x, int y, int fontSize, Color fillColor, Color outlineColor, int outlinePx) {
    int o = std::max(1, outlinePx);
    // Smooth multi-angle cartoon outline + subtle drop depth
    DrawTextSmooth(text, x + o, y + o + 1, fontSize, ColorAlpha(outlineColor, 0.75f));
    DrawTextSmooth(text, x - o, y, fontSize, outlineColor);
    DrawTextSmooth(text, x + o, y, fontSize, outlineColor);
    DrawTextSmooth(text, x, y - o, fontSize, outlineColor);
    DrawTextSmooth(text, x, y + o, fontSize, outlineColor);
    DrawTextSmooth(text, x - o, y - o, fontSize, outlineColor);
    DrawTextSmooth(text, x + o, y - o, fontSize, outlineColor);
    DrawTextSmooth(text, x - o, y + o, fontSize, outlineColor);
    DrawTextSmooth(text, x + o, y + o, fontSize, outlineColor);
    DrawTextSmooth(text, x, y, fontSize, fillColor);
}

void DrawCenteredOutlinedText(const char* text, int centerX, int y, int fontSize, Color fillColor, Color outlineColor, int outlinePx) {
    int width = MeasureTextSmooth(text, fontSize);
    DrawOutlinedText(text, centerX - width / 2, y, fontSize, fillColor, outlineColor, outlinePx);
}

void DrawCenteredTextShadow(const char* text, int centerX, int y, int fontSize, Color color, Color shadowColor) {
    int outline = (fontSize >= 26) ? 2 : 1;
    DrawCenteredOutlinedText(text, centerX, y, fontSize, color, shadowColor, outline);
}

void DrawProgressBar(Rectangle rect, float progress, Color fillColor, Color bgColor, Color borderColor, const char* label) {
    float p = std::clamp(progress, 0.0f, 1.0f);

    // Chunky shadow
    DrawRectangleRounded({rect.x + 2.0f, rect.y + 3.0f, rect.width, rect.height}, 0.50f, 10, ColorAlpha(Palette::INK, 0.38f));
    DrawRectangleRounded(rect, 0.50f, 10, bgColor);

    if (p > 0.005f) {
        Rectangle fillRect{
            rect.x + 2.5f,
            rect.y + 2.5f,
            std::max(8.0f, (rect.width - 5.0f) * p),
            rect.height - 5.0f
        };
        DrawRectangleRounded(fillRect, 0.50f, 10, fillColor);

        // Cel-shaded bottom lip
        Rectangle shade{
            fillRect.x + 3.0f,
            fillRect.y + fillRect.height * 0.62f,
            std::max(0.0f, fillRect.width - 6.0f),
            fillRect.height * 0.34f
        };
        if (shade.width > 4.0f) {
            DrawRectangleRounded(shade, 0.5f, 6, ColorAlpha(Palette::INK, 0.18f));
        }

        // Bright cartoon candy specular streak on top
        Rectangle shine{
            fillRect.x + 5.0f,
            fillRect.y + 2.0f,
            std::max(0.0f, fillRect.width - 10.0f),
            std::max(2.5f, fillRect.height * 0.30f)
        };
        if (shine.width > 6.0f) {
            DrawRectangleRounded(shine, 0.6f, 6, ColorAlpha(WHITE, 0.42f));
        }
    }

    // Thick comic ink + crisp border
    DrawRectangleRoundedLinesEx(rect, 0.50f, 10, 3.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(rect, 0.50f, 10, 1.5f, borderColor);

    if (label && label[0] != '\0') {
        int fontSize = std::max(12, static_cast<int>(rect.height * 0.58f));
        DrawCenteredOutlinedText(label,
                                 static_cast<int>(rect.x + rect.width * 0.5f),
                                 static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f),
                                 fontSize, WHITE, Palette::INK, 1);
    }
}

void DrawGamepadIcon(Vector2 center, float scale, Color color) {
    float w = 26.0f * scale;
    float h = 16.0f * scale;
    Rectangle body{center.x - w * 0.5f, center.y - h * 0.5f, w, h};
    // Thick ink silhouette behind
    DrawCircleV({center.x - w * 0.35f, center.y + h * 0.30f}, 7.0f * scale, Palette::INK);
    DrawCircleV({center.x + w * 0.35f, center.y + h * 0.30f}, 7.0f * scale, Palette::INK);
    DrawRectangleRounded({body.x - 1.5f * scale, body.y - 1.5f * scale, body.width + 3.0f * scale, body.height + 3.0f * scale},
                         0.65f, 8, Palette::INK);

    DrawRectangleRounded(body, 0.65f, 8, color);
    DrawCircleV({center.x - w * 0.35f, center.y + h * 0.30f}, 5.5f * scale, color);
    DrawCircleV({center.x + w * 0.35f, center.y + h * 0.30f}, 5.5f * scale, color);

    // D-pad & colorful candy buttons
    DrawRectangle(static_cast<int>(center.x - w * 0.30f), static_cast<int>(center.y - 1.5f * scale),
                  static_cast<int>(7.0f * scale), static_cast<int>(3.0f * scale), Palette::INK);
    DrawRectangle(static_cast<int>(center.x - w * 0.30f + 2.0f * scale), static_cast<int>(center.y - 3.5f * scale),
                  static_cast<int>(3.0f * scale), static_cast<int>(7.0f * scale), Palette::INK);
    DrawCircleV({center.x + w * 0.22f, center.y + 1.5f * scale}, 2.2f * scale, Palette::UI_GREEN);
    DrawCircleV({center.x + w * 0.32f, center.y - 1.5f * scale}, 2.2f * scale, Palette::UI_GOLD);
}

void DrawControllerStatusCard(Rectangle rect, PlayerId player, const PlayerInputState& state) {
    const bool isTupi = (player == PlayerId::Tupi);
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color statusColor = state.gamepadConnected ? Palette::UI_GREEN : Palette::UI_AMBER;

    // Soft outer neon glow around player card (like reference footer HUD)
    DrawRectangleRounded({rect.x - 3.0f, rect.y - 3.0f, rect.width + 6.0f, rect.height + 6.0f},
                         0.24f, 12, ColorAlpha(accent, 0.28f));
    DrawPanel(rect, {24, 34, 52, 246}, accent, 0.22f, 2.6f);

    // Header: Player name with crisp comic outline
    const char* name = isTupi ? "P1 TUPI" : "P2 RARA";
    DrawOutlinedText(name, static_cast<int>(rect.x + 16), static_cast<int>(rect.y + 8), 18, accent, Palette::INK, 1);

    // Connection status badge on top-right
    std::string statusText = state.gamepadConnected ? "Connected" : "Keyboard Mode";
    int statusW = MeasureTextSmooth(statusText.c_str(), 13) + 24;
    Rectangle pill{rect.x + rect.width - statusW - 10.0f, rect.y + 7.0f, static_cast<float>(statusW), 22.0f};
    DrawRectangleRounded(pill, 0.55f, 8, ColorAlpha(statusColor, 0.18f));
    DrawRectangleRoundedLinesEx(pill, 0.55f, 8, 1.8f, statusColor);
    DrawCircle(static_cast<int>(pill.x + 11), static_cast<int>(pill.y + pill.height * 0.5f), 4.0f, statusColor);
    DrawTextSmooth(statusText.c_str(), static_cast<int>(pill.x + 19), static_cast<int>(pill.y + 4), 13, statusColor);

    // Device / control hint line
    std::string subLine = state.gamepadConnected
        ? ("GP" + std::to_string(state.gamepadIndex) + ": " + state.gamepadName)
        : ("Kontrol: " + state.controlHint);
    DrawTextSmooth(subLine.c_str(), static_cast<int>(rect.x + 16), static_cast<int>(rect.y + 32), 13, Palette::UI_TEXT);

    // Glossy arcade button chips at bottom of card (matching reference footer!)
    float chipY = rect.y + 52.0f;
    float chipH = 23.0f;
    bool moving = (std::fabs(state.move.x) > 0.1f || std::fabs(state.move.y) > 0.1f);

    auto drawChip = [&](float x, float w, const char* label, bool active, Color idleTop, Color idleBot, Color activeTop) {
        Rectangle r{x, chipY + (active ? 1.5f : 0.0f), w, chipH};
        Color topC = active ? activeTop : idleTop;
        Color botC = active ? ColorBrightness(activeTop, -0.22f) : idleBot;
        Color rimC = active ? WHITE : ColorAlpha(WHITE, 0.35f);
        DrawGlossyRect(r, topC, botC, rimC, 0.52f, 1.6f);
        DrawCenteredOutlinedText(label, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 5),
                                 12, WHITE, Palette::INK, 1);
    };

    const char* a1Label = state.gamepadConnected ? "Aksi 1 (A)" : (isTupi ? "Aksi 1 (F)" : "Aksi 1 (K)");
    const char* a2Label = state.gamepadConnected ? "Aksi 2 (X)" : (isTupi ? "Aksi 2 (G)" : "Aksi 2 (L)");

    // GERAK chip (slate-blue idle -> bright sky-blue when moving)
    drawChip(rect.x + 14.0f, 70.0f, "GERAK", moving,
             {64, 80, 108, 255}, {44, 56, 78, 255}, {72, 186, 255, 255});

    if (isTupi) {
        // P1 Tupi: Aksi 1 vibrant green, Aksi 2 warm orange (like reference!)
        drawChip(rect.x + 90.0f, 98.0f, a1Label, state.action1Down,
                 {112, 214, 72, 255}, {72, 168, 42, 255}, {154, 246, 98, 255});
        drawChip(rect.x + 194.0f, 96.0f, a2Label, state.action2Down,
                 {255, 146, 52, 255}, {216, 98, 24, 255}, {255, 206, 76, 255});
    } else {
        // P2 Rara: Aksi 1 sky blue, Aksi 2 candy pink (like reference!)
        drawChip(rect.x + 90.0f, 98.0f, a1Label, state.action1Down,
                 {68, 178, 250, 255}, {36, 128, 214, 255}, {122, 216, 255, 255});
        drawChip(rect.x + 194.0f, 96.0f, a2Label, state.action2Down,
                 {248, 102, 174, 255}, {204, 56, 132, 255}, {255, 162, 212, 255});
    }
}

void DrawTrophyIcon(Vector2 center, float scale, Color color) {
    // Ink silhouette for handles
    DrawCircleLinesV({center.x - 12.0f * scale, center.y - 4.0f * scale}, 6.5f * scale, Palette::INK);
    DrawCircleLinesV({center.x + 12.0f * scale, center.y - 4.0f * scale}, 6.5f * scale, Palette::INK);
    DrawCircleLinesV({center.x - 12.0f * scale, center.y - 4.0f * scale}, 5.2f * scale, color);
    DrawCircleLinesV({center.x + 12.0f * scale, center.y - 4.0f * scale}, 5.2f * scale, color);

    // Cup bowl with comic ink outline + bright shine
    Rectangle cup{center.x - 10.5f * scale, center.y - 12.5f * scale, 21.0f * scale, 16.0f * scale};
    DrawRectangleRounded(cup, 0.48f, 8, color);
    DrawRectangleRoundedLinesEx(cup, 0.48f, 8, 2.2f * scale, Palette::INK);
    DrawRectangleRounded({cup.x + 3.2f * scale, cup.y + 2.5f * scale, 4.2f * scale, 8.5f * scale},
                         0.55f, 4, ColorAlpha(WHITE, 0.60f));

    // Stem & chunky pedestal
    Rectangle stem{center.x - 3.0f * scale, center.y + 3.0f * scale, 6.0f * scale, 6.5f * scale};
    DrawRectangleRec(stem, color);
    DrawRectangleLinesEx(stem, 1.8f * scale, Palette::INK);

    Rectangle base{center.x - 10.0f * scale, center.y + 8.5f * scale, 20.0f * scale, 6.0f * scale};
    DrawRectangleRounded(base, 0.45f, 4, ColorBrightness(color, -0.18f));
    DrawRectangleRoundedLinesEx(base, 0.45f, 4, 2.0f * scale, Palette::INK);
}

void DrawComicStarburst(Vector2 center, float innerR, float outerR, int spikes, float rotationDeg, Color fillColor, Color outlineColor) {
    int count = std::max(5, spikes);
    float step = (2.0f * PI) / static_cast<float>(count * 2);
    float rotRad = rotationDeg * DEG2RAD;

    auto pt = [&](int idx, float scale) -> Vector2 {
        float ang = rotRad + static_cast<float>(idx) * step;
        float r = ((idx % 2 == 0) ? outerR : innerR) * scale;
        return {center.x + std::cos(ang) * r, center.y + std::sin(ang) * r};
    };

    // Thick ink outer starburst
    for (int i = 0; i < count * 2; ++i) {
        Vector2 p1 = pt(i, 1.12f);
        Vector2 p2 = pt((i + 1) % (count * 2), 1.12f);
        DrawTriangle(center, p2, p1, outlineColor);
    }
    // Bright comic fill starburst
    for (int i = 0; i < count * 2; ++i) {
        Vector2 p1 = pt(i, 1.0f);
        Vector2 p2 = pt((i + 1) % (count * 2), 1.0f);
        DrawTriangle(center, p2, p1, fillColor);
    }
}

void DrawMenuButton(Rectangle rect, const char* label, bool selected, Color accentColor, float animTime) {
    float bounceY = selected ? (std::sin(animTime * 8.0f) * 2.0f - 2.0f) : 0.0f;
    Rectangle r{rect.x, rect.y + bounceY, rect.width, rect.height};

    if (selected) {
        float pulse = 0.5f + 0.5f * std::sin(animTime * 8.0f);
        Rectangle glow{r.x - 6.0f, r.y - 6.0f, r.width + 12.0f, r.height + 12.0f};
        DrawRectangleRounded(glow, 0.38f, 10, ColorAlpha(Palette::UI_GOLD, 0.24f + 0.16f * pulse));
    }

    Color topCol = selected ? ColorBrightness(accentColor, 0.14f) : Color{56, 76, 110, 255};
    Color botCol = selected ? ColorBrightness(accentColor, -0.22f) : Color{36, 50, 76, 255};
    Color rimCol = selected ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.25f);
    DrawGlossyRect(r, topCol, botCol, rimCol, 0.36f, selected ? 3.0f : 2.0f);

    if (selected) {
        DrawComicStarburst({r.x + 22.0f, r.y + r.height * 0.5f}, 4.5f, 9.5f, 5, animTime * 40.0f, Palette::UI_GOLD, Palette::INK);
        DrawComicStarburst({r.x + r.width - 22.0f, r.y + r.height * 0.5f}, 4.5f, 9.5f, 5, -animTime * 40.0f, Palette::UI_GOLD, Palette::INK);
    }

    int fontSize = 21;
    int textY = static_cast<int>(r.y + (r.height - fontSize) * 0.5f);
    DrawCenteredOutlinedText(label, static_cast<int>(r.x + r.width * 0.5f), textY,
                             fontSize, selected ? WHITE : Palette::UI_TEXT, Palette::INK, selected ? 2 : 1);
}

void DrawStatPill(Rectangle rect, const char* label, const char* value, Color accentColor) {
    DrawPanel(rect, Palette::UI_PANEL_LIGHT, accentColor, 0.28f, 2.0f);
    DrawCenteredText(label, static_cast<int>(rect.x + rect.width * 0.5f),
                     static_cast<int>(rect.y + 6.0f), 11, Palette::UI_MUTED);
    DrawCenteredOutlinedText(value, static_cast<int>(rect.x + rect.width * 0.5f),
                             static_cast<int>(rect.y + 20.0f), 18, accentColor, Palette::INK, 1);
}

} // namespace UIHelper

} // namespace trp
