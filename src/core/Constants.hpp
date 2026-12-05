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
    // Comic Ink Outline (warm deep plum-charcoal for lively cartoon look)
    constexpr Color INK            = {36, 26, 44, 255};
    constexpr Color INK_SOFT       = {54, 40, 66, 200};

    // Tupi (Player 1) — Energetic Squirrel/Fox cartoon hero: juicy tangerine & sky-blue scarf
    constexpr Color TUPI_PRIMARY   = {255, 134, 54, 255};
    constexpr Color TUPI_SECONDARY = {255, 214, 156, 255};
    constexpr Color TUPI_ACCENT    = {48, 168, 248, 255};
    constexpr Color TUPI_DARK      = {164, 68, 24, 255};

    // Rara (Player 2) — Cheerful Bunny cartoon heroine: candy rose-pink & mint ribbon
    constexpr Color RARA_PRIMARY   = {248, 96, 158, 255};
    constexpr Color RARA_SECONDARY = {255, 224, 238, 255};
    constexpr Color RARA_ACCENT    = {62, 222, 180, 255};
    constexpr Color RARA_DARK      = {156, 38, 92, 255};

    // Playground environment — sunny vibrant storybook meadow
    constexpr Color GRASS_LIGHT    = {132, 218, 108, 255};
    constexpr Color GRASS_DARK     = {110, 198, 92, 255};
    constexpr Color PATH_BASE      = {248, 222, 168, 255};
    constexpr Color PATH_BORDER    = {210, 170, 110, 255};
    constexpr Color WOOD_LIGHT     = {206, 142, 78, 255};
    constexpr Color WOOD_DARK      = {126, 78, 38, 255};

    // UI colors — crisp cartoon panels with bright candy accents
    constexpr Color UI_PANEL       = {32, 42, 62, 242};
    constexpr Color UI_PANEL_LIGHT = {50, 66, 94, 245};
    constexpr Color UI_BORDER      = {255, 255, 255, 65};
    constexpr Color UI_GOLD        = {255, 216, 56, 255};
    constexpr Color UI_GREEN       = {82, 226, 130, 255};
    constexpr Color UI_AMBER       = {255, 184, 64, 255};
    constexpr Color UI_RED         = {250, 84, 96, 255};
    constexpr Color UI_TEXT        = {252, 253, 255, 255};
    constexpr Color UI_MUTED       = {190, 206, 228, 255};
}

} // namespace trp
