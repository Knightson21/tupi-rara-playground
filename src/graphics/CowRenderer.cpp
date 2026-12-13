#include "graphics/CowRenderer.hpp"

#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

namespace CowRenderer {

namespace {

inline float Cross2D(Vector2 a, Vector2 b, Vector2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

void DrawSafeTri(Vector2 a, Vector2 b, Vector2 c, Color color) {
    if (Cross2D(a, b, c) < 0.0f) {
        DrawTriangle(a, b, c, color);
    } else {
        DrawTriangle(a, c, b, color);
    }
}

void DrawInkCircle(Vector2 c, float r, Color fill, float outline) {
    DrawCircleV(c, r + outline, Palette::INK);
    DrawCircleV(c, r, fill);
}

void DrawInkEllipse(float cx, float cy, float rx, float ry, Color fill, float outline) {
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx + outline, ry + outline, Palette::INK);
    DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, fill);
}

// Draws a smooth hand-drawn curved cartoon horn using segmented quadratic bezier ribbons
void DrawCurvedHorn(Vector2 base, Vector2 ctrl, Vector2 tip, float baseW, Color hornBase, Color hornLight, float ink) {
    constexpr int segs = 7;
    Vector2 pts[segs + 1];
    float widths[segs + 1];
    for (int i = 0; i <= segs; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(segs);
        float u = 1.0f - t;
        pts[i] = {
            u * u * base.x + 2.0f * u * t * ctrl.x + t * t * tip.x,
            u * u * base.y + 2.0f * u * t * ctrl.y + t * t * tip.y
        };
        widths[i] = std::max(1.8f, baseW * (1.0f - t * 0.82f));
    }
    // Outer ink contour
    for (int i = 0; i < segs; ++i) {
        DrawLineEx(pts[i], pts[i + 1], widths[i] + ink * 1.9f, Palette::INK);
        DrawCircleV(pts[i], widths[i] * 0.5f + ink * 0.95f, Palette::INK);
    }
    DrawCircleV(pts[segs], widths[segs] * 0.5f + ink * 0.85f, Palette::INK);

    // Base warm ivory/gold horn body
    for (int i = 0; i < segs; ++i) {
        DrawLineEx(pts[i], pts[i + 1], widths[i], hornBase);
        DrawCircleV(pts[i], widths[i] * 0.5f, hornBase);
    }
    DrawCircleV(pts[segs], widths[segs] * 0.5f, hornLight);

    // Sunlit inner gleam along upper curve
    for (int i = 1; i < segs; ++i) {
        DrawLineEx({pts[i - 1].x, pts[i - 1].y - widths[i - 1] * 0.14f},
                   {pts[i].x, pts[i].y - widths[i] * 0.14f},
                   std::max(1.2f, widths[i] * 0.36f), hornLight);
    }
}

// Organic multi-lobed hand-painted cow blotch (much richer than plain circles!)
void DrawOrganicSpot(Vector2 center, float rx, float ry, Color col, float dir) {
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y), rx, ry, col);
    DrawEllipse(static_cast<int>(center.x + dir * rx * 0.42f), static_cast<int>(center.y - ry * 0.24f),
                rx * 0.62f, ry * 0.68f, col);
    DrawEllipse(static_cast<int>(center.x - dir * rx * 0.38f), static_cast<int>(center.y + ry * 0.26f),
                rx * 0.54f, ry * 0.56f, col);
    // Subtle warm edge highlight inside dark spot for painterly storybook finish
    DrawEllipse(static_cast<int>(center.x - dir * rx * 0.12f), static_cast<int>(center.y - ry * 0.18f),
                rx * 0.34f, ry * 0.28f, ColorAlpha(ColorBrightness(col, 0.22f), 0.55f));
}

void DrawPremiumLeg(Vector2 hip, float strideX, float legW, float legH, Color furCol, bool backLeg, float ink) {
    Vector2 ankle{hip.x + strideX, hip.y + legH * 0.72f};
    Vector2 hoof{ankle.x + strideX * 0.18f, hip.y + legH};
    Color legFill = backLeg ? ColorBrightness(furCol, -0.11f) : furCol;
    Color hoofCol = backLeg ? Color{72, 50, 48, 255} : Color{94, 66, 62, 255};

    // Soft curved leg silhouette with warm ink contour
    DrawLineEx(hip, ankle, legW + ink * 1.6f, Palette::INK);
    DrawCircleV(ankle, legW * 0.5f + ink * 0.8f, Palette::INK);
    DrawLineEx(hip, ankle, legW, legFill);
    DrawCircleV(ankle, legW * 0.5f, legFill);

    // Expressive rounded cloven hoof with sunlit glint
    Rectangle hRect{hoof.x - legW * 0.62f, hoof.y - legH * 0.32f, legW * 1.24f, legH * 0.38f};
    DrawRectangleRounded(hRect, 0.48f, 6, hoofCol);
    DrawRectangleRounded({hRect.x + 1.5f, hRect.y + 1.5f, hRect.width * 0.42f, hRect.height * 0.36f},
                         0.5f, 4, ColorAlpha(WHITE, 0.28f));
    DrawRectangleRoundedLinesEx(hRect, 0.48f, 6, ink * 0.85f, Palette::INK);
}

} // namespace

void DrawPremiumCow(const CowDrawParams& p) {
    const float dir = (p.dir >= 0.0f) ? 1.0f : -1.0f;
    const bool isRodeo  = (p.sizeClass == CowSizeClass::HubRodeo);
    const bool isSmall  = (p.sizeClass == CowSizeClass::Small);
    const bool isLarge  = (p.sizeClass == CowSizeClass::Large);
    const bool isRocket = (p.sizeClass == CowSizeClass::Rocket);
    const bool isGolden = (p.sizeClass == CowSizeClass::Golden);
    const bool isHeavy  = isLarge || isGolden;

    const float ink = isHeavy ? 3.0f : (isRodeo ? 2.4f : 2.6f);

    float squash = isRodeo ? 0.0f : std::sin(p.animPhase * 2.0f) * (p.isClashing ? 0.035f : 0.055f);
    float bodyW = isRodeo ? 62.0f : (p.halfWidth * 1.76f * (1.0f + squash));
    float bodyH = isRodeo ? 38.0f : ((isSmall ? 29.0f : (isHeavy ? 51.0f : (isRocket ? 34.0f : 39.0f))) * (1.0f - squash * 0.55f));

    float bob = isRodeo ? 0.0f : (std::fabs(std::sin(p.animPhase)) * (p.isClashing ? 2.8f : (isRocket ? 3.2f : 5.2f)));
    float jitterX = p.isBeingPushed ? std::sin(p.elapsedTime * 45.0f + p.idSeed) * 2.2f : 0.0f;
    Vector2 c{p.pos.x + jitterX, p.pos.y - bob};

    // Warm hand-painted ivory-cream fur palette (or shimmering Gold for Sapi Emas!)
    Color furLight = isGolden ? Color{255, 248, 174, 255}
                   : (isLarge ? Color{255, 248, 232, 255} : Color{255, 253, 247, 255});
    Color furMid   = isGolden ? Color{252, 212, 68, 255}
                   : (isLarge ? Color{248, 236, 214, 255} : Color{250, 244, 234, 255});
    Color furShade = isGolden ? Color{212, 154, 28, 255}
                   : (isLarge ? Color{216, 194, 166, 255} : Color{224, 210, 194, 255});
    Color spotCol  = isGolden ? Color{176, 114, 18, 255} : p.spotColor;

    // 1. Boost / Golden comic aura & motion wind lines behind cow
    if (p.boosted || isGolden) {
        float pulse = 1.0f + 0.14f * std::sin(p.elapsedTime * 18.0f + p.idSeed);
        UIHelper::DrawComicStarburst({c.x, c.y - 3.0f}, p.halfWidth * 0.88f * pulse, p.halfWidth * 1.32f * pulse,
                                     10, p.elapsedTime * 88.0f * dir,
                                     ColorAlpha(Palette::UI_GOLD, isGolden ? 0.44f : 0.38f),
                                     ColorAlpha(Palette::UI_GOLD, 0.16f));
        if (p.boosted) {
            for (int s = -1; s <= 1; ++s) {
                float ly = c.y - 4.0f + s * (bodyH * 0.28f);
                DrawLineEx({c.x - dir * (p.halfWidth + 5.0f), ly},
                           {c.x - dir * (p.halfWidth + 26.0f), ly}, 3.2f, Palette::UI_GOLD);
            }
        }
    }

    // 1b. Rocket thruster flame plume trailing behind Sapi Roket!
    if (isRocket) {
        float flicker = 1.0f + 0.25f * std::sin(p.elapsedTime * 38.0f + p.idSeed);
        Vector2 nozzle{c.x - dir * (bodyW * 0.48f), c.y - bodyH * 0.26f};
        DrawSafeTri({nozzle.x, nozzle.y - 9.0f}, {nozzle.x, nozzle.y + 9.0f},
                    {nozzle.x - dir * (30.0f * flicker), nozzle.y}, {255, 86, 36, 255});
        DrawSafeTri({nozzle.x, nozzle.y - 5.5f}, {nozzle.x, nozzle.y + 5.5f},
                    {nozzle.x - dir * (20.0f * flicker), nozzle.y}, {255, 214, 54, 255});
        DrawSafeTri({nozzle.x, nozzle.y - 2.8f}, {nozzle.x, nozzle.y + 2.8f},
                    {nozzle.x - dir * (11.0f * flicker), nozzle.y}, WHITE);
    }

    // 2. Ground contact shadow (skipped for rodeo cow since PlaygroundMapRenderer draws platform shadow)
    if (!isRodeo) {
        DrawEllipse(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y + bodyH * 0.44f + 5.0f),
                    p.halfWidth * 0.98f, 8.2f, ColorAlpha(Palette::INK, 0.25f));
    }

    // 3. Back pair of galloping legs (shaded darker for rich 2.5D depth!)
    float stride = isRodeo ? 0.0f : std::sin(p.animPhase) * (isLarge ? 7.8f : 6.4f);
    float legH = isRodeo ? 14.0f : (isLarge ? 16.5f : (isSmall ? 11.5f : 13.5f));
    float legW = isRodeo ? 6.4f : (isLarge ? 8.6f : (isSmall ? 5.6f : 6.8f));
    float legTopY = c.y + bodyH * 0.20f;

    DrawPremiumLeg({c.x - dir * bodyW * 0.22f, legTopY}, -stride * 0.60f, legW, legH, furMid, true, ink);
    DrawPremiumLeg({c.x + dir * bodyW * 0.24f, legTopY}, +stride * 0.60f, legW, legH, furMid, true, ink);

    // 4. Expressive S-curved hand-drawn cow tail with fluffy tassel!
    Vector2 t0{c.x - dir * bodyW * 0.44f, c.y - bodyH * 0.14f};
    float wag = std::sin(p.animPhase * 1.5f + p.elapsedTime * 3.5f) * (isRodeo ? 4.0f : 6.5f);
    Vector2 t1{t0.x - dir * 9.0f, t0.y + 4.0f + wag * 0.4f};
    Vector2 t2{t0.x - dir * 15.0f, t0.y + 11.0f + wag};
    DrawLineEx(t0, t1, 5.4f, Palette::INK);
    DrawLineEx(t1, t2, 5.0f, Palette::INK);
    DrawLineEx(t0, t1, 2.8f, furMid);
    DrawLineEx(t1, t2, 2.4f, furMid);
    // Fluffy teardrop tuft
    DrawInkEllipse(t2.x - dir * 2.0f, t2.y + 2.0f, 5.4f, 4.0f, p.spotColor, ink * 0.72f);
    DrawCircleV({t2.x - dir * 1.5f, t2.y + 0.8f}, 1.8f, ColorAlpha(ColorBrightness(p.spotColor, 0.30f), 0.7f));

    // 5. Organic hand-drawn plump cow torso (overlapping rump + broad chest for real cartoon charm!)
    float rumpX = c.x - dir * bodyW * 0.14f;
    float chestX = c.x + dir * bodyW * 0.14f;
    float rumpRx = bodyW * 0.38f;
    float rumpRy = bodyH * 0.50f;
    float chestRx = bodyW * (isLarge ? 0.40f : 0.36f);
    float chestRy = bodyH * (isLarge ? 0.54f : 0.48f);

    // Unified thick hand-inked outer silhouette
    DrawEllipse(static_cast<int>(rumpX), static_cast<int>(c.y - 1.0f), rumpRx + ink, rumpRy + ink, Palette::INK);
    DrawEllipse(static_cast<int>(chestX), static_cast<int>(c.y - 2.0f), chestRx + ink, chestRy + ink, Palette::INK);
    DrawRectangleRounded({c.x - bodyW * 0.24f, c.y - bodyH * 0.48f - ink, bodyW * 0.48f, bodyH * 0.96f + ink * 2.0f},
                         0.45f, 6, Palette::INK);

    // Soft belly cel-shaded base + warm cream main coat
    DrawEllipse(static_cast<int>(rumpX), static_cast<int>(c.y - 1.0f), rumpRx, rumpRy, furShade);
    DrawEllipse(static_cast<int>(chestX), static_cast<int>(c.y - 2.0f), chestRx, chestRy, furShade);
    DrawRectangleRounded({c.x - bodyW * 0.24f, c.y - bodyH * 0.48f, bodyW * 0.48f, bodyH * 0.96f}, 0.45f, 6, furShade);

    DrawEllipse(static_cast<int>(rumpX), static_cast<int>(c.y - 3.5f), rumpRx * 0.96f, rumpRy * 0.84f, furMid);
    DrawEllipse(static_cast<int>(chestX), static_cast<int>(c.y - 4.5f), chestRx * 0.96f, chestRy * 0.84f, furMid);
    DrawRectangleRounded({c.x - bodyW * 0.24f, c.y - bodyH * 0.48f, bodyW * 0.48f, bodyH * 0.80f}, 0.42f, 6, furMid);

    // Warm sunlit highlight sweep along upper back
    DrawEllipse(static_cast<int>(c.x - dir * bodyW * 0.04f), static_cast<int>(c.y - bodyH * 0.28f),
                bodyW * 0.34f, bodyH * 0.18f, furLight);

    // Cute soft pink udder peeking gently under belly (on non-Large cows)
    if (!isLarge && !isRodeo) {
        DrawInkEllipse(c.x - dir * bodyW * 0.12f, c.y + bodyH * 0.44f, 6.2f, 4.0f, {255, 178, 198, 255}, 1.6f);
    }

    // Organic hand-painted cow blotches!
    DrawOrganicSpot({c.x - dir * bodyW * 0.24f, c.y - bodyH * 0.14f}, bodyW * 0.14f, bodyH * 0.24f, spotCol, dir);
    DrawOrganicSpot({c.x + dir * bodyW * 0.06f, c.y + bodyH * 0.06f}, bodyW * 0.11f, bodyH * 0.18f, spotCol, -dir);
    if (isHeavy) {
        DrawOrganicSpot({c.x - dir * bodyW * 0.05f, c.y - bodyH * 0.26f}, bodyW * 0.10f, bodyH * 0.14f, spotCol, dir);
    }

    // 6. Foreground galloping legs
    DrawPremiumLeg({c.x - dir * bodyW * 0.32f, legTopY + 1.0f}, +stride * 0.65f, legW, legH, furMid, false, ink);
    DrawPremiumLeg({c.x + dir * bodyW * 0.14f, legTopY + 1.0f}, -stride * 0.65f, legW, legH, furMid, false, ink);

    // 7. Signature handcrafted attire per CowSizeClass!
    if (isRodeo) {
        // Western stitched leather rodeo saddle + golden horn pommel + red bandana
        Rectangle saddle{c.x - 13.0f, c.y - bodyH * 0.54f, 24.0f, 15.0f};
        DrawRectangleRounded(saddle, 0.45f, 6, p.teamPrimary);
        DrawRectangleRounded({saddle.x + 3.0f, saddle.y + 3.0f, saddle.width - 6.0f, saddle.height - 6.0f},
                             0.4f, 4, ColorBrightness(p.teamPrimary, 0.18f));
        DrawRectangleRoundedLinesEx(saddle, 0.45f, 6, 2.0f, Palette::INK);
        DrawInkCircle({c.x + dir * 7.0f, c.y - bodyH * 0.54f}, 3.6f, Palette::UI_GOLD, 1.5f);
        // Cute red rodeo neckerchief
        Vector2 nk{c.x + dir * bodyW * 0.26f, c.y + 2.0f};
        DrawSafeTri({nk.x, nk.y - 10.0f}, {nk.x + dir * 10.0f, nk.y + 2.0f}, {nk.x - dir * 5.0f, nk.y + 9.0f}, Palette::UI_RED);
        DrawLineEx({nk.x, nk.y - 10.0f}, {nk.x - dir * 5.0f, nk.y + 9.0f}, 1.8f, Palette::INK);
        DrawLineEx({nk.x + dir * 10.0f, nk.y + 2.0f}, {nk.x - dir * 5.0f, nk.y + 9.0f}, 1.8f, Palette::INK);
    } else if (isRocket) {
        // Sleek Red Turbo Rocket Booster strapped onto the cow's back!
        Rectangle strap{c.x - 4.0f, c.y - bodyH * 0.48f, 8.0f, bodyH * 0.92f};
        DrawRectangleRounded(strap, 0.4f, 4, {68, 76, 92, 255});
        DrawRectangleRoundedLinesEx(strap, 0.4f, 4, 1.8f, Palette::INK);

        Rectangle pod{c.x - dir * (bodyW * 0.18f) - 14.0f, c.y - bodyH * 0.62f, 28.0f, 14.0f};
        DrawRectangleRounded(pod, 0.48f, 6, {236, 56, 66, 255});
        DrawRectangleRounded({pod.x + 3.0f, pod.y + 2.0f, pod.width - 6.0f, 4.5f}, 0.5f, 4, ColorAlpha(WHITE, 0.35f));
        DrawRectangleRoundedLinesEx(pod, 0.48f, 6, 2.2f, Palette::INK);
        // Nose cone on rocket pod
        Vector2 noseBase{dir > 0 ? (pod.x + pod.width) : pod.x, pod.y + pod.height * 0.5f};
        DrawSafeTri({noseBase.x, pod.y}, {noseBase.x, pod.y + pod.height},
                    {noseBase.x + dir * 9.0f, noseBase.y}, Palette::UI_GOLD);
    } else if (isHeavy) {
        // Billowing Champion Hero Cape + gold-trimmed saddle blanket!
        float capeWave = std::sin(p.elapsedTime * 11.0f + p.idSeed) * 4.5f;
        Vector2 c1{c.x - dir * bodyW * 0.12f, c.y - bodyH * 0.50f};
        Vector2 c2{c.x - dir * bodyW * 0.68f, c.y - bodyH * 0.22f + capeWave};
        Vector2 c3{c.x - dir * bodyW * 0.54f, c.y + bodyH * 0.12f + capeWave * 0.7f};
        Color capeCol = isGolden ? Color{216, 46, 76, 255} : p.teamPrimary;
        DrawLineEx(c1, c2, 5.4f, Palette::INK);
        DrawLineEx(c2, c3, 5.4f, Palette::INK);
        DrawLineEx(c1, c3, 4.0f, Palette::INK);
        DrawSafeTri(c1, c2, c3, capeCol);
        DrawSafeTri(c1, {c2.x + dir * 8.0f, c2.y + 3.0f}, {c3.x + dir * 8.0f, c3.y - 4.0f}, ColorBrightness(capeCol, 0.18f));

        Rectangle saddle{c.x - bodyW * 0.26f, c.y - bodyH * 0.52f, bodyW * 0.52f, bodyH * 0.58f};
        DrawRectangleRounded(saddle, 0.36f, 6, capeCol);
        DrawRectangleRoundedLinesEx(saddle, 0.36f, 6, 2.4f, Palette::UI_GOLD);
        DrawRectangleRoundedLinesEx({saddle.x - 1.5f, saddle.y - 1.5f, saddle.width + 3.0f, saddle.height + 3.0f},
                                    0.38f, 6, 1.8f, Palette::INK);
    } else if (p.sizeClass == CowSizeClass::Medium) {
        // Cozy leather collar + swaying golden Swiss cowbell with glossy highlight!
        Rectangle collar{c.x + dir * bodyW * 0.20f - 4.8f, c.y - bodyH * 0.46f, 9.6f, bodyH * 0.88f};
        DrawRectangleRounded(collar, 0.5f, 4, p.teamPrimary);
        DrawRectangleRoundedLinesEx(collar, 0.5f, 4, 2.0f, Palette::INK);
        float bellSwing = std::sin(p.animPhase * 1.4f) * 2.5f;
        Vector2 bell{c.x + dir * bodyW * 0.24f + bellSwing, c.y + bodyH * 0.40f};
        DrawInkCircle(bell, 6.2f, Palette::UI_GOLD, 2.0f);
        DrawCircleV({bell.x - 1.8f, bell.y - 1.8f}, 2.1f, WHITE);
        DrawCircleV({bell.x, bell.y + 4.8f}, 2.0f, {158, 108, 28, 255});
    } else {
        // Playful fluttering calf bandana with trailing knot!
        Rectangle scarf{c.x + dir * bodyW * 0.18f - 4.2f, c.y - bodyH * 0.44f, 8.4f, bodyH * 0.80f};
        DrawRectangleRounded(scarf, 0.5f, 4, p.teamPrimary);
        DrawRectangleRoundedLinesEx(scarf, 0.5f, 4, 1.9f, Palette::INK);
        float knotWave = std::sin(p.elapsedTime * 10.0f + p.idSeed) * 2.5f;
        Vector2 kBase{c.x + dir * bodyW * 0.14f, c.y - bodyH * 0.40f};
        DrawSafeTri(kBase, {kBase.x - dir * 12.0f, kBase.y - 5.0f + knotWave},
                    {kBase.x - dir * 10.0f, kBase.y + 4.0f + knotWave}, p.teamPrimary);
    }

    // 8. Oversized Hand-Drawn Expressive Cartoon Head!
    float hs = isSmall ? 0.86f : (isHeavy ? 1.24f : (isRodeo ? 1.06f : (isRocket ? 0.98f : 1.04f)));
    float headPushY = p.isClashing ? 4.0f : -3.5f;
    Vector2 head{c.x + dir * (bodyW * 0.43f), c.y - bodyH * 0.15f + headPushY};

    // Far-side horn & far ear (behind cranium for 3D storybook feel!)
    Color hornCol = isHeavy ? Palette::UI_GOLD : Color{246, 224, 174, 255};
    Color hornHi  = isHeavy ? Color{255, 244, 168, 255} : WHITE;
    float hornReach = isSmall ? 9.0f : (isHeavy ? 21.0f : 14.5f);
    DrawCurvedHorn(
        {head.x + dir * 2.0f * hs, head.y - 10.5f * hs},
        {head.x + dir * (hornReach * 0.72f), head.y - 12.5f * hs},
        {head.x + dir * (hornReach * 1.05f), head.y - (15.5f + hornReach * 0.45f) * (isHeavy ? 0.9f : 1.0f)},
        (isHeavy ? 7.0f : 5.2f) * hs, hornCol, hornHi, ink * 0.82f
    );

    // Expressive floppy cow ear (back-tilted with blush pink inner ear fold!)
    float earWiggle = std::sin(p.animPhase * 1.6f + p.elapsedTime * 2.4f) * 1.8f;
    Vector2 ear{head.x - dir * 11.0f * hs, head.y - 5.0f * hs + earWiggle};
    DrawInkEllipse(ear.x, ear.y, 8.2f * hs, 4.4f * hs, furMid, ink * 0.85f);
    DrawEllipse(static_cast<int>(ear.x - dir * 0.8f * hs), static_cast<int>(ear.y + 0.6f * hs),
                5.4f * hs, 2.3f * hs, {255, 176, 196, 255});

    // Plump hand-drawn cartoon cranium
    DrawInkEllipse(head.x, head.y, 14.2f * hs, 13.4f * hs, furMid, ink);
    DrawEllipse(static_cast<int>(head.x - dir * 2.5f * hs), static_cast<int>(head.y - 5.5f * hs),
                7.5f * hs, 4.2f * hs, furLight);

    // Cute forehead spot patch on upper brow
    DrawCircleV({head.x - dir * 4.5f * hs, head.y - 5.5f * hs}, 5.8f * hs, spotCol);

    // Near-side curved horn curving proudly upward!
    DrawCurvedHorn(
        {head.x - dir * 4.5f * hs, head.y - 10.5f * hs},
        {head.x - dir * 1.5f * hs, head.y - (16.0f + hornReach * 0.25f) * (isHeavy ? 0.9f : 1.0f)},
        {head.x + dir * (hornReach * 0.62f), head.y - (16.5f + hornReach * 0.55f) * (isHeavy ? 0.92f : 1.0f)},
        (isHeavy ? 7.6f : 5.6f) * hs, hornCol, hornHi, ink * 0.85f
    );

    // Royal Crown on Sapi Emas OR fluffy hair tuft!
    if (isGolden) {
        Vector2 cr{head.x - dir * 1.0f * hs, head.y - 12.5f * hs};
        DrawSafeTri({cr.x - 10.0f, cr.y}, {cr.x - 7.0f, cr.y - 12.0f}, {cr.x - 2.0f, cr.y}, Palette::UI_GOLD);
        DrawSafeTri({cr.x - 4.0f, cr.y}, {cr.x, cr.y - 15.5f}, {cr.x + 4.0f, cr.y}, Palette::UI_GOLD);
        DrawSafeTri({cr.x + 2.0f, cr.y}, {cr.x + 7.0f, cr.y - 12.0f}, {cr.x + 10.0f, cr.y}, Palette::UI_GOLD);
        Rectangle crBase{cr.x - 10.5f, cr.y - 3.0f, 21.0f, 6.5f};
        DrawRectangleRounded(crBase, 0.35f, 4, Palette::UI_GOLD);
        DrawRectangleRoundedLinesEx(crBase, 0.35f, 4, 1.8f, Palette::INK);
        DrawCircleV({cr.x, cr.y + 0.2f}, 2.4f, Palette::UI_RED);
    } else {
        Vector2 fBase{head.x + dir * 1.0f * hs, head.y - 12.0f * hs};
        Vector2 fTip1{fBase.x + dir * 5.0f * hs, fBase.y - 6.5f * hs};
        Vector2 fTip2{fBase.x - dir * 2.5f * hs, fBase.y - 7.5f * hs};
        DrawLineEx(fBase, fTip1, 4.6f * hs, Palette::INK);
        DrawLineEx(fBase, fTip2, 4.6f * hs, Palette::INK);
        DrawLineEx(fBase, fTip1, 2.6f * hs, spotCol);
        DrawLineEx(fBase, fTip2, 2.6f * hs, spotCol);
    }

    // Velvety plump hand-drawn rose-pink muzzle!
    Vector2 muzzle{head.x + dir * 9.6f * hs, head.y + 4.8f * hs};
    DrawInkEllipse(muzzle.x, muzzle.y, 9.8f * hs, 7.2f * hs, {255, 182, 200, 255}, ink * 0.92f);
    DrawEllipse(static_cast<int>(muzzle.x), static_cast<int>(muzzle.y + 2.6f * hs),
                8.2f * hs, 3.8f * hs, ColorAlpha({232, 128, 156, 255}, 0.55f));
    DrawEllipse(static_cast<int>(muzzle.x - dir * 1.5f * hs), static_cast<int>(muzzle.y - 3.2f * hs),
                4.8f * hs, 2.0f * hs, ColorAlpha(WHITE, 0.45f));
    DrawEllipse(static_cast<int>(muzzle.x + dir * 3.8f * hs), static_cast<int>(muzzle.y - 0.8f * hs),
                2.2f * hs, 1.5f * hs, Palette::INK);
    DrawEllipse(static_cast<int>(muzzle.x - dir * 2.2f * hs), static_cast<int>(muzzle.y - 0.4f * hs),
                1.9f * hs, 1.4f * hs, Palette::INK);

    if (isSmall && !p.isBeingPushed) {
        DrawInkCircle({muzzle.x + dir * 4.2f * hs, muzzle.y + 5.2f * hs}, 3.2f * hs, {255, 102, 134, 255}, 1.5f);
        DrawLineEx({muzzle.x + dir * 4.2f * hs, muzzle.y + 3.4f * hs},
                   {muzzle.x + dir * 4.2f * hs, muzzle.y + 6.4f * hs}, 1.2f, ColorAlpha(Palette::INK, 0.55f));
    } else if (!p.isClashing && !p.isBeingPushed) {
        DrawLineEx({muzzle.x - dir * 2.0f * hs, muzzle.y + 3.8f * hs},
                   {muzzle.x + dir * 3.5f * hs, muzzle.y + 4.8f * hs}, 1.8f, Palette::INK);
        DrawLineEx({muzzle.x + dir * 3.5f * hs, muzzle.y + 4.8f * hs},
                   {muzzle.x + dir * 6.2f * hs, muzzle.y + 2.8f * hs}, 1.8f, Palette::INK);
    }

    // Gleaming brass bull nose ring + snort steam on Sapi Besar & Sapi Emas!
    if (isHeavy) {
        Vector2 ring{muzzle.x + dir * 4.8f * hs, muzzle.y + 5.4f * hs};
        DrawCircleLinesV(ring, 5.6f, Palette::INK);
        DrawCircleLinesV(ring, 4.6f, Palette::UI_GOLD);
        DrawCircleLinesV(ring, 3.6f, {255, 244, 176, 255});
        float puff = std::fmod(p.elapsedTime * 2.2f + p.idSeed, 1.0f);
        if (puff < 0.68f) {
            Vector2 snort{muzzle.x + dir * (11.0f + puff * 20.0f), muzzle.y - puff * 14.0f};
            DrawCircleV(snort, 4.2f + puff * 5.2f, ColorAlpha(isGolden ? Palette::UI_GOLD : WHITE, (0.68f - puff)));
        }
    }

    // Glossy cartoon eye (or sleek aviator goggles on Sapi Roket!)
    Vector2 eye{head.x + dir * 4.2f * hs, head.y - 3.6f * hs};
    if (isRocket) {
        DrawLineEx({head.x - dir * 13.0f * hs, eye.y}, {eye.x, eye.y}, 4.0f, Palette::INK);
        DrawInkCircle(eye, 5.6f * hs, {82, 212, 255, 255}, 2.0f * hs);
        DrawCircleV({eye.x - dir * 1.4f * hs, eye.y - 1.6f * hs}, 1.8f * hs, WHITE);
    } else {
        DrawInkEllipse(eye.x, eye.y, 4.6f * hs, 5.2f * hs, WHITE, 1.5f * hs);
        Color iris = isHeavy ? Color{156, 62, 32, 255} : Color{118, 64, 42, 255};
        DrawEllipse(static_cast<int>(eye.x + dir * 1.1f * hs), static_cast<int>(eye.y + 0.3f * hs),
                    3.2f * hs, 3.8f * hs, iris);
        DrawCircleV({eye.x + dir * 1.2f * hs, eye.y + 0.2f * hs}, 2.2f * hs, Palette::INK);
        DrawCircleV({eye.x - dir * 0.2f * hs, eye.y - 1.7f * hs}, 1.5f * hs, WHITE);
        DrawCircleV({eye.x + dir * 2.0f * hs, eye.y + 1.5f * hs}, 0.8f * hs, WHITE);
    }

    DrawEllipse(static_cast<int>(eye.x - dir * 2.5f * hs), static_cast<int>(eye.y + 5.6f * hs),
                3.6f * hs, 2.0f * hs, ColorAlpha({255, 128, 158, 255}, 0.55f));

    if ((p.isClashing && !p.isBeingPushed) || isHeavy) {
        DrawLineEx({eye.x - dir * 4.6f * hs, eye.y - 7.0f * hs},
                   {eye.x + dir * 5.2f * hs, eye.y - 3.2f * hs}, 2.9f, Palette::INK);
    } else if (!p.isBeingPushed && !isRocket) {
        DrawLineEx({eye.x - dir * 3.2f * hs, eye.y - 6.8f * hs},
                   {eye.x + dir * 3.0f * hs, eye.y - 7.4f * hs}, 2.0f, Palette::INK);
    }

    if (p.isBeingPushed) {
        Vector2 sw{head.x - dir * 5.5f * hs, head.y - 14.5f * hs};
        DrawSafeTri({sw.x, sw.y - 6.0f}, {sw.x - 4.0f, sw.y + 1.0f}, {sw.x + 4.0f, sw.y + 1.0f}, Palette::INK);
        DrawInkCircle({sw.x, sw.y + 1.0f}, 3.6f, {108, 222, 255, 255}, 1.4f);
        DrawCircleV({sw.x - 1.0f, sw.y}, 1.2f, WHITE);
    }

    // 9. Crisp hand-inked Weight Sticker Badge
    if (p.weightBadge > 0) {
        char wBuf[16];
        std::snprintf(wBuf, sizeof(wBuf), "%d", p.weightBadge);
        Vector2 badgePos{c.x - dir * 2.0f, c.y - bodyH * 0.16f};
        Color badgeBg = isGolden ? Palette::UI_GOLD : (isRocket ? Color{236, 62, 68, 255} : p.teamPrimary);
        DrawInkCircle(badgePos, 9.8f, badgeBg, 2.2f);
        DrawCircleLinesV(badgePos, 8.2f, ColorAlpha(WHITE, 0.55f));
        UIHelper::DrawCenteredOutlinedText(wBuf, static_cast<int>(badgePos.x), static_cast<int>(badgePos.y - 6.5f),
                                           14, WHITE, Palette::INK, 1);
    }
}

void DrawPremiumCowPortrait(Vector2 center, CowSizeClass sizeClass, Color teamPrimary, Color spotColor, float scale) {
    bool isLarge  = (sizeClass == CowSizeClass::Large);
    bool isSmall  = (sizeClass == CowSizeClass::Small);
    bool isRocket = (sizeClass == CowSizeClass::Rocket);
    bool isGolden = (sizeClass == CowSizeClass::Golden);
    bool isHeavy  = isLarge || isGolden;

    float r = (isSmall ? 13.5f : (isHeavy ? 19.0f : 16.5f)) * scale;
    float hMul = isHeavy ? 1.24f : (isSmall ? 0.72f : 1.0f);
    Color hornCol = isHeavy ? Palette::UI_GOLD : Color{246, 224, 174, 255};
    Color hornHi  = isHeavy ? Color{255, 244, 168, 255} : WHITE;
    Color faceCol = isGolden ? Color{252, 214, 72, 255} : Color{255, 252, 246, 255};
    Color sCol    = isGolden ? Color{176, 114, 18, 255} : spotColor;

    // Floppy ears
    DrawInkEllipse(center.x - r * 1.22f, center.y - r * 0.20f, r * 0.44f, r * 0.24f, faceCol, 1.8f);
    DrawEllipse(static_cast<int>(center.x - r * 1.22f), static_cast<int>(center.y - r * 0.18f),
                r * 0.26f, r * 0.12f, {255, 176, 196, 255});
    DrawInkEllipse(center.x + r * 1.22f, center.y - r * 0.20f, r * 0.44f, r * 0.24f, faceCol, 1.8f);
    DrawEllipse(static_cast<int>(center.x + r * 1.22f), static_cast<int>(center.y - r * 0.18f),
                r * 0.26f, r * 0.12f, {255, 176, 196, 255});

    // Curved horns
    DrawCurvedHorn({center.x - r * 0.55f, center.y - r * 0.62f},
                   {center.x - r * 1.05f * hMul, center.y - r * 0.72f},
                   {center.x - r * 1.10f * hMul, center.y - r * 1.22f * hMul},
                   r * 0.28f, hornCol, hornHi, 1.5f);
    DrawCurvedHorn({center.x + r * 0.55f, center.y - r * 0.62f},
                   {center.x + r * 1.05f * hMul, center.y - r * 0.72f},
                   {center.x + r * 1.10f * hMul, center.y - r * 1.22f * hMul},
                   r * 0.28f, hornCol, hornHi, 1.5f);

    // Face + team rim + spot
    DrawInkEllipse(center.x, center.y, r * 1.08f, r * 0.90f, faceCol, 2.2f);
    DrawEllipseLines(static_cast<int>(center.x), static_cast<int>(center.y), r * 0.98f, r * 0.80f,
                     ColorAlpha(isGolden ? Palette::UI_GOLD : (isRocket ? Palette::UI_RED : teamPrimary), 0.85f));
    DrawOrganicSpot({center.x - r * 0.44f, center.y - r * 0.30f}, r * 0.30f, r * 0.24f, sCol, 1.0f);

    if (isGolden) {
        // Mini golden crown
        DrawSafeTri({center.x - r * 0.45f, center.y - r * 0.80f},
                    {center.x, center.y - r * 1.38f},
                    {center.x + r * 0.45f, center.y - r * 0.80f}, Palette::UI_GOLD);
        DrawCircleV({center.x, center.y - r * 0.92f}, r * 0.14f, Palette::UI_RED);
    } else {
        DrawLineEx({center.x, center.y - r * 0.82f}, {center.x - r * 0.18f, center.y - r * 1.12f}, 2.6f, Palette::INK);
        DrawLineEx({center.x, center.y - r * 0.82f}, {center.x + r * 0.16f, center.y - r * 1.08f}, 2.6f, Palette::INK);
    }

    float ex = r * 0.38f;
    float ey = -r * 0.10f;
    if (isRocket) {
        // Aviator goggles on Rocket Cow portrait!
        DrawLineEx({center.x - r * 0.85f, center.y + ey}, {center.x + r * 0.85f, center.y + ey}, 2.6f, Palette::INK);
        DrawInkCircle({center.x - ex, center.y + ey}, r * 0.28f, {82, 212, 255, 255}, 1.4f);
        DrawInkCircle({center.x + ex, center.y + ey}, r * 0.28f, {82, 212, 255, 255}, 1.4f);
    } else {
        auto drawEye = [&](float cx) {
            DrawInkEllipse(cx, center.y + ey, std::max(2.6f, r * 0.22f), std::max(3.0f, r * 0.26f), WHITE, 1.2f);
            DrawCircleV({cx, center.y + ey + 0.5f}, std::max(1.8f, r * 0.15f), Palette::INK);
            DrawCircleV({cx - r * 0.06f, center.y + ey - r * 0.08f}, std::max(0.9f, r * 0.07f), WHITE);
        };
        drawEye(center.x - ex);
        drawEye(center.x + ex);
    }

    DrawInkEllipse(center.x, center.y + r * 0.42f, r * 0.82f, r * 0.48f, {255, 180, 198, 255}, 1.8f);
    DrawCircleV({center.x - r * 0.26f, center.y + r * 0.38f}, std::max(1.3f, r * 0.09f), Palette::INK);
    DrawCircleV({center.x + r * 0.26f, center.y + r * 0.38f}, std::max(1.3f, r * 0.09f), Palette::INK);
    if (isHeavy) {
        DrawCircleLinesV({center.x, center.y + r * 0.64f}, r * 0.24f, Palette::UI_GOLD);
    }
}

} // namespace CowRenderer

} // namespace trp
