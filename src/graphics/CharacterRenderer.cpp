#include "graphics/CharacterRenderer.hpp"

#include "core/Customization.hpp"
#include "core/ParticleSystem.hpp"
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

    void DrawHeroCapeBehind(Vector2 base, float tailDir, float s, float wag, bool isRara) {
        Color capeCol = isRara ? Color{236, 68, 128, 255} : Color{226, 48, 56, 255};
        Vector2 topL{base.x - 10.0f * s, base.y - 21.0f * s};
        Vector2 topR{base.x + 10.0f * s, base.y - 21.0f * s};
        Vector2 botL{base.x - 18.0f * s + tailDir * 6.0f * s + wag * 0.4f, base.y - 1.0f * s};
        Vector2 botR{base.x + 18.0f * s + tailDir * 6.0f * s + wag * 0.4f, base.y - 1.0f * s};
        DrawLineEx(topL, botL, 4.5f * s, Palette::INK);
        DrawLineEx(topR, botR, 4.5f * s, Palette::INK);
        DrawLineEx(botL, botR, 4.5f * s, Palette::INK);
        DrawTriangle(topL, botL, botR, capeCol);
        DrawTriangle(topL, botR, topR, capeCol);
    }

    void DrawOutfitOverlay(Vector2 base, float sx, float sy, float s, float ink,
                           OutfitType outfit, bool isRara) {
        if (outfit == OutfitType::Default) {
            return;
        }

        if (outfit == OutfitType::Sailor) {
            // Crisp blue & white striped sailor shirt
            Rectangle shirt{base.x - 13.5f * s * sx, base.y - 22.0f * s, 27.0f * s * sx, 16.5f * s * sy};
            DrawRectangleRounded(shirt, 0.45f, 6, WHITE);
            for (int i = 0; i < 3; ++i) {
                float y = shirt.y + 3.0f * s + i * 4.8f * s;
                DrawRectangle(static_cast<int>(shirt.x + 2.0f * s), static_cast<int>(y),
                              static_cast<int>(shirt.width - 4.0f * s), static_cast<int>(2.4f * s), {46, 134, 224, 255});
            }
            DrawRectangleRoundedLinesEx(shirt, 0.45f, 6, ink * 0.85f, Palette::INK);
            // Red sailor tie knot
            DrawInkCircle({base.x, base.y - 19.5f * s}, 3.2f * s, Palette::UI_RED, ink * 0.6f);
        } else if (outfit == OutfitType::WinterCoat) {
            // Cozy fluffy winter parka coat with white fur trim!
            Color coatCol = isRara ? Color{106, 182, 236, 255} : Color{74, 154, 226, 255};
            Rectangle coat{base.x - 15.0f * s * sx, base.y - 23.0f * s, 30.0f * s * sx, 19.0f * s * sy};
            DrawRectangleRounded(coat, 0.42f, 6, coatCol);
            DrawRectangleRoundedLinesEx(coat, 0.42f, 6, ink * 0.9f, Palette::INK);
            // Fluffy white collar & hem trim
            DrawInkEllipse(base.x, base.y - 21.5f * s, 13.0f * s * sx, 4.2f * s, WHITE, ink * 0.65f);
            DrawInkEllipse(base.x, base.y - 5.2f * s, 14.5f * s * sx, 3.4f * s, WHITE, ink * 0.65f);
            // Center buttons
            DrawCircleV({base.x, base.y - 14.0f * s}, 2.0f * s, Palette::UI_GOLD);
            DrawCircleV({base.x, base.y - 9.5f * s}, 2.0f * s, Palette::UI_GOLD);
        } else if (outfit == OutfitType::Explorer) {
            // Khaki safari explorer vest with pockets & belt
            Color khaki = {196, 162, 108, 255};
            Color khakiDark = {144, 114, 68, 255};
            Rectangle vest{base.x - 14.0f * s * sx, base.y - 22.5f * s, 28.0f * s * sx, 17.5f * s * sy};
            DrawRectangleRounded(vest, 0.35f, 6, khaki);
            DrawLineEx({base.x, vest.y + 2.0f * s}, {base.x, vest.y + vest.height - 2.0f * s}, 2.0f * s, Palette::INK);
            // Pockets
            DrawRectangleRounded({vest.x + 3.0f * s, vest.y + 7.5f * s, 7.5f * s, 6.0f * s}, 0.3f, 4, khakiDark);
            DrawRectangleRounded({vest.x + vest.width - 10.5f * s, vest.y + 7.5f * s, 7.5f * s, 6.0f * s}, 0.3f, 4, khakiDark);
            DrawRectangleRoundedLinesEx(vest, 0.35f, 6, ink * 0.85f, Palette::INK);
        } else if (outfit == OutfitType::HeroCape) {
            // Superhero tunic with golden star emblem!
            Color suit = isRara ? Color{148, 86, 236, 255} : Color{46, 128, 234, 255};
            Rectangle tunic{base.x - 14.0f * s * sx, base.y - 22.5f * s, 28.0f * s * sx, 17.5f * s * sy};
            DrawRectangleRounded(tunic, 0.42f, 6, suit);
            DrawRectangleRoundedLinesEx(tunic, 0.42f, 6, ink * 0.85f, Palette::INK);
            // Golden belt & chest star
            DrawRectangle(static_cast<int>(tunic.x + 2.0f * s), static_cast<int>(base.y - 9.0f * s),
                          static_cast<int>(tunic.width - 4.0f * s), static_cast<int>(3.5f * s), Palette::UI_GOLD);
            UIHelper::DrawComicStarburst({base.x, base.y - 15.0f * s}, 2.8f * s, 6.2f * s, 5, -18.0f,
                                         Palette::UI_GOLD, Palette::INK);
        } else if (outfit == OutfitType::CaptainJersey) {
            // Trophy Unlockable: Champion Soccer Captain Jersey with vertical stripes & gold star!
            Color teamCol = isRara ? Palette::RARA_PRIMARY : Palette::TUPI_PRIMARY;
            Rectangle jersey{base.x - 14.0f * s * sx, base.y - 22.5f * s, 28.0f * s * sx, 17.5f * s * sy};
            DrawRectangleRounded(jersey, 0.42f, 6, WHITE);
            // Crisp vertical team stripes
            DrawRectangle(static_cast<int>(jersey.x + 5.0f * s), static_cast<int>(jersey.y + 2.0f * s),
                          static_cast<int>(4.2f * s), static_cast<int>(jersey.height - 4.0f * s), teamCol);
            DrawRectangle(static_cast<int>(jersey.x + jersey.width - 9.2f * s), static_cast<int>(jersey.y + 2.0f * s),
                          static_cast<int>(4.2f * s), static_cast<int>(jersey.height - 4.0f * s), teamCol);
            DrawRectangleRoundedLinesEx(jersey, 0.42f, 6, ink * 0.85f, Palette::INK);
            // Golden Captain V-collar & champion star crest
            DrawLineEx({base.x - 5.0f * s, jersey.y + 1.0f * s}, {base.x, jersey.y + 5.5f * s}, 2.6f * s, Palette::UI_GOLD);
            DrawLineEx({base.x + 5.0f * s, jersey.y + 1.0f * s}, {base.x, jersey.y + 5.5f * s}, 2.6f * s, Palette::UI_GOLD);
            UIHelper::DrawComicStarburst({base.x, base.y - 12.5f * s}, 2.6f * s, 5.8f * s, 5, -18.0f,
                                         Palette::UI_GOLD, Palette::INK);
        }
    }

    void DrawAccessoryOverlay(Vector2 base, Vector2 head, Vector2 facing, float tailDir, float wag,
                              float sx, float s, float ink, AccessoryType acc, bool isRara) {
        if (acc == AccessoryType::None) return;

        Vector2 look{
            std::clamp(facing.x, -1.0f, 1.0f) * 3.0f * s,
            std::clamp(facing.y, -1.0f, 1.0f) * 1.8f * s
        };
        float spacing = 6.8f * s;
        Vector2 lEye{head.x - spacing + look.x, head.y - 0.6f * s + look.y};
        Vector2 rEye{head.x + spacing + look.x, head.y - 0.6f * s + look.y};

        if (acc == AccessoryType::RoundGlasses) {
            Color frameCol = isRara ? Palette::RARA_PRIMARY : Color{64, 72, 92, 255};
            DrawCircleV(lEye, 6.4f * s, ColorAlpha({146, 232, 255, 255}, 0.42f));
            DrawCircleV(rEye, 6.4f * s, ColorAlpha({146, 232, 255, 255}, 0.42f));
            DrawCircleLinesV(lEye, 6.8f * s, Palette::INK);
            DrawCircleLinesV(lEye, 6.0f * s, frameCol);
            DrawCircleLinesV(rEye, 6.8f * s, Palette::INK);
            DrawCircleLinesV(rEye, 6.0f * s, frameCol);
            DrawLineEx({lEye.x + 6.0f * s, lEye.y}, {rEye.x - 6.0f * s, rEye.y}, 2.2f * s, frameCol);
        } else if (acc == AccessoryType::StarShades) {
            // Cool rockstar star-shaped sunglasses (from Rara reference sheet!)
            UIHelper::DrawComicStarburst(lEye, 4.6f * s, 9.2f * s, 5, -18.0f, {38, 36, 48, 255}, Palette::UI_GOLD);
            UIHelper::DrawComicStarburst(rEye, 4.6f * s, 9.2f * s, 5, -18.0f, {38, 36, 48, 255}, Palette::UI_GOLD);
            DrawLineEx({lEye.x + 5.0f * s, lEye.y - 1.0f * s}, {rEye.x - 5.0f * s, rEye.y - 1.0f * s}, 2.4f * s, Palette::UI_GOLD);
        } else if (acc == AccessoryType::Scarf) {
            // Flowing cozy cartoon scarf around neck!
            Color scCol = isRara ? Color{242, 74, 128, 255} : Color{234, 64, 68, 255};
            Vector2 scTail{base.x + tailDir * 19.0f * s, base.y - 12.0f * s + wag * 0.6f};
            DrawLineEx({base.x + tailDir * 8.0f * s, base.y - 19.0f * s}, scTail, 8.2f * s, Palette::INK);
            DrawLineEx({base.x + tailDir * 8.0f * s, base.y - 19.0f * s}, scTail, 5.0f * s, scCol);
            Rectangle neck{base.x - 13.5f * s * sx, base.y - 22.5f * s, 27.0f * s * sx, 6.8f * s};
            DrawRectangleRounded(neck, 0.75f, 6, scCol);
            DrawRectangleRoundedLinesEx(neck, 0.75f, 6, ink * 0.8f, Palette::INK);
        }
    }

    void DrawHeadwearOverlay(Vector2 head, float s, float ink, HeadwearType hw, bool isRara) {
        if (hw == HeadwearType::Default) return;

        float topY = head.y - 14.0f * s;
        if (hw == HeadwearType::Hat) {
            if (isRara) {
                // Cute golden straw sunhat with red ribbon (from Rara reference sheet!)
                DrawInkEllipse(head.x, topY + 1.0f * s, 23.0f * s, 6.2f * s, {244, 198, 92, 255}, ink * 0.85f);
                DrawInkEllipse(head.x, topY - 4.5f * s, 13.5f * s, 8.2f * s, {252, 212, 108, 255}, ink * 0.85f);
                Rectangle rib{head.x - 13.0f * s, topY - 2.0f * s, 26.0f * s, 4.0f * s};
                DrawRectangleRounded(rib, 0.5f, 4, Palette::UI_RED);
                DrawRectangleRoundedLinesEx(rib, 0.5f, 4, 1.4f * s, Palette::INK);
            } else {
                // Adventurous brown cowboy hat (from Tupi reference sheet!)
                DrawInkEllipse(head.x, topY + 1.0f * s, 23.5f * s, 6.4f * s, {146, 86, 46, 255}, ink * 0.85f);
                DrawInkEllipse(head.x, topY - 5.2f * s, 13.5f * s, 8.8f * s, {168, 102, 56, 255}, ink * 0.85f);
                Rectangle band{head.x - 13.0f * s, topY - 2.2f * s, 26.0f * s, 4.2f * s};
                DrawRectangleRounded(band, 0.5f, 4, {92, 52, 28, 255});
                UIHelper::DrawComicStarburst({head.x, topY - 5.5f * s}, 2.2f * s, 4.8f * s, 5, -18.0f, Palette::UI_GOLD, Palette::INK);
            }
        } else if (hw == HeadwearType::Crown) {
            // Gleaming golden royal crown with ruby & sapphire gems!
            Vector2 pL{head.x - 12.0f * s, topY + 1.5f * s};
            Vector2 pR{head.x + 12.0f * s, topY + 1.5f * s};
            Vector2 t1{head.x - 13.0f * s, topY - 12.0f * s};
            Vector2 t2{head.x, topY - 16.0f * s};
            Vector2 t3{head.x + 13.0f * s, topY - 12.0f * s};
            DrawLineEx(pL, t1, ink * 2.0f, Palette::INK);
            DrawLineEx(t1, t2, ink * 1.8f, Palette::INK);
            DrawLineEx(t2, t3, ink * 1.8f, Palette::INK);
            DrawLineEx(t3, pR, ink * 2.0f, Palette::INK);
            DrawTriangle(t1, pL, {head.x, topY + 1.5f * s}, Palette::UI_GOLD);
            DrawTriangle(t2, {head.x - 7.0f * s, topY + 1.5f * s}, {head.x + 7.0f * s, topY + 1.5f * s}, Palette::UI_GOLD);
            DrawTriangle(t3, {head.x, topY + 1.5f * s}, pR, Palette::UI_GOLD);
            Rectangle baseBand{head.x - 12.5f * s, topY - 3.0f * s, 25.0f * s, 6.2f * s};
            DrawRectangleRounded(baseBand, 0.4f, 4, Palette::UI_GOLD);
            DrawRectangleRoundedLinesEx(baseBand, 0.4f, 4, ink * 0.75f, Palette::INK);
            DrawCircleV({head.x, topY}, 2.4f * s, Palette::UI_RED);
            DrawCircleV({head.x - 7.0f * s, topY}, 1.8f * s, Palette::TUPI_ACCENT);
            DrawCircleV({head.x + 7.0f * s, topY}, 1.8f * s, Palette::TUPI_ACCENT);
        } else if (hw == HeadwearType::PartyHat) {
            // Colorful striped birthday party cone hat with fluffy pom-pom!
            Vector2 tip{head.x, topY - 22.0f * s};
            Vector2 bL{head.x - 11.5f * s, topY + 1.5f * s};
            Vector2 bR{head.x + 11.5f * s, topY + 1.5f * s};
            DrawLineEx(tip, bL, ink * 2.0f, Palette::INK);
            DrawLineEx(tip, bR, ink * 2.0f, Palette::INK);
            DrawLineEx(bL, bR, ink * 2.0f, Palette::INK);
            DrawTriangle(tip, bL, bR, isRara ? Color{176, 92, 246, 255} : Color{56, 198, 186, 255});
            DrawLineEx({head.x - 6.0f * s, topY - 7.0f * s}, {head.x + 6.0f * s, topY - 7.0f * s}, 3.2f * s, Palette::UI_GOLD);
            DrawInkCircle(tip, 4.2f * s, Palette::UI_GOLD, ink * 0.7f);
        } else if (hw == HeadwearType::WizardHat) {
            // Purple magical wizard hat with gold belt!
            Color wiz = {112, 62, 184, 255};
            DrawInkEllipse(head.x, topY + 1.5f * s, 22.5f * s, 6.0f * s, wiz, ink * 0.85f);
            Vector2 tip{head.x + 7.0f * s, topY - 23.0f * s};
            Vector2 bL{head.x - 12.5f * s, topY + 0.5f * s};
            Vector2 bR{head.x + 12.5f * s, topY + 0.5f * s};
            DrawLineEx(tip, bL, ink * 2.0f, Palette::INK);
            DrawLineEx(tip, bR, ink * 2.0f, Palette::INK);
            DrawTriangle(tip, bL, bR, wiz);
            Rectangle belt{head.x - 12.5f * s, topY - 2.5f * s, 25.0f * s, 4.2f * s};
            DrawRectangleRounded(belt, 0.5f, 4, Palette::UI_GOLD);
            DrawRectangleRoundedLinesEx(belt, 0.5f, 4, 1.4f * s, Palette::INK);
        } else if (hw == HeadwearType::Bandana) {
            if (isRara) {
                // Colorful floral crown headband (from Rara reference sheet!)
                const Color flowerCols[5] = {Palette::UI_RED, Palette::UI_GOLD, WHITE, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
                for (int i = 0; i < 5; ++i) {
                    float fx = head.x - 12.0f * s + i * 6.0f * s;
                    float fy = topY + std::fabs(i - 2) * 1.6f * s;
                    DrawInkCircle({fx, fy}, 4.0f * s, flowerCols[i], ink * 0.65f);
                    DrawCircleV({fx, fy}, 1.4f * s, Palette::UI_GOLD);
                }
            } else {
                // Cool red adventurer bandana with trailing knot!
                Rectangle band{head.x - 16.5f * s, topY + 1.0f * s, 33.0f * s, 6.2f * s};
                DrawRectangleRounded(band, 0.55f, 6, Palette::UI_RED);
                DrawRectangleRoundedLinesEx(band, 0.55f, 6, ink * 0.8f, Palette::INK);
                DrawTriangle({head.x + 15.0f * s, topY + 3.5f * s},
                             {head.x + 23.0f * s, topY + 0.5f * s},
                             {head.x + 22.0f * s, topY + 8.5f * s}, Palette::UI_RED);
                DrawInkCircle({head.x + 15.5f * s, topY + 4.0f * s}, 3.0f * s, Palette::UI_RED, ink * 0.6f);
            }
        } else if (hw == HeadwearType::CowHorns) {
            // Trophy Unlockable (Adu Sapi): Cute spotted cow beanie + curved golden horns!
            DrawInkEllipse(head.x, topY - 1.5f * s, 16.5f * s, 7.5f * s, WHITE, ink * 0.85f);
            DrawCircleV({head.x - 5.5f * s, topY - 2.5f * s}, 3.6f * s, {48, 42, 46, 255});
            DrawCircleV({head.x + 6.5f * s, topY - 0.5f * s}, 3.0f * s, {48, 42, 46, 255});
            // Left & right golden rodeo horns
            DrawTriangle({head.x - 19.0f * s, topY - 14.0f * s},
                         {head.x - 16.0f * s, topY - 2.0f * s},
                         {head.x - 9.0f * s, topY - 5.0f * s}, Palette::INK);
            DrawTriangle({head.x - 17.5f * s, topY - 12.2f * s},
                         {head.x - 14.5f * s, topY - 3.0f * s},
                         {head.x - 10.2f * s, topY - 5.2f * s}, {252, 218, 128, 255});
            DrawTriangle({head.x + 19.0f * s, topY - 14.0f * s},
                         {head.x + 9.0f * s, topY - 5.0f * s},
                         {head.x + 16.0f * s, topY - 2.0f * s}, Palette::INK);
            DrawTriangle({head.x + 17.5f * s, topY - 12.2f * s},
                         {head.x + 10.2f * s, topY - 5.2f * s},
                         {head.x + 14.5f * s, topY - 3.0f * s}, {252, 218, 128, 255});
        } else if (hw == HeadwearType::KnightHelm) {
            // Trophy Unlockable (Benteng): Shining Fortress Knight Helmet with royal plume!
            Color plume = isRara ? Palette::RARA_PRIMARY : Palette::UI_RED;
            DrawInkEllipse(head.x, topY - 13.5f * s, 9.5f * s, 5.8f * s, plume, ink * 0.75f);
            DrawInkEllipse(head.x, topY - 3.0f * s, 17.5f * s, 10.5f * s, {192, 206, 224, 255}, ink * 0.85f);
            DrawEllipse(static_cast<int>(head.x - 4.0f * s), static_cast<int>(topY - 6.0f * s),
                        7.0f * s, 3.2f * s, ColorAlpha(WHITE, 0.55f));
            Rectangle visor{head.x - 17.0f * s, topY - 1.5f * s, 34.0f * s, 5.2f * s};
            DrawRectangleRounded(visor, 0.45f, 4, Palette::UI_GOLD);
            DrawRectangleRoundedLinesEx(visor, 0.45f, 4, 1.5f * s, Palette::INK);
        } else if (hw == HeadwearType::DetectiveHat) {
            // Trophy Unlockable (Labirin): Classic brown plaid detective cap!
            Color hatCol = {138, 96, 62, 255};
            DrawInkEllipse(head.x, topY + 1.0f * s, 22.5f * s, 5.2f * s, {98, 66, 40, 255}, ink * 0.8f);
            DrawInkEllipse(head.x, topY - 4.2f * s, 15.0f * s, 8.8f * s, hatCol, ink * 0.85f);
            DrawLineEx({head.x - 7.0f * s, topY - 11.5f * s}, {head.x - 7.0f * s, topY + 1.5f * s}, 1.5f * s, ColorAlpha(Palette::INK, 0.45f));
            DrawLineEx({head.x + 7.0f * s, topY - 11.5f * s}, {head.x + 7.0f * s, topY + 1.5f * s}, 1.5f * s, ColorAlpha(Palette::INK, 0.45f));
            DrawInkCircle({head.x, topY - 12.2f * s}, 3.2f * s, {78, 52, 32, 255}, ink * 0.6f);
        } else if (hw == HeadwearType::DojoHeadband) {
            // Trophy Unlockable (Duel 3D): Martial Arts Dojo Headband with red sun crest & twin ties!
            Rectangle band{head.x - 17.0f * s, topY + 0.5f * s, 34.0f * s, 7.0f * s};
            DrawRectangleRounded(band, 0.55f, 6, WHITE);
            DrawRectangleRoundedLinesEx(band, 0.55f, 6, ink * 0.85f, Palette::INK);
            DrawCircleV({head.x, topY + 4.0f * s}, 3.4f * s, Palette::UI_RED);
            // Twin fluttering headband tails on right
            DrawLineEx({head.x + 15.5f * s, topY + 3.5f * s}, {head.x + 25.0f * s, topY - 1.5f * s}, 5.4f * s, Palette::INK);
            DrawLineEx({head.x + 15.5f * s, topY + 3.5f * s}, {head.x + 25.0f * s, topY - 1.5f * s}, 3.0f * s, WHITE);
            DrawLineEx({head.x + 15.5f * s, topY + 4.5f * s}, {head.x + 24.0f * s, topY + 9.5f * s}, 5.4f * s, Palette::INK);
            DrawLineEx({head.x + 15.5f * s, topY + 4.5f * s}, {head.x + 24.0f * s, topY + 9.5f * s}, 3.0f * s, WHITE);
        }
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
            Color irisCol = isRara ? Color{138, 48, 86, 255} : Color{134, 68, 28, 255};
            auto drawChibiEye = [&](Vector2 c, bool left) {
                DrawInkEllipse(c.x, c.y, 4.7f * s, 5.4f * s, WHITE, 1.4f * s);
                Vector2 pupil{c.x + look.x * 0.22f, c.y + 0.4f * s + look.y * 0.18f};
                DrawEllipse(static_cast<int>(pupil.x), static_cast<int>(pupil.y), 3.7f * s, 4.2f * s, irisCol);
                DrawCircleV({pupil.x, pupil.y - 0.2f * s}, 2.4f * s, Palette::INK);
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

        float browLift = happy ? -2.0f * s : 0.0f;
        DrawLineEx({lEye.x - 3.0f * s, lEye.y - 6.8f * s + browLift},
                   {lEye.x + 2.2f * s, lEye.y - 7.3f * s + browLift}, 2.0f * s, Palette::INK);
        DrawLineEx({rEye.x - 2.2f * s, rEye.y - 7.3f * s + browLift},
                   {rEye.x + 3.0f * s, rEye.y - 6.8f * s + browLift}, 2.0f * s, Palette::INK);

        Color blush = isRara ? Color{255, 118, 160, 155} : Color{255, 146, 112, 145};
        DrawEllipse(static_cast<int>(lEye.x - 3.8f * s), static_cast<int>(lEye.y + 5.2f * s),
                    3.8f * s, 2.2f * s, blush);
        DrawEllipse(static_cast<int>(rEye.x + 3.8f * s), static_cast<int>(rEye.y + 5.2f * s),
                    3.8f * s, 2.2f * s, blush);

        Vector2 nose{headCenter.x + look.x * 0.8f, headCenter.y + 2.4f * s + look.y * 0.35f};
        DrawEllipse(static_cast<int>(nose.x), static_cast<int>(nose.y),
                    2.3f * s, 1.7f * s, isRara ? Palette::RARA_PRIMARY : Palette::INK);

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
        const auto& loadout = CustomizationStore::Get(PlayerId::Tupi);
        float s = state.scale;
        float ink = 2.3f * s;

        float hopStretch = std::clamp(state.hopHeight / 110.0f, 0.0f, 0.22f);
        float walkSquash = state.isMoving ? std::sin(state.walkPhase * 22.0f) * 0.055f : std::sin(state.walkPhase * 3.5f) * 0.02f;
        float sx = 1.0f - hopStretch * 0.45f + walkSquash;
        float sy = 1.0f + hopStretch - walkSquash;

        float bob = state.isMoving ? std::fabs(std::sin(state.walkPhase * 11.0f)) * 4.8f * s
                                   : std::sin(state.walkPhase * 3.2f) * 1.4f * s;
        float sway = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 2.6f * s : 0.0f;
        float yOff = state.hopHeight * s + bob;

        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    19.0f * s * shadowScale, 7.8f * s * shadowScale, ColorAlpha(Palette::INK, 0.28f));

        Vector2 base{pos.x + sway * 0.28f, pos.y - yOff};
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        float tailWag = std::sin(state.walkPhase * (state.isMoving ? 14.0f : 4.5f)) * 4.5f * s;

        if (loadout.outfit == OutfitType::HeroCape) {
            DrawHeroCapeBehind(base, tailDir, s, tailWag, false);
        }

        // Lush big fox tail
        Vector2 t1{base.x + tailDir * 12.0f * s, base.y - 8.5f * s};
        Vector2 t2{base.x + tailDir * 22.5f * s, base.y - 17.5f * s + tailWag * 0.7f};
        Vector2 t3{base.x + tailDir * 25.5f * s, base.y - 26.5f * s + tailWag};
        DrawCircleV(t1, 9.2f * s + ink, Palette::INK);
        DrawCircleV(t2, 11.8f * s + ink, Palette::INK);
        DrawCircleV(t3, 7.6f * s + ink, Palette::INK);
        DrawCircleV(t1, 9.2f * s, Palette::TUPI_PRIMARY);
        DrawCircleV(t2, 11.8f * s, Palette::TUPI_PRIMARY);
        DrawCircleV({t2.x, t2.y + 3.0f * s}, 8.0f * s, ColorAlpha(Palette::TUPI_DARK, 0.35f));
        DrawCircleV(t3, 7.6f * s, Palette::TUPI_SECONDARY);
        DrawCircleV({t2.x + tailDir * 2.5f * s, t2.y - 3.5f * s}, 7.0f * s, Palette::TUPI_SECONDARY);

        // Chubby stepping paws
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.2f * s : 0.0f;
        DrawInkEllipse(base.x - 6.8f * s, base.y - 2.6f * s + stride * 0.5f, 5.8f * s, 4.2f * s, {124, 58, 32, 255}, ink * 0.85f);
        DrawInkEllipse(base.x + 6.8f * s, base.y - 2.6f * s - stride * 0.5f, 5.8f * s, 4.2f * s, {124, 58, 32, 255}, ink * 0.85f);

        // Chubby torso + cream belly
        DrawInkEllipse(base.x, base.y - 12.2f * s, 13.8f * s * sx, 11.8f * s * sy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(base.x), static_cast<int>(base.y - 10.6f * s),
                    8.8f * s * sx, 8.2f * s * sy, Palette::TUPI_SECONDARY);

        if (loadout.outfit == OutfitType::Default) {
            Color strapCol = {138, 82, 46, 255};
            DrawLineEx({base.x - 8.5f * s * sx, base.y - 21.0f * s}, {base.x - 9.8f * s * sx, base.y - 8.5f * s}, 3.6f * s, Palette::INK);
            DrawLineEx({base.x + 8.5f * s * sx, base.y - 21.0f * s}, {base.x + 9.8f * s * sx, base.y - 8.5f * s}, 3.6f * s, Palette::INK);
            DrawLineEx({base.x - 8.5f * s * sx, base.y - 21.0f * s}, {base.x - 9.8f * s * sx, base.y - 8.5f * s}, 2.0f * s, strapCol);
            DrawLineEx({base.x + 8.5f * s * sx, base.y - 21.0f * s}, {base.x + 9.8f * s * sx, base.y - 8.5f * s}, 2.0f * s, strapCol);
        } else {
            DrawOutfitOverlay(base, sx, sy, s, ink, loadout.outfit, false);
        }

        // Expressive arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 23.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.2f * s)
                           : (base.y - 12.0f * s);
        DrawInkCircle({base.x - 14.5f * s * sx, armY}, 4.5f * s, Palette::TUPI_PRIMARY, ink * 0.85f);
        DrawInkCircle({base.x + 14.5f * s * sx, armY}, 4.5f * s, Palette::TUPI_PRIMARY, ink * 0.85f);

        // Chibi fox head
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};
        float headRx = 17.5f * s * sx;
        float headRy = 15.2f * s * sy;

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

        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::TUPI_PRIMARY, ink);
        DrawEllipse(static_cast<int>(head.x - 4.0f * s), static_cast<int>(head.y - 8.0f * s),
                    7.0f * s, 3.5f * s, ColorAlpha(WHITE, 0.28f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 5.8f * s),
                    13.2f * s * sx, 7.6f * s * sy, Palette::TUPI_SECONDARY);
        DrawEllipse(static_cast<int>(head.x - 7.5f * s * sx), static_cast<int>(head.y + 4.5f * s),
                    6.8f * s, 4.8f * s, Palette::TUPI_SECONDARY);
        DrawEllipse(static_cast<int>(head.x + 7.5f * s * sx), static_cast<int>(head.y + 4.5f * s),
                    6.8f * s, 4.8f * s, Palette::TUPI_SECONDARY);

        if (loadout.headwear == HeadwearType::Default) {
            Vector2 tuftTip{head.x, head.y - 20.5f * s};
            DrawLineEx(tuftTip, {head.x - 4.2f * s, head.y - 13.8f * s}, ink * 1.4f, Palette::INK);
            DrawLineEx(tuftTip, {head.x + 4.2f * s, head.y - 13.8f * s}, ink * 1.4f, Palette::INK);
            DrawTriangle(tuftTip, {head.x - 4.2f * s, head.y - 13.8f * s},
                         {head.x + 4.2f * s, head.y - 13.8f * s}, Palette::TUPI_PRIMARY);
        }

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, false);
        DrawAccessoryOverlay(base, head, state.facing, tailDir, tailWag, sx, s, ink, loadout.accessory, false);
        DrawHeadwearOverlay(head, s, ink, loadout.headwear, false);

        if (state.showNameTag) {
            float tagY = (loadout.headwear == HeadwearType::Default) ? (head.y - 41.0f * s) : (head.y - 52.0f * s);
            Rectangle tag{head.x - 25.0f * s, tagY, 50.0f * s, 17.0f * s};
            UIHelper::DrawGlossyRect(tag, Palette::TUPI_PRIMARY, Palette::TUPI_DARK, Palette::TUPI_SECONDARY, 0.65f, 1.5f);
            UIHelper::DrawCenteredOutlinedText("TUPI", static_cast<int>(head.x), static_cast<int>(tag.y + 3.0f * s),
                                               std::max(10, static_cast<int>(11.0f * s)), WHITE, Palette::INK, 1);
        }
    }

    void DrawRaraBody(Vector2 pos, const CharacterVisualState& state) {
        const auto& loadout = CustomizationStore::Get(PlayerId::Rara);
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

        float shadowScale = std::clamp(1.0f - state.hopHeight / 95.0f, 0.45f, 1.0f);
        DrawEllipse(static_cast<int>(pos.x), static_cast<int>(pos.y + 3.0f * s),
                    19.0f * s * shadowScale, 7.8f * s * shadowScale, ColorAlpha(Palette::INK, 0.28f));

        Vector2 base{pos.x + sway * 0.28f, pos.y - yOff};
        float tailDir = (state.facing.x >= 0.0f) ? -1.0f : 1.0f;
        float tailWag = std::sin(state.walkPhase * (state.isMoving ? 14.0f : 4.5f)) * 3.5f * s;

        if (loadout.outfit == OutfitType::HeroCape) {
            DrawHeroCapeBehind(base, tailDir, s, tailWag, true);
        }

        // Fluffy bunny pom-pom tail
        DrawInkCircle({base.x + tailDir * 13.5f * s, base.y - 8.5f * s}, 6.6f * s, Palette::RARA_SECONDARY, ink * 0.88f);

        // Cute pastel bunny feet
        float stride = state.isMoving ? std::sin(state.walkPhase * 11.0f) * 5.2f * s : 0.0f;
        DrawInkEllipse(base.x - 6.8f * s, base.y - 2.6f * s + stride * 0.5f, 5.6f * s, 4.0f * s, Palette::RARA_FUR, ink * 0.85f);
        DrawInkEllipse(base.x + 6.8f * s, base.y - 2.6f * s - stride * 0.5f, 5.6f * s, 4.0f * s, Palette::RARA_FUR, ink * 0.85f);

        if (loadout.outfit == OutfitType::Default) {
            // Default flared pleated pink dress with scalloped white lace hem + mint collar bow
            Vector2 dTop{base.x, base.y - 24.5f * s * sy};
            Vector2 dL{base.x - 17.5f * s * sx, base.y - 4.0f * s};
            Vector2 dR{base.x + 17.5f * s * sx, base.y - 4.0f * s};
            DrawLineEx(dTop, dL, ink * 2.1f, Palette::INK);
            DrawLineEx(dTop, dR, ink * 2.1f, Palette::INK);
            DrawLineEx(dL, dR, ink * 2.1f, Palette::INK);
            DrawTriangle(dTop, dL, dR, Palette::RARA_PRIMARY);
            DrawInkEllipse(base.x, base.y - 13.5f * s, 12.0f * s * sx, 9.8f * s * sy, Palette::RARA_PRIMARY, ink * 0.6f);
            DrawLineEx({base.x - 5.0f * s, base.y - 14.0f * s}, {base.x - 8.5f * s * sx, base.y - 5.5f * s}, 1.6f * s, ColorAlpha(Palette::RARA_DARK, 0.45f));
            DrawLineEx({base.x + 5.0f * s, base.y - 14.0f * s}, {base.x + 8.5f * s * sx, base.y - 5.5f * s}, 1.6f * s, ColorAlpha(Palette::RARA_DARK, 0.45f));
            DrawCircleV({base.x - 10.5f * s * sx, base.y - 4.2f * s}, 3.2f * s, WHITE);
            DrawCircleV({base.x - 3.5f * s * sx, base.y - 3.8f * s}, 3.2f * s, WHITE);
            DrawCircleV({base.x + 3.5f * s * sx, base.y - 3.8f * s}, 3.2f * s, WHITE);
            DrawCircleV({base.x + 10.5f * s * sx, base.y - 4.2f * s}, 3.2f * s, WHITE);
            Vector2 collar{base.x, base.y - 18.8f * s};
            DrawInkCircle({collar.x - 4.0f * s, collar.y}, 3.2f * s, Palette::RARA_ACCENT, ink * 0.65f);
            DrawInkCircle({collar.x + 4.0f * s, collar.y}, 3.2f * s, Palette::RARA_ACCENT, ink * 0.65f);
            DrawInkCircle(collar, 2.3f * s, WHITE, ink * 0.6f);
        } else {
            DrawInkEllipse(base.x, base.y - 12.2f * s, 13.5f * s * sx, 11.4f * s * sy, Palette::RARA_FUR, ink);
            DrawOutfitOverlay(base, sx, sy, s, ink, loadout.outfit, true);
        }

        // Expressive pastel pink bunny arms
        bool happy = state.emoteTimer > 0.0f;
        float armY = happy ? (base.y - 23.0f * s - std::sin(state.emoteTimer * 18.0f) * 3.2f * s)
                           : (base.y - 12.2f * s);
        DrawInkCircle({base.x - 14.5f * s * sx, armY}, 4.5f * s, Palette::RARA_FUR, ink * 0.85f);
        DrawInkCircle({base.x + 14.5f * s * sx, armY}, 4.5f * s, Palette::RARA_FUR, ink * 0.85f);

        // Chibi pastel-pink bunny head
        Vector2 head{base.x + sway * 0.25f, base.y - 31.0f * s};
        float headRx = 16.8f * s * sx;
        float headRy = 15.2f * s * sy;

        float earBob = std::sin(state.walkPhase * (state.isMoving ? 11.0f : 3.5f)) * 2.6f * s;
        DrawInkEllipse(head.x - 7.5f * s, head.y - 23.5f * s + earBob * 0.45f, 5.6f * s, 15.0f * s, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x - 7.5f * s), static_cast<int>(head.y - 23.5f * s + earBob * 0.45f),
                    2.8f * s, 10.2f * s, Palette::RARA_SECONDARY);
        DrawInkEllipse(head.x + 8.2f * s, head.y - 23.0f * s - earBob * 0.45f, 5.6f * s, 14.8f * s, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x + 8.2f * s), static_cast<int>(head.y - 22.5f * s - earBob * 0.45f),
                    2.8f * s, 10.0f * s, Palette::RARA_SECONDARY);

        DrawInkEllipse(head.x, head.y, headRx, headRy, Palette::RARA_FUR, ink);
        DrawEllipse(static_cast<int>(head.x - 4.5f * s), static_cast<int>(head.y - 8.2f * s),
                    6.8f * s, 3.2f * s, ColorAlpha(WHITE, 0.48f));
        DrawEllipse(static_cast<int>(head.x), static_cast<int>(head.y + 4.5f * s),
                    11.2f * s * sx, 6.8f * s * sy, ColorAlpha(Palette::RARA_SECONDARY, 0.75f));

        if (loadout.headwear == HeadwearType::Default) {
            Vector2 bow{head.x + 9.2f * s, head.y - 13.8f * s};
            DrawInkCircle({bow.x - 5.6f * s, bow.y - 0.8f * s}, 4.9f * s, Palette::RARA_ACCENT, ink * 0.8f);
            DrawInkCircle({bow.x + 5.6f * s, bow.y + 0.8f * s}, 4.9f * s, Palette::RARA_ACCENT, ink * 0.8f);
            DrawCircleV({bow.x - 6.5f * s, bow.y - 2.2f * s}, 1.6f * s, ColorAlpha(WHITE, 0.6f));
            DrawCircleV({bow.x + 4.8f * s, bow.y - 0.6f * s}, 1.6f * s, ColorAlpha(WHITE, 0.6f));
            DrawInkCircle(bow, 3.4f * s, ColorBrightness(Palette::RARA_ACCENT, 0.25f), ink * 0.75f);
        }

        DrawCartoonEyesAndFace(head, state.facing, s, state.walkPhase, happy, state.isDowned, true);
        DrawAccessoryOverlay(base, head, state.facing, tailDir, tailWag, sx, s, ink, loadout.accessory, true);
        DrawHeadwearOverlay(head, s, ink, loadout.headwear, true);

        if (state.showNameTag) {
            float tagY = (loadout.headwear == HeadwearType::Default) ? (head.y - 47.0f * s) : (head.y - 54.0f * s);
            Rectangle tag{head.x - 25.0f * s, tagY, 50.0f * s, 17.0f * s};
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
    const auto& loadout = CustomizationStore::Get(id);
    bool isTupi = (id == PlayerId::Tupi);
    float s = radius / 16.0f;

    if (isTupi) {
        DrawTriangle({center.x - 13 * s, center.y - 18 * s}, {center.x - 14 * s, center.y - 3 * s}, {center.x - 3 * s, center.y - 10 * s}, Palette::INK);
        DrawTriangle({center.x + 13 * s, center.y - 18 * s}, {center.x + 3 * s, center.y - 10 * s}, {center.x + 14 * s, center.y - 3 * s}, Palette::INK);
        DrawTriangle({center.x - 11.5f * s, center.y - 15 * s}, {center.x - 12 * s, center.y - 5 * s}, {center.x - 4.5f * s, center.y - 10 * s}, Palette::TUPI_PRIMARY);
        DrawTriangle({center.x + 11.5f * s, center.y - 15 * s}, {center.x + 4.5f * s, center.y - 10 * s}, {center.x + 12 * s, center.y - 5 * s}, Palette::TUPI_PRIMARY);
        DrawInkCircle(center, radius, Palette::TUPI_PRIMARY, 2.2f);
        DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 4.5f * s), 10.5f * s, 6.0f * s, Palette::TUPI_SECONDARY);
    } else {
        DrawInkEllipse(center.x - 5.5f * s, center.y - 15.5f * s, 4.2f * s, 10.0f * s, Palette::RARA_FUR, 2.0f);
        DrawInkEllipse(center.x + 6.0f * s, center.y - 15.5f * s, 4.2f * s, 10.0f * s, Palette::RARA_FUR, 2.0f);
        DrawInkCircle(center, radius, Palette::RARA_FUR, 2.2f);
        if (loadout.headwear == HeadwearType::Default) {
            DrawInkCircle({center.x + 6.5f * s, center.y - 9.5f * s}, 3.6f * s, Palette::RARA_ACCENT, 1.5f);
        }
    }

    DrawCircleV({center.x - 5.0f * s, center.y - 1.0f * s}, 2.8f * s, Palette::INK);
    DrawCircleV({center.x + 5.0f * s, center.y - 1.0f * s}, 2.8f * s, Palette::INK);
    DrawCircleV({center.x - 5.8f * s, center.y - 2.0f * s}, 1.0f * s, WHITE);
    DrawCircleV({center.x + 4.2f * s, center.y - 2.0f * s}, 1.0f * s, WHITE);
    DrawEllipse(static_cast<int>(center.x), static_cast<int>(center.y + 2.5f * s), 2.0f * s, 1.4f * s,
                isTupi ? Palette::INK : Palette::RARA_PRIMARY);

    // Show chosen headwear & glasses on mini HUD portrait too!
    if (loadout.accessory == AccessoryType::RoundGlasses || loadout.accessory == AccessoryType::StarShades) {
        DrawAccessoryOverlay(center, center, {0.0f, 0.0f}, -1.0f, 0.0f, 1.0f, s * 0.85f, 1.6f * s, loadout.accessory, !isTupi);
    }
    if (loadout.headwear != HeadwearType::Default) {
        DrawHeadwearOverlay(center, s * 0.85f, 1.6f * s, loadout.headwear, !isTupi);
    }
}

void EmitTrailParticle(ParticleSystem& particles, PlayerId id, Vector2 pos, float time) {
    const TrailType trail = CustomizationStore::Get(id).trail;
    if (trail == TrailType::None) return;

    Particle p;
    p.pos = {pos.x + static_cast<float>(GetRandomValue(-8, 8)),
             pos.y - 6.0f + static_cast<float>(GetRandomValue(-4, 4))};
    p.vel = {static_cast<float>(GetRandomValue(-26, 26)),
             static_cast<float>(GetRandomValue(-44, -14))};
    p.drag = 0.96f;
    p.maxLife = 0.52f;
    p.life = p.maxLife;
    p.size = 6.0f;
    p.endSize = 1.0f;

    switch (trail) {
        case TrailType::GoldenStars:
            p.color = Palette::UI_GOLD;
            p.shape = ParticleShape::Star;
            p.size = 7.2f;
            break;

        case TrailType::PinkHearts:
            p.color = (GetRandomValue(0, 1) == 0) ? Color{255, 118, 178, 255} : Color{255, 176, 212, 255};
            p.shape = ParticleShape::Circle;
            p.size = 6.2f;
            break;

        case TrailType::Rainbow: {
            static const Color RAINBOW[6] = {
                {248, 86, 86, 255}, {252, 162, 54, 255}, {252, 224, 68, 255},
                {88, 216, 118, 255}, {76, 186, 252, 255}, {188, 114, 252, 255}
            };
            int idx = static_cast<int>(time * 8.0f) % 6;
            if (idx < 0) idx += 6;
            p.color = RAINBOW[idx];
            p.shape = ParticleShape::Star;
            p.size = 6.8f;
            break;
        }

        case TrailType::Elemental:
            if (id == PlayerId::Tupi) {
                // Api Rubah: fiery orange-gold embers
                p.color = (GetRandomValue(0, 1) == 0) ? Color{255, 122, 36, 255} : Color{255, 206, 62, 255};
                p.shape = ParticleShape::Square;
                p.size = 6.4f;
                p.vel.y = static_cast<float>(GetRandomValue(-62, -26));
            } else {
                // Kilau Mint: crisp sparkling mint-cyan stars
                p.color = (GetRandomValue(0, 1) == 0) ? Color{86, 236, 198, 255} : Color{168, 252, 232, 255};
                p.shape = ParticleShape::Star;
                p.size = 6.8f;
            }
            break;

        default:
            return;
    }

    particles.Spawn(p);
}

} // namespace CharacterRenderer

} // namespace trp
