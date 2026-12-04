#pragma once

#include "raylib.h"

namespace trp {

constexpr int SCREEN_WIDTH = 1280;
constexpr int SCREEN_HEIGHT = 720;
constexpr int TARGET_FPS = 60;
constexpr const char* WINDOW_TITLE = "Tupi & Rara Playground";

constexpr float HUB_ZONE_ACTIVATION_TIME = 1.5f;

enum class PlayerId : int {
    Tupi = 0,
    Rara = 1
};

constexpr int PLAYER_COUNT = 2;

namespace Palette {
    // Tupi (Player 1) — Energetic Squirrel/Fox theme: warm coral-orange & sky-blue scarf
    constexpr Color TUPI_PRIMARY   = {245, 130, 62, 255};
    constexpr Color TUPI_SECONDARY = {255, 198, 138, 255};
    constexpr Color TUPI_ACCENT    = {46, 152, 224, 255};
    constexpr Color TUPI_DARK      = {148, 66, 26, 255};

    // Rara (Player 2) — Cheerful Bunny theme: vibrant lavender-pink & mint ribbon
    constexpr Color RARA_PRIMARY   = {236, 98, 152, 255};
    constexpr Color RARA_SECONDARY = {255, 212, 228, 255};
    constexpr Color RARA_ACCENT    = {62, 206, 168, 255};
    constexpr Color RARA_DARK      = {142, 42, 86, 255};

    // Playground environment
    constexpr Color GRASS_LIGHT    = {124, 206, 108, 255};
    constexpr Color GRASS_DARK     = {106, 190, 94, 255};
    constexpr Color PATH_BASE      = {238, 212, 164, 255};
    constexpr Color PATH_BORDER    = {206, 174, 122, 255};
    constexpr Color WOOD_LIGHT     = {186, 132, 78, 255};
    constexpr Color WOOD_DARK      = {124, 82, 44, 255};

    // UI colors
    constexpr Color UI_PANEL       = {26, 34, 48, 225};
    constexpr Color UI_PANEL_LIGHT = {42, 54, 74, 235};
    constexpr Color UI_BORDER      = {255, 255, 255, 45};
    constexpr Color UI_GOLD        = {255, 208, 66, 255};
    constexpr Color UI_GREEN       = {78, 214, 126, 255};
    constexpr Color UI_AMBER       = {255, 180, 68, 255};
    constexpr Color UI_RED         = {238, 86, 92, 255};
    constexpr Color UI_TEXT        = {248, 250, 254, 255};
    constexpr Color UI_MUTED       = {180, 194, 214, 255};
}

} // namespace trp
