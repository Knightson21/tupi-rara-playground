#pragma once

#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "raylib.h"

namespace trp {

namespace UIHelper {

void DrawPanel(Rectangle rect, Color bgColor, Color borderColor, float roundness = 0.2f, float borderThickness = 2.0f);
void DrawCenteredText(const char* text, int centerX, int y, int fontSize, Color color);
void DrawCenteredTextShadow(const char* text, int centerX, int y, int fontSize, Color color, Color shadowColor = {0, 0, 0, 140});
void DrawProgressBar(Rectangle rect, float progress, Color fillColor, Color bgColor, Color borderColor, const char* label = nullptr);

// Hub controller status card with live input feedback for testing joysticks
void DrawControllerStatusCard(Rectangle rect, PlayerId player, const PlayerInputState& state);

// Simple procedural icons & polished modal widgets
void DrawGamepadIcon(Vector2 center, float scale, Color color);
void DrawTrophyIcon(Vector2 center, float scale, Color color);
void DrawMenuButton(Rectangle rect, const char* label, bool selected, Color accentColor, float animTime = 0.0f);
void DrawStatPill(Rectangle rect, const char* label, const char* value, Color accentColor);

} // namespace UIHelper

} // namespace trp
