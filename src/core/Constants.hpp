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
    // Warm deep espresso-plum cartoon ink outline (softer & richer than pure black)
    constexpr Color INK            = {50, 28, 36, 255};
    constexpr Color INK_SOFT       = {72, 44, 56, 200};

    // Tupi (Player 1) — Chibi Orange Squirrel (Tupai) hero (matching reference sheet)
    constexpr Color TUPI_PRIMARY   = {250, 128, 42, 255};
    constexpr Color TUPI_SECONDARY = {255, 232, 194, 255};
    constexpr Color TUPI_ACCENT    = {58, 174, 252, 255};
    constexpr Color TUPI_DARK      = {178, 72, 24, 255};

    // Rara (Player 2) — Chibi Pastel-Pink Bunny heroine with mint bow (matching reference sheet)
    constexpr Color RARA_PRIMARY   = {248, 108, 166, 255}; // Dress & badge vibrant rose-pink
    constexpr Color RARA_FUR       = {255, 176, 210, 255}; // Pastel pink bunny fur
    constexpr Color RARA_SECONDARY = {255, 226, 240, 255}; // Soft blush cream inner ears / belly
    constexpr Color RARA_ACCENT    = {70, 224, 162, 255};  // Mint green bow & brooch
    constexpr Color RARA_DARK      = {178, 56, 110, 255};

    // Playground environment — lush sunny checkered meadow & warm wood
    constexpr Color GRASS_LIGHT    = {124, 212, 82, 255};
    constexpr Color GRASS_DARK     = {102, 190, 66, 255};
    constexpr Color PATH_BASE      = {218, 182, 134, 255};
    constexpr Color PATH_BORDER    = {174, 136, 90, 255};
    constexpr Color WOOD_LIGHT     = {176, 118, 66, 255};
    constexpr Color WOOD_MID       = {138, 86, 48, 255};
    constexpr Color WOOD_DARK      = {92, 54, 28, 255};

    // UI colors — glossy dark-slate panels with vibrant arcade candy accents
    constexpr Color UI_PANEL       = {26, 36, 54, 244};
    constexpr Color UI_PANEL_LIGHT = {44, 60, 88, 246};
    constexpr Color UI_BORDER      = {110, 178, 220, 150};
    constexpr Color UI_GOLD        = {255, 214, 58, 255};
    constexpr Color UI_GREEN       = {82, 224, 118, 255};
    constexpr Color UI_AMBER       = {255, 186, 56, 255};
    constexpr Color UI_RED         = {248, 84, 96, 255};
    constexpr Color UI_TEXT        = {252, 253, 255, 255};
    constexpr Color UI_MUTED       = {194, 212, 234, 255};
}

} // namespace trp
