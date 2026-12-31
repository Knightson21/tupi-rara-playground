#include "graphics/ZombieEnemyArt.hpp"

#include "core/Constants.hpp"
#include "graphics/UIHelper.hpp"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace trp {

namespace ZombieEnemyArt {

namespace {

using namespace zombie;

constexpr Color INK{34, 26, 22, 255};

// Winding-safe triangle helper: Raylib culls CW triangles in screen space (+Y down).
// Ensuring cross < 0 guarantees CCW winding so zero triangles ever vanish!
inline void DrawTri(Vector2 a, Vector2 b, Vector2 c, Color col) {
    float cross = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cross > 0.0f) {
        DrawTriangle(a, c, b, col);
    } else {
        DrawTriangle(a, b, c, col);
    }
}

inline void DrawQuad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) {
    DrawTri(a, b, c, col);
    DrawTri(a, c, d, col);
}

inline void DrawQuadOutlined(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color fill, float thick, Color outline) {
    DrawQuad(a, b, c, d, fill);
    DrawLineEx(a, b, thick, outline);
    DrawLineEx(b, c, thick, outline);
    DrawLineEx(c, d, thick, outline);
    DrawLineEx(d, a, thick, outline);
}

inline Color ApplyTint(Color base, bool chilled, float hitFlash) {
    Color c = base;
    if (chilled) {
        c = ColorLerp(c, {114, 212, 248, 255}, 0.42f);
    }
    if (hitFlash > 0.05f) {
        c = ColorLerp(c, WHITE, std::clamp(hitFlash * 0.72f, 0.0f, 0.78f));
    }
    return c;
}

void DrawCapsuleLimb(Vector2 a, Vector2 b, float radius, Color fill, Color shade, float outlineW = 2.4f) {
    // Ink outline stroke + rounded caps
    DrawLineEx(a, b, radius * 2.0f + outlineW * 2.0f, INK);
    DrawCircleV(a, radius + outlineW, INK);
    DrawCircleV(b, radius + outlineW, INK);

    // Base fill
    DrawLineEx(a, b, radius * 2.0f, fill);
    DrawCircleV(a, radius, fill);
    DrawCircleV(b, radius, fill);

    // Subtle directional cel-shade offset along right/bottom
    Vector2 dir{b.x - a.x, b.y - a.y};
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
    if (len > 0.5f) {
        Vector2 perp{dir.y / len, -dir.x / len};
        if (perp.y < 0.0f) { perp.x = -perp.x; perp.y = -perp.y; }
        Vector2 sa{a.x + perp.x * radius * 0.35f, a.y + perp.y * radius * 0.35f};
        Vector2 sb{b.x + perp.x * radius * 0.35f, b.y + perp.y * radius * 0.35f};
        DrawLineEx(sa, sb, radius * 0.95f, shade);
    }
}

void DrawZombieHand(Vector2 pos, float s, Color skin, Color skinDark) {
    DrawCircleV(pos, 5.4f * s, INK);
    DrawCircleV(pos, 3.8f * s, skin);
    DrawCircleV({pos.x + 1.0f * s, pos.y + 1.0f * s}, 2.4f * s, skinDark);
    // Curved grasping fingers pointing left toward plants
    for (int f = 0; f < 3; ++f) {
        float fy = (f - 1) * 2.4f * s;
        Vector2 tip{pos.x - 4.8f * s, pos.y + fy + 1.2f * s};
        DrawLineEx({pos.x - 1.5f * s, pos.y + fy}, tip, 2.8f * s, INK);
        DrawLineEx({pos.x - 1.5f * s, pos.y + fy}, tip, 1.5f * s, skin);
    }
}

void DrawIceCrystal(Vector2 pos, float s, float angleDeg) {
    float rad = angleDeg * 0.0174533f;
    float cs = std::cos(rad);
    float sn = std::sin(rad);
    auto rot = [&](float x, float y) -> Vector2 {
        return {pos.x + (x * cs - y * sn) * s, pos.y + (x * sn + y * cs) * s};
    };
    Vector2 tip = rot(0.0f, -9.5f);
    Vector2 lft = rot(-4.0f, -1.5f);
    Vector2 rgt = rot(4.0f, -1.5f);
    Vector2 bot = rot(0.0f, 3.5f);

    DrawTri(tip, lft, bot, {144, 232, 255, 228});
    DrawTri(tip, bot, rgt, {96, 198, 242, 228});
    DrawTri(tip, rot(-2.2f, -2.5f), rot(0.0f, -1.2f), {236, 252, 255, 220});
    DrawLineEx(tip, lft, 1.3f, {48, 122, 164, 230});
    DrawLineEx(tip, rgt, 1.3f, {48, 122, 164, 230});
    DrawLineEx(lft, bot, 1.3f, {48, 122, 164, 230});
    DrawLineEx(rgt, bot, 1.3f, {48, 122, 164, 230});
}

void DrawPoolDuckyRing(Vector2 waist, float s, float visualTime, float animPhase, bool chilled, float hitFlash) {
    float bob = std::sin(visualTime * 3.8f + animPhase * 0.5f) * 2.0f * s;
    Vector2 c{waist.x, waist.y + bob};

    // Animated white & aqua pool water ripples around the floatie
    float rip1 = 1.0f + 0.12f * std::sin(visualTime * 4.2f + animPhase);
    float rip2 = 1.0f + 0.14f * std::cos(visualTime * 3.1f + animPhase);
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 6.0f * s),
                     33.0f * s * rip1, 13.0f * s * rip1, ColorAlpha({216, 248, 255, 255}, 0.62f));
    DrawEllipseLines(static_cast<int>(c.x), static_cast<int>(c.y + 7.5f * s),
                     27.0f * s * rip2, 10.5f * s * rip2, ColorAlpha(WHITE, 0.52f));

    Color duckBase = ApplyTint({252, 210, 42, 255}, chilled, hitFlash);
    Color duckShade = ApplyTint({226, 158, 18, 255}, chilled, hitFlash);
    Color duckHi = ApplyTint({255, 242, 146, 255}, chilled, hitFlash);
    Color beakCol = ApplyTint({248, 118, 28, 255}, chilled, hitFlash);

    // Outer 3D glossy yellow rubber ring
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 2.0f * s), 26.5f * s, 12.2f * s, INK);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 2.0f * s), 24.0f * s, 10.0f * s, duckShade);
    DrawEllipse(static_cast<int>(c.x), static_cast<int>(c.y + 0.5f * s), 23.0f * s, 8.6f * s, duckBase);
    // Glossy top crescent highlight
    DrawEllipse(static_cast<int>(c.x + 2.0f * s), static_cast<int>(c.y - 2.6f * s), 13.0f * s, 3.2f * s, duckHi);

    // Sculpted side wing ridge on ring
    DrawEllipse(static_cast<int>(c.x + 5.0f * s), static_cast<int>(c.y + 2.5f * s), 8.5f * s, 4.2f * s, duckShade);
    DrawEllipse(static_cast<int>(c.x + 5.0f * s), static_cast<int>(c.y + 1.5f * s), 7.2f * s, 3.2f * s, duckBase);

    // Little tail tuft on right side of ring
    DrawTri({c.x + 21.0f * s, c.y - 1.0f * s},
            {c.x + 28.5f * s, c.y - 7.0f * s},
            {c.x + 24.5f * s, c.y + 3.5f * s}, INK);
    DrawTri({c.x + 20.5f * s, c.y - 0.5f * s},
            {c.x + 26.5f * s, c.y - 5.2f * s},
            {c.x + 23.5f * s, c.y + 2.5f * s}, duckBase);

    // Cute sculpted rubber ducky head on front-left!
    Vector2 dh{c.x - 21.0f * s, c.y - 6.5f * s};
    // Duck neck connecting smoothly to ring
    DrawCapsuleLimb({c.x - 18.0f * s, c.y + 1.0f * s}, {dh.x + 1.5f * s, dh.y + 3.0f * s}, 4.5f * s, duckBase, duckShade, 2.0f * s);
    // Duck head
    DrawCircleV(dh, 8.5f * s, INK);
    DrawCircleV(dh, 6.7f * s, duckBase);
    DrawCircleV({dh.x + 1.0f * s, dh.y - 2.2f * s}, 2.8f * s, duckHi);
    // Cute orange rounded beak pointing left
    DrawEllipse(static_cast<int>(dh.x - 7.5f * s), static_cast<int>(dh.y + 1.0f * s), 5.6f * s, 3.4f * s, INK);
    DrawEllipse(static_cast<int>(dh.x - 7.5f * s), static_cast<int>(dh.y + 1.0f * s), 4.0f * s, 2.2f * s, beakCol);
    // Cute glossy duck eye
    DrawCircleV({dh.x - 2.5f * s, dh.y - 1.4f * s}, 2.0f * s, INK);
    DrawCircleV({dh.x - 3.0f * s, dh.y - 2.0f * s}, 0.8f * s, WHITE);

    // Water splash droplets at front edge
    float sp = std::fabs(std::sin(visualTime * 5.0f + animPhase));
    DrawCircleV({c.x - 25.0f * s, c.y + (4.0f - sp * 4.0f) * s}, 2.2f * s, ColorAlpha(WHITE, 0.78f));
    DrawCircleV({c.x - 14.0f * s, c.y + (9.0f - sp * 3.0f) * s}, 1.8f * s, ColorAlpha({194, 244, 255, 255}, 0.75f));
}

void DrawConeheadArmor(Vector2 hd, float s, int stage, bool chilled, float flash) {
    if (stage <= 0) return;

    // Tilt & dent progressively as stage drops: 3 (intact) -> 2 (dented/tilted) -> 1 (ripped/cracked)
    float tiltRad = (stage == 3) ? 0.08f : ((stage == 2) ? 0.24f : 0.40f);
    float cs = std::cos(tiltRad);
    float sn = std::sin(tiltRad);
    Vector2 base{hd.x + (stage == 3 ? 1.5f : (stage == 2 ? 4.0f : 6.5f)) * s, hd.y - 10.0f * s};

    auto pt = [&](float x, float y) -> Vector2 {
        return {base.x + (x * cs - y * sn) * s, base.y + (x * sn + y * cs) * s};
    };

    Color coneOrange = ApplyTint({248, 122, 28, 255}, chilled, flash);
    Color coneLit = ApplyTint({255, 162, 66, 255}, chilled, flash);
    Color coneShade = ApplyTint({196, 78, 14, 255}, chilled, flash);
    Color stripeCol = ApplyTint({248, 246, 236, 255}, chilled, flash);

    // Wide rubber cone base brim
    Vector2 brL = pt(-18.5f, 2.0f);
    Vector2 brR = pt(18.5f, 2.0f);
    Vector2 brTL = pt(-16.5f, -3.5f);
    Vector2 brTR = pt(16.5f, -3.5f);
    DrawQuadOutlined(brL, brR, brTR, brTL, coneShade, 2.2f * s, INK);

    // Main cone body (slightly crinkled on stage 2 & 1)
    Vector2 tip = (stage == 1) ? pt(3.5f, -29.0f) : pt(0.5f, -34.0f);
    Vector2 midL = (stage == 3) ? pt(-8.5f, -16.0f) : ((stage == 2) ? pt(-5.5f, -15.5f) : pt(-4.0f, -14.0f));
    Vector2 midR = (stage == 1) ? pt(11.0f, -15.5f) : pt(9.0f, -16.0f);

    // Outline silhouette via padded triangles
    Vector2 oL = pt(-16.5f, -2.0f);
    Vector2 oR = pt(16.5f, -2.0f);
    Vector2 oTip{tip.x, tip.y - 2.4f * s};
    DrawTri({oL.x - 2.0f * s, oL.y}, {oR.x + 2.0f * s, oR.y}, oTip, INK);

    // Fill left lit half + right shaded half
    Vector2 cBot = pt(1.5f, -2.5f);
    DrawTri(pt(-14.5f, -2.5f), cBot, tip, coneOrange);
    DrawTri(cBot, pt(14.5f, -2.5f), tip, coneShade);
    // Sunlit specular highlight ribbon on left edge
    DrawTri(pt(-12.5f, -3.5f), pt(-6.5f, -3.5f), pt(-1.5f, -26.5f), coneLit);

    // White reflective band wrapping around center
    Vector2 sBL = pt(-10.5f, -11.5f);
    Vector2 sBR = pt(10.5f, -11.5f);
    Vector2 sTR = pt(7.6f, -18.5f);
    Vector2 sTL = pt(-7.6f, -18.5f);
    if (stage == 1) {
        // Torn reflective stripe with gap!
        DrawQuad(sBL, pt(-1.0f, -11.5f), pt(-0.5f, -18.0f), sTL, stripeCol);
        DrawQuad(pt(3.5f, -11.5f), sBR, sTR, pt(2.5f, -17.5f), ColorLerp(stripeCol, coneShade, 0.25f));
    } else {
        DrawQuad(sBL, sBR, sTR, sTL, stripeCol);
        DrawLineEx(sBL, sBR, 1.3f * s, ColorAlpha(INK, 0.45f));
        DrawLineEx(sTL, sTR, 1.3f * s, ColorAlpha(INK, 0.45f));
    }

    // Crisp outer ink lines
    DrawLineEx(pt(-14.8f, -2.5f), midL, 2.3f * s, INK);
    DrawLineEx(midL, tip, 2.3f * s, INK);
    DrawLineEx(tip, midR, 2.3f * s, INK);
    DrawLineEx(midR, pt(14.8f, -2.5f), 2.3f * s, INK);

    // Damage cracks & dent marks for Stage 2 & Stage 1
    if (stage <= 2) {
        DrawLineEx(midL, pt(-1.0f, -14.0f), 2.0f * s, INK);
        DrawLineEx(pt(-1.0f, -14.0f), pt(-4.5f, -9.5f), 1.6f * s, INK);
    }
    if (stage == 1) {
        // Dark ripped notch on upper cone
        DrawTri(pt(-4.0f, -23.0f), pt(2.5f, -19.5f), pt(-1.0f, -28.0f), INK);
        DrawLineEx(pt(2.0f, -22.0f), pt(9.0f, -14.0f), 2.0f * s, INK);
        DrawLineEx(pt(-8.0f, -7.0f), pt(0.5f, -11.5f), 1.8f * s, INK);
    }
}

void DrawBucketheadArmor(Vector2 hd, float s, int stage, bool chilled, float flash) {
    if (stage <= 0) return;

    float tiltRad = (stage == 3) ? -0.05f : ((stage == 2) ? 0.14f : 0.30f);
    float cs = std::cos(tiltRad);
    float sn = std::sin(tiltRad);
    Vector2 base{hd.x + (stage == 1 ? 4.5f : 1.5f) * s, hd.y - 7.5f * s};

    auto pt = [&](float x, float y) -> Vector2 {
        return {base.x + (x * cs - y * sn) * s, base.y + (x * sn + y * cs) * s};
    };

    Color steel = ApplyTint({168, 178, 192, 255}, chilled, flash);
    Color steelLit = ApplyTint({224, 232, 242, 255}, chilled, flash);
    Color steelDark = ApplyTint({104, 114, 128, 255}, chilled, flash);
    Color paintRed = ApplyTint({198, 42, 46, 255}, chilled, flash);

    // Bucket trapezoid (dented left side in stage 2, heavily crumpled in stage 1!)
    Vector2 bL = pt(-16.5f, 1.5f);
    Vector2 bR = pt(16.5f, 1.5f);
    Vector2 tL = (stage == 1) ? pt(-10.5f, -25.0f) : pt(-13.5f, -27.0f);
    Vector2 tR = (stage == 1) ? pt(15.5f, -23.0f) : pt(13.5f, -27.0f);

    // Fill bucket metal body
    DrawQuad(bL, bR, tR, tL, steel);
    // Shaded right half & glossy specular reflection bar on left
    DrawQuad(pt(2.0f, 1.5f), bR, tR, pt(2.5f, -26.0f), steelDark);
    DrawQuad(pt(-10.5f, 0.5f), pt(-5.5f, 0.5f), pt(-4.5f, -25.0f), pt(-8.5f, -25.0f), steelLit);

    // Iconic PvZ dried crimson paint splash dripping down bucket front!
    DrawTri(pt(-9.0f, -25.5f), pt(5.0f, -25.5f), pt(-2.0f, -15.5f), paintRed);
    DrawCircleV(pt(-5.5f, -14.5f), 2.8f * s, paintRed);
    DrawCircleV(pt(1.5f, -17.5f), 2.2f * s, paintRed);
    DrawLineEx(pt(-5.5f, -20.0f), pt(-5.5f, -11.0f), 3.0f * s, paintRed);

    // Rolled bottom lip & top rim
    DrawLineEx(bL, bR, 4.2f * s, INK);
    DrawLineEx(bL, bR, 2.0f * s, steelLit);
    DrawLineEx(tL, tR, 3.2f * s, INK);

    // Side edges (bent inward for Stage 2/1 dents!)
    if (stage == 3) {
        DrawLineEx(bL, tL, 2.5f * s, INK);
        DrawLineEx(bR, tR, 2.5f * s, INK);
    } else if (stage == 2) {
        Vector2 dent = pt(-11.0f, -13.0f);
        DrawLineEx(bL, dent, 2.5f * s, INK);
        DrawLineEx(dent, tL, 2.5f * s, INK);
        DrawLineEx(bR, tR, 2.5f * s, INK);
        // Dark dent shadow crease
        DrawLineEx(dent, pt(-4.0f, -10.5f), 2.0f * s, steelDark);
        DrawLineEx(dent, pt(-5.5f, -16.5f), 1.8f * s, INK);
    } else {
        Vector2 dentL = pt(-8.5f, -13.0f);
        Vector2 dentR = pt(12.5f, -11.0f);
        DrawLineEx(bL, dentL, 2.6f * s, INK);
        DrawLineEx(dentL, tL, 2.6f * s, INK);
        DrawLineEx(bR, dentR, 2.6f * s, INK);
        DrawLineEx(dentR, tR, 2.6f * s, INK);
        DrawLineEx(dentL, pt(4.0f, -14.5f), 2.2f * s, INK);
        DrawLineEx(pt(-2.0f, -22.0f), pt(3.5f, -14.0f), 1.8f * s, INK);
    }

    // Curved metal wire bail handle hanging on right/front
    Vector2 hPivot = pt(13.0f, -12.0f);
    DrawCircleV(hPivot, 2.6f * s, INK);
    Vector2 hMid = pt(19.5f, -4.0f);
    Vector2 hLow = pt(8.5f, 6.5f);
    DrawLineEx(hPivot, hMid, 2.8f * s, INK);
    DrawLineEx(hMid, hLow, 2.8f * s, INK);
    DrawLineEx(hPivot, hMid, 1.3f * s, steelLit);
    DrawLineEx(hMid, hLow, 1.3f * s, steelLit);
}

void DrawFootballHelmet(Vector2 hd, float s, int stage, bool chilled, float flash) {
    if (stage <= 0) return;

    Color helmRed = ApplyTint({208, 36, 46, 255}, chilled, flash);
    Color helmDark = ApplyTint({146, 18, 28, 255}, chilled, flash);
    Color helmHi = ApplyTint({252, 128, 126, 255}, chilled, flash);
    Color goldStripe = ApplyTint({248, 206, 56, 255}, chilled, flash);
    Color maskGrey = ApplyTint({196, 206, 218, 255}, chilled, flash);

    Vector2 hc{hd.x + 2.0f * s, hd.y - 4.0f * s};

    // Main glossy helmet dome shell (covers top, back & cheek guard, leaves front eye opening)
    DrawCircleV(hc, 18.2f * s, INK);
    DrawCircleV(hc, 15.8f * s, helmRed);
    // Lower back dark shading
    DrawCircleSector(hc, 15.6f * s, -20.0f, 110.0f, 16, helmDark);
    // Bold gold racing stripe across top ridge
    DrawCircleSector(hc, 15.6f * s, 215.0f, 295.0f, 12, goldStripe);
    DrawCircleSector(hc, 12.2f * s, 210.0f, 300.0f, 12, helmRed);
    // Specular glossy highlight arc on crown
    DrawEllipse(static_cast<int>(hc.x - 2.0f * s), static_cast<int>(hc.y - 10.5f * s), 7.5f * s, 3.0f * s, helmHi);

    // Face cutout window so zombie's fierce eyes stay visible!
    DrawEllipse(static_cast<int>(hd.x - 6.5f * s), static_cast<int>(hd.y - 2.0f * s), 7.5f * s, 6.0f * s, INK);
    Color skin = ApplyTint({146, 184, 124, 255}, chilled, flash);
    DrawEllipse(static_cast<int>(hd.x - 6.5f * s), static_cast<int>(hd.y - 2.0f * s), 6.2f * s, 4.8f * s, skin);
    // Intense eyes peering behind facemask!
    DrawCircleV({hd.x - 8.5f * s, hd.y - 2.4f * s}, 2.8f * s, {255, 246, 192, 255});
    DrawCircleV({hd.x - 9.2f * s, hd.y - 2.4f * s}, 1.3f * s, INK);
    DrawCircleV({hd.x - 3.6f * s, hd.y - 2.6f * s}, 2.2f * s, {255, 246, 192, 255});
    DrawCircleV({hd.x - 4.2f * s, hd.y - 2.6f * s}, 1.1f * s, INK);

    // Ear hole rivet
    DrawCircleV({hc.x + 5.5f * s, hc.y + 1.5f * s}, 3.2f * s, INK);
    DrawCircleV({hc.x + 5.5f * s, hc.y + 1.5f * s}, 1.8f * s, goldStripe);

    // Curved steel facemask bars jutting out in front!
    float bend = (stage == 1) ? 3.5f * s : 0.0f;
    Vector2 mTopL{hd.x - 18.5f * s, hd.y - 1.5f * s + bend};
    Vector2 mTopR{hd.x - 6.5f * s, hd.y - 1.0f * s};
    Vector2 mBotL{hd.x - 18.0f * s, hd.y + 5.5f * s + bend};
    Vector2 mBotR{hd.x - 5.0f * s, hd.y + 5.5f * s};
    // Ink outline of grille bars
    DrawLineEx(mTopL, mTopR, 4.2f * s, INK);
    DrawLineEx(mBotL, mBotR, 4.2f * s, INK);
    DrawLineEx(mTopL, mBotL, 4.0f * s, INK);
    DrawLineEx({(mTopL.x + mTopR.x) * 0.5f, mTopL.y}, {(mBotL.x + mBotR.x) * 0.5f, mBotL.y}, 3.6f * s, INK);
    // Steel bar fill
    DrawLineEx(mTopL, mTopR, 2.0f * s, maskGrey);
    DrawLineEx(mBotL, mBotR, 2.0f * s, maskGrey);
    DrawLineEx(mTopL, mBotL, 1.8f * s, maskGrey);
    DrawLineEx({(mTopL.x + mTopR.x) * 0.5f, mTopL.y}, {(mBotL.x + mBotR.x) * 0.5f, mBotL.y}, 1.6f * s, maskGrey);

    // Helmet cracks & battle scuffs at Stage 2 & Stage 1
    if (stage <= 2) {
        DrawLineEx({hc.x - 3.0f * s, hc.y - 14.0f * s}, {hc.x + 2.5f * s, hc.y - 6.0f * s}, 2.0f * s, INK);
        DrawLineEx({hc.x + 2.5f * s, hc.y - 6.0f * s}, {hc.x + 8.0f * s, hc.y - 8.5f * s}, 1.5f * s, INK);
        DrawCircleV({hc.x + 7.0f * s, hc.y - 11.0f * s}, 2.2f * s, WHITE);
    }
    if (stage == 1) {
        DrawLineEx({hc.x + 1.0f * s, hc.y - 7.0f * s}, {hc.x - 4.0f * s, hc.y + 2.0f * s}, 2.2f * s, INK);
        DrawLineEx({hc.x + 3.0f * s, hc.y - 5.0f * s}, {hc.x + 11.5f * s, hc.y - 2.0f * s}, 1.8f * s, INK);
    }
}

void DrawNewspaperProp(Vector2 anchor, float s, int stage, bool chilled, float flash) {
    if (stage <= 0) return;

    Color paper = ApplyTint({244, 238, 218, 255}, chilled, flash);
    Color paperFold = ApplyTint({216, 208, 184, 255}, chilled, flash);
    Color inkPrint = {58, 62, 72, 255};

    // Wide folded newspaper broadsheet held in front!
    Rectangle backPage{anchor.x - 2.0f * s, anchor.y - 15.0f * s, 21.0f * s, 29.0f * s};
    Rectangle frontPage{anchor.x - 6.0f * s, anchor.y - 13.0f * s, 20.0f * s, 28.0f * s};

    DrawRectangleRounded(backPage, 0.12f, 4, paperFold);
    DrawRectangleRoundedLinesEx(backPage, 0.12f, 4, 2.0f * s, INK);

    DrawRectangleRounded(frontPage, 0.12f, 4, paper);
    DrawRectangleRoundedLinesEx(frontPage, 0.12f, 4, 2.2f * s, INK);

    // Bold masthead header bar ("NEWS")
    DrawRectangle(static_cast<int>(frontPage.x + 3.0f * s), static_cast<int>(frontPage.y + 3.5f * s),
                  static_cast<int>(14.0f * s), static_cast<int>(4.2f * s), inkPrint);
    // Tiny grey photo block & crisp printed article lines
    DrawRectangle(static_cast<int>(frontPage.x + 3.0f * s), static_cast<int>(frontPage.y + 10.0f * s),
                  static_cast<int>(6.5f * s), static_cast<int>(6.5f * s), {134, 146, 158, 255});
    for (int l = 0; l < 4; ++l) {
        float ly = frontPage.y + (11.0f + l * 3.8f) * s;
        float lx = (l < 2) ? (frontPage.x + 11.0f * s) : (frontPage.x + 3.0f * s);
        float rx = frontPage.x + 17.0f * s;
        DrawLineEx({lx, ly}, {rx, ly}, 1.4f * s, inkPrint);
    }

    // Stage 2: Big jagged torn/ripped hole right through the center!
    if (stage == 2) {
        Vector2 tA{frontPage.x + 1.0f * s, frontPage.y + 8.0f * s};
        Vector2 tB{frontPage.x + 13.5f * s, frontPage.y + 13.5f * s};
        Vector2 tC{frontPage.x + 2.0f * s, frontPage.y + 20.0f * s};
        DrawTri(tA, tB, tC, {66, 76, 62, 235});
        DrawLineEx(tA, tB, 2.0f * s, INK);
        DrawLineEx(tB, tC, 2.0f * s, INK);
        // Dangling ripped paper corner flap
        DrawTri(tB, {tB.x + 4.0f * s, tB.y + 4.5f * s}, {tB.x - 2.0f * s, tB.y + 5.0f * s}, paperFold);
    }
}

void DrawZombieHpBar(Vector2 pos, float width, float ratio, bool isBoss = false) {
    float r = std::clamp(ratio, 0.0f, 1.0f);
    float h = isBoss ? 15.0f : 7.0f;
    Rectangle bg{pos.x - width * 0.5f, pos.y, width, h};
    DrawRectangleRounded(bg, 0.5f, 6, INK);
    Color fillCol = isBoss ? Color{242, 52, 58, 255}
                           : ((r > 0.5f) ? Color{234, 68, 58, 255} : Color{252, 134, 38, 255});
    if (r > 0.01f) {
        Rectangle fill{bg.x + 1.5f, bg.y + 1.5f, (bg.width - 3.0f) * r, bg.height - 3.0f};
        DrawRectangleRounded(fill, 0.5f, 6, fillCol);
        // Glossy top sheen on HP bar
        DrawRectangleRounded({fill.x + 1.0f, fill.y + 0.5f, fill.width - 2.0f, fill.height * 0.35f},
                             0.5f, 4, ColorAlpha(WHITE, 0.32f));
    }
    if (isBoss) {
        DrawRectangleRoundedLinesEx(bg, 0.5f, 6, 2.2f, Palette::UI_GOLD);
    }
}

// ============================================================================
// STANDARD ARTICULATED ZOMBIES (Basic, Conehead, Buckethead, Football, Newspaper)
// ============================================================================
void DrawStandardZombie(const ZombieRenderParams& p) {
    float s = p.scale;
    bool isFootball = (p.type == ZombieType::Football);
    bool isNews = (p.type == ZombieType::Newspaper);
    bool isEnraged = (isNews && (p.enraged || p.hpRatio < 0.52f));
    bool armMissing = (p.hpRatio <= 0.50f);
    int armorStage = GetZombieArmorStage(p.type, p.hpRatio);

    float flash = std::max(p.hitFlash, p.armorBreakFlash * 0.65f);
    float stride = std::sin(p.animPhase);
    float strideCos = std::cos(p.animPhase);
    float limpBob = std::fabs(stride) * (isEnraged ? 5.0f : 3.4f) * s;
    float leanX = (isFootball || isEnraged) ? -5.5f * s : -2.5f * s;
    float headSway = std::sin(p.animPhase * 0.85f + 0.6f) * 3.2f * s;

    Vector2 root{p.pos.x, p.pos.y - limpBob};

    // Rich 3-tone storybook palette
    Color skin = ApplyTint({144, 182, 122, 255}, p.chilled, flash);
    Color skinHi = ApplyTint({176, 212, 148, 255}, p.chilled, flash);
    Color skinShade = ApplyTint({104, 138, 88, 255}, p.chilled, flash);

    Color coatBase = isFootball ? Color{206, 38, 46, 255}
                   : (isNews ? Color{96, 118, 152, 255} : Color{106, 78, 58, 255});
    Color coatShade = isFootball ? Color{144, 22, 30, 255}
                    : (isNews ? Color{64, 80, 108, 255} : Color{72, 50, 36, 255});
    Color pantsCol = isFootball ? Color{234, 234, 226, 255} : Color{62, 76, 104, 255};
    Color pantsShade = isFootball ? Color{186, 188, 182, 255} : Color{42, 52, 74, 255};
    Color shoeCol = isFootball ? Color{44, 42, 48, 255} : Color{74, 52, 38, 255};

    coatBase = ApplyTint(coatBase, p.chilled, flash);
    coatShade = ApplyTint(coatShade, p.chilled, flash);
    pantsCol = ApplyTint(pantsCol, p.chilled, flash);
    pantsShade = ApplyTint(pantsShade, p.chilled, flash);
    shoeCol = ApplyTint(shoeCol, p.chilled, flash);

    // Enraged comic speed-streak lines trailing behind Newspaper Zombie!
    if (isEnraged) {
        for (int i = 0; i < 3; ++i) {
            float ly = root.y - 22.0f * s + i * 16.0f * s;
            float wave = std::sin(p.visualTime * 18.0f + i * 2.1f) * 4.0f * s;
            DrawLineEx({root.x + 18.0f * s, ly}, {root.x + (38.0f + i * 5.0f) * s + wave, ly},
                       2.8f * s, ColorAlpha({255, 84, 72, 255}, 0.78f));
            DrawLineEx({root.x + 22.0f * s, ly - 2.0f * s}, {root.x + (34.0f + i * 4.0f) * s, ly - 2.0f * s},
                       1.4f * s, ColorAlpha(WHITE, 0.72f));
        }
    }

    // Soft contact ground shadow (only when on land)
    if (!p.inPool) {
        DrawEllipse(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 30.0f * s),
                    24.0f * s, 8.5f * s, ColorAlpha(INK, 0.30f));
    }

    // 1) Articulated Limping Legs (submerged when in Pool!)
    if (!p.inPool) {
        float backStep = -stride * (isEnraged ? 9.5f : 7.0f) * s;
        float frontStep = stride * (isEnraged ? 9.5f : 7.0f) * s;
        float backLift = std::max(0.0f, -strideCos) * 4.0f * s;
        float frontLift = std::max(0.0f, strideCos) * 4.0f * s;

        // Back leg (left/far)
        Vector2 bHip{root.x - 4.5f * s, root.y + 11.0f * s};
        Vector2 bKnee{bHip.x + backStep * 0.45f - 2.0f * s, bHip.y + 9.0f * s - backLift * 0.5f};
        Vector2 bFoot{bHip.x + backStep, p.pos.y + 27.0f * s - backLift};
        DrawCapsuleLimb(bHip, bKnee, 3.8f * s, pantsShade, pantsShade, 2.0f * s);
        DrawCapsuleLimb(bKnee, bFoot, 3.4f * s, pantsShade, pantsShade, 2.0f * s);
        DrawEllipse(static_cast<int>(bFoot.x - 3.5f * s), static_cast<int>(bFoot.y + 1.5f * s), 6.2f * s, 3.6f * s, INK);
        DrawEllipse(static_cast<int>(bFoot.x - 3.5f * s), static_cast<int>(bFoot.y + 1.5f * s), 4.6f * s, 2.3f * s, shoeCol);

        // Front leg (right/near)
        Vector2 fHip{root.x + 5.5f * s, root.y + 11.0f * s};
        Vector2 fKnee{fHip.x + frontStep * 0.45f - 2.5f * s, fHip.y + 9.0f * s - frontLift * 0.5f};
        Vector2 fFoot{fHip.x + frontStep, p.pos.y + 27.5f * s - frontLift};
        DrawCapsuleLimb(fHip, fKnee, 4.1f * s, pantsCol, pantsShade, 2.1f * s);
        DrawCapsuleLimb(fKnee, fFoot, 3.6f * s, pantsCol, pantsShade, 2.1f * s);
        DrawEllipse(static_cast<int>(fFoot.x - 3.8f * s), static_cast<int>(fFoot.y + 1.5f * s), 6.6f * s, 3.8f * s, INK);
        DrawEllipse(static_cast<int>(fFoot.x - 3.8f * s), static_cast<int>(fFoot.y + 1.5f * s), 4.9f * s, 2.5f * s, shoeCol);
    }

    // 2) Back Arm (outstretched toward plants; shakes while chomping!)
    float biteReach = p.isBiting ? std::sin(p.biteCycle * 2.0f) * 5.0f * s : std::sin(p.animPhase + 0.8f) * 2.5f * s;
    Vector2 bShoulder{root.x + leanX - 6.0f * s, root.y - 4.0f * s};
    Vector2 bElbow{bShoulder.x - 10.5f * s, bShoulder.y + 2.5f * s + biteReach * 0.5f};
    Vector2 bHand{bShoulder.x - 21.5f * s, bShoulder.y + 1.5f * s + biteReach};
    DrawCapsuleLimb(bShoulder, bElbow, 3.6f * s, coatShade, coatShade, 2.0f * s);
    DrawCapsuleLimb(bElbow, bHand, 3.1f * s, coatShade, coatShade, 1.9f * s);
    DrawZombieHand(bHand, s * 0.92f, skinShade, skinShade);

    // 3) Forward-Leaning Organic Tapered Torso (Blazer / Vest / Football Jersey)
    Vector2 tTL{root.x + leanX - 11.5f * s, root.y - 10.5f * s};
    Vector2 tTR{root.x + leanX + 12.0f * s, root.y - 9.0f * s};
    Vector2 tBR{root.x + 11.0f * s, root.y + 14.5f * s};
    Vector2 tBL{root.x - 11.5f * s, root.y + 14.0f * s};

    DrawQuadOutlined(tTL, tTR, tBR, tBL, coatBase, 2.6f * s, INK);
    // Shaded right back panel of torso
    DrawQuad({root.x + leanX + 3.0f * s, root.y - 9.2f * s}, tTR, tBR, {root.x + 2.5f * s, root.y + 14.2f * s}, coatShade);
    DrawLineEx(tTR, tBR, 2.5f * s, INK);

    if (isFootball) {
        // Bulky white-striped shoulder pads & bold jersey number "88"
        Color padWhite = ApplyTint({244, 242, 234, 255}, p.chilled, flash);
        DrawEllipse(static_cast<int>(tTL.x - 2.0f * s), static_cast<int>(tTL.y + 2.5f * s), 9.5f * s, 7.2f * s, INK);
        DrawEllipse(static_cast<int>(tTL.x - 2.0f * s), static_cast<int>(tTL.y + 2.5f * s), 7.4f * s, 5.4f * s, padWhite);
        DrawEllipse(static_cast<int>(tTR.x + 2.5f * s), static_cast<int>(tTR.y + 2.5f * s), 10.0f * s, 7.5f * s, INK);
        DrawEllipse(static_cast<int>(tTR.x + 2.5f * s), static_cast<int>(tTR.y + 2.5f * s), 7.8f * s, 5.6f * s, padWhite);
        // Crimson shoulder stripe
        DrawLineEx({tTR.x - 1.0f * s, tTR.y - 1.5f * s}, {tTR.x + 5.5f * s, tTR.y + 6.5f * s}, 2.5f * s, coatBase);
        // Bold "88" chest print
        UIHelper::DrawCenteredOutlinedText("88", static_cast<int>(root.x + leanX - 3.5f * s),
                                           static_cast<int>(root.y - 4.0f * s),
                                           std::max(8, static_cast<int>(10.5f * s)), WHITE, INK, 1);
        // Waist belt
        DrawLineEx(tBL, tBR, 3.8f * s, INK);
    } else if (isNews) {
        // Elderly checkered argyle vest + shirt collar + red bowtie
        Color shirtCol = ApplyTint({236, 232, 218, 255}, p.chilled, flash);
        Color vestCheck = ColorLerp(coatBase, WHITE, 0.25f);
        for (int d = -1; d <= 1; ++d) {
            DrawLineEx({root.x + leanX + d * 6.0f * s, root.y - 6.0f * s},
                       {root.x + (d * 6.0f + 4.0f) * s, root.y + 11.0f * s}, 1.3f * s, vestCheck);
        }
        DrawTri({root.x + leanX - 6.5f * s, root.y - 10.0f * s},
                {root.x + leanX + 2.0f * s, root.y - 10.0f * s},
                {root.x + leanX - 3.5f * s, root.y - 2.0f * s}, shirtCol);
        // Cute tiny red bowtie
        Color bow = ApplyTint({218, 48, 56, 255}, p.chilled, flash);
        DrawTri({root.x + leanX - 7.5f * s, root.y - 8.5f * s},
                {root.x + leanX - 3.5f * s, root.y - 6.0f * s},
                {root.x + leanX - 7.5f * s, root.y - 3.5f * s}, bow);
        DrawTri({root.x + leanX + 0.5f * s, root.y - 8.5f * s},
                {root.x + leanX - 3.5f * s, root.y - 6.0f * s},
                {root.x + leanX + 0.5f * s, root.y - 3.5f * s}, bow);
    } else {
        // Rumpled off-white dress shirt V-neck + coat lapel + fluttering red striped tie!
        Color shirtCol = ApplyTint({232, 228, 212, 255}, p.chilled, flash);
        Color tieRed = ApplyTint({218, 42, 48, 255}, p.chilled, flash);
        Color tieDark = ApplyTint({158, 24, 30, 255}, p.chilled, flash);

        DrawTri({root.x + leanX - 7.5f * s, root.y - 10.0f * s},
                {root.x + leanX + 2.5f * s, root.y - 9.5f * s},
                {root.x + leanX - 3.5f * s, root.y + 4.0f * s}, shirtCol);
        // Torn blazer lapels
        DrawTri({root.x + leanX - 10.0f * s, root.y - 9.5f * s},
                {root.x + leanX - 6.0f * s, root.y - 9.5f * s},
                {root.x + leanX - 7.5f * s, root.y + 2.0f * s}, coatShade);
        // Fluttering red tie swaying with stride
        float tieSwing = std::sin(p.animPhase + 1.1f) * 3.2f * s;
        Vector2 tieTop{root.x + leanX - 3.8f * s, root.y - 7.5f * s};
        Vector2 tieL{tieTop.x - 2.6f * s + tieSwing * 0.5f, tieTop.y + 13.0f * s};
        Vector2 tieR{tieTop.x + 2.4f * s + tieSwing * 0.5f, tieTop.y + 13.0f * s};
        Vector2 tieTip{tieTop.x - 0.5f * s + tieSwing, tieTop.y + 17.5f * s};
        DrawTri(tieTop, tieL, tieR, tieRed);
        DrawTri(tieL, tieR, tieTip, tieDark);
        DrawLineEx(tieTop, tieL, 1.5f * s, INK);
        DrawLineEx(tieTop, tieR, 1.5f * s, INK);
        DrawLineEx(tieL, tieTip, 1.5f * s, INK);
        DrawLineEx(tieR, tieTip, 1.5f * s, INK);
        // Subtle diagonal tie stripe
        DrawLineEx({tieTop.x - 1.2f * s, tieTop.y + 6.5f * s}, {tieTop.x + 1.4f * s, tieTop.y + 8.5f * s},
                   1.4f * s, ColorAlpha(WHITE, 0.55f));
        // Tattered jacket hem notch
        DrawTri({tBL.x + 4.0f * s, tBL.y}, {tBL.x + 8.0f * s, tBL.y}, {tBL.x + 6.5f * s, tBL.y - 4.0f * s}, INK);
    }

    // 4) Pool Yellow Rubber Ducky Floatie Ring (wraps around waist!)
    if (p.inPool) {
        DrawPoolDuckyRing({root.x, root.y + 10.5f * s}, s, p.visualTime, p.animPhase, p.chilled, flash);
    }

    // 5) Expressive Asymmetric PvZ Head + Hinged Chomping Jaw
    Vector2 hd{root.x + leanX + headSway * 0.45f, root.y - 24.5f * s};
    float jawOpen = p.isBiting
        ? (0.35f + 0.65f * std::fabs(std::sin(p.biteCycle))) * 6.5f * s
        : (isEnraged ? (4.8f + 1.5f * std::sin(p.visualTime * 16.0f)) * s : 1.8f * s);

    // Subtle neck stem
    DrawCapsuleLimb({root.x + leanX - 1.0f * s, root.y - 9.0f * s}, {hd.x + 1.0f * s, hd.y + 10.0f * s},
                    4.2f * s, skinShade, skinShade, 2.0f * s);

    // Hinged lower jaw (extends downward during chomp/roar!)
    Vector2 jawCenter{hd.x - 4.0f * s, hd.y + 9.0f * s + jawOpen * 0.55f};
    DrawEllipse(static_cast<int>(jawCenter.x), static_cast<int>(jawCenter.y), 10.5f * s, 6.2f * s, INK);
    DrawEllipse(static_cast<int>(jawCenter.x), static_cast<int>(jawCenter.y), 8.6f * s, 4.6f * s, skinShade);

    // Main organic asymmetric cranium (larger forehead, expressive brow)
    DrawEllipse(static_cast<int>(hd.x + 1.0f * s), static_cast<int>(hd.y - 1.5f * s), 16.8f * s, 15.6f * s, INK);
    DrawEllipse(static_cast<int>(hd.x + 1.0f * s), static_cast<int>(hd.y - 1.5f * s), 14.5f * s, 13.4f * s, skin);
    // Warm sunlit forehead highlight & shaded cheek
    DrawEllipse(static_cast<int>(hd.x - 2.5f * s), static_cast<int>(hd.y - 7.5f * s), 7.8f * s, 4.8f * s, skinHi);
    DrawCircleSector({hd.x + 1.0f * s, hd.y - 1.5f * s}, 14.0f * s, -25.0f, 75.0f, 12, ColorAlpha(skinShade, 0.55f));

    // Ear on right side of head
    DrawCircleV({hd.x + 14.5f * s, hd.y + 0.5f * s}, 4.8f * s, INK);
    DrawCircleV({hd.x + 14.5f * s, hd.y + 0.5f * s}, 3.1f * s, skinShade);

    // Open mouth cavity + crooked yellowing PvZ teeth!
    float mouthH = 4.2f * s + jawOpen;
    Rectangle mouthBox{hd.x - 11.5f * s, hd.y + 4.5f * s, 14.5f * s, mouthH};
    DrawRectangleRounded(mouthBox, 0.45f, 6, {74, 22, 34, 255});
    DrawRectangleRoundedLinesEx(mouthBox, 0.45f, 6, 1.8f * s, INK);
    // Crooked upper & lower teeth
    Color toothCol = {246, 238, 194, 255};
    DrawRectangle(static_cast<int>(mouthBox.x + 2.2f * s), static_cast<int>(mouthBox.y + 1.0f * s),
                  static_cast<int>(3.4f * s), static_cast<int>(3.2f * s), toothCol);
    DrawRectangle(static_cast<int>(mouthBox.x + 7.2f * s), static_cast<int>(mouthBox.y + 1.0f * s),
                  static_cast<int>(3.0f * s), static_cast<int>(2.8f * s), toothCol);
    if (jawOpen > 2.5f * s) {
        DrawRectangle(static_cast<int>(mouthBox.x + 4.5f * s), static_cast<int>(mouthBox.y + mouthH - 3.6f * s),
                      static_cast<int>(3.2f * s), static_cast<int>(2.8f * s), toothCol);
    }

    // Classic PvZ Mismatched Big/Small Bulging Eyes!
    Color sclera = isEnraged ? Color{255, 76, 68, 255} : Color{252, 246, 198, 255};
    // Subtle purple under-eye shadow bags
    DrawEllipse(static_cast<int>(hd.x - 6.5f * s), static_cast<int>(hd.y + 1.5f * s), 5.2f * s, 2.2f * s, ColorAlpha({108, 76, 118, 255}, 0.55f));
    DrawEllipse(static_cast<int>(hd.x + 3.2f * s), static_cast<int>(hd.y + 0.8f * s), 4.0f * s, 1.8f * s, ColorAlpha({108, 76, 118, 255}, 0.55f));

    // Left BIG eye
    Vector2 eyeL{hd.x - 6.8f * s, hd.y - 2.6f * s};
    DrawCircleV(eyeL, 5.8f * s, INK);
    DrawCircleV(eyeL, 4.4f * s, sclera);
    DrawCircleV({eyeL.x - 1.3f * s, eyeL.y + 0.2f * s}, 1.9f * s, INK);
    DrawCircleV({eyeL.x - 2.0f * s, eyeL.y - 0.8f * s}, 0.9f * s, WHITE);

    // Right SMALL eye (signature goofy PvZ asymmetry!)
    Vector2 eyeR{hd.x + 3.4f * s, hd.y - 3.0f * s};
    DrawCircleV(eyeR, 4.4f * s, INK);
    DrawCircleV(eyeR, 3.2f * s, sclera);
    DrawCircleV({eyeR.x - 1.0f * s, eyeR.y + 0.2f * s}, 1.5f * s, INK);
    DrawCircleV({eyeR.x - 1.5f * s, eyeR.y - 0.6f * s}, 0.7f * s, WHITE);

    // Enraged glowing red aura + angry furrowed eyebrows!
    if (isEnraged) {
        DrawCircleGradient(static_cast<int>(eyeL.x), static_cast<int>(eyeL.y), 9.5f * s,
                           ColorAlpha({255, 48, 42, 255}, 0.52f), ColorAlpha({255, 48, 42, 255}, 0.0f));
        DrawCircleGradient(static_cast<int>(eyeR.x), static_cast<int>(eyeR.y), 7.5f * s,
                           ColorAlpha({255, 48, 42, 255}, 0.52f), ColorAlpha({255, 48, 42, 255}, 0.0f));
        DrawLineEx({eyeL.x - 5.5f * s, eyeL.y - 6.5f * s}, {eyeL.x + 4.0f * s, eyeL.y - 3.0f * s}, 2.8f * s, INK);
        DrawLineEx({eyeR.x - 3.5f * s, eyeR.y - 2.5f * s}, {eyeR.x + 5.0f * s, eyeR.y - 6.0f * s}, 2.8f * s, INK);
    } else {
        // Droopy goofy brow ridge
        DrawLineEx({eyeL.x - 4.5f * s, eyeL.y - 6.2f * s}, {eyeL.x + 4.0f * s, eyeL.y - 5.5f * s}, 1.8f * s, skinShade);
        DrawLineEx({eyeR.x - 3.0f * s, eyeR.y - 4.8f * s}, {eyeR.x + 4.5f * s, eyeR.y - 5.8f * s}, 1.8f * s, skinShade);
    }

    // Newspaper Zombie reading spectacles (neat when calm, crooked & cracked when enraged!)
    if (isNews) {
        float gTilt = isEnraged ? 2.4f * s : 0.0f;
        DrawCircleLinesV({eyeL.x, eyeL.y + gTilt * 0.5f}, 6.2f * s, {48, 44, 54, 255});
        DrawCircleLinesV({eyeR.x, eyeR.y - gTilt * 0.5f}, 5.0f * s, {48, 44, 54, 255});
        DrawLineEx({eyeL.x + 5.8f * s, eyeL.y}, {eyeR.x - 4.6f * s, eyeR.y}, 1.8f * s, {48, 44, 54, 255});
        DrawLineEx({eyeR.x + 4.8f * s, eyeR.y - gTilt * 0.4f}, {hd.x + 14.0f * s, hd.y - 1.5f * s}, 1.6f * s, {48, 44, 54, 255});
        if (isEnraged) {
            // Crack across left lens!
            DrawLineEx({eyeL.x - 3.5f * s, eyeL.y - 3.5f * s}, {eyeL.x + 3.0f * s, eyeL.y + 4.0f * s}, 1.4f * s, WHITE);
        }
    }

    // Stray Hair Wisps (or spiky standing hair when Newspaper Zombie enrages!)
    if (isEnraged) {
        Color greyHair = {184, 190, 198, 255};
        for (int h = 0; h < 5; ++h) {
            float hx = hd.x - 8.0f * s + h * 4.5f * s;
            float spikeH = (11.0f + (h % 2) * 5.0f) * s;
            DrawTri({hx - 3.0f * s, hd.y - 12.5f * s}, {hx + 3.0f * s, hd.y - 12.5f * s},
                    {hx + (h - 2) * 2.0f * s, hd.y - 12.5f * s - spikeH}, INK);
            DrawTri({hx - 1.8f * s, hd.y - 13.0f * s}, {hx + 1.8f * s, hd.y - 13.0f * s},
                    {hx + (h - 2) * 1.8f * s, hd.y - 11.5f * s - spikeH * 0.85f}, greyHair);
        }
    } else if (armorStage == 0 || isNews) {
        Color hairCol = isNews ? Color{176, 182, 190, 255} : Color{54, 42, 34, 255};
        DrawLineEx({hd.x - 2.0f * s, hd.y - 14.0f * s}, {hd.x - 6.0f * s, hd.y - 21.0f * s}, 2.1f * s, hairCol);
        DrawLineEx({hd.x + 2.0f * s, hd.y - 14.5f * s}, {hd.x + 5.5f * s, hd.y - 22.0f * s}, 2.1f * s, hairCol);
        DrawLineEx({hd.x + 6.5f * s, hd.y - 12.5f * s}, {hd.x + 12.0f * s, hd.y - 17.5f * s}, 1.9f * s, hairCol);
    }

    // 6) Headgear Armor with 3-Stage Visual Degradation
    if (p.type == ZombieType::Conehead) {
        DrawConeheadArmor(hd, s, armorStage, p.chilled, flash);
    } else if (p.type == ZombieType::Buckethead) {
        DrawBucketheadArmor(hd, s, armorStage, p.chilled, flash);
    } else if (isFootball) {
        DrawFootballHelmet(hd, s, armorStage, p.chilled, flash);
    }

    // 7) Front Arm OR Universal <50% HP Missing Arm + Cartoon Bone Stub!
    Vector2 fShoulder{root.x + leanX + 9.0f * s, root.y - 3.5f * s};
    if (armMissing) {
        // Jagged torn sleeve cuff at shoulder + clean cartoon white bone stub!
        DrawCircleV(fShoulder, 5.2f * s, INK);
        DrawCircleV(fShoulder, 3.6f * s, {68, 34, 38, 255});
        Vector2 boneEnd{fShoulder.x - 6.5f * s, fShoulder.y + 4.5f * s};
        DrawLineEx(fShoulder, boneEnd, 4.6f * s, INK);
        DrawLineEx(fShoulder, boneEnd, 2.5f * s, {244, 240, 224, 255});
        DrawCircleV({boneEnd.x - 0.8f * s, boneEnd.y - 1.0f * s}, 2.2f * s, INK);
        DrawCircleV({boneEnd.x - 0.8f * s, boneEnd.y - 1.0f * s}, 1.3f * s, {248, 244, 232, 255});
        DrawCircleV({boneEnd.x + 1.0f * s, boneEnd.y + 1.0f * s}, 2.2f * s, INK);
        DrawCircleV({boneEnd.x + 1.0f * s, boneEnd.y + 1.0f * s}, 1.3f * s, {248, 244, 232, 255});
    } else {
        float armSwing = p.isBiting ? -std::sin(p.biteCycle * 2.0f) * 5.5f * s : -std::sin(p.animPhase) * 3.0f * s;
        Vector2 fElbow{fShoulder.x - 10.0f * s, fShoulder.y + 5.0f * s + armSwing * 0.4f};
        Vector2 fHand{fShoulder.x - 23.5f * s, fShoulder.y + 3.0f * s + armSwing};
        DrawCapsuleLimb(fShoulder, fElbow, 3.9f * s, coatBase, coatShade, 2.1f * s);
        DrawCapsuleLimb(fElbow, fHand, 3.3f * s, coatBase, coatShade, 2.0f * s);
        DrawZombieHand(fHand, s, skin, skinShade);

        // Newspaper held in front when calm/torn (stage 3 or 2)!
        if (isNews && armorStage > 0) {
            DrawNewspaperProp({fHand.x - 5.0f * s, fHand.y - 2.0f * s}, s, armorStage, p.chilled, flash);
        }
    }

    // 8) Chilled Frost Crystals & Cold Breath Cloud!
    if (p.chilled) {
        DrawIceCrystal({fShoulder.x + 2.0f * s, fShoulder.y - 4.0f * s}, s * 0.85f, 18.0f);
        DrawIceCrystal({root.x - 8.0f * s, root.y + 12.0f * s}, s * 0.72f, -24.0f);
        if (!p.inPool) {
            DrawIceCrystal({root.x + 7.0f * s, p.pos.y + 23.0f * s}, s * 0.70f, 12.0f);
        }
        // Drifting cold breath mist puff from mouth
        float puff = std::fmod(p.visualTime * 1.4f + p.animPhase * 0.2f, 1.0f);
        Vector2 breathPos{hd.x - (14.0f + puff * 14.0f) * s, hd.y + (6.0f - puff * 6.0f) * s};
        DrawCircleV(breathPos, (3.5f + puff * 4.5f) * s, ColorAlpha({206, 246, 255, 255}, (1.0f - puff) * 0.55f));
    }

    // 9) Clean Mini HP Bar when damaged
    if (p.showHpBar && p.hpRatio < 0.999f) {
        float barY = (armorStage > 0 && (p.type == ZombieType::Conehead || p.type == ZombieType::Buckethead))
                   ? (hd.y - 46.0f * s) : (hd.y - 28.0f * s);
        DrawZombieHpBar({p.pos.x, barY}, 42.0f * s, p.hpRatio, false);
    }
}

// ============================================================================
// GARGANTUAR TITAN (Muscular Giant + Back Basket Mini-Imp + Utility Pole!)
// ============================================================================
void DrawGargantuar(const ZombieRenderParams& p) {
    float s = p.scale * 1.46f;
    float flash = p.hitFlash;
    bool armDamaged = (p.hpRatio <= 0.50f);

    float stride = std::sin(p.animPhase);
    float stompBob = std::fabs(stride) * 4.0f * s;
    Vector2 root{p.pos.x, p.pos.y - stompBob};

    Color skin = ApplyTint({136, 174, 114, 255}, p.chilled, flash);
    Color skinHi = ApplyTint({168, 206, 140, 255}, p.chilled, flash);
    Color skinShade = ApplyTint({94, 128, 78, 255}, p.chilled, flash);
    Color denim = ApplyTint({64, 96, 146, 255}, p.chilled, flash);
    Color denimDark = ApplyTint({42, 64, 102, 255}, p.chilled, flash);
    Color shirt = ApplyTint({156, 128, 96, 255}, p.chilled, flash);
    Color woodPole = ApplyTint({132, 92, 54, 255}, p.chilled, flash);
    Color woodDark = ApplyTint({88, 58, 34, 255}, p.chilled, flash);

    if (!p.inPool) {
        DrawEllipse(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 31.0f * s),
                    30.0f * s, 10.5f * s, ColorAlpha(INK, 0.34f));
    }

    // 1) Woven Wicker Basket on Back + Mischievous Peeking Mini-Imp!
    Vector2 bsk{root.x + 16.5f * s, root.y - 12.0f * s};
    float impBounce = std::sin(p.visualTime * 6.5f + p.animPhase) * 2.2f * s;
    // Mini-Imp head & tiny arms peeking out above basket rim!
    Vector2 impHd{bsk.x + 1.0f * s, bsk.y - 11.0f * s + impBounce};
    DrawCircleV(impHd, 7.6f * s, INK);
    DrawCircleV(impHd, 6.0f * s, skinHi);
    // Imp goofy mismatched eyes + jagged cheeky grin!
    DrawCircleV({impHd.x - 2.5f * s, impHd.y - 1.2f * s}, 2.4f * s, {254, 246, 198, 255});
    DrawCircleV({impHd.x - 3.0f * s, impHd.y - 1.2f * s}, 1.0f * s, INK);
    DrawCircleV({impHd.x + 2.0f * s, impHd.y - 1.4f * s}, 1.8f * s, {254, 246, 198, 255});
    DrawCircleV({impHd.x + 1.6f * s, impHd.y - 1.4f * s}, 0.8f * s, INK);
    DrawRectangleRounded({impHd.x - 3.2f * s, impHd.y + 1.8f * s, 5.5f * s, 2.4f * s}, 0.4f, 4, {78, 24, 34, 255});
    // Tiny Imp waving arm
    DrawLineEx({impHd.x + 4.5f * s, impHd.y + 3.0f * s},
               {impHd.x + 9.5f * s, impHd.y - 2.5f * s - impBounce}, 3.4f * s, INK);
    DrawLineEx({impHd.x + 4.5f * s, impHd.y + 3.0f * s},
               {impHd.x + 9.5f * s, impHd.y - 2.5f * s - impBounce}, 1.8f * s, skin);

    // Woven wicker basket body
    Rectangle bskRect{bsk.x - 9.0f * s, bsk.y - 6.0f * s, 18.0f * s, 16.5f * s};
    DrawRectangleRounded(bskRect, 0.22f, 4, {178, 128, 68, 255});
    for (int w = 1; w <= 3; ++w) {
        float wy = bskRect.y + w * 4.0f * s;
        DrawLineEx({bskRect.x + 1.0f * s, wy}, {bskRect.x + bskRect.width - 1.0f * s, wy}, 1.4f * s, {118, 78, 36, 255});
    }
    DrawRectangleRoundedLinesEx(bskRect, 0.22f, 4, 2.0f * s, INK);

    // 2) Heavy Stomping Legs (submerged in Pool)
    if (!p.inPool) {
        float bStep = -stride * 6.5f * s;
        float fStep = stride * 6.5f * s;
        DrawCapsuleLimb({root.x - 7.0f * s, root.y + 12.0f * s}, {root.x - 8.5f * s + bStep, p.pos.y + 27.5f * s},
                        5.2f * s, denimDark, denimDark, 2.2f * s);
        DrawCapsuleLimb({root.x + 6.5f * s, root.y + 12.0f * s}, {root.x + 7.5f * s + fStep, p.pos.y + 28.0f * s},
                        5.5f * s, denim, denimDark, 2.2f * s);
        DrawEllipse(static_cast<int>(root.x - 12.0f * s + bStep), static_cast<int>(p.pos.y + 28.5f * s), 8.2f * s, 4.4f * s, INK);
        DrawEllipse(static_cast<int>(root.x - 12.0f * s + bStep), static_cast<int>(p.pos.y + 28.5f * s), 6.2f * s, 2.9f * s, {68, 48, 36, 255});
        DrawEllipse(static_cast<int>(root.x + 3.5f * s + fStep), static_cast<int>(p.pos.y + 29.0f * s), 8.6f * s, 4.6f * s, INK);
        DrawEllipse(static_cast<int>(root.x + 3.5f * s + fStep), static_cast<int>(p.pos.y + 29.0f * s), 6.5f * s, 3.0f * s, {82, 58, 42, 255});
    }

    // 3) Massive Hunched Muscular Torso + Ripped Denim Overalls!
    DrawEllipse(static_cast<int>(root.x - 1.0f * s), static_cast<int>(root.y - 2.0f * s), 19.5f * s, 18.5f * s, INK);
    DrawEllipse(static_cast<int>(root.x - 1.0f * s), static_cast<int>(root.y - 2.0f * s), 17.0f * s, 16.0f * s, shirt);
    // Broad green muscular trapezius / shoulders
    DrawEllipse(static_cast<int>(root.x + 1.5f * s), static_cast<int>(root.y - 12.5f * s), 16.0f * s, 8.5f * s, skin);
    // Ripped denim overalls front bib & waist
    DrawQuadOutlined({root.x - 12.5f * s, root.y - 3.5f * s}, {root.x + 10.5f * s, root.y - 3.5f * s},
                     {root.x + 12.5f * s, root.y + 14.5f * s}, {root.x - 13.5f * s, root.y + 14.5f * s},
                     denim, 2.2f * s, INK);
    // Overall shoulder straps + brass button
    DrawLineEx({root.x - 8.0f * s, root.y - 3.5f * s}, {root.x - 6.0f * s, root.y - 14.5f * s}, 4.2f * s, denim);
    DrawLineEx({root.x + 5.5f * s, root.y - 3.5f * s}, {root.x + 4.5f * s, root.y - 14.5f * s}, 4.2f * s, denim);
    DrawCircleV({root.x - 7.5f * s, root.y - 1.5f * s}, 2.2f * s, Palette::UI_GOLD);
    DrawCircleV({root.x + 5.2f * s, root.y - 1.5f * s}, 2.2f * s, Palette::UI_GOLD);
    // Brown heavy belt
    DrawLineEx({root.x - 13.5f * s, root.y + 8.5f * s}, {root.x + 12.5f * s, root.y + 8.5f * s}, 4.0f * s, {78, 48, 28, 255});

    if (p.inPool) {
        DrawPoolDuckyRing({root.x, root.y + 11.0f * s}, s * 0.92f, p.visualTime, p.animPhase, p.chilled, flash);
    }

    // 4) Small Fierce Hunched Gargantuar Head!
    Vector2 hd{root.x - 10.5f * s, root.y - 17.5f * s};
    DrawEllipse(static_cast<int>(hd.x), static_cast<int>(hd.y), 12.8f * s, 11.6f * s, INK);
    DrawEllipse(static_cast<int>(hd.x), static_cast<int>(hd.y), 10.8f * s, 9.6f * s, skin);
    DrawEllipse(static_cast<int>(hd.x - 2.0f * s), static_cast<int>(hd.y - 4.5f * s), 5.5f * s, 3.0f * s, skinHi);
    // Forehead stitched battle scar!
    DrawLineEx({hd.x - 2.5f * s, hd.y - 8.0f * s}, {hd.x + 5.0f * s, hd.y - 4.5f * s}, 1.5f * s, {82, 48, 52, 255});
    // Heavy angry brow + intense yellow eyes
    DrawCircleV({hd.x - 4.8f * s, hd.y - 1.5f * s}, 3.1f * s, {254, 244, 188, 255});
    DrawCircleV({hd.x - 5.5f * s, hd.y - 1.5f * s}, 1.4f * s, INK);
    DrawCircleV({hd.x + 1.8f * s, hd.y - 1.8f * s}, 2.6f * s, {254, 244, 188, 255});
    DrawCircleV({hd.x + 1.2f * s, hd.y - 1.8f * s}, 1.2f * s, INK);
    DrawLineEx({hd.x - 8.5f * s, hd.y - 5.0f * s}, {hd.x + 5.5f * s, hd.y - 4.0f * s}, 2.6f * s, INK);
    // Clenched jagged underbite jaw
    Rectangle jaw{hd.x - 9.0f * s, hd.y + 3.0f * s, 11.0f * s, 4.4f * s};
    DrawRectangleRounded(jaw, 0.35f, 4, {76, 26, 36, 255});
    for (int t = 0; t < 3; ++t) {
        DrawRectangle(static_cast<int>(jaw.x + (1.5f + t * 3.2f) * s), static_cast<int>(jaw.y + 1.0f * s),
                      static_cast<int>(2.1f * s), static_cast<int>(2.4f * s), {248, 240, 198, 255});
    }

    // 5) Massive Wooden Utility Pole with Crossbar, Teal Ceramic Insulators & Coiled Wire!
    float slamPhase = p.isBiting ? std::max(0.0f, std::sin(p.biteCycle * 1.4f)) : 0.0f;
    float poleAngle = -0.35f - slamPhase * 1.25f; // swings down violently when smashing!
    Vector2 grip{root.x + 8.5f * s, root.y - 2.0f * s};
    Vector2 poleDir{std::sin(poleAngle), -std::cos(poleAngle)};
    Vector2 polePerp{-poleDir.y, poleDir.x};
    Vector2 poleBot{grip.x - poleDir.x * 10.0f * s, grip.y - poleDir.y * 10.0f * s};
    Vector2 poleTop{grip.x + poleDir.x * 46.0f * s, grip.y + poleDir.y * 46.0f * s};

    // Pole timber shaft with dark outline & grain
    DrawLineEx(poleBot, poleTop, 9.5f * s, INK);
    DrawLineEx(poleBot, poleTop, 6.2f * s, woodPole);
    DrawLineEx({poleBot.x + polePerp.x * 1.5f * s, poleBot.y + polePerp.y * 1.5f * s},
               {poleTop.x + polePerp.x * 1.5f * s, poleTop.y + polePerp.y * 1.5f * s}, 2.2f * s, woodDark);

    // Utility crossbar near top of pole
    Vector2 crossMid{grip.x + poleDir.x * 38.0f * s, grip.y + poleDir.y * 38.0f * s};
    Vector2 crossL{crossMid.x - polePerp.x * 12.5f * s, crossMid.y - polePerp.y * 12.5f * s};
    Vector2 crossR{crossMid.x + polePerp.x * 12.5f * s, crossMid.y + polePerp.y * 12.5f * s};
    DrawLineEx(crossL, crossR, 6.0f * s, INK);
    DrawLineEx(crossL, crossR, 3.6f * s, woodPole);

    // Twin glossy teal ceramic insulators + coiled dark copper wire!
    Vector2 insL{crossL.x + poleDir.x * 3.8f * s, crossL.y + poleDir.y * 3.8f * s};
    Vector2 insR{crossR.x + poleDir.x * 3.8f * s, crossR.y + poleDir.y * 3.8f * s};
    DrawCircleV(insL, 3.4f * s, INK);
    DrawCircleV(insL, 2.1f * s, {72, 212, 206, 255});
    DrawCircleV(insR, 3.4f * s, INK);
    DrawCircleV(insR, 2.1f * s, {72, 212, 206, 255});
    // Coiled wire wrapped around shaft
    Vector2 wMid1{grip.x + poleDir.x * 26.0f * s, grip.y + poleDir.y * 26.0f * s};
    Vector2 wMid2{grip.x + poleDir.x * 32.0f * s, grip.y + poleDir.y * 32.0f * s};
    DrawLineEx(insL, {wMid2.x - polePerp.x * 5.0f * s, wMid2.y - polePerp.y * 5.0f * s}, 1.8f * s, {48, 54, 66, 255});
    DrawLineEx(insR, {wMid1.x + polePerp.x * 5.5f * s, wMid1.y + polePerp.y * 5.5f * s}, 1.8f * s, {48, 54, 66, 255});

    // Huge knotted front muscular arm gripping the utility pole!
    Vector2 fSh{root.x + 8.5f * s, root.y - 8.5f * s};
    DrawCapsuleLimb(fSh, grip, 5.2f * s, skin, skinShade, 2.2f * s);
    DrawCircleV(grip, 6.2f * s, INK);
    DrawCircleV(grip, 4.4f * s, skin);
    if (armDamaged) {
        // Battle-worn wrapped bandage & bruises on Gargantuar's arm below 50% HP!
        DrawLineEx({fSh.x - 3.0f * s, fSh.y + 3.0f * s}, {fSh.x + 4.5f * s, fSh.y + 4.5f * s}, 3.2f * s, {240, 234, 214, 255});
        DrawCircleV({root.x - 2.0f * s, root.y + 2.0f * s}, 3.0f * s, ColorAlpha({122, 54, 88, 255}, 0.65f));
    }

    if (p.chilled) {
        DrawIceCrystal({fSh.x + 3.0f * s, fSh.y - 5.0f * s}, s * 0.95f, 15.0f);
        DrawIceCrystal({root.x - 10.0f * s, root.y + 10.0f * s}, s * 0.85f, -20.0f);
    }

    if (p.showHpBar) {
        DrawZombieHpBar({p.pos.x, root.y - 52.0f * s}, 66.0f * p.scale, p.hpRatio, false);
    }
}

// ============================================================================
// DR. ZOMBOSS ROOF MECHA (Boss 5-10 — Riveted Steel Zombot + Cockpit Dome!)
// ============================================================================
void DrawZombossMecha(const ZombieRenderParams& p) {
    float s = p.scale;
    float flash = p.hitFlash;
    float bob = std::sin(p.animPhase) * 5.5f * s;
    float pistonShift = std::sin(p.animPhase * 2.0f) * 5.0f * s;
    float jawChomp = (0.5f + 0.5f * std::sin(p.animPhase * 1.6f)) * 5.5f * s;

    Vector2 c{p.pos.x, p.pos.y + bob};

    Color steelBase = ApplyTint({104, 114, 134, 255}, p.chilled, flash);
    Color steelLit = ApplyTint({156, 168, 190, 255}, p.chilled, flash);
    Color steelDark = ApplyTint({58, 66, 82, 255}, p.chilled, flash);
    Color rivetCol = {202, 212, 226, 255};
    Color hazardYel = {246, 194, 38, 255};
    Color skin = ApplyTint({146, 192, 124, 255}, p.chilled, flash);

    // Massive dark contact shadow on stormy roof tiles
    DrawEllipse(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + 94.0f * s),
                68.0f * s, 21.0f * s, ColorAlpha(INK, 0.42f));

    // 1) Twin Slanted Exhaust Stacks on upper back + animated billowing smoke puffs!
    for (int side = 0; side < 2; ++side) {
        float sx = c.x + (side == 0 ? 32.0f : 48.0f) * s;
        Vector2 exBase{sx, c.y - 34.0f * s};
        Vector2 exTop{sx + 12.0f * s, c.y - 68.0f * s};
        DrawLineEx(exBase, exTop, 11.5f * s, INK);
        DrawLineEx(exBase, exTop, 7.5f * s, steelDark);
        DrawLineEx({exBase.x - 1.5f * s, exBase.y}, {exTop.x - 1.5f * s, exTop.y}, 2.2f * s, steelLit);

        // Drifting smoke puffs rising from exhaust
        for (int k = 0; k < 3; ++k) {
            float cyc = std::fmod(p.visualTime * 0.85f + side * 0.45f + k * 0.33f, 1.0f);
            Vector2 smPos{exTop.x + (4.0f + cyc * 24.0f) * s, exTop.y - (6.0f + cyc * 34.0f) * s};
            float smR = (5.5f + cyc * 11.0f) * s;
            DrawCircleV(smPos, smR, ColorAlpha({148, 156, 170, 255}, (1.0f - cyc) * 0.50f));
        }
    }

    // 2) Stomping Armored Mecha Legs + Hydraulic Knee Pistons + Claw Feet
    for (int side = -1; side <= 1; side += 2) {
        float lx = c.x + side * 28.0f * s;
        float legShift = (side < 0 ? 1.0f : -1.0f) * std::sin(p.animPhase) * 3.5f * s;
        Rectangle leg{lx - 15.0f * s, c.y + 32.0f * s + legShift, 30.0f * s, 54.0f * s};
        DrawRectangleRounded(leg, 0.20f, 6, steelDark);
        DrawRectangleRounded({leg.x + 3.0f * s, leg.y + 3.0f * s, 9.0f * s, leg.height - 8.0f * s}, 0.2f, 4, steelBase);
        DrawRectangleRoundedLinesEx(leg, 0.20f, 6, 3.0f * s, INK);
        // Knee piston bolt
        DrawCircleV({lx, leg.y + 22.0f * s}, 6.5f * s, INK);
        DrawCircleV({lx, leg.y + 22.0f * s}, 4.2f * s, hazardYel);
        // Armored iron claw foot
        Rectangle foot{lx - 21.0f * s, p.pos.y + 78.0f * s, 38.0f * s, 16.0f * s};
        DrawRectangleRounded(foot, 0.35f, 6, steelBase);
        DrawRectangleRoundedLinesEx(foot, 0.35f, 6, 2.8f * s, INK);
    }

    // 3) Hydraulic Moving Shoulder Pistons & Giant Claws!
    for (int side = -1; side <= 1; side += 2) {
        float px = c.x + side * 56.0f * s;
        float py = c.y - 26.0f * s + (side < 0 ? pistonShift : -pistonShift);
        // Hydraulic chrome rod
        DrawLineEx({px, c.y - 46.0f * s}, {px, py + 12.0f * s}, 8.0f * s, INK);
        DrawLineEx({px, c.y - 46.0f * s}, {px, py + 12.0f * s}, 4.5f * s, rivetCol);
        // Armored pauldron dome
        DrawCircleV({px, py}, 15.5f * s, INK);
        DrawCircleV({px, py}, 12.6f * s, steelBase);
        DrawCircleV({px - 2.5f * s, py - 3.0f * s}, 5.5f * s, steelLit);
        // Hanging mechanical forearm + pincer claw
        Vector2 clawPos{px + side * 4.0f * s, py + 36.0f * s};
        DrawCapsuleLimb({px, py + 10.0f * s}, clawPos, 7.5f * s, steelDark, steelDark, 2.6f * s);
        DrawCircleV(clawPos, 9.5f * s, INK);
        DrawCircleV(clawPos, 6.8f * s, steelBase);
    }

    // 4) Riveted Gunmetal Steel Armored Main Chassis / Head-Torso!
    Rectangle torso{c.x - 54.0f * s, c.y - 54.0f * s, 108.0f * s, 96.0f * s};
    DrawRectangleRounded(torso, 0.16f, 8, steelBase);
    // Bevel metallic highlights & lower shadow plate
    DrawRectangleRounded({torso.x + 5.0f * s, torso.y + 4.0f * s, torso.width - 10.0f * s, 18.0f * s},
                         0.25f, 6, steelLit);
    DrawRectangleRounded({torso.x + 4.0f * s, torso.y + torso.height - 22.0f * s, torso.width - 8.0f * s, 18.0f * s},
                         0.25f, 6, steelDark);
    DrawRectangleRoundedLinesEx(torso, 0.16f, 8, 3.6f * s, INK);

    // Warning yellow/black hazard stripe strip along bottom armor skirt
    Rectangle hazBar{torso.x + 10.0f * s, torso.y + torso.height - 13.0f * s, torso.width - 20.0f * s, 8.0f * s};
    DrawRectangleRec(hazBar, hazardYel);
    for (int st = 0; st < 6; ++st) {
        float sx = hazBar.x + st * 15.0f * s;
        DrawTri({sx, hazBar.y + hazBar.height}, {sx + 7.0f * s, hazBar.y + hazBar.height}, {sx + 10.0f * s, hazBar.y}, INK);
    }
    DrawRectangleLinesEx(hazBar, 1.6f * s, INK);

    // Corner steel rivets
    Vector2 rivets[4] = {
        {torso.x + 9.0f * s, torso.y + 10.0f * s},
        {torso.x + torso.width - 9.0f * s, torso.y + 10.0f * s},
        {torso.x + 9.0f * s, torso.y + torso.height - 20.0f * s},
        {torso.x + torso.width - 9.0f * s, torso.y + torso.height - 20.0f * s}
    };
    for (const auto& rv : rivets) {
        DrawCircleV(rv, 3.2f * s, INK);
        DrawCircleV(rv, 1.9f * s, rivetCol);
    }

    // 5) Twin Glowing Crimson Optical Eyes + Animated Cross-Star Lens Flare!
    float pulse = 0.85f + 0.15f * std::sin(p.visualTime * 7.5f);
    Vector2 eyePos[2] = {{c.x - 24.0f * s, c.y - 20.0f * s}, {c.x + 12.0f * s, c.y - 20.0f * s}};
    for (const auto& ep : eyePos) {
        DrawCircleV(ep, 13.5f * s, INK);
        DrawCircleV(ep, 10.8f * s, {146, 18, 22, 255});
        DrawCircleV(ep, 8.6f * s, {255, 58, 48, 255});
        DrawCircleV({ep.x - 2.2f * s, ep.y - 2.2f * s}, 3.6f * s, {255, 228, 198, 255});
        // Pulsing red halo + crisp horizontal & vertical lens flare!
        DrawCircleGradient(static_cast<int>(ep.x), static_cast<int>(ep.y), 24.0f * s * pulse,
                           ColorAlpha({255, 48, 42, 255}, 0.48f), ColorAlpha({255, 48, 42, 255}, 0.0f));
        DrawLineEx({ep.x - 22.0f * s * pulse, ep.y}, {ep.x + 22.0f * s * pulse, ep.y},
                   2.2f * s, ColorAlpha({255, 196, 176, 255}, 0.72f));
        DrawLineEx({ep.x, ep.y - 14.0f * s * pulse}, {ep.x, ep.y + 14.0f * s * pulse},
                   1.8f * s, ColorAlpha({255, 196, 176, 255}, 0.62f));
    }
    // Angry sloped armored brow ridge over eyes
    DrawLineEx({c.x - 39.0f * s, c.y - 34.0f * s}, {c.x - 8.0f * s, c.y - 27.0f * s}, 4.5f * s, INK);
    DrawLineEx({c.x - 3.0f * s, c.y - 27.0f * s}, {c.x + 28.0f * s, c.y - 34.0f * s}, 4.5f * s, INK);

    // 6) Articulated Steel-Toothed Mechanical Chomping Jaw!
    Rectangle jaw{c.x - 38.0f * s, c.y + 2.0f * s, 66.0f * s, 21.0f * s + jawChomp};
    DrawRectangleRounded(jaw, 0.24f, 6, {34, 38, 48, 255});
    DrawRectangleRoundedLinesEx(jaw, 0.24f, 6, 2.8f * s, INK);
    for (int t = 0; t < 5; ++t) {
        float tx = jaw.x + (5.0f + t * 11.8f) * s;
        // Upper metallic fangs
        DrawRectangle(static_cast<int>(tx), static_cast<int>(jaw.y + 2.5f * s),
                      static_cast<int>(8.0f * s), static_cast<int>(7.5f * s), {226, 232, 240, 255});
        // Lower metallic fangs moving with chomp
        DrawRectangle(static_cast<int>(tx + 1.0f * s), static_cast<int>(jaw.y + jaw.height - 9.5f * s),
                      static_cast<int>(7.0f * s), static_cast<int>(7.0f * s), {192, 200, 214, 255});
    }

    // Battle-damaged sparks & scorch streaks when Boss HP < 55%!
    if (p.hpRatio < 0.55f) {
        DrawLineEx({torso.x + 18.0f * s, torso.y + 42.0f * s}, {torso.x + 36.0f * s, torso.y + 52.0f * s}, 2.4f * s, INK);
        DrawLineEx({torso.x + 76.0f * s, torso.y + 24.0f * s}, {torso.x + 92.0f * s, torso.y + 38.0f * s}, 2.4f * s, INK);
        if (std::fmod(p.visualTime * 6.0f, 1.0f) < 0.45f) {
            DrawCircleV({torso.x + 84.0f * s, torso.y + 31.0f * s}, 4.5f * s, {255, 232, 86, 255});
        }
    }

    // 7) Glossy Reflective Cyan Glass Cockpit Dome with Dr. Zomboss Inside!
    Vector2 domeC{c.x - 4.0f * s, c.y - 70.0f * s};
    // Metallic collar ring supporting the glass dome
    DrawEllipse(static_cast<int>(domeC.x), static_cast<int>(domeC.y + 18.0f * s), 33.0f * s, 9.0f * s, INK);
    DrawEllipse(static_cast<int>(domeC.x), static_cast<int>(domeC.y + 18.0f * s), 30.0f * s, 6.8f * s, steelDark);
    // Dome interior backdrop
    DrawCircleV(domeC, 31.0f * s, INK);
    DrawCircleV(domeC, 27.5f * s, {36, 72, 92, 255});

    // Dr. Zomboss himself inside the cockpit!
    // White mad-scientist lab coat collar
    DrawTri({domeC.x - 14.0f * s, domeC.y + 18.0f * s},
            {domeC.x + 14.0f * s, domeC.y + 18.0f * s},
            {domeC.x, domeC.y + 4.0f * s}, {244, 246, 250, 255});
    DrawTri({domeC.x - 4.0f * s, domeC.y + 10.0f * s},
            {domeC.x + 4.0f * s, domeC.y + 10.0f * s},
            {domeC.x, domeC.y + 18.0f * s}, {202, 42, 48, 255}); // Tiny red lab tie!
    // Oversized iconic mega-brain cranium!
    DrawEllipse(static_cast<int>(domeC.x), static_cast<int>(domeC.y - 5.5f * s), 18.5f * s, 15.5f * s, INK);
    DrawEllipse(static_cast<int>(domeC.x), static_cast<int>(domeC.y - 5.5f * s), 16.2f * s, 13.4f * s, skin);
    // Brain ridges/creases on oversized forehead
    DrawLineEx({domeC.x - 6.0f * s, domeC.y - 13.0f * s}, {domeC.x - 2.0f * s, domeC.y - 8.0f * s}, 1.6f * s, {92, 134, 78, 255});
    DrawLineEx({domeC.x + 5.0f * s, domeC.y - 13.5f * s}, {domeC.x + 2.0f * s, domeC.y - 8.5f * s}, 1.6f * s, {92, 134, 78, 255});
    // Mad-scientist red goggles + wicked grin!
    DrawCircleV({domeC.x - 6.5f * s, domeC.y + 0.5f * s}, 4.8f * s, INK);
    DrawCircleV({domeC.x + 4.5f * s, domeC.y + 0.5f * s}, 4.8f * s, INK);
    DrawCircleV({domeC.x - 6.5f * s, domeC.y + 0.5f * s}, 3.4f * s, {255, 86, 72, 255});
    DrawCircleV({domeC.x + 4.5f * s, domeC.y + 0.5f * s}, 3.4f * s, {255, 86, 72, 255});
    DrawCircleV({domeC.x - 7.5f * s, domeC.y - 0.5f * s}, 1.2f * s, WHITE);
    DrawCircleV({domeC.x + 3.5f * s, domeC.y - 0.5f * s}, 1.2f * s, WHITE);
    DrawLineEx({domeC.x - 5.0f * s, domeC.y + 7.5f * s}, {domeC.x + 3.5f * s, domeC.y + 6.5f * s}, 2.2f * s, INK);

    // Translucent glossy cyan cockpit glass overlay + curved reflection crescent!
    DrawCircleV(domeC, 27.5f * s, ColorAlpha({134, 224, 255, 255}, 0.34f));
    DrawEllipse(static_cast<int>(domeC.x - 11.0f * s), static_cast<int>(domeC.y - 13.0f * s),
                8.5f * s, 4.2f * s, ColorAlpha(WHITE, 0.58f));
    DrawCircleLinesV(domeC, 27.5f * s, ColorAlpha({216, 248, 255, 255}, 0.78f));

    // 8) Big Golden Boss HP Bar + Title
    if (p.showHpBar) {
        float barY = c.y - 118.0f * s;
        DrawZombieHpBar({c.x, barY}, 136.0f * s, p.hpRatio, true);
        UIHelper::DrawCenteredOutlinedText("DR. ZOMBOSS", static_cast<int>(c.x),
                                           static_cast<int>(barY - 18.0f * s),
                                           std::max(10, static_cast<int>(13.0f * s)),
                                           Palette::UI_GOLD, INK, 2);
    }
}

void DrawFrozenIceBlock(Vector2 pos, float s, bool isGiant, bool isBoss) {
    float halfW = isBoss ? (54.0f * s) : (isGiant ? (34.0f * s) : (22.0f * s));
    float topY = isBoss ? (pos.y - 102.0f * s) : (isGiant ? (pos.y - 76.0f * s) : (pos.y - 54.0f * s));
    float botY = pos.y + (isBoss ? 22.0f * s : 16.0f * s);
    Rectangle box{pos.x - halfW, topY, halfW * 2.0f, botY - topY};

    // Translucent glacier ice block
    DrawRectangleRounded(box, 0.14f, 6, ColorAlpha({142, 232, 255, 255}, 0.36f));
    // Faceted diagonal sheen stripes
    DrawLineEx({box.x + 5.0f * s, box.y + box.height * 0.28f},
               {box.x + box.width * 0.42f, box.y + 5.0f * s}, 4.0f * s, ColorAlpha(WHITE, 0.52f));
    DrawLineEx({box.x + box.width * 0.22f, box.y + box.height * 0.85f},
               {box.x + box.width * 0.86f, box.y + box.height * 0.22f}, 3.0f * s, ColorAlpha({216, 250, 255, 255}, 0.42f));
    // Crisp frosty crystal rim
    DrawRectangleRoundedLinesEx(box, 0.14f, 6, 2.4f * s, ColorAlpha({206, 248, 255, 255}, 0.88f));
    // Base ice shards around feet
    DrawIceCrystal({pos.x - halfW * 0.72f, botY - 2.0f * s}, s * 1.05f, -18.0f);
    DrawIceCrystal({pos.x + halfW * 0.68f, botY - 2.0f * s}, s * 1.0f, 16.0f);
}

} // namespace

void DrawZombieDetailed(const ZombieRenderParams& p) {
    if (p.type == ZombieType::Zomboss) {
        DrawZombossMecha(p);
    } else if (p.type == ZombieType::Gargantuar) {
        DrawGargantuar(p);
    } else {
        DrawStandardZombie(p);
    }
    if (p.frozen) {
        DrawFrozenIceBlock(p.pos, p.scale, p.type == ZombieType::Gargantuar, p.type == ZombieType::Zomboss);
    }
}

void DrawZombie(const zombie::ZombieEntity& z, float visualTime, bool showHpBar) {
    ZombieRenderParams p;
    p.type = z.type;
    p.pos = {z.x, z.y};
    p.scale = 1.0f;
    p.animPhase = z.animPhase;
    p.biteCycle = z.biteCycleTimer;
    p.hpRatio = std::clamp(z.hp / std::max(1.0f, z.maxHp), 0.0f, 1.0f);
    p.hitFlash = z.hitFlash;
    p.armorBreakFlash = z.armorBreakFlash;
    p.visualTime = visualTime;
    p.isBiting = z.isBiting;
    p.inPool = z.inPool;
    p.chilled = (z.chillTimer > 0.0f || z.freezeTimer > 0.0f);
    p.frozen = (z.freezeTimer > 0.0f);
    p.enraged = z.enraged;
    p.showHpBar = showHpBar;
    p.isPreview = false;
    DrawZombieDetailed(p);
}

void DrawZombiePreview(zombie::ZombieType type, Vector2 center, float scale, float animPhase,
                       float hpRatio, bool inPool, bool chilled, bool enraged) {
    ZombieRenderParams p;
    p.type = type;
    p.pos = center;
    p.scale = (type == ZombieType::Zomboss) ? (scale * 0.46f)
            : ((type == ZombieType::Gargantuar) ? (scale * 0.72f) : scale);
    p.animPhase = animPhase;
    p.biteCycle = 0.0f;
    p.hpRatio = hpRatio;
    p.visualTime = animPhase * 0.35f;
    p.inPool = inPool;
    p.chilled = chilled;
    p.enraged = enraged;
    p.showHpBar = false;
    p.isPreview = true;
    DrawZombieDetailed(p);
}

} // namespace ZombieEnemyArt

} // namespace trp
