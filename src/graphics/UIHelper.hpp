#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "raylib.h"

namespace trp {

namespace UIHelper {

void InitFonts();
void ShutdownFonts();
void DrawTextSmooth(const char* text, int x, int y, int fontSize, Color color);
int MeasureTextSmooth(const char* text, int fontSize);

void DrawPanel(Rectangle rect, Color bgColor, Color borderColor, float roundness = 0.2f, float borderThickness = 2.5f);
void DrawWoodBanner(Rectangle rect, float roundness = 0.24f);
void DrawGlossyRect(Rectangle rect, Color topColor, Color bottomColor, Color borderColor, float roundness = 0.35f, float borderThickness = 2.5f);
void DrawCenteredText(const char* text, int centerX, int y, int fontSize, Color color);
void DrawCenteredTextShadow(const char* text, int centerX, int y, int fontSize, Color color, Color shadowColor = Palette::INK);
void DrawOutlinedText(const char* text, int x, int y, int fontSize, Color fillColor, Color outlineColor = Palette::INK, int outlinePx = 2);
void DrawCenteredOutlinedText(const char* text, int centerX, int y, int fontSize, Color fillColor, Color outlineColor = Palette::INK, int outlinePx = 2);
void DrawProgressBar(Rectangle rect, float progress, Color fillColor, Color bgColor, Color borderColor, const char* label = nullptr);

// Hub controller status card with live input feedback for testing joysticks
void DrawControllerStatusCard(Rectangle rect, PlayerId player, const PlayerInputState& state);

// Simple procedural icons & polished modal widgets
void DrawGamepadIcon(Vector2 center, float scale, Color color);
void DrawTrophyIcon(Vector2 center, float scale, Color color);
void DrawComicStarburst(Vector2 center, float innerR, float outerR, int spikes, float rotationDeg, Color fillColor, Color outlineColor = Palette::INK);
void DrawMenuButton(Rectangle rect, const char* label, bool selected, Color accentColor, float animTime = 0.0f);
void DrawStatPill(Rectangle rect, const char* label, const char* value, Color accentColor);

} // namespace UIHelper

} // namespace trp
