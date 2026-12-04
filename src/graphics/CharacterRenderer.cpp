#include "graphics/CharacterRenderer.hpp"

#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>

namespace trp {

namespace CharacterRenderer {

namespace {
    void DrawEyes(Vector2 headCenter, Vector2 facing, float s, bool happy, bool downed) {
        Vector2 lookOffset{
            std::clamp(facing.x, -1.0f, 1.0f) * 3.0f * s,
            std::clamp(facing.y, -1.0f, 1.0f) * 2.0f * s
        };

        float eyeSpacing = 6.5f * s;
        Vector2 leftEye{headCenter.x - eyeSpacing + lookOffset.x, headCenter.y - 1.5f * s + lookOffset.y};
        Vector2 rightEye{headCenter.x + eyeSpacing + lookOffset.x, headCenter.y - 1.5f * s + lookOffset.y};

        if (downed) {
            // Dizzy X eyes
            float d = 3.0f * s;
            auto drawX = [&](Vector2 c) {
                DrawLineEx({c.x - d, c.y - d}, {c.x + d, c.y + d}, 2.2f * s, Palette::TUPI_DARK);
                DrawLineEx({c.x + d, c.y - d}, {c.x - d, c.y + d}, 2.2f * s, Palette::TUPI_DARK);
            };
            drawX(leftEye);
            drawX(rightEye);
            return;
        }

        if (happy) {
            // Happy "^ ^" smiling eyes
            auto drawArc = [&](Vector2 c) {
                DrawLineEx({c.x - 3.5f * s, c.y + 1.5f * s}, {c.x, c.y - 2.5f * s}, 2.5f * s, {36, 30, 38, 255});
                DrawLineEx({c.x, c.y - 2.5f * s}, {c.x + 3.5f * s, c.y + 1.5f * s}, 2.5f * s, {36, 30, 38, 255});
            };
            drawArc(leftEye);
            drawArc(rightEye);
        } else {
            // Expressive shiny eyes
            DrawCircleV(leftEye, 3.6f * s, {32, 28, 38, 255});
            DrawCircleV(rightEye, 3.6f * s, {32, 28, 38, 255});
            DrawCircleV({leftEye.x - 1.1f * s, leftEye.y - 1.2f * s}, 1.3f * s, WHITE);
            DrawCircleV({rightEye.x - 1.1f * s, rightEye.y - 1.2f * s}, 1.3f * s, WHITE);
        }

        // Rosy cheeks
        Color blush = {255, 130, 146, 130};
        DrawEllipse(static_cast<int>(leftEye.x - 2.5f * s), static_cast<int>(leftEye.y + 4.5f * s),
                    3.2f * s, 2.0f * s, blush);
        DrawEllipse(static_cast<int>(rightEye.x + 2.5f * s), static_cast<int>(rightEye.y + 4.5f * s),
                    3.2f * s, 2.0f * s, blush);

        // Cute smile
        Vector2 mouth{headCenter.x + lookOffset.x * 0.7f, headCenter.y + 4.2f * s + lookOffset.y * 0.5f};
        if (happy) {
            DrawCircleSector(mouth, 4.2f * s, 0.0f, 180.0f, 10, {180, 56, 78, 255});
        } else {
            DrawLineEx({mouth.x - 2.6f * s, mouth.y}, {mouth.x, mouth.y + 1.8f * s}, 1.8f * s, {58, 36, 42, 255});
            DrawLineEx({mouth.x, mouth.y + 1.8f * s}, {mouth.x + 2.6f * s, mouth.y}, 1.8f * s, {58, 36, 42, 255});
        }
    }

    void DrawTupiBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 4.5f * s
                                   : std::sin(state.walkPhase * 3.0f) * 1.4f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 2.5f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 90.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    17.0f * s * shadowScale, 7.5f * s * shadowScale, ColorAlpha(BLACK, 0.28f));

        Vector2 base{pos.x + sway * 0.3f, pos.y - yOff};

        // Fluffy squirrel/fox tail wagging behind
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        float tailWag = std::sin(state.walkPhase * (state.isMoving ? 14.0f : 4.5f)) * 4.0f * s;
        Vector2 tailBase{base.x + tailDir * 11.0f * s, base.y - 8.0f * s};
        Vector2 tailTip{base.x + tailDir * 22.0f * s, base.y - 19.0f * s + tailWag};
        DrawCircleV(tailBase, 8.0f * s, Palette::TUPI_PRIMARY);
        DrawCircleV(tailTip, 9.5f * s, Palette::TUPI_PRIMARY);
        DrawCircleV({tailTip.x + tailDir * 1.5f * s, tailTip.y - 1.5f * s}, 5.5f * s, Palette::TUPI_SECONDARY);

        // Animated feet
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 4.5f * s : 0.0f;
        DrawCircleV({base.x - 6.5f * s, base.y - 2.0f * s + stride * 0.5f}, 4.5f * s, Palette::TUPI_DARK);
        DrawCircleV({base.x + 6.5f * s, base.y - 2.0f * s - stride * 0.5f}, 4.5f * s, Palette::TUPI_DARK);

        // Torso
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 12.0f * s),
                    14.0f * s, 12.5f * s, Palette::TUPI_PRIMARY);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 11.0f * s),
                    8.5f * s, 8.0f * s, Palette::TUPI_SECONDARY);

        // Signature blue scarf + fluttering scarf tail
        Rectangle scarf{base.x - 12.5f * s, base.y - 21.0f * s, 25.0f * s, 6.0f * s};
        DrawRectangleRounded(scarf, 0.7f, 6, Palette::TUPI_ACCENT);
        Vector2 scarfEnd{base.x + tailDir * 17.0f * s, base.y - 14.0f * s + tailWag * 0.6f};
        DrawLineEx({base.x + tailDir * 9.0f * s, base.y - 18.0f * s}, scarfEnd, 5.0f * s, Palette::TUPI_ACCENT);

        // Arms (raise up during emote!)
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 22.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.0f * s)
                           : (base.y - 12.0f * s);
        DrawCircleV({base.x - 14.5f * s, armY}, 4.2f * s, Palette::TUPI_PRIMARY);
        DrawCircleV({base.x + 14.5f * s, armY}, 4.2f * s, Palette::TUPI_PRIMARY);

        // Head
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};

        // Pointy fox/squirrel ears
        Vector2 lEarTip{head.x - 13.0f * s, head.y - 20.0f * s};
        Vector2 rEarTip{head.x + 13.0f * s, head.y - 20.0f * s};
        DrawTriangle(lEarTip, {head.x - 14.0f * s, head.y - 4.0f * s}, {head.x - 3.0f * s, head.y - 11.0f * s}, Palette::TUPI_PRIMARY);
        DrawTriangle(rEarTip, {head.x + 3.0f * s, head.y - 11.0f * s}, {head.x + 14.0f * s, head.y - 4.0f * s}, Palette::TUPI_PRIMARY);
        // Inner ears
        DrawTriangle({head.x - 11.5f * s, head.y - 16.5f * s}, {head.x - 11.5f * s, head.y - 7.5f * s}, {head.x - 5.5f * s, head.y - 11.0f * s}, Palette::TUPI_SECONDARY);
        DrawTriangle({head.x + 11.5f * s, head.y - 16.5f * s}, {head.x + 5.5f * s, head.y - 11.0f * s}, {head.x + 11.5f * s, head.y - 7.5f * s}, Palette::TUPI_SECONDARY);

        // Head circle + snout highlight
        DrawCircleV(head, 15.0f * s, Palette::TUPI_PRIMARY);
        DrawCircleLinesV(head, 15.0f * s, ColorAlpha(Palette::TUPI_DARK, 0.45f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 4.5f * s),
                    9.5f * s, 6.2f * s, Palette::TUPI_SECONDARY);

        // Spiky hair tuft on top
        DrawTriangle({head.x - 2.0f * s, head.y - 21.0f * s},
                     {head.x - 5.0f * s, head.y - 13.0f * s},
                     {head.x + 3.0f * s, head.y - 13.0f * s}, Palette::TUPI_DARK);

        DrawEyes(head, state.facing, s, happy, state.isDowned);

        // Floating tag
        if (state.showNameTag) {
            Rectangle tag{head.x - 24.0f * s, head.y - 38.0f * s, 48.0f * s, 16.0f * s};
            DrawRectangleRounded(tag, 0.6f, 6, ColorAlpha(Palette::UI_PANEL, 0.82f));
            DrawRectangleRoundedLinesEx(tag, 0.6f, 6, 1.5f, Palette::TUPI_PRIMARY);
            UIHelper::DrawCenteredText("TUPI", static_cast<int>(head.x), static_cast<int>(tag.y + 2.0f * s),
                                       std::max(10, static_cast<int>(11.0f * s)), Palette::TUPI_SECONDARY);
        }
    }

    void DrawRaraBody(Vector2 pos, const CharacterVisualState& state) {
        float s = state.scale;
        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 4.5f * s
                                   : std::sin(state.walkPhase * 3.0f + 1.2f) * 1.4f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 2.5f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        // Ground shadow
        float shadowScale = std::clamp(1.0f - state.hopHeight / 90.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    17.0f * s * shadowScale, 7.5f * s * shadowScale, ColorAlpha(BLACK, 0.28f));

        Vector2 base{pos.x + sway * 0.3f, pos.y - yOff};

        // Fluffy white bunny pom-pom tail
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        DrawCircleV({base.x + tailDir * 13.0f * s, base.y - 9.0f * s}, 6.5f * s, WHITE);

        // Animated feet
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 4.5f * s : 0.0f;
        DrawCircleV({base.x - 6.5f * s, base.y - 2.0f * s + stride * 0.5f}, 4.5f * s, Palette::RARA_DARK);
        DrawCircleV({base.x + 6.5f * s, base.y - 2.0f * s - stride * 0.5f}, 4.5f * s, Palette::RARA_DARK);

        // Dress/torso silhouette (distinct from Tupi)
        DrawTriangle({base.x, base.y - 24.0f * s},
                     {base.x - 16.0f * s, base.y - 3.0f * s},
                     {base.x + 16.0f * s, base.y - 3.0f * s}, Palette::RARA_PRIMARY);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 12.0f * s),
                    12.5f * s, 10.5f * s, Palette::RARA_PRIMARY);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 11.0f * s),
                    7.5f * s, 7.0f * s, Palette::RARA_SECONDARY);

        // Mint collar accent
        DrawCircleV({base.x, base.y - 19.5f * s}, 4.0f * s, Palette::RARA_ACCENT);

        // Arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 22.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.0f * s)
                           : (base.y - 12.0f * s);
        DrawCircleV({base.x - 14.0f * s, armY}, 4.0f * s, Palette::RARA_SECONDARY);
        DrawCircleV({base.x + 14.0f * s, armY}, 4.0f * s, Palette::RARA_SECONDARY);

        // Head
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};

        // Tall expressive bunny ears (bobbing with movement!)
        float earBob = std::sin(state.walkPhase * (state.isMoving ? 11.0f : 3.2f)) * 2.5f * s;
        // Left upright ear
        DrawEllipse(static_cast<int>(head.x - 7.0f * s), static_cast<int>(head.y - 21.0f * s + earBob * 0.5f),
                    5.0f * s, 13.0f * s, Palette::RARA_PRIMARY);
        DrawEllipse(static_cast<int>(head.x - 7.0f * s), static_cast<int>(head.y - 20.5f * s + earBob * 0.5f),
                    2.6f * s, 9.0f * s, Palette::RARA_SECONDARY);

        // Right playfully tilted ear
        Vector2 rEarStart{head.x + 7.5f * s, head.y - 11.0f * s};
        Vector2 rEarEnd{head.x + 12.5f * s, head.y - 29.0f * s - earBob * 0.5f};
        DrawLineEx(rEarStart, rEarEnd, 9.5f * s, Palette::RARA_PRIMARY);
        DrawCircleV(rEarEnd, 4.7f * s, Palette::RARA_PRIMARY);
        DrawLineEx({rEarStart.x + 0.5f * s, rEarStart.y - 2.0f * s},
                   {rEarEnd.x - 0.5f * s, rEarEnd.y + 2.0f * s}, 4.8f * s, Palette::RARA_SECONDARY);

        // Head circle
        DrawCircleV(head, 15.0f * s, Palette::RARA_SECONDARY);
        DrawCircleLinesV(head, 15.0f * s, ColorAlpha(Palette::RARA_DARK, 0.45f));

        // Signature mint hair bow on right ear base
        Vector2 bow{head.x + 9.0f * s, head.y - 12.0f * s};
        DrawTriangle(bow, {bow.x - 6.0f * s, bow.y - 4.0f * s}, {bow.x - 5.0f * s, bow.y + 4.0f * s}, Palette::RARA_ACCENT);
        DrawTriangle(bow, {bow.x + 5.0f * s, bow.y + 4.0f * s}, {bow.x + 6.0f * s, bow.y - 4.0f * s}, Palette::RARA_ACCENT);
        DrawCircleV(bow, 2.8f * s, WHITE);

        DrawEyes(head, state.facing, s, happy, state.isDowned);

        // Floating tag
        if (state.showNameTag) {
            Rectangle tag{head.x - 24.0f * s, head.y - 45.0f * s, 48.0f * s, 16.0f * s};
            DrawRectangleRounded(tag, 0.6f, 6, ColorAlpha(Palette::UI_PANEL, 0.82f));
            DrawRectangleRoundedLinesEx(tag, 0.6f, 6, 1.5f, Palette::RARA_PRIMARY);
            UIHelper::DrawCenteredText("RARA", static_cast<int>(head.x), static_cast<int>(tag.y + 2.0f * s),
                                       std::max(10, static_cast<int>(11.0f * s)), Palette::RARA_SECONDARY);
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
    DrawCircleV(center, radius, bg);
    DrawCircleV(center, radius * 0.78f, inner);
    DrawCircleV({center.x - radius * 0.28f, center.y - radius * 0.08f}, radius * 0.14f, {32, 28, 38, 255});
    DrawCircleV({center.x + radius * 0.28f, center.y - radius * 0.08f}, radius * 0.14f, {32, 28, 38, 255});
}

} // namespace CharacterRenderer

} // namespace trp
