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
    // Asymmetric, natural storybook composition (zero mirrored left-right symmetry!)
    plazaCenter_ = {628.0f, 376.0f};
    pondCenter_  = {962.0f, 344.0f};  // Scenic East-Center lily cove nestled between Kebun Zombie, Labirin & Bola
    picnicCenter_ = {318.0f, 246.0f}; // Sunny NW hillside blossom picnic meadow between Adu Sapi, Benteng & Gedung Olahraga

    BuildPaths();
    BuildTerrainDetails();
    BuildPropsAndVegetation();
    BuildPerimeterFence();
}

void PlaygroundMapRenderer::BuildPaths() {
    paths_.clear();
    steppingStones_.clear();
    pebbles_.clear();

    // ORGANIC MEANDERING PARK TRAILS — completely non-symmetrical winding paths weaving through 8 staggered attractions!
    // Attractions:
    //   0 Adu Sapi:          (178, 198)  NW ranch hillside
    //   1 Benteng:           (464, 168)  N-NW stone bluff
    //   2 Kebun Zombie:      (764, 224)  N-NE sunlit garden
    //   3 Kabur Labirin:     (1074, 178) Far NE hedge nook
    //   4 Gedung Olahraga:   (352, 366)  Mid-West Olympic Sports Dome (4 Sports incl. Bola Taman!)
    //   5 Duel Taman:        (194, 526)  Far SW fighting glade
    //   6 Rumah Tupi & Rara: (556, 534)  South-Center cozy cottage
    //   7 Ekspedisi LEGO:    (936, 512)  Southeast brick temple archway

    // 1. Central Plaza West Promenade -> gentle S-curve to Gedung Olahraga entrance (352, 366)
    paths_.push_back({
        SampleCubic({556.0f, 374.0f}, {502.0f, 352.0f}, {448.0f, 392.0f}, {396.0f, 376.0f}, 20),
        34.0f, false
    });

    // 2. Northwest Winding Ranch Trail: Gedung Olahraga north-west -> curving past Picnic Glade up to Adu Sapi corral (178, 198)
    paths_.push_back({
        SampleCubic({318.0f, 342.0f}, {268.0f, 326.0f}, {238.0f, 266.0f}, {204.0f, 232.0f}, 22),
        30.0f, false
    });

    // 3. North-West Stone Bluff Walk: Plaza NW -> lazy meander up to Pertahankan Benteng (464, 168)
    paths_.push_back({
        SampleCubic({588.0f, 326.0f}, {546.0f, 294.0f}, {506.0f, 248.0f}, {472.0f, 206.0f}, 20),
        32.0f, false
    });

    // 4. Southwest Arena Trail: Gedung Olahraga south-west -> winding down to Duel Taman (194, 526)
    paths_.push_back({
        SampleCubic({326.0f, 404.0f}, {288.0f, 444.0f}, {254.0f, 466.0f}, {226.0f, 504.0f}, 22),
        30.0f, false
    });

    // 5. South Cottage Lane: Plaza south -> curving past wildflowers to Rumah Tupi & Rara (556, 534)
    paths_.push_back({
        SampleCubic({604.0f, 424.0f}, {594.0f, 458.0f}, {566.0f, 480.0f}, {556.0f, 506.0f}, 18),
        32.0f, false
    });

    // 6. North-East Garden Lane: Plaza NE -> gentle arc up to Kebun Zombie (764, 224)
    paths_.push_back({
        SampleCubic({668.0f, 330.0f}, {712.0f, 306.0f}, {738.0f, 276.0f}, {760.0f, 252.0f}, 20),
        30.0f, false
    });

    // 7. South-East Expedition Trail: Plaza SE -> arching south of East Lily Pond -> Ekspedisi LEGO (936, 512)
    paths_.push_back({
        SampleCubic({684.0f, 402.0f}, {762.0f, 424.0f}, {838.0f, 464.0f}, {902.0f, 498.0f}, 24),
        32.0f, false
    });

    // 8. Far Northeast Maze Trail: Kebun Zombie east -> curving around pond north rim -> Kabur Labirin (1074, 178)
    paths_.push_back({
        SampleCubic({822.0f, 242.0f}, {896.0f, 266.0f}, {978.0f, 248.0f}, {1048.0f, 212.0f}, 22),
        28.0f, false
    });

    // 9. Narrow Scenic Secondary Footpaths (organic park shortcuts!)
    // Far-West woodland trail linking Adu Sapi south -> Duel Taman north
    paths_.push_back({
        SampleCubic({152.0f, 244.0f}, {116.0f, 326.0f}, {132.0f, 412.0f}, {168.0f, 482.0f}, 22),
        19.0f, true
    });
    // Scenic East pond-edge loop linking Kabur Labirin south -> east of Lily Pond -> Ekspedisi LEGO north
    paths_.push_back({
        SampleCubic({1092.0f, 232.0f}, {1140.0f, 318.0f}, {1096.0f, 412.0f}, {988.0f, 488.0f}, 24),
        19.0f, true
    });
    // Cozy south footpath: Rumah Tupi & Rara east -> Ekspedisi LEGO west
    paths_.push_back({
        SampleCubic({628.0f, 548.0f}, {716.0f, 566.0f}, {802.0f, 558.0f}, {878.0f, 532.0f}, 20),
        19.0f, true
    });

    // Organic irregular garden stepping-stones (staggered sizes & winding shortcuts!)
    struct StoneDef { Vector2 p; float rx; float ry; Color col; };
    const StoneDef naturalStones[] = {
        // NW hillside stones: Adu Sapi -> Pertahankan Benteng
        {{268.0f, 172.0f}, 11.2f, 6.8f, {220, 208, 186, 255}},
        {{304.0f, 158.0f}, 9.4f,  6.0f, {206, 194, 170, 255}},
        {{342.0f, 162.0f}, 11.8f, 7.2f, {218, 206, 182, 255}},
        {{378.0f, 174.0f}, 9.8f,  6.4f, {202, 190, 168, 255}},

        // North meadow stones: Benteng -> Kebun Zombie
        {{568.0f, 166.0f}, 10.6f, 6.4f, {216, 204, 182, 255}},
        {{608.0f, 178.0f}, 9.4f,  6.0f, {204, 192, 170, 255}},
        {{648.0f, 192.0f}, 11.4f, 6.8f, {218, 206, 182, 255}},
        {{684.0f, 204.0f}, 9.8f,  6.2f, {204, 192, 168, 255}},

        // SW cottage shortcut stones: Duel Taman -> Rumah Tupi & Rara
        {{288.0f, 554.0f}, 10.4f, 6.6f, {218, 206, 184, 255}},
        {{328.0f, 564.0f}, 9.2f,  5.8f, {204, 192, 170, 255}},
        {{368.0f, 560.0f}, 11.4f, 7.0f, {218, 206, 186, 255}},
        {{408.0f, 548.0f}, 9.6f,  6.2f, {206, 194, 172, 255}},
        {{448.0f, 542.0f}, 10.8f, 6.6f, {216, 204, 182, 255}},

        // Pond cove stepping-stones curving gracefully from Plaza NE toward the Lily Pond bank
        {{794.0f, 346.0f}, 9.8f,  6.0f, {216, 204, 182, 255}},
        {{832.0f, 336.0f}, 11.0f, 6.6f, {204, 192, 170, 255}},
        {{868.0f, 338.0f}, 9.6f,  6.0f, {218, 206, 184, 255}}
    };
    for (const auto& s : naturalStones) {
        steppingStones_.push_back({s.p, s.rx, s.ry, s.col});
    }

    // Natural pebbles scattered deterministically along path surfaces & borders
    unsigned int seed = 314159u;
    auto nextRand = [&]() -> float {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<float>((seed >> 8) & 0xFFFF) / 65535.0f;
    };

    for (const auto& ribbon : paths_) {
        for (size_t i = 2; i + 2 < ribbon.points.size(); i += 3) {
            Vector2 p = ribbon.points[i];
            float ox = (nextRand() - 0.5f) * ribbon.width * 0.72f;
            float oy = (nextRand() - 0.5f) * ribbon.width * 0.64f;
            float rad = 1.8f + nextRand() * 2.2f;
            Color col = (nextRand() > 0.48f) ? Color{190, 156, 110, 255} : Color{246, 226, 188, 255};
            pebbles_.push_back({{p.x + ox, p.y + oy}, rad, col});
        }
    }
}

void PlaygroundMapRenderer::BuildTerrainDetails() {
    grassPatches_.clear();
    grassTufts_.clear();
    flowerPatches_.clear();
    rocks_.clear();

    // Organic, asymmetrical sunlit & shaded meadow pockets (zero mirrored symmetry!)
    grassPatches_ = {
        {{356.0f, 366.0f}, 122.0f, 74.0f, ColorAlpha({148, 226, 98, 255}, 0.44f)},
        {{632.0f, 376.0f}, 146.0f, 94.0f, ColorAlpha({156, 232, 106, 255}, 0.38f)},
        {{784.0f, 514.0f}, 126.0f, 68.0f, ColorAlpha({152, 228, 102, 255}, 0.48f)},
        {{632.0f, 206.0f}, 118.0f, 58.0f, ColorAlpha({146, 222, 94, 255}, 0.40f)},
        {{284.0f, 476.0f}, 96.0f,  52.0f, ColorAlpha({142, 218, 92, 255}, 0.38f)},
        {{928.0f, 242.0f}, 98.0f,  54.0f, ColorAlpha({148, 224, 96, 255}, 0.42f)},

        // Deeper lush clover shade near woodland groves & East Lily Pond bank
        {{104.0f, 138.0f}, 114.0f, 68.0f, ColorAlpha({74, 164, 62, 255}, 0.42f)},
        {{98.0f,  372.0f}, 94.0f,  76.0f, ColorAlpha({76, 166, 64, 255}, 0.34f)},
        {{124.0f, 578.0f}, 116.0f, 60.0f, ColorAlpha({72, 160, 58, 255}, 0.38f)},
        {{968.0f, 348.0f}, 104.0f, 74.0f, ColorAlpha({70, 166, 74, 255}, 0.36f)},
        {{1172.0f, 142.0f}, 96.0f, 58.0f, ColorAlpha({76, 166, 62, 255}, 0.36f)},
        {{1148.0f, 566.0f}, 108.0f, 56.0f, ColorAlpha({74, 162, 60, 255}, 0.34f)}
    };

    // Irregular organic grass tufts scattered naturally around clearings & path edges
    const Vector2 tuftCoords[] = {
        {118, 286}, {148, 422}, {252, 288}, {296, 444}, {314, 136}, {384, 248},
        {474, 304}, {524, 426}, {584, 144}, {656, 266}, {692, 464}, {736, 134},
        {826, 306}, {844, 446}, {888, 174}, {912, 422}, {934, 576}, {1018, 282},
        {1138, 284}, {1164, 392}, {1152, 476}, {336, 584}, {438, 496}, {664, 586},
        {864, 568}, {234, 126}, {546, 242}, {1046, 396}
    };
    int idx = 0;
    for (const auto& pt : tuftCoords) {
        grassTufts_.push_back({pt, 0.80f + ((idx * 5) % 4) * 0.14f, idx * 0.73f});
        ++idx;
    }

    // Asymmetric multi-blossom wildflower pockets (clustered near Picnic Glade, Pond & Cottage!)
    flowerPatches_ = {
        // Cozy NW Hillside Picnic Glade wildflower meadow (around 318, 246)
        {{276.0f, 224.0f}, {255, 134, 176, 255}, {255, 232, 102, 255}, 5, 1.1f},
        {{368.0f, 232.0f}, {148, 218, 255, 255}, {255, 248, 236, 255}, 4, 2.4f},
        {{356.0f, 276.0f}, {255, 224, 84, 255},  {255, 148, 186, 255}, 4, 3.6f},
        {{656.0f, 574.0f}, {214, 168, 255, 255}, {255, 248, 236, 255}, 3, 4.9f},

        // East Lily Pond wildflower bank
        {{892.0f, 386.0f}, {136, 214, 255, 255}, {255, 248, 236, 255}, 4, 5.2f},
        {{1026.0f, 382.0f}, {255, 142, 184, 255}, {255, 234, 108, 255}, 4, 6.1f},
        {{918.0f, 290.0f}, {255, 230, 88, 255},  {255, 178, 92, 255},  3, 7.0f},

        // Asymmetric plaza & trail accents
        {{548.0f, 326.0f}, {255, 224, 84, 255},  {255, 132, 168, 255}, 4, 8.2f},
        {{698.0f, 434.0f}, {255, 164, 96, 255},  {255, 234, 108, 255}, 4, 9.4f},
        {{458.0f, 444.0f}, {148, 218, 255, 255}, {255, 248, 236, 255}, 4, 10.2f},
        {{264.0f, 344.0f}, {255, 230, 88, 255},  {255, 250, 240, 255}, 3, 11.5f},
        {{914.0f, 566.0f}, {255, 146, 182, 255}, {255, 230, 88, 255},  4, 12.1f},

        // North & West organic pockets
        {{624.0f, 152.0f}, {255, 248, 236, 255}, {148, 216, 255, 255}, 4, 13.3f},
        {{876.0f, 146.0f}, {255, 226, 92, 255},  {255, 152, 184, 255}, 4, 14.2f},
        {{108.0f, 384.0f}, {255, 226, 92, 255},  {255, 146, 178, 255}, 4, 15.1f},
        {{402.0f, 586.0f}, {255, 138, 178, 255}, {255, 232, 102, 255}, 4, 16.0f}
    };

    // Smooth rounded river stones & natural meadow rocks (asymmetric scatter!)
    rocks_ = {
        // East Lily Pond shoreline rocks (around pondCenter_ 962, 344)
        {{918.0f, 326.0f}, 11.0f, 7.2f, {164, 172, 182, 255}},
        {{934.0f, 314.0f}, 7.6f,  5.4f, {186, 192, 198, 255}},
        {{1008.0f, 330.0f}, 9.8f, 6.4f, {158, 168, 178, 255}},
        {{998.0f, 374.0f}, 10.6f, 6.8f, {172, 178, 186, 255}},
        {{924.0f, 372.0f}, 8.2f,  5.5f, {156, 164, 174, 255}},

        // North bluff & woodland boulders
        {{368.0f, 136.0f}, 10.5f, 6.6f, {162, 172, 184, 255}},
        {{584.0f, 132.0f}, 8.8f,  5.8f, {172, 180, 190, 255}},
        {{106.0f, 308.0f}, 9.5f,  6.2f, {166, 174, 182, 255}},
        {{338.0f, 526.0f}, 8.6f,  5.6f, {174, 178, 184, 255}},
        {{1158.0f, 362.0f}, 9.2f, 6.0f, {168, 176, 184, 255}}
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

    // TRULY ASYMMETRIC, ORGANIC WOODLAND CLUSTERS:
    // Dense pine/oak forest in NW & far-west, breezy cherry-blossom accents, irregular natural gaps!
    trees_ = {
        // Dense NW pine & oak hillside cluster
        {{24.0f, 114.0f},  1.14f, TreeArchetype::Pine,    {48, 140, 74, 255}, {76, 172, 94, 255}, 0.2f},
        {{66.0f, 102.0f},  0.88f, TreeArchetype::Oak,     {74, 172, 74, 255}, {122, 212, 86, 255}, 1.0f},
        {{36.0f, 206.0f},  0.96f, TreeArchetype::Pine,    {52, 146, 76, 255}, {80, 178, 96, 255}, 1.7f},
        {{298.0f, 108.0f}, 0.86f, TreeArchetype::Pine,    {54, 148, 78, 255}, {82, 180, 96, 255}, 2.4f},
        {{342.0f, 118.0f}, 0.72f, TreeArchetype::Oak,     {70, 168, 76, 255}, {118, 210, 88, 255}, 3.1f},

        // Winding far-west woodland edge (varied spacing, NOT mirrored on east!)
        {{26.0f, 336.0f},  1.10f, TreeArchetype::Oak,     {64, 162, 72, 255}, {110, 202, 84, 255}, 2.1f},
        {{52.0f, 412.0f},  0.80f, TreeArchetype::Blossom, {246, 146, 182, 255}, {255, 206, 224, 255}, 2.9f},
        {{22.0f, 504.0f},  1.02f, TreeArchetype::Pine,    {48, 138, 74, 255}, {76, 168, 92, 255}, 3.6f},
        {{42.0f, 608.0f},  0.90f, TreeArchetype::Oak,     {76, 174, 78, 255}, {126, 214, 92, 255}, 4.5f},

        // Irregular North & NE forest pockets
        {{634.0f, 106.0f}, 0.84f, TreeArchetype::Blossom, {250, 156, 190, 255}, {255, 214, 230, 255}, 0.6f},
        {{896.0f, 112.0f}, 0.90f, TreeArchetype::Oak,     {72, 170, 76, 255}, {120, 212, 90, 255}, 3.3f},
        {{942.0f, 102.0f}, 0.74f, TreeArchetype::Pine,    {50, 142, 74, 255}, {78, 174, 94, 255}, 4.0f},
        {{1238.0f, 126.0f}, 1.08f, TreeArchetype::Oak,    {68, 166, 74, 255}, {118, 208, 88, 255}, 0.8f},
        {{1256.0f, 248.0f}, 0.92f, TreeArchetype::Blossom,{248, 152, 188, 255}, {255, 212, 228, 255}, 1.6f},

        // East lakeside & south edge framing trees (kept clear of Ekspedisi LEGO at 782, 524!)
        {{1242.0f, 382.0f}, 1.04f, TreeArchetype::Pine,   {50, 142, 76, 255}, {80, 174, 96, 255}, 2.6f},
        {{1254.0f, 518.0f}, 0.98f, TreeArchetype::Oak,    {64, 160, 72, 255}, {112, 202, 86, 255}, 4.2f},
        {{1218.0f, 608.0f}, 0.82f, TreeArchetype::Blossom,{246, 148, 184, 255}, {255, 210, 226, 255}, 4.8f},
        {{914.0f, 614.0f},  0.76f, TreeArchetype::Blossom,{248, 154, 190, 255}, {255, 216, 232, 255}, 1.4f},
        {{654.0f, 616.0f},  0.74f, TreeArchetype::Oak,    {68, 166, 72, 255}, {116, 206, 86, 255}, 2.8f},
        {{356.0f, 618.0f},  0.78f, TreeArchetype::Oak,    {72, 168, 74, 255}, {120, 210, 88, 255}, 3.9f}
    };

    // Asymmetric, organic bush clusters hugging fences, rocks, pond edge, and cottage yard
    bushes_ = {
        {{266.0f, 118.0f}, 0.90f, BushVariant::Leafy,     {62, 162, 74, 255}, {112, 204, 86, 255}, 0.4f},
        {{588.0f, 124.0f}, 0.88f, BushVariant::Berry,     {58, 154, 72, 255}, {246, 82, 96, 255}, 1.1f},
        {{862.0f, 122.0f}, 0.82f, BushVariant::Flowering, {64, 164, 76, 255}, {255, 224, 92, 255}, 2.0f},

        // West meadow & woodland edge bushes
        {{86.0f, 294.0f},  0.88f, BushVariant::Leafy,     {64, 166, 76, 255}, {114, 208, 88, 255}, 0.8f},
        {{92.0f, 444.0f},  0.84f, BushVariant::Flowering, {62, 162, 76, 255}, {255, 146, 184, 255}, 1.7f},
        {{248.0f, 386.0f}, 0.72f, BushVariant::Berry,     {58, 154, 72, 255}, {246, 86, 98, 255}, 2.5f},

        // East Lily Pond shoreline bushes
        {{908.0f, 306.0f}, 0.80f, BushVariant::Flowering, {62, 162, 76, 255}, {255, 226, 94, 255}, 0.7f},
        {{1022.0f, 314.0f}, 0.74f, BushVariant::Leafy,    {58, 156, 72, 255}, {110, 202, 86, 255}, 1.6f},
        {{1184.0f, 336.0f}, 0.90f, BushVariant::Berry,    {56, 152, 72, 255}, {248, 92, 108, 255}, 2.4f},

        // South cottage & LEGO archway edge bushes
        {{396.0f, 594.0f}, 0.86f, BushVariant::Flowering, {64, 166, 78, 255}, {255, 148, 186, 255}, 0.5f},
        {{642.0f, 592.0f}, 0.78f, BushVariant::Berry,     {58, 156, 74, 255}, {255, 212, 78, 255}, 1.5f},
        {{892.0f, 592.0f}, 0.86f, BushVariant::Flowering, {62, 162, 74, 255}, {148, 218, 255, 255}, 2.9f},
        {{1172.0f, 588.0f}, 0.86f, BushVariant::Leafy,    {60, 158, 72, 255}, {110, 202, 86, 255}, 3.4f}
    };

    // Scenic wooden benches placed naturally overlooking Plaza, Pond & NW Picnic Glade
    benches_ = {
        {{526.0f, 334.0f}, 42.0f, true},   // Plaza NW seating nook
        {{882.0f, 396.0f}, 42.0f, false},  // Lakeside pond bench!
        {{324.0f, 204.0f}, 38.0f, true}    // NW hillside picnic bench
    };

    // Warm cartoon park street lamps tucked along asymmetric curve bends
    lamps_ = {
        {{552.0f, 312.0f}},   // Plaza NW lantern
        {{696.0f, 318.0f}},   // Plaza NE lantern
        {{434.0f, 412.0f}},   // Gedung Olahraga promenade lantern
        {{854.0f, 362.0f}},   // Lakeside trail lantern
        {{646.0f, 524.0f}}    // Cottage & LEGO Expedition lane lantern
    };

    // Cute wooden directional park signposts standing at asymmetric trail forks
    signposts_ = {
        {{468.0f, 358.0f}, true, true},   // Central-West trail signpost (Gedung Olahraga / Benteng / Plaza)
        {{842.0f, 286.0f}, true, true}    // Northeast trail signpost (Kebun Zombie / Labirin / Kolam)
    };

    // Playful spinning cartoon pinwheels!
    pinwheels_ = {
        {{654.0f, 256.0f}, Palette::TUPI_PRIMARY, Palette::UI_GOLD, 3.6f},
        {{664.0f, 558.0f}, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT, -3.2f},
        {{264.0f, 434.0f}, {72, 208, 252, 255}, Palette::UI_GOLD, 2.8f}
    };

    // East Lily Pond cattails & reeds (hugging pondCenter_ 962, 344)
    cattails_ = {
        {918.0f, 340.0f},
        {1004.0f, 332.0f},
        {988.0f, 368.0f}
    };

    // Gentle fluttering park butterflies over the Picnic Glade, Pond & Central Meadow
    butterflies_ = {
        {{322.0f, 246.0f}, 40.0f, 20.0f, 0.92f, 0.0f, {255, 224, 92, 255}},
        {{962.0f, 338.0f}, 44.0f, 22.0f, 0.84f, 2.1f, {255, 148, 198, 255}},
        {{532.0f, 286.0f}, 46.0f, 18.0f, 0.78f, 4.2f, {136, 222, 255, 255}}
    };
}

void PlaygroundMapRenderer::BuildPerimeterFence() {
    fencePosts_.clear();
    float left = playBounds_.x - 10.0f;
    float right = playBounds_.x + playBounds_.width + 10.0f;
    float top = playBounds_.y - 12.0f;
    float bottom = playBounds_.y + playBounds_.height + 8.0f;

    // Top fence posts with decorative golden-capped gate pillars framing the asymmetric NW Castle Bluff entrance
    for (float x = left; x <= right + 1.0f; x += 72.0f) {
        if (x > 376.0f && x < 554.0f) continue;
        bool corner = (x <= left + 1.0f || x >= right - 10.0f);
        fencePosts_.push_back({{std::min(x, right), top}, corner});
    }
    fencePosts_.push_back({{384.0f, top}, true});
    fencePosts_.push_back({{548.0f, top}, true});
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

void PlaygroundMapRenderer::DrawMeadowBase(float time, float daylightPhase) const {
    float golden = ComputeGoldenHourFactor(daylightPhase);
    float morning = (daylightPhase < 0.32f) ? (1.0f - daylightPhase / 0.32f) : 0.0f;

    // Rich storybook meadow gradient shifting gently from fresh Pagi -> lush Siang -> warm Sore Emas
    Color topDay = ColorLerp({118, 208, 84, 255}, {126, 214, 108, 255}, morning * 0.45f);
    Color botDay = ColorLerp({92, 182, 68, 255},  {96, 190, 86, 255},  morning * 0.45f);
    Color topCol = ColorLerp(topDay, {146, 174, 72, 255}, golden * 0.62f);
    Color botCol = ColorLerp(botDay, {112, 146, 58, 255}, golden * 0.62f);
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, topCol, botCol);

    // Soft painterly rolling park background hills
    Color hillCol = ColorLerp({88, 178, 68, 255}, {118, 142, 56, 255}, golden * 0.55f);
    DrawEllipse(300, 40, 400.0f, 88.0f, ColorAlpha(hillCol, 0.55f));
    DrawEllipse(980, 38, 410.0f, 92.0f, ColorAlpha(hillCol, 0.55f));
    DrawEllipse(640, 710, 680.0f, 95.0f, ColorAlpha(ColorBrightness(hillCol, -0.14f), 0.48f));

    // Organic grass variation patches
    for (const auto& gp : grassPatches_) {
        DrawEllipse(static_cast<int>(gp.pos.x), static_cast<int>(gp.pos.y), gp.rx, gp.ry, gp.color);
    }

    // Swaying grass blade tufts
    for (size_t i = 0; i < grassTufts_.size(); ++i) {
        const auto& gt = grassTufts_[i];
        float sway = std::sin(time * 2.2f + gt.phase) * 2.0f * gt.scale;
        float h = 10.0f * gt.scale;
        Color bladeDark = ColorLerp({66, 154, 58, 255}, {84, 126, 46, 255}, golden * 0.5f);
        Color bladeLight = ColorLerp({138, 222, 92, 255}, {198, 206, 94, 255}, golden * 0.55f);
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
    // 4-Pass Seamless Organic Path Merging so all Y-junctions & curves blend without harsh crossing borders!
    Color grassEdgeShadow = ColorAlpha({56, 122, 48, 255}, 0.34f);
    Color borderCol = {180, 144, 96, 255};
    Color fillCol = {234, 204, 152, 255};
    Color secondaryFill = {226, 196, 146, 255};
    Color highlightCol = ColorAlpha({249, 232, 192, 255}, 0.58f);

    // Subtle rounded junction hubs at West Fork & East Fork
    Vector2 westFork{346.0f, 358.0f};
    Vector2 eastFork{896.0f, 362.0f};

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width + 13.0f, grassEdgeShadow);
    DrawCircleV(westFork, 28.0f, grassEdgeShadow);
    DrawCircleV(eastFork, 28.0f, grassEdgeShadow);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width + 6.5f, borderCol);
    DrawCircleV(westFork, 24.5f, borderCol);
    DrawCircleV(eastFork, 24.5f, borderCol);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width, r.isSecondary ? secondaryFill : fillCol);
    DrawCircleV(westFork, 21.0f, fillCol);
    DrawCircleV(eastFork, 21.0f, fillCol);

    for (const auto& r : paths_) DrawRibbonPass(r.points, r.width * 0.50f, highlightCol);
    DrawCircleV(westFork, 12.0f, highlightCol);
    DrawCircleV(eastFork, 12.0f, highlightCol);

    // Scattered warm pebbles on sandy walkways
    for (const auto& pb : pebbles_) {
        DrawCircleV(pb.pos, pb.radius, pb.tint);
    }

    // Organic garden stepping stones
    for (const auto& st : steppingStones_) {
        DrawSoftShadow(st.pos.x + 1.5f, st.pos.y + 2.5f, st.rx + 1.0f, st.ry + 1.0f, 0.22f);
        DrawOutlinedEllipse(st.pos.x, st.pos.y, st.rx, st.ry, st.tint, 1.8f);
        DrawEllipse(static_cast<int>(st.pos.x - 2.0f), static_cast<int>(st.pos.y - 1.5f),
                    st.rx * 0.55f, st.ry * 0.45f, ColorAlpha(WHITE, 0.36f));
    }
}

void PlaygroundMapRenderer::DrawCentralPlaza(float time) const {
    Vector2 c = plazaCenter_;
    constexpr float rx = 86.0f;
    constexpr float ry = 60.0f;

    DrawSoftShadow(c.x, c.y + 4.0f, rx + 7.0f, ry + 6.0f, 0.20f);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx + 4.0f, ry + 3.5f, {176, 140, 94, 255});
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx, ry, {238, 212, 164, 255});

    // Alternating warm sandstone curbstones around plaza rim
    constexpr int curbCount = 22;
    for (int i = 0; i < curbCount; ++i) {
        float ang = (static_cast<float>(i) / static_cast<float>(curbCount)) * 2.0f * PI;
        Vector2 p{c.x + std::cos(ang) * (rx - 7.5f), c.y + std::sin(ang) * (ry - 5.5f)};
        Color stoneCol = (i % 2 == 0) ? Color{226, 190, 136, 255} : Color{212, 174, 120, 255};
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 9.0f, 6.4f, ColorAlpha({150, 114, 72, 255}, 0.55f));
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y), 7.8f, 5.2f, stoneCol);
    }

    // Inner cream sunlit courtyard circle
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), rx - 16.0f, ry - 12.0f, {248, 232, 194, 255});
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y), rx - 16.0f, ry - 12.0f, {194, 158, 108, 255});

    // Subtle sunny compass mosaic medallion in the heart of the plaza
    float gentleSpin = std::sin(time * 0.4f) * 3.0f;
    UIHelper::DrawComicStarburst(c, 18.0f, 32.0f, 8, gentleSpin,
                                 ColorAlpha({224, 180, 114, 255}, 0.62f),
                                 ColorAlpha({176, 134, 82, 255}, 0.40f));
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y), 19.0f, 13.5f, {244, 224, 180, 255});
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y), 19.0f, 13.5f, ColorAlpha({176, 134, 82, 255}, 0.65f));
    DrawCircleV(c, 4.8f, ColorAlpha({228, 174, 96, 255}, 0.85f));

    // Cute playground chalk hopscotch drawn neatly on the sunny west promenade apron!
    float hx = c.x - 126.0f;
    float hy = c.y - 2.0f;
    Color chalk = ColorAlpha({255, 250, 238, 255}, 0.78f);
    DrawRectangleLinesEx({hx, hy, 10.0f, 8.5f}, 1.5f, chalk);
    DrawRectangleLinesEx({hx + 10.0f, hy - 4.0f, 10.0f, 8.5f}, 1.5f, chalk);
    DrawRectangleLinesEx({hx + 10.0f, hy + 4.5f, 10.0f, 8.5f}, 1.5f, chalk);
    DrawRectangleLinesEx({hx + 20.0f, hy, 10.0f, 8.5f}, 1.5f, chalk);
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

    // Top rails parting cleanly behind asymmetric NW Castle bluff
    drawRail({left, top - 6.0f}, {384.0f, top - 6.0f});
    drawRail({left, top + 1.0f}, {384.0f, top + 1.0f});
    drawRail({548.0f, top - 6.0f}, {right, top - 6.0f});
    drawRail({548.0f, top + 1.0f}, {right, top + 1.0f});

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
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 22.0f), 104.0f, 48.0f, {84, 174, 68, 255});
            DrawSoftShadow(c.x, c.y + 20.0f, 94.0f, 40.0f, 0.18f);
            DrawOutlinedEllipse(c.x, c.y + 16.0f, 88.0f, 36.0f, {184, 192, 206, 255}, 2.2f);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 16.0f), 80.0f, 31.0f, {214, 220, 230, 255});
            DrawLineEx({c.x - 42.0f, c.y + 30.0f}, {c.x + 42.0f, c.y + 30.0f}, 1.5f, ColorAlpha({142, 152, 168, 255}, 0.65f));
            DrawLineEx({c.x, c.y + 14.0f}, {c.x, c.y + 44.0f}, 1.5f, ColorAlpha({142, 152, 168, 255}, 0.65f));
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
                                               float time, float daylightPhase) const {
    DrawMeadowBase(time, daylightPhase);
    DrawLilyPond(time);
    DrawMergedPathNetwork();
    DrawCentralPlaza(time);
    DrawPicnicGlade();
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

void PlaygroundMapRenderer::DrawTree(const TreeProp& tree, float time) const {
    Vector2 p = tree.pos;
    float s = tree.scale;
    float sway = std::sin(time * 1.9f + tree.swayPhase) * 1.8f * s;

    DrawSoftShadow(p.x + 5.0f * s, p.y + 4.0f * s, 28.0f * s, 12.0f * s, 0.24f);

    Rectangle trunk{p.x - 6.5f * s, p.y - 24.0f * s, 13.0f * s, 26.0f * s};
    DrawRectangleRounded(trunk, 0.35f, 4, Palette::WOOD_MID);
    DrawRectangleRounded({trunk.x + 2.0f * s, trunk.y + 2.0f * s, 4.0f * s, trunk.height - 4.0f * s},
                         0.3f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(trunk, 0.35f, 4, 2.2f, Palette::INK);

    if (tree.type == TreeArchetype::Pine) {
        Color deep = ColorBrightness(tree.foliageColor, -0.22f);
        auto drawTier = [&](float yOff, float halfW, float h, Color col) {
            Vector2 top{p.x + sway * (1.0f - yOff * 0.008f), p.y - yOff - h};
            Vector2 bl{p.x - halfW + sway * 0.4f, p.y - yOff};
            Vector2 br{p.x + halfW + sway * 0.4f, p.y - yOff};
            DrawLineEx(top, bl, 5.2f, Palette::INK);
            DrawLineEx(top, br, 5.2f, Palette::INK);
            DrawLineEx(bl, br, 5.2f, Palette::INK);
            DrawSafeTriangle(top, bl, br, col);
            DrawSafeTriangle(top, {bl.x + 4.0f * s, bl.y - 2.0f * s}, {p.x + sway * 0.5f, bl.y - 2.0f * s}, tree.accentColor);
        };
        drawTier(14.0f * s, 26.0f * s, 28.0f * s, deep);
        drawTier(30.0f * s, 22.0f * s, 26.0f * s, tree.foliageColor);
        drawTier(45.0f * s, 16.0f * s, 22.0f * s, tree.foliageColor);
        return;
    }

    Vector2 c{p.x + sway, p.y - 34.0f * s};
    float r = 24.0f * s;
    Color shade = ColorBrightness(tree.foliageColor, -0.18f);

    DrawCircleV({c.x - r * 0.56f, c.y + r * 0.22f}, r * 0.72f + 2.6f, Palette::INK);
    DrawCircleV({c.x + r * 0.56f, c.y + r * 0.22f}, r * 0.72f + 2.6f, Palette::INK);
    DrawCircleV({c.x - r * 0.30f, c.y - r * 0.42f}, r * 0.68f + 2.6f, Palette::INK);
    DrawCircleV({c.x + r * 0.34f, c.y - r * 0.36f}, r * 0.64f + 2.6f, Palette::INK);
    DrawCircleV(c, r * 0.88f + 2.6f, Palette::INK);

    DrawCircleV({c.x - r * 0.56f, c.y + r * 0.22f}, r * 0.72f, shade);
    DrawCircleV({c.x + r * 0.56f, c.y + r * 0.22f}, r * 0.72f, shade);
    DrawCircleV(c, r * 0.88f, tree.foliageColor);

    DrawCircleV({c.x - r * 0.30f, c.y - r * 0.42f}, r * 0.68f, tree.foliageColor);
    DrawCircleV({c.x + r * 0.34f, c.y - r * 0.36f}, r * 0.64f, tree.foliageColor);
    DrawCircleV({c.x - r * 0.26f, c.y - r * 0.32f}, r * 0.52f, tree.accentColor);
    DrawCircleV({c.x + r * 0.16f, c.y - r * 0.46f}, r * 0.36f, ColorAlpha(tree.accentColor, 0.85f));

    if (tree.type == TreeArchetype::Blossom) {
        DrawCircleV({c.x - 10.0f * s, c.y + 2.0f * s}, 3.2f * s, WHITE);
        DrawCircleV({c.x + 11.0f * s, c.y - 4.0f * s}, 2.8f * s, WHITE);
        DrawCircleV({c.x - 2.0f * s, c.y - 12.0f * s}, 3.0f * s, {255, 232, 240, 255});
    } else {
        DrawCircleV({c.x - 10.0f * s, c.y + 4.0f * s}, 2.6f * s, {255, 212, 84, 255});
        DrawCircleV({c.x + 10.0f * s, c.y + 1.0f * s}, 2.4f * s, {255, 212, 84, 255});
    }
}

void PlaygroundMapRenderer::DrawBush(const BushProp& bush, float time) const {
    Vector2 p = bush.pos;
    float s = bush.scale;
    float sway = std::sin(time * 2.4f + bush.swayPhase) * 1.1f * s;
    float r = 13.5f * s;

    DrawSoftShadow(p.x + 2.0f, p.y + 3.0f, 22.0f * s, 8.5f * s, 0.22f);

    Vector2 cL{p.x - 10.0f * s + sway * 0.6f, p.y - 3.5f * s};
    Vector2 cR{p.x + 10.0f * s + sway * 0.6f, p.y - 3.0f * s};
    Vector2 cM{p.x + sway, p.y - 8.5f * s};

    DrawCircleV(cL, r * 0.78f + 2.2f, Palette::INK);
    DrawCircleV(cR, r * 0.74f + 2.2f, Palette::INK);
    DrawCircleV(cM, r * 0.92f + 2.2f, Palette::INK);

    Color shade = ColorBrightness(bush.baseColor, -0.18f);
    Color hi = ColorBrightness(bush.baseColor, 0.24f);
    DrawCircleV(cL, r * 0.78f, shade);
    DrawCircleV(cR, r * 0.74f, shade);
    DrawCircleV(cM, r * 0.92f, bush.baseColor);
    DrawCircleV({cM.x - 3.0f * s, cM.y - 3.5f * s}, r * 0.50f, hi);
    DrawCircleV({cL.x - 2.0f * s, cL.y - 2.5f * s}, r * 0.36f, hi);

    if (bush.variant == BushVariant::Berry) {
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

void PlaygroundMapRenderer::DrawCastlePlaygroundStructure(Vector2 c, float react, float time) const {
    Color stoneDark = {144, 162, 192, 255};
    Color stoneMid = {174, 192, 218, 255};
    Color stoneLight = {206, 220, 240, 255};
    Color roofBlue = {58, 148, 238, 255};
    Color roofHi = {104, 184, 252, 255};

    DrawSoftShadow(c.x, c.y + 24.0f, 80.0f, 18.0f, 0.25f);

    // 1. Tall central background keep turret
    Rectangle centralTower{c.x - 24.0f, c.y - 54.0f, 48.0f, 52.0f};
    DrawRectangleRounded(centralTower, 0.12f, 4, stoneMid);
    DrawRectangleRounded({centralTower.x + 4.0f, centralTower.y + 4.0f, 12.0f, centralTower.height - 8.0f},
                         0.12f, 4, stoneLight);
    DrawRectangleRoundedLinesEx(centralTower, 0.12f, 4, 2.6f, Palette::INK);

    Vector2 kTop{c.x, c.y - 82.0f};
    Vector2 kL{c.x - 30.0f, c.y - 50.0f};
    Vector2 kR{c.x + 30.0f, c.y - 50.0f};
    DrawLineEx(kTop, kL, 5.2f, Palette::INK);
    DrawLineEx(kTop, kR, 5.2f, Palette::INK);
    DrawLineEx(kL, kR, 5.2f, Palette::INK);
    DrawSafeTriangle(kTop, kL, kR, {236, 98, 72, 255});
    DrawSafeTriangle(kTop, {kL.x + 5.0f, kL.y - 2.0f}, {c.x - 3.0f, kL.y - 2.0f}, {252, 138, 102, 255});
    float keepWave = std::sin(time * (5.2f + react * 6.0f)) * (2.5f + react * 3.0f);
    DrawMiniPennantFlag(kTop, 16.0f, Palette::UI_GOLD, keepWave);

    // 2. Main fortress wall with timber rampart cornice & stone brick details
    Rectangle keep{c.x - 50.0f, c.y - 28.0f, 100.0f, 52.0f};
    DrawRectangleRounded(keep, 0.10f, 4, stoneMid);
    // Individual accent brick blocks for hand-crafted illustration texture
    DrawRectangleRounded({keep.x + 12.0f, keep.y + 12.0f, 14.0f, 7.0f}, 0.25f, 4, stoneLight);
    DrawRectangleRounded({keep.x + 74.0f, keep.y + 20.0f, 13.0f, 7.0f}, 0.25f, 4, stoneDark);
    DrawLineEx({keep.x + 6, keep.y + 16}, {keep.x + keep.width - 6, keep.y + 16}, 1.4f, ColorAlpha(stoneDark, 0.65f));
    DrawLineEx({keep.x + 6, keep.y + 32}, {keep.x + keep.width - 6, keep.y + 32}, 1.4f, ColorAlpha(stoneDark, 0.65f));

    // Wooden rampart timber beam
    Rectangle timberBand{keep.x - 2.0f, keep.y - 2.0f, keep.width + 4.0f, 9.0f};
    DrawRectangleRounded(timberBand, 0.35f, 4, Palette::WOOD_LIGHT);
    DrawRectangleRoundedLinesEx(timberBand, 0.35f, 4, 2.0f, Palette::INK);
    DrawRectangleRoundedLinesEx(keep, 0.10f, 4, 2.8f, Palette::INK);

    for (int i = -2; i <= 2; ++i) {
        if (i == 0) continue;
        Rectangle m{c.x + i * 19.0f - 6.5f, c.y - 38.0f, 13.0f, 11.0f};
        DrawRectangleRounded(m, 0.22f, 4, stoneLight);
        DrawRectangleRoundedLinesEx(m, 0.22f, 4, 2.0f, Palette::INK);
    }

    // 3. Left & right cylindrical towers with wooden balcony trims & fluttering flags
    auto drawFlankTower = [&](float tx, bool leftSide) {
        Rectangle tw{tx - 19.0f, c.y - 44.0f, 38.0f, 70.0f};
        DrawRectangleRounded(tw, 0.16f, 4, stoneMid);
        DrawRectangleRounded({tw.x + 4.0f, tw.y + 4.0f, 10.0f, tw.height - 8.0f}, 0.16f, 4, stoneLight);
        Rectangle collar{tw.x - 3.0f, tw.y + 2.0f, tw.width + 6.0f, 8.0f};
        DrawRectangleRounded(collar, 0.35f, 4, Palette::WOOD_MID);
        DrawRectangleRoundedLinesEx(collar, 0.35f, 4, 1.8f, Palette::INK);
        Rectangle win{tx - 5.5f, c.y - 22.0f, 11.0f, 15.0f};
        DrawRectangleRounded(win, 0.55f, 4, react > 0.15f ? Color{255, 228, 128, 255} : Color{52, 62, 86, 255});
        DrawRectangleRoundedLinesEx(win, 0.55f, 4, 1.8f, Palette::INK);
        // Cute wooden cross-beam under tower window
        DrawLineEx({tw.x + 4.0f, c.y + 8.0f}, {tw.x + tw.width - 4.0f, c.y + 8.0f}, 2.4f, Palette::WOOD_MID);
        DrawRectangleRoundedLinesEx(tw, 0.16f, 4, 2.6f, Palette::INK);

        Vector2 top{tx, c.y - 72.0f};
        Vector2 rL{tx - 25.0f, c.y - 41.0f};
        Vector2 rR{tx + 25.0f, c.y - 41.0f};
        DrawLineEx(top, rL, 5.0f, Palette::INK);
        DrawLineEx(top, rR, 5.0f, Palette::INK);
        DrawLineEx(rL, rR, 5.0f, Palette::INK);
        DrawSafeTriangle(top, rL, rR, roofBlue);
        DrawSafeTriangle(top, {rL.x + 5.0f, rL.y - 2.0f}, {tx - 2.0f, rL.y - 2.0f}, roofHi);

        float wave = std::sin(time * (5.6f + react * 6.0f) + (leftSide ? 0.0f : 1.8f)) * (2.4f + react * 3.0f);
        DrawMiniPennantFlag(top, 16.0f, leftSide ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY, wave);
    };
    drawFlankTower(c.x - 54.0f, true);
    drawFlankTower(c.x + 54.0f, false);

    // 4. Arched wooden drawbridge gate (opens with warm golden courtyard light when approached!)
    Rectangle gate{c.x - 18.0f, c.y - 4.0f, 36.0f, 28.0f};
    DrawRectangleRounded(gate, 0.52f, 6, react > 0.08f ? Color{255, 226, 122, 255} : Color{48, 38, 52, 255});
    float closedH = gate.height * (1.0f - react * 0.78f);
    if (closedH > 3.0f) {
        DrawRectangleRounded({gate.x + 1.0f, gate.y + 1.0f, gate.width - 2.0f, closedH - 1.0f},
                             0.42f, 6, Palette::WOOD_LIGHT);
        DrawLineEx({c.x, gate.y + 2.0f}, {c.x, gate.y + closedH - 2.0f}, 1.8f, Palette::WOOD_DARK);
    }
    DrawRectangleRoundedLinesEx(gate, 0.52f, 6, 2.5f, Palette::INK);

    // Wooden drawbridge planks leading onto courtyard
    Rectangle bridge{c.x - 17.0f, c.y + 23.0f, 34.0f, 11.0f};
    DrawRectangleRounded(bridge, 0.25f, 4, {194, 136, 78, 255});
    DrawLineEx({bridge.x + 3, bridge.y + 5.5f}, {bridge.x + bridge.width - 3, bridge.y + 5.5f}, 1.4f, Palette::WOOD_DARK);
    DrawRectangleRoundedLinesEx(bridge, 0.25f, 4, 1.8f, Palette::INK);

    // Golden shield crest above gate
    DrawOutlinedCircle({c.x, c.y - 16.0f}, 8.5f, Palette::UI_GOLD, 2.0f);
    DrawCircleV({c.x, c.y - 16.0f}, 4.5f, {58, 148, 238, 255});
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
        case SceneType::PertahankanBenteng: DrawCastlePlaygroundStructure(attr.center, attr.reactAmount, time); break;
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
                                             float time, float daylightPhase) const {
    const float golden = ComputeGoldenHourFactor(daylightPhase);
    sortBuffer_.clear();

    for (int i = 0; i < static_cast<int>(attractions.size()); ++i) {
        sortBuffer_.push_back({attractions[i].sortY, SortKind::Attraction, i});
    }
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        sortBuffer_.push_back({players[i].visual.pos.y, SortKind::Player, i});
    }
    sortBuffer_.push_back({plazaCenter_.y + 6.0f, SortKind::Fountain, 0});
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
            case SortKind::Fountain:   DrawCentralFountain(time, golden); break;
            case SortKind::Tree:       DrawTree(trees_[item.index], time); break;
            case SortKind::Bush:       DrawBush(bushes_[item.index], time); break;
            case SortKind::Bench:      DrawBench(benches_[item.index]); break;
            case SortKind::Lamp:       DrawStreetLamp(lamps_[item.index], time, golden); break;
            case SortKind::Signpost:   DrawWoodenSignpost(signposts_[item.index]); break;
            case SortKind::Pinwheel:   DrawPinwheel(pinwheels_[item.index], time); break;
            case SortKind::FencePost:  DrawFencePostItem(fencePosts_[item.index]); break;
            case SortKind::Cattail:    DrawCattailCluster(cattails_[item.index], time); break;
        }
    }
}

void PlaygroundMapRenderer::DrawAmbientLife(float time, float daylightPhase) const {
    const float golden = ComputeGoldenHourFactor(daylightPhase);

    // 1. Fluttering cartoon butterflies
    for (const auto& bf : butterflies_) {
        float t = time * bf.speed + bf.phase;
        Vector2 pos{
            bf.center.x + std::cos(t) * bf.rx,
            bf.center.y + std::sin(t * 1.7f) * bf.ry
        };
        float flap = 0.45f + 0.55f * std::fabs(std::sin(time * 13.0f + bf.phase));
        float w = 4.6f * flap;
        DrawEllipse(static_cast<int>(pos.x - w * 0.7f), static_cast<int>(pos.y - 1.0f), w, 3.4f, bf.wingColor);
        DrawEllipse(static_cast<int>(pos.x + w * 0.7f), static_cast<int>(pos.y - 1.0f), w, 3.4f, bf.wingColor);
        DrawLineEx({pos.x, pos.y - 2.5f}, {pos.x, pos.y + 2.5f}, 1.6f, Palette::INK);
    }

    // 2. Drifting cherry-blossom petals riding a gentle park breeze
    for (int i = 0; i < 14; ++i) {
        float seed = static_cast<float>(i) * 97.3f;
        float px = std::fmod(seed * 13.7f + time * (16.0f + (i % 4) * 4.5f), static_cast<float>(SCREEN_WIDTH + 40)) - 20.0f;
        float py = 86.0f + std::fmod(seed * 7.1f + time * (9.5f + (i % 3) * 3.0f), 540.0f);
        float sway = std::sin(time * 2.4f + seed) * 10.0f;
        Color petalCol = (i % 3 == 0) ? Color{255, 224, 238, 210} : Color{255, 182, 212, 195};
        DrawEllipse(static_cast<int>(px + sway), static_cast<int>(py), 4.2f, 2.3f, petalCol);
    }

    // 3. Magical warm golden fireflies emerging softly during Sore Emas!
    if (golden > 0.15f) {
        for (int i = 0; i < 18; ++i) {
            float seed = static_cast<float>(i) * 41.7f;
            float fx = 90.0f + std::fmod(seed * 31.3f, static_cast<float>(SCREEN_WIDTH - 180));
            float fy = 120.0f + std::fmod(seed * 19.7f, 460.0f);
            fx += std::sin(time * 1.3f + seed) * 26.0f;
            fy += std::cos(time * 1.7f + seed * 0.7f) * 18.0f;
            float blink = 0.35f + 0.65f * std::fabs(std::sin(time * 3.1f + seed));
            float alpha = golden * blink;
            DrawCircleGradient(static_cast<int>(fx), static_cast<int>(fy), 11.0f,
                               ColorAlpha({255, 232, 122, 255}, 0.42f * alpha), ColorAlpha(Palette::UI_GOLD, 0.0f));
            DrawCircleV({fx, fy}, 2.4f, ColorAlpha({255, 250, 210, 255}, alpha));
        }
    }
}

void PlaygroundMapRenderer::DrawAtmosphericOverlay(float time, float daylightPhase) const {
    const float golden = ComputeGoldenHourFactor(daylightPhase);

    // Subtle sunlit diagonal sunbeams streaming across the park canopy
    float beamAlpha = 0.045f + golden * 0.055f;
    Color beamCol = ColorLerp({255, 250, 215, 255}, {255, 198, 108, 255}, golden);
    for (int i = 0; i < 4; ++i) {
        float drift = std::sin(time * 0.35f + i * 1.4f) * 18.0f;
        float x0 = 150.0f + i * 305.0f + drift;
        DrawTriangle({x0, 0.0f}, {x0 - 110.0f, static_cast<float>(SCREEN_HEIGHT)},
                     {x0 + 85.0f, 0.0f}, ColorAlpha(beamCol, beamAlpha));
        DrawTriangle({x0 + 85.0f, 0.0f}, {x0 - 110.0f, static_cast<float>(SCREEN_HEIGHT)},
                     {x0 - 25.0f, static_cast<float>(SCREEN_HEIGHT)}, ColorAlpha(beamCol, beamAlpha));
    }

    // Gentle golden-hour atmospheric warmth glaze & glowing park lantern halo pass!
    if (golden > 0.02f) {
        DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT,
                               ColorAlpha({255, 154, 72, 255}, 0.14f * golden),
                               ColorAlpha({124, 62, 102, 255}, 0.12f * golden));
        for (const auto& lamp : lamps_) {
            Vector2 bulb{lamp.pos.x, lamp.pos.y - 38.0f};
            float flicker = 0.90f + 0.10f * std::sin(time * 5.0f + lamp.pos.x * 0.1f);
            DrawCircleGradient(static_cast<int>(bulb.x), static_cast<int>(bulb.y), 62.0f * flicker,
                               ColorAlpha({255, 212, 108, 255}, 0.24f * golden),
                               ColorAlpha({255, 172, 68, 255}, 0.0f));
        }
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
