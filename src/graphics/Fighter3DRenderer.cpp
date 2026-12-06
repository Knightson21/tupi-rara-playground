#include "graphics/Fighter3DRenderer.hpp"

#include "core/Customization.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <algorithm>
#include <cmath>

namespace trp {

namespace Fighter3DRenderer {

namespace {

constexpr float WORLD_SCALE = 0.022f;

// Embedded GLSL 330 Stylized Tekken Sunset 3D Shader (Directional Key + Cool Fill + Golden Rim Light + Specular)
constexpr const char* TEKKEN_VS_330 = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;

out vec3 fragPos;
out vec3 fragNormal;
out vec4 fragColor;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPos = worldPos.xyz;
    fragNormal = normalize(vec3(matNormal * vec4(vertexNormal, 0.0)));
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* TEKKEN_FS_330 = R"(
#version 330
in vec3 fragPos;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;
uniform vec3 viewPos;

out vec4 finalColor;

void main() {
    vec3 N = normalize(fragNormal);
    vec3 V = normalize(viewPos - fragPos);
    vec4 baseCol = colDiffuse * fragColor;

    // Warm golden sunset key light from upper front-left
    vec3 L1 = normalize(vec3(0.45, 0.78, 0.56));
    float ndl1 = max(dot(N, L1), 0.0);
    // Stylized soft cel-wrap diffuse so shadows stay vibrant & readable!
    float diff1 = smoothstep(0.02, 0.85, ndl1 * 0.85 + 0.15);

    // Cool twilight sky fill light from opposite side
    vec3 L2 = normalize(vec3(-0.62, 0.30, -0.58));
    float diff2 = max(dot(N, L2), 0.0) * 0.28;

    // Crisp Blinn-Phong specular sheen (makes gloves, gold trim & eyes pop in 3D!)
    vec3 H = normalize(L1 + V);
    float spec = pow(max(dot(N, H), 0.0), 28.0) * 0.28;

    // Iconic Tekken warm golden sunset rim lighting around silhouettes!
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0) * 0.34;

    vec3 ambient = vec3(0.36, 0.33, 0.42);
    vec3 keyCol  = vec3(1.04, 0.95, 0.84) * (diff1 * 0.78);
    vec3 fillCol = vec3(0.56, 0.68, 0.96) * diff2;
    vec3 rimCol  = vec3(1.00, 0.76, 0.42) * rim;
    vec3 specCol = vec3(1.00, 0.96, 0.88) * spec;

    vec3 lit = baseCol.rgb * (ambient + keyCol + fillCol) + rimCol + specCol;
    finalColor = vec4(clamp(lit, 0.0, 1.0), baseCol.a);
}
)";

struct Lit3DAssets {
    bool initialized = false;
    bool hasShader = false;
    Shader shader{};
    int viewPosLoc = -1;
    Mesh sphereMesh{};
    Mesh cubeMesh{};
    Mesh cylMesh{};
    Mesh coneMesh{};
    Material mat{};
};

Lit3DAssets gAssets{};
Matrix gModelStack[12]{};
int gStackTop = 0;

void EnsureInit() {
    if (gAssets.initialized) return;
    gAssets.sphereMesh = GenMeshSphere(1.0f, 18, 16);
    gAssets.cubeMesh   = GenMeshCube(1.0f, 1.0f, 1.0f);
    gAssets.cylMesh    = GenMeshCylinder(1.0f, 1.0f, 16);
    gAssets.coneMesh   = GenMeshCone(1.0f, 1.0f, 14);
    gAssets.mat        = LoadMaterialDefault();

    gAssets.shader = LoadShaderFromMemory(TEKKEN_VS_330, TEKKEN_FS_330);
    if (gAssets.shader.id != 0 && gAssets.shader.id != rlGetShaderIdDefault()) {
        gAssets.viewPosLoc = GetShaderLocation(gAssets.shader, "viewPos");
        gAssets.mat.shader = gAssets.shader;
        gAssets.hasShader = true;
    }

    gModelStack[0] = MatrixIdentity();
    gStackTop = 0;
    gAssets.initialized = true;
}

inline Matrix CurrentMat() {
    return gModelStack[gStackTop];
}

void PushMat() {
    if (gStackTop + 1 < 12) {
        gModelStack[gStackTop + 1] = gModelStack[gStackTop];
        gStackTop++;
    }
}

void PopMat() {
    if (gStackTop > 0) {
        gStackTop--;
    }
}

void ApplyLocal(Matrix local) {
    // Column-vector convention: world = CurrentMat * local (raymath MatrixMultiply(left, right) = left * right)
    gModelStack[gStackTop] = MatrixMultiply(local, gModelStack[gStackTop]);
}

void LocalTranslate(float x, float y, float z) {
    ApplyLocal(MatrixTranslate(x, y, z));
}

void LocalRotateX(float deg) {
    ApplyLocal(MatrixRotateX(deg * DEG2RAD));
}

void LocalRotateY(float deg) {
    ApplyLocal(MatrixRotateY(deg * DEG2RAD));
}

void LocalRotateZ(float deg) {
    ApplyLocal(MatrixRotateZ(deg * DEG2RAD));
}

void LocalScale(float sx, float sy, float sz) {
    ApplyLocal(MatrixScale(sx, sy, sz));
}

void DrawLitMesh(const Mesh& mesh, Matrix localTransform, Color color) {
    gAssets.mat.maps[MATERIAL_MAP_DIFFUSE].color = color;
    Matrix world = MatrixMultiply(localTransform, CurrentMat());
    DrawMesh(mesh, gAssets.mat, world);
}

void DrawLitBox(Vector3 pos, Vector3 size, Color color) {
    Matrix m = MatrixMultiply(MatrixScale(size.x, size.y, size.z), MatrixTranslate(pos.x, pos.y, pos.z));
    DrawLitMesh(gAssets.cubeMesh, m, color);
}

void DrawLitSphere(Vector3 pos, float rx, float ry, float rz, Color color) {
    Matrix m = MatrixMultiply(MatrixScale(rx, ry, rz), MatrixTranslate(pos.x, pos.y, pos.z));
    DrawLitMesh(gAssets.sphereMesh, m, color);
}

void DrawLitSphereUniform(Vector3 pos, float r, Color color) {
    DrawLitSphere(pos, r, r, r, color);
}

// Draws a lit vertical cylinder centered horizontally at (pos.x, pos.z), spanning [pos.y, pos.y + height]
void DrawLitCylVertical(Vector3 bottomCenter, float radius, float height, Color color) {
    Matrix m = MatrixMultiply(MatrixScale(radius, height, radius), MatrixTranslate(bottomCenter.x, bottomCenter.y, bottomCenter.z));
    DrawLitMesh(gAssets.cylMesh, m, color);
}

// Draws a lit tapered cone or cylinder aligned cleanly from point A to point B in local coordinates!
void DrawLitSegment(Vector3 a, Vector3 b, float radius, Color color, bool isCone = false) {
    Vector3 d = Vector3Subtract(b, a);
    float len = Vector3Length(d);
    if (len < 0.0001f) return;

    Vector3 dir = Vector3Scale(d, 1.0f / len);
    Vector3 up{0.0f, 1.0f, 0.0f};
    Matrix rot = MatrixIdentity();
    float dot = Vector3DotProduct(up, dir);
    if (dot < -0.9999f) {
        rot = MatrixRotateX(PI);
    } else if (dot < 0.9999f) {
        Vector3 axis = Vector3Normalize(Vector3CrossProduct(up, dir));
        float angle = std::acos(std::clamp(dot, -1.0f, 1.0f));
        rot = MatrixRotate(axis, angle);
    }

    Matrix m = MatrixScale(radius, len, radius);
    m = MatrixMultiply(m, rot);
    m = MatrixMultiply(m, MatrixTranslate(a.x, a.y, a.z));
    DrawLitMesh(isCone ? gAssets.coneMesh : gAssets.cylMesh, m, color);
}

void DrawLimbLit(Vector3 a, Vector3 b, float radius, Color mainCol, Color jointCol) {
    DrawLitSegment(a, b, radius, mainCol, false);
    DrawLitSphereUniform(a, radius * 1.05f, jointCol);
    DrawLitSphereUniform(b, radius * 0.96f, mainCol);
}

Color ShadeColor(Color c, float factor) {
    return {
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.r * factor), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.g * factor), 0, 255)),
        static_cast<unsigned char>(std::clamp(static_cast<int>(c.b * factor), 0, 255)),
        c.a
    };
}

void DrawHangingLantern3D(Vector3 anchor, float time, float seed) {
    float sway = std::sin(time * 2.2f + seed) * 0.14f;
    Vector3 body{anchor.x + sway, anchor.y - 0.74f, anchor.z};
    DrawLitSegment(anchor, {body.x, body.y + 0.36f, body.z}, 0.03f, {48, 36, 36, 255});
    DrawLitCylVertical({body.x, body.y + 0.28f, body.z}, 0.19f, 0.10f, {52, 34, 34, 255});
    DrawLitSphere(body, 0.34f, 0.38f, 0.34f, {236, 62, 68, 255});
    DrawLitCylVertical({body.x, body.y - 0.38f, body.z}, 0.17f, 0.10f, {52, 34, 34, 255});
    DrawSphereEx(body, 0.50f, 10, 8, ColorAlpha({255, 206, 108, 255}, 0.18f));
}

void Draw3DHeadwear(HeadwearType hw, bool isRara, float headTopY) {
    if (hw == HeadwearType::Default) return;

    if (hw == HeadwearType::Crown) {
        DrawLitCylVertical({0.0f, headTopY - 0.04f, 0.0f}, 0.27f, 0.20f, Palette::UI_GOLD);
        for (int i = 0; i < 5; ++i) {
            float a = i * (2.0f * PI / 5.0f);
            Vector3 base{std::cos(a) * 0.23f, headTopY + 0.12f, std::sin(a) * 0.23f};
            Vector3 tip{std::cos(a) * 0.25f, headTopY + 0.34f, std::sin(a) * 0.25f};
            DrawLitSegment(base, tip, 0.075f, Palette::UI_GOLD, true);
            DrawLitSphereUniform(tip, 0.048f, (i % 2 == 0) ? Palette::UI_RED : Palette::TUPI_ACCENT);
        }
    } else if (hw == HeadwearType::Hat) {
        Color brimCol = isRara ? Color{246, 204, 102, 255} : Color{152, 92, 48, 255};
        Color bandCol = isRara ? Palette::UI_RED : Color{86, 48, 26, 255};
        DrawLitCylVertical({0.0f, headTopY - 0.02f, 0.0f}, 0.56f, 0.06f, brimCol);
        DrawLitCylVertical({0.0f, headTopY + 0.03f, 0.0f}, 0.30f, 0.26f, ShadeColor(brimCol, 1.06f));
        DrawLitCylVertical({0.0f, headTopY + 0.04f, 0.0f}, 0.315f, 0.08f, bandCol);
    } else if (hw == HeadwearType::PartyHat) {
        Color coneCol = isRara ? Color{176, 92, 246, 255} : Color{56, 198, 186, 255};
        DrawLitSegment({0.0f, headTopY - 0.02f, 0.0f}, {0.0f, headTopY + 0.50f, 0.0f}, 0.26f, coneCol, true);
        DrawLitSphereUniform({0.0f, headTopY + 0.52f, 0.0f}, 0.095f, Palette::UI_GOLD);
    } else if (hw == HeadwearType::WizardHat) {
        Color wiz{116, 64, 192, 255};
        DrawLitCylVertical({0.0f, headTopY - 0.02f, 0.0f}, 0.54f, 0.06f, wiz);
        DrawLitSegment({0.0f, headTopY + 0.04f, 0.0f}, {0.10f, headTopY + 0.56f, -0.05f}, 0.29f, wiz, true);
        DrawLitCylVertical({0.0f, headTopY + 0.05f, 0.0f}, 0.30f, 0.08f, Palette::UI_GOLD);
    } else if (hw == HeadwearType::Bandana) {
        if (isRara) {
            const Color cols[5] = {Palette::UI_RED, Palette::UI_GOLD, WHITE, Palette::RARA_PRIMARY, Palette::TUPI_ACCENT};
            for (int i = 0; i < 5; ++i) {
                float a = -0.9f + i * 0.45f;
                DrawLitSphereUniform({std::sin(a) * 0.35f, headTopY - 0.02f, std::cos(a) * 0.35f}, 0.09f, cols[i]);
            }
        } else {
            DrawLitCylVertical({0.0f, headTopY - 0.14f, 0.0f}, 0.44f, 0.12f, Palette::UI_RED);
            DrawLitSegment({0.0f, headTopY - 0.08f, -0.42f}, {-0.15f, headTopY - 0.22f, -0.66f}, 0.055f, Palette::UI_RED, true);
            DrawLitSegment({0.0f, headTopY - 0.08f, -0.42f}, {0.13f, headTopY - 0.26f, -0.64f}, 0.055f, Palette::UI_RED, true);
        }
    }
}

} // namespace

void Init() {
    EnsureInit();
}

void Shutdown() {
    if (!gAssets.initialized) return;
    UnloadMesh(gAssets.sphereMesh);
    UnloadMesh(gAssets.cubeMesh);
    UnloadMesh(gAssets.cylMesh);
    UnloadMesh(gAssets.coneMesh);
    if (gAssets.hasShader) {
        UnloadShader(gAssets.shader);
    }
    gAssets = Lit3DAssets{};
}

void BeginLit3DFrame(const Camera3D& cam) {
    EnsureInit();
    gModelStack[0] = MatrixIdentity();
    gStackTop = 0;
    if (gAssets.hasShader && gAssets.viewPosLoc >= 0) {
        float vp[3] = {cam.position.x, cam.position.y, cam.position.z};
        SetShaderValue(gAssets.shader, gAssets.viewPosLoc, vp, SHADER_UNIFORM_VEC3);
    }
}

Vector3 SimPosToWorld3D(float simX, float simY, float simZ) {
    float wx = (simX - 640.0f) * WORLD_SCALE;
    float wy = (duel::FLOOR_Y - simY) * WORLD_SCALE;
    return {wx, wy, simZ};
}

Vector2 World3DToVirtual2D(Vector3 worldPos, const Camera3D& cam, int viewW, int viewH) {
    Vector2 screenPt = GetWorldToScreenEx(worldPos, cam, viewW, viewH);
    return {
        screenPt.x * (static_cast<float>(SCREEN_WIDTH) / static_cast<float>(std::max(1, viewW))),
        screenPt.y * (static_cast<float>(SCREEN_HEIGHT) / static_cast<float>(std::max(1, viewH)))
    };
}

void DrawTekken3DStage(const std::vector<Rectangle>& platforms, float time) {
    EnsureInit();

    // 1. Lower sunset temple stone courtyard & descending grand temple steps!
    DrawLitBox({0.0f, -2.05f, -3.0f}, {66.0f, 0.5f, 38.0f}, {86, 94, 112, 255});
    // Tiled stone courtyard slabs below stage front edge
    for (int i = -6; i <= 6; ++i) {
        Color slabCol = (i % 2 == 0) ? Color{102, 110, 128, 255} : Color{88, 96, 114, 255};
        DrawLitBox({i * 3.8f, -1.78f, 7.6f}, {3.6f, 0.08f, 4.2f}, slabCol);
    }

    // Distant lush sunset mountain valley hills flanking the temple courtyard
    DrawLitSphere({-18.5f, -2.2f, -19.0f}, 9.5f, 7.8f, 8.5f, {68, 128, 82, 255});
    DrawLitSphere({+18.5f, -2.0f, -20.0f}, 10.2f, 8.2f, 8.8f, {64, 122, 80, 255});
    DrawLitSphere({0.0f, -3.2f, -25.0f}, 13.5f, 9.5f, 9.5f, {84, 98, 122, 255});

    // 2. Main Elevated Tekken Martial Arts Tournament Stage (top surface at y = 0.0f!)
    constexpr float stageW = 26.8f;
    constexpr float stageD = 10.8f;

    // Tiered stone temple steps descending from stage front & sides
    DrawLitBox({0.0f, -1.45f, 0.4f}, {stageW + 3.2f, 0.65f, stageD + 3.0f}, {108, 114, 130, 255});
    DrawLitBox({0.0f, -0.85f, 0.1f}, {stageW + 1.6f, 0.68f, stageD + 1.5f}, {126, 132, 148, 255});
    // Warm lacquered timber stage apron trim
    DrawLitBox({0.0f, -0.22f, 0.0f}, {stageW + 0.55f, 0.40f, stageD + 0.55f}, {148, 88, 46, 255});

    // Polished warm dojo hardwood tournament deck
    DrawLitBox({0.0f, -0.05f, 0.0f}, {stageW, 0.10f, stageD}, {204, 148, 92, 255});

    // Alternating polished wood plank strips for strong 3D Tekken perspective lines!
    for (int i = -6; i <= 6; ++i) {
        float px = i * 2.0f;
        Color stripCol = (i % 2 == 0) ? Color{224, 170, 110, 255} : Color{196, 140, 86, 255};
        DrawLitBox({px, -0.008f, 0.0f}, {1.92f, 0.02f, stageD - 0.6f}, stripCol);
    }

    // Crimson & gold Tekken ring perimeter border lines inlaid on deck
    DrawLitBox({0.0f, 0.005f, -stageD * 0.44f}, {stageW - 0.8f, 0.016f, 0.24f}, {214, 54, 64, 255});
    DrawLitBox({0.0f, 0.005f, +stageD * 0.44f}, {stageW - 0.8f, 0.016f, 0.24f}, {214, 54, 64, 255});
    DrawLitBox({-stageW * 0.48f, 0.005f, 0.0f}, {0.24f, 0.016f, stageD - 0.8f}, {214, 54, 64, 255});
    DrawLitBox({+stageW * 0.48f, 0.005f, 0.0f}, {0.24f, 0.016f, stageD - 0.8f}, {214, 54, 64, 255});

    // Grand central Tekken golden-crimson tournament emblem inlaid into hardwood deck
    DrawLitCylVertical({0.0f, 0.004f, 0.0f}, 3.16f, 0.014f, {178, 52, 62, 255});
    DrawLitCylVertical({0.0f, 0.009f, 0.0f}, 2.74f, 0.014f, Palette::UI_GOLD);
    DrawLitCylVertical({0.0f, 0.014f, 0.0f}, 2.42f, 0.014f, {224, 176, 118, 255});
    DrawLitCylVertical({0.0f, 0.018f, 0.0f}, 0.86f, 0.014f, {218, 64, 72, 255});
    DrawLitBox({-5.8f, 0.010f, 0.0f}, {4.8f, 0.014f, 0.14f}, Palette::TUPI_PRIMARY);
    DrawLitBox({+5.8f, 0.010f, 0.0f}, {4.8f, 0.014f, 0.14f}, Palette::RARA_PRIMARY);

    // 3. Four Grand Red-and-Gold Dojo Corner Pillars + Glowing Hanging Paper Lanterns
    const float pxArr[2] = {-13.1f, 13.1f};
    const float pzArr[2] = {-5.1f, 4.9f};
    int lIdx = 0;
    for (float px : pxArr) {
        for (float pz : pzArr) {
            bool isFront = (pz > 0.0f);
            float h = isFront ? 2.4f : 6.4f;
            DrawLitBox({px, 0.25f, pz}, {1.08f, 0.50f, 1.08f}, {132, 140, 156, 255});
            DrawLitCylVertical({px, 0.50f, pz}, 0.34f, h - 0.50f, {192, 48, 56, 255});
            DrawLitCylVertical({px, 0.65f, pz}, 0.39f, 0.18f, Palette::UI_GOLD);
            DrawLitCylVertical({px, h - 0.36f, pz}, 0.39f, 0.18f, Palette::UI_GOLD);
            DrawLitBox({px, h + 0.12f, pz}, {0.98f, 0.24f, 0.98f}, {62, 42, 48, 255});

            if (!isFront) {
                float armDir = (px < 0.0f) ? 1.0f : -1.0f;
                DrawLitBox({px + armDir * 0.65f, h - 0.65f, pz}, {1.25f, 0.14f, 0.14f}, {82, 48, 38, 255});
                DrawHangingLantern3D({px + armDir * 1.15f, h - 0.70f, pz}, time, lIdx * 1.7f);
            } else {
                // Front corner glowing stone dojo torch fire bowl
                DrawLitSphereUniform({px, h + 0.40f, pz}, 0.26f, {255, 224, 118, 255});
                DrawSphereEx({px, h + 0.40f, pz}, 0.46f, 8, 8, ColorAlpha({255, 198, 92, 255}, 0.20f));
            }
            ++lIdx;
        }
    }

    // Back lacquered wooden dojo balustrade connecting rear pillars
    DrawLitBox({0.0f, 0.88f, -5.12f}, {25.4f, 0.18f, 0.20f}, {172, 46, 54, 255});
    DrawLitBox({0.0f, 0.42f, -5.12f}, {25.4f, 0.14f, 0.14f}, {132, 74, 44, 255});
    for (int i = -5; i <= 5; ++i) {
        if (i == 0) continue;
        DrawLitBox({i * 2.2f, 0.56f, -5.12f}, {0.20f, 1.12f, 0.20f}, {118, 66, 38, 255});
    }

    // 4. Majestic Background 3D Crimson Torii Gate framing the glowing sunset!
    constexpr float toriiZ = -11.2f;
    DrawLitSegment({-4.8f, -1.6f, toriiZ}, {-4.3f, 6.4f, toriiZ}, 0.42f, {208, 48, 54, 255});
    DrawLitSegment({+4.8f, -1.6f, toriiZ}, {+4.3f, 6.4f, toriiZ}, 0.42f, {208, 48, 54, 255});
    DrawLitBox({0.0f, 4.95f, toriiZ}, {11.6f, 0.42f, 0.44f}, {200, 44, 50, 255});
    DrawLitBox({0.0f, 6.25f, toriiZ}, {13.2f, 0.46f, 0.66f}, {218, 52, 56, 255});
    DrawLitBox({0.0f, 6.62f, toriiZ}, {14.2f, 0.28f, 0.90f}, {52, 46, 66, 255});
    DrawLitBox({0.0f, 5.60f, toriiZ + 0.12f}, {1.06f, 1.06f, 0.28f}, {42, 34, 48, 255});
    DrawLitBox({0.0f, 5.60f, toriiZ + 0.18f}, {0.78f, 0.78f, 0.22f}, Palette::UI_GOLD);

    // Lush blooming 3D cherry blossom trees framing the Torii vista!
    auto drawSakura3D = [&](Vector3 base, float s) {
        DrawLitSegment(base, {base.x, base.y + 3.4f * s, base.z}, 0.34f * s, {96, 58, 42, 255});
        Vector3 top{base.x, base.y + 4.1f * s, base.z};
        DrawLitSphere(top, 2.0f * s, 1.75f * s, 1.85f * s, {252, 152, 192, 255});
        DrawLitSphere({top.x - 1.35f * s, top.y - 0.35f * s, top.z + 0.35f * s}, 1.45f * s, 1.25f * s, 1.35f * s, {255, 184, 214, 255});
        DrawLitSphere({top.x + 1.35f * s, top.y - 0.25f * s, top.z - 0.20f * s}, 1.50f * s, 1.30f * s, 1.40f * s, {244, 134, 178, 255});
    };
    drawSakura3D({-10.2f, -1.6f, -10.4f}, 1.18f);
    drawSakura3D({+10.2f, -1.6f, -10.4f}, 1.18f);

    // 5. Floating 3D Dojo Platforms matching DuelLogic::GetPlatforms() exactly!
    for (const auto& plat : platforms) {
        float cx = plat.x + plat.width * 0.5f;
        Vector3 topCenter = SimPosToWorld3D(cx, plat.y, 0.0f);
        float w3d = plat.width * WORLD_SCALE;
        float h3d = std::max(0.32f, plat.height * WORLD_SCALE);
        float d3d = 2.35f;

        // Projected soft shadow on stage deck below platform
        DrawCube({topCenter.x, 0.015f, 0.0f}, w3d * 0.92f, 0.01f, d3d * 0.86f, ColorAlpha(Palette::INK, 0.22f));

        Vector3 bodyPos{topCenter.x, topCenter.y - h3d * 0.5f, 0.0f};
        DrawLitBox(bodyPos, {w3d, h3d, d3d}, {162, 98, 50, 255});
        DrawLitBox({topCenter.x, topCenter.y - 0.03f, 0.0f}, {w3d + 0.06f, 0.09f, d3d + 0.06f}, {104, 194, 78, 255});
        DrawLitBox({topCenter.x - w3d * 0.48f, bodyPos.y, 0.0f}, {0.22f, h3d + 0.04f, d3d + 0.08f}, Palette::UI_GOLD);
        DrawLitBox({topCenter.x + w3d * 0.48f, bodyPos.y, 0.0f}, {0.22f, h3d + 0.04f, d3d + 0.08f}, Palette::UI_GOLD);
    }
}

void Draw3DFighter(const duel::FighterState& f, bool isRoundWinner, float time) {
    EnsureInit();
    const bool isRara = (f.id == PlayerId::Rara);
    const auto& loadout = CustomizationStore::Get(f.id);

    float simCenterX = f.rect.x + f.rect.width * 0.5f;
    float simBottomY = f.rect.y + f.rect.height;
    Vector3 footWorld = SimPosToWorld3D(simCenterX, simBottomY, 0.0f);

    // Ground contact shadow projected directly onto main stage floor
    float shadowScale = std::clamp(1.0f - footWorld.y * 0.14f, 0.35f, 1.0f);
    DrawCylinder({footWorld.x, 0.022f, footWorld.z}, 0.82f * shadowScale, 0.82f * shadowScale, 0.01f, 18,
                 ColorAlpha(Palette::INK, 0.36f * shadowScale));

    bool downed = (f.hp <= 0.0f);
    bool attacking = (f.attackTimer > 0.0f);
    bool dashing = (f.dashTimer > 0.0f);
    bool hitstun = (f.hitstunTimer > 0.0f);
    bool celebrating = isRoundWinner && !downed;

    float atkDuration = (f.comboStep == 3) ? 0.24f : 0.17f;
    float atkProgress = attacking ? std::clamp(1.0f - (f.attackTimer / atkDuration), 0.0f, 1.0f) : 0.0f;
    float atkSnap = std::sin(atkProgress * PI);

    // Classic Tekken 3/4 oblique martial arts stance facing opponent!
    float baseYaw = (f.facing >= 0.0f) ? 90.0f : -90.0f;
    float stanceYaw = baseYaw + ((f.facing >= 0.0f) ? -24.0f : +24.0f);

    if (attacking && f.comboStep == 2) {
        stanceYaw += f.facing * atkProgress * 360.0f;
    }

    float bounce = 0.0f;
    if (celebrating) {
        bounce = std::fabs(std::sin(time * 7.5f)) * 0.34f;
    } else if (f.onGround && !downed) {
        bounce = f.isMoving ? std::fabs(std::sin(f.walkPhase * 12.0f)) * 0.14f
                            : std::sin(time * 5.2f + (isRara ? 1.5f : 0.0f)) * 0.055f;
    }

    bool flash = (f.hitFlashTimer > 0.04f && static_cast<int>(time * 36.0f) % 2 == 0);
    Color furMain  = flash ? WHITE : (isRara ? Palette::RARA_FUR : Palette::TUPI_PRIMARY);
    Color furShade = flash ? Color{235, 235, 245, 255} : ShadeColor(furMain, 0.82f);
    Color bellyCol = flash ? WHITE : (isRara ? Palette::RARA_SECONDARY : Palette::TUPI_SECONDARY);
    Color outfitCol = flash ? WHITE : (isRara ? Palette::RARA_PRIMARY : Palette::TUPI_ACCENT);
    Color gloveCol = flash ? WHITE : (isRara ? Palette::RARA_PRIMARY : Palette::TUPI_PRIMARY);
    Color bootCol  = flash ? WHITE : (isRara ? Palette::RARA_DARK : Color{118, 56, 30, 255});

    PushMat();
    LocalTranslate(footWorld.x, footWorld.y + bounce, footWorld.z);
    LocalRotateY(stanceYaw);
    LocalScale(1.16f, 1.16f, 1.16f); // Bold, commanding Tekken 3D fighter presence!

    if (downed) {
        LocalTranslate(0.0f, 0.32f, 0.0f);
        LocalRotateX(-84.0f);
    } else if (dashing) {
        LocalTranslate(0.0f, 0.88f, 0.0f);
        LocalRotateX(72.0f);
        LocalRotateY(time * 720.0f);
        LocalTranslate(0.0f, -0.88f, 0.0f);
    } else if (hitstun) {
        LocalRotateX(-24.0f);
    } else if (f.blocking) {
        LocalTranslate(0.0f, -0.14f, 0.0f);
        LocalRotateX(10.0f);
    } else if (attacking && f.comboStep == 3) {
        LocalTranslate(0.0f, atkSnap * 0.42f, atkSnap * 0.25f);
        LocalRotateX(-14.0f * atkSnap);
    } else if (f.isMoving && f.onGround) {
        LocalRotateX(12.0f);
    }

    // ---- 1. ARTICULATED LEGS & MARTIAL ARTS BOOTS ----
    float stride = (f.isMoving && f.onGround && !downed) ? std::sin(f.walkPhase * 12.0f) * 0.28f : 0.0f;
    Vector3 lHip{-0.20f, 0.62f, -0.05f};
    Vector3 rHip{+0.20f, 0.62f, +0.05f};
    Vector3 lFoot{-0.22f, 0.14f, -0.14f - stride};
    Vector3 rFoot{+0.22f, 0.14f, +0.18f + stride};

    if (attacking && f.comboStep == 2) {
        rFoot = {+0.26f, 0.88f, +0.98f * atkSnap + 0.15f};
    } else if (!f.onGround && !downed) {
        lFoot.y += 0.16f;
        rFoot.y += 0.24f;
        rFoot.z += 0.14f;
    }

    DrawLimbLit(lHip, lFoot, 0.13f, furShade, furMain);
    DrawLimbLit(rHip, rFoot, 0.13f, furMain, furMain);
    DrawLitSphere({lFoot.x, lFoot.y - 0.04f, lFoot.z + 0.08f}, 0.15f, 0.12f, 0.19f, bootCol);
    DrawLitSphere({rFoot.x, rFoot.y - 0.04f, rFoot.z + 0.08f}, 0.15f, 0.12f, 0.19f, bootCol);

    // ---- 2. SCULPTED 3D TORSO, OUTFIT & TAIL ----
    if (isRara) {
        // Flared 3D pink martial arts dress + white scalloped hem + mint sash!
        DrawLitSegment({0.0f, 0.48f, 0.0f}, {0.0f, 1.14f, 0.0f}, 0.44f, outfitCol, true);
        DrawLitSphere({0.0f, 0.86f, 0.0f}, 0.34f, 0.30f, 0.32f, outfitCol);
        DrawLitCylVertical({0.0f, 0.46f, 0.0f}, 0.45f, 0.08f, WHITE);
        DrawLitCylVertical({0.0f, 0.94f, 0.0f}, 0.31f, 0.11f, Palette::RARA_ACCENT);
        DrawLitSphereUniform({0.0f, 0.66f, -0.44f}, 0.18f, Palette::RARA_SECONDARY);
    } else {
        // Athletic 3D fox torso + cream chest + martial arts belt & gold buckle!
        DrawLitSphere({0.0f, 0.86f, 0.0f}, 0.39f, 0.36f, 0.36f, furMain);
        DrawLitSphere({0.0f, 0.84f, 0.16f}, 0.27f, 0.28f, 0.24f, bellyCol);
        DrawLitCylVertical({0.0f, 0.66f, 0.0f}, 0.395f, 0.12f, {64, 40, 34, 255});
        DrawLitBox({0.0f, 0.72f, 0.38f}, {0.18f, 0.12f, 0.08f}, Palette::UI_GOLD);
        // Multi-segment waving 3D fox tail
        float tailWag = std::sin(time * (f.isMoving ? 14.0f : 5.5f)) * 0.18f;
        Vector3 t1{0.0f, 0.68f, -0.34f};
        Vector3 t2{tailWag * 0.8f, 0.90f, -0.70f};
        Vector3 t3{tailWag * 1.4f, 1.20f, -0.94f};
        DrawLitSegment(t1, t2, 0.18f, furMain, false);
        DrawLitSphereUniform(t2, 0.23f, furMain);
        DrawLitSegment(t2, t3, 0.20f, bellyCol, true);
    }

    if (loadout.outfit == OutfitType::HeroCape) {
        Color capeCol = isRara ? Color{236, 68, 128, 255} : Color{226, 48, 56, 255};
        float capeFlap = std::sin(time * 8.0f) * 0.10f;
        DrawLitBox({0.0f, 0.84f, -0.40f + capeFlap}, {0.64f, 0.68f, 0.06f}, capeCol);
    }

    // ---- 3. ARTICULATED FIGHTING ARMS & GLOSSY BOXING GLOVES ----
    Vector3 lShoulder{-0.35f, 1.04f, 0.02f};
    Vector3 rShoulder{+0.35f, 1.04f, 0.02f};

    float guardBob = std::sin(time * 6.5f) * 0.05f;
    Vector3 lHand{-0.30f, 1.06f + guardBob, 0.45f};
    Vector3 rHand{+0.30f, 1.00f - guardBob, 0.37f};

    if (celebrating) {
        lHand = {-0.46f, 1.56f + std::sin(time * 12.0f) * 0.10f, 0.12f};
        rHand = {+0.46f, 1.56f - std::sin(time * 12.0f) * 0.10f, 0.12f};
    } else if (f.blocking) {
        lHand = {-0.10f, 1.18f, 0.48f};
        rHand = {+0.10f, 1.14f, 0.44f};
    } else if (attacking) {
        if (f.comboStep == 1) {
            lHand = {-0.14f, 1.10f, 0.44f + 0.96f * atkSnap};
            rHand = {+0.34f, 0.96f, 0.14f};
        } else if (f.comboStep == 2) {
            lHand = {-0.46f, 1.02f, 0.16f};
            rHand = {+0.46f, 1.02f, -0.10f};
        } else {
            rHand = {+0.14f, 1.10f + 0.92f * atkSnap, 0.48f + 0.45f * atkSnap};
            lHand = {-0.38f, 0.88f, 0.08f};
        }
    }

    DrawLimbLit(lShoulder, lHand, 0.105f, furShade, furMain);
    DrawLimbLit(rShoulder, rHand, 0.105f, furMain, furMain);
    // White martial-arts wrist wraps + glossy 3D fighting gloves!
    DrawLitSphereUniform(Vector3Lerp(lShoulder, lHand, 0.78f), 0.125f, WHITE);
    DrawLitSphereUniform(Vector3Lerp(rShoulder, rHand, 0.78f), 0.125f, WHITE);
    DrawLitSphereUniform(lHand, 0.175f, gloveCol);
    DrawLitSphereUniform(rHand, 0.175f, gloveCol);

    // ---- 4. SCULPTED 3D CHIBI HEAD, EARS, FACE & CUSTOM HEADWEAR ----
    Vector3 headPos{0.0f, 1.50f, 0.04f};
    DrawLitSphere(headPos, 0.43f, 0.40f, 0.41f, furMain);
    DrawLitSphere({0.0f, headPos.y - 0.08f, headPos.z + 0.28f}, 0.28f, 0.20f, 0.22f, bellyCol);
    DrawLitSphereUniform({0.0f, headPos.y - 0.03f, headPos.z + 0.48f}, 0.068f, isRara ? Palette::RARA_PRIMARY : Palette::INK);

    Color eyeIris = isRara ? Color{138, 48, 86, 255} : Color{134, 68, 28, 255};
    for (float sx : {-1.0f, +1.0f}) {
        Vector3 eyePos{sx * 0.16f, headPos.y + 0.04f, headPos.z + 0.35f};
        DrawLitSphere(eyePos, 0.095f, 0.108f, 0.085f, WHITE);
        DrawLitSphereUniform({eyePos.x, eyePos.y, eyePos.z + 0.052f}, 0.066f, eyeIris);
        DrawLitSphereUniform({eyePos.x, eyePos.y, eyePos.z + 0.072f}, 0.045f, Palette::INK);
        DrawLitSphereUniform({eyePos.x - 0.025f, eyePos.y + 0.03f, eyePos.z + 0.095f}, 0.024f, WHITE);
        DrawLitBox({eyePos.x, eyePos.y + 0.12f, eyePos.z + 0.04f}, {0.15f, 0.034f, 0.045f}, Palette::INK);
    }

    if (isRara) {
        float earBob = std::sin(time * 5.0f) * 0.06f;
        for (float sx : {-1.0f, +1.0f}) {
            Vector3 eBase{sx * 0.18f, headPos.y + 0.32f, headPos.z - 0.02f};
            Vector3 eTip{sx * 0.24f, headPos.y + 0.92f + (sx < 0 ? earBob : -earBob), headPos.z - 0.08f};
            DrawLitSegment(eBase, eTip, 0.115f, furMain, false);
            DrawLitSphereUniform(eTip, 0.10f, furMain);
            DrawLitSegment({eBase.x, eBase.y + 0.06f, eBase.z + 0.06f},
                           {eTip.x, eTip.y - 0.08f, eTip.z + 0.06f}, 0.06f, bellyCol, false);
        }
        if (loadout.headwear == HeadwearType::Default) {
            Vector3 bow{0.20f, headPos.y + 0.34f, headPos.z + 0.14f};
            DrawLitSphereUniform({bow.x - 0.09f, bow.y, bow.z}, 0.088f, Palette::RARA_ACCENT);
            DrawLitSphereUniform({bow.x + 0.09f, bow.y, bow.z}, 0.088f, Palette::RARA_ACCENT);
            DrawLitSphereUniform(bow, 0.058f, WHITE);
        }
    } else {
        for (float sx : {-1.0f, +1.0f}) {
            Vector3 eBase{sx * 0.24f, headPos.y + 0.26f, headPos.z};
            Vector3 eTip{sx * 0.36f, headPos.y + 0.72f, headPos.z + 0.02f};
            DrawLitSegment(eBase, eTip, 0.165f, furMain, true);
            DrawLitSegment({eBase.x, eBase.y + 0.02f, eBase.z + 0.06f},
                           {eTip.x, eTip.y - 0.10f, eTip.z + 0.05f}, 0.092f, bellyCol, true);
        }
    }

    Draw3DHeadwear(loadout.headwear, isRara, headPos.y + 0.40f);

    // ---- 5. 3D COMBAT VFX (TRANSLUCENT GLOW ARCS, GUARD DOME, BLAZING DASH) ----
    if (attacking) {
        Color arcCol = (f.comboStep == 3) ? Palette::UI_GOLD : gloveCol;
        if (f.comboStep == 1) {
            DrawLitSegment({lHand.x, lHand.y, lHand.z + 0.32f}, {lHand.x, lHand.y, lHand.z - 0.35f},
                           0.34f * atkSnap, ColorAlpha(arcCol, 0.55f), true);
        } else if (f.comboStep == 2) {
            DrawLitCylVertical({0.0f, 0.84f, 0.0f}, 1.22f, 0.07f, ColorAlpha(arcCol, 0.48f));
        } else if (f.comboStep == 3) {
            DrawLitCylVertical({rHand.x, rHand.y - 0.22f, rHand.z}, 0.54f, 0.36f, ColorAlpha(Palette::UI_GOLD, 0.56f));
            DrawLitSphereUniform(rHand, 0.34f, ColorAlpha(Palette::UI_GOLD, 0.40f));
        }
    }

    if (dashing) {
        DrawLitCylVertical({0.0f, 0.84f, 0.0f}, 0.88f, 0.14f, ColorAlpha(Palette::UI_GOLD, 0.58f));
        DrawLitSphereUniform({0.0f, 0.90f, 0.15f}, 0.72f, ColorAlpha(Palette::TUPI_PRIMARY, 0.38f));
    }

    if (f.blocking) {
        DrawLitSphereUniform({0.0f, 1.05f, 0.22f}, 0.94f, ColorAlpha({84, 212, 255, 255}, 0.26f));
    }

    if (downed) {
        for (int s = 0; s < 3; ++s) {
            float a = time * 4.5f + s * (2.0f * PI / 3.0f);
            DrawLitSphereUniform({std::cos(a) * 0.48f, headPos.y + 0.52f, headPos.z + std::sin(a) * 0.48f},
                                 0.095f, Palette::UI_GOLD);
        }
    }

    PopMat();
}

void Draw3DProjectile(const duel::SpecialProjectile& proj, float time) {
    EnsureInit();
    Vector3 p = SimPosToWorld3D(proj.pos.x, proj.pos.y, 0.0f);
    DrawCylinder({p.x, 0.025f, p.z}, 0.55f, 0.55f, 0.01f, 12, ColorAlpha(Palette::RARA_PRIMARY, 0.28f));

    PushMat();
    LocalTranslate(p.x, p.y, p.z);
    LocalRotateZ(time * 420.0f);
    DrawLitSphereUniform({0.0f, 0.0f, 0.0f}, 0.36f, WHITE);
    DrawLitSphereUniform({0.0f, 0.0f, 0.0f}, 0.52f, ColorAlpha(Palette::RARA_PRIMARY, 0.62f));
    for (int i = 0; i < 6; ++i) {
        float a = i * (2.0f * PI / 6.0f);
        DrawLitSegment({0.0f, 0.0f, 0.0f}, {std::cos(a) * 0.80f, std::sin(a) * 0.80f, 0.0f},
                       0.14f, Palette::RARA_ACCENT, true);
    }
    PopMat();
}

void Draw3DPowerup(const duel::ArenaPowerup& pu, float time) {
    EnsureInit();
    Vector3 p = SimPosToWorld3D(pu.pos.x, pu.pos.y, 0.0f);
    float bob = std::sin(time * 4.5f + pu.pos.x * 0.05f) * 0.22f;
    Color mainCol = (pu.kind == duel::PowerupKind::Heal) ? Palette::UI_GREEN : Palette::UI_GOLD;

    DrawCylinder({p.x, p.y * 0.5f, p.z}, 0.26f, 0.42f, std::max(0.2f, p.y), 10, ColorAlpha(mainCol, 0.12f));

    PushMat();
    LocalTranslate(p.x, p.y + bob, p.z);
    LocalRotateY(time * 110.0f);
    LocalRotateX(28.0f);
    DrawLitBox({0.0f, 0.0f, 0.0f}, {0.48f, 0.48f, 0.48f}, mainCol);
    PopMat();
}

void Draw3DSparksAndPetals(const std::vector<Spark3D>& sparks, float time) {
    for (const auto& sp : sparks) {
        float t = 1.0f - std::clamp(sp.life / sp.maxLife, 0.0f, 1.0f);
        float alpha = 1.0f - t;
        if (sp.isRing) {
            float rad = sp.startRadius + (sp.endRadius - sp.startRadius) * t;
            DrawSphereWires(sp.pos, rad, 8, 12, ColorAlpha(sp.color, alpha * 0.85f));
        } else {
            float sz = sp.size * (1.0f - t * 0.65f);
            DrawSphereEx(sp.pos, sz, 6, 6, ColorAlpha(sp.color, alpha));
        }
    }

    for (int i = 0; i < 20; ++i) {
        float fi = static_cast<float>(i);
        float px = std::fmod(fi * 3.7f + time * (1.4f + (i % 3) * 0.45f), 28.0f) - 14.0f;
        float py = 6.5f - std::fmod(fi * 1.9f + time * (0.75f + (i % 4) * 0.18f), 6.2f);
        float pz = -4.5f + std::sin(time * 1.1f + fi) * 4.2f;
        DrawCube({px, py, pz}, 0.14f, 0.04f, 0.10f, ColorAlpha({255, 198, 224, 255}, 0.78f));
    }
}

} // namespace Fighter3DRenderer

} // namespace trp
