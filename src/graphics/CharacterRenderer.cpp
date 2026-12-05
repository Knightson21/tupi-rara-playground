#include "graphics/CharacterRenderer.hpp"

#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>

namespace trp {

namespace CharacterRenderer {

namespace {
    void DrawInkCircle(Vector2 center, float radius, Color fill, float outline = 2.4f) {
        DrawCircleV(center, radius + outline, Palette::INK);
        DrawCircleV(center, radius, fill);
    }

    void DrawInkEllipse(float cx, float cy, float rx, float ry, Color fill, float outline = 2.4f) {
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx + outline, ry + outline, Palette::INK);
        DrawEllipse(static_cast<int>(cx), static_cast<int>(cy), rx, ry, fill);
    }

    void DrawCartoonEyesAndFace(Vector2 headCenter, Vector2 facing, float s,
                                float walkPhase, bool happy, bool downed, bool isRara) {
        Vector2 look{
            std::clamp(facing.x, -1.0f, 1.0f) * 3.4f * s,
            std::clamp(facing.y, -1.0f, 1.0f) * 2.0f * s
        };

        float spacing = 6.6f * s;
        Vector2 lEye{headCenter.x - spacing + look.x, headCenter.y - 1.2f * s + look.y};
        Vector2 rEye{headCenter.x + spacing + look.x, headCenter.y - 1.2f * s + look.y};

        // Periodic natural cartoon blink
        float blinkCycle = std::fmod(walkPhase * 0.45f + (isRara ? 1.7f : 0.3f), 4.2f);
        bool blinking = (!happy && !downed && blinkCycle > 4.06f);

        if (downed) {
            float d = 3.6f * s;
            auto drawSpiralX = [&](Vector2 c) {
                DrawCircleV(c, 5.2f * s, WHITE);
                DrawCircleLinesV(c, 5.2f * s, Palette::INK);
                DrawLineEx({c.x - d, c.y - d}, {c.x + d, c.y + d}, 2.4f * s, Palette::INK);
                DrawLineEx({c.x + d, c.y - d}, {c.x - d, c.y + d}, 2.4f * s, Palette::INK);
            };
            drawSpiralX(lEye);
            drawSpiralX(rEye);
            // Wavy dizzy mouth
            DrawEllipse(static_cast<int>(headCenter.x), static_cast<int>(headCenter.y + 6.5f * s),
                        4.0f * s, 2.8f * s, Palette::INK);
            return;
        }

        if (happy) {
            // Joyful thick comic "^ ^" arcs
            auto drawHappyArc = [&](Vector2 c) {
                DrawLineEx({c.x - 4.4f * s, c.y + 1.8f * s}, {c.x, c.y - 3.4f * s}, 3.0f * s, Palette::INK);
                DrawLineEx({c.x, c.y - 3.4f * s}, {c.x + 4.4f * s, c.y + 1.8f * s}, 3.0f * s, Palette::INK);
            };
            drawHappyArc(lEye);
            drawHappyArc(rEye);
        } else if (blinking) {
            DrawLineEx({lEye.x - 4.5f * s, lEye.y}, {lEye.x + 4.5f * s, lEye.y}, 2.6f * s, Palette::INK);
            DrawLineEx({rEye.x - 4.5f * s, rEye.y}, {rEye.x + 4.5f * s, rEye.y}, 2.6f * s, Palette::INK);
        } else {
            // Oversized expressive cartoon eyes with white sclera, colored iris, & double catchlights!
            Color irisCol = isRara ? Color{192, 58, 128, 255} : Color{42, 134, 212, 255};
            auto drawBigEye = [&](Vector2 c, bool left) {
                DrawInkEllipse(c.x, c.y, 4.9f * s, 5.6f * s, WHITE, 1.5f * s);
                Vector2 pupil{c.x + look.x * 0.25f, c.y + 0.4f * s + look.y * 0.2f};
                DrawCircleV(pupil, 3.4f * s, irisCol);
                DrawCircleV(pupil, 2.2f * s, Palette::INK);
                // Big & tiny glossy specular sparkles
                DrawCircleV({pupil.x - 1.3f * s, pupil.y - 1.6f * s}, 1.55f * s, WHITE);
                DrawCircleV({pupil.x + 1.2f * s, pupil.y + 1.2f * s}, 0.75f * s, WHITE);
                // Cute cartoon eyelashes for Rara
                if (isRara) {
                    float side = left ? -1.0f : 1.0f;
                    DrawLineEx({c.x + side * 4.2f * s, c.y - 3.4f * s},
                               {c.x + side * 6.8f * s, c.y - 5.2f * s}, 1.9f * s, Palette::INK);
                }
            };
            drawBigEye(lEye, true);
            drawBigEye(rEye, false);
        }

        // Expressive cartoon eyebrows
        float browLift = happy ? -2.2f * s : 0.0f;
        DrawLineEx({lEye.x - 3.5f * s, lEye.y - 7.0f * s + browLift},
                   {lEye.x + 2.8f * s, lEye.y - 7.8f * s + browLift}, 2.2f * s, Palette::INK);
        DrawLineEx({rEye.x - 2.8f * s, rEye.y - 7.8f * s + browLift},
                   {rEye.x + 3.5f * s, rEye.y - 7.0f * s + browLift}, 2.2f * s, Palette::INK);

        // Juicy rosy cartoon blush ovals
        Color blush = {255, 112, 140, 165};
        DrawEllipse(static_cast<int>(lEye.x - 3.5f * s), static_cast<int>(lEye.y + 5.8f * s),
                    3.8f * s, 2.3f * s, blush);
        DrawEllipse(static_cast<int>(rEye.x + 3.5f * s), static_cast<int>(rEye.y + 5.8f * s),
                    3.8f * s, 2.3f * s, blush);

        // Cute button nose
        Vector2 nose{headCenter.x + look.x * 0.85f, headCenter.y + 2.6f * s + look.y * 0.4f};
        DrawEllipse(static_cast<int>(nose.x), static_cast<int>(nose.y),
                    2.4f * s, 1.8f * s, isRara ? Palette::RARA_PRIMARY : Palette::INK);

        // Expressive mouth (big happy open smile with cute pink tongue when cheering!)
        Vector2 mouth{headCenter.x + look.x * 0.75f, headCenter.y + 5.6f * s + look.y * 0.4f};
        if (happy) {
            DrawCircleSector(mouth, 5.4f * s, 0.0f, 180.0f, 12, Palette::INK);
            DrawCircleSector({mouth.x, mouth.y + 0.6f * s}, 4.0f * s, 0.0f, 180.0f, 10, {218, 62, 92, 255});
            DrawEllipse(static_cast<int>(mouth.x), static_cast<int>(mouth.y + 3.2f * s),
                        2.5f * s, 1.5f * s, {255, 152, 174, 255});
        } else {
            // Classic cheerful ":3" cat/critter cartoon smile
            DrawLineEx({mouth.x - 3.4f * s, mouth.y + 0.2f * s}, {mouth.x - 1.1f * s, mouth.y + 2.2f * s}, 2.0f * s, Palette::INK);
            DrawLineEx({mouth.x - 1.1f * s, mouth.y + 2.2f * s}, {mouth.x, mouth.y + 0.6f * s}, 2.0f * s, Palette::INK);
            DrawLineEx({mouth.x, mouth.y + 0.6f * s}, {mouth.x + 1.1f * s, mouth.y + 2.2f * s}, 2.0f * s, Palette::INK);
            DrawLineEx({mouth.x + 1.1f * s, mouth.y + 2.2f * s}, {mouth.x + 3.4f * s, mouth.y + 0.2f * s}, 2.0f * s, Palette::INK);
        }
    }

    void DrawTupiBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float ink = 2.4f * s;

        // Cartoon squash & stretch!
        float hopStretch = std::clamp(state.hopHeight / 110.0f, 0.0f, 0.22f);
        float walkSquash = state.isMoving ? std::sin(state.walkPhase * 22.0f) * 0.06f : std::sin(state.walkPhase * 3.5f) * 0.025f;
        float sx = 1.0f - hopStretch * 0.5f + walkSquash;
        float sy = 1.0f + hopStretch - walkSquash;

        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 5.2f * s
                                   : std::sin(state.walkPhase * 3.2f) * 1.6f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 3.0f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.5f * s),
                    19.0f * s * shadowScale, 8.0f * s * shadowScale, ColorAlpha(Palette::INK, 0.30f));

        Vector2 base{pos.x + sway * 0.3f, pos.y - yOff};

        // Oversized fluffy cartoon squirrel/fox tail with cream swoosh + thick comic outline
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        float tailWag = std::sin(state.walkPhase * (state.isMoving ? 15.0f : 5.0f)) * 5.5f * s;
        Vector2 t1{base.x + tailDir * 12.0f * s, base.y - 9.0f * s};
        Vector2 t2{base.x + tailDir * 23.0f * s, base.y - 21.0f * s + tailWag};
        Vector2 t3{base.x + tailDir * 27.0f * s, base.y - 27.0f * s + tailWag * 1.2f};
        DrawCircleV(t1, 9.5f * s + ink, Palette::INK);
        DrawCircleV(t2, 11.5f * s + ink, Palette::INK);
        DrawCircleV(t3, 6.5f * s + ink, Palette::INK);
        DrawCircleV(t1, 9.5f * s, Palette::TUPI_PRIMARY);
        DrawCircleV(t2, 11.5f * s, Palette::TUPI_PRIMARY);
        DrawCircleV(t3, 6.5f * s, Palette::TUPI_SECONDARY);
        DrawCircleV({t2.x + tailDir * 2.5f * s, t2.y - 2.5f * s}, 6.5f * s, Palette::TUPI_SECONDARY);

        // Chunky cartoon shoes/feet stepping alternately
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.5f * s : 0.0f;
        DrawInkEllipse(base.x - 7.5f * s, base.y - 2.5f * s + stride * 0.5f, 6.2f * s, 4.4f * s, Palette::TUPI_DARK, ink * 0.85f);
        DrawInkEllipse(base.x + 7.5f * s, base.y - 2.5f * s - stride * 0.5f, 6.2f * s, 4.4f * s, Palette::TUPI_DARK, ink * 0.85f);

        // Chubby cel-shaded torso
        DrawInkEllipse(base.x, base.y - 12.5f * s, 14.5f * s * sx, 12.5f * s * sy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 10.5f * s),
                    9.0f * s * sx, 8.2f * s * sy, Palette::TUPI_SECONDARY);

        // Superhero-style bright blue cartoon scarf with knot & flowing tail!
        Vector2 scarfTail{base.x + tailDir * 20.0f * s, base.y - 13.0f * s + tailWag * 0.7f};
        DrawLineEx({base.x + tailDir * 9.0f * s, base.y - 18.5f * s}, scarfTail, 8.5f * s, Palette::INK);
        DrawLineEx({base.x + tailDir * 9.0f * s, base.y - 18.5f * s}, scarfTail, 5.2f * s, Palette::TUPI_ACCENT);
        Rectangle scarf{base.x - 13.5f * s * sx, base.y - 22.0f * s, 27.0f * s * sx, 7.0f * s};
        DrawRectangleRounded(scarf, 0.75f, 6, Palette::TUPI_ACCENT);
        DrawRectangleRoundedLinesEx(scarf, 0.75f, 6, ink * 0.85f, Palette::INK);
        DrawInkCircle({base.x + tailDir * 8.0f * s, base.y - 18.5f * s}, 3.6f * s, Palette::TUPI_ACCENT, ink * 0.75f);

        // Expressive cartoon mitten arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 24.5f * s - std::sin(state.emoteTimer * 18.0f) * 3.5f * s)
                           : (base.y - 12.5f * s);
        DrawInkCircle({base.x - 15.5f * s * sx, armY}, 4.8f * s, Palette::TUPI_PRIMARY, ink * 0.85f);
        DrawInkCircle({base.x + 15.5f * s * sx, armY}, 4.8f * s, Palette::TUPI_PRIMARY, ink * 0.85f);

        // Oversized expressive cartoon head!
        Vector2 head{base.x + sway * 0.3f, base.y - 32.0f * s};
        float headRx = 16.5f * s * sx;
        float headRy = 15.6f * s * sy;

        // Big pointy fox/squirrel ears with thick ink silhouette
        auto drawEar = [&](float dir) {
            Vector2 tip{head.x + dir * 15.0f * s, head.y - 23.0f * s};
            Vector2 outer{head.x + dir * 15.5f * s, head.y - 4.0f * s};
            Vector2 inner{head.x + dir * 3.5f * s, head.y - 12.0f * s};
            // Ink outline via thick lines + triangle
            DrawLineEx(tip, outer, ink * 2.1f, Palette::INK);
            DrawLineEx(tip, inner, ink * 2.1f, Palette::INK);
            DrawCircleV(tip, ink * 1.05f, Palette::INK);
            if (dir < 0) {
                DrawTriangle(tip, outer, inner, Palette::TUPI_PRIMARY);
                DrawTriangle({head.x - 13.0f * s, head.y - 18.5f * s},
                             {head.x - 13.0f * s, head.y - 7.5f * s},
                             {head.x - 6.0f * s, head.y - 11.5f * s}, Palette::TUPI_SECONDARY);
            } else {
                DrawTriangle(tip, inner, outer, Palette::TUPI_PRIMARY);
                DrawTriangle({head.x + 13.0f * s, head.y - 18.5f * s},
                             {head.x + 6.0f * s, head.y - 11.5f * s},
                             {head.x + 13.0f * s, head.y - 7.5f * s}, Palette::TUPI_SECONDARY);
            }
        };
        drawEar(-1.0f);
        drawEar(+1.0f);

        // Head base + cel-shade highlight + cream cheeks/muzzle
        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(head.x - 4.5f * s), static_cast<int>(head.y - 7.5f * s),
                    6.0f * s, 3.2f * s, ColorAlpha(WHITE, 0.28f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 5.2f * s),
                    11.2f * s * sx, 6.8f * s * sy, Palette::TUPI_SECONDARY);

        // Cheeky cartoon hair-tuft curl on crown
        Vector2 tuftTip{head.x - 1.5f * s, head.y - 23.0f * s};
        DrawLineEx(tuftTip, {head.x - 5.5f * s, head.y - 14.0f * s}, ink * 1.6f, Palette::INK);
        DrawLineEx(tuftTip, {head.x + 4.0f * s, head.y - 14.0f * s}, ink * 1.6f, Palette::INK);
        DrawTriangle(tuftTip, {head.x - 5.5f * s, head.y - 14.0f * s},
                     {head.x + 4.0f * s, head.y - 14.0f * s}, Palette::TUPI_DARK);

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, false);

        // Floating comic name badge
        if (state.showNameTag) {
            Rectangle tag{head.x - 25.0f * s, head.y - 41.0f * s, 50.0f * s, 17.0f * s};
            DrawRectangleRounded({tag.x + 1.5f, tag.y + 2.0f, tag.width, tag.height}, 0.65f, 6, ColorAlpha(Palette::INK, 0.4f));
            DrawRectangleRounded(tag, 0.65f, 6, Palette::TUPI_PRIMARY);
            DrawRectangleRoundedLinesEx(tag, 0.65f, 6, 2.0f, Palette::INK);
            UIHelper::DrawCenteredOutlinedText("TUPI", static_cast<int>(head.x), static_cast<int>(tag.y + 3.0f * s),
                                               std::max(10, static_cast<int>(11.0f * s)), WHITE, Palette::INK, 1);
        }
    }

    void DrawRaraBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float ink = 2.4f * s;

        float hopStretch = std::clamp(state.hopHeight / 110.0f, 0.0f, 0.22f);
        float walkSquash = state.isMoving ? std::sin(state.walkPhase * 22.0f) * 0.06f : std::sin(state.walkPhase * 3.5f + 1.0f) * 0.025f;
        float sx = 1.0f - hopStretch * 0.5f + walkSquash;
        float sy = 1.0f + hopStretch - walkSquash;

        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 5.2f * s
                                   : std::sin(state.walkPhase * 3.2f + 1.2f) * 1.6f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 3.0f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.5f * s),
                    19.0f * s * shadowScale, 8.0f * s * shadowScale, ColorAlpha(Palette::INK, 0.30f));

        Vector2 base{pos.x + sway * 0.3f, pos.y - yOff};

        // Fluffy cartoon pom-pom bunny tail with comic outline
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        DrawInkCircle({base.x + tailDir * 14.5f * s, base.y - 9.0f * s}, 7.2f * s, WHITE, ink * 0.9f);

        // Chunky cartoon shoes stepping alternately
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.5f * s : 0.0f;
        DrawInkEllipse(base.x - 7.5f * s, base.y - 2.5f * s + stride * 0.5f, 6.2f * s, 4.4f * s, Palette::RARA_DARK, ink * 0.85f);
        DrawInkEllipse(base.x + 7.5f * s, base.y - 2.5f * s - stride * 0.5f, 6.2f * s, 4.4f * s, Palette::RARA_DARK, ink * 0.85f);

        // Flared cartoon tunic dress with bold ink outline + mint trim!
        Vector2 dTop{base.x, base.y - 25.0f * s * sy};
        Vector2 dL{base.x - 17.5f * s * sx, base.y - 3.5f * s};
        Vector2 dR{base.x + 17.5f * s * sx, base.y - 3.5f * s};
        DrawLineEx(dTop, dL, ink * 2.1f, Palette::INK);
        DrawLineEx(dTop, dR, ink * 2.1f, Palette::INK);
        DrawLineEx(dL, dR, ink * 2.1f, Palette::INK);
        DrawTriangle(dTop, dL, dR, Palette::RARA_PRIMARY);
        DrawInkEllipse(base.x, base.y - 13.0f * s, 12.5f * s * sx, 10.5f * s * sy, Palette::RARA_PRIMARY, ink * 0.7f);
        // Cute scalloped white hem dots
        DrawCircleV({base.x - 9.0f * s * sx, base.y - 4.2f * s}, 3.0f * s, Palette::RARA_SECONDARY);
        DrawCircleV({base.x, base.y - 3.8f * s}, 3.2f * s, Palette::RARA_SECONDARY);
        DrawCircleV({base.x + 9.0f * s * sx, base.y - 4.2f * s}, 3.0f * s, Palette::RARA_SECONDARY);
        // Mint brooch at collar
        DrawInkCircle({base.x, base.y - 19.5f * s}, 4.5f * s, Palette::RARA_ACCENT, ink * 0.75f);
        DrawCircleV({base.x - 1.2f * s, base.y - 20.8f * s}, 1.5f * s, WHITE);

        // Expressive cartoon arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 24.5f * s - std::sin(state.emoteTimer * 18.0f) * 3.5f * s)
                           : (base.y - 12.5f * s);
        DrawInkCircle({base.x - 15.2f * s * sx, armY}, 4.6f * s, Palette::RARA_SECONDARY, ink * 0.85f);
        DrawInkCircle({base.x + 15.2f * s * sx, armY}, 4.6f * s, Palette::RARA_SECONDARY, ink * 0.85f);

        // Oversized expressive cartoon head!
        Vector2 head{base.x + sway * 0.3f, base.y - 32.0f * s};
        float headRx = 16.5f * s * sx;
        float headRy = 15.6f * s * sy;

        // Super bouncy tall cartoon bunny ears with thick ink outlines!
        float earBob = std::sin(state.walkPhase * (state.isMoving ? 11.0f : 3.5f)) * 3.2f * s;
        // Left upright bouncy ear
        DrawInkEllipse(head.x - 7.5f * s, head.y - 22.5f * s + earBob * 0.5f, 5.8f * s, 14.5f * s, Palette::RARA_PRIMARY, ink);
        DrawEllipse(static_cast<int>(head.x - 7.5f * s), static_cast<int>(head.y - 22.0f * s + earBob * 0.5f),
                    3.0f * s, 10.0f * s, Palette::RARA_SECONDARY);

        // Right playfully flopped cartoon ear
        Vector2 rStart{head.x + 8.0f * s, head.y - 12.0f * s};
        Vector2 rMid{head.x + 13.5f * s, head.y - 28.0f * s - earBob * 0.4f};
        Vector2 rTip{head.x + 21.0f * s, head.y - 22.0f * s - earBob * 0.8f};
        DrawLineEx(rStart, rMid, 11.2f * s + ink * 2.0f, Palette::INK);
        DrawLineEx(rMid, rTip, 10.0f * s + ink * 2.0f, Palette::INK);
        DrawCircleV(rMid, 5.6f * s + ink, Palette::INK);
        DrawCircleV(rTip, 5.0f * s + ink, Palette::INK);
        DrawLineEx(rStart, rMid, 11.2f * s, Palette::RARA_PRIMARY);
        DrawLineEx(rMid, rTip, 10.0f * s, Palette::RARA_PRIMARY);
        DrawCircleV(rMid, 5.6f * s, Palette::RARA_PRIMARY);
        DrawCircleV(rTip, 5.0f * s, Palette::RARA_PRIMARY);
        DrawLineEx({rStart.x + 0.5f * s, rStart.y - 2.0f * s}, rMid, 5.0f * s, Palette::RARA_SECONDARY);

        // Head circle + candy highlight
        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::RARA_SECONDARY, ink);
        DrawEllipse(static_cast<int>(head.x - 4.8f * s), static_cast<int>(head.y - 8.0f * s),
                    6.0f * s, 3.0f * s, ColorAlpha(WHITE, 0.55f));

        // Oversized cartoon mint bow on right ear base!
        Vector2 bow{head.x + 9.5f * s, head.y - 13.5f * s};
        DrawInkCircle({bow.x - 5.5f * s, bow.y}, 4.8f * s, Palette::RARA_ACCENT, ink * 0.8f);
        DrawInkCircle({bow.x + 5.5f * s, bow.y}, 4.8f * s, Palette::RARA_ACCENT, ink * 0.8f);
        DrawInkCircle(bow, 3.5f * s, WHITE, ink * 0.75f);

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, true);

        // Floating comic name badge
        if (state.showNameTag) {
            Rectangle tag{head.x - 25.0f * s, head.y - 48.0f * s, 50.0f * s, 17.0f * s};
            DrawRectangleRounded({tag.x + 1.5f, tag.y + 2.0f, tag.width, tag.height}, 0.65f, 6, ColorAlpha(Palette::INK, 0.4f));
            DrawRectangleRounded(tag, 0.65f, 6, Palette::RARA_PRIMARY);
            DrawRectangleRoundedLinesEx(tag, 0.65f, 6, 2.0f, Palette::INK);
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
    Color bg = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    Color inner = isTupi ? Palette::TUPI_SECONDARY : Palette::RARA_SECONDARY;
    DrawInkCircle(center, radius, bg, 2.5f);
    DrawCircleV(center, radius * 0.76f, inner);
    DrawCircleV({center.x - radius * 0.28f, center.y - radius * 0.08f}, radius * 0.16f, Palette::INK);
    DrawCircleV({center.x + radius * 0.28f, center.y - radius * 0.08f}, radius * 0.16f, Palette::INK);
    DrawCircleV({center.x - radius * 0.32f, center.y - radius * 0.14f}, radius * 0.06f, WHITE);
    DrawCircleV({center.x + radius * 0.24f, center.y - radius * 0.14f}, radius * 0.06f, WHITE);
}

} // namespace CharacterRenderer

} // namespace trp
