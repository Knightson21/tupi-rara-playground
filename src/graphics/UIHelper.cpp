#include "graphics/UIHelper.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace trp {

namespace UIHelper {

void DrawPanel(Rectangle rect, Color bgColor, Color borderColor, float roundness, float borderThickness) {
    DrawRectangleRounded(rect, roundness, 12, bgColor);
    if (borderThickness > 0.0f && borderColor.a > 0) {
        DrawRectangleRoundedLinesEx(rect, roundness, 12, borderThickness, borderColor);
    }
}

void DrawCenteredText(const char* text, int centerX, int y, int fontSize, Color color) {
    int width = MeasureText(text, fontSize);
    DrawText(text, centerX - width / 2, y, fontSize, color);
}

void DrawCenteredTextShadow(const char* text, int centerX, int y, int fontSize, Color color, Color shadowColor) {
    int width = MeasureText(text, fontSize);
    DrawText(text, centerX - width / 2 + 2, y + 2, fontSize, shadowColor);
    DrawText(text, centerX - width / 2, y, fontSize, color);
}

void DrawProgressBar(Rectangle rect, float progress, Color fillColor, Color bgColor, Color borderColor, const char* label) {
    float p = std::clamp(progress, 0.0f, 1.0f);
    DrawRectangleRounded(rect, 0.45f, 10, bgColor);

    if (p > 0.005f) {
        Rectangle fillRect{
            rect.x + 2.0f,
            rect.y + 2.0f,
            std::max(6.0f, (rect.width - 4.0f) * p),
            rect.height - 4.0f
        };
        DrawRectangleRounded(fillRect, 0.45f, 10, fillColor);

        // Top glossy highlight
        Rectangle shine{
            fillRect.x + 4.0f,
            fillRect.y + 2.0f,
            std::max(0.0f, fillRect.width - 8.0f),
            fillRect.height * 0.35f
        };
        if (shine.width > 4.0f) {
            DrawRectangleRounded(shine, 0.5f, 6, ColorAlpha(WHITE, 0.25f));
        }
    }

    DrawRectangleRoundedLinesEx(rect, 0.45f, 10, 2.0f, borderColor);

    if (label && label[0] != '\0') {
        int fontSize = std::max(12, static_cast<int>(rect.height * 0.58f));
        DrawCenteredTextShadow(label,
                               static_cast<int>(rect.x + rect.width * 0.5f),
                               static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f),
                               fontSize, WHITE);
    }
}

void DrawGamepadIcon(Vector2 center, float scale, Color color) {
    float w = 26.0f * scale;
    float h = 16.0f * scale;
    Rectangle body{center.x - w * 0.5f, center.y - h * 0.5f, w, h};
    DrawRectangleRounded(body, 0.65f, 8, color);
    // Grips
    DrawCircleV({center.x - w * 0.35f, center.y + h * 0.30f}, 5.5f * scale, color);
    DrawCircleV({center.x + w * 0.35f, center.y + h * 0.30f}, 5.5f * scale, color);
    // D-pad & face buttons
    Color detail = {26, 34, 48, 220};
    DrawRectangle(static_cast<int>(center.x - w * 0.30f), static_cast<int>(center.y - 1.5f * scale),
                  static_cast<int>(7.0f * scale), static_cast<int>(3.0f * scale), detail);
    DrawRectangle(static_cast<int>(center.x - w * 0.30f + 2.0f * scale), static_cast<int>(center.y - 3.5f * scale),
                  static_cast<int>(3.0f * scale), static_cast<int>(7.0f * scale), detail);
    DrawCircleV({center.x + w * 0.22f, center.y + 1.5f * scale}, 2.0f * scale, detail);
    DrawCircleV({center.x + w * 0.32f, center.y - 1.5f * scale}, 2.0f * scale, detail);
}

void DrawControllerStatusCard(Rectangle rect, PlayerId player, const PlayerInputState& state) {
    const bool isTupi = (player == PlayerId::Tupi);
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color statusColor = state.gamepadConnected ? Palette::UI_GREEN : Palette::UI_AMBER;

    DrawPanel(rect, Palette::UI_PANEL, ColorAlpha(accent, 0.85f), 0.18f, 2.0f);

    // Accent strip on left edge
    Rectangle strip{rect.x + 5.0f, rect.y + 7.0f, 6.0f, rect.height - 14.0f};
    DrawRectangleRounded(strip, 0.5f, 6, accent);

    // Header: Player name + status pill
    const char* name = isTupi ? "P1 TUPI" : "P2 RARA";
    DrawText(name, static_cast<int>(rect.x + 20), static_cast<int>(rect.y + 9), 18, accent);

    // Connection status badge on top-right
    std::string statusText = state.gamepadConnected ? "Connected" : "Keyboard Mode";
    int statusW = MeasureText(statusText.c_str(), 13) + 22;
    Rectangle pill{rect.x + rect.width - statusW - 12.0f, rect.y + 8.0f, static_cast<float>(statusW), 21.0f};
    DrawRectangleRounded(pill, 0.5f, 8, ColorAlpha(statusColor, 0.20f));
    DrawRectangleRoundedLinesEx(pill, 0.5f, 8, 1.5f, statusColor);
    DrawCircle(static_cast<int>(pill.x + 10), static_cast<int>(pill.y + pill.height * 0.5f), 4.0f, statusColor);
    DrawText(statusText.c_str(), static_cast<int>(pill.x + 18), static_cast<int>(pill.y + 4), 13, statusColor);

    // Device / control hint line
    std::string subLine = state.gamepadConnected
        ? ("GP" + std::to_string(state.gamepadIndex) + ": " + state.gamepadName)
        : ("Kontrol: " + state.controlHint);
    DrawText(subLine.c_str(), static_cast<int>(rect.x + 20), static_cast<int>(rect.y + 32), 13, Palette::UI_MUTED);

    // Live button feedback chips at bottom of card
    float chipY = rect.y + 52.0f;
    float chipH = 20.0f;
    bool moving = (std::fabs(state.move.x) > 0.1f || std::fabs(state.move.y) > 0.1f);

    auto drawChip = [&](float x, float w, const char* label, bool active, Color activeCol) {
        Rectangle r{x, chipY, w, chipH};
        Color bg = active ? activeCol : Color{54, 66, 86, 200};
        DrawRectangleRounded(r, 0.45f, 6, bg);
        DrawCenteredText(label, static_cast<int>(r.x + r.width * 0.5f), static_cast<int>(r.y + 4),
                         12, active ? BLACK : Palette::UI_TEXT);
    };

    const char* a1Label = state.gamepadConnected ? "Aksi 1 (A)" : (isTupi ? "Aksi 1 (F)" : "Aksi 1 (K)");
    const char* a2Label = state.gamepadConnected ? "Aksi 2 (X)" : (isTupi ? "Aksi 2 (G)" : "Aksi 2 (L)");

    drawChip(rect.x + 20.0f, 66.0f, "GERAK", moving, Palette::UI_GREEN);
    drawChip(rect.x + 92.0f, 94.0f, a1Label, state.action1Down, Palette::UI_GOLD);
    drawChip(rect.x + 192.0f, 94.0f, a2Label, state.action2Down, accent);
}

void DrawTrophyIcon(Vector2 center, float scale, Color color) {
    // Handles
    DrawCircleLinesV({center.x - 12.0f * scale, center.y - 4.0f * scale}, 5.5f * scale, color);
    DrawCircleLinesV({center.x + 12.0f * scale, center.y - 4.0f * scale}, 5.5f * scale, color);
    // Cup bowl
    Rectangle cup{center.x - 10.0f * scale, center.y - 12.0f * scale, 20.0f * scale, 15.0f * scale};
    DrawRectangleRounded(cup, 0.45f, 8, color);
    DrawRectangleRounded({cup.x + 3.0f * scale, cup.y + 2.0f * scale, 4.0f * scale, 8.0f * scale},
                         0.5f, 4, ColorAlpha(WHITE, 0.45f));
    // Stem & pedestal
    DrawRectangle(static_cast<int>(center.x - 2.5f * scale), static_cast<int>(center.y + 2.0f * scale),
                  static_cast<int>(5.0f * scale), static_cast<int>(7.0f * scale), color);
    DrawRectangleRounded({center.x - 9.0f * scale, center.y + 8.0f * scale, 18.0f * scale, 5.0f * scale},
                         0.4f, 4, ColorBrightness(color, -0.2f));
}

void DrawMenuButton(Rectangle rect, const char* label, bool selected, Color accentColor, float animTime) {
    if (selected) {
        float pulse = 0.5f + 0.5f * std::sin(animTime * 7.5f);
        Rectangle glow{rect.x - 4.0f, rect.y - 4.0f, rect.width + 8.0f, rect.height + 8.0f};
        DrawRectangleRounded(glow, 0.34f, 10, ColorAlpha(accentColor, 0.18f + 0.14f * pulse));
    }

    Color bg = selected ? accentColor : Palette::UI_PANEL_LIGHT;
    Color border = selected ? Palette::UI_GOLD : Palette::UI_BORDER;
    DrawPanel(rect, bg, border, 0.30f, selected ? 2.5f : 1.5f);

    if (selected) {
        Rectangle shine{rect.x + 6.0f, rect.y + 3.0f, rect.width - 12.0f, rect.height * 0.34f};
        DrawRectangleRounded(shine, 0.5f, 6, ColorAlpha(WHITE, 0.18f));
    }

    std::string text = selected ? (std::string(">  ") + label + "  <") : label;
    int fontSize = 21;
    int textY = static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f);
    if (selected) {
        DrawCenteredTextShadow(text.c_str(), static_cast<int>(rect.x + rect.width * 0.5f), textY, fontSize, WHITE);
    } else {
        DrawCenteredText(text.c_str(), static_cast<int>(rect.x + rect.width * 0.5f), textY, fontSize, Palette::UI_TEXT);
    }
}

void DrawStatPill(Rectangle rect, const char* label, const char* value, Color accentColor) {
    DrawPanel(rect, Palette::UI_PANEL_LIGHT, ColorAlpha(accentColor, 0.65f), 0.25f, 1.5f);
    DrawCenteredText(label, static_cast<int>(rect.x + rect.width * 0.5f),
                     static_cast<int>(rect.y + 6.0f), 11, Palette::UI_MUTED);
    DrawCenteredTextShadow(value, static_cast<int>(rect.x + rect.width * 0.5f),
                           static_cast<int>(rect.y + 21.0f), 18, accentColor);
}

} // namespace UIHelper

} // namespace trp
