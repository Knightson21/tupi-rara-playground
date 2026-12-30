#pragma once

#include "core/Constants.hpp"
#include "core/WorldEnvironment.hpp"
#include "games/rumah/HomeDecorLogic.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "raylib.h"
#include <array>

namespace trp::home {

struct RoomViewport {
    float floorX = 220.0f;
    float floorY = 186.0f;
    float tileW = 84.0f;
    float tileH = 66.0f;
    float wallH = 110.0f;

    float FloorWidth() const { return tileW * static_cast<float>(ROOM_GRID_COLS); }
    float FloorHeight() const { return tileH * static_cast<float>(ROOM_GRID_ROWS); }
    Rectangle FloorRect() const { return {floorX, floorY, FloorWidth(), FloorHeight()}; }
    Rectangle WallRect() const { return {floorX, floorY - wallH, FloorWidth(), wallH}; }

    Vector2 GridToWorldCenter(float gx, float gy) const {
        return {floorX + (gx + 0.5f) * tileW, floorY + (gy + 0.5f) * tileH};
    }

    Rectangle FootprintToRect(int gx, int gy, int fw, int fh) const {
        return {
            floorX + static_cast<float>(gx) * tileW,
            floorY + static_cast<float>(gy) * tileH,
            static_cast<float>(fw) * tileW,
            static_cast<float>(fh) * tileH
        };
    }
};

struct RoomAvatarRender {
    PlayerId id = PlayerId::Tupi;
    CharacterVisualState visual{};
    bool sitting = false;
    bool sleeping = false;
    float emoteBubbleTimer = 0.0f;
    std::string emoteBubbleText;
};

struct DecorCursorRender {
    bool active = false;
    PlayerId id = PlayerId::Tupi;
    int gx = 4;
    int gy = 2;
    bool carryingItem = false;
    FurnitureId previewId = FurnitureId::CozySofa;
    int previewRotation = 0;
    bool validPlacement = true;
    int hoveredItemIndex = -1;
};

namespace HomeInteriorRenderer {

RoomViewport GetViewport(bool decorateMode);

// Draw entire cozy 2.5D dollhouse room (backdrop, cutaway frame, walls, windows with live OS weather,
// flooring, doorways, rugs, decorate grid/cursors, Y-sorted furniture + Tupi/Rara, indoor lighting & glow)
void DrawRoom(RoomId roomId,
              const RoomState& roomState,
              const RoomViewport& vp,
              const EnvironmentSnapshot& env,
              const std::array<RoomAvatarRender, PLAYER_COUNT>& avatars,
              bool decorateMode,
              const std::array<DecorCursorRender, PLAYER_COUNT>& cursors,
              int highlightedItemP1,
              int highlightedItemP2,
              int unlockedTrophies,
              float time);

// Draw compact procedural miniature furniture icon inside the Catalog Drawer cards!
void DrawFurnitureThumbnail(FurnitureId id, Rectangle box, float time, bool unlocked);

// Draw mini swatch preview for Wallpaper or Flooring cards
void DrawWallpaperSwatch(WallpaperId id, Rectangle box);
void DrawFlooringSwatch(FlooringId id, Rectangle box);

} // namespace HomeInteriorRenderer

} // namespace trp::home
