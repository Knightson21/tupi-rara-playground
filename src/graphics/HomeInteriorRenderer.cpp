#include "graphics/HomeInteriorRenderer.hpp"

#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace trp::home {

namespace {

constexpr Color kInk{56, 36, 26, 255};
constexpr Color kSoftInk{76, 52, 38, 220};

Color LerpCol(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

void DrawBox25D(Rectangle r, Color fill, Color outline = kInk, float roundness = 0.22f, float thick = 2.4f) {
    DrawRectangleRounded(r, roundness, 8, fill);
    DrawRectangleRoundedLinesEx(r, roundness, 8, thick, outline);
}

void DrawBackdrop(const EnvironmentSnapshot& env, float time) {
    // Soft cozy vignette backdrop around the cutaway dollhouse that adapts gently to time of day
    Color topDay{64, 54, 46, 255};
    Color botDay{42, 34, 30, 255};
    Color topNight{24, 30, 48, 255};
    Color botNight{14, 18, 30, 255};
    Color topGolden{76, 50, 38, 255};
    Color botGolden{44, 28, 24, 255};

    Color top = LerpCol(topDay, topGolden, env.goldenFactor);
    Color bot = LerpCol(botDay, botGolden, env.goldenFactor);
    top = LerpCol(top, topNight, env.nightFactor);
    bot = LerpCol(bot, botNight, env.nightFactor);

    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, top, bot);

    // Subtle warm cozy wallpaper dots in outer margin
    Color dotCol{255, 240, 210, 14};
    for (int y = 40; y < SCREEN_HEIGHT; y += 56) {
        for (int x = 36; x < SCREEN_WIDTH; x += 64) {
            float pulse = 0.85f + 0.15f * std::sin(time * 0.9f + x * 0.02f + y * 0.02f);
            DrawCircle(x + ((y / 56) % 2) * 32, y, 2.5f * pulse, dotCol);
        }
    }
}

void DrawWallpaperRect(WallpaperId wp, Rectangle r, bool isThumbnail) {
    switch (wp) {
        case WallpaperId::KrimHangat: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{252, 242, 216, 255}, Color{240, 224, 192, 255});
            float step = isThumbnail ? 10.0f : 32.0f;
            for (float x = r.x + step * 0.5f; x < r.x + r.width; x += step) {
                DrawRectangle(static_cast<int>(x), static_cast<int>(r.y), isThumbnail ? 3 : 8,
                              static_cast<int>(r.height), Color{226, 206, 170, 85});
            }
            break;
        }
        case WallpaperId::LangitPastel: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{202, 232, 250, 255}, Color{234, 246, 255, 255});
            float step = isThumbnail ? 18.0f : 82.0f;
            for (float x = r.x + step * 0.5f; x < r.x + r.width - 10.0f; x += step) {
                float cy = r.y + r.height * 0.36f + (static_cast<int>(x) % 2) * (isThumbnail ? 4.0f : 14.0f);
                float rad = isThumbnail ? 4.5f : 12.0f;
                DrawCircle(static_cast<int>(x), static_cast<int>(cy), rad, Color{255, 255, 255, 190});
                DrawCircle(static_cast<int>(x - rad * 0.7f), static_cast<int>(cy + 2), rad * 0.75f, Color{255, 255, 255, 190});
                DrawCircle(static_cast<int>(x + rad * 0.7f), static_cast<int>(cy + 2), rad * 0.75f, Color{255, 255, 255, 190});
            }
            break;
        }
        case WallpaperId::KabinKayu: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{178, 120, 74, 255}, Color{148, 94, 54, 255});
            float step = isThumbnail ? 9.0f : 22.0f;
            for (float y = r.y + step; y < r.y + r.height; y += step) {
                DrawLineEx({r.x, y}, {r.x + r.width, y}, isThumbnail ? 1.2f : 2.2f, Color{102, 62, 34, 150});
                DrawLineEx({r.x, y + 2.0f}, {r.x + r.width, y + 2.0f}, 1.0f, Color{212, 158, 108, 80});
            }
            break;
        }
        case WallpaperId::SakuraJepang: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{254, 224, 234, 255}, Color{248, 204, 220, 255});
            float step = isThumbnail ? 16.0f : 64.0f;
            for (float x = r.x + step * 0.4f; x < r.x + r.width - 6.0f; x += step) {
                float cy = r.y + r.height * 0.42f + ((static_cast<int>(x / step) % 2) ? (isThumbnail ? 5.0f : 16.0f) : -6.0f);
                float pr = isThumbnail ? 2.5f : 5.5f;
                for (int p = 0; p < 5; ++p) {
                    float a = p * 1.2566f;
                    DrawCircle(static_cast<int>(x + std::cos(a) * pr), static_cast<int>(cy + std::sin(a) * pr),
                               pr * 0.65f, Color{246, 148, 178, 185});
                }
                DrawCircle(static_cast<int>(x), static_cast<int>(cy), pr * 0.35f, Color{255, 224, 128, 220});
            }
            break;
        }
        case WallpaperId::BintangMalam: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{36, 48, 88, 255}, Color{56, 70, 118, 255});
            float step = isThumbnail ? 14.0f : 56.0f;
            for (float x = r.x + step * 0.5f; x < r.x + r.width - 6.0f; x += step) {
                float cy = r.y + r.height * (0.28f + 0.38f * ((static_cast<int>(x) % 3) * 0.5f));
                float sr = isThumbnail ? 2.2f : 4.5f;
                DrawCircle(static_cast<int>(x), static_cast<int>(cy), sr, Color{255, 234, 146, 215});
                DrawCircle(static_cast<int>(x + step * 0.35f), static_cast<int>(r.y + r.height * 0.72f),
                           sr * 0.55f, Color{210, 226, 255, 165});
            }
            break;
        }
        case WallpaperId::BataKafe: {
            DrawRectangleRec(r, Color{192, 110, 86, 255});
            float bh = isThumbnail ? 8.0f : 18.0f;
            float bw = isThumbnail ? 16.0f : 42.0f;
            int row = 0;
            for (float y = r.y; y < r.y + r.height; y += bh, ++row) {
                DrawLineEx({r.x, y}, {r.x + r.width, y}, 1.4f, Color{234, 218, 198, 125});
                float off = (row % 2) ? bw * 0.5f : 0.0f;
                for (float x = r.x + off; x < r.x + r.width; x += bw) {
                    DrawLineEx({x, y}, {x, std::min(r.y + r.height, y + bh)}, 1.4f, Color{234, 218, 198, 125});
                }
            }
            break;
        }
        default: break;
    }

    // Wainscoting / Baseboard molding at bottom of back wall
    if (!isThumbnail) {
        float baseH = 18.0f;
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + r.height - baseH),
                      static_cast<int>(r.width), static_cast<int>(baseH), Color{154, 108, 68, 255});
        DrawLineEx({r.x, r.y + r.height - baseH}, {r.x + r.width, r.y + r.height - baseH}, 2.4f, kInk);
        DrawLineEx({r.x, r.y + r.height - baseH + 3.0f}, {r.x + r.width, r.y + r.height - baseH + 3.0f},
                   1.5f, Color{216, 174, 128, 170});
        // Crown molding at top of back wall
        DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y),
                      static_cast<int>(r.width), 9, Color{138, 92, 54, 255});
        DrawLineEx({r.x, r.y + 9.0f}, {r.x + r.width, r.y + 9.0f}, 2.0f, kInk);
    }
}

void DrawFlooringRect(FlooringId fl, Rectangle r, float tileW, float tileH, bool isThumbnail) {
    switch (fl) {
        case FlooringId::ParketOak: {
            DrawRectangleRec(r, Color{216, 172, 118, 255});
            float plankH = isThumbnail ? 8.0f : tileH * 0.5f;
            float plankW = isThumbnail ? 18.0f : tileW * 1.0f;
            int row = 0;
            for (float y = r.y; y < r.y + r.height; y += plankH, ++row) {
                float h = std::min(plankH, r.y + r.height - y);
                if (row % 2 == 1) {
                    DrawRectangle(static_cast<int>(r.x), static_cast<int>(y),
                                  static_cast<int>(r.width), static_cast<int>(h), Color{198, 152, 98, 110});
                }
                DrawLineEx({r.x, y}, {r.x + r.width, y}, 1.2f, Color{148, 104, 62, 120});
                float off = (row % 2) * plankW * 0.5f;
                for (float x = r.x + off; x < r.x + r.width; x += plankW) {
                    DrawLineEx({x, y}, {x, y + h}, 1.2f, Color{148, 104, 62, 110});
                }
            }
            break;
        }
        case FlooringId::UbinKafe: {
            float cw = isThumbnail ? 11.0f : tileW * 0.5f;
            float ch = isThumbnail ? 11.0f : tileH * 0.5f;
            int gy = 0;
            for (float y = r.y; y < r.y + r.height; y += ch, ++gy) {
                int gx = 0;
                for (float x = r.x; x < r.x + r.width; x += cw, ++gx) {
                    Color col = ((gx + gy) % 2 == 0) ? Color{246, 238, 224, 255} : Color{216, 198, 174, 255};
                    DrawRectangle(static_cast<int>(x), static_cast<int>(y),
                                  static_cast<int>(std::min(cw, r.x + r.width - x) + 1),
                                  static_cast<int>(std::min(ch, r.y + r.height - y) + 1), col);
                }
            }
            break;
        }
        case FlooringId::TatamiBambu: {
            DrawRectangleRec(r, Color{196, 206, 134, 255});
            float mw = isThumbnail ? 22.0f : tileW * 2.0f;
            float mh = isThumbnail ? 12.0f : tileH * 1.0f;
            for (float y = r.y; y < r.y + r.height; y += mh) {
                for (float x = r.x; x < r.x + r.width; x += mw) {
                    Rectangle mat{x, y, std::min(mw, r.x + r.width - x), std::min(mh, r.y + r.height - y)};
                    DrawRectangleLinesEx(mat, isThumbnail ? 1.5f : 3.0f, Color{94, 114, 72, 220});
                }
            }
            break;
        }
        case FlooringId::MarmerKrim: {
            DrawRectangleGradientV(static_cast<int>(r.x), static_cast<int>(r.y),
                                   static_cast<int>(r.width), static_cast<int>(r.height),
                                   Color{248, 246, 242, 255}, Color{232, 226, 220, 255});
            float sw = isThumbnail ? 16.0f : tileW;
            float sh = isThumbnail ? 14.0f : tileH;
            for (float y = r.y; y < r.y + r.height; y += sh) {
                DrawLineEx({r.x, y}, {r.x + r.width, y}, 1.0f, Color{206, 198, 190, 150});
            }
            for (float x = r.x; x < r.x + r.width; x += sw) {
                DrawLineEx({x, r.y}, {x, r.y + r.height}, 1.0f, Color{206, 198, 190, 150});
            }
            break;
        }
        case FlooringId::RumputIndoor: {
            DrawRectangleRec(r, Color{138, 194, 116, 255});
            float sw = isThumbnail ? 14.0f : tileW;
            int colIdx = 0;
            for (float x = r.x; x < r.x + r.width; x += sw, ++colIdx) {
                if (colIdx % 2 == 1) {
                    DrawRectangle(static_cast<int>(x), static_cast<int>(r.y),
                                  static_cast<int>(std::min(sw, r.x + r.width - x)),
                                  static_cast<int>(r.height), Color{122, 178, 102, 140});
                }
            }
            break;
        }
        case FlooringId::KayuWalnut: {
            DrawRectangleRec(r, Color{126, 86, 58, 255});
            float plankH = isThumbnail ? 8.0f : tileH * 0.5f;
            int row = 0;
            for (float y = r.y; y < r.y + r.height; y += plankH, ++row) {
                float h = std::min(plankH, r.y + r.height - y);
                if (row % 2 == 1) {
                    DrawRectangle(static_cast<int>(r.x), static_cast<int>(y),
                                  static_cast<int>(r.width), static_cast<int>(h), Color{108, 70, 44, 120});
                }
                DrawLineEx({r.x, y}, {r.x + r.width, y}, 1.2f, Color{78, 48, 30, 140});
            }
            break;
        }
        default: break;
    }
}

void DrawLiveWindow(Rectangle win, const EnvironmentSnapshot& env, float time) {
    // Live outside sky & seasonal weather visible right through Tupi & Rara's cozy arched windows!
    Color skyDay{132, 206, 250, 255};
    Color skyMorning{176, 224, 255, 255};
    Color skyGolden{252, 172, 114, 255};
    Color skyNight{32, 46, 88, 255};

    Color sky = LerpCol(skyDay, skyMorning, env.morningFactor);
    sky = LerpCol(sky, skyGolden, env.goldenFactor);
    sky = LerpCol(sky, skyNight, env.nightFactor);
    sky = LerpCol(sky, Color{138, 154, 174, 255}, env.overcastFactor * 0.55f);

    DrawRectangleRounded(win, 0.16f, 6, sky);

    // Sun or Moon inside window
    float celestialX = win.x + win.width * 0.72f;
    float celestialY = win.y + win.height * 0.30f;
    if (env.nightFactor > 0.45f) {
        DrawCircle(static_cast<int>(celestialX), static_cast<int>(celestialY), 9.0f, Color{255, 248, 204, 235});
        DrawCircle(static_cast<int>(celestialX + 3), static_cast<int>(celestialY - 2), 7.5f, sky);
        // Tiny stars
        DrawCircle(static_cast<int>(win.x + 18), static_cast<int>(win.y + 18), 1.8f, Color{255, 250, 210, 210});
        DrawCircle(static_cast<int>(win.x + 36), static_cast<int>(win.y + 12), 1.5f, Color{255, 250, 210, 180});
    } else {
        Color sunCol = LerpCol(Color{255, 238, 146, 245}, Color{255, 190, 96, 245}, env.goldenFactor);
        DrawCircle(static_cast<int>(celestialX), static_cast<int>(celestialY), 10.0f, sunCol);
    }

    // Seasonal rolling hill & tree silhouette at bottom of window
    Color hillSpring{126, 206, 126, 255};
    Color hillSummer{92, 178, 102, 255};
    Color hillAutumn{204, 150, 74, 255};
    Color hillWinter{224, 238, 248, 255};
    Color hill{
        static_cast<unsigned char>(hillSpring.r * env.seasonWeights[0] + hillSummer.r * env.seasonWeights[1] +
                                   hillAutumn.r * env.seasonWeights[2] + hillWinter.r * env.seasonWeights[3]),
        static_cast<unsigned char>(hillSpring.g * env.seasonWeights[0] + hillSummer.g * env.seasonWeights[1] +
                                   hillAutumn.g * env.seasonWeights[2] + hillWinter.g * env.seasonWeights[3]),
        static_cast<unsigned char>(hillSpring.b * env.seasonWeights[0] + hillSummer.b * env.seasonWeights[1] +
                                   hillAutumn.b * env.seasonWeights[2] + hillWinter.b * env.seasonWeights[3]),
        255
    };
    hill = LerpCol(hill, Color{42, 58, 78, 255}, env.nightFactor * 0.65f);
    DrawRectangle(static_cast<int>(win.x + 3), static_cast<int>(win.y + win.height * 0.68f),
                  static_cast<int>(win.width - 6), static_cast<int>(win.height * 0.30f), hill);

    // Mini falling weather flakes/drops inside window pane!
    bool isSnow = (env.weather == WeatherType::LightSnow || env.weather == WeatherType::SnowBlizzard);
    bool isRain = (env.weather == WeatherType::LightRain || env.weather == WeatherType::RainStorm);
    bool isPetal = (env.weather == WeatherType::PetalBreeze);
    bool isLeaf = (env.weather == WeatherType::AutumnWind);
    if (isSnow || isRain || isPetal || isLeaf) {
        for (int i = 0; i < 6; ++i) {
            float px = win.x + 10.0f + std::fmod(i * 19.0f + time * (isRain ? 22.0f : 12.0f), win.width - 20.0f);
            float py = win.y + 8.0f + std::fmod(i * 13.0f + time * (isRain ? 68.0f : 24.0f), win.height - 16.0f);
            if (isRain) {
                DrawLineEx({px, py}, {px - 3.0f, py + 7.0f}, 1.4f, Color{196, 228, 255, 195});
            } else if (isSnow) {
                DrawCircle(static_cast<int>(px), static_cast<int>(py), 2.3f, Color{255, 255, 255, 225});
            } else if (isPetal) {
                DrawCircle(static_cast<int>(px), static_cast<int>(py), 2.5f, Color{255, 178, 206, 225});
            } else {
                DrawCircle(static_cast<int>(px), static_cast<int>(py), 2.5f, Color{234, 126, 54, 225});
            }
        }
    }

    // Wooden window mullions & sill + cozy curtains!
    DrawLineEx({win.x + win.width * 0.5f, win.y}, {win.x + win.width * 0.5f, win.y + win.height}, 3.2f, Color{246, 236, 218, 255});
    DrawLineEx({win.x, win.y + win.height * 0.52f}, {win.x + win.width, win.y + win.height * 0.52f}, 3.2f, Color{246, 236, 218, 255});
    DrawRectangleRoundedLinesEx(win, 0.16f, 6, 4.0f, Color{144, 96, 58, 255});
    DrawRectangleRoundedLinesEx(win, 0.16f, 6, 1.8f, kInk);
    // Warm windowsill
    DrawBox25D({win.x - 6.0f, win.y + win.height - 3.0f, win.width + 12.0f, 9.0f}, Color{186, 134, 84, 255}, kInk, 0.4f, 1.8f);
}

void DrawDoorways(RoomId roomId, const RoomViewport& vp, float time) {
    float pulse = 0.72f + 0.28f * std::sin(time * 3.4f);

    // South Front Doormat (only in Ruang Tamu -> Exit back to Alun-Alun)
    if (roomId == RoomId::RuangTamu) {
        Rectangle mat = vp.FootprintToRect(4, ROOM_GRID_ROWS - 1, 2, 1);
        Rectangle matBox{mat.x + 12.0f, mat.y + mat.height - 26.0f, mat.width - 24.0f, 24.0f};
        DrawBox25D(matBox, Color{186, 122, 66, 255}, kInk, 0.25f, 2.0f);
        DrawRectangleRounded({matBox.x + 6.0f, matBox.y + 4.0f, matBox.width - 12.0f, matBox.height - 8.0f},
                             0.2f, 4, Color{226, 174, 108, 255});
        UIHelper::DrawCenteredText("ALUN-ALUN", static_cast<int>(matBox.x + matBox.width * 0.5f), static_cast<int>(matBox.y + 5.0f), 12, kInk);
        // Subtle downward chevron arrow
        float ay = matBox.y + matBox.height + 5.0f + std::sin(time * 4.0f) * 2.0f;
        DrawTriangle({matBox.x + matBox.width * 0.5f, ay + 8.0f},
                     {matBox.x + matBox.width * 0.5f + 9.0f, ay},
                     {matBox.x + matBox.width * 0.5f - 9.0f, ay},
                     Color{255, 224, 126, static_cast<unsigned char>(210 * pulse)});
    }

    // West Doorway (Ruang Tamu -> Kamar Tidur, OR Dapur & Hobi -> Ruang Tamu)
    if (roomId == RoomId::RuangTamu || roomId == RoomId::DapurHobi) {
        Rectangle doorTiles = vp.FootprintToRect(0, 2, 1, 2);
        Rectangle arch{vp.floorX - 18.0f, doorTiles.y + 10.0f, 22.0f, doorTiles.height - 20.0f};
        DrawBox25D(arch, Color{122, 78, 46, 255}, kInk, 0.25f, 2.2f);
        Rectangle runner{vp.floorX + 2.0f, doorTiles.y + 18.0f, 20.0f, doorTiles.height - 36.0f};
        DrawRectangleRounded(runner, 0.3f, 6, Color{246, 212, 126, static_cast<unsigned char>(135 * pulse)});

        const char* label = (roomId == RoomId::RuangTamu) ? "Kamar Tidur" : "Ruang Tamu";
        Rectangle tag{vp.floorX - 106.0f, doorTiles.y + doorTiles.height * 0.5f - 16.0f, 90.0f, 32.0f};
        DrawBox25D(tag, Color{72, 48, 34, 240}, Color{234, 194, 126, 255}, 0.35f, 2.0f);
        UIHelper::DrawCenteredText(label, static_cast<int>(tag.x + tag.width * 0.5f), static_cast<int>(tag.y + 8.0f), 13, Color{255, 244, 214, 255});
    }

    // East Doorway (Ruang Tamu -> Dapur & Hobi, OR Kamar Tidur -> Ruang Tamu)
    if (roomId == RoomId::RuangTamu || roomId == RoomId::KamarTidur) {
        Rectangle doorTiles = vp.FootprintToRect(ROOM_GRID_COLS - 1, 2, 1, 2);
        float rightEdge = vp.floorX + vp.FloorWidth();
        Rectangle arch{rightEdge - 4.0f, doorTiles.y + 10.0f, 22.0f, doorTiles.height - 20.0f};
        DrawBox25D(arch, Color{122, 78, 46, 255}, kInk, 0.25f, 2.2f);
        Rectangle runner{rightEdge - 22.0f, doorTiles.y + 18.0f, 20.0f, doorTiles.height - 36.0f};
        DrawRectangleRounded(runner, 0.3f, 6, Color{246, 212, 126, static_cast<unsigned char>(135 * pulse)});

        const char* label = (roomId == RoomId::RuangTamu) ? "Dapur & Hobi" : "Ruang Tamu";
        Rectangle tag{rightEdge + 16.0f, doorTiles.y + doorTiles.height * 0.5f - 16.0f, 96.0f, 32.0f};
        DrawBox25D(tag, Color{72, 48, 34, 240}, Color{234, 194, 126, 255}, 0.35f, 2.0f);
        UIHelper::DrawCenteredText(label, static_cast<int>(tag.x + tag.width * 0.5f), static_cast<int>(tag.y + 8.0f), 13, Color{255, 244, 214, 255});
    }
}

void DrawFurnitureGraphic(FurnitureId id, Rectangle r, int rotation, bool isOn,
                          float time, int unlockedTrophies, bool isThumb) {
    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;
    float s = isThumb ? 0.55f : 1.0f;
    float thick = isThumb ? 1.5f : 2.3f;
    const auto& def = GetFurnitureDef(id);

    // Ground contact shadow for solid furniture
    if (!def.isFloorRug && !isThumb) {
        DrawEllipse(static_cast<int>(cx), static_cast<int>(r.y + r.height - 3.0f),
                    r.width * 0.46f, std::min(16.0f, r.height * 0.24f), Color{26, 18, 12, 64});
    }

    switch (id) {
        case FurnitureId::Wardrobe3D: {
            float lift = isThumb ? 0.0f : 28.0f;
            Rectangle body{r.x + 6 * s, r.y - lift, r.width - 12 * s, r.height + lift - 4 * s};
            DrawBox25D(body, Color{154, 98, 56, 255}, kInk, 0.14f, thick);
            // Crown cornice
            DrawBox25D({body.x - 3 * s, body.y - 4 * s, body.width + 6 * s, 10 * s}, Color{122, 74, 40, 255}, kInk, 0.3f, thick * 0.85f);
            // Double doors
            Rectangle leftD{body.x + 6 * s, body.y + 10 * s, body.width * 0.5f - 8 * s, body.height - 16 * s};
            Rectangle rightD{body.x + body.width * 0.5f + 2 * s, body.y + 10 * s, body.width * 0.5f - 8 * s, body.height - 16 * s};
            DrawBox25D(leftD, Color{194, 136, 82, 255}, kSoftInk, 0.12f, thick * 0.7f);
            DrawBox25D(rightD, Color{194, 136, 82, 255}, kSoftInk, 0.12f, thick * 0.7f);
            // Brass handles + hanger crest
            DrawCircle(static_cast<int>(leftD.x + leftD.width - 6 * s), static_cast<int>(leftD.y + leftD.height * 0.5f), 3.4f * s, Palette::UI_GOLD);
            DrawCircle(static_cast<int>(rightD.x + 6 * s), static_cast<int>(rightD.y + rightD.height * 0.5f), 3.4f * s, Palette::UI_GOLD);
            if (!isThumb) {
                UIHelper::DrawCenteredText("3D", static_cast<int>(cx), static_cast<int>(body.y + 14.0f), 14, Color{255, 240, 178, 255});
            }
            break;
        }
        case FurnitureId::CozySofa:
        case FurnitureId::PlushSofa: {
            bool royal = (id == FurnitureId::PlushSofa);
            Color mainCol = royal ? Color{144, 64, 118, 255} : Color{234, 178, 116, 255};
            Color darkCol = royal ? Color{102, 38, 84, 255}  : Color{196, 136, 78, 255};
            Color pillow1 = royal ? Color{248, 206, 98, 255} : Color{255, 138, 96, 255};
            Color pillow2 = royal ? Color{252, 166, 204, 255}: Color{248, 136, 176, 255};
            float lift = isThumb ? 0.0f : 12.0f;
            Rectangle base{r.x + 5 * s, r.y + 4 * s - lift * 0.4f, r.width - 10 * s, r.height - 8 * s};
            DrawBox25D(base, mainCol, kInk, 0.24f, thick);
            // Backrest orientation based on rotation
            if (rotation == 2) {
                // Facing North (backrest at bottom)
                DrawBox25D({base.x + 4 * s, base.y + base.height - 16 * s, base.width - 8 * s, 16 * s}, darkCol, kInk, 0.28f, thick * 0.85f);
            } else if (rotation == 1) {
                // Facing East (backrest on left)
                DrawBox25D({base.x, base.y + 3 * s, 16 * s, base.height - 6 * s}, darkCol, kInk, 0.28f, thick * 0.85f);
            } else if (rotation == 3) {
                // Facing West (backrest on right)
                DrawBox25D({base.x + base.width - 16 * s, base.y + 3 * s, 16 * s, base.height - 6 * s}, darkCol, kInk, 0.28f, thick * 0.85f);
            } else {
                // Default facing South (backrest at top)
                DrawBox25D({base.x + 4 * s, base.y - lift * 0.5f, base.width - 8 * s, 18 * s}, darkCol, kInk, 0.28f, thick * 0.85f);
            }
            // Cute throw pillows
            DrawCircle(static_cast<int>(base.x + base.width * 0.28f), static_cast<int>(base.y + base.height * 0.52f), 8.5f * s, pillow1);
            DrawCircle(static_cast<int>(base.x + base.width * 0.72f), static_cast<int>(base.y + base.height * 0.52f), 8.5f * s, pillow2);
            if (royal) {
                DrawRectangleRoundedLinesEx(base, 0.24f, 8, 1.8f, Color{248, 210, 112, 220});
            }
            break;
        }
        case FurnitureId::WoodChair: {
            Rectangle seat{r.x + 14 * s, r.y + 12 * s, r.width - 28 * s, r.height - 20 * s};
            DrawBox25D(seat, Color{198, 138, 82, 255}, kInk, 0.22f, thick);
            // Cushion
            DrawBox25D({seat.x + 5 * s, seat.y + 5 * s, seat.width - 10 * s, seat.height - 10 * s},
                       Color{242, 214, 152, 255}, kSoftInk, 0.25f, 1.4f);
            // Backrest bar
            if (rotation == 1)      DrawBox25D({seat.x - 4 * s, seat.y + 2 * s, 9 * s, seat.height - 4 * s}, Color{144, 92, 52, 255}, kInk, 0.3f, thick * 0.8f);
            else if (rotation == 3) DrawBox25D({seat.x + seat.width - 5 * s, seat.y + 2 * s, 9 * s, seat.height - 4 * s}, Color{144, 92, 52, 255}, kInk, 0.3f, thick * 0.8f);
            else if (rotation == 2) DrawBox25D({seat.x + 2 * s, seat.y + seat.height - 6 * s, seat.width - 4 * s, 9 * s}, Color{144, 92, 52, 255}, kInk, 0.3f, thick * 0.8f);
            else                    DrawBox25D({seat.x + 2 * s, seat.y - 8 * s, seat.width - 4 * s, 11 * s}, Color{144, 92, 52, 255}, kInk, 0.3f, thick * 0.8f);
            break;
        }
        case FurnitureId::BeanBag: {
            float rad = std::min(r.width, r.height) * 0.38f;
            DrawCircle(static_cast<int>(cx), static_cast<int>(cy + 2 * s), rad, Color{146, 206, 248, 255});
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(cy + 2 * s), rad, kInk);
            DrawCircle(static_cast<int>(cx - rad * 0.22f), static_cast<int>(cy - rad * 0.22f), rad * 0.42f, Color{226, 246, 255, 190});
            break;
        }
        case FurnitureId::TupiBed:
        case FurnitureId::RaraBed:
        case FurnitureId::BunkBed: {
            bool isTupi = (id == FurnitureId::TupiBed);
            bool isBunk = (id == FurnitureId::BunkBed);
            Color quilt = isBunk ? Color{102, 146, 224, 255}
                                 : (isTupi ? Color{242, 138, 62, 255} : Color{246, 138, 178, 255});
            Color trim  = isBunk ? Color{255, 222, 116, 255}
                                 : (isTupi ? Color{255, 212, 124, 255} : Color{255, 226, 238, 255});
            float lift = isThumb ? 0.0f : (isBunk ? 22.0f : 8.0f);
            Rectangle frame{r.x + 6 * s, r.y + 4 * s - lift * 0.4f, r.width - 12 * s, r.height - 8 * s};
            DrawBox25D(frame, Color{162, 108, 64, 255}, kInk, 0.16f, thick);
            // White sheet + puffy pillow
            Rectangle mattress{frame.x + 5 * s, frame.y + 5 * s, frame.width - 10 * s, frame.height - 10 * s};
            DrawRectangleRounded(mattress, 0.14f, 6, Color{254, 248, 236, 255});
            DrawBox25D({mattress.x + 4 * s, mattress.y + 5 * s, mattress.width * 0.28f, mattress.height - 10 * s},
                       Color{255, 255, 255, 255}, kSoftInk, 0.35f, 1.4f);
            // Cozy folded quilt covering 65% of bed
            DrawBox25D({mattress.x + mattress.width * 0.34f, mattress.y + 2 * s, mattress.width * 0.64f, mattress.height - 4 * s},
                       quilt, kSoftInk, 0.18f, 1.6f);
            DrawRectangle(static_cast<int>(mattress.x + mattress.width * 0.34f), static_cast<int>(mattress.y + 2 * s),
                          static_cast<int>(8 * s), static_cast<int>(mattress.height - 4 * s), trim);
            if (isBunk && !isThumb) {
                // Cute bunk bed wooden ladder rails
                DrawBox25D({frame.x + frame.width - 20.0f, frame.y - 12.0f, 14.0f, frame.height + 12.0f},
                           Color{188, 134, 82, 255}, kInk, 0.2f, 1.8f);
                for (int rung = 0; rung < 4; ++rung) {
                    float ry = frame.y - 6.0f + rung * 14.0f;
                    DrawLineEx({frame.x + frame.width - 18.0f, ry}, {frame.x + frame.width - 8.0f, ry}, 2.0f, kInk);
                }
            }
            break;
        }
        case FurnitureId::CoffeeTable:
        case FurnitureId::DiningTable:
        case FurnitureId::TeaCart: {
            Rectangle top{r.x + 8 * s, r.y + 8 * s, r.width - 16 * s, r.height - 16 * s};
            Color wood = (id == FurnitureId::TeaCart) ? Color{226, 178, 118, 255} : Color{186, 124, 72, 255};
            DrawBox25D(top, wood, kInk, (id == FurnitureId::DiningTable) ? 0.45f : 0.22f, thick);
            // Lace runner
            DrawRectangleRounded({top.x + top.width * 0.18f, top.y + top.height * 0.24f,
                                  top.width * 0.64f, top.height * 0.52f},
                                 0.35f, 6, Color{255, 246, 228, 210});
            // Teapot + strawberry shortcake slice!
            DrawCircle(static_cast<int>(cx - 10 * s), static_cast<int>(cy), 7.5f * s, Color{234, 96, 88, 255});
            DrawCircle(static_cast<int>(cx - 10 * s), static_cast<int>(cy - 2 * s), 3.0f * s, Color{255, 232, 186, 255});
            DrawCircle(static_cast<int>(cx + 10 * s), static_cast<int>(cy + 2 * s), 6.5f * s, Color{255, 244, 212, 255});
            DrawCircle(static_cast<int>(cx + 10 * s), static_cast<int>(cy + 1 * s), 2.5f * s, Color{238, 72, 92, 255});
            break;
        }
        case FurnitureId::Bookshelf:
        case FurnitureId::TrophyShelf: {
            float lift = isThumb ? 0.0f : 24.0f;
            Rectangle body{r.x + 6 * s, r.y - lift, r.width - 12 * s, r.height + lift - 4 * s};
            DrawBox25D(body, Color{144, 92, 52, 255}, kInk, 0.14f, thick);
            for (int shelf = 0; shelf < 3; ++shelf) {
                float sy = body.y + 8 * s + shelf * ((body.height - 14 * s) / 3.0f);
                float sh = (body.height - 22 * s) / 3.0f;
                DrawRectangle(static_cast<int>(body.x + 6 * s), static_cast<int>(sy),
                              static_cast<int>(body.width - 12 * s), static_cast<int>(sh), Color{88, 54, 34, 255});
                if (id == FurnitureId::Bookshelf) {
                    const Color bookCols[6] = {
                        {228, 92, 82, 255}, {92, 168, 228, 255}, {122, 198, 114, 255},
                        {246, 198, 86, 255}, {198, 122, 218, 255}, {244, 146, 86, 255}
                    };
                    float bw = (body.width - 18 * s) / 6.0f;
                    for (int b = 0; b < 6; ++b) {
                        DrawRectangle(static_cast<int>(body.x + 8 * s + b * bw), static_cast<int>(sy + 2),
                                      std::max(2, static_cast<int>(bw - 2)), std::max(2, static_cast<int>(sh - 2)),
                                      bookCols[(b + shelf * 2) % 6]);
                    }
                } else {
                    // Trophy Shelf: gleam gold cups proportional to actual unlocked trophies!
                    int cups = std::max(2, std::min(6, unlockedTrophies + 1));
                    for (int c = 0; c < 2; ++c) {
                        if (shelf * 2 + c < cups) {
                            float tx = body.x + body.width * (0.32f + c * 0.36f);
                            DrawCircle(static_cast<int>(tx), static_cast<int>(sy + sh * 0.5f), 5.5f * s, Palette::UI_GOLD);
                            DrawCircle(static_cast<int>(tx - 1.5f * s), static_cast<int>(sy + sh * 0.4f), 2.0f * s, WHITE);
                        }
                    }
                }
            }
            break;
        }
        case FurnitureId::FloorLamp: {
            float lift = isThumb ? 0.0f : 22.0f;
            // Base + brass pole
            DrawEllipse(static_cast<int>(cx), static_cast<int>(r.y + r.height - 12 * s), 14 * s, 7 * s, Color{132, 92, 54, 255});
            DrawLineEx({cx, r.y + r.height - 12 * s}, {cx, r.y + 8 * s - lift}, 4.5f * s, Color{198, 158, 86, 255});
            // Pleated lampshade
            Color shade = isOn ? Color{255, 242, 186, 255} : Color{216, 206, 186, 255};
            DrawBox25D({cx - 17 * s, r.y - lift, 34 * s, 22 * s}, shade, kInk, 0.3f, thick * 0.85f);
            if (isOn && !isThumb) {
                DrawCircleGradient(static_cast<int>(cx), static_cast<int>(r.y + 12.0f - lift),
                                   48.0f, Color{255, 234, 152, 70}, Color{255, 224, 122, 0});
            }
            break;
        }
        case FurnitureId::Fireplace: {
            float lift = isThumb ? 0.0f : 24.0f;
            Rectangle body{r.x + 6 * s, r.y - lift, r.width - 12 * s, r.height + lift - 4 * s};
            DrawBox25D(body, Color{178, 94, 72, 255}, kInk, 0.14f, thick);
            // Mantlepiece wood shelf
            DrawBox25D({body.x - 4 * s, body.y - 3 * s, body.width + 8 * s, 11 * s}, Color{122, 74, 42, 255}, kInk, 0.25f, thick * 0.85f);
            // Hearth firebox
            Rectangle box{body.x + body.width * 0.20f, body.y + body.height * 0.36f, body.width * 0.60f, body.height * 0.56f};
            DrawBox25D(box, Color{42, 28, 24, 255}, kInk, 0.25f, thick * 0.8f);
            if (isOn) {
                float flk = std::sin(time * 11.0f) * 3.0f * s;
                DrawCircle(static_cast<int>(cx), static_cast<int>(box.y + box.height - 9 * s), 13 * s + flk * 0.4f, Color{248, 126, 36, 235});
                DrawCircle(static_cast<int>(cx + flk * 0.3f), static_cast<int>(box.y + box.height - 7 * s), 7.5f * s, Color{255, 228, 92, 245});
            }
            break;
        }
        case FurnitureId::PottedPlant:
        case FurnitureId::SakuraBonsai: {
            bool sakura = (id == FurnitureId::SakuraBonsai);
            float lift = isThumb ? 0.0f : 12.0f;
            // Pot
            DrawBox25D({cx - 14 * s, r.y + r.height - 24 * s, 28 * s, 20 * s},
                       sakura ? Color{102, 134, 168, 255} : Color{206, 112, 74, 255}, kInk, 0.25f, thick * 0.85f);
            if (sakura) {
                DrawLineEx({cx, r.y + r.height - 24 * s}, {cx - 4 * s, r.y + 8 * s - lift}, 5 * s, Color{106, 68, 46, 255});
                float sw = std::sin(time * 2.0f) * 2.0f * s;
                DrawCircle(static_cast<int>(cx - 8 * s + sw), static_cast<int>(r.y + 10 * s - lift), 13 * s, Color{252, 162, 194, 255});
                DrawCircle(static_cast<int>(cx + 9 * s + sw), static_cast<int>(r.y + 12 * s - lift), 12 * s, Color{255, 188, 214, 255});
                DrawCircle(static_cast<int>(cx + sw), static_cast<int>(r.y + 3 * s - lift), 13 * s, Color{255, 212, 228, 255});
            } else {
                float sw = std::sin(time * 2.2f) * 2.0f * s;
                DrawCircle(static_cast<int>(cx - 10 * s + sw), static_cast<int>(r.y + 14 * s - lift), 13 * s, Color{68, 158, 86, 255});
                DrawCircle(static_cast<int>(cx + 10 * s + sw), static_cast<int>(r.y + 14 * s - lift), 12 * s, Color{84, 178, 98, 255});
                DrawCircle(static_cast<int>(cx + sw), static_cast<int>(r.y + 5 * s - lift), 13 * s, Color{104, 196, 114, 255});
            }
            break;
        }
        case FurnitureId::RetroTV: {
            float lift = isThumb ? 0.0f : 18.0f;
            Rectangle cab{r.x + 8 * s, r.y - lift, r.width - 16 * s, r.height + lift - 6 * s};
            // Rabbit-ear antennas
            DrawLineEx({cx - 6 * s, cab.y}, {cx - 20 * s, cab.y - 12 * s}, 2.2f * s, kInk);
            DrawLineEx({cx + 6 * s, cab.y}, {cx + 20 * s, cab.y - 12 * s}, 2.2f * s, kInk);
            DrawBox25D(cab, Color{148, 96, 56, 255}, kInk, 0.16f, thick);
            // CRT Screen
            Rectangle scr{cab.x + 8 * s, cab.y + 8 * s, cab.width * 0.68f, cab.height - 16 * s};
            if (isOn) {
                DrawBox25D(scr, Color{122, 206, 248, 255}, kInk, 0.18f, thick * 0.75f);
                // Animated mini cartoon bouncing ball/sun on TV!
                float bx = scr.x + scr.width * (0.28f + 0.44f * (0.5f + 0.5f * std::sin(time * 2.8f)));
                float by = scr.y + scr.height * (0.45f - 0.18f * std::fabs(std::sin(time * 4.5f)));
                DrawRectangle(static_cast<int>(scr.x + 2), static_cast<int>(scr.y + scr.height * 0.68f),
                              static_cast<int>(scr.width - 4), static_cast<int>(scr.height * 0.30f), Color{112, 198, 108, 255});
                DrawCircle(static_cast<int>(bx), static_cast<int>(by), 6.0f * s, Palette::TUPI_PRIMARY);
            } else {
                DrawBox25D(scr, Color{48, 56, 66, 255}, kInk, 0.18f, thick * 0.75f);
            }
            // Dials on right side
            DrawCircle(static_cast<int>(cab.x + cab.width - 14 * s), static_cast<int>(cab.y + 18 * s), 4.5f * s, Color{226, 206, 174, 255});
            DrawCircle(static_cast<int>(cab.x + cab.width - 14 * s), static_cast<int>(cab.y + 32 * s), 4.5f * s, isOn ? Palette::UI_GREEN : Color{186, 78, 72, 255});
            break;
        }
        case FurnitureId::KitchenStove: {
            float lift = isThumb ? 0.0f : 14.0f;
            Rectangle body{r.x + 6 * s, r.y - lift, r.width - 12 * s, r.height + lift - 4 * s};
            DrawBox25D(body, Color{242, 234, 214, 255}, kInk, 0.15f, thick);
            // Counter top + burners
            DrawBox25D({body.x + 4 * s, body.y + 4 * s, body.width - 8 * s, body.height * 0.48f},
                       Color{104, 110, 122, 255}, kSoftInk, 0.14f, 1.5f);
            DrawCircle(static_cast<int>(body.x + body.width * 0.32f), static_cast<int>(body.y + body.height * 0.28f), 9 * s, Color{48, 52, 60, 255});
            DrawCircle(static_cast<int>(body.x + body.width * 0.68f), static_cast<int>(body.y + body.height * 0.28f), 9 * s, Color{224, 124, 72, 255}); // Copper kettle
            // Oven window
            DrawBox25D({body.x + 14 * s, body.y + body.height * 0.60f, body.width - 28 * s, body.height * 0.30f},
                       isOn ? Color{252, 178, 86, 255} : Color{72, 76, 84, 255}, kInk, 0.2f, 1.5f);
            if (isOn && !isThumb) {
                for (int p = 0; p < 3; ++p) {
                    float py = body.y - 4.0f - std::fmod(time * 22.0f + p * 12.0f, 26.0f);
                    float px = body.x + body.width * 0.68f + std::sin(time * 4.0f + p) * 4.0f;
                    DrawCircle(static_cast<int>(px), static_cast<int>(py), 4.5f, Color{255, 255, 255, 145});
                }
            }
            break;
        }
        case FurnitureId::WallClock: {
            float lift = isThumb ? 0.0f : 28.0f;
            Rectangle body{cx - 18 * s, r.y - lift, 36 * s, r.height + lift - 6 * s};
            DrawBox25D(body, Color{138, 84, 48, 255}, kInk, 0.22f, thick);
            DrawCircle(static_cast<int>(cx), static_cast<int>(body.y + 18 * s), 12 * s, Color{255, 248, 230, 255});
            DrawCircleLines(static_cast<int>(cx), static_cast<int>(body.y + 18 * s), 12 * s, kInk);
            DrawLineEx({cx, body.y + 18 * s}, {cx, body.y + 11 * s}, 2.0f * s, kInk);
            DrawLineEx({cx, body.y + 18 * s}, {cx + 6 * s, body.y + 18 * s}, 1.8f * s, kInk);
            // Swinging golden pendulum
            float pendX = cx + std::sin(time * 3.1f) * 6.5f * s;
            DrawLineEx({cx, body.y + 34 * s}, {pendX, body.y + body.height - 14 * s}, 1.8f * s, Palette::UI_GOLD);
            DrawCircle(static_cast<int>(pendX), static_cast<int>(body.y + body.height - 14 * s), 4.5f * s, Palette::UI_GOLD);
            break;
        }
        case FurnitureId::Gramophone: {
            float lift = isThumb ? 0.0f : 12.0f;
            DrawBox25D({cx - 18 * s, r.y + 12 * s - lift * 0.4f, 36 * s, 30 * s}, Color{152, 96, 54, 255}, kInk, 0.18f, thick);
            DrawCircle(static_cast<int>(cx), static_cast<int>(r.y + 22 * s - lift * 0.4f), 11 * s, Color{38, 36, 42, 255});
            DrawCircle(static_cast<int>(cx), static_cast<int>(r.y + 22 * s - lift * 0.4f), 3.5f * s, Palette::UI_GOLD);
            // Brass horn
            DrawCircle(static_cast<int>(cx + 8 * s), static_cast<int>(r.y + 2 * s - lift), 11 * s, Color{242, 198, 86, 255});
            DrawCircleLines(static_cast<int>(cx + 8 * s), static_cast<int>(r.y + 2 * s - lift), 11 * s, kInk);
            if (isOn && !isThumb) {
                float ny = r.y - 16.0f - std::fmod(time * 28.0f, 28.0f);
                float nx = cx + 10.0f + std::sin(time * 5.0f) * 8.0f;
                DrawCircle(static_cast<int>(nx), static_cast<int>(ny + 8.0f), 4.0f, Palette::UI_GOLD);
                DrawLineEx({nx + 3.0f, ny + 7.0f}, {nx + 3.0f, ny - 5.0f}, 2.2f, Palette::UI_GOLD);
                DrawLineEx({nx + 3.0f, ny - 5.0f}, {nx + 9.0f, ny - 2.0f}, 2.2f, Palette::UI_GOLD);
            }
            break;
        }
        case FurnitureId::ArcadeCab: {
            float lift = isThumb ? 0.0f : 26.0f;
            Rectangle cab{cx - 22 * s, r.y - lift, 44 * s, r.height + lift - 4 * s};
            DrawBox25D(cab, Color{66, 98, 196, 255}, kInk, 0.16f, thick);
            DrawBox25D({cab.x + 4 * s, cab.y + 4 * s, cab.width - 8 * s, 11 * s}, Color{252, 186, 56, 255}, kInk, 0.2f, 1.4f);
            Rectangle scr{cab.x + 6 * s, cab.y + 18 * s, cab.width - 12 * s, cab.height * 0.36f};
            Color scrCol = isOn ? Color{36, 224, 214, 255} : Color{34, 40, 52, 255};
            DrawBox25D(scr, scrCol, kInk, 0.14f, 1.5f);
            if (isOn) {
                float sx = scr.x + scr.width * (0.3f + 0.4f * std::fabs(std::sin(time * 3.5f)));
                DrawCircle(static_cast<int>(sx), static_cast<int>(scr.y + scr.height * 0.5f), 4.0f * s, Palette::UI_GOLD);
            }
            // Mini joystick & buttons
            DrawCircle(static_cast<int>(cab.x + 14 * s), static_cast<int>(cab.y + cab.height * 0.68f), 4.0f * s, Palette::UI_RED);
            DrawCircle(static_cast<int>(cab.x + 28 * s), static_cast<int>(cab.y + cab.height * 0.68f), 3.2f * s, Palette::UI_GREEN);
            break;
        }
        case FurnitureId::GrandPiano: {
            float lift = isThumb ? 0.0f : 18.0f;
            Rectangle body{r.x + 8 * s, r.y - lift, r.width - 16 * s, r.height + lift - 6 * s};
            DrawBox25D(body, Color{52, 42, 46, 255}, kInk, 0.18f, thick);
            // White & black piano keys!
            Rectangle keys{body.x + 10 * s, body.y + body.height * 0.52f, body.width - 20 * s, body.height * 0.30f};
            DrawBox25D(keys, Color{252, 250, 244, 255}, kInk, 0.1f, 1.5f);
            float kw = keys.width / 8.0f;
            for (int k = 1; k < 8; ++k) {
                if (k != 3 && k != 7) {
                    DrawRectangle(static_cast<int>(keys.x + k * kw - kw * 0.25f), static_cast<int>(keys.y),
                                  std::max(2, static_cast<int>(kw * 0.5f)), static_cast<int>(keys.height * 0.6f), kInk);
                }
            }
            break;
        }
        case FurnitureId::Aquarium: {
            float lift = isThumb ? 0.0f : 18.0f;
            Rectangle stand{r.x + 8 * s, r.y + r.height * 0.35f, r.width - 16 * s, r.height * 0.58f};
            DrawBox25D(stand, Color{122, 82, 52, 255}, kInk, 0.14f, thick);
            Rectangle tank{r.x + 8 * s, r.y - lift, r.width - 16 * s, r.height * 0.52f + lift};
            Color water = isOn ? Color{96, 212, 242, 235} : Color{56, 108, 134, 225};
            DrawBox25D(tank, water, kInk, 0.14f, thick);
            // Animated swimming goldfish + bubbles!
            float fx = tank.x + tank.width * (0.25f + 0.50f * (0.5f + 0.5f * std::sin(time * 1.4f)));
            float fy = tank.y + tank.height * 0.52f + std::sin(time * 3.0f) * 4.0f * s;
            DrawEllipse(static_cast<int>(fx), static_cast<int>(fy), 8.0f * s, 4.5f * s, Color{255, 146, 54, 255});
            DrawCircle(static_cast<int>(tank.x + tank.width * 0.72f),
                       static_cast<int>(tank.y + tank.height - 8 * s - std::fmod(time * 18.0f, tank.height * 0.7f)),
                       2.5f * s, Color{226, 252, 255, 200});
            break;
        }
        case FurnitureId::ArtEasel: {
            float lift = isThumb ? 0.0f : 18.0f;
            DrawLineEx({cx, r.y - lift}, {cx - 16 * s, r.y + r.height - 6 * s}, 3.5f * s, Color{168, 114, 66, 255});
            DrawLineEx({cx, r.y - lift}, {cx + 16 * s, r.y + r.height - 6 * s}, 3.5f * s, Color{168, 114, 66, 255});
            Rectangle canvas{cx - 17 * s, r.y + 2 * s - lift, 34 * s, 32 * s};
            DrawBox25D(canvas, Color{254, 248, 232, 255}, kInk, 0.1f, thick * 0.85f);
            // Cute mini painting of Tupi & Rara
            DrawCircle(static_cast<int>(cx - 6 * s), static_cast<int>(canvas.y + 18 * s), 6 * s, Palette::TUPI_PRIMARY);
            DrawCircle(static_cast<int>(cx + 7 * s), static_cast<int>(canvas.y + 18 * s), 6 * s, Palette::RARA_PRIMARY);
            break;
        }
        case FurnitureId::RoundRug:
        case FurnitureId::StarRug:
        case FurnitureId::SakuraRug: {
            if (id == FurnitureId::RoundRug) {
                DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.46f, r.height * 0.44f, Color{228, 146, 108, 235});
                DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.36f, r.height * 0.34f, Color{252, 224, 168, 235});
                DrawEllipseLines(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.46f, r.height * 0.44f, kSoftInk);
            } else if (id == FurnitureId::StarRug) {
                Rectangle rug{r.x + 8 * s, r.y + 6 * s, r.width - 16 * s, r.height - 12 * s};
                DrawBox25D(rug, Color{72, 112, 186, 235}, Color{246, 210, 112, 245}, 0.18f, thick);
                DrawCircle(static_cast<int>(cx), static_cast<int>(cy), std::min(rug.width, rug.height) * 0.24f, Color{255, 226, 126, 235});
            } else {
                DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.46f, r.height * 0.44f, Color{252, 176, 206, 235});
                DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.32f, r.height * 0.30f, Color{255, 224, 236, 235});
                DrawEllipseLines(static_cast<int>(cx), static_cast<int>(cy), r.width * 0.46f, r.height * 0.44f, Color{198, 102, 138, 215});
            }
            break;
        }
        default: break;
    }
}

} // namespace

namespace HomeInteriorRenderer {

RoomViewport GetViewport(bool decorateMode) {
    RoomViewport vp{};
    if (decorateMode) {
        vp.tileW = 76.0f;
        vp.tileH = 56.0f;
        vp.floorX = (SCREEN_WIDTH - vp.tileW * ROOM_GRID_COLS) * 0.5f; // 260
        vp.floorY = 158.0f;
        vp.wallH = 90.0f;
    } else {
        vp.tileW = 84.0f;
        vp.tileH = 66.0f;
        vp.floorX = (SCREEN_WIDTH - vp.tileW * ROOM_GRID_COLS) * 0.5f; // 220
        vp.floorY = 186.0f;
        vp.wallH = 110.0f;
    }
    return vp;
}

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
              float time) {
    DrawBackdrop(env, time);

    Rectangle wallR = vp.WallRect();
    Rectangle floorR = vp.FloorRect();
    Rectangle shellR{wallR.x - 16.0f, wallR.y - 14.0f, wallR.width + 32.0f, wallR.height + floorR.height + 30.0f};

    // Cozy Dollhouse Cutaway Shadow & Wooden Exterior Trim
    DrawRectangleRounded({shellR.x + 8.0f, shellR.y + 10.0f, shellR.width, shellR.height}, 0.04f, 8, Color{0, 0, 0, 95});
    DrawBox25D(shellR, Color{102, 66, 42, 255}, kInk, 0.04f, 3.5f);

    // 1. Back Wall + Live Outdoor Windows
    DrawWallpaperRect(roomState.wallpaper, wallR, false);
    float winW = decorateMode ? 96.0f : 114.0f;
    float winH = decorateMode ? 54.0f : 68.0f;
    float winY = wallR.y + 16.0f;
    DrawLiveWindow({wallR.x + wallR.width * 0.22f - winW * 0.5f, winY, winW, winH}, env, time);
    DrawLiveWindow({wallR.x + wallR.width * 0.78f - winW * 0.5f, winY, winW, winH}, env, time);

    // Framed cute wall picture centered between windows
    Rectangle pic{wallR.x + wallR.width * 0.5f - 28.0f, winY + 6.0f, 56.0f, 44.0f};
    DrawBox25D(pic, Color{252, 236, 198, 255}, Color{138, 86, 48, 255}, 0.14f, 3.0f);
    DrawCircle(static_cast<int>(pic.x + 19), static_cast<int>(pic.y + 24), 8.0f, Palette::TUPI_PRIMARY);
    DrawCircle(static_cast<int>(pic.x + 37), static_cast<int>(pic.y + 24), 8.0f, Palette::RARA_PRIMARY);

    // 2. Floor Texture + Inner Room Shadow under Back Wall
    DrawFlooringRect(roomState.flooring, floorR, vp.tileW, vp.tileH, false);
    DrawRectangleGradientV(static_cast<int>(floorR.x), static_cast<int>(floorR.y),
                           static_cast<int>(floorR.width), 18, Color{42, 28, 18, 65}, Color{42, 28, 18, 0});
    DrawRectangleLinesEx({wallR.x, wallR.y, wallR.width, wallR.height + floorR.height}, 2.4f, kInk);

    // 3. Doorways & Doormats
    DrawDoorways(roomId, vp, time);

    // 4. Floor Rug Layer (always beneath solid furniture & avatars!)
    for (int i = 0; i < static_cast<int>(roomState.items.size()); ++i) {
        const auto& item = roomState.items[static_cast<size_t>(i)];
        const auto& def = GetFurnitureDef(item.id);
        if (!def.isFloorRug) continue;
        int fw = 1, fh = 1;
        GetFootprint(item.id, item.rotation, fw, fh);
        Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
        DrawFurnitureGraphic(item.id, r, item.rotation, item.isOn, time, unlockedTrophies, false);
    }

    // 5. Decorate Mode Grid + Reserved Doorway Markers
    if (decorateMode) {
        for (int gy = 0; gy < ROOM_GRID_ROWS; ++gy) {
            for (int gx = 0; gx < ROOM_GRID_COLS; ++gx) {
                Rectangle cell = vp.FootprintToRect(gx, gy, 1, 1);
                DrawRectangleLinesEx(cell, 1.0f, Color{255, 248, 224, 58});
                if (IsDoorwayReservedTile(roomId, gx, gy)) {
                    DrawRectangleRec(cell, Color{255, 214, 112, 34});
                }
            }
        }
    }

    // 6. Y-Sorted Solid Furniture + Tupi & Rara Avatars!
    struct DrawableEntry {
        float sortY = 0.0f;
        int kind = 0; // 0 = furniture, 1 = avatar
        int index = 0;
    };
    std::vector<DrawableEntry> drawList;
    drawList.reserve(roomState.items.size() + PLAYER_COUNT);

    for (int i = 0; i < static_cast<int>(roomState.items.size()); ++i) {
        const auto& item = roomState.items[static_cast<size_t>(i)];
        const auto& def = GetFurnitureDef(item.id);
        if (def.isFloorRug) continue;
        int fw = 1, fh = 1;
        GetFootprint(item.id, item.rotation, fw, fh);
        Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
        drawList.push_back({r.y + r.height - 6.0f, 0, i});
    }
    if (!decorateMode) {
        for (int p = 0; p < PLAYER_COUNT; ++p) {
            float bonus = (avatars[p].sitting || avatars[p].sleeping) ? 56.0f : 0.0f;
            drawList.push_back({avatars[p].visual.pos.y + bonus, 1, p});
        }
    }

    std::stable_sort(drawList.begin(), drawList.end(),
                     [](const DrawableEntry& a, const DrawableEntry& b) { return a.sortY < b.sortY; });

    for (const auto& entry : drawList) {
        if (entry.kind == 0) {
            const auto& item = roomState.items[static_cast<size_t>(entry.index)];
            int fw = 1, fh = 1;
            GetFootprint(item.id, item.rotation, fw, fh);
            Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);

            // Proximity interaction glow ring in Live Mode!
            if (!decorateMode && (entry.index == highlightedItemP1 || entry.index == highlightedItemP2)) {
                Color ringCol = (entry.index == highlightedItemP1) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
                float pulse = 0.65f + 0.35f * std::sin(time * 6.0f);
                DrawRectangleRoundedLinesEx({r.x + 2, r.y + 2, r.width - 4, r.height - 4},
                                            0.22f, 6, 3.2f,
                                            Color{ringCol.r, ringCol.g, ringCol.b, static_cast<unsigned char>(215 * pulse)});
            }
            DrawFurnitureGraphic(item.id, r, item.rotation, item.isOn, time, unlockedTrophies, false);
        } else {
            const auto& av = avatars[static_cast<size_t>(entry.index)];
            CharacterRenderer::DrawCharacter(av.id, av.visual);
            if (av.sleeping) {
                float zOff = std::fmod(time * 18.0f, 18.0f);
                UIHelper::DrawOutlinedText("Zzz", static_cast<int>(av.visual.pos.x + 18.0f),
                                           static_cast<int>(av.visual.pos.y - 52.0f - zOff), 16,
                                           Color{216, 236, 255, 240}, kInk, 1);
            } else if (av.emoteBubbleTimer > 0.0f && !av.emoteBubbleText.empty()) {
                float alpha = std::min(1.0f, av.emoteBubbleTimer * 2.0f);
                int tw = UIHelper::MeasureTextSmooth(av.emoteBubbleText.c_str(), 13);
                float bw = std::max(74.0f, static_cast<float>(tw) + 22.0f);
                float sideShift = av.sitting ? ((av.id == PlayerId::Tupi) ? -22.0f : 22.0f) : 0.0f;
                Rectangle bub{av.visual.pos.x + sideShift - bw * 0.5f, av.visual.pos.y - 82.0f, bw, 24.0f};
                DrawRectangleRounded(bub, 0.5f, 6, Color{255, 250, 232, static_cast<unsigned char>(238 * alpha)});
                DrawRectangleRoundedLinesEx(bub, 0.5f, 6, 1.8f, Color{66, 44, 30, static_cast<unsigned char>(220 * alpha)});
                UIHelper::DrawCenteredText(av.emoteBubbleText.c_str(), static_cast<int>(bub.x + bub.width * 0.5f),
                                           static_cast<int>(bub.y + 5.0f), 13,
                                           Color{62, 42, 28, static_cast<unsigned char>(255 * alpha)});
            }
        }
    }

    // 7. Dynamic Indoor Sunlight Shafts & Cozy Night Lighting + Active Lamp/Fireplace Glows!
    if (env.nightFactor < 0.5f) {
        // Warm diagonal window sunbeams across wooden floor
        float sunAlpha = (1.0f - env.nightFactor * 2.0f) * (1.0f - env.overcastFactor * 0.65f);
        Color beam = LerpCol(Color{255, 246, 206, 36}, Color{255, 206, 132, 46}, env.goldenFactor);
        beam.a = static_cast<unsigned char>(beam.a * sunAlpha);
        for (int w = 0; w < 2; ++w) {
            float wx = wallR.x + wallR.width * (w == 0 ? 0.22f : 0.78f);
            DrawTriangle({wx - 48.0f, floorR.y}, {wx + 48.0f, floorR.y}, {wx + 18.0f, floorR.y + 135.0f}, beam);
            DrawTriangle({wx - 48.0f, floorR.y}, {wx + 18.0f, floorR.y + 135.0f}, {wx - 78.0f, floorR.y + 135.0f}, beam);
        }
    }
    if (env.nightFactor > 0.05f || env.goldenFactor > 0.1f) {
        // Cozy warm twilight tint inside room
        if (env.goldenFactor > 0.05f) {
            DrawRectangleRec({wallR.x, wallR.y, wallR.width, wallR.height + floorR.height},
                             Color{255, 168, 86, static_cast<unsigned char>(24.0f * env.goldenFactor)});
        }
        if (env.nightFactor > 0.05f) {
            DrawRectangleRec({wallR.x, wallR.y, wallR.width, wallR.height + floorR.height},
                             Color{20, 32, 68, static_cast<unsigned char>(62.0f * env.nightFactor)});
        }
    }
    // Additive-feel warm light pools from active FloorLamp, Fireplace, RetroTV, Aquarium!
    for (const auto& item : roomState.items) {
        if (!item.isOn) continue;
        int fw = 1, fh = 1;
        GetFootprint(item.id, item.rotation, fw, fh);
        Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
        float lcx = r.x + r.width * 0.5f;
        float lcy = r.y + r.height * 0.5f;
        if (item.id == FurnitureId::FloorLamp || item.id == FurnitureId::Fireplace) {
            float rad = (item.id == FurnitureId::Fireplace) ? 148.0f : 118.0f;
            float flicker = 1.0f + 0.06f * std::sin(time * 9.0f + lcx);
            DrawCircleGradient(static_cast<int>(lcx), static_cast<int>(lcy), rad * flicker,
                               Color{255, 212, 122, static_cast<unsigned char>(48 + 48 * env.nightFactor)},
                               Color{255, 188, 92, 0});
        } else if (item.id == FurnitureId::Aquarium || item.id == FurnitureId::RetroTV) {
            DrawCircleGradient(static_cast<int>(lcx), static_cast<int>(lcy), 86.0f,
                               Color{116, 224, 255, static_cast<unsigned char>(26 + 34 * env.nightFactor)},
                               Color{116, 224, 255, 0});
        }
    }

    // 8. Decorate Mode Dual P1/P2 Cursors + Ghost Placement Preview!
    if (decorateMode) {
        for (const auto& cur : cursors) {
            if (!cur.active) continue;
            Color pCol = (cur.id == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
            if (cur.carryingItem) {
                int fw = 1, fh = 1;
                GetFootprint(cur.previewId, cur.previewRotation, fw, fh);
                Rectangle ghost = vp.FootprintToRect(cur.gx, cur.gy, fw, fh);
                Color tint = cur.validPlacement ? Color{96, 224, 132, 95} : Color{236, 78, 78, 110};
                DrawRectangleRounded(ghost, 0.14f, 6, tint);
                DrawFurnitureGraphic(cur.previewId, ghost, cur.previewRotation, true, time, unlockedTrophies, false);
                DrawRectangleRoundedLinesEx(ghost, 0.14f, 6, 3.2f, cur.validPlacement ? Palette::UI_GREEN : Palette::UI_RED);
                // Tag P1/P2 above ghost
                Rectangle badge{ghost.x + ghost.width * 0.5f - 28.0f, ghost.y - 24.0f, 56.0f, 20.0f};
                DrawRectangleRounded(badge, 0.5f, 6, pCol);
                UIHelper::DrawCenteredText(cur.id == PlayerId::Tupi ? "P1" : "P2",
                                           static_cast<int>(badge.x + 28.0f), static_cast<int>(badge.y + 3.0f), 13, WHITE);
            } else {
                Rectangle cell = vp.FootprintToRect(cur.gx, cur.gy, 1, 1);
                float pulse = 0.72f + 0.28f * std::sin(time * 6.5f);
                DrawRectangleRounded(cell, 0.14f, 6, Color{pCol.r, pCol.g, pCol.b, static_cast<unsigned char>(55 * pulse)});
                DrawRectangleRoundedLinesEx(cell, 0.14f, 6, 3.4f, pCol);
                UIHelper::DrawOutlinedText(cur.id == PlayerId::Tupi ? "P1" : "P2",
                                           static_cast<int>(cell.x + 6.0f), static_cast<int>(cell.y + 4.0f), 13, WHITE, kInk, 1);
            }
        }
    }
}

void DrawFurnitureThumbnail(FurnitureId id, Rectangle box, float time, bool unlocked) {
    DrawRectangleRounded(box, 0.18f, 6, unlocked ? Color{248, 238, 214, 255} : Color{186, 178, 170, 220});
    Rectangle inner{box.x + 6.0f, box.y + 6.0f, box.width - 12.0f, box.height - 12.0f};
    DrawFurnitureGraphic(id, inner, 0, true, time, 4, true);
    if (!unlocked) {
        DrawRectangleRounded(box, 0.18f, 6, Color{28, 22, 20, 90});
    }
}

void DrawWallpaperSwatch(WallpaperId id, Rectangle box) {
    DrawWallpaperRect(id, box, true);
    DrawRectangleLinesEx(box, 2.0f, kInk);
}

void DrawFlooringSwatch(FlooringId id, Rectangle box) {
    DrawFlooringRect(id, box, 20.0f, 20.0f, true);
    DrawRectangleLinesEx(box, 2.0f, kInk);
}

} // namespace HomeInteriorRenderer

} // namespace trp::home
