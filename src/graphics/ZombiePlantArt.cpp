#include "graphics/ZombiePlantArt.hpp"

#include "core/Constants.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace trp {

namespace ZombiePlantArt {

namespace {

Color Mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

// Winding-safe triangle helper (Raylib screen space +Y down expects CCW: cross < 0)
void DrawTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) std::swap(b, c);
    DrawTriangle(a, b, c, col);
}

// Smooth periodic blinking helper: returns 0 (open) -> 1 (closed) briefly every ~3.8s
float ComputeBlinkAmount(float animPhase, float seed) {
    float cycle = std::fmod(std::fabs(animPhase * 0.42f + seed * 1.31f), 4.2f);
    if (cycle < 0.16f) {
        return std::sin((cycle / 0.16f) * PI);
    }
    return 0.0f;
}

// Rotated capsule / organic petal helper using smooth polygon segments
void DrawPetal(Vector2 origin, float angleRad, float dist, float len, float wid,
               Color fill, Color shade, Color highlight, Color ink, float inkW) {
    float ca = std::cos(angleRad);
    float sa = std::sin(angleRad);
    float px = -sa;
    float py = ca;

    Vector2 base{origin.x + ca * (dist - len * 0.25f), origin.y + sa * (dist - len * 0.25f)};
    Vector2 mid{origin.x + ca * (dist + len * 0.22f), origin.y + sa * (dist + len * 0.22f)};
    Vector2 tip{origin.x + ca * (dist + len * 0.68f), origin.y + sa * (dist + len * 0.68f)};

    // Soft teardrop petal built from overlapping circles + triangle taper
    Vector2 leftW{mid.x + px * (wid * 0.85f), mid.y + py * (wid * 0.85f)};
    Vector2 rightW{mid.x - px * (wid * 0.85f), mid.y - py * (wid * 0.85f)};

    // Ink silhouette
    DrawCircleV(mid, wid + inkW, ink);
    DrawTri(tip,
            {leftW.x + px * inkW * 0.9f, leftW.y + py * inkW * 0.9f},
            {rightW.x - px * inkW * 0.9f, rightW.y - py * inkW * 0.9f}, ink);
    DrawLineEx(base, tip, wid * 0.72f + inkW * 1.4f, ink);

    // Base shade + rich fill
    DrawCircleV(mid, wid, shade);
    DrawTri(tip, leftW, rightW, shade);
    DrawCircleV({mid.x - ca * 0.6f, mid.y - sa * 0.6f}, wid * 0.86f, fill);
    DrawTri({tip.x - ca * 1.4f, tip.y - sa * 1.4f},
            {mid.x + px * (wid * 0.72f), mid.y + py * (wid * 0.72f)},
            {mid.x - px * (wid * 0.72f), mid.y - py * (wid * 0.72f)}, fill);

    // Subtle sunlit ridge highlight along petal center
    DrawLineEx({origin.x + ca * (dist + len * 0.05f), origin.y + sa * (dist + len * 0.05f)},
               {origin.x + ca * (dist + len * 0.48f), origin.y + sa * (dist + len * 0.48f)},
               std::max(1.2f, wid * 0.26f), highlight);
}

// Expressive storybook leaf with contour, darker underside, and central vein
void DrawLeaf(Vector2 root, float angleRad, float length, float width,
              Color topCol, Color darkCol, Color veinCol, float scale) {
    float ca = std::cos(angleRad);
    float sa = std::sin(angleRad);
    float px = -sa;
    float py = ca;

    Vector2 mid{root.x + ca * length * 0.48f, root.y + sa * length * 0.48f};
    Vector2 tip{root.x + ca * length, root.y + sa * length};
    Vector2 lPt{mid.x + px * width, mid.y + py * width};
    Vector2 rPt{mid.x - px * width, mid.y - py * width};
    float ink = 2.0f * scale;

    // Ink contour
    DrawTri(root, {lPt.x + px * ink, lPt.y + py * ink}, {tip.x + ca * ink, tip.y + sa * ink}, Palette::INK);
    DrawTri(root, {tip.x + ca * ink, tip.y + sa * ink}, {rPt.x - px * ink, rPt.y - py * ink}, Palette::INK);
    DrawCircleV(mid, width * 0.85f + ink, Palette::INK);

    // Underside shadow half + sunlit top half
    DrawCircleV(mid, width * 0.84f, darkCol);
    DrawTri(root, lPt, tip, topCol);
    DrawTri(root, tip, rPt, darkCol);

    // Central leaf vein + tiny side branches
    DrawLineEx({root.x + ca * length * 0.12f, root.y + sa * length * 0.12f},
               {root.x + ca * length * 0.82f, root.y + sa * length * 0.82f},
               1.6f * scale, veinCol);
}

// Curved organic stem + lush dual leaf base
void DrawStemAndBaseLeaves(Vector2 root, Vector2 headAnchor, float s,
                           Color stemCol, Color stemDark, Color leafTop, Color leafDark, float sway) {
    // 4 curved leafy base fronds
    DrawLeaf({root.x - 2.0f * s, root.y}, PI * 0.86f + sway * 0.08f, 20.0f * s, 6.2f * s,
             leafTop, leafDark, Mix(leafTop, WHITE, 0.35f), s);
    DrawLeaf({root.x + 2.0f * s, root.y}, PI * 0.14f - sway * 0.08f, 20.0f * s, 6.2f * s,
             leafTop, leafDark, Mix(leafTop, WHITE, 0.35f), s);
    DrawLeaf({root.x - 1.0f * s, root.y + 1.5f * s}, PI * 1.12f + sway * 0.05f, 15.0f * s, 4.8f * s,
             leafDark, Mix(leafDark, Palette::INK, 0.25f), leafTop, s);
    DrawLeaf({root.x + 1.0f * s, root.y + 1.5f * s}, -PI * 0.12f - sway * 0.05f, 15.0f * s, 4.8f * s,
             leafDark, Mix(leafDark, Palette::INK, 0.25f), leafTop, s);

    // Organic curved S-stem (quadratic curve sampled in 4 smooth segments)
    Vector2 ctrl{(root.x + headAnchor.x) * 0.5f - 5.5f * s + sway * 1.6f,
                 (root.y + headAnchor.y) * 0.5f};
    auto evalQ = [&](float t) -> Vector2 {
        float u = 1.0f - t;
        return {
            u * u * root.x + 2.0f * u * t * ctrl.x + t * t * headAnchor.x,
            u * u * root.y + 2.0f * u * t * ctrl.y + t * t * headAnchor.y
        };
    };

    const int segs = 5;
    for (int i = 0; i < segs; ++i) {
        Vector2 a = evalQ(static_cast<float>(i) / segs);
        Vector2 b = evalQ(static_cast<float>(i + 1) / segs);
        DrawLineEx(a, b, 8.0f * s, Palette::INK);
    }
    for (int i = 0; i < segs; ++i) {
        Vector2 a = evalQ(static_cast<float>(i) / segs);
        Vector2 b = evalQ(static_cast<float>(i + 1) / segs);
        DrawLineEx(a, b, 5.2f * s, stemDark);
        DrawLineEx({a.x - 0.9f * s, a.y}, {b.x - 0.9f * s, b.y}, 2.8f * s, stemCol);
    }
}

// Expressive glossy cartoon eye with natural blinking
void DrawExpressiveEye(Vector2 pos, float rx, float ry, float blinkAmt,
                       Color sclera, Color pupilCol, Color lidCol, float lookX, float lookY, float s) {
    if (blinkAmt > 0.72f) {
        // Closed happy curved eyelid line
        DrawLineEx({pos.x - rx, pos.y}, {pos.x, pos.y + 1.8f * s}, 2.3f * s, Palette::INK);
        DrawLineEx({pos.x, pos.y + 1.8f * s}, {pos.x + rx, pos.y}, 2.3f * s, Palette::INK);
        return;
    }
    float openScale = std::max(0.18f, 1.0f - blinkAmt * 0.85f);
    float curRy = ry * openScale;
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), rx + 1.6f * s, curRy + 1.6f * s, Palette::INK);
    DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y), rx, curRy, sclera);

    // Pupil + double specular catchlight
    float pr = std::min(rx, curRy) * 0.54f;
    Vector2 pp{pos.x + lookX, pos.y + lookY * openScale};
    DrawCircleV(pp, std::max(1.2f * s, pr), pupilCol);
    if (openScale > 0.45f) {
        DrawCircleV({pp.x - pr * 0.35f, pp.y - pr * 0.42f}, std::max(1.0f * s, pr * 0.42f), WHITE);
        DrawCircleV({pp.x + pr * 0.38f, pp.y + pr * 0.32f}, std::max(0.6f * s, pr * 0.20f), ColorAlpha(WHITE, 0.75f));
    }

    // Partial top eyelid droop during blink transition
    if (blinkAmt > 0.15f) {
        DrawRectangle(static_cast<int>(pos.x - rx - 1.0f * s), static_cast<int>(pos.y - ry - 1.5f * s),
                      static_cast<int>((rx + 1.0f * s) * 2.0f), static_cast<int>(ry * blinkAmt * 1.4f), lidCol);
        DrawLineEx({pos.x - rx, pos.y - curRy * 0.4f}, {pos.x + rx, pos.y - curRy * 0.4f}, 1.8f * s, Palette::INK);
    }
}

// Sculpted Peashooter family core renderer (used by Peashooter, SnowPea, Repeater, GatlingPea,
// SnowRepeater, CherryPeashooter, FlamePeashooter, PeaSunflower!)
struct PeaStyle {
    Color headBase;
    Color headDark;
    Color headLight;
    Color rimHighlight;
    Color snoutInside;
    Color leafTop;
    Color leafDark;
    Color eyeSclera;
    Color eyePupil;
    bool angryBrow = false;
    bool iceSpikes = false;
    bool doubleIceSpikes = false;
    bool tripleLeafCrest = false;
    bool cherryStem = false;
    bool flameCrown = false;
    bool militaryHelmet = false;
    bool gatlingMuzzle = false;
    bool sunHalo = false;
    bool frostMist = false;
    Color helmetBase = {74, 114, 62, 255};
    Color helmetLight = {104, 148, 86, 255};
    Color helmetRim = {52, 82, 44, 255};
    Color cuffCol = {54, 70, 62, 255};
};

void DrawPeaFamily(const PlantRenderParams& pr, const PeaStyle& st, float blinkAmt, float hurtTint) {
    float s = pr.scale;
    float sway = std::sin(pr.animPhase) * 2.6f * s;
    float bob = std::cos(pr.animPhase * 2.0f) * 1.3f * s;

    // Recoil kickback + cheek puff when shooting!
    float recoilWave = std::sin(pr.recoil * PI);
    float kickX = -recoilWave * 5.2f * s;
    float headStretchX = 1.0f - recoilWave * 0.10f;
    float headStretchY = 1.0f + recoilWave * 0.12f;

    Vector2 root{pr.center.x - 1.0f * s, pr.center.y + 22.0f * s};
    Vector2 hc{pr.center.x - 3.0f * s + sway + kickX, pr.center.y - 9.0f * s + bob};

    Color hBase = Mix(st.headBase, WHITE, hurtTint * 0.5f);
    Color hDark = Mix(st.headDark, WHITE, hurtTint * 0.35f);
    Color hLight = Mix(st.headLight, WHITE, hurtTint * 0.4f);

    // Optional soft aura behind special fusion/ice shooters
    if (st.iceSpikes || st.frostMist) {
        DrawCircleGradient(static_cast<int>(hc.x + 4.0f * s), static_cast<int>(hc.y), 27.0f * s,
                           ColorAlpha({126, 232, 255, 255}, 0.24f), ColorAlpha({126, 232, 255, 255}, 0.0f));
    }
    if (st.flameCrown) {
        float fl = std::sin(pr.animPhase * 4.5f) * 3.0f * s;
        DrawCircleGradient(static_cast<int>(hc.x), static_cast<int>(hc.y), 30.0f * s,
                           ColorAlpha({255, 136, 38, 255}, 0.34f), ColorAlpha({255, 136, 38, 255}, 0.0f));
        // Layered flickering fire mane behind head
        DrawTri({hc.x - 30.0f * s, hc.y - 10.0f * s + fl},
                     {hc.x - 8.0f * s, hc.y + 6.0f * s},
                     {hc.x - 8.0f * s, hc.y - 22.0f * s}, Palette::INK);
        DrawTri({hc.x - 27.0f * s, hc.y - 10.0f * s + fl},
                     {hc.x - 9.0f * s, hc.y + 4.0f * s},
                     {hc.x - 9.0f * s, hc.y - 19.0f * s}, {255, 92, 28, 255});
        DrawTri({hc.x - 24.0f * s, hc.y - 20.0f * s - fl * 0.7f},
                     {hc.x - 4.0f * s, hc.y - 4.0f * s},
                     {hc.x + 2.0f * s, hc.y - 22.0f * s}, {255, 178, 46, 255});
        DrawTri({hc.x - 19.0f * s, hc.y - 11.0f * s + fl * 0.6f},
                     {hc.x - 8.0f * s, hc.y - 2.0f * s},
                     {hc.x - 6.0f * s, hc.y - 14.0f * s}, {255, 242, 132, 255});
    }

    // Base leaves + organic curved stem
    DrawStemAndBaseLeaves(root, {hc.x - 2.0f * s, hc.y + 11.0f * s}, s,
                          st.leafTop, st.leafDark, st.leafTop, st.leafDark, sway / std::max(0.1f, s));

    // Optional golden Sunflower petal halo behind PeaSunflower!
    if (st.sunHalo) {
        if (pr.sunGlow > 0.05f) {
            DrawCircleGradient(static_cast<int>(hc.x), static_cast<int>(hc.y), (28.0f + pr.sunGlow * 10.0f) * s,
                               ColorAlpha({255, 232, 92, 255}, 0.45f * pr.sunGlow),
                               ColorAlpha({255, 232, 92, 255}, 0.0f));
        }
        float rot = std::sin(pr.animPhase * 0.65f) * 0.10f;
        for (int i = 0; i < 12; ++i) {
            float a = (static_cast<float>(i) / 12.0f) * 2.0f * PI + rot;
            DrawPetal(hc, a, 16.5f * s, 8.5f * s, 4.6f * s,
                      {255, 214, 54, 255}, {232, 158, 28, 255}, {255, 246, 156, 255}, Palette::INK, 1.5f * s);
        }
    }

    // Back-of-head crest (leaf / triple sharp leaves / crystal ice spikes / cherry stem)
    if (st.iceSpikes) {
        // 3 sculpted translucent ice crystal spikes jutting from back of head!
        auto drawSpike = [&](Vector2 tip, Vector2 b1, Vector2 b2, Color col, Color hi) {
            DrawTri({tip.x - 1.8f * s, tip.y}, b1, b2, Palette::INK);
            DrawTri(tip, {b1.x + 1.0f * s, b1.y - 1.0f * s}, {b2.x + 1.0f * s, b2.y + 1.0f * s}, col);
            Vector2 mid{(b1.x + b2.x) * 0.5f, (b1.y + b2.y) * 0.5f};
            DrawTri(tip, b1, mid, hi);
        };
        drawSpike({hc.x - 28.0f * s, hc.y - 14.0f * s}, {hc.x - 10.0f * s, hc.y - 14.0f * s},
                  {hc.x - 13.0f * s, hc.y - 4.0f * s}, {132, 224, 255, 255}, {226, 250, 255, 255});
        drawSpike({hc.x - 31.0f * s, hc.y - 1.0f * s}, {hc.x - 12.0f * s, hc.y - 6.0f * s},
                  {hc.x - 12.0f * s, hc.y + 5.0f * s}, {108, 208, 252, 255}, {214, 246, 255, 255});
        drawSpike({hc.x - 24.0f * s, hc.y + 10.0f * s}, {hc.x - 11.0f * s, hc.y + 2.0f * s},
                  {hc.x - 9.0f * s, hc.y + 11.0f * s}, {122, 218, 255, 255}, {204, 242, 255, 255});
        if (st.doubleIceSpikes) {
            drawSpike({hc.x - 16.0f * s, hc.y - 24.0f * s}, {hc.x - 5.0f * s, hc.y - 15.0f * s},
                      {hc.x - 12.0f * s, hc.y - 12.0f * s}, {182, 240, 255, 255}, WHITE);
        }
    } else if (st.tripleLeafCrest) {
        // Fierce 3-leaf Repeater crest behind head!
        DrawLeaf({hc.x - 10.0f * s, hc.y - 8.0f * s}, PI * 1.18f, 17.0f * s, 5.2f * s,
                 st.leafTop, st.leafDark, st.headLight, s);
        DrawLeaf({hc.x - 11.0f * s, hc.y - 1.0f * s}, PI * 0.98f, 19.0f * s, 5.5f * s,
                 st.leafTop, st.leafDark, st.headLight, s);
        DrawLeaf({hc.x - 10.0f * s, hc.y + 5.0f * s}, PI * 0.78f, 15.0f * s, 4.6f * s,
                 st.leafDark, Mix(st.leafDark, Palette::INK, 0.2f), st.leafTop, s);
    } else if (st.cherryStem) {
        // Arched cherry twin stem + tiny sparking fuse!
        Vector2 stemTop{hc.x - 12.0f * s, hc.y - 28.0f * s};
        DrawLineEx({hc.x - 4.0f * s, hc.y - 14.0f * s}, stemTop, 5.0f * s, Palette::INK);
        DrawLineEx({hc.x - 4.0f * s, hc.y - 14.0f * s}, stemTop, 2.8f * s, {78, 194, 68, 255});
        DrawLeaf(stemTop, -0.35f, 13.0f * s, 4.2f * s, {96, 212, 74, 255}, {52, 148, 48, 255}, {178, 244, 142, 255}, s);
        float sp = 0.6f + 0.4f * std::fabs(std::sin(pr.animPhase * 6.0f));
        DrawCircleV({stemTop.x - 2.0f * s, stemTop.y - 2.0f * s}, 4.5f * s * sp, {255, 224, 76, 255});
    } else if (!st.flameCrown) {
        // Classic Peashooter single curved back leaf
        DrawLeaf({hc.x - 11.0f * s, hc.y - 4.0f * s}, PI * 1.08f, 16.0f * s, 5.4f * s,
                 st.leafTop, st.leafDark, st.headLight, s);
    }

    // Trumpet Snout (tapered neck + flared thick lip!)
    float snoutW = (17.5f + recoilWave * 3.8f) * s;
    float snoutH = (13.0f + recoilWave * 2.2f) * s;
    float snoutX = hc.x + 8.5f * s;
    float snoutY = hc.y - snoutH * 0.5f;

    // Tapered bridge from head to lip
    DrawRectangleRounded({snoutX - 2.0f * s, snoutY + 1.2f * s, snoutW, snoutH - 2.4f * s}, 0.32f, 6, hDark);
    DrawRectangleRounded({snoutX - 2.0f * s, snoutY + 1.2f * s, snoutW, (snoutH - 2.4f * s) * 0.68f}, 0.32f, 6, hBase);
    DrawRectangleRoundedLinesEx({snoutX - 2.0f * s, snoutY + 1.2f * s, snoutW, snoutH - 2.4f * s}, 0.32f, 6, 2.2f * s, Palette::INK);

    // Flared trumpet lip rim at the front
    Vector2 lipC{snoutX + snoutW - 1.5f * s, hc.y};
    float lipRx = (6.4f + recoilWave * 1.4f) * s;
    float lipRy = (9.6f + recoilWave * 2.0f) * s;
    DrawEllipse(static_cast<int>(lipC.x), static_cast<int>(lipC.y), lipRx + 2.2f * s, lipRy + 2.2f * s, Palette::INK);
    DrawEllipse(static_cast<int>(lipC.x), static_cast<int>(lipC.y), lipRx, lipRy, hBase);
    DrawEllipse(static_cast<int>(lipC.x - 1.0f * s), static_cast<int>(lipC.y - 2.5f * s), lipRx * 0.55f, lipRy * 0.35f, hLight);
    // Dark hollow muzzle opening inside trumpet lip
    DrawEllipse(static_cast<int>(lipC.x + 1.3f * s), static_cast<int>(lipC.y), lipRx * 0.56f, lipRy * 0.64f, st.snoutInside);

    // Gatling Pea 4-barrel tactical muzzle collar!
    if (st.gatlingMuzzle) {
        Rectangle cuff{lipC.x - 5.5f * s, hc.y - 10.8f * s, 11.5f * s, 21.6f * s};
        DrawRectangleRounded(cuff, 0.30f, 4, st.cuffCol);
        DrawRectangleRounded({cuff.x + 1.5f * s, cuff.y + 2.0f * s, cuff.width * 0.45f, cuff.height - 4.0f * s},
                             0.25f, 4, Mix(st.cuffCol, WHITE, 0.28f));
        DrawRectangleRoundedLinesEx(cuff, 0.30f, 4, 2.0f * s, Palette::INK);
        // 4 dark steel barrel bores
        for (int b = 0; b < 4; ++b) {
            float by = hc.y - 6.6f * s + b * 4.4f * s;
            DrawCircleV({cuff.x + cuff.width - 1.2f * s, by}, 2.4f * s, Palette::INK);
            DrawCircleV({cuff.x + cuff.width - 1.6f * s, by}, 1.2f * s, st.snoutInside);
        }
    }

    // Soft cold vapor mist puffing from Snow Pea / SnowRepeater muzzle
    if (st.frostMist) {
        float drift = std::fmod(pr.animPhase * 0.5f, 1.0f);
        Vector2 m1{lipC.x + (7.0f + drift * 12.0f) * s, lipC.y - drift * 4.0f * s};
        DrawCircleV(m1, (4.2f - drift * 2.0f) * s, ColorAlpha({216, 248, 255, 255}, 0.48f * (1.0f - drift)));
    }

    // Main Sculpted Organic Head (3-tone cel-shading: base + shadow crescent + glossy highlight)
    float hRx = 16.5f * s * headStretchX;
    float hRy = 15.8f * s * headStretchY;
    DrawEllipse(static_cast<int>(hc.x), static_cast<int>(hc.y), hRx + 2.4f * s, hRy + 2.4f * s, Palette::INK);
    DrawEllipse(static_cast<int>(hc.x), static_cast<int>(hc.y), hRx, hRy, hDark);
    DrawEllipse(static_cast<int>(hc.x - 1.2f * s), static_cast<int>(hc.y - 1.4f * s), hRx * 0.90f, hRy * 0.88f, hBase);
    // Warm sunlit specular highlight on upper-left dome
    DrawEllipse(static_cast<int>(hc.x - 5.2f * s), static_cast<int>(hc.y - 6.5f * s), hRx * 0.36f, hRy * 0.24f,
                ColorAlpha(st.rimHighlight, 0.52f));

    // Puffed shooting cheek highlight during recoil!
    if (recoilWave > 0.12f) {
        DrawCircleV({hc.x + 5.5f * s, hc.y + 4.5f * s}, 5.5f * s * recoilWave, ColorAlpha(hLight, 0.65f));
    }

    // Expressive Blinking Eyes (large forward eye + smaller far-side depth eye)
    DrawExpressiveEye({hc.x + 4.2f * s, hc.y - 3.2f * s}, 4.5f * s, 5.0f * s, blinkAmt,
                      st.eyeSclera, st.eyePupil, hBase, 1.0f * s, -0.3f * s, s);
    DrawExpressiveEye({hc.x + 11.2f * s, hc.y - 3.6f * s}, 2.8f * s, 3.8f * s, blinkAmt,
                      st.eyeSclera, st.eyePupil, hBase, 0.7f * s, -0.2f * s, s);

    // Fierce furrowed eyebrows for Repeater, GatlingPea, SnowRepeater, CherryPeashooter, FlamePeashooter!
    if (st.angryBrow) {
        DrawLineEx({hc.x - 1.5f * s, hc.y - 10.2f * s}, {hc.x + 9.2f * s, hc.y - 6.8f * s}, 3.2f * s, Palette::INK);
        DrawLineEx({hc.x + 9.2f * s, hc.y - 6.8f * s}, {hc.x + 14.5f * s, hc.y - 9.0f * s}, 2.4f * s, Palette::INK);
    }

    // Riveted Combat Helmet (Olive for GatlingPea, Crimson for GatlingCherry, Frost for GatlingSnow, Molten for GatlingBlaze!)
    if (st.militaryHelmet) {
        // Chin strap
        DrawLineEx({hc.x - 5.0f * s, hc.y - 3.0f * s}, {hc.x - 1.0f * s, hc.y + 13.5f * s}, 2.4f * s, {78, 52, 34, 255});
        // Helmet dome
        DrawCircleSector({hc.x - 0.5f * s, hc.y - 3.5f * s}, 18.8f * s, 188.0f, 354.0f, 16, Palette::INK);
        DrawCircleSector({hc.x - 0.5f * s, hc.y - 3.5f * s}, 16.5f * s, 190.0f, 352.0f, 16, st.helmetBase);
        DrawCircleSector({hc.x - 2.0f * s, hc.y - 5.0f * s}, 13.2f * s, 200.0f, 315.0f, 12, st.helmetLight);
        // Helmet rim band + metallic rivet
        DrawLineEx({hc.x - 17.5f * s, hc.y - 4.2f * s}, {hc.x + 16.5f * s, hc.y - 4.2f * s}, 4.0f * s, Palette::INK);
        DrawLineEx({hc.x - 16.5f * s, hc.y - 4.2f * s}, {hc.x + 15.5f * s, hc.y - 4.2f * s}, 2.2f * s, st.helmetRim);
        DrawCircleV({hc.x - 7.5f * s, hc.y - 10.5f * s}, 2.3f * s, Mix(st.helmetLight, WHITE, 0.55f));
    }
}

// Detailed Hand-Painted Sunflower (used by Sunflower & TwinSunflower!)
void DrawSunflowerCore(Vector2 center, float s, float animPhase, float recoil,
                       float sunGlow, float blinkAmt, float hurtTint) {
    float sway = std::sin(animPhase) * 2.8f * s;
    float bob = std::cos(animPhase * 2.0f) * 1.3f * s;
    float puff = 1.0f + std::sin(recoil * PI) * 0.14f;

    Vector2 root{center.x, center.y + 22.0f * s};
    Vector2 fc{center.x + sway, center.y - 8.5f * s + bob};

    // Warm golden charge aura when about to produce Sun!
    if (sunGlow > 0.04f) {
        float auraR = (28.0f + sunGlow * 12.0f) * s;
        DrawCircleGradient(static_cast<int>(fc.x), static_cast<int>(fc.y), auraR,
                           ColorAlpha({255, 236, 108, 255}, 0.52f * sunGlow),
                           ColorAlpha({255, 236, 108, 255}, 0.0f));
    }

    // Lush stem + veined leaves
    DrawStemAndBaseLeaves(root, {fc.x, fc.y + 11.0f * s}, s,
                          {98, 206, 72, 255}, {58, 146, 46, 255},
                          {92, 202, 68, 255}, {54, 142, 46, 255}, sway / std::max(0.1f, s));

    // Layer 1 (Back): 12 warm amber-gold petals
    float rot = std::sin(animPhase * 0.65f) * 0.12f;
    Color backFill = Mix({244, 178, 34, 255}, {255, 244, 162, 255}, sunGlow * 0.45f);
    Color backShade = {196, 122, 18, 255};
    for (int i = 0; i < 12; ++i) {
        float a = (static_cast<float>(i) / 12.0f) * 2.0f * PI + rot + (PI / 12.0f);
        DrawPetal(fc, a, 14.5f * s * puff, 9.5f * s * puff, 4.9f * s * puff,
                  backFill, backShade, {255, 224, 96, 255}, Palette::INK, 1.5f * s);
    }

    // Layer 2 (Front): 12 bright sunlit golden petals
    Color frontFill = Mix({255, 218, 56, 255}, {255, 250, 194, 255}, sunGlow * 0.55f + hurtTint * 0.3f);
    Color frontShade = {236, 168, 30, 255};
    for (int i = 0; i < 12; ++i) {
        float a = (static_cast<float>(i) / 12.0f) * 2.0f * PI + rot;
        DrawPetal(fc, a, 13.8f * s * puff, 9.2f * s * puff, 4.7f * s * puff,
                  frontFill, frontShade, {255, 248, 172, 255}, Palette::INK, 1.5f * s);
    }

    // Textured brown sunflower seed-disc face (3-tone shaded!)
    float fr = 13.4f * s * puff;
    Color faceBase = Mix({146, 86, 40, 255}, {212, 146, 72, 255}, sunGlow * 0.38f + hurtTint * 0.35f);
    Color faceDark = {104, 58, 26, 255};
    DrawCircleV(fc, fr + 2.0f * s, Palette::INK);
    DrawCircleV(fc, fr, faceDark);
    DrawCircleV({fc.x - 0.8f * s, fc.y - 1.0f * s}, fr * 0.90f, faceBase);
    // Subtle seed-disc texture ring dots
    for (int d = 0; d < 8; ++d) {
        float a = d * (PI * 0.25f);
        DrawCircleV({fc.x + std::cos(a) * fr * 0.72f, fc.y + std::sin(a) * fr * 0.72f},
                    1.1f * s, ColorAlpha(faceDark, 0.45f));
    }
    // Warm brow highlight
    DrawEllipse(static_cast<int>(fc.x - 3.2f * s), static_cast<int>(fc.y - 6.8f * s), 5.2f * s, 2.4f * s,
                ColorAlpha({244, 188, 118, 255}, 0.42f));

    // Rosy joyful cheeks
    DrawEllipse(static_cast<int>(fc.x - 7.4f * s), static_cast<int>(fc.y + 1.8f * s), 3.0f * s, 1.8f * s,
                ColorAlpha({255, 132, 146, 255}, 0.65f));
    DrawEllipse(static_cast<int>(fc.x + 7.4f * s), static_cast<int>(fc.y + 1.8f * s), 3.0f * s, 1.8f * s,
                ColorAlpha({255, 132, 146, 255}, 0.65f));

    // Expressive Blinking Eyes
    DrawExpressiveEye({fc.x - 4.4f * s, fc.y - 2.4f * s}, 2.6f * s, 3.1f * s, blinkAmt,
                      {255, 250, 240, 255}, Palette::INK, faceBase, 0.4f * s, 0.0f, s);
    DrawExpressiveEye({fc.x + 4.4f * s, fc.y - 2.4f * s}, 2.6f * s, 3.1f * s, blinkAmt,
                      {255, 250, 240, 255}, Palette::INK, faceBase, 0.4f * s, 0.0f, s);

    // Cheerful curved storybook smile (opens slightly wider when emitting Sun!)
    if (sunGlow > 0.55f || recoil > 0.2f) {
        DrawCircleSector({fc.x, fc.y + 2.2f * s}, 5.2f * s, 12.0f, 168.0f, 10, Palette::INK);
        DrawCircleSector({fc.x, fc.y + 2.2f * s}, 3.6f * s, 18.0f, 162.0f, 10, {226, 98, 104, 255});
    } else {
        DrawLineEx({fc.x - 5.2f * s, fc.y + 3.0f * s}, {fc.x - 1.8f * s, fc.y + 5.8f * s}, 2.0f * s, Palette::INK);
        DrawLineEx({fc.x - 1.8f * s, fc.y + 5.8f * s}, {fc.x + 1.8f * s, fc.y + 5.8f * s}, 2.0f * s, Palette::INK);
        DrawLineEx({fc.x + 1.8f * s, fc.y + 5.8f * s}, {fc.x + 5.2f * s, fc.y + 3.0f * s}, 2.0f * s, Palette::INK);
    }
}

// Sculpted 3-Stage Damage Wall-Nut Core (used by WallNut, PeaNut, SunNut, FrostNut, CherryNut, JalapenoNut, PotatoNut!)
struct NutStyle {
    Color shellBase;
    Color shellDark;
    Color shellLight;
    Color crackCol;
    Color eyeSclera;
    bool angryDefault = false;
    bool frostCrown = false;
    bool cherryStem = false;
    bool flameCrown = false;
    bool potatoAntenna = false;
    bool sunPetals = false;
    bool peaSnout = false;
};

void DrawWallNutFamily(const PlantRenderParams& pr, const NutStyle& st, float blinkAmt, float hurtTint) {
    float s = pr.scale;
    // Slight nervous tremble when critically damaged (<34% HP)!
    float tremble = (pr.hpRatio < 0.34f && !pr.isPreview) ? (std::sin(pr.animPhase * 8.5f) * 1.4f * s) : 0.0f;
    float sway = std::sin(pr.animPhase * 0.75f) * 1.6f * s + tremble;
    float bob = std::cos(pr.animPhase * 1.5f) * 0.8f * s;
    Vector2 nc{pr.center.x + sway, pr.center.y - 1.0f * s + bob};

    Color base = Mix(st.shellBase, WHITE, hurtTint * 0.45f);
    Color dark = Mix(st.shellDark, WHITE, hurtTint * 0.30f);
    Color light = Mix(st.shellLight, WHITE, hurtTint * 0.35f);

    // Optional Fusion back decorations (SunNut petals / FrostNut aura / JalapenoNut flame / PotatoNut antenna)
    if (st.frostCrown) {
        DrawCircleGradient(static_cast<int>(nc.x), static_cast<int>(nc.y), 33.0f * s,
                           ColorAlpha({118, 228, 255, 255}, 0.28f), ColorAlpha({118, 228, 255, 255}, 0.0f));
    }
    if (st.sunPetals) {
        if (pr.sunGlow > 0.05f) {
            DrawCircleGradient(static_cast<int>(nc.x), static_cast<int>(nc.y), (34.0f + pr.sunGlow * 8.0f) * s,
                               ColorAlpha({255, 232, 92, 255}, 0.45f * pr.sunGlow),
                               ColorAlpha({255, 232, 92, 255}, 0.0f));
        }
        float rot = std::sin(pr.animPhase * 0.5f) * 0.08f;
        for (int i = 0; i < 12; ++i) {
            float a = (static_cast<float>(i) / 12.0f) * 2.0f * PI + rot;
            DrawPetal(nc, a, 22.0f * s, 8.2f * s, 4.6f * s,
                      {255, 214, 54, 255}, {232, 158, 28, 255}, {255, 246, 162, 255}, Palette::INK, 1.5f * s);
        }
    }
    if (st.flameCrown) {
        float fl = std::sin(pr.animPhase * 5.2f) * 3.0f * s;
        DrawCircleGradient(static_cast<int>(nc.x), static_cast<int>(nc.y - 10.0f * s), 32.0f * s,
                           ColorAlpha({255, 134, 38, 255}, 0.32f), ColorAlpha({255, 134, 38, 255}, 0.0f));
        DrawTri({nc.x - 14.0f * s, nc.y - 18.0f * s}, {nc.x + fl, nc.y - 42.0f * s},
                     {nc.x + 14.0f * s, nc.y - 18.0f * s}, Palette::INK);
        DrawTri({nc.x - 11.5f * s, nc.y - 19.0f * s}, {nc.x + fl, nc.y - 39.0f * s},
                     {nc.x + 11.5f * s, nc.y - 19.0f * s}, {255, 112, 32, 255});
        DrawTri({nc.x - 6.5f * s, nc.y - 20.0f * s}, {nc.x + fl * 0.6f, nc.y - 33.0f * s},
                     {nc.x + 6.5f * s, nc.y - 20.0f * s}, {255, 232, 92, 255});
    }
    if (st.cherryStem) {
        Vector2 top{nc.x + 9.0f * s, nc.y - 38.0f * s};
        DrawLineEx({nc.x, nc.y - 23.0f * s}, top, 5.2f * s, Palette::INK);
        DrawLineEx({nc.x, nc.y - 23.0f * s}, top, 2.8f * s, {78, 198, 68, 255});
        DrawLeaf(top, 0.32f, 13.0f * s, 4.4f * s, {96, 214, 74, 255}, {52, 148, 48, 255}, {178, 244, 144, 255}, s);
    }
    if (st.potatoAntenna) {
        Vector2 antTop{nc.x, nc.y - 37.0f * s};
        DrawLineEx({nc.x, nc.y - 22.0f * s}, antTop, 4.2f * s, Palette::INK);
        DrawLineEx({nc.x, nc.y - 22.0f * s}, antTop, 2.0f * s, {146, 154, 166, 255});
        bool lit = std::sin(pr.animPhase * 4.2f) > 0.0f;
        if (lit) {
            DrawCircleGradient(static_cast<int>(antTop.x), static_cast<int>(antTop.y), 14.0f * s,
                               ColorAlpha({255, 62, 54, 255}, 0.55f), ColorAlpha({255, 62, 54, 255}, 0.0f));
        }
        DrawCircleV(antTop, 6.2f * s, Palette::INK);
        DrawCircleV(antTop, 4.6f * s, lit ? Color{255, 68, 62, 255} : Color{162, 42, 42, 255});
        DrawCircleV({antTop.x - 1.4f * s, antTop.y - 1.4f * s}, 1.5f * s, WHITE);
    }

    // Organic Walnut Silhouette (slightly narrower top dome + fuller sturdy lower belly!)
    // Ink contour
    DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 4.5f * s), 22.8f * s, 21.8f * s, Palette::INK);
    DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y - 6.0f * s), 19.6f * s, 19.5f * s, Palette::INK);

    // Dark lower shell shade
    DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 4.5f * s), 20.4f * s, 19.4f * s, dark);
    DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y - 6.0f * s), 17.2f * s, 17.2f * s, dark);

    // Rich midtone walnut fill (shifted slightly up-left for 3D volume)
    DrawEllipse(static_cast<int>(nc.x - 1.2f * s), static_cast<int>(nc.y + 3.0f * s), 18.6f * s, 17.8f * s, base);
    DrawEllipse(static_cast<int>(nc.x - 1.0f * s), static_cast<int>(nc.y - 6.5f * s), 16.0f * s, 16.0f * s, base);

    // Warm top-left rim light + subtle fibrous walnut shell grain & natural freckles
    DrawEllipse(static_cast<int>(nc.x - 7.5f * s), static_cast<int>(nc.y - 12.0f * s), 6.5f * s, 9.5f * s,
                ColorAlpha(light, 0.48f));
    DrawLineEx({nc.x - 11.0f * s, nc.y + 10.0f * s}, {nc.x - 6.0f * s, nc.y + 16.0f * s}, 1.4f * s, ColorAlpha(dark, 0.45f));
    DrawLineEx({nc.x + 10.0f * s, nc.y + 8.0f * s}, {nc.x + 6.5f * s, nc.y + 15.0f * s}, 1.4f * s, ColorAlpha(dark, 0.45f));
    DrawCircleV({nc.x - 12.5f * s, nc.y + 4.0f * s}, 1.6f * s, ColorAlpha(dark, 0.55f));
    DrawCircleV({nc.x + 12.0f * s, nc.y - 11.0f * s}, 1.5f * s, ColorAlpha(dark, 0.50f));
    DrawCircleV({nc.x - 2.0f * s, nc.y - 18.5f * s}, 1.4f * s, ColorAlpha(dark, 0.45f));

    // Ice crown spikes on FrostNut
    if (st.frostCrown) {
        DrawTri({nc.x - 11.0f * s, nc.y - 21.0f * s}, {nc.x - 1.0f * s, nc.y - 36.0f * s},
                     {nc.x + 9.0f * s, nc.y - 21.0f * s}, Palette::INK);
        DrawTri({nc.x - 9.0f * s, nc.y - 21.0f * s}, {nc.x - 1.0f * s, nc.y - 33.5f * s},
                     {nc.x + 7.0f * s, nc.y - 21.0f * s}, {174, 238, 255, 255});
        DrawTri({nc.x - 9.0f * s, nc.y - 21.0f * s}, {nc.x - 1.0f * s, nc.y - 33.5f * s},
                     {nc.x - 1.0f * s, nc.y - 21.0f * s}, WHITE);
    }

    // 3-STAGE WALL-NUT DAMAGE STATES (ala PvZ asli!)
    // Stage 2 (66% - 34% HP): Shell cracks + cute criss-cross bandage plaster on forehead
    if (pr.hpRatio <= 0.66f) {
        // Forehead crack branching down
        DrawLineEx({nc.x + 7.0f * s, nc.y - 20.5f * s}, {nc.x + 4.0f * s, nc.y - 14.0f * s}, 2.1f * s, st.crackCol);
        DrawLineEx({nc.x + 4.0f * s, nc.y - 14.0f * s}, {nc.x + 8.5f * s, nc.y - 10.0f * s}, 1.7f * s, st.crackCol);
        // Side crack
        DrawLineEx({nc.x - 17.5f * s, nc.y + 4.0f * s}, {nc.x - 11.5f * s, nc.y + 7.5f * s}, 1.9f * s, st.crackCol);
        // Cute small tan bandage plaster on upper-left brow
        if (pr.hpRatio > 0.34f) {
            Rectangle b1{nc.x - 12.0f * s, nc.y - 18.0f * s, 10.5f * s, 4.2f * s};
            DrawRectangleRounded(b1, 0.4f, 4, {244, 224, 186, 255});
            DrawRectangleRoundedLinesEx(b1, 0.4f, 4, 1.3f * s, Palette::INK);
        }
    }
    // Stage 3 (< 34% HP): Deep jagged cracks + chipped zombie bite notch on right side!
    if (pr.hpRatio <= 0.34f) {
        DrawLineEx({nc.x - 10.5f * s, nc.y - 20.0f * s}, {nc.x - 6.0f * s, nc.y - 12.0f * s}, 2.3f * s, st.crackCol);
        DrawLineEx({nc.x - 6.0f * s, nc.y - 12.0f * s}, {nc.x - 11.0f * s, nc.y - 6.5f * s}, 1.8f * s, st.crackCol);
        DrawLineEx({nc.x + 2.0f * s, nc.y + 13.0f * s}, {nc.x + 6.5f * s, nc.y + 20.5f * s}, 2.1f * s, st.crackCol);
        // Chipped bite marks on right edge!
        DrawCircleV({nc.x + 19.5f * s, nc.y - 2.0f * s}, 5.4f * s, st.crackCol);
        DrawCircleV({nc.x + 18.0f * s, nc.y + 5.5f * s}, 4.5f * s, st.crackCol);
        DrawCircleV({nc.x + 20.5f * s, nc.y - 2.0f * s}, 3.6f * s, ColorAlpha(Palette::INK, 0.55f));
    }

    // Large soulful cartoon Wall-Nut eyes (asymmetric sizes ala PvZ!)
    float lookY = (pr.hpRatio <= 0.34f) ? -0.6f * s : 0.0f;
    DrawExpressiveEye({nc.x - 6.5f * s, nc.y - 4.2f * s}, 5.4f * s, 5.8f * s, blinkAmt,
                      st.eyeSclera, Palette::INK, base, 0.9f * s, lookY, s);
    DrawExpressiveEye({nc.x + 6.8f * s, nc.y - 4.6f * s}, 4.7f * s, 5.2f * s, blinkAmt,
                      st.eyeSclera, Palette::INK, base, 0.8f * s, lookY, s);

    // Glistening watery tears in Stage 3 (<34% HP)!
    if (pr.hpRatio <= 0.34f) {
        float tearDrop = std::fmod(pr.animPhase * 1.4f, 1.0f) * 4.5f * s;
        DrawCircleV({nc.x - 9.5f * s, nc.y + 2.0f * s + tearDrop}, 2.3f * s, {126, 222, 255, 255});
        DrawCircleV({nc.x + 9.5f * s, nc.y + 1.5f * s + (4.5f * s - tearDrop)}, 2.2f * s, {126, 222, 255, 255});
    }

    // Expressive eyebrows matching damage stage or aggressive fusion personality
    if (pr.hpRatio <= 0.34f) {
        // Sad worried upturned inner brows
        DrawLineEx({nc.x - 11.5f * s, nc.y - 10.0f * s}, {nc.x - 2.5f * s, nc.y - 12.8f * s}, 2.2f * s, Palette::INK);
        DrawLineEx({nc.x + 11.5f * s, nc.y - 10.0f * s}, {nc.x + 2.5f * s, nc.y - 12.8f * s}, 2.2f * s, Palette::INK);
    } else if (pr.hpRatio <= 0.66f) {
        // Concerned slightly angled brows
        DrawLineEx({nc.x - 11.0f * s, nc.y - 10.8f * s}, {nc.x - 2.5f * s, nc.y - 11.8f * s}, 2.1f * s, Palette::INK);
        DrawLineEx({nc.x + 11.0f * s, nc.y - 10.8f * s}, {nc.x + 2.5f * s, nc.y - 11.8f * s}, 2.1f * s, Palette::INK);
    } else if (st.angryDefault) {
        // Fierce CherryNut / JalapenoNut brows
        DrawLineEx({nc.x - 11.5f * s, nc.y - 11.5f * s}, {nc.x - 1.5f * s, nc.y - 8.5f * s}, 2.6f * s, Palette::INK);
        DrawLineEx({nc.x + 11.5f * s, nc.y - 11.5f * s}, {nc.x + 1.5f * s, nc.y - 8.5f * s}, 2.6f * s, Palette::INK);
    } else {
        // Calm friendly brows
        DrawLineEx({nc.x - 10.5f * s, nc.y - 11.4f * s}, {nc.x - 3.0f * s, nc.y - 12.2f * s}, 1.8f * s, ColorAlpha(Palette::INK, 0.72f));
        DrawLineEx({nc.x + 3.0f * s, nc.y - 12.2f * s}, {nc.x + 10.5f * s, nc.y - 11.4f * s}, 1.8f * s, ColorAlpha(Palette::INK, 0.72f));
    }

    // Mouth expression: PeaNut trumpet snout OR 3-stage Wall-Nut smile / worried / grimace!
    if (st.peaSnout) {
        float recoilWave = std::sin(pr.recoil * PI);
        Rectangle sn{nc.x + 8.0f * s - recoilWave * 2.5f * s, nc.y + 3.5f * s, (14.0f + recoilWave * 3.0f) * s, 11.5f * s};
        DrawRectangleRounded(sn, 0.35f, 4, {104, 212, 72, 255});
        DrawRectangleRoundedLinesEx(sn, 0.35f, 4, 2.0f * s, Palette::INK);
        DrawEllipse(static_cast<int>(sn.x + sn.width), static_cast<int>(sn.y + sn.height * 0.5f), 4.6f * s, 6.8f * s, Palette::INK);
        DrawEllipse(static_cast<int>(sn.x + sn.width + 0.8f * s), static_cast<int>(sn.y + sn.height * 0.5f), 2.5f * s, 4.4f * s, {24, 52, 22, 255});
        // Tiny leaf sprout on PeaNut head
        DrawLeaf({nc.x - 1.0f * s, nc.y - 23.0f * s}, -PI * 0.65f, 12.0f * s, 4.0f * s,
                 {104, 216, 74, 255}, {58, 152, 46, 255}, {182, 246, 146, 255}, s);
    } else if (pr.hpRatio > 0.66f) {
        // Confident gentle smile
        DrawLineEx({nc.x - 6.8f * s, nc.y + 7.5f * s}, {nc.x - 2.0f * s, nc.y + 10.2f * s}, 2.3f * s, Palette::INK);
        DrawLineEx({nc.x - 2.0f * s, nc.y + 10.2f * s}, {nc.x + 2.5f * s, nc.y + 10.2f * s}, 2.3f * s, Palette::INK);
        DrawLineEx({nc.x + 2.5f * s, nc.y + 10.2f * s}, {nc.x + 7.0f * s, nc.y + 7.2f * s}, 2.3f * s, Palette::INK);
    } else if (pr.hpRatio > 0.34f) {
        // Tense horizontal worried mouth
        DrawLineEx({nc.x - 5.5f * s, nc.y + 9.2f * s}, {nc.x, nc.y + 8.2f * s}, 2.2f * s, Palette::INK);
        DrawLineEx({nc.x, nc.y + 8.2f * s}, {nc.x + 5.5f * s, nc.y + 9.4f * s}, 2.2f * s, Palette::INK);
    } else {
        // Crying grimace open mouth
        DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 10.2f * s), 6.2f * s, 4.0f * s, Palette::INK);
        DrawEllipse(static_cast<int>(nc.x), static_cast<int>(nc.y + 10.6f * s), 4.6f * s, 2.4f * s, {146, 56, 56, 255});
    }
}

// Hand-painted Ice-shroom: glacial crystalline mushroom cap, frosty studs, snowy stem & stern brow
void DrawIceShroom(const PlantRenderParams& pr, float blinkAmt, float hurtTint) {
    float s = pr.scale;
    float pulse = 1.0f + 0.05f * std::sin(pr.animPhase * 4.5f);
    float vib = pr.isPreview ? 0.0f : (std::sin(pr.animPhase * 15.0f) * 1.1f * s);
    Vector2 c{pr.center.x + vib, pr.center.y + 4.0f * s};

    // Glacial frost aura glow
    DrawCircleGradient(static_cast<int>(c.x), static_cast<int>(c.y - 4.0f * s), 34.0f * s * pulse,
                       ColorAlpha({120, 224, 255, 255}, 0.36f), ColorAlpha({120, 224, 255, 255}, 0.0f));

    // Plump snowy mushroom stem
    Color stemBase = Mix({214, 240, 252, 255}, WHITE, hurtTint * 0.4f);
    Color stemDark = Mix({144, 198, 228, 255}, WHITE, hurtTint * 0.4f);
    Rectangle stem{c.x - 10.5f * s, c.y + 1.0f * s, 21.0f * s, 17.0f * s};
    DrawRectangleRounded(stem, 0.45f, 6, stemDark);
    DrawRectangleRounded({stem.x + 1.5f * s, stem.y, stem.width - 4.5f * s, stem.height - 2.0f * s}, 0.45f, 6, stemBase);
    DrawRectangleRoundedLinesEx(stem, 0.45f, 6, 2.2f * s, Palette::INK);

    // Glacial blue faceted mushroom dome cap
    Vector2 capC{c.x, c.y - 7.0f * s};
    Color capDark = Mix({44, 126, 206, 255}, WHITE, hurtTint * 0.4f);
    Color capMid  = Mix({84, 188, 248, 255}, WHITE, hurtTint * 0.4f);
    Color capHi   = Mix({182, 240, 255, 255}, WHITE, hurtTint * 0.4f);

    DrawEllipse(static_cast<int>(capC.x), static_cast<int>(capC.y), 25.5f * s * pulse, 18.5f * s * pulse, Palette::INK);
    DrawEllipse(static_cast<int>(capC.x), static_cast<int>(capC.y), 23.0f * s * pulse, 16.2f * s * pulse, capDark);
    DrawEllipse(static_cast<int>(capC.x - 1.5f * s), static_cast<int>(capC.y - 1.6f * s), 20.5f * s * pulse, 13.8f * s * pulse, capMid);
    DrawEllipse(static_cast<int>(capC.x - 6.5f * s), static_cast<int>(capC.y - 6.5f * s), 8.2f * s * pulse, 4.6f * s * pulse, capHi);

    // Crystalline ice-stud spots on cap
    DrawCircleV({capC.x - 11.5f * s, capC.y - 2.0f * s}, 4.2f * s, ColorAlpha(capHi, 0.85f));
    DrawCircleV({capC.x + 10.5f * s, capC.y - 4.5f * s}, 3.6f * s, ColorAlpha(capHi, 0.85f));
    DrawCircleV({capC.x + 2.5f * s, capC.y - 10.0f * s}, 3.0f * s, ColorAlpha(WHITE, 0.82f));

    // Tiny icy crystal spikes sprouting from top of cap
    DrawTri({capC.x - 3.5f * s, capC.y - 15.0f * s}, {capC.x + 3.5f * s, capC.y - 15.0f * s},
            {capC.x, capC.y - 25.0f * s}, Palette::INK);
    DrawTri({capC.x - 2.2f * s, capC.y - 15.2f * s}, {capC.x + 2.2f * s, capC.y - 15.2f * s},
            {capC.x, capC.y - 23.0f * s}, capHi);

    // Stern determined eyes on stem/lower cap
    float eyeY = c.y + 4.5f * s;
    float eyeH = std::max(1.2f * s, 3.8f * s * (1.0f - blinkAmt));
    DrawEllipse(static_cast<int>(c.x - 5.2f * s), static_cast<int>(eyeY), 3.2f * s, eyeH, Palette::INK);
    DrawEllipse(static_cast<int>(c.x + 5.2f * s), static_cast<int>(eyeY), 3.2f * s, eyeH, Palette::INK);
    if (blinkAmt < 0.6f) {
        DrawCircleV({c.x - 4.6f * s, eyeY - 0.8f * s}, 1.3f * s, {218, 248, 255, 255});
        DrawCircleV({c.x + 5.8f * s, eyeY - 0.8f * s}, 1.3f * s, {218, 248, 255, 255});
    }
    // Stern V-brows + grumpy cold frown
    DrawLineEx({c.x - 9.2f * s, eyeY - 4.8f * s}, {c.x - 1.5f * s, eyeY - 2.2f * s}, 2.4f * s, Palette::INK);
    DrawLineEx({c.x + 9.2f * s, eyeY - 4.8f * s}, {c.x + 1.5f * s, eyeY - 2.2f * s}, 2.4f * s, Palette::INK);
    DrawLineEx({c.x - 4.2f * s, eyeY + 6.5f * s}, {c.x + 4.2f * s, eyeY + 6.5f * s}, 2.0f * s, Palette::INK);
}

struct ChomperStyle {
    Color headBase = {152, 68, 206, 255};
    Color headDark = {98, 36, 146, 255};
    Color headLight = {206, 134, 248, 255};
    Color lipCol = {228, 122, 184, 255};
    Color mouthDark = {94, 18, 48, 255};
    Color spikeCol = {112, 204, 72, 255};
    bool hasPeaCannon = false;
    bool hasNutArmor = false;
    bool hasSunPetals = false;
    bool hasFrostSpikes = false;
    bool hasCherryFuse = false;
};

void DrawChomperFamily(const PlantRenderParams& pr, const ChomperStyle& st, float hurtTint) {
    float s = pr.scale;
    float sway = std::sin(pr.animPhase * 2.4f) * 2.4f * s;
    Vector2 root{pr.center.x, pr.center.y + 18.0f * s};
    float chewWobble = pr.isChewing ? (std::sin(pr.animPhase * 9.5f) * 3.2f * s) : 0.0f;
    Vector2 headC{pr.center.x + 3.0f * s + sway * 0.45f, pr.center.y - 6.0f * s + chewWobble * 0.35f};

    // Base leaves + curved leafy stem
    DrawStemAndBaseLeaves(root, {headC.x - 5.0f * s, headC.y + 10.0f * s}, s,
                          {86, 188, 62, 255}, {48, 128, 42, 255},
                          {102, 206, 72, 255}, {56, 142, 46, 255}, sway * 0.35f);

    // Optional Sun-Chomper golden petal collar behind head
    if (st.hasSunPetals) {
        for (int p = 0; p < 10; ++p) {
            float ang = static_cast<float>(p) * (2.0f * PI / 10.0f) + pr.animPhase * 0.4f;
            DrawPetal(headC, ang, 14.0f * s, 10.5f * s, 4.6f * s,
                      {255, 214, 48, 255}, {218, 152, 24, 255}, {255, 246, 162, 255}, Palette::INK, 1.4f * s);
        }
    }

    // Optional Frost-Chomper icy aura
    if (st.hasFrostSpikes) {
        DrawCircleGradient(static_cast<int>(headC.x), static_cast<int>(headC.y), 30.0f * s,
                           ColorAlpha({104, 224, 255, 255}, 0.32f), ColorAlpha({104, 224, 255, 255}, 0.0f));
    }

    // Spiky crest along back of Chomper head
    for (int k = 0; k < 4; ++k) {
        float ang = PI * (0.72f + k * 0.22f);
        Vector2 b1{headC.x + std::cos(ang - 0.16f) * 14.0f * s, headC.y + std::sin(ang - 0.16f) * 13.0f * s};
        Vector2 b2{headC.x + std::cos(ang + 0.16f) * 14.0f * s, headC.y + std::sin(ang + 0.16f) * 13.0f * s};
        Vector2 tip{headC.x + std::cos(ang) * 24.0f * s, headC.y + std::sin(ang) * 22.0f * s};
        DrawTri(b1, b2, tip, Palette::INK);
        DrawTri({b1.x * 0.82f + headC.x * 0.18f, b1.y * 0.82f + headC.y * 0.18f},
                {b2.x * 0.82f + headC.x * 0.18f, b2.y * 0.82f + headC.y * 0.18f},
                {tip.x * 0.90f + headC.x * 0.10f, tip.y * 0.90f + headC.y * 0.10f},
                st.hasFrostSpikes ? Color{158, 240, 255, 255} : st.spikeCol);
    }

    Color hb = Mix(st.headBase, WHITE, hurtTint * 0.45f);
    Color hd = Mix(st.headDark, WHITE, hurtTint * 0.45f);
    Color hl = Mix(st.headLight, WHITE, hurtTint * 0.45f);

    if (pr.isChewing) {
        // Puffed-cheek chewing state! Mouth tightly closed & bulging rhythmically
        float puff = 1.0f + 0.11f * std::sin(pr.animPhase * 11.0f);
        DrawEllipse(static_cast<int>(headC.x + 2.0f * s), static_cast<int>(headC.y), 21.0f * s * puff, 17.5f * s / puff, Palette::INK);
        DrawEllipse(static_cast<int>(headC.x + 2.0f * s), static_cast<int>(headC.y), 18.8f * s * puff, 15.2f * s / puff, hd);
        DrawEllipse(static_cast<int>(headC.x + 0.5f * s), static_cast<int>(headC.y - 1.5f * s), 16.4f * s * puff, 13.0f * s / puff, hb);
        DrawEllipse(static_cast<int>(headC.x - 4.0f * s), static_cast<int>(headC.y - 6.0f * s), 6.5f * s, 3.6f * s, hl);
        // Tight chewing seam + tiny sticking-out teeth
        DrawLineEx({headC.x + 1.0f * s, headC.y + 1.0f * s}, {headC.x + 18.5f * s * puff, headC.y + 2.0f * s}, 3.2f * s, Palette::INK);
        DrawTri({headC.x + 8.0f * s, headC.y + 1.5f * s}, {headC.x + 12.0f * s, headC.y + 1.5f * s},
                {headC.x + 10.0f * s, headC.y + 6.5f * s}, WHITE);
    } else {
        // Wide-open menacing venus-flytrap jaws!
        float jawOpen = 1.0f + 0.08f * std::sin(pr.animPhase * 4.2f);
        // Back bulb of head
        DrawCircleV({headC.x - 2.0f * s, headC.y}, 16.8f * s, Palette::INK);
        DrawCircleV({headC.x - 2.0f * s, headC.y}, 14.5f * s, hd);
        DrawCircleV({headC.x - 3.5f * s, headC.y - 1.5f * s}, 12.8f * s, hb);
        DrawCircleV({headC.x - 7.5f * s, headC.y - 6.5f * s}, 4.8f * s, hl);

        // Dark crimson mouth cavity + pink tongue
        Vector2 topTip{headC.x + 21.0f * s, headC.y - 12.5f * s * jawOpen};
        Vector2 botTip{headC.x + 20.5f * s, headC.y + 11.5f * s * jawOpen};
        DrawTri({headC.x + 1.0f * s, headC.y}, topTip, botTip, st.mouthDark);
        DrawEllipse(static_cast<int>(headC.x + 9.5f * s), static_cast<int>(headC.y + 3.0f * s), 7.5f * s, 3.6f * s, {236, 92, 134, 255});

        // Upper & lower curved jaw plates
        DrawLineEx({headC.x - 1.0f * s, headC.y - 9.5f * s}, topTip, 8.2f * s, Palette::INK);
        DrawLineEx({headC.x - 1.0f * s, headC.y - 9.5f * s}, topTip, 5.2f * s, hb);
        DrawLineEx({headC.x - 1.0f * s, headC.y + 8.5f * s}, botTip, 8.2f * s, Palette::INK);
        DrawLineEx({headC.x - 1.0f * s, headC.y + 8.5f * s}, botTip, 5.2f * s, hd);

        // Lip highlight rim
        DrawLineEx({headC.x + 3.0f * s, headC.y - 9.5f * s}, topTip, 2.2f * s, st.lipCol);
        DrawLineEx({headC.x + 3.0f * s, headC.y + 8.5f * s}, botTip, 2.2f * s, st.lipCol);

        // Sharp jagged white teeth!
        for (int t = 0; t < 3; ++t) {
            float f = 0.25f + t * 0.28f;
            Vector2 ut{headC.x + 1.0f * s + f * 19.0f * s, headC.y - 8.5f * s - f * 3.0f * s * jawOpen};
            DrawTri({ut.x - 2.6f * s, ut.y}, {ut.x + 2.6f * s, ut.y}, {ut.x + 0.5f * s, ut.y + 6.8f * s}, WHITE);
            Vector2 bt{headC.x + 1.0f * s + f * 18.5f * s, headC.y + 7.5f * s + f * 3.0f * s * jawOpen};
            DrawTri({bt.x - 2.5f * s, bt.y}, {bt.x + 2.5f * s, bt.y}, {bt.x + 0.5f * s, bt.y - 6.4f * s}, WHITE);
        }
    }

    // Fusion-specific headgear / attachments!
    if (st.hasPeaCannon) {
        // Mini Peashooter barrel mounted on crown (shoots even while chewing!)
        Rectangle barrel{headC.x + 2.0f * s, headC.y - 21.0f * s, 16.0f * s, 9.5f * s};
        DrawRectangleRounded(barrel, 0.40f, 4, {88, 206, 72, 255});
        DrawRectangleRoundedLinesEx(barrel, 0.40f, 4, 2.0f * s, Palette::INK);
        DrawEllipse(static_cast<int>(barrel.x + barrel.width), static_cast<int>(barrel.y + barrel.height * 0.5f),
                    3.2f * s, 5.4f * s, {42, 114, 34, 255});
    }
    if (st.hasNutArmor) {
        // Heavy armored walnut-shell brow plate
        DrawEllipse(static_cast<int>(headC.x - 4.0f * s), static_cast<int>(headC.y - 12.5f * s), 13.5f * s, 6.2f * s, Palette::INK);
        DrawEllipse(static_cast<int>(headC.x - 4.0f * s), static_cast<int>(headC.y - 12.5f * s), 11.4f * s, 4.4f * s, {206, 146, 78, 255});
    }
    if (st.hasCherryFuse) {
        // Sparkling Cherry Bomb fuse on top!
        Vector2 fuseTop{headC.x - 2.0f * s, headC.y - 25.0f * s};
        DrawLineEx({headC.x - 3.0f * s, headC.y - 14.0f * s}, fuseTop, 3.2f * s, Palette::INK);
        DrawLineEx({headC.x - 3.0f * s, headC.y - 14.0f * s}, fuseTop, 1.8f * s, {226, 186, 118, 255});
        DrawCircleV(fuseTop, 4.2f * s, {255, 224, 68, 255});
        DrawCircleV(fuseTop, 2.2f * s, WHITE);
    }
}

} // namespace

void DrawPlantShadow(Vector2 center, float scale) {
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 25.0f * scale),
                25.0f * scale, 9.5f * scale, ColorAlpha(Palette::INK, 0.24f));
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 25.0f * scale),
                17.5f * scale, 6.2f * scale, ColorAlpha(Palette::INK, 0.16f));
}

void DrawLilyPad(Vector2 center, float scale, float time, float seed) {
    float bob = std::sin(time * 2.4f + seed) * 1.6f * scale;
    Vector2 lc{center.x, center.y + 22.0f * scale + bob};

    // Soft concentric water ripple ring beneath pad
    float rip = 0.6f + 0.4f * std::sin(time * 3.0f + seed);
    DrawEllipseLines(static_cast<int>(lc.x), static_cast<int>(lc.y + 1.5f * scale),
                     (33.0f + rip * 3.0f) * scale, (14.0f + rip * 1.4f) * scale,
                     ColorAlpha({186, 240, 255, 255}, 0.32f));
    DrawEllipse(static_cast<int>(lc.x), static_cast<int>(lc.y + 3.5f * scale),
                31.0f * scale, 12.5f * scale, ColorAlpha({10, 42, 68, 255}, 0.34f));

    // Notched heart-shaped floating waterlily pad (drawn via 320-degree sector so right V-notch is visible!)
    // Use rlPushMatrix to squash circle sector cleanly into perspective ellipse!
    rlPushMatrix();
    rlTranslatef(lc.x, lc.y, 0.0f);
    rlScalef(1.0f, 0.44f, 1.0f);
    DrawCircleSector({0.0f, 0.0f}, 31.5f * scale, 22.0f, 342.0f, 22, Palette::INK);
    DrawCircleSector({0.0f, 0.0f}, 29.0f * scale, 24.0f, 340.0f, 22, {48, 152, 62, 255});
    DrawCircleSector({-1.5f * scale, -2.0f * scale}, 26.0f * scale, 26.0f, 338.0f, 20, {78, 198, 84, 255});
    DrawCircleSector({-3.0f * scale, -4.5f * scale}, 17.5f * scale, 34.0f, 326.0f, 16, {118, 224, 108, 255});
    rlPopMatrix();

    // Radiating pale-green veins + glistening water droplets
    for (int v = 0; v < 5; ++v) {
        float ang = (55.0f + v * 58.0f) * DEG2RAD;
        DrawLineEx(lc, {lc.x + std::cos(ang) * 23.0f * scale, lc.y + std::sin(ang) * 9.5f * scale},
                   1.3f * scale, ColorAlpha({176, 246, 154, 255}, 0.55f));
    }
    DrawCircleV({lc.x - 13.0f * scale, lc.y - 2.0f * scale}, 2.2f * scale, ColorAlpha({216, 250, 255, 255}, 0.80f));
    DrawCircleV({lc.x + 9.0f * scale, lc.y + 3.5f * scale}, 1.7f * scale, ColorAlpha({216, 250, 255, 255}, 0.72f));
}

void DrawFlowerPot(Vector2 center, float scale) {
    Vector2 pc{center.x, center.y + 19.0f * scale};
    // Contact shadow on roof tiles
    DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y + 12.0f * scale),
                22.0f * scale, 7.5f * scale, ColorAlpha(Palette::INK, 0.34f));

    // Tapered 3D terracotta trapezoid body (ink + shaded clay + left highlight)
    Vector2 tl{pc.x - 19.0f * scale, pc.y - 6.0f * scale};
    Vector2 tr{pc.x + 19.0f * scale, pc.y - 6.0f * scale};
    Vector2 br{pc.x + 13.5f * scale, pc.y + 12.0f * scale};
    Vector2 bl{pc.x - 13.5f * scale, pc.y + 12.0f * scale};
    float pad = 2.2f * scale;
    DrawTri({tl.x - pad, tl.y}, {bl.x - pad, bl.y + pad}, {tr.x + pad, tr.y}, Palette::INK);
    DrawTri({tr.x + pad, tr.y}, {bl.x - pad, bl.y + pad}, {br.x + pad, br.y + pad}, Palette::INK);

    DrawTri(tl, bl, tr, {164, 82, 44, 255});
    DrawTri(tr, bl, br, {146, 70, 38, 255});
    // Sunlit left clay side
    DrawTri(tl, bl, {pc.x + 3.0f * scale, pc.y - 6.0f * scale}, {206, 112, 64, 255});
    DrawTri({pc.x + 3.0f * scale, pc.y - 6.0f * scale}, bl, {pc.x + 1.0f * scale, pc.y + 12.0f * scale}, {194, 102, 56, 255});
    DrawLineEx({pc.x - 12.0f * scale, pc.y - 2.0f * scale}, {pc.x - 9.0f * scale, pc.y + 9.0f * scale},
               2.4f * scale, ColorAlpha({248, 178, 124, 255}, 0.55f));

    // Rounded thick top terracotta rim
    Rectangle rim{pc.x - 23.0f * scale, pc.y - 11.0f * scale, 46.0f * scale, 8.5f * scale};
    DrawRectangleRounded(rim, 0.40f, 6, {218, 124, 72, 255});
    DrawRectangleRounded({rim.x + 2.0f * scale, rim.y + 1.2f * scale, rim.width * 0.55f, rim.height * 0.45f},
                         0.4f, 4, ColorAlpha({252, 186, 134, 255}, 0.55f));
    DrawRectangleRoundedLinesEx(rim, 0.40f, 6, 2.0f * scale, Palette::INK);

    // Rich dark crumbly potting soil mound inside top rim
    DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y - 10.5f * scale), 18.0f * scale, 4.8f * scale, {86, 52, 32, 255});
    DrawEllipse(static_cast<int>(pc.x - 3.0f * scale), static_cast<int>(pc.y - 11.0f * scale), 10.0f * scale, 2.8f * scale, {114, 72, 44, 255});
}

void DrawPlant(const PlantRenderParams& rawParams) {
    PlantRenderParams pr = rawParams;
    float s = pr.scale;
    float blinkAmt = ComputeBlinkAmount(pr.animPhase, pr.blinkSeed);
    float hurtTint = std::clamp(pr.hurtFlash, 0.0f, 1.0f);

    // Elastic spawn-pop squash & stretch around plant base!
    float popSx = 1.0f;
    float popSy = 1.0f;
    if (!pr.isPreview && pr.spawnPop > 0.01f) {
        float t = 1.0f - pr.spawnPop; // 0 -> 1
        float bounce = std::sin(t * PI * 1.6f) * pr.spawnPop;
        popSx = 1.0f - bounce * 0.26f;
        popSy = 1.0f + bounce * 0.30f;
    }

    bool usePopMatrix = (std::fabs(popSx - 1.0f) > 0.002f || std::fabs(popSy - 1.0f) > 0.002f);
    if (usePopMatrix) {
        Vector2 pivot{pr.center.x, pr.center.y + 24.0f * s};
        rlPushMatrix();
        rlTranslatef(pivot.x, pivot.y, 0.0f);
        rlScalef(popSx, popSy, 1.0f);
        rlTranslatef(-pivot.x, -pivot.y, 0.0f);
    }

    switch (pr.type) {
        // ====================================================================
        // 8 CLASSIC PVZ BASE PLANTS (STORYBOOK HD OVERHAUL!)
        // ====================================================================
        case zombie::PlantType::Sunflower: {
            DrawSunflowerCore(pr.center, s, pr.animPhase, pr.recoil, pr.sunGlow, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::Peashooter: {
            PeaStyle st{};
            st.headBase = {104, 214, 72, 255};
            st.headDark = {62, 158, 48, 255};
            st.headLight = {164, 242, 126, 255};
            st.rimHighlight = WHITE;
            st.snoutInside = {24, 58, 24, 255};
            st.leafTop = {94, 204, 68, 255};
            st.leafDark = {52, 146, 44, 255};
            st.eyeSclera = WHITE;
            st.eyePupil = Palette::INK;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::SnowPea: {
            PeaStyle st{};
            st.headBase = {108, 214, 252, 255};
            st.headDark = {62, 154, 218, 255};
            st.headLight = {196, 244, 255, 255};
            st.rimHighlight = WHITE;
            st.snoutInside = {22, 68, 108, 255};
            st.leafTop = {74, 186, 174, 255};
            st.leafDark = {42, 128, 132, 255};
            st.eyeSclera = {244, 252, 255, 255};
            st.eyePupil = {18, 42, 74, 255};
            st.iceSpikes = true;
            st.frostMist = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::WallNut: {
            NutStyle st{};
            st.shellBase = {206, 148, 86, 255};
            st.shellDark = {152, 98, 52, 255};
            st.shellLight = {246, 202, 142, 255};
            st.crackCol = {78, 44, 22, 255};
            st.eyeSclera = WHITE;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::CherryBomb: {
            float vib = pr.isPreview ? 0.0f : (std::sin(pr.animPhase * 16.0f) * 1.8f * s);
            float swell = 1.0f + 0.14f * std::fabs(std::sin(pr.animPhase * 4.5f));
            float r = 14.2f * s * swell;
            Vector2 topStem{pr.center.x + vib * 0.4f, pr.center.y - 25.0f * s};
            Vector2 c1{pr.center.x - 13.0f * s + vib, pr.center.y + 4.5f * s};
            Vector2 c2{pr.center.x + 13.0f * s - vib, pr.center.y + 6.5f * s};

            // Warm explosive warning glow
            if (!pr.isPreview) {
                DrawCircleGradient(static_cast<int>(pr.center.x), static_cast<int>(pr.center.y + 4.0f * s), 34.0f * s * swell,
                                   ColorAlpha({255, 92, 54, 255}, 0.34f), ColorAlpha({255, 92, 54, 255}, 0.0f));
            }

            // Curved twin green stems joining at top + veined cherry leaf
            Vector2 m1{(c1.x + topStem.x) * 0.5f - 4.0f * s, (c1.y + topStem.y) * 0.5f - 4.0f * s};
            Vector2 m2{(c2.x + topStem.x) * 0.5f + 4.0f * s, (c2.y + topStem.y) * 0.5f - 4.0f * s};
            DrawLineEx(c1, m1, 5.2f * s, Palette::INK);
            DrawLineEx(m1, topStem, 5.2f * s, Palette::INK);
            DrawLineEx(c2, m2, 5.2f * s, Palette::INK);
            DrawLineEx(m2, topStem, 5.2f * s, Palette::INK);
            DrawLineEx(c1, m1, 2.8f * s, {78, 198, 68, 255});
            DrawLineEx(m1, topStem, 2.8f * s, {78, 198, 68, 255});
            DrawLineEx(c2, m2, 2.8f * s, {78, 198, 68, 255});
            DrawLineEx(m2, topStem, 2.8f * s, {78, 198, 68, 255});
            DrawLeaf(topStem, -0.25f, 15.0f * s, 5.2f * s, {96, 214, 74, 255}, {52, 148, 48, 255}, {178, 244, 146, 255}, s);

            // Two plump glossy ruby cherries with fierce mischievous faces!
            for (int idx = 0; idx < 2; ++idx) {
                Vector2 cc = (idx == 0) ? c1 : c2;
                float dir = (idx == 0) ? 1.0f : -1.0f;
                DrawCircleV(cc, r + 2.4f * s, Palette::INK);
                DrawCircleV(cc, r, {172, 24, 38, 255});
                DrawCircleV({cc.x - 1.2f * s, cc.y - 1.2f * s}, r * 0.90f, {236, 44, 58, 255});
                // Glossy cherry specular highlight
                DrawEllipse(static_cast<int>(cc.x - 4.5f * s), static_cast<int>(cc.y - 6.2f * s), 4.6f * s, 2.6f * s,
                            ColorAlpha({255, 224, 224, 255}, 0.65f));
                // Angry expressive eyes + fanged grin
                DrawCircleV({cc.x - 3.6f * s, cc.y - 1.2f * s}, 2.8f * s, WHITE);
                DrawCircleV({cc.x + 3.8f * s, cc.y - 1.2f * s}, 2.8f * s, WHITE);
                DrawCircleV({cc.x - 3.0f * s, cc.y - 1.2f * s}, 1.3f * s, Palette::INK);
                DrawCircleV({cc.x + 4.2f * s, cc.y - 1.2f * s}, 1.3f * s, Palette::INK);
                DrawLineEx({cc.x - 7.5f * s, cc.y - 5.2f * s}, {cc.x + 0.5f * s * dir, cc.y - 2.6f * s}, 2.2f * s, Palette::INK);
                DrawLineEx({cc.x + 7.5f * s, cc.y - 5.2f * s}, {cc.x - 0.5f * s * dir, cc.y - 2.6f * s}, 2.2f * s, Palette::INK);
                // Mischievous grin with tiny white fang
                DrawEllipse(static_cast<int>(cc.x), static_cast<int>(cc.y + 4.8f * s), 5.8f * s, 2.6f * s, Palette::INK);
                DrawTri({cc.x - 3.0f * s, cc.y + 3.2f * s}, {cc.x - 1.0f * s, cc.y + 3.2f * s},
                             {cc.x - 2.0f * s, cc.y + 6.2f * s}, WHITE);
                DrawTri({cc.x + 1.5f * s, cc.y + 3.2f * s}, {cc.x + 3.5f * s, cc.y + 3.2f * s},
                             {cc.x + 2.5f * s, cc.y + 6.2f * s}, WHITE);
            }
            break;
        }

        case zombie::PlantType::Repeater: {
            PeaStyle st{};
            st.headBase = {76, 186, 64, 255};
            st.headDark = {42, 128, 42, 255};
            st.headLight = {138, 228, 108, 255};
            st.rimHighlight = {224, 255, 206, 255};
            st.snoutInside = {18, 46, 20, 255};
            st.leafTop = {72, 182, 58, 255};
            st.leafDark = {38, 118, 38, 255};
            st.eyeSclera = WHITE;
            st.eyePupil = Palette::INK;
            st.angryBrow = true;
            st.tripleLeafCrest = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::PotatoMine: {
            Vector2 c = pr.center;
            // Layered rich dirt mound with pebble specks
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 25.0f * s, 10.5f * s, Palette::INK);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 22.8f * s, 8.8f * s, {118, 76, 44, 255});
            DrawEllipse(static_cast<int>(c.x - 2.0f * s), static_cast<int>(c.y + 16.5f * s), 17.0f * s, 6.0f * s, {146, 98, 58, 255});
            DrawCircleV({c.x - 13.0f * s, c.y + 19.0f * s}, 2.4f * s, {86, 56, 34, 255});
            DrawCircleV({c.x + 12.0f * s, c.y + 18.0f * s}, 2.0f * s, {86, 56, 34, 255});

            if (!pr.armed) {
                // Sleeping buried potato mound with grey metal antenna bud peeking out
                DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.5f * s), 13.5f * s, 6.8f * s, Palette::INK);
                DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.5f * s), 11.4f * s, 5.2f * s, {168, 120, 74, 255});
                DrawLineEx({c.x, c.y + 9.0f * s}, {c.x, c.y + 2.5f * s}, 3.0f * s, Palette::INK);
                DrawCircleV({c.x, c.y + 1.5f * s}, 4.5f * s, Palette::INK);
                DrawCircleV({c.x, c.y + 1.5f * s}, 3.0f * s, {132, 142, 158, 255});
            } else {
                // Popped-up plump freckled potato with blinking red warning beacon & buck tooth!
                float bob = std::sin(pr.animPhase * 2.2f) * 1.4f * s;
                Vector2 pc{c.x, c.y + 3.5f * s + bob};
                Vector2 antTop{pc.x, pc.y - 26.5f * s};

                // Metallic antenna + blinking glowing red beacon!
                DrawLineEx({pc.x, pc.y - 11.0f * s}, antTop, 4.4f * s, Palette::INK);
                DrawLineEx({pc.x, pc.y - 11.0f * s}, antTop, 2.2f * s, {168, 178, 192, 255});
                bool blinkLight = std::sin(pr.animPhase * 4.0f) > 0.0f;
                if (blinkLight) {
                    DrawCircleGradient(static_cast<int>(antTop.x), static_cast<int>(antTop.y), 15.5f * s,
                                       ColorAlpha({255, 62, 54, 255}, 0.58f), ColorAlpha({255, 62, 54, 255}, 0.0f));
                }
                DrawCircleV(antTop, 6.5f * s, Palette::INK);
                DrawCircleV(antTop, 4.8f * s, blinkLight ? Color{255, 66, 58, 255} : Color{162, 42, 42, 255});
                DrawCircleV({antTop.x - 1.5f * s, antTop.y - 1.5f * s}, 1.6f * s, WHITE);

                // Plump 3-tone shaded potato body + cute freckles
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 20.5f * s, 16.2f * s, Palette::INK);
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 18.2f * s, 14.0f * s, {164, 114, 66, 255});
                DrawEllipse(static_cast<int>(pc.x - 1.0f * s), static_cast<int>(pc.y - 1.2f * s), 16.5f * s, 12.2f * s, {212, 160, 102, 255});
                DrawEllipse(static_cast<int>(pc.x - 5.5f * s), static_cast<int>(pc.y - 5.8f * s), 6.2f * s, 3.6f * s,
                            ColorAlpha({248, 214, 162, 255}, 0.52f));
                DrawCircleV({pc.x - 11.5f * s, pc.y + 3.0f * s}, 1.5f * s, {146, 98, 54, 255});
                DrawCircleV({pc.x + 11.0f * s, pc.y + 4.0f * s}, 1.4f * s, {146, 98, 54, 255});

                // Twinkling blinking eyes + cheerful rosy cheeks + goofy buck tooth!
                DrawExpressiveEye({pc.x - 5.8f * s, pc.y - 2.4f * s}, 3.2f * s, 3.5f * s, blinkAmt,
                                  WHITE, Palette::INK, {212, 160, 102, 255}, 0.4f * s, 0.0f, s);
                DrawExpressiveEye({pc.x + 5.8f * s, pc.y - 2.4f * s}, 3.2f * s, 3.5f * s, blinkAmt,
                                  WHITE, Palette::INK, {212, 160, 102, 255}, 0.4f * s, 0.0f, s);
                DrawEllipse(static_cast<int>(pc.x - 9.8f * s), static_cast<int>(pc.y + 2.5f * s), 2.8f * s, 1.6f * s,
                            ColorAlpha({246, 128, 128, 255}, 0.55f));
                DrawEllipse(static_cast<int>(pc.x + 9.8f * s), static_cast<int>(pc.y + 2.5f * s), 2.8f * s, 1.6f * s,
                            ColorAlpha({246, 128, 128, 255}, 0.55f));
                // Goofy smile + prominent white buck tooth
                DrawLineEx({pc.x - 6.0f * s, pc.y + 4.2f * s}, {pc.x + 6.0f * s, pc.y + 4.2f * s}, 2.0f * s, Palette::INK);
                Rectangle tooth{pc.x - 3.6f * s, pc.y + 4.2f * s, 7.2f * s, 4.8f * s};
                DrawRectangleRounded(tooth, 0.25f, 3, WHITE);
                DrawRectangleRoundedLinesEx(tooth, 0.25f, 3, 1.5f * s, Palette::INK);
            }
            break;
        }

        case zombie::PlantType::Jalapeno: {
            float vib = pr.isPreview ? 0.0f : (std::sin(pr.animPhase * 18.0f) * 1.5f * s);
            float swell = 1.0f + 0.13f * std::fabs(std::sin(pr.animPhase * 4.8f));
            Vector2 jc{pr.center.x + vib, pr.center.y + 2.0f * s};

            // Fiery heat halo + rising ember sparks
            DrawCircleGradient(static_cast<int>(jc.x), static_cast<int>(jc.y), 30.0f * s * swell,
                               ColorAlpha({255, 114, 34, 255}, 0.34f), ColorAlpha({255, 114, 34, 255}, 0.0f));
            if (!pr.isPreview) {
                for (int e = 0; e < 3; ++e) {
                    float et = std::fmod(pr.animPhase * 0.7f + e * 0.33f, 1.0f);
                    Vector2 ep{jc.x + (e - 1) * 9.0f * s + std::sin(pr.animPhase * 4.0f + e) * 3.0f * s,
                               jc.y - (12.0f + et * 24.0f) * s};
                    DrawCircleV(ep, (2.6f - et * 1.5f) * s, ColorAlpha({255, 224, 72, 255}, 1.0f - et));
                }
            }

            // Curved tapering chili silhouette (5 sculpted circles curving gently to pointed bottom tip!)
            Vector2 pts[5] = {
                {jc.x - 1.0f * s, jc.y - 12.0f * s},
                {jc.x + 0.8f * s, jc.y - 2.0f * s},
                {jc.x + 2.2f * s, jc.y + 8.0f * s},
                {jc.x + 0.5f * s, jc.y + 16.0f * s},
                {jc.x - 5.5f * s, jc.y + 22.5f * s}
            };
            float rads[5] = {11.8f * s * swell, 12.2f * s * swell, 10.2f * s * swell, 7.2f * s * swell, 3.6f * s * swell};
            // Ink pass
            for (int i = 0; i < 5; ++i) DrawCircleV(pts[i], rads[i] + 2.4f * s, Palette::INK);
            for (int i = 0; i < 4; ++i) DrawLineEx(pts[i], pts[i + 1], (rads[i] + rads[i + 1]) + 4.4f * s, Palette::INK);
            // Red-to-molten-orange glowing heat body pass
            Color cCols[5] = {
                {214, 34, 32, 255}, {238, 48, 36, 255}, {248, 86, 36, 255}, {255, 138, 42, 255}, {255, 198, 66, 255}
            };
            for (int i = 0; i < 5; ++i) DrawCircleV(pts[i], rads[i], cCols[i]);
            for (int i = 0; i < 4; ++i) DrawLineEx(pts[i], pts[i + 1], rads[i] + rads[i + 1], cCols[i]);

            // Glossy curved pepper highlight
            DrawLineEx({jc.x - 6.0f * s, jc.y - 10.0f * s}, {jc.x - 4.0f * s, jc.y + 4.0f * s},
                       3.0f * s, ColorAlpha({255, 228, 162, 255}, 0.58f));

            // Scalloped green calyx cap + curved stem on top!
            Vector2 stemTip{jc.x + 6.5f * s, jc.y - 31.0f * s};
            DrawLineEx({jc.x - 1.0f * s, jc.y - 18.0f * s}, stemTip, 5.2f * s, Palette::INK);
            DrawLineEx({jc.x - 1.0f * s, jc.y - 18.0f * s}, stemTip, 2.8f * s, {78, 198, 68, 255});
            DrawEllipse(static_cast<int>(jc.x - 1.0f * s), static_cast<int>(jc.y - 18.5f * s), 11.0f * s, 4.8f * s, Palette::INK);
            DrawEllipse(static_cast<int>(jc.x - 1.0f * s), static_cast<int>(jc.y - 18.5f * s), 9.0f * s, 3.4f * s, {78, 198, 68, 255});

            // Furious burning eyes & clenched teeth grin!
            DrawCircleV({jc.x - 4.2f * s, jc.y - 5.2f * s}, 3.6f * s, {255, 244, 178, 255});
            DrawCircleV({jc.x + 4.4f * s, jc.y - 5.2f * s}, 3.6f * s, {255, 244, 178, 255});
            DrawCircleV({jc.x - 3.6f * s, jc.y - 5.2f * s}, 1.5f * s, Palette::INK);
            DrawCircleV({jc.x + 5.0f * s, jc.y - 5.2f * s}, 1.5f * s, Palette::INK);
            DrawLineEx({jc.x - 8.5f * s, jc.y - 10.2f * s}, {jc.x, jc.y - 6.8f * s}, 2.6f * s, Palette::INK);
            DrawLineEx({jc.x + 8.8f * s, jc.y - 10.2f * s}, {jc.x, jc.y - 6.8f * s}, 2.6f * s, Palette::INK);
            Rectangle mouth{jc.x - 5.8f * s, jc.y + 1.5f * s, 11.6f * s, 5.2f * s};
            DrawRectangleRounded(mouth, 0.35f, 3, WHITE);
            DrawRectangleRoundedLinesEx(mouth, 0.35f, 3, 1.8f * s, Palette::INK);
            DrawLineEx({jc.x - 1.8f * s, mouth.y}, {jc.x - 1.8f * s, mouth.y + mouth.height}, 1.4f * s, Palette::INK);
            DrawLineEx({jc.x + 2.0f * s, mouth.y}, {jc.x + 2.0f * s, mouth.y + mouth.height}, 1.4f * s, Palette::INK);
            break;
        }

        // ====================================================================
        // 12 PVZ FUSION HYBRID PLANTS (ALL MATCHING STORYBOOK PVZ HD!)
        // ====================================================================
        case zombie::PlantType::TwinSunflower: {
            float blink2 = ComputeBlinkAmount(pr.animPhase, pr.blinkSeed + 2.1f);
            DrawSunflowerCore({pr.center.x - 12.0f * s, pr.center.y + 2.0f * s}, s * 0.80f,
                              pr.animPhase, pr.recoil, pr.sunGlow, blinkAmt, hurtTint);
            DrawSunflowerCore({pr.center.x + 12.0f * s, pr.center.y - 1.5f * s}, s * 0.82f,
                              pr.animPhase + 1.3f, pr.recoil, pr.sunGlow, blink2, hurtTint);
            break;
        }

        case zombie::PlantType::PeaSunflower: {
            PeaStyle st{};
            st.headBase = {112, 220, 76, 255};
            st.headDark = {66, 162, 48, 255};
            st.headLight = {184, 248, 138, 255};
            st.rimHighlight = {255, 250, 194, 255};
            st.snoutInside = {28, 62, 24, 255};
            st.leafTop = {96, 206, 68, 255};
            st.leafDark = {52, 146, 44, 255};
            st.eyeSclera = WHITE;
            st.eyePupil = Palette::INK;
            st.sunHalo = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::PeaNut: {
            NutStyle st{};
            st.shellBase = {202, 152, 88, 255};
            st.shellDark = {148, 98, 52, 255};
            st.shellLight = {244, 206, 146, 255};
            st.crackCol = {78, 44, 22, 255};
            st.eyeSclera = WHITE;
            st.peaSnout = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::GatlingPea: {
            PeaStyle st{};
            st.headBase = {76, 186, 64, 255};
            st.headDark = {42, 128, 42, 255};
            st.headLight = {138, 228, 108, 255};
            st.rimHighlight = {224, 255, 206, 255};
            st.snoutInside = {18, 46, 20, 255};
            st.leafTop = {72, 182, 58, 255};
            st.leafDark = {38, 118, 38, 255};
            st.eyeSclera = WHITE;
            st.eyePupil = Palette::INK;
            st.angryBrow = true;
            st.tripleLeafCrest = true;
            st.militaryHelmet = true;
            st.gatlingMuzzle = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::SnowRepeater: {
            PeaStyle st{};
            st.headBase = {86, 198, 248, 255};
            st.headDark = {44, 134, 202, 255};
            st.headLight = {196, 246, 255, 255};
            st.rimHighlight = WHITE;
            st.snoutInside = {18, 56, 98, 255};
            st.leafTop = {64, 178, 184, 255};
            st.leafDark = {34, 116, 132, 255};
            st.eyeSclera = {244, 252, 255, 255};
            st.eyePupil = {16, 38, 72, 255};
            st.angryBrow = true;
            st.iceSpikes = true;
            st.doubleIceSpikes = true;
            st.frostMist = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::CherryPeashooter: {
            PeaStyle st{};
            st.headBase = {234, 48, 62, 255};
            st.headDark = {168, 24, 38, 255};
            st.headLight = {255, 146, 146, 255};
            st.rimHighlight = {255, 224, 224, 255};
            st.snoutInside = {64, 14, 18, 255};
            st.leafTop = {82, 196, 68, 255};
            st.leafDark = {48, 138, 44, 255};
            st.eyeSclera = {255, 246, 212, 255};
            st.eyePupil = Palette::INK;
            st.angryBrow = true;
            st.cherryStem = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::FlamePeashooter: {
            PeaStyle st{};
            st.headBase = {252, 108, 36, 255};
            st.headDark = {192, 54, 22, 255};
            st.headLight = {255, 196, 86, 255};
            st.rimHighlight = {255, 246, 172, 255};
            st.snoutInside = {255, 214, 68, 255}; // Molten glowing fiery bore!
            st.leafTop = {84, 196, 68, 255};
            st.leafDark = {48, 138, 44, 255};
            st.eyeSclera = {255, 246, 152, 255};
            st.eyePupil = {96, 22, 12, 255};
            st.angryBrow = true;
            st.flameCrown = true;
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::SunNut: {
            NutStyle st{};
            st.shellBase = {218, 162, 78, 255};
            st.shellDark = {162, 106, 44, 255};
            st.shellLight = {255, 226, 138, 255};
            st.crackCol = {88, 52, 22, 255};
            st.eyeSclera = WHITE;
            st.sunPetals = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::FrostNut: {
            NutStyle st{};
            st.shellBase = {112, 212, 252, 255};
            st.shellDark = {64, 152, 212, 255};
            st.shellLight = {216, 248, 255, 255};
            st.crackCol = {26, 78, 126, 255};
            st.eyeSclera = {246, 252, 255, 255};
            st.frostCrown = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::CherryNut: {
            NutStyle st{};
            st.shellBase = {224, 52, 66, 255};
            st.shellDark = {158, 26, 40, 255};
            st.shellLight = {255, 148, 152, 255};
            st.crackCol = {72, 14, 22, 255};
            st.eyeSclera = {255, 248, 224, 255};
            st.angryDefault = true;
            st.cherryStem = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::JalapenoNut: {
            NutStyle st{};
            st.shellBase = {242, 92, 38, 255};
            st.shellDark = {178, 46, 22, 255};
            st.shellLight = {255, 186, 86, 255};
            st.crackCol = {84, 20, 12, 255};
            st.eyeSclera = {255, 244, 168, 255};
            st.angryDefault = true;
            st.flameCrown = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::PotatoNut: {
            NutStyle st{};
            st.shellBase = {198, 146, 88, 255};
            st.shellDark = {144, 96, 52, 255};
            st.shellLight = {242, 198, 138, 255};
            st.crackCol = {76, 44, 22, 255};
            st.eyeSclera = WHITE;
            st.potatoAntenna = true;
            DrawWallNutFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        // ====================================================================
        // 8 NEW AUTHENTIC PVZ: FUSION WIKI PLANTS (COMMON + UPGRADED + SUPER!)
        // ====================================================================
        case zombie::PlantType::PotatoShooter: {
            // Wiki: Short cute potato cannon emerging from dirt with blinking red mine antenna & pea snout!
            Vector2 c = pr.center;
            float bob = std::sin(pr.animPhase * 2.6f) * 1.4f * s;
            float recoilWave = std::sin(pr.recoil * PI);
            Vector2 pc{c.x - 2.0f * s - recoilWave * 3.5f * s, c.y + 4.0f * s + bob};

            // Dirt mound base
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 25.0f * s, 10.0f * s, Palette::INK);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 22.8f * s, 8.4f * s, {118, 76, 44, 255});
            DrawEllipse(static_cast<int>(c.x - 2.0f * s), static_cast<int>(c.y + 16.5f * s), 16.5f * s, 5.5f * s, {146, 98, 58, 255});

            // Blinking red mine antenna on top
            Vector2 antTop{pc.x - 2.0f * s, pc.y - 27.0f * s};
            DrawLineEx({pc.x - 2.0f * s, pc.y - 12.0f * s}, antTop, 4.2f * s, Palette::INK);
            DrawLineEx({pc.x - 2.0f * s, pc.y - 12.0f * s}, antTop, 2.0f * s, {168, 178, 192, 255});
            bool blinkLight = std::sin(pr.animPhase * 4.5f) > 0.0f;
            if (blinkLight) {
                DrawCircleGradient(static_cast<int>(antTop.x), static_cast<int>(antTop.y), 14.0f * s,
                                   ColorAlpha({255, 62, 54, 255}, 0.55f), ColorAlpha({255, 62, 54, 255}, 0.0f));
            }
            DrawCircleV(antTop, 6.2f * s, Palette::INK);
            DrawCircleV(antTop, 4.6f * s, blinkLight ? Color{255, 66, 58, 255} : Color{162, 42, 42, 255});
            DrawCircleV({antTop.x - 1.4f * s, antTop.y - 1.4f * s}, 1.5f * s, WHITE);

            // Green-rimmed trumpet pea snout projecting right from potato body!
            Rectangle sn{pc.x + 11.0f * s, pc.y - 6.0f * s, (13.5f + recoilWave * 3.0f) * s, 12.5f * s};
            DrawRectangleRounded(sn, 0.35f, 4, {104, 210, 72, 255});
            DrawRectangleRoundedLinesEx(sn, 0.35f, 4, 2.2f * s, Palette::INK);
            DrawEllipse(static_cast<int>(sn.x + sn.width), static_cast<int>(pc.y + 0.2f * s), 5.0f * s, 7.6f * s, Palette::INK);
            DrawEllipse(static_cast<int>(sn.x + sn.width - 0.5f * s), static_cast<int>(pc.y + 0.2f * s), 3.6f * s, 6.0f * s, {124, 226, 86, 255});
            DrawEllipse(static_cast<int>(sn.x + sn.width + 1.0f * s), static_cast<int>(pc.y + 0.2f * s), 2.4f * s, 4.2f * s, {36, 52, 24, 255});

            // Plump 3-tone shaded potato body + leaf collar
            DrawLeaf({pc.x - 14.0f * s, pc.y + 2.0f * s}, PI * 1.08f, 13.0f * s, 4.5f * s,
                     {96, 206, 68, 255}, {52, 142, 44, 255}, {174, 244, 142, 255}, s);
            DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 19.5f * s, 15.8f * s, Palette::INK);
            DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 17.2f * s, 13.6f * s, {164, 114, 66, 255});
            DrawEllipse(static_cast<int>(pc.x - 1.0f * s), static_cast<int>(pc.y - 1.0f * s), 15.6f * s, 11.8f * s, {212, 160, 102, 255});
            DrawEllipse(static_cast<int>(pc.x - 5.5f * s), static_cast<int>(pc.y - 5.5f * s), 5.5f * s, 3.2f * s,
                        ColorAlpha({248, 214, 162, 255}, 0.52f));
            DrawExpressiveEye({pc.x + 2.5f * s, pc.y - 3.5f * s}, 3.4f * s, 3.8f * s, blinkAmt,
                              WHITE, Palette::INK, {212, 160, 102, 255}, 0.8f * s, 0.0f, s);
            DrawExpressiveEye({pc.x - 6.0f * s, pc.y - 3.2f * s}, 3.0f * s, 3.4f * s, blinkAmt,
                              WHITE, Palette::INK, {212, 160, 102, 255}, 0.7f * s, 0.0f, s);
            break;
        }

        case zombie::PlantType::SunMine: {
            // Wiki: Golden-petalled Sun Mine that arms fast & rains +75 Sun!
            Vector2 c = pr.center;
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 25.0f * s, 10.5f * s, Palette::INK);
            DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 18.0f * s), 22.8f * s, 8.8f * s, {128, 86, 44, 255});

            if (!pr.armed) {
                DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.5f * s), 13.5f * s, 6.8f * s, Palette::INK);
                DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 12.5f * s), 11.4f * s, 5.2f * s, {214, 164, 72, 255});
                DrawCircleV({c.x, c.y + 2.0f * s}, 5.0f * s, Palette::INK);
                DrawCircleV({c.x, c.y + 2.0f * s}, 3.5f * s, {255, 218, 62, 255});
            } else {
                float bob = std::sin(pr.animPhase * 2.4f) * 1.4f * s;
                Vector2 pc{c.x, c.y + 2.5f * s + bob};
                DrawCircleGradient(static_cast<int>(pc.x), static_cast<int>(pc.y), 30.0f * s,
                                   ColorAlpha({255, 224, 78, 255}, 0.34f), ColorAlpha({255, 224, 78, 255}, 0.0f));
                // Radiant golden sunflower petals ringing the mine!
                float rot = std::sin(pr.animPhase * 0.6f) * 0.10f;
                for (int i = 0; i < 10; ++i) {
                    float a = (static_cast<float>(i) / 10.0f) * 2.0f * PI + rot;
                    DrawPetal(pc, a, 17.0f * s, 7.5f * s, 4.4f * s,
                              {255, 218, 56, 255}, {232, 158, 28, 255}, {255, 248, 166, 255}, Palette::INK, 1.4f * s);
                }
                // Glowing golden-red sun beacon antenna
                Vector2 antTop{pc.x, pc.y - 26.5f * s};
                DrawLineEx({pc.x, pc.y - 12.0f * s}, antTop, 4.2f * s, Palette::INK);
                DrawLineEx({pc.x, pc.y - 12.0f * s}, antTop, 2.0f * s, {244, 206, 92, 255});
                DrawCircleV(antTop, 6.8f * s, Palette::INK);
                DrawCircleV(antTop, 5.0f * s, (std::sin(pr.animPhase * 4.5f) > 0.0f) ? Color{255, 232, 74, 255} : Color{255, 112, 46, 255});
                // Golden-brown plump mine face
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 19.0f * s, 15.0f * s, Palette::INK);
                DrawEllipse(static_cast<int>(pc.x), static_cast<int>(pc.y), 16.8f * s, 13.0f * s, {218, 162, 72, 255});
                DrawExpressiveEye({pc.x - 5.2f * s, pc.y - 2.2f * s}, 3.1f * s, 3.4f * s, blinkAmt,
                                  WHITE, Palette::INK, {218, 162, 72, 255}, 0.4f * s, 0.0f, s);
                DrawExpressiveEye({pc.x + 5.2f * s, pc.y - 2.2f * s}, 3.1f * s, 3.4f * s, blinkAmt,
                                  WHITE, Palette::INK, {218, 162, 72, 255}, 0.4f * s, 0.0f, s);
                DrawLineEx({pc.x - 5.2f * s, pc.y + 4.5f * s}, {pc.x, pc.y + 6.8f * s}, 2.0f * s, Palette::INK);
                DrawLineEx({pc.x, pc.y + 6.8f * s}, {pc.x + 5.2f * s, pc.y + 4.5f * s}, 2.0f * s, Palette::INK);
            }
            break;
        }

        case zombie::PlantType::GiantWallNut: {
            // Wiki: Oversized Heroic Bowling Giant Wall-nut rolling with speed streaks & spin!
            Vector2 gc{pr.center.x, pr.center.y - 3.0f * s};
            // Speed lines + bowling dust puff behind!
            if (!pr.isPreview) {
                DrawLineEx({gc.x - 34.0f * s, gc.y - 10.0f * s}, {gc.x - 54.0f * s, gc.y - 10.0f * s}, 3.0f * s, ColorAlpha(WHITE, 0.55f));
                DrawLineEx({gc.x - 36.0f * s, gc.y + 4.0f * s}, {gc.x - 62.0f * s, gc.y + 4.0f * s}, 3.6f * s, ColorAlpha(Palette::UI_GOLD, 0.65f));
                DrawCircleV({gc.x - 28.0f * s, gc.y + 22.0f * s}, 8.0f * s, ColorAlpha({216, 198, 168, 255}, 0.52f));
            }
            float spinDeg = pr.isPreview ? 0.0f : (pr.animPhase * 46.0f);
            rlPushMatrix();
            rlTranslatef(gc.x, gc.y, 0.0f);
            rlRotatef(spinDeg, 0.0f, 0.0f, 1.0f);
            rlTranslatef(-gc.x, -gc.y, 0.0f);

            PlantRenderParams gpr = pr;
            gpr.center = gc;
            gpr.scale = s * 1.24f;
            gpr.hpRatio = 1.0f;
            NutStyle st{};
            st.shellBase = {216, 156, 86, 255};
            st.shellDark = {154, 98, 48, 255};
            st.shellLight = {255, 218, 148, 255};
            st.crackCol = {78, 44, 22, 255};
            st.eyeSclera = WHITE;
            st.angryDefault = true;
            DrawWallNutFamily(gpr, st, 0.0f, hurtTint);
            rlPopMatrix();
            break;
        }

        case zombie::PlantType::CherryBomber: {
            // Wiki SUPER FUSION: Giant crimson-obsidian twin-stemmed mortar cannon with massive flared barrel!
            PeaStyle st{};
            st.headBase = {212, 34, 52, 255};
            st.headDark = {128, 16, 30, 255};
            st.headLight = {255, 132, 132, 255};
            st.rimHighlight = {255, 224, 206, 255};
            st.snoutInside = {255, 194, 62, 255}; // Glowing explosive chamber!
            st.leafTop = {76, 184, 58, 255};
            st.leafDark = {42, 122, 38, 255};
            st.eyeSclera = {255, 242, 168, 255};
            st.eyePupil = Palette::INK;
            st.angryBrow = true;
            st.cherryStem = true;
            st.militaryHelmet = true;
            st.helmetBase = {66, 38, 46, 255};   // Heavy obsidian-steel bomb helmet!
            st.helmetLight = {112, 68, 78, 255};
            st.helmetRim = {255, 198, 62, 255};  // Golden Super-Fusion trim!

            DrawCircleGradient(static_cast<int>(pr.center.x), static_cast<int>(pr.center.y - 6.0f * s), 34.0f * s,
                               ColorAlpha({255, 68, 54, 255}, 0.34f), ColorAlpha({255, 68, 54, 255}, 0.0f));
            PlantRenderParams bpr = pr;
            bpr.scale = s * 1.14f;
            DrawPeaFamily(bpr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::GatlingCherry: {
            // Wiki UPGRADED FUSION: Crimson Gatling Pea with ruby combat helmet & 4 explosive cherry barrels!
            PeaStyle st{};
            st.headBase = {234, 48, 62, 255};
            st.headDark = {168, 24, 38, 255};
            st.headLight = {255, 146, 146, 255};
            st.rimHighlight = {255, 224, 224, 255};
            st.snoutInside = {255, 212, 74, 255};
            st.leafTop = {82, 196, 68, 255};
            st.leafDark = {48, 138, 44, 255};
            st.eyeSclera = {255, 246, 212, 255};
            st.eyePupil = Palette::INK;
            st.angryBrow = true;
            st.cherryStem = true;
            st.militaryHelmet = true;
            st.gatlingMuzzle = true;
            st.helmetBase = {152, 32, 46, 255};
            st.helmetLight = {206, 64, 78, 255};
            st.helmetRim = {246, 194, 62, 255};
            st.cuffCol = {112, 34, 44, 255};
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::GatlingSnowPea: {
            // Wiki UPGRADED FUSION: Frosted Ice Gatling Pea with crystalline blue combat helmet & 4 frost barrels!
            PeaStyle st{};
            st.headBase = {86, 198, 248, 255};
            st.headDark = {44, 134, 202, 255};
            st.headLight = {196, 246, 255, 255};
            st.rimHighlight = WHITE;
            st.snoutInside = {186, 242, 255, 255};
            st.leafTop = {64, 178, 184, 255};
            st.leafDark = {34, 116, 132, 255};
            st.eyeSclera = {244, 252, 255, 255};
            st.eyePupil = {16, 38, 72, 255};
            st.angryBrow = true;
            st.iceSpikes = true;
            st.doubleIceSpikes = true;
            st.frostMist = true;
            st.militaryHelmet = true;
            st.gatlingMuzzle = true;
            st.helmetBase = {58, 128, 186, 255};
            st.helmetLight = {138, 212, 252, 255};
            st.helmetRim = {216, 248, 255, 255};
            st.cuffCol = {48, 98, 146, 255};
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::GatlingBlaze: {
            // Wiki UPGRADED FUSION: Blazing Fire Gatling Pea with forged flame-steel helmet & 4 molten barrels!
            PeaStyle st{};
            st.headBase = {252, 108, 36, 255};
            st.headDark = {192, 54, 22, 255};
            st.headLight = {255, 196, 86, 255};
            st.rimHighlight = {255, 246, 172, 255};
            st.snoutInside = {255, 226, 78, 255};
            st.leafTop = {84, 196, 68, 255};
            st.leafDark = {48, 138, 44, 255};
            st.eyeSclera = {255, 246, 152, 255};
            st.eyePupil = {96, 22, 12, 255};
            st.angryBrow = true;
            st.flameCrown = true;
            st.militaryHelmet = true;
            st.gatlingMuzzle = true;
            st.helmetBase = {124, 48, 32, 255};
            st.helmetLight = {214, 108, 48, 255};
            st.helmetRim = {255, 206, 68, 255};
            st.cuffCol = {96, 44, 34, 255};
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::DoubleSunshooter: {
            // Wiki UPGRADED FUSION: Twin radiant golden Sunshooters swaying together!
            PeaStyle st{};
            st.headBase = {112, 220, 76, 255};
            st.headDark = {66, 162, 48, 255};
            st.headLight = {184, 248, 138, 255};
            st.rimHighlight = {255, 250, 194, 255};
            st.snoutInside = {255, 224, 82, 255};
            st.leafTop = {96, 206, 68, 255};
            st.leafDark = {52, 146, 44, 255};
            st.eyeSclera = WHITE;
            st.eyePupil = Palette::INK;
            st.sunHalo = true;

            PlantRenderParams pLeft = pr;
            pLeft.center = {pr.center.x - 11.0f * s, pr.center.y + 3.0f * s};
            pLeft.scale = s * 0.78f;
            DrawPeaFamily(pLeft, st, blinkAmt, hurtTint);

            PlantRenderParams pRight = pr;
            pRight.center = {pr.center.x + 10.0f * s, pr.center.y - 3.0f * s};
            pRight.scale = s * 0.80f;
            pRight.animPhase += 1.2f;
            float blink2 = ComputeBlinkAmount(pRight.animPhase, pr.blinkSeed + 2.3f);
            DrawPeaFamily(pRight, st, blink2, hurtTint);
            break;
        }

        case zombie::PlantType::IceShroom: {
            DrawIceShroom(pr, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::Chomper: {
            ChomperStyle st{};
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }

        case zombie::PlantType::FrostFirePea: {
            // SUPER FUSION: Dual-elemental Frost-Fire Pea with flame crown + ice spikes + thermal aura!
            PeaStyle st{};
            st.headBase = {138, 114, 244, 255};
            st.headDark = {78, 52, 184, 255};
            st.headLight = {222, 206, 255, 255};
            st.rimHighlight = {255, 244, 198, 255};
            st.snoutInside = {255, 168, 58, 255};
            st.leafTop = {76, 196, 178, 255};
            st.leafDark = {42, 128, 134, 255};
            st.eyeSclera = {255, 248, 206, 255};
            st.eyePupil = {36, 18, 72, 255};
            st.angryBrow = true;
            st.iceSpikes = true;
            st.flameCrown = true;
            st.frostMist = true;

            // Swirling twin-tone thermal aura (icy cyan + fiery orange)!
            float ang = pr.animPhase * 2.2f;
            DrawCircleGradient(static_cast<int>(pr.center.x + std::cos(ang) * 8.0f * s),
                               static_cast<int>(pr.center.y - 6.0f * s + std::sin(ang) * 6.0f * s), 28.0f * s,
                               ColorAlpha({82, 220, 255, 255}, 0.36f), ColorAlpha({82, 220, 255, 255}, 0.0f));
            DrawCircleGradient(static_cast<int>(pr.center.x - std::cos(ang) * 8.0f * s),
                               static_cast<int>(pr.center.y - 6.0f * s - std::sin(ang) * 6.0f * s), 28.0f * s,
                               ColorAlpha({255, 112, 38, 255}, 0.36f), ColorAlpha({255, 112, 38, 255}, 0.0f));
            DrawPeaFamily(pr, st, blinkAmt, hurtTint);
            break;
        }

        case zombie::PlantType::FrostSunflower: {
            // COMMON FUSION: Glacial Sunflower emitting chill aura & golden-frost petals!
            float sway = std::sin(pr.animPhase * 2.1f) * 2.4f * s;
            Vector2 root{pr.center.x, pr.center.y + 18.0f * s};
            Vector2 headC{pr.center.x + sway * 0.45f, pr.center.y - 7.0f * s};
            DrawCircleGradient(static_cast<int>(headC.x), static_cast<int>(headC.y), 32.0f * s,
                               ColorAlpha({118, 226, 255, 255}, 0.34f), ColorAlpha({118, 226, 255, 255}, 0.0f));
            DrawStemAndBaseLeaves(root, {headC.x, headC.y + 12.0f * s}, s,
                                  {72, 184, 174, 255}, {38, 122, 128, 255},
                                  {84, 202, 198, 255}, {44, 134, 144, 255}, sway * 0.35f);
            for (int i = 0; i < 12; ++i) {
                float a = static_cast<float>(i) * (2.0f * PI / 12.0f) + pr.animPhase * 0.35f;
                bool icePetal = (i % 2 == 0);
                DrawPetal(headC, a, 12.5f * s, 11.0f * s, 4.8f * s,
                          icePetal ? Color{118, 224, 255, 255} : Color{255, 218, 66, 255},
                          icePetal ? Color{56, 152, 218, 255} : Color{218, 154, 28, 255},
                          WHITE, Palette::INK, 1.5f * s);
            }
            DrawCircleV(headC, 12.8f * s, Palette::INK);
            DrawCircleV(headC, 10.6f * s, {146, 98, 56, 255});
            DrawCircleV({headC.x - 1.5f * s, headC.y - 1.5f * s}, 8.8f * s, {178, 126, 74, 255});
            DrawCircleV({headC.x - 4.0f * s, headC.y - 2.0f * s}, 2.4f * s, Palette::INK);
            DrawCircleV({headC.x + 4.0f * s, headC.y - 2.0f * s}, 2.4f * s, Palette::INK);
            DrawCircleV({headC.x - 4.6f * s, headC.y - 2.8f * s}, 0.9f * s, {216, 250, 255, 255});
            DrawCircleV({headC.x + 3.4f * s, headC.y - 2.8f * s}, 0.9f * s, {216, 250, 255, 255});
            DrawLineEx({headC.x - 3.8f * s, headC.y + 3.6f * s}, {headC.x + 3.8f * s, headC.y + 3.6f * s}, 2.0f * s, Palette::INK);
            break;
        }

        case zombie::PlantType::PeaChomper: {
            ChomperStyle st{};
            st.headBase = {112, 198, 92, 255};
            st.headDark = {64, 142, 54, 255};
            st.headLight = {178, 244, 146, 255};
            st.lipCol = {196, 122, 224, 255};
            st.hasPeaCannon = true;
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }

        case zombie::PlantType::NutChomper: {
            ChomperStyle st{};
            st.headBase = {176, 118, 96, 255};
            st.headDark = {118, 72, 54, 255};
            st.headLight = {232, 178, 134, 255};
            st.lipCol = {228, 176, 122, 255};
            st.hasNutArmor = true;
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }

        case zombie::PlantType::SunChomper: {
            ChomperStyle st{};
            st.headBase = {234, 174, 52, 255};
            st.headDark = {176, 112, 26, 255};
            st.headLight = {255, 232, 134, 255};
            st.lipCol = {255, 218, 96, 255};
            st.hasSunPetals = true;
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }

        case zombie::PlantType::FrostChomper: {
            ChomperStyle st{};
            st.headBase = {86, 194, 244, 255};
            st.headDark = {42, 124, 192, 255};
            st.headLight = {194, 244, 255, 255};
            st.lipCol = {184, 236, 255, 255};
            st.mouthDark = {24, 56, 108, 255};
            st.hasFrostSpikes = true;
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }

        case zombie::PlantType::CherryChomper: {
            ChomperStyle st{};
            st.headBase = {216, 44, 68, 255};
            st.headDark = {144, 20, 40, 255};
            st.headLight = {255, 132, 146, 255};
            st.lipCol = {255, 178, 86, 255};
            st.mouthDark = {92, 14, 22, 255};
            st.hasCherryFuse = true;
            DrawChomperFamily(pr, st, hurtTint);
            break;
        }
    }

    if (usePopMatrix) {
        rlPopMatrix();
    }
}

} // namespace ZombiePlantArt

} // namespace trp
