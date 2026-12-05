#include "graphics/UIHelper.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace trp {

namespace UIHelper {

void DrawPanel(Rectangle rect, Color bgColor, Color borderColor, float roundness, float borderThickness) {
    // Chunky cartoon offset drop-shadow (solid comic pop!)
    Rectangle shadow{rect.x + 3.0f, rect.y + 5.0f, rect.width, rect.height};
    DrawRectangleRounded(shadow, roundness, 12, ColorAlpha(Palette::INK, 0.42f));

    // Main panel fill
    DrawRectangleRounded(rect, roundness, 12, bgColor);

    // Subtle candy top highlight strip
    if (rect.height >= 26.0f && rect.width >= 40.0f) {
        Rectangle gloss{rect.x + 8.0f, rect.y + 3.0f, rect.width - 16.0f, std::min(10.0f, rect.height * 0.22f)};
        DrawRectangleRounded(gloss, 0.65f, 6, ColorAlpha(WHITE, 0.11f));
    }

    // Thick comic outer ink + bright inner accent rim
    if (borderThickness > 0.0f && borderColor.a > 0) {
        DrawRectangleRoundedLinesEx(rect, roundness, 12, borderThickness + 2.0f, Palette::INK);
        DrawRectangleRoundedLinesEx(rect, roundness, 12, borderThickness, borderColor);
    } else {
        DrawRectangleRoundedLinesEx(rect, roundness, 12, 2.0f, Palette::INK);
    }
}

void DrawCenteredText(const char* text, int centerX, int y, int fontSize, Color color) {
    int width = MeasureText(text, fontSize);
    DrawText(text, centerX - width / 2, y, fontSize, color);
}

void DrawOutlinedText(const char* text, int x, int y, int fontSize, Color fillColor, Color outlineColor, int outlinePx) {
    int o = std::max(1, outlinePx);
    // Bold comic outline + subtle drop depth
    DrawText(text, x + o, y + o + 1, fontSize, ColorAlpha(outlineColor, 0.75f));
    DrawText(text, x - o, y, fontSize, outlineColor);
    DrawText(text, x + o, y, fontSize, outlineColor);
    DrawText(text, x, y - o, fontSize, outlineColor);
    DrawText(text, x, y + o, fontSize, outlineColor);
    DrawText(text, x - o, y - o, fontSize, outlineColor);
    DrawText(text, x + o, y - o, fontSize, outlineColor);
    DrawText(text, x - o, y + o, fontSize, outlineColor);
    DrawText(text, x + o, y + o, fontSize, outlineColor);
    DrawText(text, x, y, fontSize, fillColor);
}

void DrawCenteredOutlinedText(const char* text, int centerX, int y, int fontSize, Color fillColor, Color outlineColor, int outlinePx) {
    int width = MeasureText(text, fontSize);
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

    DrawPanel(rect, Palette::UI_PANEL, accent, 0.22f, 2.5f);

    // Chunky cartoon accent ribbon on left edge
    Rectangle strip{rect.x + 6.0f, rect.y + 8.0f, 8.0f, rect.height - 16.0f};
    DrawRectangleRounded(strip, 0.5f, 6, accent);
    DrawRectangleRoundedLinesEx(strip, 0.5f, 6, 1.5f, Palette::INK);

    // Header: Player name with comic outline
    const char* name = isTupi ? "P1 TUPI" : "P2 RARA";
    DrawOutlinedText(name, static_cast<int>(rect.x + 22), static_cast<int>(rect.y + 8), 18, accent, Palette::INK, 1);

    // Connection status badge on top-right
    std::string statusText = state.gamepadConnected ? "Connected" : "Keyboard Mode";
    int statusW = MeasureText(statusText.c_str(), 13) + 24;
    Rectangle pill{rect.x + rect.width - statusW - 10.0f, rect.y + 8.0f, static_cast<float>(statusW), 22.0f};
    DrawRectangleRounded(pill, 0.55f, 8, ColorAlpha(statusColor, 0.22f));
    DrawRectangleRoundedLinesEx(pill, 0.55f, 8, 2.0f, statusColor);
    DrawCircle(static_cast<int>(pill.x + 11), static_cast<int>(pill.y + pill.height * 0.5f), 4.2f, statusColor);
    DrawText(statusText.c_str(), static_cast<int>(pill.x + 19), static_cast<int>(pill.y + 4), 13, statusColor);

    // Device / control hint line
    std::string subLine = state.gamepadConnected
        ? ("GP" + std::to_string(state.gamepadIndex) + ": " + state.gamepadName)
        : ("Kontrol: " + state.controlHint);
    DrawText(subLine.c_str(), static_cast<int>(rect.x + 22), static_cast<int>(rect.y + 32), 13, Palette::UI_MUTED);

    // Live button feedback chips at bottom of card (pop like arcade buttons!)
    float chipY = rect.y + 52.0f;
    float chipH = 22.0f;
    bool moving = (std::fabs(state.move.x) > 0.1f || std::fabs(state.move.y) > 0.1f);

    auto drawChip = [&](float x, float w, const char* label, bool active, Color activeCol) {
        Rectangle r{x, chipY + (active ? 1.5f : 0.0f), w, chipH};
        if (!active) {
            DrawRectangleRounded({r.x, r.y + 2.5f, r.width, r.height}, 0.5f, 6, Palette::INK);
        }
        Color bg = active ? activeCol : Color{58, 74, 102, 230};
        DrawRectangleRounded(r, 0.5f, 6, bg);
        DrawRectangleRoundedLinesEx(r, 0.5f, 6, 1.8f, Palette::INK);
        DrawCenteredText(label, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 5),
                         12, active ? Palette::INK : Palette::UI_TEXT);
    };

    const char* a1Label = state.gamepadConnected ? "Aksi 1 (A)" : (isTupi ? "Aksi 1 (F)" : "Aksi 1 (K)");
    const char* a2Label = state.gamepadConnected ? "Aksi 2 (X)" : (isTupi ? "Aksi 2 (G)" : "Aksi 2 (L)");

    drawChip(rect.x + 22.0f, 64.0f, "GERAK", moving, Palette::UI_GREEN);
    drawChip(rect.x + 92.0f, 94.0f, a1Label, state.action1Down, Palette::UI_GOLD);
    drawChip(rect.x + 192.0f, 94.0f, a2Label, state.action2Down, accent);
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
        Rectangle glow{r.x - 5.0f, r.y - 5.0f, r.width + 10.0f, r.height + 10.0f};
        DrawRectangleRounded(glow, 0.38f, 10, ColorAlpha(Palette::UI_GOLD, 0.22f + 0.16f * pulse));
    }

    // Thick cartoon 3D bottom lip (arcade button depth!)
    DrawRectangleRounded({r.x, r.y + 5.0f, r.width, r.height}, 0.34f, 10, Palette::INK);

    Color bg = selected ? accentColor : Palette::UI_PANEL_LIGHT;
    DrawRectangleRounded(r, 0.34f, 10, bg);

    // Glossy candy top highlight
    Rectangle shine{r.x + 8.0f, r.y + 3.0f, r.width - 16.0f, r.height * 0.34f};
    DrawRectangleRounded(shine, 0.6f, 6, ColorAlpha(WHITE, selected ? 0.32f : 0.10f));

    // Bold ink outline + gold trim when selected
    DrawRectangleRoundedLinesEx(r, 0.34f, 10, 3.0f, Palette::INK);
    if (selected) {
        DrawRectangleRoundedLinesEx({r.x + 2.0f, r.y + 2.0f, r.width - 4.0f, r.height - 4.0f},
                                    0.32f, 10, 2.0f, Palette::UI_GOLD);
    }

    std::string text = selected ? (std::string(">  ") + label + "  <") : label;
    int fontSize = 21;
    int textY = static_cast<int>(r.y + (r.height - fontSize) * 0.5f);
    DrawCenteredOutlinedText(text.c_str(), static_cast<int>(r.x + r.width * 0.5f), textY,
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
