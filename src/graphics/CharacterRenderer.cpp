#include "graphics/CharacterRenderer.hpp"

#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>

namespace trp {

namespace CharacterRenderer {

namespace {
    void DrawInkCircle(Vector2 center, float radius, Color fill, float outline = 2.3f) {
        DrawCircleV(center, radius + outline, Palette::INK);
        DrawCircleV(center, radius, fill);
    }

    void DrawInkEllipse(float cx, float cy, float rx, float ry, Color fill, float outline = 2.3f) {
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx + outline, ry + outline, Palette::INK);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, fill);
    }

    void DrawCartoonEyesAndFace(Vector2 headCenter, Vector2 facing, float s,
                                float walkPhase, bool happy, bool downed, bool isRara) {
        Vector2 look{
            std::clamp(facing.x, -1.0f, 1.0f) * 3.0f * s,
            std::clamp(facing.y, -1.0f, 1.0f) * 1.8f * s
        };

        float spacing = 6.8f * s;
        Vector2 lEye{headCenter.x - spacing + look.x, headCenter.y - 0.6f * s + look.y};
        Vector2 rEye{headCenter.x + spacing + look.x, headCenter.y - 0.6f * s + look.y};

        // Periodic natural cartoon blink
        float blinkCycle = std::fmod(walkPhase * 0.45f + (isRara ? 1.7f : 0.3f), 4.2f);
        bool blinking = (!happy && !downed && blinkCycle > 4.06f);

        if (downed) {
            float d = 3.5f * s;
            auto drawSpiralX = [&](Vector2 c) {
                DrawCircleV(c, 5.2f * s, WHITE);
                DrawCircleLinesV(c, 5.2f * s, Palette::INK);
                DrawLineEx({c.x - d, c.y - d}, {c.x + d, c.y + d}, 2.4f * s, Palette::INK);
                DrawLineEx({c.x + d, c.y - d}, {c.x - d, c.y + d}, 2.4f * s, Palette::INK);
            };
            drawSpiralX(lEye);
            drawSpiralX(rEye);
            DrawEllipse(static_cast<int>(headCenter.x), static_cast<int>(headCenter.y + 6.5f * s),
                        3.8f * s, 2.8f * s, Palette::INK);
            return;
        }

        if (happy) {
            // Joyful thick curved "^ ^" eyes (like Tupi & Rara happy sheet)
            auto drawHappyArc = [&](Vector2 c) {
                DrawLineEx({c.x - 4.4f * s, c.y + 1.6f * s}, {c.x, c.y - 3.2f * s}, 2.9f * s, Palette::INK);
                DrawLineEx({c.x, c.y - 3.2f * s}, {c.x + 4.4f * s, c.y + 1.6f * s}, 2.9f * s, Palette::INK);
            };
            drawHappyArc(lEye);
            drawHappyArc(rEye);
        } else if (blinking) {
            DrawLineEx({lEye.x - 4.4f * s, lEye.y}, {lEye.x + 4.4f * s, lEye.y}, 2.5f * s, Palette::INK);
            DrawLineEx({rEye.x - 4.4f * s, rEye.y}, {rEye.x + 4.4f * s, rEye.y}, 2.5f * s, Palette::INK);
        } else {
            // Big warm chibi eyes with rich iris + twin glossy catchlights (like reference sheet!)
            Color irisCol = isRara ? Color{138, 48, 86, 255} : Color{134, 68, 28, 255};
            auto drawChibiEye = [&](Vector2 c, bool left) {
                DrawInkEllipse(c.x, c.y, 4.7f * s, 5.4f * s, WHITE, 1.4f * s);
                Vector2 pupil{c.x + look.x * 0.22f, c.y + 0.4f * s + look.y * 0.18f};
                DrawEllipse(static_cast<int>(pupil.x), static_cast<int>(pupil.y), 3.7f * s, 4.2f * s, irisCol);
                DrawCircleV({pupil.x, pupil.y - 0.2f * s}, 2.4f * s, Palette::INK);
                // Glossy double catchlight sparkles
                DrawCircleV({pupil.x - 1.3f * s, pupil.y - 1.8f * s}, 1.6f * s, WHITE);
                DrawCircleV({pupil.x + 1.2f * s, pupil.y + 1.4f * s}, 0.8f * s, WHITE);
                if (isRara) {
                    float side = left ? -1.0f : 1.0f;
                    DrawLineEx({c.x + side * 4.0f * s, c.y - 3.2f * s},
                               {c.x + side * 6.4f * s, c.y - 4.8f * s}, 1.8f * s, Palette::INK);
                }
            };
            drawChibiEye(lEye, true);
            drawChibiEye(rEye, false);
        }

        // Cute small eyebrows
        float browLift = happy ? -2.0f * s : 0.0f;
        DrawLineEx({lEye.x - 3.0f * s, lEye.y - 6.8f * s + browLift},
                   {lEye.x + 2.2f * s, lEye.y - 7.3f * s + browLift}, 2.0f * s, Palette::INK);
        DrawLineEx({rEye.x - 2.2f * s, rEye.y - 7.3f * s + browLift},
                   {rEye.x + 3.0f * s, rEye.y - 6.8f * s + browLift}, 2.0f * s, Palette::INK);

        // Soft rosy chibi cheeks
        Color blush = isRara ? Color{255, 118, 160, 155} : Color{255, 146, 112, 145};
        DrawEllipse(static_cast<int>(lEye.x - 3.8f * s), static_cast<int>(lEye.y + 5.2f * s),
                    3.8f * s, 2.2f * s, blush);
        DrawEllipse(static_cast<int>(rEye.x + 3.8f * s), static_cast<int>(rEye.y + 5.2f * s),
                    3.8f * s, 2.2f * s, blush);

        // Cute tiny nose
        Vector2 nose{headCenter.x + look.x * 0.8f, headCenter.y + 2.4f * s + look.y * 0.35f};
        DrawEllipse(static_cast<int>(nose.x), static_cast<int>(nose.y),
                    2.3f * s, 1.7f * s, isRara ? Palette::RARA_PRIMARY : Palette::INK);

        // Sweet chibi mouth
        Vector2 mouth{headCenter.x + look.x * 0.7f, headCenter.y + 5.3f * s + look.y * 0.35f};
        if (happy) {
            DrawCircleSector(mouth, 5.2f * s, 0.0f, 180.0f, 12, Palette::INK);
            DrawCircleSector({mouth.x, mouth.y + 0.5f * s}, 3.9f * s, 0.0f, 180.0f, 10, {218, 66, 94, 255});
            DrawEllipse(static_cast<int>(mouth.x), static_cast<int>(mouth.y + 3.1f * s),
                        2.4f * s, 1.4f * s, {255, 154, 178, 255});
        } else {
            DrawLineEx({mouth.x - 3.2f * s, mouth.y + 0.2f * s}, {mouth.x - 1.0f * s, mouth.y + 2.1f * s}, 1.9f * s, Palette::INK);
            DrawLineEx({mouth.x - 1.0f * s, mouth.y + 2.1f * s}, {mouth.x, mouth.y + 0.5f * s}, 1.9f * s, Palette::INK);
            DrawLineEx({mouth.x, mouth.y + 0.5f * s}, {mouth.x + 1.0f * s, mouth.y + 2.1f * s}, 1.9f * s, Palette::INK);
            DrawLineEx({mouth.x + 1.0f * s, mouth.y + 2.1f * s}, {mouth.x + 3.2f * s, mouth.y + 0.2f * s}, 1.9f * s, Palette::INK);
        }
    }

    void DrawTupiBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float ink = 2.3f * s;

        // Smooth squash & stretch
        float hopStretch = std::clamp(state.hopHeight / 110.0f, 0.0f, 0.22f);
        float walkSquash = state.isMoving ? std::sin(state.walkPhase * 22.0f) * 0.055f : std::sin(state.walkPhase * 3.5f) * 0.02f;
        float sx = 1.0f - hopStretch * 0.45f + walkSquash;
        float sy = 1.0f + hopStretch - walkSquash;

        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 4.8f * s
                                   : std::sin(state.walkPhase * 3.2f) * 1.4f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 2.6f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    19.0f * s * shadowScale, 7.8f * s * shadowScale, ColorAlpha(Palette::INK, 0.28f));

        Vector2 base{pos.x + sway * 0.28f, pos.y - yOff};

        // Lush big fox tail curving upward with cream fluffy tip (matching Tupi reference sheet!)
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        float tailWag = std::sin(state.walkPhase * (state.isMoving ? 14.0f : 4.5f)) * 4.5f * s;
        Vector2 t1{base.x + tailDir * 12.0f * s, base.y - 8.5f * s};
        Vector2 t2{base.x + tailDir * 22.5f * s, base.y - 17.5f * s + tailWag * 0.7f};
        Vector2 t3{base.x + tailDir * 25.5f * s, base.y - 26.5f * s + tailWag};
        DrawCircleV(t1, 9.2f * s + ink, Palette::INK);
        DrawCircleV(t2, 11.8f * s + ink, Palette::INK);
        DrawCircleV(t3, 7.6f * s + ink, Palette::INK);
        DrawCircleV(t1, 9.2f * s, Palette::TUPI_PRIMARY);
        DrawCircleV(t2, 11.8f * s, Palette::TUPI_PRIMARY);
        // Shading on lower curve of tail
        DrawCircleV({t2.x, t2.y + 3.0f * s}, 8.0f * s, ColorAlpha(Palette::TUPI_DARK, 0.35f));
        // Cream fluffy fox tail tip
        DrawCircleV(t3, 7.6f * s, Palette::TUPI_SECONDARY);
        DrawCircleV({t2.x + tailDir * 2.5f * s, t2.y - 3.5f * s}, 7.0f * s, Palette::TUPI_SECONDARY);

        // Chubby stepping paws/feet with dark espresso-brown tips
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.2f * s : 0.0f;
        DrawInkEllipse(base.x - 6.8f * s, base.y - 2.6f * s + stride * 0.5f, 5.8f * s, 4.2f * s, {124, 58, 32, 255}, ink * 0.85f);
        DrawInkEllipse(base.x + 6.8f * s, base.y - 2.6f * s - stride * 0.5f, 5.8f * s, 4.2f * s, {124, 58, 32, 255}, ink * 0.85f);

        // Chubby chibi fox torso + soft cream belly oval
        DrawInkEllipse(base.x, base.y - 12.2f * s, 13.8f * s * sx, 11.8f * s * sy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 10.6f * s),
                    8.8f * s * sx, 8.2f * s * sy, Palette::TUPI_SECONDARY);

        // Cute little explorer backpack straps (like Tupi on the reference Title Screen!)
        Color strapCol = {138, 82, 46, 255};
        DrawLineEx({base.x - 8.5f * s * sx, base.y - 21.0f * s}, {base.x - 9.8f * s * sx, base.y - 8.5f * s}, 3.6f * s, Palette::INK);
        DrawLineEx({base.x + 8.5f * s * sx, base.y - 21.0f * s}, {base.x + 9.8f * s * sx, base.y - 8.5f * s}, 3.6f * s, Palette::INK);
        DrawLineEx({base.x - 8.5f * s * sx, base.y - 21.0f * s}, {base.x - 9.8f * s * sx, base.y - 8.5f * s}, 2.0f * s, strapCol);
        DrawLineEx({base.x + 8.5f * s * sx, base.y - 21.0f * s}, {base.x + 9.8f * s * sx, base.y - 8.5f * s}, 2.0f * s, strapCol);

        // Expressive little arms with darker paw tips
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 23.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.2f * s)
                           : (base.y - 12.0f * s);
        DrawInkCircle({base.x - 14.5f * s * sx, armY}, 4.5f * s, Palette::TUPI_PRIMARY, ink * 0.85f);
        DrawInkCircle({base.x + 14.5f * s * sx, armY}, 4.5f * s, Palette::TUPI_PRIMARY, ink * 0.85f);

        // Oversized chibi fox head (slightly wider at cute fluffy cheeks!)
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};
        float headRx = 17.5f * s * sx;
        float headRy = 15.2f * s * sy;

        // Big expressive triangular fox ears with soft cream interior
        auto drawEar = [&](float dir) {
            Vector2 tip{head.x + dir * 15.5f * s, head.y - 23.5f * s};
            Vector2 outer{head.x + dir * 16.5f * s, head.y - 3.5f * s};
            Vector2 inner{head.x + dir * 3.0f * s, head.y - 12.0f * s};
            DrawLineEx(tip, outer, ink * 2.1f, Palette::INK);
            DrawLineEx(tip, inner, ink * 2.1f, Palette::INK);
            DrawCircleV(tip, ink * 1.15f, Palette::INK);
            if (dir < 0) {
                DrawTriangle(tip, outer, inner, Palette::TUPI_PRIMARY);
                DrawTriangle({head.x - 13.2f * s, head.y - 18.8f * s},
                             {head.x - 13.5f * s, head.y - 7.0f * s},
                             {head.x - 5.5f * s, head.y - 11.2f * s}, Palette::TUPI_SECONDARY);
            } else {
                DrawTriangle(tip, inner, outer, Palette::TUPI_PRIMARY);
                DrawTriangle({head.x + 13.2f * s, head.y - 18.8f * s},
                             {head.x + 5.5f * s, head.y - 11.2f * s},
                             {head.x + 13.5f * s, head.y - 7.0f * s}, Palette::TUPI_SECONDARY);
            }
        };
        drawEar(-1.0f);
        drawEar(+1.0f);

        // Head base + soft cel-shaded brow highlight + wide cream fox cheeks/muzzle
        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(head.x - 4.0f * s), static_cast<int>(head.y - 8.0f * s),
                    7.0f * s, 3.5f * s, ColorAlpha(WHITE, 0.28f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 5.8f * s),
                    13.2f * s * sx, 7.6f * s * sy, Palette::TUPI_SECONDARY);
        DrawEllipse(static_cast<int>(head.x - 7.5f * s * sx), static_cast<int>(head.y + 4.5f * s),
                    6.8f * s, 4.8f * s, Palette::TUPI_SECONDARY);
        DrawEllipse(static_cast<int>(head.x + 7.5f * s * sx), static_cast<int>(head.y + 4.5f * s),
                    6.8f * s, 4.8f * s, Palette::TUPI_SECONDARY);

        // Cute little forehead fur tuft
        Vector2 tuftTip{head.x, head.y - 20.5f * s};
        DrawLineEx(tuftTip, {head.x - 4.2f * s, head.y - 13.8f * s}, ink * 1.4f, Palette::INK);
        DrawLineEx(tuftTip, {head.x + 4.2f * s, head.y - 13.8f * s}, ink * 1.4f, Palette::INK);
        DrawTriangle(tuftTip, {head.x - 4.2f * s, head.y - 13.8f * s},
                     {head.x + 4.2f * s, head.y - 13.8f * s}, Palette::TUPI_PRIMARY);

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, false);

        // Floating glossy name badge
        if (state.showNameTag) {
            Rectangle tag{head.x - 25.0f * s, head.y - 41.0f * s, 50.0f * s, 17.0f * s};
            UIHelper::DrawGlossyRect(tag, Palette::TUPI_PRIMARY, Palette::TUPI_DARK, Palette::TUPI_SECONDARY, 0.65f, 1.5f);
            UIHelper::DrawCenteredOutlinedText("TUPI", static_cast<int>(head.x), static_cast<int>(tag.y + 3.0f * s),
                                               std::max(10, static_cast<int>(11.0f * s)), WHITE, Palette::INK, 1);
        }
    }

    void DrawRaraBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float ink = 2.3f * s;

        float hopStretch = std::clamp(state.hopHeight / 110.0f, 0.0f, 0.22f);
        float walkSquash = state.isMoving ? std::sin(state.walkPhase * 22.0f) * 0.055f : std::sin(state.walkPhase * 3.5f + 1.0f) * 0.02f;
        float sx = 1.0f - hopStretch * 0.45f + walkSquash;
        float sy = 1.0f + hopStretch - walkSquash;

        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 4.8f * s
                                   : std::sin(state.walkPhase * 3.2f + 1.2f) * 1.4f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 2.6f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    19.0f * s * shadowScale, 7.8f * s * shadowScale, ColorAlpha(Palette::INK, 0.28f));

        Vector2 base{pos.x + sway * 0.28f, pos.y - yOff};

        // Fluffy round bunny pom-pom tail
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        DrawInkCircle({base.x + tailDir * 13.5f * s, base.y - 8.5f * s}, 6.6f * s, Palette::RARA_SECONDARY, ink * 0.88f);

        // Cute pastel bunny feet
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.2f * s : 0.0f;
        DrawInkEllipse(base.x - 6.8f * s, base.y - 2.6f * s + stride * 0.5f, 5.6f * s, 4.0f * s, Palette::RARA_FUR, ink * 0.85f);
        DrawInkEllipse(base.x + 6.8f * s, base.y - 2.6f * s - stride * 0.5f, 5.6f * s, 4.0f * s, Palette::RARA_FUR, ink * 0.85f);

        // Flared pleated pink dress with scalloped white lace hem + mint collar bow!
        Vector2 dTop{base.x, base.y - 24.5f * s * sy};
        Vector2 dL{base.x - 17.5f * s * sx, base.y - 4.0f * s};
        Vector2 dR{base.x + 17.5f * s * sx, base.y - 4.0f * s};
        DrawLineEx(dTop, dL, ink * 2.1f, Palette::INK);
        DrawLineEx(dTop, dR, ink * 2.1f, Palette::INK);
        DrawLineEx(dL, dR, ink * 2.1f, Palette::INK);
        DrawTriangle(dTop, dL, dR, Palette::RARA_PRIMARY);
        DrawInkEllipse(base.x, base.y - 13.5f * s, 12.0f * s * sx, 9.8f * s * sy, Palette::RARA_PRIMARY, ink * 0.6f);
        // Soft dress pleats
        DrawLineEx({base.x - 5.0f * s, base.y - 14.0f * s}, {base.x - 8.5f * s * sx, base.y - 5.5f * s}, 1.6f * s, ColorAlpha(Palette::RARA_DARK, 0.45f));
        DrawLineEx({base.x + 5.0f * s, base.y - 14.0f * s}, {base.x + 8.5f * s * sx, base.y - 5.5f * s}, 1.6f * s, ColorAlpha(Palette::RARA_DARK, 0.45f));
        // Scalloped white lace trim along hem
        DrawCircleV({base.x - 10.5f * s * sx, base.y - 4.2f * s}, 3.2f * s, WHITE);
        DrawCircleV({base.x - 3.5f * s * sx, base.y - 3.8f * s}, 3.2f * s, WHITE);
        DrawCircleV({base.x + 3.5f * s * sx, base.y - 3.8f * s}, 3.2f * s, WHITE);
        DrawCircleV({base.x + 10.5f * s * sx, base.y - 4.2f * s}, 3.2f * s, WHITE);
        // Cute mint green collar bow!
        Vector2 collar{base.x, base.y - 18.8f * s};
        DrawInkCircle({collar.x - 4.0f * s, collar.y}, 3.2f * s, Palette::RARA_ACCENT, ink * 0.65f);
        DrawInkCircle({collar.x + 4.0f * s, collar.y}, 3.2f * s, Palette::RARA_ACCENT, ink * 0.65f);
        DrawInkCircle(collar, 2.3f * s, WHITE, ink * 0.6f);

        // Expressive pastel pink bunny arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 23.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.2f * s)
                           : (base.y - 12.2f * s);
        DrawInkCircle({base.x - 14.5f * s * sx, armY}, 4.5f * s, Palette::RARA_FUR, ink * 0.85f);
        DrawInkCircle({base.x + 14.5f * s * sx, armY}, 4.5f * s, Palette::RARA_FUR, ink * 0.85f);

        // Oversized chibi pastel-pink bunny head!
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};
        float headRx = 16.8f * s * sx;
        float headRy = 15.2f * s * sy;

        // Tall cute upright bunny ears (pastel pink fur + soft pale pink inner ear, like Rara sheet!)
        float earBob = std::sin(state.walkPhase * (state.isMoving ? 11.0f : 3.5f)) * 2.6f * s;
        // Left ear
        DrawInkEllipse(head.x - 7.5f * s, head.y - 23.5f * s + earBob * 0.45f, 5.6f * s, 15.0f * s, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x - 7.5f * s), static_cast<int>(head.y - 23.0f * s + earBob * 0.45f),
                    2.8f * s, 10.2f * s, Palette::RARA_SECONDARY);
        // Right ear (slightly tilted outward playfully)
        DrawInkEllipse(head.x + 8.2f * s, head.y - 23.0f * s - earBob * 0.45f, 5.6f * s, 14.8f * s, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x + 8.2f * s), static_cast<int>(head.y - 22.5f * s - earBob * 0.45f),
                    2.8f * s, 10.0f * s, Palette::RARA_SECONDARY);

        // Head base in pastel pink fur + glossy forehead highlight + softer inner cheek glow
        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x - 4.5f * s), static_cast<int>(head.y - 8.2f * s),
                    6.8f * s, 3.2f * s, ColorAlpha(WHITE, 0.48f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 4.5f * s),
                    11.2f * s * sx, 6.8f * s * sy, ColorAlpha(Palette::RARA_SECONDARY, 0.75f));

        // Signature big mint green bow on right ear base (like Reference Images 2 & 4!)
        Vector2 bow{head.x + 9.2f * s, head.y - 13.8f * s};
        DrawInkCircle({bow.x - 5.6f * s, bow.y - 0.8f * s}, 4.9f * s, Palette::RARA_ACCENT, ink * 0.8f);
        DrawInkCircle({bow.x + 5.6f * s, bow.y + 0.8f * s}, 4.9f * s, Palette::RARA_ACCENT, ink * 0.8f);
        DrawCircleV({bow.x - 6.5f * s, bow.y - 2.2f * s}, 1.6f * s, ColorAlpha(WHITE, 0.6f));
        DrawCircleV({bow.x + 4.8f * s, bow.y - 0.6f * s}, 1.6f * s, ColorAlpha(WHITE, 0.6f));
        DrawInkCircle(bow, 3.4f * s, ColorBrightness(Palette::RARA_ACCENT, 0.25f), ink * 0.75f);

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, true);

        // Floating glossy name badge
        if (state.showNameTag) {
            Rectangle tag{head.x - 25.0f * s, head.y - 47.0f * s, 50.0f * s, 17.0f * s};
            UIHelper::DrawGlossyRect(tag, Palette::RARA_PRIMARY, Palette::RARA_DARK, Palette::RARA_SECONDARY, 0.65f, 1.5f);
            UIHelper::DrawCenteredOutlinedText("RARA", static_cast<int>(head.x), static_cast<int>(tag.y + 3.0f * s),
                                               std::max(10, static_cast<int>(11.0f * s)), WHITE, Palette::INK, 1);
        }
    }
}

void DrawCharacter(PlayerId id, const CharacterVisualState& state) {
    if (id == PlayerId::Tupi) {
        DrawTupiBody(state.pos, state);
    } else {
        DrawRaraBody(state.pos, state);
    }
}

void DrawPortrait(PlayerId id, Vector2 center, float radius) {
    bool isTupi = (id == PlayerId::Tupi);
    float s = radius / 16.0f;

    if (isTupi) {
        // Mini fox ears
        DrawTriangle({center.x - 13 * s, center.y - 18 * s}, {center.x - 14 * s, center.y - 3 * s}, {center.x - 3 * s, center.y - 10 * s}, Palette::INK);
        DrawTriangle({center.x + 13 * s, center.y - 18 * s}, {center.x + 3 * s, center.y - 10 * s}, {center.x + 14 * s, center.y - 3 * s}, Palette::INK);
        DrawTriangle({center.x - 11.5f * s, center.y - 15 * s}, {center.x - 12 * s, center.y - 5 * s}, {center.x - 4.5f * s, center.y - 10 * s}, Palette::TUPI_PRIMARY);
        DrawTriangle({center.x + 11.5f * s, center.y - 15 * s}, {center.x + 4.5f * s, center.y - 10 * s}, {center.x + 12 * s, center.y - 5 * s}, Palette::TUPI_PRIMARY);
        DrawInkCircle(center, radius, Palette::TUPI_PRIMARY, 2.2f);
        DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 4.5f * s), 10.5f * s, 6.0f * s, Palette::TUPI_SECONDARY);
    } else {
        // Mini bunny ears + mint bow
        DrawInkEllipse(center.x - 5.5f * s, center.y - 15.5f * s, 4.2f * s, 10.0f * s, Palette::RARA_FUR, 2.0f);
        DrawInkEllipse(center.x + 6.0f * s, center.y - 15.0f * s, 4.2f * s, 10.0f * s, Palette::RARA_FUR, 2.0f);
        DrawInkCircle(center, radius, Palette::RARA_FUR, 2.2f);
        DrawInkCircle({center.x + 6.5f * s, center.y - 9.5f * s}, 3.6f * s, Palette::RARA_ACCENT, 1.5f);
    }

    // Mini cute eyes & nose
    DrawCircleV({center.x - 5.0f * s, center.y - 1.0f * s}, 2.8f * s, Palette::INK);
    DrawCircleV({center.x + 5.0f * s, center.y - 1.0f * s}, 2.8f * s, Palette::INK);
    DrawCircleV({center.x - 5.8f * s, center.y - 2.0f * s}, 1.0f * s, WHITE);
    DrawCircleV({center.x + 4.2f * s, center.y - 2.0f * s}, 1.0f * s, WHITE);
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 2.5f * s), 2.0f * s, 1.4f * s,
                isTupi ? Palette::INK : Palette::RARA_PRIMARY);
}

} // namespace CharacterRenderer

} // namespace trp
