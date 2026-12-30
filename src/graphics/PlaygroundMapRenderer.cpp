#include "graphics/PlaygroundMapRenderer.hpp"

#include "graphics/CowRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace {

inline float Cross2D(Vector2 a, Vector2 b, Vector2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

Color BlendSeasonColor(Color springC, Color summerC, Color autumnC, Color winterC,
                       const std::array<float, 4>& w) {
    float r = springC.r * w[0] + summerC.r * w[1] + autumnC.r * w[2] + winterC.r * w[3];
    float g = springC.g * w[0] + summerC.g * w[1] + autumnC.g * w[2] + winterC.g * w[3];
    float b = springC.b * w[0] + summerC.b * w[1] + autumnC.b * w[2] + winterC.b * w[3];
    float a = springC.a * w[0] + summerC.a * w[1] + autumnC.a * w[2] + winterC.a * w[3];
    return Color{
        static_cast<unsigned char>(std::clamp(r, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(g, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(b, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(a, 0.0f, 255.0f))
    };
}

// Guarantees counter-clockwise screen-space winding so Raylib never backface-culls a triangle
void DrawSafeTriangle(Vector2 a, Vector2 b, Vector2 c, Color color) {
    if (Cross2D(a, b, c) < 0.0f) {
        DrawTriangle(a, b, c, color);
    } else {
        DrawTriangle(a, c, b, color);
    }
}

void DrawOutlinedCircle(Vector2 center, float radius, Color fill, float outline = 2.4f) {
    DrawCircleV(center, radius + outline, Palette::INK);
    DrawCircleV(center, radius, fill);
}

void DrawOutlinedEllipse(float cx, float cy, float rx, float ry, Color fill, float outline = 2.4f) {
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx + outline, ry + outline, Palette::INK);
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, fill);
}

void DrawSoftShadow(float cx, float cy, float rx, float ry, float alpha = 0.22f) {
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, ColorAlpha(Palette::INK, alpha));
}

void DrawRibbonPass(const std::vector<Vector2>& pts, float width, Color color) {
    if (pts.size() < 2) return;
    float r = width * 0.5f;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        DrawLineEx(pts[i], pts[i + 1], width, color);
        DrawCircleV(pts[i], r, color);
    }
    DrawCircleV(pts.back(), r, color);
}

void DrawHayBale(Vector2 c, float w, float h) {
    DrawSoftShadow(c.x + 2.0f, c.y + h * 0.45f, w * 0.56f, h * 0.34f, 0.24f);
    Rectangle r{c.x - w * 0.5f, c.y - h * 0.5f, w, h};
    DrawRectangleRounded(r, 0.36f, 6, {236, 190, 74, 255});
    Rectangle topHi{r.x + 3.0f, r.y + 2.0f, r.width - 6.0f, r.height * 0.38f};
    DrawRectangleRounded(topHi, 0.36f, 4, {252, 218, 108, 255});
    DrawLineEx({r.x + 5.0f, r.y + h * 0.42f}, {r.x + r.width - 5.0f, r.y + h * 0.42f}, 1.4f, {198, 146, 44, 255});
    DrawLineEx({r.x + 5.0f, r.y + h * 0.68f}, {r.x + r.width - 5.0f, r.y + h * 0.68f}, 1.4f, {198, 146, 44, 255});
    DrawLineEx({r.x + w * 0.28f, r.y + 1.0f}, {r.x + w * 0.28f, r.y + h - 1.0f}, 2.4f, {158, 96, 42, 255});
    DrawLineEx({r.x + w * 0.72f, r.y + 1.0f}, {r.x + w * 0.72f, r.y + h - 1.0f}, 2.4f, {158, 96, 42, 255});
    DrawRectangleRoundedLinesEx(r, 0.36f, 6, 2.2f, Palette::INK);
}

void DrawMiniPennantFlag(Vector2 base, float height, Color flagColor, float wave, bool flipLeft = false) {
    Vector2 top{base.x, base.y - height};
    DrawLineEx(base, top, 2.4f, Palette::INK);
    float dir = flipLeft ? -1.0f : 1.0f;
    Vector2 tip{top.x + dir * 15.0f, top.y + 4.5f + wave};
    Vector2 bot{top.x, top.y + 9.0f};
    DrawLineEx(top, tip, 2.0f, Palette::INK);
    DrawLineEx(bot, tip, 2.0f, Palette::INK);
    DrawSafeTriangle(top, bot, tip, flagColor);
    DrawCircleV(top, 2.2f, Palette::UI_GOLD);
}

void DrawPicketPost(float x, float bottomY, float h) {
    Rectangle body{x - 3.6f, bottomY - h, 7.2f, h};
    DrawRectangleRounded(body, 0.3f, 4, {252, 246, 234, 255});
    Vector2 tip{x, bottomY - h - 4.5f};
    DrawSafeTriangle(tip, {x - 3.6f, bottomY - h + 1.0f}, {x + 3.6f, bottomY - h + 1.0f}, {252, 246, 234, 255});
    DrawLineEx(tip, {x - 3.6f, bottomY - h + 1.0f}, 1.8f, Palette::INK);
    DrawLineEx(tip, {x + 3.6f, bottomY - h + 1.0f}, 1.8f, Palette::INK);
    DrawRectangleRoundedLinesEx(body, 0.3f, 4, 1.7f, Palette::INK);
}

// Fluffy scalloped topiary hedge block for organic living hedge-maze walls
void DrawLivingHedgeStrip(Vector2 a, Vector2 b, float thickness, Color deepCol, Color midCol, Color topCol, float sway) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float len = std::sqrt(dx * dx + dy * dy);
    int puffs = std::max(2, static_cast<int>(std::ceil(len / (thickness * 0.62f))));
    float r = thickness * 0.56f;

    // Ground contact shadow
    for (int i = 0; i <= puffs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(puffs);
        Vector2 p{a.x + dx * t + 2.0f, a.y + dy * t + 5.0f};
        DrawCircleV(p, r * 1.02f, ColorAlpha(Palette::INK, 0.20f));
    }
    // Crisp dark outline silhouette
    for (int i = 0; i <= puffs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(puffs);
        float jitter = std::sin(i * 2.3f) * 1.2f;
        Vector2 p{a.x + dx * t + sway * 0.25f, a.y + dy * t + jitter};
        DrawCircleV(p, r + 2.3f, Palette::INK);
    }
    // Deep lower hedge body
    for (int i = 0; i <= puffs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(puffs);
        float jitter = std::sin(i * 2.3f) * 1.2f;
        Vector2 p{a.x + dx * t + sway * 0.25f, a.y + dy * t + 1.5f + jitter};
        DrawCircleV(p, r, deepCol);
    }
    // Mid lush foliage puffs
    for (int i = 0; i <= puffs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(puffs);
        float jitter = std::cos(i * 1.9f) * 1.1f;
        Vector2 p{a.x + dx * t + sway * 0.35f, a.y + dy * t - 1.5f + jitter};
        DrawCircleV(p, r * 0.84f, midCol);
    }
    // Sunlit top leaf highlights
    for (int i = 0; i <= puffs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(puffs);
        Vector2 p{a.x + dx * t - 1.8f + sway * 0.45f, a.y + dy * t - 3.6f};
        DrawCircleV(p, r * 0.48f, topCol);
    }
}

} // namespace

PlaygroundMapRenderer::PlaygroundMapRenderer() {
    sortBuffer_.reserve(180);
}

std::vector<Vector2> PlaygroundMapRenderer::SampleQuadratic(Vector2 p0, Vector2 p1, Vector2 p2, int segments) {
    std::vector<Vector2> out;
    out.reserve(static_cast<size_t>(segments) + 1);
    for (int i = 0; i <= segments; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(segments);
        float u = 1.0f - t;
        out.push_back({
            u * u * p0.x + 2.0f * u * t * p1.x + t * t * p2.x,
            u * u * p0.y + 2.0f * u * t * p1.y + t * t * p2.y
        });
    }
    return out;
}

std::vector<Vector2> PlaygroundMapRenderer::SampleCubic(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, int segments) {
    std::vector<Vector2> out;
    out.reserve(static_cast<size_t>(segments) + 1);
    for (int i = 0; i <= segments; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(segments);
        float u = 1.0f - t;
        float u2 = u * u;
        float t2 = t * t;
        out.push_back({
            u2 * u * p0.x + 3.0f * u2 * t * p1.x + 3.0f * u * t2 * p2.x + t2 * t * p3.x,
            u2 * u * p0.y + 3.0f * u2 * t * p1.y + 3.0f * u * t2 * p2.y + t2 * t * p3.y
        });
    }
    return out;
}

void PlaygroundMapRenderer::BuildLayout(Rectangle playBounds) {
    playBounds_ = playBounds;
    // Grand Town Square (Alun-Alun) centered cleanly at (640, 356)!
    plazaCenter_ = {640.0f, 356.0f};
    pondCenter_  = {-500.0f, -500.0f}; // Offscreen: central Alun-Alun stays open and spacious
    picnicCenter_ = {-500.0f, -500.0f};

    BuildPaths();
    BuildTerrainDetails();
    BuildPropsAndVegetation();
    BuildPerimeterFence();
}

void PlaygroundMapRenderer::BuildPaths() {
    paths_.clear();
    steppingStones_.clear();
    pebbles_.clear();

    // ALUN-ALUN PROMENADE RING & 8 NEAT BUILDING SPURS
    //   North Row: Adu Sapi (284,152), Most Wanted (640,154), Labirin (996,152)
    //   Side Wings: Gedung Olahraga (154,356), Kebun Zombie (1122,356)
    //   South Row: Duel Taman (284,524), Rumah Tupi & Rara (640,528), Ekspedisi LEGO (996,524)
    //
    // Promenade rectangle ring framing the open central Alun-Alun lawn (x=284..996, y=246..466):
    paths_.push_back({{{284.0f, 246.0f}, {996.0f, 246.0f}}, 34.0f, false}); // North promenade
    paths_.push_back({{{284.0f, 466.0f}, {996.0f, 466.0f}}, 34.0f, false}); // South promenade
    paths_.push_back({{{284.0f, 246.0f}, {284.0f, 466.0f}}, 34.0f, false}); // West promenade
    paths_.push_back({{{996.0f, 246.0f}, {996.0f, 466.0f}}, 34.0f, false}); // East promenade

    // 8 crisp straight entrance walkways connecting the Alun-Alun promenade to every building!
    // North 3 entrances
    paths_.push_back({{{284.0f, 246.0f}, {284.0f, 192.0f}}, 30.0f, false}); // -> Adu Sapi
    paths_.push_back({{{640.0f, 246.0f}, {640.0f, 192.0f}}, 34.0f, false}); // -> Most Wanted Saloon
    paths_.push_back({{{996.0f, 246.0f}, {996.0f, 192.0f}}, 30.0f, false}); // -> Kabur dari Labirin
    // West & East side entrances
    paths_.push_back({{{284.0f, 356.0f}, {204.0f, 356.0f}}, 32.0f, false}); // -> Gedung Olahraga
    paths_.push_back({{{996.0f, 356.0f}, {1072.0f, 356.0f}}, 32.0f, false}); // -> Kebun Zombie
    // South 3 entrances
    paths_.push_back({{{284.0f, 466.0f}, {284.0f, 512.0f}}, 30.0f, false}); // -> Duel Taman
    paths_.push_back({{{640.0f, 466.0f}, {640.0f, 512.0f}}, 34.0f, false}); // -> Rumah Tupi & Rara
    paths_.push_back({{{996.0f, 466.0f}, {996.0f, 512.0f}}, 30.0f, false}); // -> Ekspedisi LEGO

    // Subtle stepping-stones connecting the 4 cardinal midpoints of the promenade smoothly onto the open central Alun-Alun lawn!
    struct StoneDef { Vector2 p; float rx; float ry; Color col; };
    const StoneDef alunStones[] = {
        // North entry into open Alun-Alun lawn
        {{640.0f, 272.0f}, 11.0f, 6.2f, {226, 212, 186, 255}},
        {{640.0f, 294.0f}, 10.0f, 5.8f, {218, 204, 178, 255}},
        // South entry into open Alun-Alun lawn
        {{640.0f, 440.0f}, 11.0f, 6.2f, {226, 212, 186, 255}},
        {{640.0f, 418.0f}, 10.0f, 5.8f, {218, 204, 178, 255}},
        // West entry into open Alun-Alun lawn
        {{326.0f, 356.0f}, 9.5f, 6.2f, {226, 212, 186, 255}},
        {{354.0f, 356.0f}, 9.0f, 5.8f, {218, 204, 178, 255}},
        // East entry into open Alun-Alun lawn
        {{954.0f, 356.0f}, 9.5f, 6.2f, {226, 212, 186, 255}},
        {{926.0f, 356.0f}, 9.0f, 5.8f, {218, 204, 178, 255}}
    };
    for (const auto& s : alunStones) {
        steppingStones_.push_back({s.p, s.rx, s.ry, s.col});
    }

    // Subtle warm paving flecks along the Alun-Alun promenade
    unsigned int seed = 314159u;
    auto nextRand = [&]() -> float {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>((seed >> 8) & 0xFFFF) / 65535.0f;
    };
    for (int i = 0; i < 42; ++i) {
        float x = 290.0f + nextRand() * 700.0f;
        float y = (i % 2 == 0) ? (236.0f + nextRand() * 20.0f) : (456.0f + nextRand() * 20.0f);
        float rad = 1.6f + nextRand() * 1.8f;
        Color col = (nextRand() > 0.5f) ? Color{194, 160, 114, 210} : Color{248, 232, 198, 210};
        pebbles_.push_back({{x, y}, rad, col});
    }
}

void PlaygroundMapRenderer::BuildTerrainDetails() {
    grassPatches_.clear();
    grassTufts_.clear();
    flowerPatches_.clear();
    rocks_.clear();

    // Soft shaded green framing pockets around outer corners (leaving central Alun-Alun crisp & clean!)
    grassPatches_ = {
        {{118.0f, 134.0f}, 96.0f, 58.0f, ColorAlpha({78, 168, 64, 255}, 0.36f)},
        {{1162.0f, 134.0f}, 96.0f, 58.0f, ColorAlpha({78, 168, 64, 255}, 0.36f)},
        {{118.0f, 574.0f}, 96.0f, 54.0f, ColorAlpha({78, 168, 64, 255}, 0.36f)},
        {{1162.0f, 574.0f}, 96.0f, 54.0f, ColorAlpha({78, 168, 64, 255}, 0.36f)},
        {{462.0f, 152.0f}, 68.0f, 44.0f, ColorAlpha({146, 224, 96, 255}, 0.34f)},
        {{818.0f, 152.0f}, 68.0f, 44.0f, ColorAlpha({146, 224, 96, 255}, 0.34f)},
        {{462.0f, 540.0f}, 68.0f, 44.0f, ColorAlpha({146, 224, 96, 255}, 0.34f)},
        {{818.0f, 540.0f}, 68.0f, 44.0f, ColorAlpha({146, 224, 96, 255}, 0.34f)}
    };

    // Subtle neat grass tufts around perimeter gardens
    const Vector2 tuftCoords[] = {
        {106, 246}, {106, 466}, {1174, 246}, {1174, 466},
        {458, 194}, {822, 194}, {458, 520}, {822, 520},
        {162, 134}, {1118, 134}, {162, 574}, {1118, 574}
    };
    int idx = 0;
    for (const auto& pt : tuftCoords) {
        grassTufts_.push_back({pt, 0.82f + (idx % 3) * 0.12f, idx * 0.85f});
        ++idx;
    }

    // Symmetrical manicured flowerbeds framing the 4 corners of the Alun-Alun & gardens between buildings!
    flowerPatches_ = {
        // 4 neat flower corners just inside the Alun-Alun lawn curb
        {{356.0f, 294.0f}, {255, 134, 176, 255}, {255, 232, 102, 255}, 4, 1.0f},
        {{924.0f, 294.0f}, {148, 218, 255, 255}, {255, 248, 236, 255}, 4, 2.0f},
        {{356.0f, 418.0f}, {255, 224, 84, 255},  {255, 148, 186, 255}, 4, 3.0f},
        {{924.0f, 418.0f}, {214, 168, 255, 255}, {255, 232, 102, 255}, 4, 4.0f},

        // Neat garden flower pockets between the North & South buildings
        {{462.0f, 178.0f}, {255, 226, 92, 255},  {255, 148, 184, 255}, 4, 5.2f},
        {{462.0f, 548.0f}, {255, 146, 182, 255}, {255, 232, 102, 255}, 4, 7.6f},
        {{818.0f, 548.0f}, {255, 224, 84, 255},  {148, 218, 255, 255}, 4, 8.8f}
    };

    // Decorative corner garden stones (cleanly outside pathways)
    rocks_ = {
        {{136.0f, 224.0f}, 9.5f, 6.0f, {172, 178, 186, 255}},
        {{1144.0f, 224.0f}, 9.5f, 6.0f, {172, 178, 186, 255}},
        {{136.0f, 488.0f}, 9.5f, 6.0f, {172, 178, 186, 255}},
        {{1144.0f, 488.0f}, 9.5f, 6.0f, {172, 178, 186, 255}}
    };
}

void PlaygroundMapRenderer::BuildPropsAndVegetation() {
    trees_.clear();
    bushes_.clear();
    benches_.clear();
    lamps_.clear();
    signposts_.clear();
    pinwheels_.clear();
    cattails_.clear();
    butterflies_.clear();

    // TIDY PARK PERIMETER TREES: Framing the outer park edges & spaces between buildings (ZERO clutter in the Alun-Alun!)
    trees_ = {
        // Outer Northwest & Southwest groves
        {{34.0f, 114.0f},  1.06f, TreeArchetype::Pine,    {48, 140, 74, 255}, {76, 172, 94, 255}, 0.2f},
        {{92.0f, 128.0f},  0.86f, TreeArchetype::Blossom, {248, 152, 188, 255}, {255, 212, 228, 255}, 1.0f},
        {{32.0f, 232.0f},  0.92f, TreeArchetype::Oak,     {70, 168, 74, 255}, {118, 210, 88, 255}, 1.8f},
        {{32.0f, 482.0f},  0.92f, TreeArchetype::Oak,     {70, 168, 74, 255}, {118, 210, 88, 255}, 2.6f},
        {{36.0f, 594.0f},  1.02f, TreeArchetype::Pine,    {48, 140, 74, 255}, {76, 172, 94, 255}, 3.4f},
        {{96.0f, 596.0f},  0.84f, TreeArchetype::Blossom, {248, 152, 188, 255}, {255, 212, 228, 255}, 4.1f},

        // Outer Northeast & Southeast groves (balanced mirror framing!)
        {{1246.0f, 114.0f}, 1.06f, TreeArchetype::Pine,    {48, 140, 74, 255}, {76, 172, 94, 255}, 0.6f},
        {{1188.0f, 128.0f}, 0.86f, TreeArchetype::Blossom, {248, 152, 188, 255}, {255, 212, 228, 255}, 1.4f},
        {{1248.0f, 232.0f}, 0.92f, TreeArchetype::Oak,     {70, 168, 74, 255}, {118, 210, 88, 255}, 2.2f},
        {{1248.0f, 482.0f}, 0.92f, TreeArchetype::Oak,     {70, 168, 74, 255}, {118, 210, 88, 255}, 3.0f},
        {{1244.0f, 594.0f}, 1.02f, TreeArchetype::Pine,    {48, 140, 74, 255}, {76, 172, 94, 255}, 3.8f},
        {{1184.0f, 596.0f}, 0.84f, TreeArchetype::Blossom, {248, 152, 188, 255}, {255, 212, 228, 255}, 4.5f},

        // Neat accent trees tucked cleanly in the wide gaps between North & South buildings
        {{462.0f, 116.0f}, 0.82f, TreeArchetype::Blossom, {250, 156, 190, 255}, {255, 214, 230, 255}, 0.9f},
        {{818.0f, 116.0f}, 0.82f, TreeArchetype::Blossom, {250, 156, 190, 255}, {255, 214, 230, 255}, 2.1f},
        {{462.0f, 608.0f}, 0.78f, TreeArchetype::Oak,     {72, 170, 76, 255}, {122, 212, 90, 255}, 3.2f},
        {{818.0f, 608.0f}, 0.78f, TreeArchetype::Oak,     {72, 170, 76, 255}, {122, 212, 90, 255}, 4.0f}
    };

    // Tidy ornamental bushes flanking the outer park corners & building dividers
    bushes_ = {
        {{154.0f, 126.0f}, 0.84f, BushVariant::Flowering, {64, 164, 76, 255}, {255, 224, 92, 255}, 0.4f},
        {{1126.0f, 126.0f}, 0.84f, BushVariant::Flowering, {64, 164, 76, 255}, {255, 148, 186, 255}, 1.2f},
        {{462.0f, 146.0f}, 0.78f, BushVariant::Berry,     {58, 154, 72, 255}, {246, 82, 96, 255}, 2.0f},
        {{818.0f, 146.0f}, 0.78f, BushVariant::Berry,     {58, 154, 72, 255}, {246, 82, 96, 255}, 2.8f},
        {{154.0f, 594.0f}, 0.84f, BushVariant::Leafy,     {62, 162, 74, 255}, {112, 204, 86, 255}, 0.8f},
        {{1126.0f, 594.0f}, 0.84f, BushVariant::Leafy,     {62, 162, 74, 255}, {112, 204, 86, 255}, 1.6f},
        {{462.0f, 582.0f}, 0.78f, BushVariant::Flowering, {62, 162, 76, 255}, {255, 148, 186, 255}, 2.4f},
        {{818.0f, 582.0f}, 0.78f, BushVariant::Flowering, {62, 162, 76, 255}, {148, 218, 255, 255}, 3.2f}
    };

    // 4 Symmetrical wooden park benches along the Alun-Alun promenade edges facing the open lawn!
    benches_ = {
        {{462.0f, 266.0f}, 44.0f, true},   // NW Alun-Alun bench
        {{818.0f, 266.0f}, 44.0f, false},  // NE Alun-Alun bench
        {{462.0f, 450.0f}, 44.0f, true},   // SW Alun-Alun bench
        {{818.0f, 450.0f}, 44.0f, false}   // SE Alun-Alun bench
    };

    // 4 Symmetrical Warm Lantern Street Lamps at the 4 corners of the Alun-Alun lawn!
    lamps_ = {
        {{330.0f, 268.0f}},   // NW Alun-Alun corner lamp
        {{950.0f, 268.0f}},   // NE Alun-Alun corner lamp
        {{330.0f, 444.0f}},   // SW Alun-Alun corner lamp
        {{950.0f, 444.0f}}    // SE Alun-Alun corner lamp
    };

    // Playful spinning pinwheels at the west & south building garden dividers (clear of Trophy Board!)
    pinwheels_ = {
        {{462.0f, 208.0f}, Palette::TUPI_PRIMARY, Palette::UI_GOLD, 3.2f},
        {{462.0f, 520.0f}, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT, -3.2f},
        {{818.0f, 520.0f}, {72, 208, 252, 255}, Palette::UI_GOLD, 2.8f}
    };

    // Gentle fluttering park butterflies over the wide open Alun-Alun lawn!
    butterflies_ = {
        {{460.0f, 356.0f}, 48.0f, 24.0f, 0.85f, 0.0f, {255, 224, 92, 255}},
        {{820.0f, 356.0f}, 48.0f, 24.0f, 0.80f, 2.2f, {255, 148, 198, 255}},
        {{640.0f, 324.0f}, 54.0f, 20.0f, 0.72f, 4.1f, {136, 222, 255, 255}}
    };
}

void PlaygroundMapRenderer::BuildPerimeterFence() {
    fencePosts_.clear();
    float left = playBounds_.x - 10.0f;
    float right = playBounds_.x + playBounds_.width + 10.0f;
    float top = playBounds_.y - 12.0f;
    float bottom = playBounds_.y + playBounds_.height + 8.0f;

    // Top fence posts with clean central gap framing Most Wanted Saloon at x=640
    for (float x = left; x <= right + 1.0f; x += 72.0f) {
        if (x > 556.0f && x < 724.0f) continue;
        bool corner = (x <= left + 1.0f || x >= right - 10.0f);
        fencePosts_.push_back({{std::min(x, right), top}, corner});
    }
    fencePosts_.push_back({{564.0f, top}, true});
    fencePosts_.push_back({{716.0f, top}, true});
    fencePosts_.push_back({{right, top}, true});

    // Bottom fence posts
    for (float x = left; x <= right + 1.0f; x += 72.0f) {
        bool corner = (x <= left + 1.0f || x >= right - 10.0f);
        fencePosts_.push_back({{std::min(x, right), bottom}, corner});
    }
    fencePosts_.push_back({{right, bottom}, true});

    // Left & right side posts
    for (float y = top + 74.0f; y < bottom - 30.0f; y += 74.0f) {
        fencePosts_.push_back({{left, y}, false});
        fencePosts_.push_back({{right, y}, false});
    }
}

float PlaygroundMapRenderer::ComputeGoldenHourFactor(float daylightPhase) {
    float p = std::fmod(daylightPhase, 1.0f);
    if (p < 0.0f) p += 1.0f;
    // 0.00..0.32 = Pagi Cerah, 0.32..0.62 = Siang Hangat, 0.62..0.92 = Sore Keemasan, 0.92..1.0 = fade back to Pagi
    if (p < 0.52f) return 0.0f;
    if (p < 0.72f) {
        float t = (p - 0.52f) / 0.20f;
        return t * t * (3.0f - 2.0f * t);
    }
    if (p < 0.88f) return 1.0f;
    float t = (p - 0.88f) / 0.12f;
    return 1.0f - t * t * (3.0f - 2.0f * t);
}

const char* PlaygroundMapRenderer::GetTimeOfDayLabel(float daylightPhase) {
    float p = std::fmod(daylightPhase, 1.0f);
    if (p < 0.0f) p += 1.0f;
    if (p < 0.32f || p >= 0.94f) return "Pagi Cerah";
    if (p < 0.60f) return "Siang Hangat";
    return "Sore Emas";
}

void PlaygroundMapRenderer::DrawMeadowBase(float time, const EnvironmentSnapshot& env) const {
    const float golden = env.goldenFactor;
    const float morning = env.morningFactor;
    const float night = env.nightFactor;
    const float winterW = env.seasonWeights[3];

    // Smooth 4-season storybook meadow palette (Spring -> Summer -> Autumn -> Winter snow!)
    Color seasonTop = BlendSeasonColor(
        {124, 214, 92, 255},  // Spring: fresh bright green
        {104, 198, 76, 255},  // Summer: lush sunny emerald
        {178, 174, 78, 255},  // Autumn: warm golden-olive meadow
        {214, 230, 240, 255}, // Winter: soft frosted snow meadow
        env.seasonWeights);
    Color seasonBot = BlendSeasonColor(
        {96, 186, 72, 255},   // Spring
        {80, 172, 62, 255},   // Summer
        {146, 138, 60, 255},  // Autumn
        {186, 206, 222, 255}, // Winter
        env.seasonWeights);

    // Apply smooth Pagi / Sore Emas / Malam lighting tint
    Color topCol = ColorLerp(seasonTop, ColorBrightness(seasonTop, 0.08f), morning * 0.45f);
    Color botCol = ColorLerp(seasonBot, ColorBrightness(seasonBot, 0.06f), morning * 0.45f);
    topCol = ColorLerp(topCol, {184, 168, 86, 255}, golden * (0.48f - winterW * 0.20f));
    botCol = ColorLerp(botCol, {140, 128, 68, 255}, golden * (0.48f - winterW * 0.20f));
    topCol = ColorLerp(topCol, {58, 86, 114, 255}, night * (0.58f - winterW * 0.14f));
    botCol = ColorLerp(botCol, {44, 68, 96, 255},  night * (0.58f - winterW * 0.14f));
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, topCol, botCol);

    // Soft painterly rolling park background hills
    Color hillCol = ColorBrightness(topCol, -0.08f);
    DrawEllipse(300, 40, 400.0f, 88.0f, ColorAlpha(hillCol, 0.50f));
    DrawEllipse(980, 38, 410.0f, 92.0f, ColorAlpha(hillCol, 0.50f));
    DrawEllipse(640, 710, 680.0f, 95.0f, ColorAlpha(ColorBrightness(hillCol, -0.14f), 0.45f));

    // Seasonal ground shade patches
    for (const auto& gp : grassPatches_) {
        Color patchCol = BlendSeasonColor(
            gp.color,
            gp.color,
            ColorAlpha({198, 162, 68, 255}, 0.34f),
            ColorAlpha({236, 246, 255, 255}, 0.45f),
            env.seasonWeights);
        if (night > 0.05f) {
            patchCol = ColorLerp(patchCol, ColorAlpha({46, 72, 102, 255}, 0.32f), night * 0.55f);
        }
        DrawEllipse(static_cast<int>(gp.pos.x), static_cast<int>(gp.pos.y), gp.rx, gp.ry, patchCol);
    }

    // Swaying seasonal grass blade tufts
    for (size_t i = 0; i < grassTufts_.size(); ++i) {
        const auto& gt = grassTufts_[i];
        float windMult = 1.0f + ((env.weather == WeatherType::AutumnWind || env.weather == WeatherType::RainStorm ||
                                  env.weather == WeatherType::SnowBlizzard) ? 1.1f * env.weatherIntensity : 0.0f);
        float sway = std::sin(time * (2.2f * windMult) + gt.phase) * 2.2f * gt.scale * windMult;
        float h = 10.0f * gt.scale;
        Color bladeDark = BlendSeasonColor(
            {66, 154, 58, 255}, {56, 142, 50, 255}, {148, 114, 48, 255}, {144, 174, 196, 255}, env.seasonWeights);
        Color bladeLight = BlendSeasonColor(
            {138, 222, 92, 255}, {122, 206, 82, 255}, {214, 178, 76, 255}, {226, 240, 252, 255}, env.seasonWeights);
        bladeDark  = ColorLerp(bladeDark,  {44, 68, 92, 255}, night * 0.50f);
        bladeLight = ColorLerp(bladeLight, {82, 116, 142, 255}, night * 0.45f);
        DrawLineEx(gt.pos, {gt.pos.x - 5.2f * gt.scale + sway, gt.pos.y - h * 0.82f}, 2.4f, bladeDark);
        DrawLineEx(gt.pos, {gt.pos.x + sway * 1.15f, gt.pos.y - h * 1.12f}, 2.4f, bladeDark);
        DrawLineEx(gt.pos, {gt.pos.x + 5.2f * gt.scale + sway, gt.pos.y - h * 0.78f}, 2.2f, bladeLight);
    }
}

void PlaygroundMapRenderer::DrawLilyPond(float time) const {
    Vector2 c = pondCenter_;
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 2.0f), 50.0f, 35.0f, {82, 166, 72, 255});
    DrawOutlinedEllipse(c.x, c.y, 44.0f, 29.0f, {186, 166, 126, 255}, 2.4f);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 1.0f), 39.5f, 24.5f, {58, 178, 206, 255});
    DrawEllipse(static_cast<int>(c.x - 4.0f), static_cast<int>(c.y - 3.0f), 31.0f, 17.0f, {92, 208, 230, 255});

    float r1 = 6.0f + std::fmod(time * 8.0f, 16.0f);
    float a1 = std::max(0.0f, 1.0f - (r1 - 6.0f) / 16.0f);
    DrawEllipseLines(static_cast<int>(c.x + 8.0f), static_cast<int>(c.y + 4.0f),
                     r1, r1 * 0.55f, ColorAlpha(WHITE, 0.45f * a1));

    auto drawLilyPad = [&](Vector2 lp, float rad, float notchAng) {
        DrawCircleV({lp.x + 1.5f, lp.y + 2.0f}, rad, ColorAlpha(Palette::INK, 0.18f));
        DrawCircleSector(lp, rad + 1.5f, notchAng + 18.0f, notchAng + 342.0f, 16, Palette::INK);
        DrawCircleSector(lp, rad, notchAng + 22.0f, notchAng + 338.0f, 16, {86, 198, 92, 255});
        DrawCircleSector({lp.x - 1.5f, lp.y - 1.5f}, rad * 0.65f, notchAng + 30.0f, notchAng + 320.0f, 12, {122, 224, 108, 255});
    };
    float bob = std::sin(time * 2.1f) * 1.4f;
    drawLilyPad({c.x - 15.0f, c.y - 5.0f + bob}, 8.5f, 20.0f);
    drawLilyPad({c.x + 16.0f, c.y - 7.0f - bob}, 7.2f, 140.0f);
    drawLilyPad({c.x - 4.0f, c.y + 10.0f + bob * 0.7f}, 6.8f, 240.0f);

    Vector2 fl{c.x - 16.0f, c.y - 6.0f + bob};
    DrawCircleV({fl.x - 3.0f, fl.y}, 3.2f, {255, 164, 198, 255});
    DrawCircleV({fl.x + 3.0f, fl.y}, 3.2f, {255, 164, 198, 255});
    DrawCircleV({fl.x, fl.y - 2.6f}, 3.2f, {255, 192, 218, 255});
    DrawCircleV(fl, 2.0f, Palette::UI_GOLD);

    DrawLineEx({c.x - 22.0f, c.y + 6.0f}, {c.x - 12.0f, c.y + 6.0f}, 2.0f, ColorAlpha(WHITE, 0.55f));
    DrawLineEx({c.x + 10.0f, c.y + 11.0f}, {c.x + 22.0f, c.y + 11.0f}, 1.8f, ColorAlpha(WHITE, 0.45f));
}

void PlaygroundMapRenderer::DrawMergedPathNetwork() const {
    // 4-Pass Seamless Promenade Merging for the Alun-Alun ring road & 8 building entrance spurs
    Color grassEdgeShadow = ColorAlpha({56, 122, 48, 255}, 0.32f);
    Color borderCol = {180, 144, 96, 255};
    Color fillCol = {234, 204, 152, 255};
    Color secondaryFill = {226, 196, 146, 255};
    Color highlightCol = ColorAlpha({249, 232, 192, 255}, 0.58f);

    // 4 rounded promenade corner plazas at the corners of the Alun-Alun ring!
    const Vector2 corners[4] = {
        {284.0f, 246.0f}, {996.0f, 246.0f},
        {284.0f, 466.0f}, {996.0f, 466.0f}
    };

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width + 13.0f, grassEdgeShadow);
    for (const auto& pt : corners) DrawCircleV(pt, 24.0f, grassEdgeShadow);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width + 6.5f, borderCol);
    for (const auto& pt : corners) DrawCircleV(pt, 20.5f, borderCol);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width, r.isSecondary ? secondaryFill : fillCol);
    for (const auto& pt : corners) DrawCircleV(pt, 17.0f, fillCol);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width * 0.50f, highlightCol);
    for (const auto& pt : corners) DrawCircleV(pt, 9.0f, highlightCol);

    // Subtle warm paving flecks on the Alun-Alun promenade
    for (const auto& pb : pebbles_) {
        DrawCircleV(pb.pos, pb.radius, pb.tint);
    }

    // Crisp stone entry steps from promenade into the open Alun-Alun lawn
    for (const auto& st : steppingStones_) {
        DrawSoftShadow(st.pos.x + 1.5f, st.pos.y + 2.5f, st.rx + 1.0f, st.ry + 1.0f, 0.20f);
        DrawOutlinedEllipse(st.pos.x, st.pos.y, st.rx, st.ry, st.tint, 1.8f);
        DrawEllipse(static_cast<int>(st.pos.x - 2.0f), static_cast<int>(st.pos.y - 1.5f),
                    st.rx * 0.55f, st.ry * 0.45f, ColorAlpha(WHITE, 0.36f));
    }
}

void PlaygroundMapRenderer::DrawCentralPlaza(float time, const EnvironmentSnapshot& env) const {
    const float winterW = env.seasonWeights[3];
    const float night = env.nightFactor;

    // WIDE OPEN ALUN-ALUN LAWN COURTYARD (100% open & walkable for Tupi & Rara!)
    Rectangle outerCurb{324.0f, 272.0f, 632.0f, 168.0f};
    DrawRectangleRounded({outerCurb.x + 3.0f, outerCurb.y + 5.0f, outerCurb.width, outerCurb.height},
                         0.18f, 10, ColorAlpha(Palette::INK, 0.16f));

    // Sandstone curb rim (softly frosted pale stone in Winter!)
    Color curbFill = ColorLerp({226, 204, 162, 255}, {232, 240, 248, 255}, winterW * 0.65f);
    Color curbLine = ColorLerp({158, 126, 84, 255},  {148, 172, 194, 255}, winterW * 0.65f);
    DrawRectangleRounded(outerCurb, 0.18f, 10, curbFill);
    DrawRectangleRoundedLinesEx(outerCurb, 0.18f, 10, 2.4f, curbLine);

    // Manicured open Alun-Alun field smoothly tinted per season & time-of-day
    Rectangle lawn{outerCurb.x + 9.0f, outerCurb.y + 8.0f, outerCurb.width - 18.0f, outerCurb.height - 16.0f};
    Color lawnBase = BlendSeasonColor(
        {132, 218, 88, 255},  // Spring
        {112, 204, 78, 255},  // Summer
        {188, 178, 82, 255},  // Autumn
        {222, 236, 246, 255}, // Winter snow-blanketed lawn
        env.seasonWeights);
    Color lawnStripe = BlendSeasonColor(
        {152, 232, 102, 255}, // Spring
        {132, 218, 92, 255},  // Summer
        {206, 194, 94, 255},  // Autumn
        {242, 248, 255, 255}, // Winter snow shimmer stripes
        env.seasonWeights);
    Color lawnBorder = BlendSeasonColor(
        {76, 158, 62, 255}, {64, 146, 54, 255}, {148, 126, 52, 255}, {162, 188, 212, 255}, env.seasonWeights);

    lawnBase   = ColorLerp(lawnBase,   {56, 86, 114, 255}, night * (0.50f - winterW * 0.15f));
    lawnStripe = ColorLerp(lawnStripe, {70, 102, 132, 255}, night * (0.48f - winterW * 0.15f));
    DrawRectangleRounded(lawn, 0.15f, 10, lawnBase);

    // Gentle manicured lawn stripes (classic open Alun-Alun turf feel!)
    const int stripeCount = 12;
    float stripeW = lawn.width / static_cast<float>(stripeCount);
    for (int i = 0; i < stripeCount; ++i) {
        if (i % 2 == 0) continue;
        float sx = lawn.x + i * stripeW;
        float padY = (i == 0 || i == stripeCount - 1) ? 10.0f : 3.0f;
        DrawRectangleRounded({sx, lawn.y + padY, stripeW, lawn.height - padY * 2.0f},
                             0.1f, 4, ColorAlpha(lawnStripe, 0.45f));
    }
    DrawRectangleRoundedLinesEx(lawn, 0.15f, 10, 1.8f, ColorAlpha(lawnBorder, 0.72f));

    // Flush, 100% walkable central sandstone Compass Medallion at the heart of the Alun-Alun!
    Vector2 c = plazaCenter_;
    constexpr float rx = 56.0f;
    constexpr float ry = 38.0f;
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 2.0f), rx + 3.0f, ry + 2.5f, ColorAlpha(lawnBorder, 0.30f));
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx + 2.5f, ry + 2.0f, curbLine);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx, ry, ColorLerp({242, 222, 180, 255}, {228, 236, 246, 255}, winterW * 0.55f));
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx - 10.0f, ry - 7.0f, ColorLerp({250, 236, 202, 255}, {242, 248, 255, 255}, winterW * 0.55f));
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y), rx - 10.0f, ry - 7.0f, ColorAlpha(curbLine, 0.72f));

    float gentleSpin = std::sin(time * 0.4f) * 2.5f;
    Color starCol = ColorLerp({228, 184, 118, 255}, {152, 198, 234, 255}, winterW * 0.65f);
    UIHelper::DrawComicStarburst(c, 13.0f, 24.0f, 8, gentleSpin,
                                 ColorAlpha(starCol, 0.68f),
                                 ColorAlpha(curbLine, 0.42f));
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), 13.0f, 9.0f, {246, 228, 186, 255});
    DrawCircleV(c, 3.8f, ColorAlpha(starCol, 0.85f));

    // 4 crisp sandstone entrance thresholds welcoming players from the promenade onto the open Alun-Alun lawn!
    auto drawThreshold = [&](Rectangle r) {
        DrawRectangleRounded(r, 0.35f, 4, curbFill);
        DrawRectangleRoundedLinesEx(r, 0.35f, 4, 1.8f, curbLine);
    };
    drawThreshold({618.0f, 267.0f, 44.0f, 17.0f}); // North entry slab
    drawThreshold({618.0f, 428.0f, 44.0f, 17.0f}); // South entry slab
    drawThreshold({319.0f, 338.0f, 17.0f, 36.0f}); // West entry slab
    drawThreshold({944.0f, 338.0f, 17.0f, 36.0f}); // East entry slab
}

void PlaygroundMapRenderer::DrawCentralFountain(float time, float golden) const {
    Vector2 c = plazaCenter_;
    // Soft cast shadow & carved marble basin
    DrawSoftShadow(c.x + 2.0f, c.y + 6.0f, 34.0f, 21.0f, 0.28f);
    DrawOutlinedEllipse(c.x, c.y + 2.0f, 29.0f, 18.0f, {176, 178, 186, 255}, 2.4f);
    DrawOutlinedEllipse(c.x, c.y - 3.5f, 28.0f, 17.0f, {226, 224, 216, 255}, 2.4f);

    // Shimmering azure fountain pool (reflects golden sunset warmth at Sore Emas!)
    Color waterDeep = ColorLerp({48, 174, 218, 255}, {74, 152, 198, 255}, golden * 0.55f);
    Color waterMid  = ColorLerp({92, 214, 244, 255}, {252, 206, 146, 255}, golden * 0.45f);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - 3.0f), 23.0f, 13.0f, waterDeep);
    DrawEllipse(static_cast<int>(c.x - 2.0f), static_cast<int>(c.y - 4.5f), 17.0f, 9.0f, ColorAlpha(waterMid, 0.72f));

    // Expanding animated concentric water ripples
    for (int rIdx = 0; rIdx < 2; ++rIdx) {
        float phase = std::fmod(time * 0.95f + rIdx * 0.5f, 1.0f);
        float rx = 6.0f + phase * 16.5f;
        float ry = rx * 0.56f;
        DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y - 3.0f),
                         rx, ry, ColorAlpha(WHITE, (1.0f - phase) * 0.65f));
    }

    // Tiered carved stone pedestal & golden star finial
    DrawRectangleRounded({c.x - 6.0f, c.y - 24.0f, 12.0f, 20.0f}, 0.35f, 4, {212, 208, 198, 255});
    DrawRectangleRoundedLinesEx({c.x - 6.0f, c.y - 24.0f, 12.0f, 20.0f}, 0.35f, 4, 2.0f, Palette::INK);
    DrawOutlinedEllipse(c.x, c.y - 21.0f, 14.0f, 7.2f, {236, 232, 222, 255}, 2.2f);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y - 22.0f), 10.5f, 4.8f, waterMid);

    // Upper brass-gold spout crown
    DrawRectangleRounded({c.x - 3.5f, c.y - 32.0f, 7.0f, 11.0f}, 0.4f, 4, Palette::UI_GOLD);
    DrawRectangleRoundedLinesEx({c.x - 3.5f, c.y - 32.0f, 7.0f, 11.0f}, 0.4f, 4, 1.6f, Palette::INK);
    UIHelper::DrawComicStarburst({c.x, c.y - 34.0f}, 3.0f, 6.2f, 5, time * 24.0f, Palette::UI_GOLD, Palette::INK);

    // Sparkling twin parabolic water jets + animated glistening droplets
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        Vector2 prev{c.x, c.y - 33.0f};
        for (int step = 1; step <= 6; ++step) {
            float u = static_cast<float>(step) / 6.0f;
            float wave = std::sin(time * 9.0f + u * 5.0f + s) * 0.9f;
            Vector2 pt{
                c.x + s * u * 16.5f,
                (c.y - 33.0f) - std::sin(u * PI) * 11.5f + u * 29.0f + wave
            };
            DrawLineEx(prev, pt, 3.0f - u * 0.8f, ColorAlpha({188, 242, 255, 255}, 0.85f));
            DrawLineEx(prev, pt, 1.4f, ColorAlpha(WHITE, 0.85f));
            prev = pt;
        }
        // Moving sparkle droplet along each arc
        float dPhase = std::fmod(time * 1.8f + (side < 0 ? 0.0f : 0.45f), 1.0f);
        Vector2 drop{
            c.x + s * dPhase * 17.0f,
            (c.y - 33.0f) - std::sin(dPhase * PI) * 12.0f + dPhase * 29.0f
        };
        DrawCircleV(drop, 2.3f, WHITE);
        // Tiny foam splash where jet lands in lower pool
        float spR = 2.2f + 1.4f * std::fabs(std::sin(time * 8.0f + s));
        DrawCircleV({c.x + s * 16.5f, c.y - 3.5f}, spR, ColorAlpha(WHITE, 0.72f));
    }
    // Center vertical bubbling plume
    float plumeH = 8.0f + std::sin(time * 11.0f) * 2.2f;
    DrawLineEx({c.x, c.y - 34.0f}, {c.x, c.y - 34.0f - plumeH}, 3.0f, ColorAlpha({198, 246, 255, 255}, 0.85f));
    DrawCircleV({c.x, c.y - 35.0f - plumeH}, 2.8f, WHITE);
}

void PlaygroundMapRenderer::DrawPicnicGlade() const {
    Vector2 c = picnicCenter_;
    Rectangle mat{c.x - 32.0f, c.y - 20.0f, 64.0f, 40.0f};
    DrawRectangleRounded({mat.x + 2.0f, mat.y + 3.0f, mat.width, mat.height}, 0.16f, 6, ColorAlpha(Palette::INK, 0.18f));
    DrawRectangleRounded(mat, 0.16f, 6, {254, 246, 232, 255});

    for (int col = 0; col < 4; ++col) {
        if (col % 2 == 0) {
            DrawRectangle(static_cast<int>(mat.x + 4.0f + col * 14.0f), static_cast<int>(mat.y + 3.0f),
                          14, static_cast<int>(mat.height - 6.0f), ColorAlpha({244, 108, 118, 255}, 0.45f));
        }
    }
    for (int row = 0; row < 3; ++row) {
        if (row % 2 == 0) {
            DrawRectangle(static_cast<int>(mat.x + 3.0f), static_cast<int>(mat.y + 4.0f + row * 11.0f),
                          static_cast<int>(mat.width - 6.0f), 11, ColorAlpha({244, 108, 118, 255}, 0.45f));
        }
    }
    DrawRectangleRoundedLinesEx(mat, 0.16f, 6, 2.0f, Palette::INK);

    Rectangle basket{c.x - 24.0f, c.y - 16.0f, 18.0f, 13.0f};
    DrawRectangleRounded({basket.x + 1.5f, basket.y + 2.5f, basket.width, basket.height}, 0.25f, 4, ColorAlpha(Palette::INK, 0.22f));
    DrawRectangleRounded(basket, 0.25f, 4, {196, 138, 74, 255});
    DrawLineEx({basket.x + 2, basket.y + 5}, {basket.x + basket.width - 2, basket.y + 5}, 1.5f, {146, 94, 44, 255});
    DrawLineEx({basket.x + 2, basket.y + 9}, {basket.x + basket.width - 2, basket.y + 9}, 1.5f, {146, 94, 44, 255});
    DrawRectangleRoundedLinesEx(basket, 0.25f, 4, 1.8f, Palette::INK);
    DrawCircleLinesV({basket.x + 9.0f, basket.y + 1.0f}, 6.0f, Palette::INK);

    DrawOutlinedCircle({c.x + 12.0f, c.y + 4.0f}, 4.2f, {242, 74, 82, 255}, 1.5f);
    DrawOutlinedCircle({c.x + 21.0f, c.y + 8.0f}, 3.8f, {136, 214, 72, 255}, 1.5f);
}

void PlaygroundMapRenderer::DrawPerimeterFenceRails() const {
    float left = playBounds_.x - 10.0f;
    float right = playBounds_.x + playBounds_.width + 10.0f;
    float top = playBounds_.y - 12.0f;
    float bottom = playBounds_.y + playBounds_.height + 8.0f;

    auto drawRail = [&](Vector2 a, Vector2 b) {
        DrawLineEx({a.x, a.y + 3.0f}, {b.x, b.y + 3.0f}, 6.5f, ColorAlpha(Palette::INK, 0.18f));
        DrawLineEx(a, b, 7.6f, Palette::INK);
        DrawLineEx(a, b, 4.6f, Palette::WOOD_LIGHT);
        DrawLineEx({a.x, a.y - 1.0f}, {b.x, b.y - 1.0f}, 1.6f, {210, 152, 96, 255});
    };

    // Top rails parting cleanly behind the North-Center Most Wanted Saloon (x=640)
    drawRail({left, top - 6.0f}, {564.0f, top - 6.0f});
    drawRail({left, top + 1.0f}, {564.0f, top + 1.0f});
    drawRail({716.0f, top - 6.0f}, {right, top - 6.0f});
    drawRail({716.0f, top + 1.0f}, {right, top + 1.0f});

    // Bottom rails
    drawRail({left, bottom - 6.0f}, {right, bottom - 6.0f});
    drawRail({left, bottom + 1.0f}, {right, bottom + 1.0f});

    // Left & right rails
    drawRail({left, top}, {left, bottom});
    drawRail({right, top}, {right, bottom});
}

void PlaygroundMapRenderer::DrawAttractionGroundApron(const AttractionRenderInfo& attr, float time) const {
    Vector2 c = attr.center;
    float react = attr.reactAmount;
    bool anyNear = attr.p1Near || attr.p2Near;
    bool bothNear = attr.p1Near && attr.p2Near;

    switch (attr.targetScene) {
        case SceneType::AduSapi: {
            DrawSoftShadow(c.x, c.y + 18.0f, 92.0f, 48.0f, 0.16f);
            DrawOutlinedEllipse(c.x, c.y + 14.0f, 88.0f, 44.0f, {178, 134, 84, 255}, 2.4f);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 13.0f), 80.0f, 38.0f, {236, 198, 134, 255});
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.0f), 62.0f, 27.0f, {246, 214, 156, 255});
            DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 13.0f), 68.0f, 31.0f, ColorAlpha({186, 138, 82, 255}, 0.55f));
            // Scattered straw wisps on the corral dirt
            Color straw = {236, 192, 74, 255};
            DrawLineEx({c.x - 42, c.y + 24}, {c.x - 33, c.y + 26}, 2.0f, straw);
            DrawLineEx({c.x - 36, c.y + 29}, {c.x - 28, c.y + 27}, 1.8f, straw);
            DrawLineEx({c.x + 28, c.y + 28}, {c.x + 37, c.y + 26}, 2.0f, straw);
            break;
        }
        case SceneType::PertahankanBenteng: {
            // Warm Wild West desert sand clearing & wooden saloon hitching boardwalk
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 104.0f, 48.0f, {168, 174, 78, 255});
            DrawSoftShadow(c.x, c.y + 20.0f, 94.0f, 40.0f, 0.18f);
            DrawOutlinedEllipse(c.x, c.y + 16.0f, 88.0f, 36.0f, {222, 168, 102, 255}, 2.2f);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 16.0f), 78.0f, 30.0f, {236, 188, 124, 255});
            // Subtle sunlit sand pebbles & dust streaks
            DrawCircleV({c.x - 46.0f, c.y + 24.0f}, 3.5f, {192, 134, 74, 210});
            DrawCircleV({c.x + 48.0f, c.y + 20.0f}, 4.0f, {192, 134, 74, 210});
            DrawCircleV({c.x + 28.0f, c.y + 32.0f}, 2.8f, {178, 118, 62, 200});
            break;
        }
        case SceneType::KaburLabirin: {
            // Rounded warm garden courtyard floor with crisp sandy maze walkways inside!
            Rectangle base{c.x - 94.0f, c.y - 52.0f, 188.0f, 110.0f};
            DrawRectangleRounded({base.x + 3.0f, base.y + 5.0f, base.width, base.height}, 0.22f, 8, ColorAlpha(Palette::INK, 0.20f));
            DrawRectangleRounded(base, 0.22f, 8, {172, 148, 112, 255});
            Rectangle inner{base.x + 6.0f, base.y + 6.0f, base.width - 12.0f, base.height - 12.0f};
            DrawRectangleRounded(inner, 0.18f, 8, {240, 218, 172, 255});
            // Subtle sunlit maze trail center lines guiding the eye from entrance to center treasure
            Color trail = ColorAlpha({252, 238, 204, 255}, 0.65f);
            DrawLineEx({c.x, c.y + 50.0f}, {c.x, c.y + 22.0f}, 12.0f, trail);
            DrawLineEx({c.x - 62.0f, c.y + 22.0f}, {c.x + 62.0f, c.y + 22.0f}, 10.0f, trail);
            DrawLineEx({c.x - 62.0f, c.y - 28.0f}, {c.x + 62.0f, c.y - 28.0f}, 10.0f, trail);
            DrawRectangleRoundedLinesEx(base, 0.22f, 8, 2.4f, Palette::INK);
            break;
        }
        case SceneType::DuelTaman: {
            DrawSoftShadow(c.x, c.y + 16.0f, 92.0f, 50.0f, 0.24f);
            DrawOutlinedEllipse(c.x, c.y + 12.0f, 88.0f, 46.0f, {234, 78, 92, 255}, 2.8f);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 11.0f), 81.0f, 41.0f, {64, 158, 240, 255});
            DrawOutlinedEllipse(c.x, c.y + 10.0f, 71.0f, 35.0f, {254, 240, 212, 255}, 2.0f);
            DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 10.0f), 36.0f, 17.0f, ColorAlpha({234, 78, 92, 255}, 0.65f));
            DrawCircleV({c.x - 42.0f, c.y + 10.0f}, 6.0f, ColorAlpha(Palette::TUPI_PRIMARY, 0.45f));
            DrawCircleV({c.x + 42.0f, c.y + 10.0f}, 6.0f, ColorAlpha(Palette::RARA_PRIMARY, 0.45f));
            break;
        }
        case SceneType::RumahKostum: {
            // Lush cottage front yard lawn + charming stepping-stone entry path!
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 14.0f), 104.0f, 54.0f, {118, 210, 88, 255});
            DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 14.0f), 104.0f, 54.0f, ColorAlpha({76, 162, 62, 255}, 0.45f));
            // Cozy stepping-stone footpath curving cleanly out front of the door
            DrawOutlinedEllipse(c.x - 10.0f, c.y + 34.0f, 10.5f, 6.0f, {226, 212, 188, 255}, 1.5f);
            DrawOutlinedEllipse(c.x - 6.0f,  c.y + 46.0f, 9.5f,  5.6f, {218, 204, 178, 255}, 1.5f);
            // Welcome doormat right at cottage doorstep
            Rectangle mat{c.x - 24.0f, c.y + 21.0f, 24.0f, 9.0f};
            DrawRectangleRounded(mat, 0.3f, 4, {212, 128, 72, 255});
            DrawRectangleRoundedLinesEx(mat, 0.3f, 4, 1.6f, Palette::INK);
            break;
        }
        case SceneType::BolaTaman: {
            Rectangle border{c.x - 88.0f, c.y - 44.0f, 176.0f, 94.0f};
            DrawRectangleRounded({border.x + 3.0f, border.y + 5.0f, border.width, border.height}, 0.14f, 6, ColorAlpha(Palette::INK, 0.24f));
            DrawRectangleRounded(border, 0.14f, 6, {236, 224, 198, 255});
            Rectangle pitch{border.x + 5.0f, border.y + 5.0f, border.width - 10.0f, border.height - 10.0f};
            DrawRectangleRounded(pitch, 0.12f, 6, {74, 178, 66, 255});
            float stripeW = pitch.width / 6.0f;
            for (int s = 0; s < 6; s += 2) {
                DrawRectangle(static_cast<int>(pitch.x + s * stripeW + 1.0f), static_cast<int>(pitch.y + 2.0f),
                              static_cast<int>(stripeW), static_cast<int>(pitch.height - 4.0f), {96, 198, 78, 255});
            }
            DrawRectangleRoundedLinesEx(border, 0.14f, 6, 2.6f, Palette::INK);
            Color chalk = ColorAlpha(WHITE, 0.88f);
            Rectangle field{pitch.x + 7.0f, pitch.y + 6.0f, pitch.width - 14.0f, pitch.height - 12.0f};
            DrawRectangleLinesEx(field, 2.0f, chalk);
            DrawLineEx({c.x, field.y}, {c.x, field.y + field.height}, 2.0f, chalk);
            float midY = field.y + field.height * 0.5f;
            DrawCircleLinesV({c.x, midY}, 15.0f, chalk);
            DrawCircleV({c.x, midY}, 2.6f, chalk);
            DrawRectangleLinesEx({field.x, midY - 22.0f, 22.0f, 44.0f}, 1.8f, chalk);
            DrawRectangleLinesEx({field.x + field.width - 22.0f, midY - 22.0f, 22.0f, 44.0f}, 1.8f, chalk);
            DrawRectangleLinesEx({field.x, midY - 12.0f, 9.0f, 24.0f}, 1.5f, chalk);
            DrawRectangleLinesEx({field.x + field.width - 9.0f, midY - 12.0f, 9.0f, 24.0f}, 1.5f, chalk);
            break;
        }
        case SceneType::KebunZombie: {
            // Hand-drawn wooden raised planter bed with classic PvZ checkered lawn & mini red lawnmower!
            Rectangle frame{c.x - 74.0f, c.y - 36.0f, 148.0f, 78.0f};
            DrawRectangleRounded({frame.x + 3.0f, frame.y + 5.0f, frame.width, frame.height}, 0.16f, 6, ColorAlpha(Palette::INK, 0.24f));
            DrawRectangleRounded(frame, 0.16f, 6, Palette::WOOD_MID);
            DrawRectangleRoundedLinesEx(frame, 0.16f, 6, 2.5f, Palette::INK);

            Rectangle lawn{frame.x + 7.0f, frame.y + 7.0f, frame.width - 14.0f, frame.height - 14.0f};
            DrawRectangleRounded(lawn, 0.10f, 6, {96, 198, 72, 255});
            float cellW = lawn.width / 4.0f;
            float cellH = lawn.height / 2.0f;
            for (int r = 0; r < 2; ++r) {
                for (int col = 0; col < 4; ++col) {
                    Color tile = ((r + col) % 2 == 0) ? Color{118, 218, 86, 255} : Color{84, 186, 66, 255};
                    DrawRectangle(static_cast<int>(lawn.x + col * cellW + 1.0f),
                                  static_cast<int>(lawn.y + r * cellH + 1.0f),
                                  static_cast<int>(cellW - 1.0f),
                                  static_cast<int>(cellH - 1.0f), tile);
                }
            }
            DrawRectangleRoundedLinesEx(lawn, 0.10f, 6, 1.8f, Palette::WOOD_DARK);

            // Corner wooden planter pegs
            const Vector2 pegs[4] = {
                {frame.x + 4.5f, frame.y + 4.5f},
                {frame.x + frame.width - 4.5f, frame.y + 4.5f},
                {frame.x + 4.5f, frame.y + frame.height - 4.5f},
                {frame.x + frame.width - 4.5f, frame.y + frame.height - 4.5f}
            };
            for (const auto& pg : pegs) {
                DrawOutlinedCircle(pg, 3.0f, Palette::WOOD_LIGHT, 1.3f);
            }
            break;
        }
        case SceneType::GedungOlahraga: {
            // Bright Wii Sports-style Olympic stadium tiled plaza apron + sporty court stripes!
            DrawSoftShadow(c.x, c.y + 22.0f, 88.0f, 44.0f, 0.22f);
            DrawOutlinedEllipse(c.x, c.y + 18.0f, 84.0f, 40.0f, {236, 242, 250, 255}, 2.4f);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f), 74.0f, 33.0f, {74, 174, 244, 255});
            DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f), 64.0f, 27.0f, ColorAlpha(WHITE, 0.85f));
            // Crisp painted running track lane dashes & welcome red-carpet steps
            Rectangle steps{c.x - 24.0f, c.y + 24.0f, 48.0f, 14.0f};
            DrawRectangleRounded(steps, 0.25f, 4, {246, 238, 224, 255});
            DrawLineEx({steps.x + 3.0f, steps.y + 5.0f}, {steps.x + steps.width - 3.0f, steps.y + 5.0f}, 1.6f, {194, 202, 214, 255});
            DrawLineEx({steps.x + 3.0f, steps.y + 10.0f}, {steps.x + steps.width - 3.0f, steps.y + 10.0f}, 1.6f, {194, 202, 214, 255});
            DrawRectangleRoundedLinesEx(steps, 0.25f, 4, 1.8f, Palette::INK);
            break;
        }
        case SceneType::GerbangPetualangan: {
            // Warm sandstone LEGO studded baseplate courtyard with embossed brick studs!
            Rectangle base{c.x - 78.0f, c.y - 26.0f, 156.0f, 68.0f};
            DrawRectangleRounded({base.x + 3.0f, base.y + 5.0f, base.width, base.height}, 0.16f, 6, ColorAlpha(Palette::INK, 0.24f));
            DrawRectangleRounded(base, 0.16f, 6, {186, 150, 96, 255});
            Rectangle plate{base.x + 6.0f, base.y + 5.0f, base.width - 12.0f, base.height - 10.0f};
            DrawRectangleRounded(plate, 0.12f, 6, {228, 198, 134, 255});
            // Subtle LEGO baseplate stud grid
            for (int r = 0; r < 3; ++r) {
                for (int col = 0; col < 7; ++col) {
                    float sx = plate.x + 12.0f + static_cast<float>(col) * 20.0f;
                    float sy = plate.y + 11.0f + static_cast<float>(r) * 18.0f;
                    DrawEllipse(static_cast<int>(sx), static_cast<int>(sy + 1.5f), 5.0f, 3.0f, ColorAlpha({156, 122, 68, 255}, 0.65f));
                    DrawEllipse(static_cast<int>(sx), static_cast<int>(sy), 4.8f, 2.8f, {244, 218, 158, 255});
                }
            }
            // Golden treasure runner leading into the temple archway
            Rectangle runner{c.x - 20.0f, c.y + 8.0f, 40.0f, 34.0f};
            DrawRectangleRounded(runner, 0.2f, 4, {236, 174, 52, 255});
            DrawRectangleRoundedLinesEx(runner, 0.2f, 4, 1.8f, Palette::INK);
            DrawRectangleRoundedLinesEx(base, 0.16f, 6, 2.5f, Palette::INK);
            break;
        }
        default: break;
    }

    if (anyNear || react > 0.03f) {
        float pulse = 0.5f + 0.5f * std::sin(time * (bothNear ? 8.0f : 3.8f));
        Color ringCol = bothNear ? Palette::UI_GOLD : attr.accentColor;
        DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 14.0f),
                    attr.interactionRadius * 0.96f, attr.interactionRadius * 0.52f,
                    ColorAlpha(ringCol, react * (0.14f + 0.06f * pulse)));
        DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 14.0f),
                         attr.interactionRadius * (0.94f + pulse * 0.04f),
                         attr.interactionRadius * (0.51f + pulse * 0.025f),
                         ColorAlpha(ringCol, std::min(1.0f, 0.35f + react * 0.65f)));
    }
}

void PlaygroundMapRenderer::DrawGroundAndPaths(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions,
                                               float time, const EnvironmentSnapshot& env) const {
    DrawMeadowBase(time, env);
    DrawMergedPathNetwork();
    DrawCentralPlaza(time, env);
    DrawPerimeterFenceRails();

    for (const auto& attr : attractions) {
        DrawAttractionGroundApron(attr, time);
    }
    for (const auto& rock : rocks_) {
        DrawRock(rock);
    }
    for (const auto& patch : flowerPatches_) {
        DrawFlowerPatch(patch, time);
    }
}

void PlaygroundMapRenderer::DrawTree(const TreeProp& tree, float time, const EnvironmentSnapshot& env) const {
    Vector2 p = tree.pos;
    float s = tree.scale;
    float windMult = 1.0f + ((env.weather == WeatherType::AutumnWind || env.weather == WeatherType::RainStorm ||
                              env.weather == WeatherType::SnowBlizzard) ? 0.9f * env.weatherIntensity : 0.0f);
    float sway = std::sin(time * (1.9f * windMult) + tree.swayPhase) * 1.8f * s * windMult;
    const float winterW = env.seasonWeights[3];

    DrawSoftShadow(p.x + 5.0f * s, p.y + 4.0f * s, 28.0f * s, 12.0f * s, 0.24f);

    Rectangle trunk{p.x - 6.5f * s, p.y - 24.0f * s, 13.0f * s, 26.0f * s};
    DrawRectangleRounded(trunk, 0.35f, 4, Palette::WOOD_MID);
    DrawRectangleRounded({trunk.x + 2.0f * s, trunk.y + 2.0f * s, 4.0f * s, trunk.height - 4.0f * s},
                         0.3f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(trunk, 0.35f, 4, 2.2f, Palette::INK);

    if (tree.type == TreeArchetype::Pine) {
        Color pineCol = BlendSeasonColor(
            tree.foliageColor, {42, 138, 68, 255}, {76, 126, 62, 255}, {62, 124, 118, 255}, env.seasonWeights);
        Color pineAcc = BlendSeasonColor(
            tree.accentColor, {72, 174, 88, 255}, {122, 162, 74, 255}, {108, 166, 168, 255}, env.seasonWeights);
        Color deep = ColorBrightness(pineCol, -0.22f);
        auto drawTier = [&](float yOff, float halfW, float h, Color col) {
            Vector2 top{p.x + sway * (1.0f - yOff * 0.008f), p.y - yOff - h};
            Vector2 bl{p.x - halfW + sway * 0.4f, p.y - yOff};
            Vector2 br{p.x + halfW + sway * 0.4f, p.y - yOff};
            DrawLineEx(top, bl, 5.2f, Palette::INK);
            DrawLineEx(top, br, 5.2f, Palette::INK);
            DrawLineEx(bl, br, 5.2f, Palette::INK);
            DrawSafeTriangle(top, bl, br, col);
            DrawSafeTriangle(top, {bl.x + 4.0f * s, bl.y - 2.0f * s}, {p.x + sway * 0.5f, bl.y - 2.0f * s}, pineAcc);
            // Smooth cartoon snow cap on pine tips in Winter!
            if (winterW > 0.05f) {
                Vector2 sL{top.x + (bl.x - top.x) * 0.44f, top.y + (bl.y - top.y) * 0.44f};
                Vector2 sR{top.x + (br.x - top.x) * 0.44f, top.y + (br.y - top.y) * 0.44f};
                DrawSafeTriangle(top, sL, sR, ColorAlpha({244, 250, 255, 255}, winterW * 0.94f));
            }
        };
        drawTier(14.0f * s, 26.0f * s, 28.0f * s, deep);
        drawTier(30.0f * s, 22.0f * s, 26.0f * s, pineCol);
        drawTier(45.0f * s, 16.0f * s, 22.0f * s, pineCol);
        return;
    }

    // Smooth 4-season foliage transition for Blossom & Oak trees!
    Color folCol = tree.foliageColor;
    Color accCol = tree.accentColor;
    if (tree.type == TreeArchetype::Blossom) {
        folCol = BlendSeasonColor(
            {250, 152, 188, 255}, // Spring: Sakura pink!
            {68, 174, 78, 255},   // Summer: Lush summer green
            {226, 98, 54, 255},   // Autumn: Fiery maple crimson-orange!
            {176, 206, 224, 255}, // Winter: Frosted icy-blue canopy
            env.seasonWeights);
        accCol = BlendSeasonColor(
            {255, 214, 230, 255}, // Spring
            {118, 214, 96, 255},  // Summer
            {252, 178, 68, 255},  // Autumn
            {238, 248, 255, 255}, // Winter
            env.seasonWeights);
    } else {
        folCol = BlendSeasonColor(
            {76, 176, 78, 255},   // Spring
            {56, 156, 66, 255},   // Summer
            {234, 154, 48, 255},  // Autumn: Golden-amber oak!
            {148, 184, 204, 255}, // Winter: Frosted winter oak
            env.seasonWeights);
        accCol = BlendSeasonColor(
            {126, 216, 92, 255},  // Spring
            {102, 198, 86, 255},  // Summer
            {255, 212, 86, 255},  // Autumn
            {232, 244, 255, 255}, // Winter
            env.seasonWeights);
    }

    Vector2 c{p.x + sway, p.y - 34.0f * s};
    float r = 24.0f * s;
    Color shade = ColorBrightness(folCol, -0.18f);

    DrawCircleV({c.x - r * 0.56f, c.y + r * 0.22f}, r * 0.72f + 2.6f, Palette::INK);
    DrawCircleV({c.x + r * 0.56f, c.y + r * 0.22f}, r * 0.72f + 2.6f, Palette::INK);
    DrawCircleV({c.x - r * 0.30f, c.y - r * 0.42f}, r * 0.68f + 2.6f, Palette::INK);
    DrawCircleV({c.x + r * 0.34f, c.y - r * 0.36f}, r * 0.64f + 2.6f, Palette::INK);
    DrawCircleV(c, r * 0.88f + 2.6f, Palette::INK);

    DrawCircleV({c.x - r * 0.56f, c.y + r * 0.22f}, r * 0.72f, shade);
    DrawCircleV({c.x + r * 0.56f, c.y + r * 0.22f}, r * 0.72f, shade);
    DrawCircleV(c, r * 0.88f, folCol);

    DrawCircleV({c.x - r * 0.30f, c.y - r * 0.42f}, r * 0.68f, folCol);
    DrawCircleV({c.x + r * 0.34f, c.y - r * 0.36f}, r * 0.64f, folCol);
    DrawCircleV({c.x - r * 0.26f, c.y - r * 0.32f}, r * 0.52f, accCol);
    DrawCircleV({c.x + r * 0.16f, c.y - r * 0.46f}, r * 0.36f, ColorAlpha(accCol, 0.85f));

    // Soft white snow pillow draped on top of canopy during Winter!
    if (winterW > 0.05f) {
        Color snowCap = ColorAlpha({246, 252, 255, 255}, winterW * 0.92f);
        DrawEllipse(static_cast<int>(c.x - r * 0.22f), static_cast<int>(c.y - r * 0.56f), r * 0.54f, r * 0.26f, snowCap);
        DrawEllipse(static_cast<int>(c.x + r * 0.26f), static_cast<int>(c.y - r * 0.48f), r * 0.44f, r * 0.22f, snowCap);
    } else if (tree.type == TreeArchetype::Blossom && env.seasonWeights[0] > 0.25f) {
        float a = env.seasonWeights[0];
        DrawCircleV({c.x - 10.0f * s, c.y + 2.0f * s}, 3.2f * s, ColorAlpha(WHITE, a));
        DrawCircleV({c.x + 11.0f * s, c.y - 4.0f * s}, 2.8f * s, ColorAlpha(WHITE, a));
        DrawCircleV({c.x - 2.0f * s, c.y - 12.0f * s}, 3.0f * s, ColorAlpha({255, 232, 240, 255}, a));
    } else {
        DrawCircleV({c.x - 10.0f * s, c.y + 4.0f * s}, 2.6f * s, {255, 212, 84, 220});
        DrawCircleV({c.x + 10.0f * s, c.y + 1.0f * s}, 2.4f * s, {255, 212, 84, 220});
    }
}

void PlaygroundMapRenderer::DrawBush(const BushProp& bush, float time, const EnvironmentSnapshot& env) const {
    Vector2 p = bush.pos;
    float s = bush.scale;
    float sway = std::sin(time * 2.4f + bush.swayPhase) * 1.1f * s;
    float r = 13.5f * s;
    const float winterW = env.seasonWeights[3];

    DrawSoftShadow(p.x + 2.0f, p.y + 3.0f, 22.0f * s, 8.5f * s, 0.22f);

    Vector2 cL{p.x - 10.0f * s + sway * 0.6f, p.y - 3.5f * s};
    Vector2 cR{p.x + 10.0f * s + sway * 0.6f, p.y - 3.5f * s};
    Vector2 cM{p.x + sway, p.y - 8.5f * s};

    DrawCircleV(cL, r * 0.78f + 2.2f, Palette::INK);
    DrawCircleV(cR, r * 0.74f + 2.2f, Palette::INK);
    DrawCircleV(cM, r * 0.92f + 2.2f, Palette::INK);

    Color baseCol = BlendSeasonColor(
        bush.baseColor,
        ColorBrightness(bush.baseColor, -0.06f),
        {178, 128, 52, 255},
        {138, 174, 192, 255},
        env.seasonWeights);
    Color shade = ColorBrightness(baseCol, -0.18f);
    Color hi = ColorBrightness(baseCol, 0.24f);
    DrawCircleV(cL, r * 0.78f, shade);
    DrawCircleV(cR, r * 0.74f, shade);
    DrawCircleV(cM, r * 0.92f, baseCol);
    DrawCircleV({cM.x - 3.0f * s, cM.y - 3.5f * s}, r * 0.50f, hi);
    DrawCircleV({cL.x - 2.0f * s, cL.y - 2.5f * s}, r * 0.36f, hi);

    if (winterW > 0.05f) {
        DrawEllipse(static_cast<int>(cM.x), static_cast<int>(cM.y - r * 0.52f),
                    r * 0.68f, r * 0.32f, ColorAlpha({246, 252, 255, 255}, winterW * 0.92f));
    } else if (bush.variant == BushVariant::Berry) {
        DrawOutlinedCircle({cL.x + 2.0f * s, cL.y - 1.0f * s}, 2.4f * s, bush.accentColor, 1.0f);
        DrawOutlinedCircle({cM.x + 3.0f * s, cM.y - 2.0f * s}, 2.4f * s, bush.accentColor, 1.0f);
        DrawOutlinedCircle({cR.x - 1.0f * s, cR.y - 2.5f * s}, 2.2f * s, bush.accentColor, 1.0f);
    } else if (bush.variant == BushVariant::Flowering) {
        auto miniFl = [&](Vector2 fp) {
            DrawCircleV(fp, 3.3f * s, bush.accentColor);
            DrawCircleV(fp, 1.4f * s, Palette::UI_GOLD);
        };
        miniFl({cL.x + 1.0f * s, cL.y - 2.5f * s});
        miniFl({cM.x + 2.5f * s, cM.y - 3.0f * s});
        miniFl({cR.x - 2.0f * s, cR.y - 1.0f * s});
    }
}

void PlaygroundMapRenderer::DrawFlowerPatch(const FlowerPatch& patch, float time) const {
    const Vector2 offsets[5] = {
        {-9.0f, -2.0f}, {8.0f, -4.0f}, {0.0f, 4.0f}, {-4.0f, -9.0f}, {11.0f, 5.0f}
    };
    DrawEllipse(static_cast<int>(patch.pos.x + 1.0f), static_cast<int>(patch.pos.y + 1.0f),
                17.0f, 10.0f, ColorAlpha({76, 168, 64, 255}, 0.55f));

    for (int i = 0; i < patch.count && i < 5; ++i) {
        float sway = std::sin(time * 2.6f + patch.seed + i * 0.9f) * 1.4f;
        Vector2 fp{patch.pos.x + offsets[i].x + sway, patch.pos.y + offsets[i].y};
        Color petal = (i % 2 == 0) ? patch.colorA : patch.colorB;
        DrawCircleV({fp.x - 2.8f, fp.y}, 3.1f, Palette::INK);
        DrawCircleV({fp.x + 2.8f, fp.y}, 3.1f, Palette::INK);
        DrawCircleV({fp.x, fp.y - 2.8f}, 3.1f, Palette::INK);
        DrawCircleV({fp.x, fp.y + 2.8f}, 3.1f, Palette::INK);
        DrawCircleV({fp.x - 2.8f, fp.y}, 2.1f, petal);
        DrawCircleV({fp.x + 2.8f, fp.y}, 2.1f, petal);
        DrawCircleV({fp.x, fp.y - 2.8f}, 2.1f, petal);
        DrawCircleV({fp.x, fp.y + 2.8f}, 2.1f, petal);
        DrawCircleV(fp, 1.8f, Palette::UI_GOLD);
    }
}

void PlaygroundMapRenderer::DrawRock(const RockProp& rock) const {
    DrawSoftShadow(rock.pos.x + 1.5f, rock.pos.y + 2.5f, rock.rx + 1.5f, rock.ry + 1.0f, 0.22f);
    DrawOutlinedEllipse(rock.pos.x, rock.pos.y, rock.rx, rock.ry, rock.tint, 1.9f);
    DrawEllipse(static_cast<int>(rock.pos.x - rock.rx * 0.24f),
                static_cast<int>(rock.pos.y - rock.ry * 0.25f),
                rock.rx * 0.52f, rock.ry * 0.42f, ColorBrightness(rock.tint, 0.22f));
}

void PlaygroundMapRenderer::DrawBench(const BenchProp& bench) const {
    Vector2 p = bench.pos;
    float w = bench.width;
    float halfW = w * 0.5f;

    DrawSoftShadow(p.x, p.y + 4.0f, halfW + 4.0f, 8.5f, 0.24f);

    DrawRectangleRounded({p.x - halfW + 4.0f, p.y - 8.0f, 4.5f, 12.0f}, 0.3f, 4, {66, 72, 86, 255});
    DrawRectangleRounded({p.x + halfW - 8.5f, p.y - 8.0f, 4.5f, 12.0f}, 0.3f, 4, {66, 72, 86, 255});

    Rectangle back{p.x - halfW, p.y - 18.0f, w, 7.5f};
    DrawRectangleRounded(back, 0.35f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(back, 0.35f, 4, 1.9f, Palette::INK);

    Rectangle seat{p.x - halfW - 1.5f, p.y - 9.0f, w + 3.0f, 8.5f};
    DrawRectangleRounded(seat, 0.35f, 4, {194, 134, 78, 255});
    DrawLineEx({seat.x + 4.0f, seat.y + 3.5f}, {seat.x + seat.width - 4.0f, seat.y + 3.5f}, 1.3f, ColorAlpha(Palette::WOOD_DARK, 0.45f));
    DrawRectangleRoundedLinesEx(seat, 0.35f, 4, 2.0f, Palette::INK);

    DrawLineEx({p.x - halfW + 1.0f, p.y - 14.0f}, {p.x - halfW + 1.0f, p.y - 2.0f}, 3.0f, Palette::INK);
    DrawLineEx({p.x + halfW - 1.0f, p.y - 14.0f}, {p.x + halfW - 1.0f, p.y - 2.0f}, 3.0f, Palette::INK);
}

void PlaygroundMapRenderer::DrawStreetLamp(const LampProp& lamp, float time, float golden) const {
    Vector2 p = lamp.pos;
    DrawSoftShadow(p.x + 2.0f, p.y + 2.0f, 10.0f, 5.0f, 0.24f);
    // Warm golden ground pool when park lanterns ignite at golden hour!
    if (golden > 0.05f) {
        float gPulse = 0.85f + 0.15f * std::sin(time * 3.2f + p.x * 0.03f);
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + 2.0f),
                    32.0f * gPulse, 17.0f * gPulse, ColorAlpha({255, 204, 96, 255}, 0.26f * golden));
    }
    DrawOutlinedEllipse(p.x, p.y, 7.5f, 4.5f, {146, 156, 168, 255}, 1.8f);

    DrawLineEx({p.x, p.y - 1.0f}, {p.x, p.y - 34.0f}, 5.2f, Palette::INK);
    DrawLineEx({p.x, p.y - 1.0f}, {p.x, p.y - 34.0f}, 2.6f, {84, 94, 110, 255});
    DrawLineEx({p.x - 5.5f, p.y - 26.0f}, {p.x + 5.5f, p.y - 26.0f}, 2.4f, Palette::INK);

    Vector2 bulb{p.x, p.y - 38.0f};
    float pulse = 0.5f + 0.5f * std::sin(time * 2.8f + p.x * 0.04f);
    float haloR = 13.5f + pulse * 2.0f + golden * 22.0f;
    float haloA = 0.18f + pulse * 0.08f + golden * 0.28f;
    DrawCircleGradient(static_cast<int>(bulb.x), static_cast<int>(bulb.y), haloR,
                       ColorAlpha({255, 218, 108, 255}, haloA), ColorAlpha({255, 180, 68, 255}, 0.0f));
    DrawOutlinedCircle(bulb, 5.6f, ColorLerp({255, 238, 152, 255}, {255, 248, 202, 255}, golden), 1.8f);
    DrawCircleV({bulb.x - 1.4f, bulb.y - 1.4f}, 2.2f, WHITE);

    Vector2 capTop{bulb.x, bulb.y - 9.5f};
    DrawSafeTriangle(capTop, {bulb.x - 7.5f, bulb.y - 4.0f}, {bulb.x + 7.5f, bulb.y - 4.0f}, {68, 76, 92, 255});
    DrawLineEx(capTop, {bulb.x - 7.5f, bulb.y - 4.0f}, 1.8f, Palette::INK);
    DrawLineEx(capTop, {bulb.x + 7.5f, bulb.y - 4.0f}, 1.8f, Palette::INK);
}

void PlaygroundMapRenderer::DrawWoodenSignpost(const SignpostProp& post) const {
    Vector2 p = post.pos;
    DrawSoftShadow(p.x + 2.0f, p.y + 2.0f, 11.0f, 5.0f, 0.22f);

    Rectangle pole{p.x - 3.2f, p.y - 30.0f, 6.4f, 32.0f};
    DrawRectangleRounded(pole, 0.3f, 4, Palette::WOOD_MID);
    DrawRectangleRoundedLinesEx(pole, 0.3f, 4, 1.8f, Palette::INK);

    if (post.pointRight) {
        Rectangle rSign{p.x - 4.0f, p.y - 26.0f, 20.0f, 7.5f};
        DrawRectangleRounded(rSign, 0.25f, 4, Palette::WOOD_LIGHT);
        DrawSafeTriangle({rSign.x + rSign.width + 5.0f, rSign.y + 3.75f},
                         {rSign.x + rSign.width - 1.0f, rSign.y},
                         {rSign.x + rSign.width - 1.0f, rSign.y + rSign.height}, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(rSign, 0.25f, 4, 1.6f, Palette::INK);
    }
    if (post.pointLeft) {
        Rectangle lSign{p.x - 16.0f, p.y - 17.5f, 20.0f, 7.5f};
        DrawRectangleRounded(lSign, 0.25f, 4, {194, 134, 78, 255});
        DrawSafeTriangle({lSign.x - 5.0f, lSign.y + 3.75f},
                         {lSign.x + 1.0f, lSign.y},
                         {lSign.x + 1.0f, lSign.y + lSign.height}, {194, 134, 78, 255});
        DrawRectangleRoundedLinesEx(lSign, 0.25f, 4, 1.6f, Palette::INK);
    }
}

void PlaygroundMapRenderer::DrawPinwheel(const PinwheelProp& pw, float time) const {
    Vector2 p = pw.pos;
    DrawSoftShadow(p.x + 1.0f, p.y + 2.0f, 6.5f, 3.0f, 0.20f);
    DrawLineEx(p, {p.x, p.y - 24.0f}, 2.4f, Palette::WOOD_DARK);

    Vector2 hub{p.x, p.y - 24.0f};
    float ang0 = time * pw.speed;
    for (int i = 0; i < 4; ++i) {
        float a = ang0 + i * (PI * 0.5f);
        Vector2 tip{hub.x + std::cos(a) * 10.5f, hub.y + std::sin(a) * 10.5f};
        Vector2 side{hub.x + std::cos(a + 0.55f) * 6.5f, hub.y + std::sin(a + 0.55f) * 6.5f};
        Color col = (i % 2 == 0) ? pw.colorA : pw.colorB;
        DrawSafeTriangle(hub, tip, side, col);
        DrawLineEx(hub, tip, 1.4f, Palette::INK);
        DrawLineEx(tip, side, 1.4f, Palette::INK);
    }
    DrawOutlinedCircle(hub, 2.5f, WHITE, 1.3f);
}

void PlaygroundMapRenderer::DrawCattailCluster(Vector2 pos, float time) const {
    float sw = std::sin(time * 2.1f + pos.x * 0.05f) * 2.0f;
    DrawLineEx(pos, {pos.x - 5.0f + sw, pos.y - 18.0f}, 2.4f, {64, 148, 66, 255});
    DrawLineEx({pos.x + 2.0f, pos.y}, {pos.x + 3.0f + sw * 1.1f, pos.y - 22.0f}, 2.4f, {74, 162, 72, 255});
    DrawLineEx({pos.x + 5.0f, pos.y + 1.0f}, {pos.x + 9.0f + sw * 0.8f, pos.y - 15.0f}, 2.0f, {86, 178, 78, 255});
    DrawOutlinedEllipse(pos.x + 3.0f + sw * 0.9f, pos.y - 18.0f, 2.6f, 5.2f, {126, 74, 42, 255}, 1.3f);
    DrawOutlinedEllipse(pos.x - 4.5f + sw * 0.8f, pos.y - 14.0f, 2.2f, 4.2f, {136, 82, 48, 255}, 1.2f);
}

void PlaygroundMapRenderer::DrawFencePostItem(const FencePost& fp) const {
    float w = fp.isCorner ? 13.0f : 10.5f;
    float h = fp.isCorner ? 22.0f : 18.0f;
    Rectangle post{fp.pos.x - w * 0.5f, fp.pos.y - h + 4.0f, w, h};
    DrawRectangleRounded({post.x + 2.0f, post.y + 3.0f, post.width, post.height}, 0.35f, 4, ColorAlpha(Palette::INK, 0.22f));
    DrawRectangleRounded(post, 0.35f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRounded({post.x + 2.0f, post.y + 2.0f, post.width - 4.0f, 4.0f}, 0.4f, 4, {214, 158, 102, 255});
    DrawRectangleRoundedLinesEx(post, 0.35f, 4, 2.0f, Palette::INK);
    if (fp.isCorner) {
        DrawOutlinedCircle({fp.pos.x, post.y - 1.5f}, 4.2f, Palette::UI_GOLD, 1.5f);
    }
}

// ============================================================================
// 6 HAND-CRAFTED PHYSICAL PLAYGROUND ATTRACTIONS (POLISHED PASS 2)
// ============================================================================

void PlaygroundMapRenderer::DrawRodeoArenaStructure(Vector2 c, float react, float time) const {
    // 1. Back curved wooden split-rail corral fence
    Vector2 backPosts[5] = {
        {c.x - 82.0f, c.y + 10.0f},
        {c.x - 56.0f, c.y - 18.0f},
        {c.x,         c.y - 29.0f},
        {c.x + 56.0f, c.y - 18.0f},
        {c.x + 82.0f, c.y + 10.0f}
    };
    for (int i = 0; i < 4; ++i) {
        Vector2 a = backPosts[i];
        Vector2 b = backPosts[i + 1];
        DrawLineEx({a.x, a.y - 13.0f}, {b.x, b.y - 13.0f}, 5.4f, Palette::INK);
        DrawLineEx({a.x, a.y - 13.0f}, {b.x, b.y - 13.0f}, 3.0f, Palette::WOOD_LIGHT);
        DrawLineEx({a.x, a.y - 6.0f},  {b.x, b.y - 6.0f},  5.4f, Palette::INK);
        DrawLineEx({a.x, a.y - 6.0f},  {b.x, b.y - 6.0f},  3.0f, Palette::WOOD_LIGHT);
    }
    for (const auto& bp : backPosts) {
        Rectangle r{bp.x - 4.0f, bp.y - 20.0f, 8.0f, 22.0f};
        DrawRectangleRounded(r, 0.3f, 4, Palette::WOOD_MID);
        DrawRectangleRoundedLinesEx(r, 0.3f, 4, 1.8f, Palette::INK);
    }

    // Stacked golden hay bales in the west corner
    DrawHayBale({c.x - 62.0f, c.y + 8.0f}, 24.0f, 14.0f);
    DrawHayBale({c.x - 52.0f, c.y - 3.0f}, 20.0f, 12.0f);

    // Cute wooden ranch watering trough with shimmering water on northeast corral side!
    Rectangle trough{c.x + 42.0f, c.y - 10.0f, 26.0f, 13.0f};
    DrawSoftShadow(trough.x + 13.0f, trough.y + 13.0f, 14.0f, 4.5f, 0.22f);
    DrawRectangleRounded(trough, 0.28f, 4, Palette::WOOD_MID);
    DrawRectangleRounded({trough.x + 3.0f, trough.y + 2.5f, trough.width - 6.0f, 5.5f}, 0.35f, 4, {84, 198, 232, 255});
    DrawRectangleRoundedLinesEx(trough, 0.28f, 4, 1.8f, Palette::INK);

    // Waving orange rodeo pennant on east post
    float flagWave = std::sin(time * (4.5f + react * 5.0f)) * 2.5f;
    DrawMiniPennantFlag({c.x + 82.0f, c.y - 8.0f}, 18.0f, Palette::TUPI_PRIMARY, flagWave);

    // 2. Bouncy spring pedestal + charming spotted cartoon rodeo cow!
    float rock = std::sin(time * (3.0f + react * 6.5f)) * (4.0f + react * 7.0f);
    float bounce = std::fabs(std::sin(time * (2.6f + react * 5.0f))) * (2.5f + react * 6.5f);

    DrawSoftShadow(c.x + rock * 0.25f, c.y + 16.0f, 36.0f, 14.0f, 0.24f);
    DrawOutlinedEllipse(c.x, c.y + 14.0f, 18.0f, 8.0f, {132, 86, 48, 255}, 2.0f);
    Vector2 spTop{c.x + rock * 0.45f, c.y - 2.0f - bounce};
    DrawLineEx({c.x, c.y + 12.0f}, spTop, 7.6f, Palette::INK);
    DrawLineEx({c.x, c.y + 12.0f}, spTop, 4.2f, {178, 188, 202, 255});

    // Hand-drawn premium cartoon rodeo cow mounted on the coiled spring!
    CowDrawParams cowParams{};
    cowParams.pos = {c.x - 4.0f + rock * 0.65f, c.y - 12.0f - bounce};
    cowParams.halfWidth = 34.0f;
    cowParams.dir = 1.0f;
    cowParams.sizeClass = CowSizeClass::HubRodeo;
    cowParams.teamPrimary = Palette::TUPI_PRIMARY;
    cowParams.teamAccent = Palette::TUPI_ACCENT;
    cowParams.spotColor = {92, 54, 42, 255};
    cowParams.animPhase = time * (2.6f + react * 4.0f);
    cowParams.elapsedTime = time;
    cowParams.idSeed = 1.0f;
    cowParams.isClashing = false;
    cowParams.isBeingPushed = false;
    cowParams.boosted = false;
    cowParams.weightBadge = 0;
    CowRenderer::DrawPremiumCow(cowParams);

    // 3. Front fence posts + charming miniature ranch entrance gate posts on southeast!
    Vector2 frontPosts[3] = {
        {c.x - 68.0f, c.y + 34.0f},
        {c.x - 36.0f, c.y + 44.0f},
        {c.x + 64.0f, c.y + 36.0f}
    };
    DrawLineEx({frontPosts[0].x, frontPosts[0].y - 9.0f}, {frontPosts[1].x, frontPosts[1].y - 9.0f}, 5.0f, Palette::INK);
    DrawLineEx({frontPosts[0].x, frontPosts[0].y - 9.0f}, {frontPosts[1].x, frontPosts[1].y - 9.0f}, 2.8f, Palette::WOOD_LIGHT);
    for (const auto& fp : frontPosts) {
        Rectangle r{fp.x - 4.2f, fp.y - 16.0f, 8.4f, 18.0f};
        DrawRectangleRounded(r, 0.3f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(r, 0.3f, 4, 1.9f, Palette::INK);
    }
}

void PlaygroundMapRenderer::DrawWantedSaloonStructure(Vector2 c, float react, float time) const {
    Color woodDark  = {124, 68, 34, 255};
    Color woodMid   = {168, 102, 52, 255};
    Color woodLight = {206, 142, 82, 255};
    Color roofRed   = {192, 62, 48, 255};
    Color goldBadge = {252, 202, 58, 255};

    DrawSoftShadow(c.x, c.y + 24.0f, 82.0f, 18.0f, 0.26f);

    // 1. Stepped Wild West Saloon False-Front Facade
    Rectangle upperCrest{c.x - 42.0f, c.y - 66.0f, 84.0f, 36.0f};
    DrawRectangleRounded(upperCrest, 0.14f, 6, woodMid);
    DrawRectangleRounded({upperCrest.x + 5.0f, upperCrest.y + 5.0f, upperCrest.width - 10.0f, 18.0f},
                         0.16f, 4, woodDark);
    DrawRectangleRoundedLinesEx(upperCrest, 0.14f, 6, 2.6f, Palette::INK);

    // Bold saloon sign crest & spinning gold sheriff badge!
    UIHelper::DrawCenteredOutlinedText("SALOON", static_cast<int>(c.x), static_cast<int>(c.y - 59.0f),
                                       13, goldBadge, Palette::INK, 1);
    float starRot = time * (28.0f + react * 95.0f);
    UIHelper::DrawComicStarburst({c.x, c.y - 74.0f}, 6.0f, 12.5f + react * 2.0f, 5, starRot, goldBadge, Palette::INK);

    // 2. Main timber Saloon body with wooden planks
    Rectangle body{c.x - 62.0f, c.y - 36.0f, 124.0f, 60.0f};
    DrawRectangleRounded(body, 0.08f, 6, woodMid);
    DrawRectangleRounded({body.x + 4.0f, body.y + 4.0f, 22.0f, body.height - 8.0f}, 0.08f, 4, woodLight);
    for (int p = -2; p <= 2; ++p) {
        float px = c.x + p * 22.0f;
        DrawLineEx({px, body.y + 4.0f}, {px, body.y + body.height - 4.0f}, 1.4f, ColorAlpha(woodDark, 0.55f));
    }
    DrawRectangleRoundedLinesEx(body, 0.08f, 6, 2.8f, Palette::INK);

    // Striped red-and-cream western porch awning!
    Rectangle awning{c.x - 68.0f, c.y - 38.0f, 136.0f, 13.0f};
    DrawRectangleRounded(awning, 0.30f, 6, roofRed);
    for (int s = 0; s < 7; ++s) {
        if (s % 2 == 1) {
            DrawRectangle(static_cast<int>(awning.x + 8.0f + s * 17.5f), static_cast<int>(awning.y + 1.5f),
                          14, 10, {250, 232, 192, 255});
        }
    }
    DrawRectangleRoundedLinesEx(awning, 0.30f, 6, 2.2f, Palette::INK);

    // 3. Glowing Saloon windows (left & right) + wooden shutters
    auto drawSaloonWindow = [&](float wx) {
        Rectangle win{wx - 13.0f, c.y - 18.0f, 26.0f, 22.0f};
        Color glass = (react > 0.12f) ? Color{255, 224, 108, 255} : Color{242, 186, 86, 255};
        DrawRectangleRounded(win, 0.16f, 4, glass);
        DrawLineEx({wx, win.y + 2.0f}, {wx, win.y + win.height - 2.0f}, 2.0f, woodDark);
        DrawLineEx({win.x + 2.0f, win.y + 11.0f}, {win.x + win.width - 2.0f, win.y + 11.0f}, 2.0f, woodDark);
        DrawRectangleRoundedLinesEx(win, 0.16f, 4, 2.2f, Palette::INK);
    };
    drawSaloonWindow(c.x - 41.0f);
    drawSaloonWindow(c.x + 41.0f);

    // 4. Center Swinging Saloon Double Doors (swing open with warm light on player proximity!)
    Rectangle doorway{c.x - 18.0f, c.y - 12.0f, 36.0f, 36.0f};
    DrawRectangleRounded(doorway, 0.18f, 6, react > 0.08f ? Color{255, 226, 122, 255} : Color{56, 32, 20, 255});
    float swingW = std::max(4.0f, 15.0f * (1.0f - react * 0.65f));
    Rectangle lDoor{doorway.x + 2.0f, doorway.y + 6.0f, swingW, 24.0f};
    Rectangle rDoor{doorway.x + doorway.width - 2.0f - swingW, doorway.y + 6.0f, swingW, 24.0f};
    DrawRectangleRounded(lDoor, 0.22f, 4, woodLight);
    DrawRectangleRoundedLinesEx(lDoor, 0.22f, 4, 2.0f, Palette::INK);
    DrawRectangleRounded(rDoor, 0.22f, 4, woodLight);
    DrawRectangleRoundedLinesEx(rDoor, 0.22f, 4, 2.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(doorway, 0.18f, 6, 2.5f, Palette::INK);

    // 5. Mini parchment WANTED poster tacked on right timber post!
    Rectangle poster{c.x + 19.0f, c.y - 6.0f, 15.0f, 19.0f};
    DrawRectangleRounded(poster, 0.14f, 4, {244, 220, 170, 255});
    DrawRectangleRoundedLinesEx(poster, 0.14f, 4, 1.5f, Palette::INK);
    DrawCircleV({poster.x + 7.5f, poster.y + 9.5f}, 3.6f, {168, 92, 46, 255});
    DrawLineEx({poster.x + 3.0f, poster.y + 15.5f}, {poster.x + 12.0f, poster.y + 15.5f}, 1.6f, {186, 46, 42, 255});

    // 6. Wooden porch steps + flanking mini saguaro cactus & barrel!
    Rectangle porch{c.x - 24.0f, c.y + 23.0f, 48.0f, 10.0f};
    DrawRectangleRounded(porch, 0.25f, 4, woodLight);
    DrawRectangleRoundedLinesEx(porch, 0.25f, 4, 1.9f, Palette::INK);

    // Mini animated Saguaro Cactus on the left
    float cSway = std::sin(time * (2.6f + react * 4.0f)) * 1.4f;
    Vector2 cBase{c.x - 76.0f, c.y + 18.0f};
    Vector2 cTop{cBase.x + cSway, cBase.y - 28.0f};
    DrawLineEx(cBase, cTop, 10.0f, Palette::INK);
    DrawLineEx(cBase, cTop, 6.8f, {82, 168, 92, 255});
    DrawLineEx({cBase.x - 2.0f, cBase.y - 13.0f}, {cBase.x - 10.0f, cBase.y - 18.0f}, 7.5f, Palette::INK);
    DrawLineEx({cBase.x - 2.0f, cBase.y - 13.0f}, {cBase.x - 10.0f, cBase.y - 18.0f}, 4.8f, {98, 186, 104, 255});
    DrawCircleV({cTop.x + 1.0f, cTop.y - 3.0f}, 2.6f, {252, 122, 166, 255});

    // Rustic wooden water barrel on the right
    Rectangle barrel{c.x + 65.0f, c.y + 3.0f, 17.0f, 18.0f};
    DrawRectangleRounded(barrel, 0.35f, 6, woodMid);
    DrawLineEx({barrel.x + 1.0f, barrel.y + 5.0f}, {barrel.x + barrel.width - 1.0f, barrel.y + 5.0f}, 2.0f, {74, 78, 92, 255});
    DrawLineEx({barrel.x + 1.0f, barrel.y + 13.0f}, {barrel.x + barrel.width - 1.0f, barrel.y + 13.0f}, 2.0f, {74, 78, 92, 255});
    DrawRectangleRoundedLinesEx(barrel, 0.35f, 6, 2.0f, Palette::INK);
}

void PlaygroundMapRenderer::DrawHedgeMazeStructure(Vector2 c, float react, float time) const {
    float sway = std::sin(time * (2.2f + react * 3.8f)) * (1.0f + react * 1.3f);

    Color hDeep = {38, 128, 68, 255};
    Color hMid  = {58, 168, 86, 255};
    Color hTop  = {102, 208, 110, 255};

    // Living fluffy scalloped boxwood hedge maze!
    // Outer north, west, and east perimeter hedges
    DrawLivingHedgeStrip({c.x - 82.0f, c.y - 44.0f}, {c.x + 82.0f, c.y - 44.0f}, 19.0f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x - 82.0f, c.y - 42.0f}, {c.x - 82.0f, c.y + 42.0f}, 18.0f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x + 82.0f, c.y - 42.0f}, {c.x + 82.0f, c.y + 42.0f}, 18.0f, hDeep, hMid, hTop, sway);

    // Winding interior maze corridors (clear recognizable labyrinth turns!)
    DrawLivingHedgeStrip({c.x - 52.0f, c.y - 18.0f}, {c.x - 16.0f, c.y - 18.0f}, 14.5f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x + 16.0f, c.y - 18.0f}, {c.x + 52.0f, c.y - 18.0f}, 14.5f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x - 50.0f, c.y - 16.0f}, {c.x - 50.0f, c.y + 18.0f}, 14.5f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x + 50.0f, c.y - 16.0f}, {c.x + 50.0f, c.y + 18.0f}, 14.5f, hDeep, hMid, hTop, sway);

    // Tiny colorful garden flowers tucked directly into the hedge walls!
    auto hedgeBlossom = [&](Vector2 p, Color col) {
        DrawCircleV(p, 3.0f, col);
        DrawCircleV(p, 1.3f, Palette::UI_GOLD);
    };
    hedgeBlossom({c.x - 62.0f, c.y - 46.0f}, {255, 148, 186, 255});
    hedgeBlossom({c.x + 42.0f, c.y - 46.0f}, {255, 228, 92, 255});
    hedgeBlossom({c.x - 82.0f, c.y + 4.0f},  {148, 218, 255, 255});
    hedgeBlossom({c.x + 82.0f, c.y - 2.0f},  {255, 148, 186, 255});

    // Center secret alcove: miniature wooden treasure chest + gleaming floating golden key!
    Rectangle chest{c.x - 14.0f, c.y - 6.0f, 28.0f, 18.0f};
    DrawSoftShadow(c.x, c.y + 13.0f, 16.0f, 5.5f, 0.22f);
    DrawRectangleRounded(chest, 0.25f, 4, {158, 94, 48, 255});
    DrawRectangleRounded({chest.x + 2.0f, chest.y + 2.0f, chest.width - 4.0f, 7.0f}, 0.25f, 4, {188, 118, 62, 255});
    DrawRectangle(static_cast<int>(chest.x + 2.0f), static_cast<int>(chest.y + 8.5f), static_cast<int>(chest.width - 4.0f), 3, Palette::UI_GOLD);
    DrawRectangleRoundedLinesEx(chest, 0.25f, 4, 2.0f, Palette::INK);

    float keyBob = std::sin(time * (3.8f + react * 4.5f)) * (3.0f + react * 3.0f);
    Vector2 k{c.x, c.y - 16.0f + keyBob};
    if (react > 0.08f) {
        UIHelper::DrawComicStarburst(k, 10.0f, 20.0f, 8, time * 55.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.55f * react), BLANK);
    }
    DrawCircleV({k.x - 8.0f, k.y}, 7.0f, Palette::INK);
    DrawLineEx({k.x - 2.0f, k.y}, {k.x + 13.0f, k.y}, 5.6f, Palette::INK);
    DrawCircleV({k.x - 8.0f, k.y}, 4.8f, Palette::UI_GOLD);
    DrawCircleV({k.x - 8.0f, k.y}, 2.0f, {240, 218, 172, 255});
    DrawLineEx({k.x - 2.0f, k.y}, {k.x + 12.0f, k.y}, 3.2f, Palette::UI_GOLD);
    DrawLineEx({k.x + 6.0f, k.y}, {k.x + 6.0f, k.y + 5.5f}, 2.8f, Palette::UI_GOLD);
    DrawLineEx({k.x + 10.5f, k.y}, {k.x + 10.5f, k.y + 4.5f}, 2.8f, Palette::UI_GOLD);

    // Front south living hedges framing the stone-and-ivy archway entrance
    DrawLivingHedgeStrip({c.x - 82.0f, c.y + 44.0f}, {c.x - 32.0f, c.y + 44.0f}, 18.0f, hDeep, hMid, hTop, sway);
    DrawLivingHedgeStrip({c.x + 32.0f, c.y + 44.0f}, {c.x + 82.0f, c.y + 44.0f}, 18.0f, hDeep, hMid, hTop, sway);

    // Carved stone-and-ivy garden archway entrance at south center
    Rectangle arch{c.x - 26.0f, c.y + 18.0f, 52.0f, 36.0f};
    DrawRectangleRounded(arch, 0.44f, 8, {158, 172, 184, 255});
    DrawRectangleRoundedLinesEx(arch, 0.44f, 8, 2.5f, Palette::INK);
    // Stone keystone at arch crown
    Rectangle keyStone{c.x - 5.5f, arch.y - 2.0f, 11.0f, 8.0f};
    DrawRectangleRounded(keyStone, 0.25f, 4, {194, 206, 216, 255});
    DrawRectangleRoundedLinesEx(keyStone, 0.25f, 4, 1.6f, Palette::INK);
    Rectangle portal{c.x - 16.0f, c.y + 28.0f, 32.0f, 26.0f};
    Color portalCol = react > 0.12f ? Color{56, 198, 146, 255} : Color{38, 72, 68, 255};
    DrawRectangleRounded(portal, 0.44f, 6, portalCol);
    DrawRectangleRoundedLinesEx(portal, 0.44f, 6, 2.0f, Palette::INK);

    // Sculpted potted topiary balls flanking the stone archway
    auto drawTopiary = [&](Vector2 tp) {
        DrawRectangleRounded({tp.x - 5.5f, tp.y + 2.0f, 11.0f, 8.0f}, 0.25f, 4, {194, 108, 72, 255});
        DrawRectangleRoundedLinesEx({tp.x - 5.5f, tp.y + 2.0f, 11.0f, 8.0f}, 0.25f, 4, 1.6f, Palette::INK);
        DrawOutlinedCircle({tp.x, tp.y - 4.0f}, 7.2f, hMid, 1.8f);
        DrawCircleV({tp.x - 2.0f, tp.y - 6.0f}, 2.8f, hTop);
    };
    drawTopiary({c.x - 32.0f, c.y + 46.0f});
    drawTopiary({c.x + 32.0f, c.y + 46.0f});
}

void PlaygroundMapRenderer::DrawDuelArenaStructure(Vector2 c, float react, float time) const {
    // 1. Cute mini wooden audience bleachers with tiny colorful cheering plush spectators!
    auto drawMiniBleacher = [&](Vector2 bp, Color specA, Color specB) {
        DrawSoftShadow(bp.x, bp.y + 8.0f, 24.0f, 6.0f, 0.22f);
        Rectangle rTop{bp.x - 20.0f, bp.y - 12.0f, 40.0f, 7.0f};
        Rectangle rBot{bp.x - 22.0f, bp.y - 3.0f,  44.0f, 7.5f};
        DrawRectangleRounded(rTop, 0.3f, 4, Palette::WOOD_LIGHT);
        DrawRectangleRoundedLinesEx(rTop, 0.3f, 4, 1.7f, Palette::INK);
        // Cute tiny bobbing plush audience heads seated on the top bleacher!
        float cheer = std::fabs(std::sin(time * (3.2f + react * 7.0f) + bp.x)) * (2.0f + react * 3.5f);
        DrawOutlinedCircle({bp.x - 9.0f, bp.y - 15.0f - cheer}, 4.5f, specA, 1.5f);
        DrawOutlinedCircle({bp.x + 9.0f, bp.y - 15.0f - cheer * 0.8f}, 4.5f, specB, 1.5f);
        DrawRectangleRounded(rBot, 0.3f, 4, {194, 134, 78, 255});
        DrawRectangleRoundedLinesEx(rBot, 0.3f, 4, 1.7f, Palette::INK);
    };
    drawMiniBleacher({c.x - 54.0f, c.y - 42.0f}, {255, 206, 86, 255}, {126, 212, 252, 255});
    drawMiniBleacher({c.x + 54.0f, c.y - 42.0f}, {255, 148, 188, 255}, {126, 224, 146, 255});

    // 2. Corner posts & colorful dual-tier battle ropes!
    Vector2 posts[4] = {
        {c.x - 68.0f, c.y + 10.0f}, {c.x + 68.0f, c.y + 10.0f},
        {c.x - 52.0f, c.y - 20.0f}, {c.x + 52.0f, c.y - 20.0f}
    };

    DrawLineEx({posts[2].x, posts[2].y - 16.0f}, {posts[3].x, posts[3].y - 16.0f}, 3.4f, Palette::TUPI_ACCENT);
    DrawLineEx({posts[2].x, posts[2].y - 7.0f},  {posts[3].x, posts[3].y - 7.0f},  3.4f, Palette::UI_RED);

    const Color bCols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
    for (int i = 0; i < 6; ++i) {
        float t = (i + 0.5f) / 6.0f;
        float bx = posts[2].x + (posts[3].x - posts[2].x) * t;
        float by = posts[2].y - 16.0f;
        float sw = std::sin(time * 4.5f + i) * 1.6f;
        DrawSafeTriangle({bx - 6.0f, by}, {bx + 6.0f, by}, {bx + sw, by + 10.0f}, bCols[i % 4]);
    }

    DrawLineEx({posts[0].x, posts[0].y - 16.0f}, {posts[2].x, posts[2].y - 16.0f}, 3.2f, Palette::TUPI_ACCENT);
    DrawLineEx({posts[0].x, posts[0].y - 7.0f},  {posts[2].x, posts[2].y - 7.0f},  3.2f, Palette::UI_RED);
    DrawLineEx({posts[1].x, posts[1].y - 16.0f}, {posts[3].x, posts[3].y - 16.0f}, 3.2f, Palette::TUPI_ACCENT);
    DrawLineEx({posts[1].x, posts[1].y - 7.0f},  {posts[3].x, posts[3].y - 7.0f},  3.2f, Palette::UI_RED);

    const Color postPads[4] = {Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY};
    for (int i = 0; i < 4; ++i) {
        Vector2 pt = posts[i];
        Rectangle pRect{pt.x - 5.0f, pt.y - 24.0f, 10.0f, 26.0f};
        DrawRectangleRounded(pRect, 0.38f, 4, postPads[i]);
        DrawRectangleRoundedLinesEx(pRect, 0.38f, 4, 2.0f, Palette::INK);
        DrawOutlinedCircle({pt.x, pt.y - 24.0f}, 5.4f, Palette::UI_GOLD, 1.6f);
    }

    float wave = std::sin(time * (5.2f + react * 5.0f)) * 2.4f;
    DrawMiniPennantFlag({posts[2].x - 16.0f, posts[2].y - 6.0f}, 24.0f, Palette::TUPI_PRIMARY, wave, true);
    DrawMiniPennantFlag({posts[3].x + 16.0f, posts[3].y - 6.0f}, 24.0f, Palette::RARA_PRIMARY, -wave, false);

    // 3. Animated clashing boxing gloves with grounded mat shadows & comic starburst!
    float clash = std::fabs(std::sin(time * (3.5f + react * 7.0f))) * (4.5f + react * 7.5f);
    Vector2 gCenter{c.x, c.y - 10.0f - react * 4.0f};
    DrawSoftShadow(c.x - 16.0f - clash * 0.5f, c.y + 10.0f, 12.0f, 5.0f, 0.20f);
    DrawSoftShadow(c.x + 16.0f + clash * 0.5f, c.y + 10.0f, 12.0f, 5.0f, 0.20f);

    if (react > 0.12f) {
        UIHelper::DrawComicStarburst(gCenter, 13.0f, 25.0f + clash * 0.5f, 9, time * 75.0f,
                                     Palette::UI_GOLD, Palette::INK);
    }
    auto drawGlove = [&](Vector2 gPos, Color col, float dir) {
        DrawOutlinedCircle(gPos, 12.6f, col, 2.5f);
        DrawOutlinedCircle({gPos.x + dir * 4.0f, gPos.y + 7.0f}, 5.2f, col, 1.8f); // Cute boxing glove thumb!
        DrawCircleV({gPos.x - 3.0f, gPos.y - 4.0f}, 3.6f, ColorAlpha(WHITE, 0.55f));
        Rectangle cuff{gPos.x - dir * 15.0f - 4.5f, gPos.y - 4.5f, 9.0f, 13.0f};
        DrawRectangleRounded(cuff, 0.35f, 4, WHITE);
        DrawRectangleRoundedLinesEx(cuff, 0.35f, 4, 2.0f, Palette::INK);
    };
    drawGlove({gCenter.x - 14.0f - clash * 0.6f, gCenter.y}, Palette::TUPI_PRIMARY, 1.0f);
    drawGlove({gCenter.x + 14.0f + clash * 0.6f, gCenter.y}, Palette::RARA_PRIMARY, -1.0f);
}

void PlaygroundMapRenderer::DrawCottageHomeStructure(Vector2 c, float react, float time) const {
    // 1. Cozy white picket fence flanking left & right garden wings
    auto drawFenceWing = [&](float startX, float endX, float y) {
        DrawLineEx({startX, y - 9.0f}, {endX, y - 9.0f}, 3.2f, Palette::INK);
        DrawLineEx({startX, y - 9.0f}, {endX, y - 9.0f}, 1.8f, {252, 246, 234, 255});
        for (float x = startX; x <= endX + 0.5f; x += 11.5f) {
            DrawPicketPost(x, y, 16.0f);
        }
    };
    drawFenceWing(c.x - 94.0f, c.x - 48.0f, c.y + 34.0f);
    drawFenceWing(c.x + 48.0f, c.x + 94.0f, c.y + 34.0f);

    DrawSoftShadow(c.x, c.y + 24.0f, 64.0f, 16.0f, 0.24f);

    // 2. Brick chimney + rising curl smoke puffs
    Rectangle chim{c.x + 28.0f, c.y - 60.0f, 15.0f, 30.0f};
    DrawRectangleRounded(chim, 0.2f, 4, {182, 92, 72, 255});
    DrawLineEx({chim.x + 2, chim.y + 8}, {chim.x + chim.width - 2, chim.y + 8}, 1.4f, {142, 66, 52, 255});
    DrawLineEx({chim.x + 2, chim.y + 16}, {chim.x + chim.width - 2, chim.y + 16}, 1.4f, {142, 66, 52, 255});
    DrawRectangleRoundedLinesEx(chim, 0.2f, 4, 2.2f, Palette::INK);
    for (int p = 0; p < 2; ++p) {
        float puffY = std::fmod(time * 16.0f + p * 12.0f, 24.0f);
        float alpha = 0.55f * (1.0f - puffY / 24.0f);
        DrawCircleV({c.x + 35.5f + std::sin(time * 2.6f + p * 2.0f) * 3.5f, c.y - 65.0f - puffY},
                    4.8f + puffY * 0.14f, ColorAlpha(WHITE, alpha));
    }

    // 3. Warm cream stucco cottage walls with cozy timber beams & stone plinth
    Rectangle walls{c.x - 48.0f, c.y - 24.0f, 96.0f, 48.0f};
    DrawRectangleRounded(walls, 0.12f, 4, {255, 244, 222, 255});
    Rectangle plinth{walls.x + 1.0f, walls.y + walls.height - 8.0f, walls.width - 2.0f, 8.0f};
    DrawRectangleRounded(plinth, 0.25f, 4, {182, 188, 198, 255});
    DrawRectangle(static_cast<int>(walls.x + 2), static_cast<int>(walls.y + 2), 6, static_cast<int>(walls.height - 10), Palette::WOOD_LIGHT);
    DrawRectangle(static_cast<int>(walls.x + walls.width - 8), static_cast<int>(walls.y + 2), 6, static_cast<int>(walls.height - 10), Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(walls, 0.12f, 4, 2.8f, Palette::INK);

    // 4. Arched wooden door opening with warm golden glow on proximity!
    Rectangle door{c.x - 24.0f, c.y - 6.0f, 24.0f, 30.0f};
    DrawRectangleRounded(door, 0.55f, 6, react > 0.12f ? Color{255, 228, 130, 255} : Palette::WOOD_MID);
    if (react < 0.78f) {
        float leafW = door.width * (1.0f - react * 0.78f);
        DrawRectangleRounded({door.x, door.y, leafW, door.height}, 0.48f, 6, Palette::WOOD_LIGHT);
        if (leafW > 11.0f) {
            DrawCircleV({door.x + leafW - 5.0f, door.y + 16.0f}, 2.2f, Palette::UI_GOLD);
        }
    }
    DrawRectangleRoundedLinesEx(door, 0.55f, 6, 2.2f, Palette::INK);

    // 5. Glowing window with mint shutters & blooming window flower box
    Color winGlow = (react > 0.12f) ? Color{255, 236, 136, 255} : Color{144, 220, 255, 255};
    Rectangle win{c.x + 10.0f, c.y - 6.0f, 22.0f, 18.0f};
    DrawRectangleRounded({win.x - 5.5f, win.y, 5.5f, win.height}, 0.25f, 4, Palette::RARA_ACCENT);
    DrawRectangleRoundedLinesEx({win.x - 5.5f, win.y, 5.5f, win.height}, 0.25f, 4, 1.5f, Palette::INK);
    DrawRectangleRounded({win.x + win.width, win.y, 5.5f, win.height}, 0.25f, 4, Palette::RARA_ACCENT);
    DrawRectangleRoundedLinesEx({win.x + win.width, win.y, 5.5f, win.height}, 0.25f, 4, 1.5f, Palette::INK);
    DrawRectangleRounded(win, 0.25f, 4, winGlow);
    DrawLineEx({win.x + win.width * 0.5f, win.y + 1}, {win.x + win.width * 0.5f, win.y + win.height - 1}, 2.0f, WHITE);
    DrawLineEx({win.x + 1, win.y + win.height * 0.5f}, {win.x + win.width - 1, win.y + win.height * 0.5f}, 2.0f, WHITE);
    DrawRectangleRoundedLinesEx(win, 0.25f, 4, 2.0f, Palette::INK);
    Rectangle box{win.x - 3.0f, win.y + win.height - 1.0f, win.width + 6.0f, 7.0f};
    DrawRectangleRounded(box, 0.3f, 4, Palette::WOOD_MID);
    DrawRectangleRoundedLinesEx(box, 0.3f, 4, 1.5f, Palette::INK);
    DrawCircleV({box.x + 6.0f, box.y - 1.0f}, 3.2f, Palette::RARA_PRIMARY);
    DrawCircleV({box.x + 14.0f, box.y - 1.5f}, 3.2f, Palette::UI_GOLD);
    DrawCircleV({box.x + 22.0f, box.y - 1.0f}, 3.2f, WHITE);

    // 6. Pitched rosy-coral storybook roof with scalloped shingle detail & golden gable emblem
    Vector2 rTop{c.x, c.y - 62.0f};
    Vector2 rL{c.x - 62.0f, c.y - 18.0f};
    Vector2 rR{c.x + 62.0f, c.y - 18.0f};
    DrawLineEx(rTop, rL, 6.0f, Palette::INK);
    DrawLineEx(rTop, rR, 6.0f, Palette::INK);
    DrawLineEx(rL, rR, 6.0f, Palette::INK);
    DrawSafeTriangle(rTop, rL, rR, {242, 92, 134, 255});
    DrawSafeTriangle(rTop, {rL.x + 8.0f, rL.y - 2.0f}, {c.x - 4.0f, rL.y - 2.0f}, {252, 128, 164, 255});
    // Subtle shingled roof trim lines
    DrawLineEx({c.x - 38.0f, c.y - 32.0f}, {c.x + 38.0f, c.y - 32.0f}, 1.6f, ColorAlpha({186, 56, 94, 255}, 0.45f));
    DrawLineEx({c.x - 50.0f, c.y - 23.0f}, {c.x + 50.0f, c.y - 23.0f}, 1.6f, ColorAlpha({186, 56, 94, 255}, 0.45f));
    DrawOutlinedCircle({c.x, c.y - 35.0f}, 7.2f, Palette::UI_GOLD, 1.8f);
    DrawCircleV({c.x, c.y - 35.0f}, 3.2f, WHITE);

    // 7. Outdoor wooden costume stand (left yard) & red-flag mailbox (right yard)
    Vector2 rack{c.x - 68.0f, c.y + 18.0f};
    DrawLineEx({rack.x, rack.y}, {rack.x, rack.y - 26.0f}, 3.2f, Palette::WOOD_DARK);
    DrawLineEx({rack.x - 10.0f, rack.y - 23.0f}, {rack.x + 10.0f, rack.y - 23.0f}, 3.0f, Palette::WOOD_DARK);
    DrawOutlinedCircle({rack.x, rack.y - 14.0f}, 6.5f, Palette::TUPI_ACCENT, 1.6f);
    DrawOutlinedCircle({rack.x + 8.0f, rack.y - 25.0f}, 4.5f, Palette::UI_GOLD, 1.4f);

    Vector2 mb{c.x + 68.0f, c.y + 20.0f};
    DrawLineEx({mb.x, mb.y}, {mb.x, mb.y - 18.0f}, 3.2f, Palette::WOOD_DARK);
    Rectangle boxM{mb.x - 8.5f, mb.y - 24.0f, 17.0f, 11.0f};
    DrawRectangleRounded(boxM, 0.45f, 4, {72, 166, 240, 255});
    DrawRectangleRoundedLinesEx(boxM, 0.45f, 4, 1.8f, Palette::INK);
    DrawLineEx({boxM.x + 12.0f, boxM.y + 6.0f}, {boxM.x + 12.0f, boxM.y - 3.0f}, 2.0f, Palette::UI_RED);
    DrawCircleV({boxM.x + 14.0f, boxM.y - 2.5f}, 2.4f, Palette::UI_RED);
}

void PlaygroundMapRenderer::DrawFootballFieldStructure(Vector2 c, float react, float time) const {
    Rectangle pitch{c.x - 83.0f, c.y - 39.0f, 166.0f, 84.0f};

    // 1. Sideline mini wooden players' bench & miniature flip-scoreboard on north touchline
    Rectangle bench{c.x - 46.0f, pitch.y - 18.0f, 38.0f, 8.0f};
    DrawRectangleRounded({bench.x + 1.5f, bench.y + 2.5f, bench.width, bench.height}, 0.35f, 4, ColorAlpha(Palette::INK, 0.20f));
    DrawRectangleRounded(bench, 0.35f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(bench, 0.35f, 4, 1.6f, Palette::INK);

    Rectangle sb{c.x + 12.0f, pitch.y - 26.0f, 34.0f, 17.0f};
    DrawLineEx({sb.x + 8, sb.y + sb.height}, {sb.x + 8, pitch.y - 2}, 2.4f, Palette::WOOD_DARK);
    DrawLineEx({sb.x + sb.width - 8, sb.y + sb.height}, {sb.x + sb.width - 8, pitch.y - 2}, 2.4f, Palette::WOOD_DARK);
    DrawRectangleRounded(sb, 0.25f, 4, {34, 44, 62, 255});
    DrawRectangleRoundedLinesEx(sb, 0.25f, 4, 1.8f, Palette::INK);
    DrawRectangleRounded({sb.x + 4, sb.y + 4, 11, 9}, 0.2f, 4, Palette::TUPI_PRIMARY);
    DrawRectangleRounded({sb.x + 19, sb.y + 4, 11, 9}, 0.2f, 4, Palette::RARA_PRIMARY);

    // Mini spare ball rack beside bench
    DrawOutlinedCircle({c.x - 58.0f, pitch.y - 11.0f}, 4.5f, WHITE, 1.4f);
    DrawCircleV({c.x - 58.0f, pitch.y - 11.0f}, 1.8f, {44, 48, 60, 255});
    DrawOutlinedCircle({c.x - 68.0f, pitch.y - 11.0f}, 4.5f, WHITE, 1.4f);
    DrawCircleV({c.x - 68.0f, pitch.y - 11.0f}, 1.8f, {44, 48, 60, 255});

    // 2. Left & right 3D netted goals!
    auto drawGoal = [&](Rectangle g, bool leftSide) {
        DrawRectangleRounded(g, 0.22f, 4, ColorAlpha(WHITE, 0.42f));
        for (float y = g.y + 6.0f; y < g.y + g.height - 3.0f; y += 6.5f) {
            DrawLineEx({g.x + 1.5f, y}, {g.x + g.width - 1.5f, y}, 1.0f, ColorAlpha(WHITE, 0.72f));
        }
        for (float x = g.x + 5.0f; x < g.x + g.width - 2.0f; x += 5.0f) {
            DrawLineEx({x, g.y + 1.5f}, {x, g.y + g.height - 1.5f}, 1.0f, ColorAlpha(WHITE, 0.72f));
        }
        DrawRectangleRoundedLinesEx(g, 0.22f, 4, 2.4f, Palette::INK);
        float postX = leftSide ? (g.x + g.width) : g.x;
        DrawLineEx({postX, g.y}, {postX, g.y + g.height}, 3.2f, WHITE);
    };
    drawGoal({pitch.x - 13.0f, pitch.y + 22.0f, 15.0f, 40.0f}, true);
    drawGoal({pitch.x + pitch.width - 2.0f, pitch.y + 22.0f, 15.0f, 40.0f}, false);

    // 3. Four waving corner flags
    float wave = std::sin(time * (5.0f + react * 6.0f)) * 2.4f;
    DrawMiniPennantFlag({pitch.x + 4.0f, pitch.y + 4.0f}, 16.0f, Palette::TUPI_PRIMARY, wave);
    DrawMiniPennantFlag({pitch.x + pitch.width - 4.0f, pitch.y + 4.0f}, 16.0f, Palette::RARA_PRIMARY, -wave, true);
    DrawMiniPennantFlag({pitch.x + 4.0f, pitch.y + pitch.height - 4.0f}, 14.0f, Palette::TUPI_PRIMARY, wave * 0.8f);
    DrawMiniPennantFlag({pitch.x + pitch.width - 4.0f, pitch.y + pitch.height - 4.0f}, 14.0f, Palette::RARA_PRIMARY, -wave * 0.8f, true);

    // 4. Bouncing spinning cartoon soccer ball with classic pentagon patches!
    float bounce = std::fabs(std::sin(time * (3.6f + react * 6.0f))) * (9.0f + react * 14.0f);
    float spin = time * (48.0f + react * 140.0f);
    float midY = pitch.y + pitch.height * 0.5f;
    Vector2 ball{c.x, midY - bounce};
    DrawSoftShadow(c.x, midY + 9.0f, 12.0f * (1.0f - bounce * 0.014f), 4.8f, 0.28f);
    DrawOutlinedCircle(ball, 12.6f, WHITE, 2.4f);
    Color patchCol = {44, 48, 60, 255};
    DrawPoly(ball, 5, 4.8f, spin, patchCol);
    for (int i = 0; i < 5; ++i) {
        float a = (spin + i * 72.0f) * DEG2RAD;
        Vector2 p{ball.x + std::cos(a) * 9.8f, ball.y + std::sin(a) * 9.8f};
        DrawCircleV(p, 2.5f, patchCol);
    }
    DrawCircleV({ball.x - 4.0f, ball.y - 4.5f}, 2.6f, ColorAlpha(WHITE, 0.65f));
}

void PlaygroundMapRenderer::DrawZombieGardenStructure(Vector2 c, float react, float time) const {
    float bounce = std::sin(time * (4.0f + react * 5.0f));
    float sway = std::sin(time * (2.8f + react * 3.5f)) * (2.2f + react * 2.4f);

    // 1. Charming low white picket garden fence along the back rim of the planter
    float fenceY = c.y - 34.0f;
    DrawLineEx({c.x - 68.0f, fenceY - 7.0f}, {c.x + 68.0f, fenceY - 7.0f}, 4.5f, Palette::INK);
    DrawLineEx({c.x - 68.0f, fenceY - 7.0f}, {c.x + 68.0f, fenceY - 7.0f}, 2.2f, {252, 246, 234, 255});
    for (int i = 0; i < 8; ++i) {
        float px = c.x - 63.0f + i * 18.0f;
        DrawPicketPost(px, fenceY + 2.0f, 16.0f);
    }

    // 2. Mini red backyard lawnmower parked on the left side of the garden
    Vector2 mw{c.x - 58.0f, c.y + 14.0f};
    DrawSoftShadow(mw.x, mw.y + 7.0f, 11.0f, 4.5f, 0.25f);
    DrawLineEx({mw.x - 7.0f, mw.y - 1.0f}, {mw.x - 14.0f, mw.y - 12.0f}, 2.4f, Palette::INK);
    DrawRectangleRounded({mw.x - 9.0f, mw.y - 6.0f, 18.0f, 10.0f}, 0.35f, 4, {236, 68, 72, 255});
    DrawRectangleRoundedLinesEx({mw.x - 9.0f, mw.y - 6.0f, 18.0f, 10.0f}, 0.35f, 4, 1.8f, Palette::INK);
    DrawOutlinedCircle({mw.x - 5.0f, mw.y + 4.0f}, 3.6f, {58, 64, 76, 255}, 1.3f);
    DrawOutlinedCircle({mw.x + 5.0f, mw.y + 4.0f}, 3.6f, {58, 64, 76, 255}, 1.3f);

    // 3. Smiling Sunflower (top-left garden tile) with warm sun glow on proximity!
    Vector2 sf{c.x - 40.0f, c.y - 12.0f};
    if (react > 0.05f) {
        DrawCircleGradient(static_cast<int>(sf.x), static_cast<int>(sf.y - 8.0f), 22.0f + react * 8.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.36f * react), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }
    DrawLineEx({sf.x, sf.y + 8.0f}, {sf.x + sway * 0.4f, sf.y - 8.0f}, 3.6f, {64, 168, 56, 255});
    Vector2 sfHead{sf.x + sway * 0.6f, sf.y - 10.0f - std::fabs(bounce) * (1.2f + react * 2.5f)};
    for (int p = 0; p < 8; ++p) {
        float ang = (p * 45.0f + time * 18.0f) * DEG2RAD;
        Vector2 pt{sfHead.x + std::cos(ang) * 9.5f, sfHead.y + std::sin(ang) * 9.5f};
        DrawOutlinedCircle(pt, 4.2f, Palette::UI_GOLD, 1.3f);
    }
    DrawOutlinedCircle(sfHead, 7.6f, {146, 86, 40, 255}, 1.6f);
    DrawCircleV({sfHead.x - 2.6f, sfHead.y - 1.5f}, 1.5f, Palette::INK);
    DrawCircleV({sfHead.x + 2.6f, sfHead.y - 1.5f}, 1.5f, Palette::INK);
    DrawLineEx({sfHead.x - 2.5f, sfHead.y + 2.5f}, {sfHead.x + 2.5f, sfHead.y + 2.5f}, 1.5f, {255, 224, 130, 255});

    // 4. Lively Peashooter (bottom-left-mid tile) aiming right & shooting a mini pea!
    Vector2 ps{c.x - 16.0f, c.y + 12.0f};
    float shootPulse = 0.5f + 0.5f * std::sin(time * (5.2f + react * 4.0f));
    DrawSoftShadow(ps.x, ps.y + 8.0f, 11.0f, 4.5f, 0.22f);
    DrawOutlinedEllipse(ps.x - 5.0f, ps.y + 5.0f, 7.5f, 3.8f, {68, 184, 62, 255}, 1.4f);
    DrawOutlinedEllipse(ps.x + 5.0f, ps.y + 5.0f, 7.5f, 3.8f, {68, 184, 62, 255}, 1.4f);
    DrawLineEx({ps.x, ps.y + 5.0f}, {ps.x + sway * 0.4f, ps.y - 10.0f}, 4.2f, {62, 174, 54, 255});
    Vector2 psHead{ps.x + sway * 0.5f - shootPulse * 1.6f, ps.y - 12.0f};
    DrawOutlinedCircle(psHead, 9.2f, {124, 224, 72, 255}, 2.0f);
    // Peashooter snout
    Rectangle snout{psHead.x + 6.0f, psHead.y - 4.2f, 9.0f + shootPulse * 2.0f, 8.4f};
    DrawRectangleRounded(snout, 0.4f, 4, {104, 206, 58, 255});
    DrawRectangleRoundedLinesEx(snout, 0.4f, 4, 1.8f, Palette::INK);
    DrawCircleV({snout.x + snout.width - 1.5f, psHead.y}, 3.0f, {36, 92, 34, 255});
    DrawCircleV({psHead.x + 2.0f, psHead.y - 3.2f}, 2.2f, Palette::INK);
    DrawCircleV({psHead.x + 2.6f, psHead.y - 3.8f}, 0.8f, WHITE);

    // Flying cartoon mini pea zipping toward the zombie!
    float peaT = std::fmod(time * (0.95f + react * 1.2f), 1.0f);
    Vector2 peaPos{psHead.x + 17.0f + peaT * 38.0f, psHead.y - std::sin(peaT * PI) * 2.5f};
    DrawOutlinedCircle(peaPos, 4.0f, {146, 246, 86, 255}, 1.4f);
    DrawCircleV({peaPos.x - 1.2f, peaPos.y - 1.2f}, 1.3f, WHITE);

    // 5. Sturdy Wall-Nut (center-right tile)
    Vector2 wn{c.x + 16.0f, c.y - 4.0f};
    DrawSoftShadow(wn.x, wn.y + 10.0f, 11.0f, 4.6f, 0.24f);
    DrawOutlinedEllipse(wn.x, wn.y - 2.0f, 10.5f, 12.8f, {196, 138, 76, 255}, 2.0f);
    DrawEllipse(static_cast<int>(wn.x - 3.0f), static_cast<int>(wn.y - 6.0f), 4.0f, 5.2f, {224, 170, 106, 255});
    DrawCircleV({wn.x - 3.5f, wn.y - 4.0f}, 2.3f, WHITE);
    DrawCircleV({wn.x + 3.5f, wn.y - 4.0f}, 2.3f, WHITE);
    DrawCircleV({wn.x - 3.0f, wn.y - 4.0f}, 1.2f, Palette::INK);
    DrawCircleV({wn.x + 4.0f, wn.y - 4.0f}, 1.2f, Palette::INK);
    DrawLineEx({wn.x - 3.0f, wn.y + 2.5f}, {wn.x + 3.0f, wn.y + 2.5f}, 1.6f, Palette::INK);

    // 6. Comical Mini Conehead Zombie wobbling at the right edge of the garden!
    float zWobble = std::sin(time * (4.2f + react * 5.0f));
    Vector2 zm{c.x + 50.0f + zWobble * (2.0f + react * 3.0f), c.y + 6.0f - std::fabs(zWobble) * (2.0f + react * 3.5f)};
    DrawSoftShadow(zm.x, zm.y + 15.0f, 11.5f, 4.8f, 0.26f);
    // Tattered cartoon coat body
    Rectangle coat{zm.x - 7.5f, zm.y - 6.0f, 15.0f, 18.0f};
    DrawRectangleRounded(coat, 0.35f, 4, {96, 82, 74, 255});
    DrawRectangleRoundedLinesEx(coat, 0.35f, 4, 1.8f, Palette::INK);
    // Outstretched silly zombie arms reaching left
    DrawLineEx({zm.x - 4.0f, zm.y - 2.0f}, {zm.x - 16.0f, zm.y - 4.0f + zWobble * 2.0f}, 4.8f, Palette::INK);
    DrawLineEx({zm.x - 4.0f, zm.y - 2.0f}, {zm.x - 15.5f, zm.y - 4.0f + zWobble * 2.0f}, 2.6f, {144, 184, 118, 255});
    // Goofy green cartoon head
    Vector2 zHead{zm.x, zm.y - 14.0f};
    DrawOutlinedCircle(zHead, 9.2f, {146, 188, 118, 255}, 2.0f);
    // Big goofy unequal cartoon eyes!
    DrawOutlinedCircle({zHead.x - 4.2f, zHead.y - 1.5f}, 3.2f, {254, 250, 214, 255}, 1.1f);
    DrawOutlinedCircle({zHead.x + 2.0f, zHead.y - 2.2f}, 2.4f, {254, 250, 214, 255}, 1.1f);
    DrawCircleV({zHead.x - 4.8f, zHead.y - 1.4f}, 1.3f, Palette::INK);
    DrawCircleV({zHead.x + 1.5f, zHead.y - 2.0f}, 1.1f, Palette::INK);
    // Bright orange traffic cone hat!
    Vector2 coneTip{zHead.x + 1.5f, zHead.y - 22.0f};
    Vector2 coneL{zHead.x - 8.5f, zHead.y - 6.0f};
    Vector2 coneR{zHead.x + 9.5f, zHead.y - 6.0f};
    DrawLineEx(coneTip, coneL, 4.4f, Palette::INK);
    DrawLineEx(coneTip, coneR, 4.4f, Palette::INK);
    DrawLineEx(coneL, coneR, 4.6f, Palette::INK);
    DrawSafeTriangle(coneTip, coneL, coneR, {248, 128, 36, 255});
    DrawLineEx({zHead.x - 4.5f, zHead.y - 12.0f}, {zHead.x + 5.5f, zHead.y - 12.0f}, 2.2f, WHITE);
}

void PlaygroundMapRenderer::DrawSportsHallStructure(Vector2 c, float react, float time) const {
    // Hand-drawn storybook Wii Sports-style Olympic Dome Sports Hall ("GEDUNG OLAHRAGA")!
    float wave = std::sin(time * (4.6f + react * 4.5f)) * (2.2f + react * 2.4f);
    float pulse = 0.5f + 0.5f * std::sin(time * 5.2f);

    // 1. Wide sunlit building shadow
    DrawSoftShadow(c.x + 3.0f, c.y + 24.0f, 76.0f, 24.0f, 0.26f);

    // 2. Curved Stadium Dome Roof (crisp glossy white + bright Olympic sky-blue ribs!)
    Vector2 domeCenter{c.x, c.y - 18.0f};
    DrawOutlinedEllipse(domeCenter.x, domeCenter.y, 64.0f, 42.0f, {246, 250, 255, 255}, 2.8f);
    // Sky-blue arched skylight ribs
    DrawEllipse(static_cast<int>(domeCenter.x), static_cast<int>(domeCenter.y - 4.0f), 46.0f, 34.0f, {58, 168, 244, 255});
    DrawEllipse(static_cast<int>(domeCenter.x), static_cast<int>(domeCenter.y - 4.0f), 26.0f, 35.0f, {246, 250, 255, 255});
    DrawEllipse(static_cast<int>(domeCenter.x), static_cast<int>(domeCenter.y - 4.0f), 11.0f, 36.0f, {86, 192, 255, 255});
    // Sunlit glossy highlight arc on upper-left dome
    DrawEllipse(static_cast<int>(domeCenter.x - 24.0f), static_cast<int>(domeCenter.y - 22.0f), 16.0f, 8.5f, ColorAlpha(WHITE, 0.65f));
    DrawEllipseLines(static_cast<int>(domeCenter.x), static_cast<int>(domeCenter.y), 64.0f, 42.0f, Palette::INK);

    // 3. Lower Stadium Facade Wall with crisp blue/gold sporty stripe band
    Rectangle wall{c.x - 66.0f, c.y - 20.0f, 132.0f, 44.0f};
    DrawRectangleRounded(wall, 0.16f, 6, {248, 248, 252, 255});
    DrawRectangle(static_cast<int>(wall.x + 2.0f), static_cast<int>(wall.y + 2.0f),
                  static_cast<int>(wall.width - 4.0f), 9, {44, 146, 232, 255});
    DrawRectangle(static_cast<int>(wall.x + 2.0f), static_cast<int>(wall.y + 11.0f),
                  static_cast<int>(wall.width - 4.0f), 4, Palette::UI_GOLD);
    DrawRectangleRoundedLinesEx(wall, 0.16f, 6, 2.6f, Palette::INK);

    // Side panoramic stadium windows with cheerful warm indoor glow
    for (int side = -1; side <= 1; side += 2) {
        float wx = c.x + side * 44.0f - 14.0f;
        Rectangle win{wx, c.y - 3.0f, 28.0f, 20.0f};
        Color glass = (react > 0.1f) ? Color{255, 238, 152, 255} : Color{134, 214, 252, 255};
        DrawRectangleRounded(win, 0.25f, 4, glass);
        DrawLineEx({win.x + 4.0f, win.y + 14.0f}, {win.x + 12.0f, win.y + 4.0f}, 2.2f, ColorAlpha(WHITE, 0.65f));
        DrawRectangleRoundedLinesEx(win, 0.25f, 4, 2.0f, Palette::INK);
    }

    // 4. Center Sliding Glass Entrance Doors (glide open smoothly when Tupi/Rara approach!)
    Rectangle doorFrame{c.x - 21.0f, c.y - 6.0f, 42.0f, 30.0f};
    DrawRectangleRounded(doorFrame, 0.14f, 4, {254, 234, 156, 255}); // Warm inviting interior lobby!
    float slide = react * 14.0f;
    Rectangle lDoor{doorFrame.x + 2.0f, doorFrame.y + 2.0f, std::max(4.0f, 18.0f - slide), 26.0f};
    Rectangle rDoor{doorFrame.x + doorFrame.width - 2.0f - std::max(4.0f, 18.0f - slide),
                    doorFrame.y + 2.0f, std::max(4.0f, 18.0f - slide), 26.0f};
    DrawRectangleRec(lDoor, {108, 206, 250, 230});
    DrawRectangleRec(rDoor, {108, 206, 250, 230});
    DrawRectangleLinesEx(lDoor, 1.6f, Palette::INK);
    DrawRectangleLinesEx(rDoor, 1.6f, Palette::INK);
    DrawRectangleRoundedLinesEx(doorFrame, 0.14f, 4, 2.4f, Palette::INK);

    // 5. Roof Crest: Olympic Target + Mini Tennis & Bowling Trio Badge + Fluttering Flags!
    Vector2 crest{c.x, c.y - 54.0f - react * 2.5f};
    if (react > 0.05f) {
        DrawCircleGradient(static_cast<int>(crest.x), static_cast<int>(crest.y), 26.0f + pulse * 6.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.40f * react), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }
    // Mini Archery Target emblem centered above entrance arch
    DrawOutlinedCircle(crest, 13.0f, WHITE, 2.2f);
    DrawCircleV(crest, 9.5f, {58, 168, 244, 255});
    DrawCircleV(crest, 6.2f, {242, 74, 82, 255});
    DrawCircleV(crest, 3.0f, Palette::UI_GOLD);

    // Flanking Olympic-style pennant flags fluttering on the dome eaves
    DrawMiniPennantFlag({c.x - 52.0f, c.y - 24.0f}, 24.0f, {246, 82, 92, 255}, wave, true);
    DrawMiniPennantFlag({c.x + 52.0f, c.y - 24.0f}, 24.0f, {74, 208, 126, 255}, -wave, false);

    // 6. Animated Bouncing Bright-Yellow Tennis Ball + Mini Bowling Pin prop right by the entrance!
    float ballBounce = std::fabs(std::sin(time * (4.2f + react * 4.5f))) * (9.0f + react * 10.0f);
    Vector2 ballBase{c.x + 36.0f, c.y + 24.0f};
    DrawSoftShadow(ballBase.x, ballBase.y + 2.0f, 6.5f - ballBounce * 0.14f, 2.8f, 0.26f);
    Vector2 ballPos{ballBase.x, ballBase.y - 4.0f - ballBounce};
    DrawOutlinedCircle(ballPos, 5.8f, {218, 248, 66, 255}, 1.7f);
    DrawCircleLinesV({ballPos.x - 2.0f, ballPos.y}, 3.6f, WHITE);

    // Cute mini white bowling pin with red neck stripes on the left side of entrance
    Vector2 pinBase{c.x - 38.0f, c.y + 23.0f};
    DrawSoftShadow(pinBase.x, pinBase.y + 2.0f, 6.0f, 2.6f, 0.24f);
    DrawOutlinedEllipse(pinBase.x, pinBase.y - 4.0f, 5.0f, 7.2f, WHITE, 1.7f);
    DrawOutlinedCircle({pinBase.x, pinBase.y - 12.5f}, 3.2f, WHITE, 1.5f);
    DrawLineEx({pinBase.x - 3.2f, pinBase.y - 9.0f}, {pinBase.x + 3.2f, pinBase.y - 9.0f}, 2.0f, {236, 56, 66, 255});
}

void PlaygroundMapRenderer::DrawLegoTempleStructure(Vector2 c, float react, float time) const {
    float pulse = 0.5f + 0.5f * std::sin(time * (3.6f + react * 5.0f));

    // Helper: hand-drawn glossy cartoon LEGO brick with top studs & crisp ink outline!
    auto drawCartoonBrick = [](Rectangle r, Color fill, int studs) {
        DrawRectangleRounded({r.x + 2.0f, r.y + 3.0f, r.width, r.height}, 0.20f, 4, ColorAlpha(Palette::INK, 0.20f));
        // Embossed top LEGO studs
        if (studs > 0) {
            float step = r.width / static_cast<float>(studs);
            float sw = std::min(10.0f, step * 0.56f);
            for (int i = 0; i < studs; ++i) {
                float sx = r.x + step * (static_cast<float>(i) + 0.5f) - sw * 0.5f;
                Rectangle st{sx, r.y - 4.5f, sw, 6.0f};
                DrawRectangleRounded(st, 0.35f, 4, ColorBrightness(fill, 0.14f));
                DrawRectangleRoundedLinesEx(st, 0.35f, 4, 1.6f, Palette::INK);
            }
        }
        DrawRectangleRounded(r, 0.20f, 4, fill);
        // Glossy top plastic highlight bevel
        DrawRectangleRounded({r.x + 3.0f, r.y + 2.5f, r.width - 6.0f, r.height * 0.32f},
                             0.30f, 4, ColorAlpha(WHITE, 0.28f));
        DrawRectangleRoundedLinesEx(r, 0.20f, 4, 2.2f, Palette::INK);
    };

    DrawSoftShadow(c.x, c.y + 18.0f, 74.0f, 16.0f, 0.26f);

    // 1. Glowing Golden Expedition Portal inside the LEGO Temple Archway!
    Rectangle portal{c.x - 24.0f, c.y - 26.0f, 48.0f, 44.0f};
    Color portalOuter = react > 0.1f ? Color{255, 206, 72, 255} : Color{76, 52, 46, 255};
    Color portalInner = react > 0.1f ? Color{255, 248, 178, 255} : Color{226, 154, 48, 255};
    DrawRectangleRounded(portal, 0.38f, 6, portalOuter);
    DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y - 4.0f), 26.0f + pulse * (4.0f + react * 8.0f),
                       ColorAlpha(portalInner, 0.55f + react * 0.35f), ColorAlpha(portalOuter, 0.0f));
    // Subtle golden portal swirl rings
    DrawCircleLinesV({c.x, c.y - 4.0f}, 11.0f + pulse * 3.0f, ColorAlpha(WHITE, 0.50f + react * 0.35f));
    DrawRectangleRoundedLinesEx(portal, 0.38f, 6, 2.4f, Palette::INK);

    // 2. Twin Stacked Colorful LEGO Brick Temple Pillars (Left & Right)
    Color sandLight = {236, 198, 124, 255};
    Color sandDark  = {206, 162, 92, 255};
    Color legoRed   = {232, 66, 62, 255};
    Color legoBlue  = {54, 148, 238, 255};
    Color legoYel   = {252, 204, 44, 255};
    Color legoGreen = {72, 192, 86, 255};

    // Left pillar bricks (bottom -> top)
    drawCartoonBrick({c.x - 56.0f, c.y + 4.0f,  32.0f, 15.0f}, sandDark,  2);
    drawCartoonBrick({c.x - 54.0f, c.y - 11.0f, 30.0f, 15.0f}, legoRed,   2);
    drawCartoonBrick({c.x - 54.0f, c.y - 26.0f, 30.0f, 15.0f}, sandLight, 2);

    // Right pillar bricks (bottom -> top)
    drawCartoonBrick({c.x + 24.0f, c.y + 4.0f,  32.0f, 15.0f}, sandDark,  2);
    drawCartoonBrick({c.x + 24.0f, c.y - 11.0f, 30.0f, 15.0f}, legoBlue,  2);
    drawCartoonBrick({c.x + 24.0f, c.y - 26.0f, 30.0f, 15.0f}, sandLight, 2);

    // 3. Stepped Mayan/Indiana-Jones LEGO Lintel & Pediment Archway Roof!
    drawCartoonBrick({c.x - 62.0f, c.y - 41.0f, 124.0f, 15.0f}, sandLight, 6);
    drawCartoonBrick({c.x - 46.0f, c.y - 55.0f, 92.0f,  14.0f}, legoYel,   4);
    drawCartoonBrick({c.x - 28.0f, c.y - 68.0f, 56.0f,  13.0f}, legoGreen, 3);

    // Little decorative jungle vines draped over archway corner
    DrawLineEx({c.x - 58.0f, c.y - 34.0f}, {c.x - 46.0f, c.y - 18.0f}, 3.4f, {58, 168, 72, 255});
    DrawOutlinedCircle({c.x - 48.0f, c.y - 24.0f}, 4.0f, {92, 206, 86, 255}, 1.3f);
    DrawOutlinedCircle({c.x + 48.0f, c.y - 32.0f}, 4.2f, {92, 206, 86, 255}, 1.3f);

    // 4. Gleaming Golden LEGO Idol Crest perched on top of the temple!
    float idolBob = std::sin(time * (3.2f + react * 5.0f)) * (1.8f + react * 3.0f);
    Vector2 idol{c.x, c.y - 78.0f - idolBob};
    if (react > 0.08f) {
        DrawCircleGradient(static_cast<int>(idol.x), static_cast<int>(idol.y), 24.0f + pulse * 6.0f,
                           ColorAlpha(Palette::UI_GOLD, 0.45f * react), ColorAlpha(Palette::UI_GOLD, 0.0f));
    }
    Rectangle idolHead{idol.x - 10.0f, idol.y - 11.0f, 20.0f, 18.0f};
    DrawRectangleRounded(idolHead, 0.35f, 4, Palette::UI_GOLD);
    DrawRectangleRoundedLinesEx(idolHead, 0.35f, 4, 2.0f, Palette::INK);
    DrawCircleV({idol.x - 4.0f, idol.y - 3.0f}, 2.1f, {68, 38, 18, 255});
    DrawCircleV({idol.x + 4.0f, idol.y - 3.0f}, 2.1f, {68, 38, 18, 255});
    // Mini LEGO top stud on idol crown
    Rectangle crownStud{idol.x - 4.5f, idol.y - 15.0f, 9.0f, 4.5f};
    DrawRectangleRounded(crownStud, 0.35f, 4, {255, 232, 118, 255});
    DrawRectangleRoundedLinesEx(crownStud, 0.35f, 4, 1.5f, Palette::INK);

    // 5. Flanking Adventurer Torches with animated cartoon flames!
    for (int side = -1; side <= 1; side += 2) {
        float tx = c.x + static_cast<float>(side) * 63.0f;
        float ty = c.y + 18.0f;
        DrawSoftShadow(tx, ty + 2.0f, 7.0f, 3.0f, 0.22f);
        DrawLineEx({tx, ty}, {tx, ty - 24.0f}, 5.4f, Palette::INK);
        DrawLineEx({tx, ty}, {tx, ty - 24.0f}, 3.0f, Palette::WOOD_MID);
        float flick = std::sin(time * 12.0f + static_cast<float>(side) * 2.1f) * 2.0f;
        Vector2 flame{tx + flick * 0.3f, ty - 29.0f};
        DrawCircleV(flame, 11.0f + pulse * 3.0f, ColorAlpha({255, 168, 48, 255}, 0.26f + react * 0.16f));
        DrawOutlinedCircle(flame, 5.2f, {255, 118, 38, 255}, 1.5f);
        DrawCircleV({flame.x, flame.y + 1.0f}, 3.0f, {255, 236, 112, 255});
    }

    // 6. Bouncing Loose LEGO Brick Pile in courtyard (hops excitedly when approached!)
    float brickHop = std::fabs(std::sin(time * (4.5f + react * 6.5f))) * (2.0f + react * 9.0f);
    drawCartoonBrick({c.x - 44.0f, c.y + 22.0f - brickHop * 0.6f, 18.0f, 9.0f}, legoRed, 2);
    drawCartoonBrick({c.x + 28.0f, c.y + 22.0f - brickHop,        18.0f, 9.0f}, legoBlue, 2);
}

void PlaygroundMapRenderer::DrawAttractionStructure(const AttractionRenderInfo& attr, float time) const {
    switch (attr.targetScene) {
        case SceneType::AduSapi:            DrawRodeoArenaStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::PertahankanBenteng: DrawWantedSaloonStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::KaburLabirin:       DrawHedgeMazeStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::DuelTaman:          DrawDuelArenaStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::RumahKostum:        DrawCottageHomeStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::BolaTaman:          DrawFootballFieldStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::KebunZombie:        DrawZombieGardenStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::GedungOlahraga:     DrawSportsHallStructure(attr.center, attr.reactAmount, time); break;
        case SceneType::GerbangPetualangan: DrawLegoTempleStructure(attr.center, attr.reactAmount, time); break;
        default: break;
    }
}

void PlaygroundMapRenderer::DrawYSortedWorld(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions,
                                             const std::array<HubPlayerRenderInfo, PLAYER_COUNT>& players,
                                             float time, const EnvironmentSnapshot& env) const {
    const float lampGlow = std::clamp(env.goldenFactor * 0.85f + env.nightFactor * 1.15f + env.overcastFactor * 0.30f, 0.0f, 1.0f);
    sortBuffer_.clear();

    for (int i = 0; i < static_cast<int>(attractions.size()); ++i) {
        sortBuffer_.push_back({attractions[i].sortY, SortKind::Attraction, i});
    }
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        sortBuffer_.push_back({players[i].visual.pos.y, SortKind::Player, i});
    }
    for (int i = 0; i < static_cast<int>(trees_.size()); ++i) {
        sortBuffer_.push_back({trees_[i].pos.y, SortKind::Tree, i});
    }
    for (int i = 0; i < static_cast<int>(bushes_.size()); ++i) {
        sortBuffer_.push_back({bushes_[i].pos.y, SortKind::Bush, i});
    }
    for (int i = 0; i < static_cast<int>(benches_.size()); ++i) {
        sortBuffer_.push_back({benches_[i].pos.y, SortKind::Bench, i});
    }
    for (int i = 0; i < static_cast<int>(lamps_.size()); ++i) {
        sortBuffer_.push_back({lamps_[i].pos.y, SortKind::Lamp, i});
    }
    for (int i = 0; i < static_cast<int>(signposts_.size()); ++i) {
        sortBuffer_.push_back({signposts_[i].pos.y, SortKind::Signpost, i});
    }
    for (int i = 0; i < static_cast<int>(pinwheels_.size()); ++i) {
        sortBuffer_.push_back({pinwheels_[i].pos.y, SortKind::Pinwheel, i});
    }
    for (int i = 0; i < static_cast<int>(fencePosts_.size()); ++i) {
        sortBuffer_.push_back({fencePosts_[i].pos.y, SortKind::FencePost, i});
    }
    for (int i = 0; i < static_cast<int>(cattails_.size()); ++i) {
        sortBuffer_.push_back({cattails_[i].y, SortKind::Cattail, i});
    }

    std::stable_sort(sortBuffer_.begin(), sortBuffer_.end(),
                     [](const SortItem& a, const SortItem& b) { return a.sortY < b.sortY; });

    for (const auto& item : sortBuffer_) {
        switch (item.kind) {
            case SortKind::Attraction: DrawAttractionStructure(attractions[item.index], time); break;
            case SortKind::Player:     CharacterRenderer::DrawCharacter(players[item.index].id, players[item.index].visual); break;
            case SortKind::Fountain:   DrawCentralFountain(time, env.goldenFactor); break;
            case SortKind::Tree:       DrawTree(trees_[item.index], time, env); break;
            case SortKind::Bush:       DrawBush(bushes_[item.index], time, env); break;
            case SortKind::Bench:      DrawBench(benches_[item.index]); break;
            case SortKind::Lamp:       DrawStreetLamp(lamps_[item.index], time, lampGlow); break;
            case SortKind::Signpost:   DrawWoodenSignpost(signposts_[item.index]); break;
            case SortKind::Pinwheel:   DrawPinwheel(pinwheels_[item.index], time); break;
            case SortKind::FencePost:  DrawFencePostItem(fencePosts_[item.index]); break;
            case SortKind::Cattail:    DrawCattailCluster(cattails_[item.index], time); break;
        }
    }
}

void PlaygroundMapRenderer::DrawWeatherParticles(float time, WeatherType weather, float intensity, float nightFactor) const {
    if (intensity <= 0.01f) return;

    if (weather == WeatherType::LightRain || weather == WeatherType::RainStorm) {
        const bool isStorm = (weather == WeatherType::RainStorm);
        const int dropCount = isStorm ? 108 : 58;
        const float fallSpeed = isStorm ? 690.0f : 510.0f;
        const float slantX = isStorm ? -135.0f : -72.0f;
        Color dropCol = ColorLerp({186, 224, 255, 255}, {154, 198, 244, 255}, nightFactor * 0.5f);

        for (int i = 0; i < dropCount; ++i) {
            float seed = static_cast<float>(i) * 53.7f;
            float phase = std::fmod(time * (fallSpeed / 640.0f) + seed * 0.17f, 1.0f);
            float baseX = std::fmod(seed * 97.3f, static_cast<float>(SCREEN_WIDTH + 180)) - 20.0f;
            float x = baseX + phase * slantX;
            float y = 58.0f + phase * 620.0f;
            float len = isStorm ? 22.0f : 15.0f;
            DrawLineEx({x, y}, {x + slantX * (len / 620.0f) * 2.2f, y + len},
                       isStorm ? 2.0f : 1.5f, ColorAlpha(dropCol, (isStorm ? 0.62f : 0.48f) * intensity));
        }

        // Animated raindrop puddle splash ripples across the Alun-Alun courtyard!
        const int rippleCount = isStorm ? 20 : 12;
        for (int i = 0; i < rippleCount; ++i) {
            float seed = static_cast<float>(i) * 71.3f;
            float cycle = std::fmod(time * (isStorm ? 2.1f : 1.5f) + seed * 0.31f, 1.0f);
            float rx = 250.0f + std::fmod(seed * 131.7f, 780.0f);
            float ry = 235.0f + std::fmod(seed * 89.3f, 245.0f);
            float rad = 3.0f + cycle * 11.5f;
            DrawEllipseLines(static_cast<int>(rx), static_cast<int>(ry), rad, rad * 0.52f,
                             ColorAlpha({222, 242, 255, 255}, (1.0f - cycle) * 0.52f * intensity));
        }
    } else if (weather == WeatherType::LightSnow || weather == WeatherType::SnowBlizzard) {
        const bool isBlizzard = (weather == WeatherType::SnowBlizzard);
        const int flakeCount = isBlizzard ? 116 : 64;
        for (int i = 0; i < flakeCount; ++i) {
            float seed = static_cast<float>(i) * 61.9f;
            bool fg = (i % 3 == 0);
            float speedY = (isBlizzard ? 128.0f : 66.0f) * (fg ? 1.25f : 0.85f);
            float windX  = isBlizzard ? -92.0f : -18.0f;
            float x = std::fmod(seed * 83.1f + time * windX + static_cast<float>(SCREEN_WIDTH * 4),
                                static_cast<float>(SCREEN_WIDTH + 60)) - 30.0f;
            float y = 52.0f + std::fmod(seed * 47.3f + time * speedY, 635.0f);
            float sway = std::sin(time * (isBlizzard ? 4.2f : 2.1f) + seed) * (isBlizzard ? 14.0f : 10.0f);
            float rad = fg ? (isBlizzard ? 4.2f : 3.6f) : 2.2f;
            float alpha = (fg ? 0.90f : 0.62f) * intensity;
            DrawCircleV({x + sway, y}, rad + 1.2f, ColorAlpha({186, 220, 248, 255}, alpha * 0.38f));
            DrawCircleV({x + sway, y}, rad, ColorAlpha({252, 254, 255, 255}, alpha));
        }
    } else if (weather == WeatherType::PetalBreeze) {
        for (int i = 0; i < 42; ++i) {
            float seed = static_cast<float>(i) * 89.1f;
            float x = std::fmod(seed * 37.3f + time * (42.0f + (i % 4) * 10.0f), static_cast<float>(SCREEN_WIDTH + 60)) - 30.0f;
            float y = 64.0f + std::fmod(seed * 23.7f + time * (24.0f + (i % 3) * 7.0f), 600.0f);
            float sway = std::sin(time * 3.1f + seed) * 16.0f;
            Color col = (i % 3 == 0) ? Color{255, 230, 242, 255}
                                     : ((i % 3 == 1) ? Color{255, 178, 212, 255} : Color{255, 206, 228, 255});
            DrawEllipse(static_cast<int>(x + sway), static_cast<int>(y), 5.0f, 2.8f, ColorAlpha(col, 0.88f * intensity));
        }
    } else if (weather == WeatherType::AutumnWind) {
        static const Color leafPal[4] = {
            {236, 98, 46, 255}, {248, 168, 48, 255}, {214, 64, 52, 255}, {242, 204, 72, 255}
        };
        for (int i = 0; i < 44; ++i) {
            float seed = static_cast<float>(i) * 73.9f;
            float x = std::fmod(seed * 41.3f + time * (68.0f + (i % 4) * 14.0f), static_cast<float>(SCREEN_WIDTH + 80)) - 40.0f;
            float y = 64.0f + std::fmod(seed * 29.1f + time * (28.0f + (i % 3) * 8.0f), 600.0f);
            float sway = std::sin(time * 3.6f + seed) * 18.0f;
            float flutter = 0.55f + 0.45f * std::fabs(std::cos(time * 6.0f + seed));
            Color col = leafPal[i % 4];
            DrawEllipse(static_cast<int>(x + sway), static_cast<int>(y), 5.6f, 3.2f * flutter,
                        ColorAlpha(col, 0.90f * intensity));
        }
    }
}

void PlaygroundMapRenderer::DrawAmbientLife(float time, const EnvironmentSnapshot& env) const {
    const float springW = env.seasonWeights[0];
    const float autumnW = env.seasonWeights[2];
    const float winterW = env.seasonWeights[3];

    // 1. Fluttering butterflies (fade smoothly out at night, winter, or rainy weather!)
    float butterflyVis = (1.0f - env.nightFactor) * (1.0f - winterW) * (1.0f - env.overcastFactor * 0.9f);
    if (butterflyVis > 0.05f) {
        for (const auto& bf : butterflies_) {
            float t = time * bf.speed + bf.phase;
            Vector2 pos{
                bf.center.x + std::cos(t) * bf.rx,
                bf.center.y + std::sin(t * 1.7f) * bf.ry
            };
            float flap = 0.45f + 0.55f * std::fabs(std::sin(time * 13.0f + bf.phase));
            float w = 4.6f * flap;
            DrawEllipse(static_cast<int>(pos.x - w * 0.7f), static_cast<int>(pos.y - 1.0f), w, 3.4f, ColorAlpha(bf.wingColor, butterflyVis));
            DrawEllipse(static_cast<int>(pos.x + w * 0.7f), static_cast<int>(pos.y - 1.0f), w, 3.4f, ColorAlpha(bf.wingColor, butterflyVis));
            DrawLineEx({pos.x, pos.y - 2.5f}, {pos.x, pos.y + 2.5f}, 1.6f, ColorAlpha(Palette::INK, butterflyVis));
        }
    }

    // 2. Gentle seasonal ambient drifters (soft sakura petals in Spring, occasional leaves in Autumn even when Clear!)
    if (springW > 0.08f) {
        for (int i = 0; i < 12; ++i) {
            float seed = static_cast<float>(i) * 97.3f;
            float px = std::fmod(seed * 13.7f + time * (16.0f + (i % 4) * 4.5f), static_cast<float>(SCREEN_WIDTH + 40)) - 20.0f;
            float py = 86.0f + std::fmod(seed * 7.1f + time * (9.5f + (i % 3) * 3.0f), 540.0f);
            float sway = std::sin(time * 2.4f + seed) * 10.0f;
            Color petalCol = (i % 3 == 0) ? Color{255, 224, 238, 210} : Color{255, 182, 212, 195};
            DrawEllipse(static_cast<int>(px + sway), static_cast<int>(py), 4.2f, 2.3f, ColorAlpha(petalCol, springW * 0.78f));
        }
    }
    if (autumnW > 0.08f) {
        for (int i = 0; i < 12; ++i) {
            float seed = static_cast<float>(i) * 83.3f;
            float px = std::fmod(seed * 19.7f + time * (22.0f + (i % 4) * 5.0f), static_cast<float>(SCREEN_WIDTH + 40)) - 20.0f;
            float py = 86.0f + std::fmod(seed * 11.1f + time * (12.0f + (i % 3) * 3.5f), 540.0f);
            float sway = std::sin(time * 2.6f + seed) * 11.0f;
            Color leafCol = (i % 2 == 0) ? Color{242, 146, 52, 220} : Color{226, 78, 54, 215};
            DrawEllipse(static_cast<int>(px + sway), static_cast<int>(py), 4.6f, 2.6f, ColorAlpha(leafCol, autumnW * 0.78f));
        }
    }

    // 3. Silky dual-crossfaded weather particles (outgoing previousWeather fades out as active weather fades in!)
    if (env.previousWeatherIntensity > 0.01f && env.previousWeather != env.weather) {
        DrawWeatherParticles(time, env.previousWeather, env.previousWeatherIntensity, env.nightFactor);
    }
    DrawWeatherParticles(time, env.weather, env.weatherIntensity, env.nightFactor);

    // 4. Magical warm golden fireflies emerging during Sore Emas & Malam (except in freezing winter or heavy storm!)
    float fireflyVis = std::clamp(env.goldenFactor * 0.85f + env.nightFactor * 0.95f, 0.0f, 1.0f)
                     * (1.0f - winterW * 0.85f) * (1.0f - env.overcastFactor * 0.65f);
    if (fireflyVis > 0.12f) {
        for (int i = 0; i < 20; ++i) {
            float seed = static_cast<float>(i) * 41.7f;
            float fx = 90.0f + std::fmod(seed * 31.3f, static_cast<float>(SCREEN_WIDTH - 180));
            float fy = 120.0f + std::fmod(seed * 19.7f, 460.0f);
            fx += std::sin(time * 1.3f + seed) * 26.0f;
            fy += std::cos(time * 1.7f + seed * 0.7f) * 18.0f;
            float blink = 0.35f + 0.65f * std::fabs(std::sin(time * 3.1f + seed));
            float alpha = fireflyVis * blink;
            DrawCircleGradient(static_cast<int>(fx), static_cast<int>(fy), 11.5f,
                               ColorAlpha({255, 232, 122, 255}, 0.45f * alpha), ColorAlpha(Palette::UI_GOLD, 0.0f));
            DrawCircleV({fx, fy}, 2.4f, ColorAlpha({255, 250, 210, 255}, alpha));
        }
    }
}

void PlaygroundMapRenderer::DrawAtmosphericOverlay(float time, const EnvironmentSnapshot& env) const {
    const float golden = env.goldenFactor;
    const float night = env.nightFactor;
    const float overcast = env.overcastFactor;
    const float winterW = env.seasonWeights[3];

    // 1. Sunlit diagonal sunbeams (fade out smoothly when overcast or transitioning into night!)
    float sunVis = (1.0f - night) * (1.0f - overcast * 0.88f);
    if (sunVis > 0.02f) {
        float beamAlpha = (0.042f + golden * 0.055f) * sunVis;
        Color beamCol = ColorLerp({255, 250, 215, 255}, {255, 198, 108, 255}, golden);
        for (int i = 0; i < 4; ++i) {
            float drift = std::sin(time * 0.35f + i * 1.4f) * 18.0f;
            float x0 = 150.0f + i * 305.0f + drift;
            DrawTriangle({x0, 0.0f}, {x0 - 110.0f, static_cast<float>(SCREEN_HEIGHT)},
                         {x0 + 85.0f, 0.0f}, ColorAlpha(beamCol, beamAlpha));
            DrawTriangle({x0 + 85.0f, 0.0f}, {x0 - 110.0f, static_cast<float>(SCREEN_HEIGHT)},
                         {x0 - 25.0f, static_cast<float>(SCREEN_HEIGHT)}, ColorAlpha(beamCol, beamAlpha));
        }
    }

    // 2. Smooth Overcast / Rainy Mist Glaze
    if (overcast > 0.02f) {
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                               ColorAlpha({76, 98, 128, 255}, 0.22f * overcast),
                               ColorAlpha({54, 72, 98, 255}, 0.14f * overcast));
    }

    // 3. Gentle Golden-Hour Sunset Warmth Glaze (Sore Emas)
    if (golden > 0.02f) {
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                               ColorAlpha({255, 154, 72, 255}, 0.15f * golden),
                               ColorAlpha({124, 62, 102, 255}, 0.12f * golden));
    }

    // 4. Cozy Storybook Twilight-Navy Night Atmosphere (keeps Tupi, Rara & 8 buildings super readable!)
    if (night > 0.02f) {
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                               ColorAlpha({16, 26, 62, 255}, 0.42f * night),
                               ColorAlpha({24, 34, 74, 255}, 0.30f * night));

        // Gentle twinkling night sky stars peeking along the upper garden canopy
        if (overcast < 0.7f) {
            float starAlpha = night * (1.0f - overcast * 0.85f);
            for (int i = 0; i < 16; ++i) {
                float sx = 82.0f + static_cast<float>(i) * 74.0f + std::sin(static_cast<float>(i) * 2.3f) * 18.0f;
                float sy = 76.0f + static_cast<float>((i * 19) % 34);
                float tw = 0.35f + 0.65f * std::fabs(std::sin(time * 2.2f + static_cast<float>(i) * 1.3f));
                DrawCircleV({sx, sy}, 2.0f, ColorAlpha({255, 248, 210, 255}, starAlpha * tw * 0.85f));
            }
        }
    }

    // 5. Warm Glowing Lantern Light Halos at all 4 Alun-Alun corner lamps + warm building window glows at dusk/night!
    float lampGlow = std::clamp(golden * 0.85f + night * 1.15f + overcast * 0.25f, 0.0f, 1.0f);
    if (lampGlow > 0.05f) {
        for (const auto& lamp : lamps_) {
            Vector2 bulb{lamp.pos.x, lamp.pos.y - 38.0f};
            float flicker = 0.92f + 0.08f * std::sin(time * 5.0f + lamp.pos.x * 0.1f);
            float haloR = (64.0f + night * 32.0f) * flicker;
            DrawCircleGradient(static_cast<int>(bulb.x), static_cast<int>(bulb.y), haloR,
                               ColorAlpha({255, 214, 112, 255}, (0.24f + night * 0.16f) * lampGlow),
                               ColorAlpha({255, 172, 68, 255}, 0.0f));
        }

        // Cozy warm amber window blooms at Most Wanted Saloon (N), Gedung Olahraga (W), Rumah Tupi & Rara (S)
        if (night > 0.10f) {
            const Vector2 warmWindows[3] = {
                {640.0f, 152.0f}, // Most Wanted Saloon warm porch glow
                {154.0f, 356.0f}, // Gedung Olahraga warm lobby glow
                {640.0f, 526.0f}  // Rumah Tupi & Rara cozy cottage window glow
            };
            for (const auto& wp : warmWindows) {
                DrawCircleGradient(static_cast<int>(wp.x), static_cast<int>(wp.y), 74.0f,
                                   ColorAlpha({255, 208, 116, 255}, 0.20f * night),
                                   ColorAlpha({255, 176, 72, 255}, 0.0f));
            }
        }
    }

    // 6. Subtle crystalline frost shimmer around edges during Winter snow
    if (winterW > 0.15f && (env.weather == WeatherType::LightSnow || env.weather == WeatherType::SnowBlizzard)) {
        float frostA = winterW * env.weatherIntensity * (env.weather == WeatherType::SnowBlizzard ? 0.14f : 0.07f);
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 96, ColorAlpha({216, 238, 255, 255}, frostA), ColorAlpha(WHITE, 0.0f));
    }

    // 7. Soft distant lightning shimmer during RainStorm (never harsh!)
    if (env.lightningFlash > 0.01f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                      ColorAlpha({226, 240, 255, 255}, 0.22f * env.lightningFlash));
    }
}

void PlaygroundMapRenderer::DrawGroundedWoodSign(const AttractionRenderInfo& attr, float time) const {
    (void)time;
    int fontSize = 13;
    int titleW = UIHelper::MeasureTextSmooth(attr.title.c_str(), fontSize);
    float signW = std::max(118.0f, static_cast<float>(titleW + 26));
    float signH = 24.0f;

    Vector2 anchor = attr.signPos;
    Rectangle board{anchor.x - signW * 0.5f, anchor.y - signH, signW, signH};

    DrawSoftShadow(anchor.x, anchor.y + 6.0f, signW * 0.34f, 4.5f, 0.24f);

    float stakeOffset = std::min(signW * 0.30f, 36.0f);
    Rectangle leftStake{anchor.x - stakeOffset - 3.0f, board.y + board.height - 3.0f, 6.0f, 10.0f};
    Rectangle rightStake{anchor.x + stakeOffset - 3.0f, board.y + board.height - 3.0f, 6.0f, 10.0f};
    DrawRectangleRounded(leftStake, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(leftStake, 0.3f, 4, 1.6f, Palette::INK);
    DrawRectangleRounded(rightStake, 0.3f, 4, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(rightStake, 0.3f, 4, 1.6f, Palette::INK);

    DrawRectangleRounded({board.x + 2.0f, board.y + 3.0f, board.width, board.height}, 0.42f, 10, ColorAlpha(Palette::INK, 0.30f));
    DrawRectangleRounded(board, 0.42f, 10, Palette::WOOD_DARK);
    Rectangle inner{board.x + 3.0f, board.y + 3.0f, board.width - 6.0f, board.height - 6.0f};
    DrawRectangleRounded(inner, 0.38f, 8, Palette::WOOD_MID);
    DrawLineEx({inner.x + 8.0f, inner.y + 4.0f}, {inner.x + inner.width - 8.0f, inner.y + 4.0f},
               2.0f, ColorAlpha(Palette::WOOD_LIGHT, 0.55f));
    DrawRectangleRoundedLinesEx(board, 0.42f, 10, 2.2f, Palette::INK);

    DrawCircleV({board.x + 8.5f, board.y + board.height * 0.5f}, 2.4f, attr.accentColor);
    DrawCircleV({board.x + board.width - 8.5f, board.y + board.height * 0.5f}, 2.4f, attr.accentColor);

    UIHelper::DrawCenteredOutlinedText(attr.title.c_str(), static_cast<int>(anchor.x),
                                       static_cast<int>(board.y + 5.0f), fontSize,
                                       {255, 240, 186, 255}, Palette::INK, 1);

    if (!attr.statBadge.empty()) {
        int bw = UIHelper::MeasureTextSmooth(attr.statBadge.c_str(), 11) + 14;
        Rectangle pill{board.x + board.width - bw * 0.5f - 6.0f, board.y - 12.0f, static_cast<float>(bw), 16.0f};
        DrawRectangleRounded(pill, 0.6f, 6, {40, 52, 74, 242});
        DrawRectangleRoundedLinesEx(pill, 0.6f, 6, 1.5f, Palette::UI_GOLD);
        UIHelper::DrawCenteredText(attr.statBadge.c_str(), static_cast<int>(pill.x + pill.width * 0.5f),
                                   static_cast<int>(pill.y + 2.5f), 11, Palette::UI_GOLD);
    }
}

void PlaygroundMapRenderer::DrawExpandedPromptCard(const AttractionRenderInfo& attr, float time) const {
    (void)time;
    bool bothNear = attr.p1Near && attr.p2Near;
    int titleW = UIHelper::MeasureTextSmooth(attr.title.c_str(), 15);
    float promptW = std::max(226.0f, static_cast<float>(titleW + 64));
    float promptH = bothNear ? 82.0f : 74.0f;

    float px = std::clamp(attr.center.x - promptW * 0.5f, 18.0f, SCREEN_WIDTH - promptW - 18.0f);
    float py = std::clamp(attr.center.y - 118.0f - attr.reactAmount * 6.0f, 76.0f, SCREEN_HEIGHT - 178.0f);
    Rectangle board{px, py, promptW, promptH};

    UIHelper::DrawWoodBanner({board.x - 4.0f, board.y - 4.0f, board.width + 8.0f, board.height + 8.0f}, 0.24f);
    UIHelper::DrawPanel(board, ColorAlpha(Palette::UI_PANEL, 0.94f), bothNear ? Palette::UI_GOLD : attr.accentColor, 0.22f, 2.4f);

    UIHelper::DrawCenteredOutlinedText(attr.title.c_str(), static_cast<int>(board.x + board.width * 0.5f),
                                       static_cast<int>(board.y + 7.0f), 15, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredText(attr.description.c_str(), static_cast<int>(board.x + board.width * 0.5f),
                               static_cast<int>(board.y + 25.0f), 12, Palette::UI_TEXT);

    if (attr.p1Near) {
        DrawOutlinedCircle({board.x + 15.0f, board.y + 15.0f}, 7.0f, Palette::TUPI_PRIMARY, 1.5f);
        UIHelper::DrawCenteredText("1", static_cast<int>(board.x + 15.0f), static_cast<int>(board.y + 10.0f), 10, WHITE);
    }
    if (attr.p2Near) {
        DrawOutlinedCircle({board.x + board.width - 15.0f, board.y + 15.0f}, 7.0f, Palette::RARA_PRIMARY, 1.5f);
        UIHelper::DrawCenteredText("2", static_cast<int>(board.x + board.width - 15.0f), static_cast<int>(board.y + 10.0f), 10, WHITE);
    }

    Rectangle bar{board.x + 13.0f, board.y + board.height - 27.0f, board.width - 26.0f, 20.0f};
    if (bothNear || attr.activationTimer > 0.01f) {
        float progress = attr.activationTimer / HUB_ZONE_ACTIVATION_TIME;
        char buf[40];
        std::snprintf(buf, sizeof(buf), "F/K/[X]: MAIN! (%.1fs)", std::max(0.0f, HUB_ZONE_ACTIVATION_TIME - attr.activationTimer));
        UIHelper::DrawProgressBar(bar, progress, Palette::UI_GREEN, {28, 38, 52, 255}, WHITE, buf);
    } else {
        const char* prompt = attr.p1Near ? "F / [X]: MAIN SEKARANG!" : "K / [X]: MAIN SEKARANG!";
        UIHelper::DrawGlossyRect(bar, {96, 212, 78, 255}, {52, 156, 44, 255}, WHITE, 0.55f, 1.4f);
        UIHelper::DrawCenteredOutlinedText(prompt, static_cast<int>(board.x + board.width * 0.5f),
                                           static_cast<int>(bar.y + 4.0f), 12, WHITE, Palette::INK, 1);
    }
}

void PlaygroundMapRenderer::DrawAttractionSignboards(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions, float time) const {
    for (const auto& attr : attractions) {
        DrawGroundedWoodSign(attr, time);
    }
    for (const auto& attr : attractions) {
        if (attr.p1Near || attr.p2Near) {
            DrawExpandedPromptCard(attr, time);
        }
    }
}

} // namespace trp
