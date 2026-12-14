#include "games/duel/DuelHumanMesh.hpp"

#include "rlgl.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace trp::duel {

namespace {

Vector3 Add3(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vector3 Sub3(Vector3 a, Vector3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vector3 Scale3(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }
float Dot3(Vector3 a, Vector3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3 Cross3(Vector3 a, Vector3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float Len3(Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
Vector3 Norm3(Vector3 v, Vector3 fallback) {
    float l = Len3(v);
    if (l < 0.0001f) return fallback;
    return {v.x / l, v.y / l, v.z / l};
}
float Clamp01(float x) { return std::clamp(x, 0.0f, 1.0f); }
float Smoothstep(float e0, float e1, float x) {
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
float Lerp(float a, float b, float t) { return a + (b - a) * t; }

Color ShadeAO(float ao, float warmShift = 0.0f) {
    float r = std::clamp(ao + warmShift * 0.06f, 0.35f, 1.0f);
    float g = std::clamp(ao - warmShift * 0.02f, 0.35f, 1.0f);
    float b = std::clamp(ao - warmShift * 0.05f, 0.35f, 1.0f);
    return Color{
        static_cast<unsigned char>(r * 255.0f),
        static_cast<unsigned char>(g * 255.0f),
        static_cast<unsigned char>(b * 255.0f),
        255
    };
}

// Compute exact smooth outward vertex normals from triangle indices
void RecomputeSmoothNormals(SkinnedSubMesh& sub) {
    std::vector<Vector3> accum(sub.vertices.size(), {0.0f, 0.0f, 0.0f});
    for (size_t i = 0; i + 2 < sub.indices.size(); i += 3) {
        unsigned short i0 = sub.indices[i];
        unsigned short i1 = sub.indices[i + 1];
        unsigned short i2 = sub.indices[i + 2];
        Vector3 e1 = Sub3(sub.vertices[i1].restPos, sub.vertices[i0].restPos);
        Vector3 e2 = Sub3(sub.vertices[i2].restPos, sub.vertices[i0].restPos);
        Vector3 fn = Cross3(e1, e2);
        accum[i0] = Add3(accum[i0], fn);
        accum[i1] = Add3(accum[i1], fn);
        accum[i2] = Add3(accum[i2], fn);
    }
    for (size_t i = 0; i < sub.vertices.size(); ++i) {
        sub.vertices[i].restNorm = Norm3(accum[i], {0.0f, 1.0f, 0.0f});
    }
}

void AssignWeights(SkinnedVertex& v, BoneId b0, float w0,
                   BoneId b1 = BoneId::Pelvis, float w1 = 0.0f,
                   BoneId b2 = BoneId::Pelvis, float w2 = 0.0f) {
    float sum = w0 + w1 + w2;
    if (sum < 0.0001f) {
        w0 = 1.0f; w1 = 0.0f; w2 = 0.0f; sum = 1.0f;
    }
    v.boneIdx[0] = static_cast<unsigned char>(b0);
    v.boneIdx[1] = static_cast<unsigned char>(b1);
    v.boneIdx[2] = static_cast<unsigned char>(b2);
    v.boneWeight[0] = w0 / sum;
    v.boneWeight[1] = w1 / sum;
    v.boneWeight[2] = w2 / sum;
}

// Add a sculpted ellipsoid/capsule part attached to a single bone (for eyes, ears, knuckles, buckles, etc.)
void AppendSculptedSphere(SkinnedSubMesh& sub, Vector3 center, Vector3 radii,
                          int segU, int segV, BoneId bone, float aoBase = 0.96f,
                          float yawRad = 0.0f, float pitchRad = 0.0f) {
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());
    float cy = std::cos(yawRad), sy = std::sin(yawRad);
    float cp = std::cos(pitchRad), sp = std::sin(pitchRad);

    for (int iv = 0; iv <= segV; ++iv) {
        float v = static_cast<float>(iv) / static_cast<float>(segV);
        float phi = (v - 0.5f) * PI; // -PI/2 to +PI/2 (bottom to top)
        float cPhi = std::cos(phi), sPhi = std::sin(phi);
        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float lx = std::cos(theta) * cPhi * radii.x;
            float ly = sPhi * radii.y;
            float lz = std::sin(theta) * cPhi * radii.z;

            // Pitch around Z then yaw around Y
            float px = lx * cp - ly * sp;
            float py = lx * sp + ly * cp;
            float pz = lz;
            float rx = px * cy - pz * sy;
            float rz = px * sy + pz * cy;

            SkinnedVertex vert{};
            vert.restPos = {center.x + rx, center.y + py, center.z + rz};
            vert.uv = {u, v};
            float ao = std::clamp(aoBase * (0.86f + 0.14f * (sPhi * 0.5f + 0.5f)), 0.45f, 1.0f);
            vert.aoColor = ShadeAO(ao);
            AssignWeights(vert, bone, 1.0f);
            sub.vertices.push_back(vert);
        }
    }
    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            // Bottom-to-top, CCW outward
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// Add a sculpted beveled box/plate attached to a bone (belt buckles, wrist guards, armor bezels)
void AppendSculptedBevelBox(SkinnedSubMesh& sub, Vector3 center, Vector3 halfExt,
                            BoneId bone, float aoBase = 0.94f) {
    // 12x10 superellipsoid (p=3.2) creates realistic chamfered solid armor/buckle edges!
    const int segU = 14;
    const int segV = 10;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());
    auto spow = [](float val, float e) {
        return (val < 0.0f ? -1.0f : 1.0f) * std::pow(std::fabs(val), e);
    };
    for (int iv = 0; iv <= segV; ++iv) {
        float v = static_cast<float>(iv) / static_cast<float>(segV);
        float phi = (v - 0.5f) * PI;
        float cPhi = std::cos(phi), sPhi = std::sin(phi);
        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float nx = spow(cPhi, 0.42f) * spow(std::cos(theta), 0.42f);
            float ny = spow(sPhi, 0.42f);
            float nz = spow(cPhi, 0.42f) * spow(std::sin(theta), 0.42f);

            SkinnedVertex vert{};
            vert.restPos = {center.x + nx * halfExt.x, center.y + ny * halfExt.y, center.z + nz * halfExt.z};
            vert.uv = {u, v};
            vert.aoColor = ShadeAO(aoBase);
            AssignWeights(vert, bone, 1.0f);
            sub.vertices.push_back(vert);
        }
    }
    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// Add a smooth tapered 3D sculpted hair lock / ribbon along a curve of control points!
void AppendHairLock(SkinnedSubMesh& sub, const std::vector<Vector3>& pts,
                    float baseWidth, float baseThick, BoneId bone, float swayMax = 0.0f) {
    if (pts.size() < 2) return;
    const int ringSegs = 6; // Sculpted lens/diamond lock cross-section with crisp spine ridge!
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());

    for (size_t k = 0; k < pts.size(); ++k) {
        float t = static_cast<float>(k) / static_cast<float>(pts.size() - 1);
        Vector3 tangent{};
        if (k == 0) tangent = Norm3(Sub3(pts[1], pts[0]), {0.0f, -1.0f, 0.0f});
        else if (k + 1 == pts.size()) tangent = Norm3(Sub3(pts[k], pts[k - 1]), {0.0f, -1.0f, 0.0f});
        else tangent = Norm3(Sub3(pts[k + 1], pts[k - 1]), {0.0f, -1.0f, 0.0f});

        // Outward hint away from head center so ribbon sits flush along scalp
        Vector3 outHint = Norm3({pts[k].x, pts[k].y - 1.62f, pts[k].z}, {1.0f, 0.0f, 0.0f});
        Vector3 side = Norm3(Cross3(tangent, outHint), {0.0f, 0.0f, 1.0f});
        Vector3 outN = Norm3(Cross3(side, tangent), outHint);

        // Taper smoothly from voluminous root to sharp anime-realistic sculpted tip!
        float taper = std::sin(std::clamp(t * 0.85f + 0.15f, 0.0f, 1.0f) * PI * 0.5f);
        float tipTaper = 1.0f - std::pow(t, 1.75f) * 0.94f;
        float w = baseWidth * taper * tipTaper;
        float th = baseThick * tipTaper;

        // Baked dark root AO, glossy bright mid-strand highlight
        float ao = Lerp(0.68f, 1.0f, Smoothstep(0.0f, 0.45f, t));

        for (int i = 0; i <= ringSegs; ++i) {
            float u = static_cast<float>(i) / static_cast<float>(ringSegs);
            float ang = u * 2.0f * PI;
            // Diamond-lens profile gives crisp sculpted hair ridge lines!
            float cs = std::cos(ang);
            float sn = std::sin(ang);
            Vector3 offset = Add3(Scale3(side, cs * w), Scale3(outN, sn * th));

            SkinnedVertex vert{};
            vert.restPos = Add3(pts[k], offset);
            vert.uv = {u, t};
            vert.aoColor = ShadeAO(ao * (0.88f + 0.12f * std::max(0.0f, sn)));
            vert.swayFactor = swayMax * t * t;
            AssignWeights(vert, bone, 1.0f);
            sub.vertices.push_back(vert);
        }
    }

    int stride = ringSegs + 1;
    for (size_t k = 0; k + 1 < pts.size(); ++k) {
        for (int i = 0; i < ringSegs; ++i) {
            unsigned short a = static_cast<unsigned short>(baseIdx + k * stride + i);
            unsigned short b = static_cast<unsigned short>(baseIdx + k * stride + i + 1);
            unsigned short c = static_cast<unsigned short>(baseIdx + (k + 1) * stride + i + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + (k + 1) * stride + i);
            // Cross(outN, tangent) = +side -> emit outward CCW
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 1. HIGH-RES SCULPTED HUMAN HEAD, FACE, NOSE, LIPS, EARS & GLOSSY EYES
// =============================================================================
void BuildSculptedHead(std::vector<SkinnedSubMesh>& subs, Vector3 headCenter, bool isFemale,
                       float scale, ColorSlot eyeIrisSlot) {
    // A. Continuous Sculpted Human Cranium + Natural Jaw + Cheekbones + Nose + Recessed Eye Orbits!
    SkinnedSubMesh headSkin;
    headSkin.material = DuelPBRRenderer::PresetSkin();
    headSkin.colorSlot = ColorSlot::Skin;

    const int segU = 32;
    const int segV = 24;
    // True natural human cranial aspect ratio (never narrow/elongated!)
    const float rxBase = (isFemale ? 0.109f : 0.114f) * scale;
    const float ryBase = (isFemale ? 0.120f : 0.125f) * scale;
    const float rzBase = (isFemale ? 0.103f : 0.108f) * scale;

    for (int iv = 0; iv <= segV; ++iv) {
        float v = static_cast<float>(iv) / static_cast<float>(segV);
        float phi = (v - 0.5f) * PI;
        float cPhi = std::cos(phi);
        float sPhi = std::sin(phi);

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            float lx = cTh * cPhi * rxBase;
            float ly = sPhi * ryBase;
            float lz = sTh * cPhi * rzBase;

            // 1. Natural human jawline & balanced chin
            if (sPhi < 0.0f) {
                float lowT = Smoothstep(0.0f, -0.88f, sPhi);
                float jawTaper = isFemale ? 0.36f : 0.24f;
                lz *= (1.0f - lowT * jawTaper);
                float frontMask = Smoothstep(0.35f, 1.0f, cTh);
                lx += frontMask * Smoothstep(-0.42f, -0.85f, sPhi) * (isFemale ? 0.008f : 0.013f) * scale;
                if (cTh < 0.15f) {
                    lx *= (1.0f - lowT * 0.22f);
                }
            }

            // 2. Sculpted Cheekbones (zygomatic width & soft facial contour)
            float cheekMask = std::exp(-std::pow((sPhi + 0.08f) / 0.22f, 2.0f)) *
                              std::exp(-std::pow((std::fabs(sTh) - 0.56f) / 0.26f, 2.0f)) *
                              Smoothstep(0.0f, 0.50f, cTh);
            lz += (sTh >= 0.0f ? 1.0f : -1.0f) * cheekMask * (isFemale ? 0.008f : 0.007f) * scale;
            lx += cheekMask * 0.006f * scale;

            // 3. Sculpted Brow Ridge (clean shelf above recessed eye sockets)
            float browMask = std::exp(-std::pow((sPhi - 0.24f) / 0.09f, 2.0f)) *
                             Smoothstep(0.50f, 0.92f, cTh);
            lx += browMask * (isFemale ? 0.004f : 0.008f) * scale;

            // 4. Clean Recessed Eye Orbits (deep enough so full almond sclera & iris sit cleanly exposed!)
            float ao = 1.0f;
            float warmBlush = 0.0f;
            float eyeSocket = std::exp(-std::pow((sPhi - 0.08f) / 0.14f, 2.0f)) *
                              std::exp(-std::pow((std::fabs(sTh) - 0.36f) / 0.19f, 2.0f)) *
                              Smoothstep(0.55f, 0.90f, cTh);
            lx -= eyeSocket * 0.018f * scale;
            ao -= eyeSocket * 0.16f;

            // 5. Well-defined 3D Nose Bridge, Rounded Tip & Nostril Wings
            float noseBridge = std::exp(-std::pow(sTh / 0.10f, 2.0f)) * Smoothstep(0.76f, 0.98f, cTh);
            float noseProfile = Smoothstep(0.16f, -0.05f, sPhi) * Smoothstep(-0.26f, -0.11f, sPhi);
            float noseTip = std::exp(-std::pow((sPhi + 0.14f) / 0.065f, 2.0f)) *
                            std::exp(-std::pow(sTh / 0.15f, 2.0f)) * Smoothstep(0.78f, 0.98f, cTh);
            lx += (noseBridge * noseProfile * (isFemale ? 0.017f : 0.022f) + noseTip * 0.008f) * scale;
            float underNose = std::exp(-std::pow((sPhi + 0.23f) / 0.05f, 2.0f)) * noseBridge;
            ao -= underNose * 0.16f;

            // 6. Subtle Philtrum & Under-Chin Shading
            float underLipShadow = std::exp(-std::pow((sPhi + 0.50f) / 0.05f, 2.0f)) *
                                   std::exp(-std::pow(sTh / 0.18f, 2.0f)) * Smoothstep(0.75f, 0.96f, cTh);
            ao -= underLipShadow * 0.14f;
            warmBlush = cheekMask * (isFemale ? 0.55f : 0.18f);
            ao *= Lerp(0.76f, 1.0f, Smoothstep(-0.92f, -0.25f, sPhi));

            SkinnedVertex vert{};
            vert.restPos = {headCenter.x + lx, headCenter.y + ly, headCenter.z + lz};
            vert.uv = {u * 2.0f, v * 2.0f};
            vert.aoColor = ShadeAO(ao, warmBlush);
            float neckBlend = Smoothstep(-0.74f, -0.98f, sPhi) * 0.40f;
            AssignWeights(vert, BoneId::Head, 1.0f - neckBlend, BoneId::Neck, neckBlend);
            headSkin.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(iv * stride + iu);
            unsigned short b = static_cast<unsigned short>((iv + 1) * stride + iu);
            unsigned short c = static_cast<unsigned short>((iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(iv * stride + iu + 1);
            headSkin.indices.push_back(a); headSkin.indices.push_back(b); headSkin.indices.push_back(c);
            headSkin.indices.push_back(a); headSkin.indices.push_back(c); headSkin.indices.push_back(d);
        }
    }

    // Sculpted 3D Ears on left & right sides
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        AppendSculptedSphere(headSkin,
                             {headCenter.x - 0.012f * scale, headCenter.y - 0.008f * scale,
                              headCenter.z + s * (rzBase + 0.006f * scale)},
                             {0.016f * scale, 0.030f * scale, 0.010f * scale},
                             10, 8, BoneId::Head, 0.90f, s * 0.25f, 0.08f);
    }

    RecomputeSmoothNormals(headSkin);
    subs.push_back(std::move(headSkin));

    // B. Expressive Fully-Visible 3D Eyes (Almond Sclera + Large Colored Iris + Deep Pupil + Eyelash Arch + Brows!)
    SkinnedSubMesh eyeWhite;
    eyeWhite.material = DuelPBRRenderer::PresetEye();
    eyeWhite.colorSlot = ColorSlot::EyeWhite;

    SkinnedSubMesh eyeIris;
    eyeIris.material = DuelPBRRenderer::PresetEye();
    eyeIris.colorSlot = eyeIrisSlot;

    SkinnedSubMesh eyeDark;
    eyeDark.material = DuelPBRRenderer::PresetHair();
    eyeDark.colorSlot = ColorSlot::EyePupil;

    float eyeY = headCenter.y + 0.010f * scale;
    float eyeX = headCenter.x + (isFemale ? 0.094f : 0.098f) * scale;
    float eyeZ = (isFemale ? 0.038f : 0.040f) * scale;
    float eyeH = (isFemale ? 0.0155f : 0.0120f) * scale;
    float eyeW = (isFemale ? 0.0225f : 0.0205f) * scale;

    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        // Almond-shaped glossy white sclera clearly visible inside recessed orbit!
        AppendSculptedSphere(eyeWhite, {eyeX, eyeY, headCenter.z + s * eyeZ},
                             {0.014f * scale, eyeH, eyeW}, 14, 10, BoneId::Head, 0.99f, s * 0.16f);
        // Large vivid colored Iris cleanly proud on cornea!
        AppendSculptedSphere(eyeIris, {eyeX + 0.0085f * scale, eyeY, headCenter.z + s * (eyeZ - 0.001f * scale)},
                             {0.0085f * scale, eyeH * 0.84f, eyeH * 0.86f}, 12, 8, BoneId::Head, 1.0f, s * 0.16f);
        // Deep centered black pupil
        AppendSculptedSphere(eyeDark, {eyeX + 0.0138f * scale, eyeY, headCenter.z + s * (eyeZ - 0.001f * scale)},
                             {0.0052f * scale, eyeH * 0.46f, eyeH * 0.46f}, 10, 8, BoneId::Head, 1.0f);
        // Curved dark upper eyelash / eyelid liner cleanly framing top of eye!
        AppendSculptedSphere(eyeDark, {eyeX + 0.0065f * scale, eyeY + eyeH * 0.90f, headCenter.z + s * eyeZ},
                             {0.010f * scale, (isFemale ? 0.0046f : 0.0038f) * scale, eyeW * 1.18f},
                             10, 6, BoneId::Head, 0.92f, s * 0.18f, -0.10f);
        // Sculpted 3D Eyebrow cleanly seated along brow ridge!
        float browTilt = isFemale ? -0.04f : -0.18f;
        AppendSculptedSphere(eyeDark, {eyeX + 0.008f * scale, eyeY + (isFemale ? 0.023f : 0.020f) * scale, headCenter.z + s * (eyeZ + 0.002f * scale)},
                             {0.006f * scale, (isFemale ? 0.0032f : 0.0046f) * scale, eyeW * 1.24f},
                             10, 6, BoneId::Head, 0.90f, s * 0.22f, browTilt);
    }

    RecomputeSmoothNormals(eyeWhite);
    RecomputeSmoothNormals(eyeIris);
    RecomputeSmoothNormals(eyeDark);
    subs.push_back(std::move(eyeWhite));
    subs.push_back(std::move(eyeIris));
    subs.push_back(std::move(eyeDark));

    // C. Smooth Natural Sculpted Human Lips (Upper Lip + Fuller Lower Lip!)
    SkinnedSubMesh lips;
    lips.material = DuelPBRRenderer::PresetSkin();
    lips.material.roughness = isFemale ? 0.36f : 0.54f;
    lips.colorSlot = ColorSlot::LipTone;
    float lipX = headCenter.x + (isFemale ? 0.100f : 0.104f) * scale;
    float lipY = headCenter.y - 0.045f * scale;
    float lipW = (isFemale ? 0.022f : 0.026f) * scale;
    AppendSculptedSphere(lips, {lipX, lipY + 0.0028f * scale, headCenter.z},
                         {0.009f * scale, 0.0042f * scale, lipW}, 14, 8, BoneId::Head, 0.94f);
    AppendSculptedSphere(lips, {lipX - 0.001f * scale, lipY - 0.0036f * scale, headCenter.z},
                         {0.0095f * scale, 0.0048f * scale, lipW * 0.88f}, 14, 8, BoneId::Head, 0.98f);
    RecomputeSmoothNormals(lips);
    subs.push_back(std::move(lips));
}

// =============================================================================
// 2. SEAMLESS CONTINUOUS SCULPTED HUMAN TORSO + NECK + PELVIS
// =============================================================================
void BuildContinuousTorso(SkinnedSubMesh& sub, float H, bool isFemale,
                          float yStart, float yEnd, float inflate,
                          bool addClothFolds, float foldFreq, float foldAmp,
                          float hemFlare = 0.0f) {
    const int segU = 36;
    const int segV = 34;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());

    float yPelvis = 0.92f * H;
    float yWaist  = 1.09f * H;
    float yChest  = 1.34f * H;
    float yNeck   = 1.52f * H;

    for (int iv = 0; iv <= segV; ++iv) {
        float v = static_cast<float>(iv) / static_cast<float>(segV);
        float y = Lerp(yStart, yEnd, v);
        // Normalized anatomical height uH: 0.0 = hip bottom (0.80H), 1.0 = upper neck (1.60H)
        float uH = (y / H - 0.80f) / 0.80f;

        // Real anatomical depth (rx) and width (rz) curve!
        float rx = 0.11f;
        float rz = 0.15f;
        float centerShiftX = 0.0f;

        if (!isFemale) {
            // Male Athletic V-Taper Martial Artist (Mishima Ryuji)
            if (uH < 0.25f) { // Pelvis & glutes
                float t = Clamp01(uH / 0.25f);
                rx = Lerp(0.110f, 0.120f, std::sin(t * PI));
                rz = Lerp(0.155f, 0.172f, std::sin(t * PI * 0.7f));
            } else if (uH < 0.45f) { // Tapered athletic waist & obliques
                float t = (uH - 0.25f) / 0.20f;
                rx = Lerp(0.116f, 0.106f, std::sin(t * PI));
                rz = Lerp(0.168f, 0.152f, std::sin(t * PI * 0.85f));
            } else if (uH < 0.80f) { // Broad ribcage, lats & muscular pectorals!
                float t = (uH - 0.45f) / 0.35f;
                rx = Lerp(0.110f, 0.146f, std::sin(t * PI * 0.75f));
                rz = Lerp(0.156f, 0.236f, Smoothstep(0.0f, 0.85f, t));
                centerShiftX = Smoothstep(0.1f, 0.7f, t) * 0.014f;
            } else { // Muscular trapezius slope into strong cylindrical neck!
                float t = Clamp01((uH - 0.80f) / 0.20f);
                rx = Lerp(0.125f, 0.060f, Smoothstep(0.0f, 0.72f, t));
                rz = Lerp(0.220f, 0.064f, Smoothstep(0.0f, 0.65f, t));
                centerShiftX = Lerp(0.012f, 0.016f, t);
            }
        } else {
            // Female Athletic Hourglass Silhouette (Cyber-Valkyrie Alina)
            if (uH < 0.26f) { // Feminine hips & glute curve
                float t = Clamp01(uH / 0.26f);
                rx = Lerp(0.098f, 0.116f, std::sin(t * PI * 0.85f));
                rz = Lerp(0.142f, 0.168f, std::sin(t * PI * 0.72f));
            } else if (uH < 0.48f) { // Slender sculpted hourglass waist!
                float t = (uH - 0.26f) / 0.22f;
                rx = Lerp(0.108f, 0.086f, std::sin(t * PI * 0.90f));
                rz = Lerp(0.162f, 0.116f, std::sin(t * PI * 0.92f));
            } else if (uH < 0.80f) { // Contoured ribcage, bust & graceful shoulders
                float t = (uH - 0.48f) / 0.32f;
                rx = Lerp(0.088f, 0.118f, std::sin(t * PI * 0.78f));
                rz = Lerp(0.118f, 0.184f, Smoothstep(0.0f, 0.88f, t));
                centerShiftX = Smoothstep(0.1f, 0.65f, t) * 0.012f;
            } else { // Delicate collarbone & slender neck!
                float t = Clamp01((uH - 0.80f) / 0.20f);
                rx = Lerp(0.095f, 0.048f, Smoothstep(0.0f, 0.70f, t));
                rz = Lerp(0.172f, 0.050f, Smoothstep(0.0f, 0.62f, t));
                centerShiftX = Lerp(0.012f, 0.016f, t);
            }
        }

        // Optional lower gi / tunic flare toward bottom hem
        float flare = (hemFlare > 0.0f) ? hemFlare * std::pow(1.0f - v, 2.0f) : 0.0f;
        rx = (rx + inflate + flare) * H;
        rz = (rz + inflate + flare * 1.1f) * H;

        // Smooth 3-bone spine skinning weights!
        float wPelvis = 1.0f - Smoothstep(yPelvis - 0.02f, yWaist + 0.04f, y);
        float wNeck   = Smoothstep(yChest + 0.08f, yNeck + 0.02f, y);
        float wChest  = Smoothstep(yWaist - 0.03f, yChest + 0.02f, y) * (1.0f - wNeck);
        float wWaist  = std::max(0.0f, 1.0f - wPelvis - wChest - wNeck);

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            float lx = cTh * rx + centerShiftX * H;
            float lz = sTh * rz;
            float ao = 1.0f;

            // Anatomical Pectoral / Bust Contour & Sternum Groove (front chest)
            float chestBand = std::exp(-std::pow((uH - 0.64f) / 0.13f, 2.0f));
            if (cTh > 0.25f) {
                float pecPair = std::exp(-std::pow((std::fabs(sTh) - 0.42f) / 0.28f, 2.0f));
                float sternum = std::exp(-std::pow(sTh / 0.14f, 2.0f));
                lx += chestBand * pecPair * (isFemale ? 0.032f : 0.020f) * H;
                lx -= chestBand * sternum * (isFemale ? 0.010f : 0.008f) * H;
                ao -= chestBand * sternum * 0.14f;
                // Under-pec subtle shadow AO
                float underPec = std::exp(-std::pow((uH - 0.54f) / 0.055f, 2.0f)) * pecPair;
                ao -= underPec * 0.12f;
            }
            // Spine groove down the back
            if (cTh < -0.55f && uH > 0.22f && uH < 0.82f) {
                float spine = std::exp(-std::pow(sTh / 0.15f, 2.0f));
                lx += spine * 0.010f * H;
                ao -= spine * 0.12f;
            }
            // Sculpted glute curve on back of pelvis
            if (cTh < -0.25f && uH < 0.26f) {
                float glute = std::exp(-std::pow((uH - 0.10f) / 0.12f, 2.0f)) *
                              std::exp(-std::pow((std::fabs(sTh) - 0.40f) / 0.30f, 2.0f));
                lx -= glute * (isFemale ? 0.026f : 0.016f) * H;
            }

            // Sculpted Cloth Fold Ridges when building Karate Gi / Tunic / Dress!
            if (addClothFolds) {
                float fold = std::sin(theta * foldFreq + v * 3.8f) * 0.65f +
                             std::cos(theta * (foldFreq * 0.5f) - v * 2.2f) * 0.35f;
                float foldStrength = foldAmp * (0.45f + 0.55f * (1.0f - v));
                lx += cTh * fold * foldStrength;
                lz += sTh * fold * foldStrength;
                ao *= (0.93f + 0.07f * fold);
            }

            // Subtle underarm & neck-junction crevice AO
            float underArm = std::exp(-std::pow((uH - 0.72f) / 0.08f, 2.0f)) *
                             Smoothstep(0.75f, 0.98f, std::fabs(sTh));
            ao -= underArm * 0.14f;

            SkinnedVertex vert{};
            vert.restPos = {lx, y, lz};
            vert.uv = {u * 2.0f, v * 2.0f};
            vert.aoColor = ShadeAO(ao);

            if (wNeck > 0.01f) {
                AssignWeights(vert, BoneId::Chest, wChest + wWaist, BoneId::Neck, wNeck);
            } else {
                AssignWeights(vert, BoneId::Pelvis, wPelvis, BoneId::Waist, wWaist, BoneId::Chest, wChest);
            }
            sub.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 3. SEAMLESS CONTINUOUS SCULPTED ARM (DELTOID -> BICEP -> ELBOW -> FOREARM -> WRIST)
// =============================================================================
void BuildContinuousArm(SkinnedSubMesh& sub, Vector3 shOrigin, float upperLen, float foreLen,
                        float limbScale, bool isFemale, int sideSign,
                        float tStart, float tEnd, float radiusBoost,
                        bool looseSleeve = false, bool puffedSleeve = false) {
    const int segU = 18;
    const int segV = 20;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());
    float totalLen = upperLen + foreLen;
    BoneId bUpper = (sideSign < 0) ? BoneId::LUpperArm : BoneId::RUpperArm;
    BoneId bFore  = (sideSign < 0) ? BoneId::LForearm  : BoneId::RForearm;
    BoneId bHand  = (sideSign < 0) ? BoneId::LHand     : BoneId::RHand;

    for (int iv = 0; iv <= segV; ++iv) {
        float segFrac = static_cast<float>(iv) / static_cast<float>(segV);
        float t = Lerp(tStart, tEnd, segFrac); // 0 = shoulder top, 0.52 = elbow, 1.0 = wrist
        float distDown = t * totalLen;
        float y = shOrigin.y - distDown;

        // Real human arm muscle profile!
        float rF = 0.056f;
        float rS = 0.056f;
        if (t < 0.16f) {
            float d = t / 0.16f;
            rF = Lerp(0.060f, 0.058f, d);
            rS = Lerp(0.062f, 0.056f, d);
        } else if (t < 0.50f) {
            float u = (t - 0.16f) / 0.34f;
            float bicep = std::sin(u * PI);
            rF = Lerp(0.058f, 0.044f, u) + bicep * (isFemale ? 0.005f : 0.012f);
            rS = Lerp(0.054f, 0.042f, u) + bicep * (isFemale ? 0.003f : 0.007f);
        } else {
            float f = (t - 0.50f) / 0.50f;
            float forearmSwell = std::sin(std::pow(f, 0.65f) * PI);
            rF = Lerp(0.045f, 0.032f, f) + forearmSwell * (isFemale ? 0.005f : 0.011f);
            rS = Lerp(0.042f, 0.028f, f) + forearmSwell * (isFemale ? 0.004f : 0.008f);
        }

        if (puffedSleeve) {
            // Smooth rounded puff tapering cleanly back into shoulder & arm (ZERO stiff open rim!)
            float puff = std::sin(segFrac * PI);
            float env = std::pow(puff, 0.72f);
            rF += env * 0.036f;
            rS += env * 0.036f;
        } else if (looseSleeve) {
            // Smooth shoulder join tapering up into flared Karate Gi sleeve cuff!
            float shJoin = Smoothstep(0.0f, 0.18f, segFrac);
            float cuffFlare = Smoothstep(0.42f, 0.94f, segFrac) * 0.024f;
            // Tuck final 6% cleanly inward so cuff looks hemmed & solid!
            float cuffHem = Smoothstep(0.94f, 1.0f, segFrac) * 0.012f;
            rF += shJoin * (0.016f + cuffFlare) - cuffHem;
            rS += shJoin * (0.016f + cuffFlare) - cuffHem;
        }

        rF = (rF + radiusBoost) * limbScale;
        rS = (rS + radiusBoost) * limbScale;

        // Smooth dual-bone skinning across shoulder, elbow & wrist (ZERO joint seams!)
        float elbowPos = upperLen / totalLen;
        float wChest = 1.0f - Smoothstep(0.0f, 0.15f, t);
        float wFore  = Smoothstep(elbowPos - 0.10f, elbowPos + 0.10f, t);
        float wHand  = Smoothstep(0.90f, 1.00f, t) * 0.55f;
        float wUpper = std::max(0.0f, 1.0f - wChest - wFore);
        wFore = std::max(0.0f, wFore - wHand);

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            float fold = looseSleeve ? (std::sin(theta * 6.0f + segFrac * 5.0f) * 0.006f) : 0.0f;
            float lx = shOrigin.x + cTh * (rF + fold);
            float lz = shOrigin.z + sTh * (rS + fold);

            float ao = 1.0f;
            // Subtle inner armpit AO
            if (t < 0.22f && (sTh * static_cast<float>(sideSign) < -0.3f)) {
                ao -= (1.0f - t / 0.22f) * 0.18f;
            }
            if (looseSleeve) ao *= (0.94f + 0.06f * std::sin(theta * 6.0f + segFrac * 5.0f));

            SkinnedVertex vert{};
            vert.restPos = {lx, y, lz};
            vert.uv = {u, segFrac * 2.0f};
            vert.aoColor = ShadeAO(ao);

            if (wChest > 0.01f) {
                AssignWeights(vert, BoneId::Chest, wChest, bUpper, 1.0f - wChest);
            } else if (wHand > 0.01f) {
                AssignWeights(vert, bFore, 1.0f - wHand, bHand, wHand);
            } else {
                AssignWeights(vert, bUpper, wUpper, bFore, wFore);
            }
            sub.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            // Top-to-bottom: outward CCW = (a, b, c) & (a, c, d)
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 4. SCULPTED 3D ANATOMICAL HAND (PALM + KNUCKLES + 4 FINGERS + THUMB!)
// =============================================================================
void BuildSculptedHand(SkinnedSubMesh& sub, Vector3 wristOrigin, float limbScale,
                       int sideSign, bool clenchedFist, bool paddedGlove) {
    BoneId bHand = (sideSign < 0) ? BoneId::LHand : BoneId::RHand;
    float s = static_cast<float>(sideSign);
    float pad = paddedGlove ? 1.18f : 1.0f;

    // 1. Sculpted Palm Block (beveled metacarpals)
    AppendSculptedBevelBox(sub,
                           {wristOrigin.x + 0.006f * limbScale,
                            wristOrigin.y - 0.048f * limbScale,
                            wristOrigin.z},
                           {0.042f * limbScale * pad, 0.046f * limbScale * pad, 0.026f * limbScale * pad},
                           bHand, 0.96f);

    // 2. Knuckle Ridge + 4 Sculpted Fingers!
    for (int fi = 0; fi < 4; ++fi) {
        float xOff = Lerp(0.030f, -0.024f, static_cast<float>(fi) / 3.0f) * limbScale * pad;
        float lenF = (fi == 1 ? 0.042f : (fi == 3 ? 0.030f : 0.037f)) * limbScale;
        if (clenchedFist) {
            // Curled martial-arts fist knuckles
            AppendSculptedSphere(sub,
                                 {wristOrigin.x + xOff,
                                  wristOrigin.y - 0.086f * limbScale * pad,
                                  wristOrigin.z - s * 0.012f * limbScale},
                                 {0.013f * limbScale * pad, 0.022f * limbScale * pad, 0.021f * limbScale * pad},
                                 8, 6, bHand, 0.92f);
        } else {
            // Poised semi-open martial hand fingers
            AppendSculptedSphere(sub,
                                 {wristOrigin.x + xOff,
                                  wristOrigin.y - (0.088f + lenF * 0.45f) * limbScale,
                                  wristOrigin.z - s * 0.008f * limbScale},
                                 {0.010f * limbScale, lenF * 0.65f, 0.011f * limbScale},
                                 8, 6, bHand, 0.95f);
        }
    }

    // 3. Opposable Sculpted Thumb!
    AppendSculptedSphere(sub,
                         {wristOrigin.x + 0.036f * limbScale * pad,
                          wristOrigin.y - 0.062f * limbScale,
                          wristOrigin.z - s * 0.026f * limbScale * pad},
                         {0.017f * limbScale * pad, 0.026f * limbScale, 0.014f * limbScale * pad},
                         8, 6, bHand, 0.94f, s * 0.3f, 0.45f);
}

// =============================================================================
// 5. SEAMLESS CONTINUOUS SCULPTED LEG (THIGH -> KNEE PATELLA -> CALF -> ANKLE)
// =============================================================================
void BuildContinuousLeg(SkinnedSubMesh& sub, Vector3 hipOrigin, float thighLen, float shinLen,
                        float limbScale, bool isFemale, int sideSign,
                        float tStart, float tEnd, float radiusBoost,
                        bool looseTrousers = false) {
    const int segU = 24;
    const int segV = 28;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());
    float totalLen = thighLen + shinLen;
    BoneId bThigh = (sideSign < 0) ? BoneId::LThigh : BoneId::RThigh;
    BoneId bShin  = (sideSign < 0) ? BoneId::LShin  : BoneId::RShin;
    BoneId bFoot  = (sideSign < 0) ? BoneId::LFoot  : BoneId::RFoot;

    for (int iv = 0; iv <= segV; ++iv) {
        float segFrac = static_cast<float>(iv) / static_cast<float>(segV);
        float t = Lerp(tStart, tEnd, segFrac); // 0 = hip, 0.50 = knee, 1.0 = ankle
        float distDown = t * totalLen;
        float y = hipOrigin.y - distDown;

        float rF = 0.075f;
        float rS = 0.072f;
        float shiftX = 0.0f;

        if (t < 0.50f) {
            // Sculpted quadriceps & hamstring thigh tapering cleanly to knee!
            float u = t / 0.50f;
            float quad = std::sin(u * PI * 0.85f);
            rF = Lerp(0.088f, 0.058f, u) + quad * (isFemale ? 0.008f : 0.014f);
            rS = Lerp(0.084f, 0.054f, u) + quad * (isFemale ? 0.007f : 0.011f);
            shiftX = quad * 0.010f;
        } else {
            // Knee patella -> gastrocnemius calf bulge -> sleek Achilles ankle!
            float s = (t - 0.50f) / 0.50f;
            float calf = std::exp(-std::pow((s - 0.34f) / 0.24f, 2.0f));
            rF = Lerp(0.058f, 0.042f, s) + calf * (isFemale ? 0.012f : 0.018f);
            rS = Lerp(0.054f, 0.038f, s) + calf * (isFemale ? 0.009f : 0.014f);
            shiftX = -calf * 0.014f; // Calf muscle swells toward the back!
        }

        if (looseTrousers) {
            // Loose draped karate gi trousers with wide natural leg drape!
            float drape = 0.022f + Smoothstep(0.15f, 0.90f, t) * 0.014f;
            rF += drape;
            rS += drape;
        }

        rF = (rF + radiusBoost) * limbScale;
        rS = (rS + radiusBoost) * limbScale;

        float kneePos = thighLen / totalLen;
        float wPelvis = (1.0f - Smoothstep(0.0f, 0.14f, t)) * 0.72f;
        float wShin   = Smoothstep(kneePos - 0.09f, kneePos + 0.09f, t);
        float wFoot   = Smoothstep(0.92f, 1.00f, t) * 0.45f;
        float wThigh  = std::max(0.0f, 1.0f - wPelvis - wShin);
        wShin = std::max(0.0f, wShin - wFoot);

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            float fold = looseTrousers ? (std::sin(theta * 7.0f + t * 5.0f) * 0.0075f) : 0.0f;
            float lx = hipOrigin.x + shiftX * limbScale + cTh * (rF + fold);
            float lz = hipOrigin.z + sTh * (rS + fold);

            float ao = 1.0f;
            if (looseTrousers) ao *= (0.93f + 0.07f * std::sin(theta * 7.0f + t * 5.0f));
            // Subtle inner thigh & back-of-knee AO
            if (t < 0.25f && (sTh * static_cast<float>(sideSign) < -0.25f)) ao -= 0.14f;
            if (std::fabs(t - kneePos) < 0.08f && cTh < -0.35f) ao -= 0.12f;

            SkinnedVertex vert{};
            vert.restPos = {lx, y, lz};
            vert.uv = {u * 2.0f, segFrac * 3.0f};
            vert.aoColor = ShadeAO(ao);

            if (wPelvis > 0.01f) {
                AssignWeights(vert, BoneId::Pelvis, wPelvis, bThigh, 1.0f - wPelvis);
            } else if (wFoot > 0.01f) {
                AssignWeights(vert, bShin, 1.0f - wFoot, bFoot, wFoot);
            } else {
                AssignWeights(vert, bThigh, wThigh, bShin, wShin);
            }
            sub.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 6. SCULPTED 3D FOOT / COMBAT BOOT (HEEL + ARCH + INSTEP + TOE BOX)
// =============================================================================
void BuildSculptedFoot(SkinnedSubMesh& sub, Vector3 ankleOrigin, float limbScale,
                       int sideSign, bool isBoot) {
    BoneId bFoot = (sideSign < 0) ? BoneId::LFoot : BoneId::RFoot;
    const int segU = 18;
    const int segLen = 12;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());

    float footLen = (isBoot ? 0.235f : 0.225f) * limbScale;
    float heelX = ankleOrigin.x - 0.060f * limbScale;
    float baseY = ankleOrigin.y - 0.055f * limbScale;

    for (int il = 0; il <= segLen; ++il) {
        float t = static_cast<float>(il) / static_cast<float>(segLen); // 0 = heel back, 1 = toe tip
        float x = heelX + t * footLen;
        // Anatomical foot cross-section: rounded heel -> narrow arch -> wide forefoot -> tapered toe box!
        float width = 0.044f;
        float height = 0.048f;
        float soleLift = 0.0f;
        if (t < 0.25f) {
            float u = t / 0.25f;
            width = Lerp(0.022f, 0.044f, std::sqrt(u));
            height = Lerp(0.032f, 0.068f, std::sqrt(u));
        } else if (t < 0.65f) {
            float u = (t - 0.25f) / 0.40f;
            width = Lerp(0.040f, 0.054f, u);
            height = Lerp(0.068f, 0.038f, u);
            soleLift = (isBoot ? 0.010f : 0.006f) * std::sin(u * PI);
        } else {
            float u = (t - 0.65f) / 0.35f;
            width = Lerp(0.054f, 0.012f, u * u);
            height = Lerp(0.038f, 0.010f, u * u);
        }
        width *= limbScale;
        height *= limbScale;

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI; // 0 = top (+Y), PI = bottom sole (-Y)
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            // Flatten the bottom sole cleanly!
            float ly = (cTh >= 0.0f) ? (cTh * height) : (cTh * 0.012f * limbScale);
            float lz = sTh * width;
            float y = baseY + soleLift + ly + 0.014f * limbScale;

            SkinnedVertex vert{};
            vert.restPos = {x, y, ankleOrigin.z + lz};
            vert.uv = {t, u};
            vert.aoColor = ShadeAO(cTh < -0.3f ? 0.72f : 0.96f);
            AssignWeights(vert, bFoot, 1.0f);
            sub.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int il = 0; il < segLen; ++il) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + il * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + il * stride + iu + 1);
            unsigned short c = static_cast<unsigned short>(baseIdx + (il + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + (il + 1) * stride + iu);
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 7. PLEATED BATTLE SKIRT (DEEP 14-PLEAT CLOTH WAVES + SMOOTH THIGH SKINNING!)
// =============================================================================
void BuildPleatedSkirt(SkinnedSubMesh& sub, float H, float yTop, float yBot,
                       float rTopF, float rTopS, float rBotF, float rBotS,
                       int pleatCount, float pleatDepth, float swayAmp) {
    const int segU = 56;
    const int segV = 14;
    unsigned short baseIdx = static_cast<unsigned short>(sub.vertices.size());

    for (int iv = 0; iv <= segV; ++iv) {
        float v = static_cast<float>(iv) / static_cast<float>(segV); // 0 = hem bottom, 1 = waist top
        float y = Lerp(yBot, yTop, v);
        // Smooth bell curve flare!
        float flareT = std::pow(1.0f - v, 0.85f);
        float rx = Lerp(rTopF, rBotF, flareT) * H;
        float rz = Lerp(rTopS, rBotS, flareT) * H;

        for (int iu = 0; iu <= segU; ++iu) {
            float u = static_cast<float>(iu) / static_cast<float>(segU);
            float theta = u * 2.0f * PI;
            float cTh = std::cos(theta);
            float sTh = std::sin(theta);

            // Crisp accordion pleats deepening toward the hem!
            float pleat = std::cos(theta * static_cast<float>(pleatCount));
            float pAmp = pleatDepth * (0.20f + 0.80f * flareT) * H;

            float lx = cTh * (rx + pleat * pAmp);
            float lz = sTh * (rz + pleat * pAmp);
            // Subtle scalloped hem undulation
            float yMod = y + pleat * 0.008f * flareT;

            // Crevice AO deep inside every pleat valley!
            float ao = 0.86f + 0.14f * pleat;

            SkinnedVertex vert{};
            vert.restPos = {lx, yMod, lz};
            vert.uv = {u * 4.0f, v};
            vert.aoColor = ShadeAO(ao);
            vert.swayFactor = swayAmp * flareT * flareT;

            // Blend lower hem lightly with left/right thighs so kicks naturally lift the skirt!
            float thighFollow = flareT * 0.42f;
            if (sTh < -0.15f) {
                AssignWeights(vert, BoneId::Pelvis, 1.0f - thighFollow, BoneId::LThigh, thighFollow);
            } else if (sTh > 0.15f) {
                AssignWeights(vert, BoneId::Pelvis, 1.0f - thighFollow, BoneId::RThigh, thighFollow);
            } else {
                AssignWeights(vert, BoneId::Pelvis, 1.0f - thighFollow * 0.5f,
                              BoneId::LThigh, thighFollow * 0.25f, BoneId::RThigh, thighFollow * 0.25f);
            }
            sub.vertices.push_back(vert);
        }
    }

    int stride = segU + 1;
    for (int iv = 0; iv < segV; ++iv) {
        for (int iu = 0; iu < segU; ++iu) {
            unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
            unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
            unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
            unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
            sub.indices.push_back(a); sub.indices.push_back(b); sub.indices.push_back(c);
            sub.indices.push_back(a); sub.indices.push_back(c); sub.indices.push_back(d);
        }
    }
}

// =============================================================================
// 8. MODEL #1: RYUJI — HD SCULPTED MISHIMA KARATE MASTER
// =============================================================================
void BuildRyujiHD(std::vector<SkinnedSubMesh>& subs, const std::array<BoneFrame, BONE_COUNT>& rest,
                  float H, float limbScale, float upperArmLen, float foreArmLen,
                  float thighLen, float shinLen) {
    // 1. Sculpted Head + Face + Glossy Eyes
    BuildSculptedHead(subs, rest[static_cast<int>(BoneId::Head)].origin, false, H, ColorSlot::EyeIris);

    // 2. Sculpted Multi-Strand Swept-Back Mishima Hair (Cohesive groomed hairline, zero floating blades!)
    SkinnedSubMesh hair;
    hair.material = DuelPBRRenderer::PresetHair();
    hair.colorSlot = ColorSlot::Hair;
    Vector3 hc = rest[static_cast<int>(BoneId::Head)].origin;
    // Fitted matte-anisotropic scalp cap hugging upper cranium & nape cleanly
    AppendSculptedSphere(hair, {hc.x - 0.014f * H, hc.y + 0.032f * H, hc.z},
                         {0.114f * H, 0.106f * H, 0.109f * H}, 16, 12, BoneId::Head, 0.72f);

    // Tier 1: Layered Swept-Back Mishima Crown Spikes (starting cleanly along forehead hairline!)
    for (int i = 0; i < 7; ++i) {
        float frac = (static_cast<float>(i) / 6.0f) * 2.0f - 1.0f;
        float zOff = frac * 0.082f * H;
        float centerBoost = (1.0f - std::fabs(frac) * 0.38f);
        std::vector<Vector3> pts = {
            {hc.x + (0.072f - std::fabs(frac) * 0.025f) * H, hc.y + 0.076f * H, zOff * 0.76f},
            {hc.x + (0.026f - std::fabs(frac) * 0.020f) * H, hc.y + (0.118f + centerBoost * 0.024f) * H, zOff * 0.94f},
            {hc.x - 0.038f * H, hc.y + (0.132f + centerBoost * 0.030f) * H, zOff * 1.04f},
            {hc.x - 0.098f * H, hc.y + (0.126f + centerBoost * 0.026f) * H, zOff * 1.06f},
            {hc.x - 0.145f * H, hc.y + (0.102f + centerBoost * 0.018f) * H, zOff * 1.02f}
        };
        AppendHairLock(hair, pts, 0.044f * H, 0.028f * H, BoneId::Head, 0.005f);
    }
    // Tier 2: Layered Mid-Back Swept Locks & Nape Taper
    for (int i = 0; i < 7; ++i) {
        float frac = (static_cast<float>(i) / 6.0f) * 2.0f - 1.0f;
        float zOff = frac * 0.092f * H;
        std::vector<Vector3> pts = {
            {hc.x - 0.024f * H, hc.y + 0.068f * H, zOff * 0.86f},
            {hc.x - 0.084f * H, hc.y + 0.052f * H, zOff * 1.00f},
            {hc.x - 0.128f * H, hc.y + 0.022f * H, zOff * 1.02f},
            {hc.x - 0.148f * H, hc.y - 0.022f * H, zOff * 0.95f}
        };
        AppendHairLock(hair, pts, 0.038f * H, 0.024f * H, BoneId::Head, 0.006f);
    }
    // Natural Groomed Forehead Hairline Bangs (flush against forehead & temples!)
    for (int i = -2; i <= 2; ++i) {
        float f = static_cast<float>(i) / 2.0f;
        std::vector<Vector3> bang = {
            {hc.x + (0.062f - std::fabs(f) * 0.022f) * H, hc.y + 0.096f * H, f * 0.072f * H},
            {hc.x + (0.098f - std::fabs(f) * 0.030f) * H, hc.y + 0.074f * H, f * 0.088f * H},
            {hc.x + (0.102f - std::fabs(f) * 0.036f) * H, hc.y + 0.046f * H, f * 0.096f * H}
        };
        AppendHairLock(hair, bang, 0.032f * H, 0.016f * H, BoneId::Head, 0.002f);
    }
    RecomputeSmoothNormals(hair);
    subs.push_back(std::move(hair));

    // 3. Sculpted Bare Human Skin (Continuous Anatomical Neck + Recessed Bare V-Neck Pectorals + Forearms + Feet!)
    SkinnedSubMesh bodySkin;
    bodySkin.material = DuelPBRRenderer::PresetSkin();
    bodySkin.colorSlot = ColorSlot::Skin;
    // Continuous sculpted male neck & flat-muscular sternum chest (ZERO floating sphere egg!)
    {
        const int segU = 24;
        const int segV = 16;
        unsigned short baseIdx = static_cast<unsigned short>(bodySkin.vertices.size());
        for (int iv = 0; iv <= segV; ++iv) {
            float v = static_cast<float>(iv) / static_cast<float>(segV);
            float y = Lerp(1.22f * H, 1.61f * H, v);
            // Below 1.44H: sculpted chest core tucked strictly inside Gi; above 1.44H: athletic cylindrical neck!
            float neckT = Smoothstep(1.38f * H, 1.50f * H, y);
            float rx = Lerp(0.132f, 0.058f, neckT) * H;
            float rz = Lerp(0.155f, 0.060f, neckT) * H;
            float wNeck = Smoothstep(1.44f * H, 1.56f * H, y);
            for (int iu = 0; iu <= segU; ++iu) {
                float u = static_cast<float>(iu) / static_cast<float>(segU);
                float th = u * 2.0f * PI;
                float cTh = std::cos(th), sTh = std::sin(th);
                float lx = 0.014f * H + cTh * rx;
                float lz = sTh * rz;
                float ao = Lerp(0.86f, 0.98f, v);
                // Subtle realistic pectoral shelf & central sternum cleft on bare front chest!
                if (cTh > 0.35f && y < 1.43f * H) {
                    float pec = std::exp(-std::pow((std::fabs(sTh) - 0.38f) / 0.25f, 2.0f)) *
                                std::exp(-std::pow((y - 1.34f * H) / (0.07f * H), 2.0f));
                    float stern = std::exp(-std::pow(sTh / 0.12f, 2.0f));
                    lx += (pec * 0.010f - stern * 0.005f) * H;
                    ao -= stern * 0.12f;
                }
                SkinnedVertex vert{};
                vert.restPos = {lx, y, lz};
                vert.uv = {u * 2.0f, v * 2.0f};
                vert.aoColor = ShadeAO(ao);
                AssignWeights(vert, BoneId::Chest, 1.0f - wNeck, BoneId::Neck, wNeck);
                bodySkin.vertices.push_back(vert);
            }
        }
        int stride = segU + 1;
        for (int iv = 0; iv < segV; ++iv) {
            for (int iu = 0; iu < segU; ++iu) {
                unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
                unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
                unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
                unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
                bodySkin.indices.push_back(a); bodySkin.indices.push_back(b); bodySkin.indices.push_back(c);
                bodySkin.indices.push_back(a); bodySkin.indices.push_back(c); bodySkin.indices.push_back(d);
            }
        }
    }
    // Toned lower forearms emerging from wide Gi sleeves!
    BuildContinuousArm(bodySkin, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, -1, 0.44f, 0.94f, 0.0f, false);
    BuildContinuousArm(bodySkin, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, +1, 0.44f, 0.94f, 0.0f, false);
    // Bare ankles & sculpted martial-arts feet!
    BuildContinuousLeg(bodySkin, rest[static_cast<int>(BoneId::LThigh)].origin, thighLen, shinLen,
                       limbScale, false, -1, 0.86f, 1.00f, -0.002f, false);
    BuildContinuousLeg(bodySkin, rest[static_cast<int>(BoneId::RThigh)].origin, thighLen, shinLen,
                       limbScale, false, +1, 0.86f, 1.00f, -0.002f, false);
    BuildSculptedFoot(bodySkin, rest[static_cast<int>(BoneId::LFoot)].origin, limbScale, -1, false);
    BuildSculptedFoot(bodySkin, rest[static_cast<int>(BoneId::RFoot)].origin, limbScale, +1, false);
    RecomputeSmoothNormals(bodySkin);
    subs.push_back(std::move(bodySkin));

    // 4. Heavy Woven Cotton Karate Gi (Smooth Tailored Jacket + Thick Sculpted 3D V-Neck Lapels + Sleeves + Trousers!)
    SkinnedSubMesh giCloth;
    giCloth.material = DuelPBRRenderer::PresetFabric(0.88f, 0.36f);
    giCloth.colorSlot = ColorSlot::OutfitPrimary;

    {
        const int segU = 32;
        const int segV = 26;
        unsigned short baseIdx = static_cast<unsigned short>(giCloth.vertices.size());
        float yStart = 0.74f * H;
        float yEnd   = 1.49f * H;
        float yPelvis = 0.92f * H;
        float yWaist  = 1.09f * H;
        float yChest  = 1.34f * H;

        for (int iv = 0; iv <= segV; ++iv) {
            float v = static_cast<float>(iv) / static_cast<float>(segV);
            float y = Lerp(yStart, yEnd, v);
            float uH = (y / H - 0.80f) / 0.80f;

            float rx = 0.132f;
            float rz = 0.180f;
            if (uH < 0.25f) {
                float flare = (0.25f - uH) / 0.35f;
                rx = 0.136f + flare * 0.040f;
                rz = 0.184f + flare * 0.050f;
            } else if (uH < 0.45f) {
                float t = (uH - 0.25f) / 0.20f;
                rx = Lerp(0.132f, 0.122f, std::sin(t * PI));
                rz = Lerp(0.182f, 0.168f, std::sin(t * PI));
            } else if (uH < 0.78f) {
                float t = (uH - 0.45f) / 0.33f;
                rx = Lerp(0.126f, 0.162f, std::sin(t * PI * 0.78f));
                rz = Lerp(0.172f, 0.244f, Smoothstep(0.0f, 0.88f, t));
            } else {
                float t = Clamp01((uH - 0.78f) / 0.11f);
                rx = Lerp(0.146f, 0.080f, Smoothstep(0.0f, 1.0f, t));
                rz = Lerp(0.242f, 0.090f, Smoothstep(0.0f, 1.0f, t));
            }
            rx *= H; rz *= H;

            float wPelvis = 1.0f - Smoothstep(yPelvis - 0.02f, yWaist + 0.04f, y);
            float wChest  = Smoothstep(yWaist - 0.03f, yChest + 0.02f, y);
            float wWaist  = std::max(0.0f, 1.0f - wPelvis - wChest);

            for (int iu = 0; iu <= segU; ++iu) {
                float u = static_cast<float>(iu) / static_cast<float>(segU);
                float theta = u * 2.0f * PI;
                float cTh = std::cos(theta);
                float sTh = std::sin(theta);

                float fold = std::sin(theta * 10.0f + v * 3.5f) * 0.007f +
                             std::cos(theta * 5.0f - v * 2.0f) * 0.004f;
                float lx = cTh * (rx + fold) + 0.012f * H;
                float lz = sTh * (rz + fold);

                // Smoothly recess ONLY center V-neck chest so bare pectorals show cleanly beneath sculpted lapels!
                float ao = 0.94f + 0.06f * std::sin(theta * 10.0f + v * 3.5f);
                if (cTh > 0.50f && y > 1.24f * H) {
                    float vOpenT = Smoothstep(1.24f * H, 1.48f * H, y);
                    float vWidth = 0.02f + vOpenT * 0.34f;
                    float edgeFactor = Smoothstep(vWidth + 0.14f, vWidth * 0.45f, std::fabs(sTh));
                    lx -= 0.036f * H * edgeFactor;
                    ao -= edgeFactor * 0.16f;
                }

                float waistPinch = std::exp(-std::pow((y - yWaist) / (0.055f * H), 2.0f));
                lx = Lerp(lx, cTh * 0.118f * H + 0.010f * H, waistPinch * 0.45f);
                lz = Lerp(lz, sTh * 0.158f * H, waistPinch * 0.45f);

                SkinnedVertex vert{};
                vert.restPos = {lx, y, lz};
                vert.uv = {u * 3.0f, v * 3.0f};
                vert.aoColor = ShadeAO(ao);
                vert.swayFactor = Smoothstep(0.92f * H, 0.74f * H, y) * 0.016f;
                AssignWeights(vert, BoneId::Pelvis, wPelvis, BoneId::Waist, wWaist, BoneId::Chest, wChest);
                giCloth.vertices.push_back(vert);
            }
        }
        int stride = segU + 1;
        for (int iv = 0; iv < segV; ++iv) {
            for (int iu = 0; iu < segU; ++iu) {
                unsigned short a = static_cast<unsigned short>(baseIdx + iv * stride + iu);
                unsigned short b = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu);
                unsigned short c = static_cast<unsigned short>(baseIdx + (iv + 1) * stride + iu + 1);
                unsigned short d = static_cast<unsigned short>(baseIdx + iv * stride + iu + 1);
                giCloth.indices.push_back(a); giCloth.indices.push_back(b); giCloth.indices.push_back(c);
                giCloth.indices.push_back(a); giCloth.indices.push_back(c); giCloth.indices.push_back(d);
            }
        }
    }

    // Thick Sculpted 3D Folded Cotton Karate Gi Lapels framing V-neck seamlessly (ZERO jagged cutout edges!)
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        std::vector<Vector3> lapel = {
            {-0.045f * H, 1.485f * H, s * 0.055f * H},
            { 0.048f * H, 1.478f * H, s * 0.095f * H},
            { 0.132f * H, 1.405f * H, s * 0.088f * H},
            { 0.158f * H, 1.305f * H, s * 0.048f * H},
            { 0.148f * H, 1.195f * H, s * 0.014f * H},
            { 0.135f * H, 1.105f * H, -s * 0.018f * H}
        };
        AppendHairLock(giCloth, lapel, 0.032f * H, 0.016f * H, BoneId::Chest, 0.0f);
    }

    // Wide Rolled Karate Gi Sleeves (smooth shoulder join + hemmed cuff!)
    BuildContinuousArm(giCloth, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, -1, 0.0f, 0.56f, 0.008f, true, false);
    BuildContinuousArm(giCloth, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, +1, 0.0f, 0.56f, 0.008f, true, false);

    // Loose Creased Karate Gi Trousers (hip down to ankle cuff!)
    BuildContinuousLeg(giCloth, rest[static_cast<int>(BoneId::LThigh)].origin, thighLen, shinLen,
                       limbScale, false, -1, 0.0f, 0.90f, 0.004f, true);
    BuildContinuousLeg(giCloth, rest[static_cast<int>(BoneId::RThigh)].origin, thighLen, shinLen,
                       limbScale, false, +1, 0.0f, 0.90f, 0.004f, true);
    RecomputeSmoothNormals(giCloth);
    subs.push_back(std::move(giCloth));

    // 5. Woven Black Obi Belt + Sculpted Knot + Twin Dynamically Swaying Belt Tails!
    SkinnedSubMesh obiBelt;
    obiBelt.material = DuelPBRRenderer::PresetFabric(0.80f, 0.34f);
    obiBelt.colorSlot = ColorSlot::OutfitSecondary;
    BuildContinuousTorso(obiBelt, H, false, 1.055f * H, 1.130f * H, 0.022f, true, 12.0f, 0.003f);
    AppendSculptedBevelBox(obiBelt, {0.145f * H, 1.092f * H, 0.0f},
                           {0.026f * H, 0.032f * H, 0.044f * H}, BoneId::Waist, 0.90f);
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        std::vector<Vector3> tail = {
            {0.155f * H, 1.080f * H, s * 0.022f * H},
            {0.172f * H, 0.990f * H, s * 0.056f * H},
            {0.178f * H, 0.895f * H, s * 0.082f * H},
            {0.175f * H, 0.805f * H, s * 0.098f * H}
        };
        AppendHairLock(obiBelt, tail, 0.026f * H, 0.009f * H, BoneId::Pelvis, 0.035f);
    }
    RecomputeSmoothNormals(obiBelt);
    subs.push_back(std::move(obiBelt));

    // 6. PBR Crimson Leather Mishima Fighting Gloves (Sculpted Fists + Padded Knuckles + Wrist Straps!)
    SkinnedSubMesh gloves;
    gloves.material = DuelPBRRenderer::PresetLeather(0.32f);
    gloves.colorSlot = ColorSlot::GloveLeather;
    BuildSculptedHand(gloves, rest[static_cast<int>(BoneId::LHand)].origin, limbScale, -1, true, true);
    BuildSculptedHand(gloves, rest[static_cast<int>(BoneId::RHand)].origin, limbScale, +1, true, true);
    BuildContinuousArm(gloves, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, -1, 0.86f, 1.00f, 0.009f, false, false);
    BuildContinuousArm(gloves, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, false, +1, 0.86f, 1.00f, 0.009f, false, false);
    RecomputeSmoothNormals(gloves);
    subs.push_back(std::move(gloves));

    // 7. Brushed Gold Studs on Mishima Gloves (Metallic PBR!)
    SkinnedSubMesh metalAcc;
    metalAcc.material = DuelPBRRenderer::PresetMetal(0.20f, 0.94f);
    metalAcc.colorSlot = ColorSlot::MetallicGold;
    for (int side = -1; side <= 1; side += 2) {
        Vector3 hw = rest[static_cast<int>(side < 0 ? BoneId::LHand : BoneId::RHand)].origin;
        BoneId bh = (side < 0) ? BoneId::LHand : BoneId::RHand;
        AppendSculptedBevelBox(metalAcc, {hw.x + 0.008f, hw.y - 0.048f * limbScale, hw.z + side * 0.030f * limbScale},
                               {0.026f * limbScale, 0.014f * limbScale, 0.008f * limbScale}, bh, 1.0f);
    }
    RecomputeSmoothNormals(metalAcc);
    subs.push_back(std::move(metalAcc));
}

// =============================================================================
// 9. MODEL #2: ALINA — HD SCULPTED ALISA-STYLE CYBER-VALKYRIE
// =============================================================================
void BuildAlinaHD(std::vector<SkinnedSubMesh>& subs, const std::array<BoneFrame, BONE_COUNT>& rest,
                  float H, float limbScale, float upperArmLen, float foreArmLen,
                  float thighLen, float shinLen) {
    // 1. Sculpted Anime-Realistic Female Head + Expressive Emerald Eyes & Soft Lips!
    BuildSculptedHead(subs, rest[static_cast<int>(BoneId::Head)].origin, true, H, ColorSlot::EyeIris);

    // 2. Signature Salmon-Pink Layered Sculpted Hair (Full seamless hairline + lush framing locks!)
    SkinnedSubMesh hair;
    hair.material = DuelPBRRenderer::PresetHair();
    hair.colorSlot = ColorSlot::Hair;
    Vector3 hc = rest[static_cast<int>(BoneId::Head)].origin;
    // Smooth voluminous crown scalp
    AppendSculptedSphere(hair, {hc.x - 0.014f * H, hc.y + 0.028f * H, hc.z},
                         {0.114f * H, 0.110f * H, 0.109f * H}, 16, 12, BoneId::Head, 0.78f);

    // Lush Parted Forehead Bangs hugging hairline cleanly (zero bald forehead seam!)
    for (int i = 0; i < 7; ++i) {
        float frac = (static_cast<float>(i) / 6.0f) * 2.0f - 1.0f;
        float zOff = frac * 0.078f * H;
        float lenDip = (1.0f - std::fabs(frac) * 0.35f) * 0.018f;
        std::vector<Vector3> bang = {
            {hc.x + 0.042f * H, hc.y + 0.116f * H, zOff * 0.50f},
            {hc.x + 0.098f * H, hc.y + 0.088f * H, zOff * 0.84f},
            {hc.x + 0.114f * H, hc.y + (0.052f - lenDip) * H, zOff * 0.98f},
            {hc.x + 0.106f * H, hc.y + (0.028f - lenDip) * H, zOff * 1.04f}
        };
        AppendHairLock(hair, bang, 0.032f * H, 0.016f * H, BoneId::Head, 0.004f);
    }
    // Signature Twin Curved Cheek-Framing Side Locks + Flowing Shoulder Strands!
    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        std::vector<Vector3> frontCheek = {
            {hc.x + 0.026f * H, hc.y + 0.096f * H, s * 0.092f * H},
            {hc.x + 0.062f * H, hc.y + 0.014f * H, s * 0.112f * H},
            {hc.x + 0.052f * H, hc.y - 0.085f * H, s * 0.106f * H},
            {hc.x + 0.034f * H, hc.y - 0.172f * H, s * 0.090f * H}
        };
        AppendHairLock(hair, frontCheek, 0.034f * H, 0.019f * H, BoneId::Head, 0.018f);

        std::vector<Vector3> outerFlow = {
            {hc.x - 0.012f * H, hc.y + 0.096f * H, s * 0.102f * H},
            {hc.x - 0.028f * H, hc.y + 0.004f * H, s * 0.132f * H},
            {hc.x - 0.044f * H, hc.y - 0.102f * H, s * 0.138f * H},
            {hc.x - 0.056f * H, hc.y - 0.210f * H, s * 0.122f * H}
        };
        AppendHairLock(hair, outerFlow, 0.038f * H, 0.022f * H, BoneId::Head, 0.028f);
    }
    // Layered Volumetric Back Bob & Swaying Rear Locks!
    for (int i = 0; i < 9; ++i) {
        float frac = (static_cast<float>(i) / 8.0f) * 2.0f - 1.0f;
        float ang = PI + frac * 1.15f;
        float ca = std::cos(ang), sa = std::sin(ang);
        std::vector<Vector3> backLock = {
            {hc.x + ca * 0.084f * H, hc.y + 0.096f * H, sa * 0.084f * H},
            {hc.x + ca * 0.124f * H, hc.y + 0.020f * H, sa * 0.118f * H},
            {hc.x + ca * 0.130f * H, hc.y - 0.072f * H, sa * 0.122f * H},
            {hc.x + ca * 0.116f * H, hc.y - 0.160f * H, sa * 0.114f * H}
        };
        AppendHairLock(hair, backLock, 0.038f * H, 0.022f * H, BoneId::Head, 0.024f);
    }
    RecomputeSmoothNormals(hair);
    subs.push_back(std::move(hair));

    // 3. Seamless Smooth SSS-Lit Female Human Skin (Graceful Neck/Collarbone, Exposed Mid-Arms & Athletic Thighs!)
    SkinnedSubMesh skin;
    skin.material = DuelPBRRenderer::PresetSkin();
    skin.colorSlot = ColorSlot::Skin;
    // Continuous smooth female collarbone & slender neck (smooth organic slope — ZERO flat mannequin dome!)
    BuildContinuousTorso(skin, H, true, 1.35f * H, 1.61f * H, -0.002f, false, 0.0f, 0.0f);
    BuildContinuousArm(skin, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, -1, 0.34f, 0.80f, 0.0f, false, false);
    BuildContinuousArm(skin, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, +1, 0.34f, 0.80f, 0.0f, false, false);
    BuildContinuousLeg(skin, rest[static_cast<int>(BoneId::LThigh)].origin, thighLen, shinLen,
                       limbScale, true, -1, 0.0f, 0.56f, 0.0f, false);
    BuildContinuousLeg(skin, rest[static_cast<int>(BoneId::RThigh)].origin, thighLen, shinLen,
                       limbScale, true, +1, 0.0f, 0.56f, 0.0f, false);
    RecomputeSmoothNormals(skin);
    subs.push_back(std::move(skin));

    // 4. Pearl-White Fitted Cyber-Bodice + Rounded Puffed Shoulder Sleeves + Pleated White Lace Underskirt!
    SkinnedSubMesh whiteDress;
    whiteDress.material = DuelPBRRenderer::PresetFabric(0.72f, 0.48f);
    whiteDress.colorSlot = ColorSlot::OutfitPrimary;
    // Fitted hourglass cyber-bodice with smooth sweetheart upper trim
    BuildContinuousTorso(whiteDress, H, true, 1.06f * H, 1.43f * H, 0.007f, false, 0.0f, 0.0f);
    // Smooth Rounded Puffed Shoulder Sleeves (puffedSleeve=true -> ZERO stiff open rim!)
    BuildContinuousArm(whiteDress, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, -1, 0.0f, 0.38f, 0.006f, false, true);
    BuildContinuousArm(whiteDress, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, +1, 0.0f, 0.38f, 0.006f, false, true);
    // Crisp Pleated White Lace Petticoat Underskirt peeking cleanly beneath magenta skirt!
    BuildPleatedSkirt(whiteDress, H, 1.02f * H, 0.65f * H, 0.118f, 0.155f, 0.285f, 0.305f, 18, 0.018f, 0.036f);
    RecomputeSmoothNormals(whiteDress);
    subs.push_back(std::move(whiteDress));

    // 5. Vibrant Rose-Magenta Corset Waist + Sweetheart Bodice Trim + Deeply Pleated Skirt + Slim Velvet Choker!
    SkinnedSubMesh roseDress;
    roseDress.material = DuelPBRRenderer::PresetFabric(0.64f, 0.56f);
    roseDress.colorSlot = ColorSlot::OutfitSecondary;
    // Fitted hourglass corset band around waist & hips
    BuildContinuousTorso(roseDress, H, true, 0.90f * H, 1.12f * H, 0.013f, false, 0.0f, 0.0f);
    // Tailored Rose Sweetheart Neckline Piping cleanly bridging bodice to collarbone (eliminates hard shelf!)
    BuildContinuousTorso(roseDress, H, true, 1.418f * H, 1.442f * H, 0.011f, false, 0.0f, 0.0f);
    // Slim Delicate Velvet Neck Choker hugging slender neck!
    BuildContinuousTorso(roseDress, H, true, 1.516f * H, 1.544f * H, 0.005f, false, 0.0f, 0.0f);
    // Deeply 14-pleated signature Rose-Magenta Battle Skirt!
    BuildPleatedSkirt(roseDress, H, 1.05f * H, 0.69f * H, 0.120f, 0.158f, 0.295f, 0.315f, 14, 0.028f, 0.042f);
    RecomputeSmoothNormals(roseDress);
    subs.push_back(std::move(roseDress));

    // 6. Sculpted Rose-Crimson Leather Cyber-Boots + Combat Gloves!
    SkinnedSubMesh leatherGear;
    leatherGear.material = DuelPBRRenderer::PresetLeather(0.28f);
    leatherGear.colorSlot = ColorSlot::OutfitSecondary;
    // Sleek fitted knee-high boots (from knee cuff down to ankles + sculpted heeled boots!)
    BuildContinuousLeg(leatherGear, rest[static_cast<int>(BoneId::LThigh)].origin, thighLen, shinLen,
                       limbScale, true, -1, 0.50f, 1.00f, 0.006f, false);
    BuildContinuousLeg(leatherGear, rest[static_cast<int>(BoneId::RThigh)].origin, thighLen, shinLen,
                       limbScale, true, +1, 0.50f, 1.00f, 0.006f, false);
    BuildSculptedFoot(leatherGear, rest[static_cast<int>(BoneId::LFoot)].origin, limbScale, -1, true);
    BuildSculptedFoot(leatherGear, rest[static_cast<int>(BoneId::RFoot)].origin, limbScale, +1, true);
    // Sleek cyber-gauntlet wrist cuffs + sculpted poised hands!
    BuildContinuousArm(leatherGear, rest[static_cast<int>(BoneId::LUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, -1, 0.76f, 1.00f, 0.007f, false);
    BuildContinuousArm(leatherGear, rest[static_cast<int>(BoneId::RUpperArm)].origin, upperArmLen, foreArmLen,
                       limbScale, true, +1, 0.76f, 1.00f, 0.007f, false);
    BuildSculptedHand(leatherGear, rest[static_cast<int>(BoneId::LHand)].origin, limbScale, -1, false, false);
    BuildSculptedHand(leatherGear, rest[static_cast<int>(BoneId::RHand)].origin, limbScale, +1, false, false);
    RecomputeSmoothNormals(leatherGear);
    subs.push_back(std::move(leatherGear));

    // 7. Brushed Chrome/Silver Cyber Armor Trim (Knee Plates, Chest Reactor Bezel, Back Thruster Pack!)
    SkinnedSubMesh cyberMetal;
    cyberMetal.material = DuelPBRRenderer::PresetMetal(0.18f, 0.94f);
    cyberMetal.colorSlot = ColorSlot::MetallicSilver;
    // Chest reactor bezel
    AppendSculptedBevelBox(cyberMetal, {0.132f * H, 1.335f * H, 0.0f},
                           {0.020f * H, 0.044f * H, 0.044f * H}, BoneId::Chest, 1.0f);
    // Sleek aerodynamic back thruster pack
    AppendSculptedBevelBox(cyberMetal, {-0.135f * H, 1.35f * H, 0.0f},
                           {0.052f * H, 0.115f * H, 0.115f * H}, BoneId::Chest, 0.94f);
    // Sculpted chrome knee armor guards!
    for (int side = -1; side <= 1; side += 2) {
        BoneId bShin = (side < 0) ? BoneId::LShin : BoneId::RShin;
        Vector3 kPos = rest[static_cast<int>(bShin)].origin;
        AppendSculptedBevelBox(cyberMetal, {kPos.x + 0.046f * limbScale, kPos.y, kPos.z},
                               {0.022f * limbScale, 0.046f * limbScale, 0.042f * limbScale}, bShin, 0.98f);
    }
    RecomputeSmoothNormals(cyberMetal);
    subs.push_back(std::move(cyberMetal));

    // 8. HDR Glowing Cyan Cyber-Reactor Core & Hairpin Gems!
    SkinnedSubMesh cyberGlow;
    cyberGlow.material = DuelPBRRenderer::PresetEmissive(2.6f);
    cyberGlow.colorSlot = ColorSlot::EmissiveCyan;
    AppendSculptedSphere(cyberGlow, {0.146f * H, 1.335f * H, 0.0f},
                         {0.016f * H, 0.028f * H, 0.028f * H}, 12, 10, BoneId::Chest, 1.0f);
    AppendSculptedSphere(cyberGlow, {-0.185f * H, 1.35f * H, 0.0f},
                         {0.022f * H, 0.042f * H, 0.042f * H}, 12, 10, BoneId::Chest, 1.0f);
    // Cute cyber hair ornament clips on both temples
    for (int side = -1; side <= 1; side += 2) {
        AppendSculptedBevelBox(cyberGlow, {hc.x + 0.036f * H, hc.y + 0.072f * H, side * 0.106f * H},
                               {0.018f * H, 0.012f * H, 0.010f * H}, BoneId::Head, 1.0f);
    }
    RecomputeSmoothNormals(cyberGlow);
    subs.push_back(std::move(cyberGlow));
}

// Helper to draw an oriented sculpted aerodynamic wing blade or cyber-chainsaw prism with PBR!
void DrawAerodynamicBlade(Vector3 root, Vector3 tip, Vector3 wingNormal, float width, float thick,
                          Color col, const Material& mat) {
    Vector3 axis = Sub3(tip, root);
    float len = Len3(axis);
    if (len < 0.001f) return;
    Vector3 dir = Scale3(axis, 1.0f / len);
    Vector3 upB = Norm3(Cross3(wingNormal, dir), {0.0f, 1.0f, 0.0f});
    Vector3 normB = Norm3(Cross3(dir, upB), wingNormal);

    // 6-station sleek tapered fighter-jet feather blade mesh drawn via rlgl triangles with smooth normals!
    const int stations = 5;
    Vector3 rings[stations + 1][4];
    Vector3 norms[stations + 1][4];
    for (int i = 0; i <= stations; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(stations);
        float w = width * std::sin(std::pow(t, 0.55f) * PI * 0.88f + 0.12f) * (1.0f - t * 0.72f);
        float th = thick * (1.0f - t * 0.80f);
        Vector3 c = Add3(root, Scale3(dir, len * t));
        // Slight backward aerodynamic sweep curve
        c = Add3(c, Scale3(upB, std::sin(t * PI) * width * 0.35f));

        rings[i][0] = Add3(c, Scale3(upB, w));
        rings[i][1] = Add3(c, Scale3(normB, th));
        rings[i][2] = Add3(c, Scale3(upB, -w * 0.45f));
        rings[i][3] = Add3(c, Scale3(normB, -th));

        norms[i][0] = upB;
        norms[i][1] = normB;
        norms[i][2] = Scale3(upB, -1.0f);
        norms[i][3] = Scale3(normB, -1.0f);
    }

    // Build small temporary GPU-friendly Mesh or draw with shader active via rlBegin
    // Note: rlSetShader + rlBegin(RL_TRIANGLES) binds the active PBR shader seamlessly!
    rlDisableBackfaceCulling();
    BeginShaderMode(mat.shader);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(col.r, col.g, col.b, col.a);
    for (int i = 0; i < stations; ++i) {
        for (int s = 0; s < 4; ++s) {
            int s2 = (s + 1) % 4;
            Vector3 p0 = rings[i][s],     n0 = norms[i][s];
            Vector3 p1 = rings[i][s2],    n1 = norms[i][s2];
            Vector3 p2 = rings[i + 1][s2],n2 = norms[i + 1][s2];
            Vector3 p3 = rings[i + 1][s], n3 = norms[i + 1][s];

            float u0 = static_cast<float>(s) * 0.25f;
            float u1 = static_cast<float>(s + 1) * 0.25f;
            float v0 = static_cast<float>(i) / static_cast<float>(stations);
            float v1 = static_cast<float>(i + 1) / static_cast<float>(stations);

            rlTexCoord2f(u0, v0); rlNormal3f(n0.x, n0.y, n0.z); rlVertex3f(p0.x, p0.y, p0.z);
            rlTexCoord2f(u1, v0); rlNormal3f(n1.x, n1.y, n1.z); rlVertex3f(p1.x, p1.y, p1.z);
            rlTexCoord2f(u1, v1); rlNormal3f(n2.x, n2.y, n2.z); rlVertex3f(p2.x, p2.y, p2.z);

            rlTexCoord2f(u0, v0); rlNormal3f(n0.x, n0.y, n0.z); rlVertex3f(p0.x, p0.y, p0.z);
            rlTexCoord2f(u1, v1); rlNormal3f(n2.x, n2.y, n2.z); rlVertex3f(p2.x, p2.y, p2.z);
            rlTexCoord2f(u0, v1); rlNormal3f(n3.x, n3.y, n3.z); rlVertex3f(p3.x, p3.y, p3.z);
        }
    }
    rlEnd();
    EndShaderMode();
    rlEnableBackfaceCulling();
}

} // namespace

// =============================================================================
// HDFighterRig Implementation
// =============================================================================
HDFighterRig::~HDFighterRig() {
    Unload();
}

HDFighterRig::HDFighterRig(HDFighterRig&& other) noexcept
    : fighter_(other.fighter_),
      built_(other.built_),
      restBones_(other.restBones_),
      subMeshes_(std::move(other.subMeshes_)),
      drawMat_(other.drawMat_) {
    other.built_ = false;
    other.subMeshes_.clear();
}

HDFighterRig& HDFighterRig::operator=(HDFighterRig&& other) noexcept {
    if (this != &other) {
        Unload();
        fighter_ = other.fighter_;
        built_ = other.built_;
        restBones_ = other.restBones_;
        subMeshes_ = std::move(other.subMeshes_);
        drawMat_ = other.drawMat_;
        other.built_ = false;
        other.subMeshes_.clear();
    }
    return *this;
}

void HDFighterRig::Unload() {
    if (!built_) return;
    if (IsWindowReady()) {
        for (auto& sub : subMeshes_) {
            if (sub.uploaded) {
                UnloadMesh(sub.gpuMesh);
                sub.uploaded = false;
            }
        }
    }
    subMeshes_.clear();
    built_ = false;
}

void HDFighterRig::BuildForFighter(FighterId fighter) {
    Unload();
    fighter_ = fighter;

    const auto& prof = DuelSimulation::GetProfile(fighter);
    float H = 1.0f;
    float shoulderHalf = 0.23f;
    float hipHalf = 0.135f;
    float limbScale = 1.0f;

    if (prof.bodyType == FighterBodyType::AgileFemale) {
        H = 0.96f; shoulderHalf = 0.185f; hipHalf = 0.130f; limbScale = 0.84f;
    } else if (prof.bodyType == FighterBodyType::HeavyMuscular) {
        H = 1.08f; shoulderHalf = 0.275f; hipHalf = 0.155f; limbScale = 1.18f;
    } else if (prof.bodyType == FighterBodyType::LeanMale) {
        H = 1.01f; shoulderHalf = 0.215f; hipHalf = 0.130f; limbScale = 0.94f;
    }

    float upperArmLen = 0.30f * H;
    float foreArmLen  = 0.28f * H;
    float thighLen    = 0.46f * H;
    float shinLen     = 0.45f * H;

    // Exact Rest-Pose Skeleton (Right-Handed: Cross(fwd, up) = +rgt!)
    auto setSpine = [&](BoneId id, Vector3 origin) {
        restBones_[static_cast<int>(id)] = {origin, {1, 0, 0}, {0, 0, 1}, {0, 1, 0}};
    };
    auto setLimb = [&](BoneId id, Vector3 origin) {
        // Limbs point down (-Y) in rest pose: Cross(+X, -Y) = -Z
        restBones_[static_cast<int>(id)] = {origin, {1, 0, 0}, {0, 0, -1}, {0, -1, 0}};
    };

    Vector3 pelvisO{0.0f, 0.92f * H, 0.0f};
    Vector3 waistO {0.0f, 1.09f * H, 0.0f};
    Vector3 chestO {0.01f, 1.34f * H, 0.0f};
    Vector3 neckO  {0.015f, 1.52f * H, 0.0f};
    Vector3 headO  {0.02f, 1.66f * H, 0.0f};

    setSpine(BoneId::Pelvis, pelvisO);
    setSpine(BoneId::Waist,  waistO);
    setSpine(BoneId::Chest,  chestO);
    setSpine(BoneId::Neck,   neckO);
    setSpine(BoneId::Head,   headO);

    Vector3 lShO{0.01f, 1.44f * H, -shoulderHalf};
    Vector3 rShO{0.01f, 1.44f * H, +shoulderHalf};
    setLimb(BoneId::LUpperArm, lShO);
    setLimb(BoneId::LForearm,  {lShO.x, lShO.y - upperArmLen, lShO.z});
    setLimb(BoneId::LHand,     {lShO.x, lShO.y - upperArmLen - foreArmLen, lShO.z});
    setLimb(BoneId::RUpperArm, rShO);
    setLimb(BoneId::RForearm,  {rShO.x, rShO.y - upperArmLen, rShO.z});
    setLimb(BoneId::RHand,     {rShO.x, rShO.y - upperArmLen - foreArmLen, rShO.z});

    Vector3 lHipO{0.0f, 0.88f * H, -hipHalf};
    Vector3 rHipO{0.0f, 0.88f * H, +hipHalf};
    setLimb(BoneId::LThigh, lHipO);
    setLimb(BoneId::LShin,  {lHipO.x, lHipO.y - thighLen, lHipO.z});
    setSpine(BoneId::LFoot, {lHipO.x, lHipO.y - thighLen - shinLen, lHipO.z});
    setLimb(BoneId::RThigh, rHipO);
    setLimb(BoneId::RShin,  {rHipO.x, rHipO.y - thighLen, rHipO.z});
    setSpine(BoneId::RFoot, {rHipO.x, rHipO.y - thighLen - shinLen, rHipO.z});

    if (fighter == FighterId::Ryuji) {
        BuildRyujiHD(subMeshes_, restBones_, H, limbScale, upperArmLen, foreArmLen, thighLen, shinLen);
    } else if (fighter == FighterId::Alina) {
        BuildAlinaHD(subMeshes_, restBones_, H, limbScale, upperArmLen, foreArmLen, thighLen, shinLen);
    }

    UploadAllSubMeshes();
    drawMat_ = LoadMaterialDefault();
    built_ = true;
}

void HDFighterRig::UploadAllSubMeshes() {
    for (auto& sub : subMeshes_) {
        if (sub.vertices.empty() || sub.indices.empty()) continue;
        Mesh m{};
        m.vertexCount = static_cast<int>(sub.vertices.size());
        m.triangleCount = static_cast<int>(sub.indices.size() / 3);
        m.vertices  = static_cast<float*>(MemAlloc(static_cast<unsigned int>(m.vertexCount * 3 * sizeof(float))));
        m.normals   = static_cast<float*>(MemAlloc(static_cast<unsigned int>(m.vertexCount * 3 * sizeof(float))));
        m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(m.vertexCount * 2 * sizeof(float))));
        m.colors    = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(m.vertexCount * 4 * sizeof(unsigned char))));
        m.indices   = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(sub.indices.size() * sizeof(unsigned short))));

        for (int i = 0; i < m.vertexCount; ++i) {
            const auto& v = sub.vertices[static_cast<size_t>(i)];
            m.vertices[i * 3 + 0] = v.restPos.x;
            m.vertices[i * 3 + 1] = v.restPos.y;
            m.vertices[i * 3 + 2] = v.restPos.z;
            m.normals[i * 3 + 0]  = v.restNorm.x;
            m.normals[i * 3 + 1]  = v.restNorm.y;
            m.normals[i * 3 + 2]  = v.restNorm.z;
            m.texcoords[i * 2 + 0] = v.uv.x;
            m.texcoords[i * 2 + 1] = v.uv.y;
            m.colors[i * 4 + 0] = v.aoColor.r;
            m.colors[i * 4 + 1] = v.aoColor.g;
            m.colors[i * 4 + 2] = v.aoColor.b;
            m.colors[i * 4 + 3] = v.aoColor.a;
        }
        std::memcpy(m.indices, sub.indices.data(), sub.indices.size() * sizeof(unsigned short));

        // Upload as dynamic vertex buffers so smooth per-frame skeletal skinning is super fast!
        UploadMesh(&m, true);
        sub.gpuMesh = m;
        sub.uploaded = true;
    }
}

void HDFighterRig::SkinAndUploadSubMesh(SkinnedSubMesh& sub, const HumanRigPose& pose) const {
    if (!sub.uploaded) return;
    int count = sub.gpuMesh.vertexCount;
    float* outP = sub.gpuMesh.vertices;
    float* outN = sub.gpuMesh.normals;

    // Precompute 17 rigid 3x4 bone delta matrices (M_world * inv(M_rest)) ONCE!
    struct Mat3x4 {
        float m00, m01, m02, tx;
        float m10, m11, m12, ty;
        float m20, m21, m22, tz;
    };
    Mat3x4 mats[BONE_COUNT];
    for (int bi = 0; bi < BONE_COUNT; ++bi) {
        const BoneFrame& r = restBones_[bi];
        const BoneFrame& w = pose.bones[bi];
        // R = W * R_rest^T (since R_rest is orthonormal!)
        Mat3x4& M = mats[bi];
        M.m00 = w.fwd.x * r.fwd.x + w.rgt.x * r.rgt.x + w.up.x * r.up.x;
        M.m01 = w.fwd.x * r.fwd.y + w.rgt.x * r.rgt.y + w.up.x * r.up.y;
        M.m02 = w.fwd.x * r.fwd.z + w.rgt.x * r.rgt.z + w.up.x * r.up.z;

        M.m10 = w.fwd.y * r.fwd.x + w.rgt.y * r.rgt.x + w.up.y * r.up.x;
        M.m11 = w.fwd.y * r.fwd.y + w.rgt.y * r.rgt.y + w.up.y * r.up.y;
        M.m12 = w.fwd.y * r.fwd.z + w.rgt.y * r.rgt.z + w.up.y * r.up.z;

        M.m20 = w.fwd.z * r.fwd.x + w.rgt.z * r.rgt.x + w.up.z * r.up.x;
        M.m21 = w.fwd.z * r.fwd.y + w.rgt.z * r.rgt.y + w.up.z * r.up.y;
        M.m22 = w.fwd.z * r.fwd.z + w.rgt.z * r.rgt.z + w.up.z * r.up.z;

        M.tx = w.origin.x - (M.m00 * r.origin.x + M.m01 * r.origin.y + M.m02 * r.origin.z);
        M.ty = w.origin.y - (M.m10 * r.origin.x + M.m11 * r.origin.y + M.m12 * r.origin.z);
        M.tz = w.origin.z - (M.m20 * r.origin.x + M.m21 * r.origin.y + M.m22 * r.origin.z);
    }

    float swaySin = std::sin(pose.animTime * 5.2f + pose.swayPhase);
    float swayCos = std::cos(pose.animTime * 4.1f + pose.swayPhase);
    const BoneFrame& pelvisW = pose.bones[static_cast<int>(BoneId::Pelvis)];
    const bool isHairSub = (sub.colorSlot == ColorSlot::Hair);
    const Vector3 springOff = isHairSub ? pose.hairSway : pose.clothSway;
    const SkinnedVertex* verts = sub.vertices.data();

    for (int i = 0; i < count; ++i) {
        const SkinnedVertex& sv = verts[i];
        float px = sv.restPos.x, py = sv.restPos.y, pz = sv.restPos.z;
        float nx = sv.restNorm.x, ny = sv.restNorm.y, nz = sv.restNorm.z;

        float ax, ay, az, anx, any, anz;
        if (sv.boneWeight[0] > 0.999f) {
            const Mat3x4& M = mats[sv.boneIdx[0]];
            ax  = M.m00 * px + M.m01 * py + M.m02 * pz + M.tx;
            ay  = M.m10 * px + M.m11 * py + M.m12 * pz + M.ty;
            az  = M.m20 * px + M.m21 * py + M.m22 * pz + M.tz;
            anx = M.m00 * nx + M.m01 * ny + M.m02 * nz;
            any = M.m10 * nx + M.m11 * ny + M.m12 * nz;
            anz = M.m20 * nx + M.m21 * ny + M.m22 * nz;
        } else {
            ax = ay = az = anx = any = anz = 0.0f;
            for (int k = 0; k < 3; ++k) {
                float w = sv.boneWeight[k];
                if (w <= 0.0001f) continue;
                const Mat3x4& M = mats[sv.boneIdx[k]];
                ax  += (M.m00 * px + M.m01 * py + M.m02 * pz + M.tx) * w;
                ay  += (M.m10 * px + M.m11 * py + M.m12 * pz + M.ty) * w;
                az  += (M.m20 * px + M.m21 * py + M.m22 * pz + M.tz) * w;
                anx += (M.m00 * nx + M.m01 * ny + M.m02 * nz) * w;
                any += (M.m10 * nx + M.m11 * ny + M.m12 * nz) * w;
                anz += (M.m20 * nx + M.m21 * ny + M.m22 * nz) * w;
            }
            float nLenSq = anx * anx + any * any + anz * anz;
            if (nLenSq > 1e-8f) {
                float invL = 1.0f / std::sqrt(nLenSq);
                anx *= invL; any *= invL; anz *= invL;
            } else {
                anx = 0.0f; any = 1.0f; anz = 0.0f;
            }
        }

        if (sv.swayFactor > 0.0001f) {
            float phase = pz * 7.5f + px * 5.5f;
            float ambientWave = std::sin(pose.animTime * 4.8f + phase) * sv.swayFactor * 0.42f;
            float dynScale = sv.swayFactor * 18.0f; // Amplifies critically-damped momentum lag naturally!
            ax += pelvisW.fwd.x * (ambientWave + swayCos * sv.swayFactor * 0.20f)
                + pelvisW.rgt.x * (swaySin * sv.swayFactor * 0.25f)
                + springOff.x * dynScale;
            ay += springOff.y * dynScale * 0.65f;
            az += pelvisW.fwd.z * (ambientWave + swayCos * sv.swayFactor * 0.20f)
                + pelvisW.rgt.z * (swaySin * sv.swayFactor * 0.25f)
                + springOff.z * dynScale;
        }

        int idx3 = i * 3;
        outP[idx3 + 0] = ax;  outP[idx3 + 1] = ay;  outP[idx3 + 2] = az;
        outN[idx3 + 0] = anx; outN[idx3 + 1] = any; outN[idx3 + 2] = anz;
    }

    UpdateMeshBuffer(sub.gpuMesh, 0, outP, count * 3 * static_cast<int>(sizeof(float)), 0);
    UpdateMeshBuffer(sub.gpuMesh, 2, outN, count * 3 * static_cast<int>(sizeof(float)), 0);
}

Color HDFighterRig::ResolveSlotColor(ColorSlot slot, const HDFighterPalette& pal, bool hitFlash) const {
    if (hitFlash && slot != ColorSlot::EyeWhite && slot != ColorSlot::EyePupil && slot != ColorSlot::EyeIris) {
        return {255, 248, 242, 255};
    }
    switch (slot) {
        case ColorSlot::Skin:            return pal.skin;
        case ColorSlot::Hair:            return pal.hair;
        case ColorSlot::OutfitPrimary:   return pal.outfitPrimary;
        case ColorSlot::OutfitSecondary: return pal.outfitSecondary;
        case ColorSlot::Accent:          return pal.accent;
        case ColorSlot::Dark:            return {30, 30, 38, 255};
        case ColorSlot::PureWhite:       return {248, 248, 252, 255};
        case ColorSlot::MetallicSilver:  return {216, 224, 236, 255};
        case ColorSlot::MetallicGold:    return {242, 198, 76, 255};
        case ColorSlot::EyeWhite:        return {246, 248, 252, 255};
        case ColorSlot::EyeIris:         return pal.eyeIris;
        case ColorSlot::EyePupil:        return {22, 20, 26, 255};
        case ColorSlot::LipTone:         return pal.lipTone;
        case ColorSlot::GloveLeather:    return pal.gloveLeather;
        case ColorSlot::EmissiveCyan:    return pal.accent;
        case ColorSlot::EmissivePink:    return {255, 76, 178, 255};
    }
    return WHITE;
}

HDModelStats HDFighterRig::GetStats() const {
    HDModelStats st{};
    st.subMeshCount = static_cast<int>(subMeshes_.size());
    st.lastSkinMs = lastSkinMs_;
    for (const auto& sub : subMeshes_) {
        st.vertexCount += static_cast<int>(sub.vertices.size());
        st.triangleCount += static_cast<int>(sub.indices.size() / 3);
    }
    return st;
}

void HDFighterRig::DrawPBR(const HumanRigPose& pose, const HDFighterPalette& palette,
                           const DuelPBRRenderer& pbr, bool shadowOnly) const {
    if (!built_ || !pbr.IsReady()) return;

    drawMat_.shader = pbr.GetShader();
    Matrix identity = {
        1, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 1, 0,
        0, 0, 0, 1
    };

    double skinStart = !shadowOnly ? GetTime() : 0.0;
    for (auto& sub : subMeshes_) {
        if (!sub.uploaded) continue;
        if (sub.onlyWhenChainsaws && !pose.chainsawsActive) continue;

        if (!shadowOnly) {
            SkinAndUploadSubMesh(sub, pose);
            pbr.SetMaterial(sub.material);
            drawMat_.maps[MATERIAL_MAP_DIFFUSE].color = ResolveSlotColor(sub.colorSlot, palette, pose.hitFlash);
        } else {
            // Skip tiny eye submeshes in shadow pass for extra speed
            if (sub.colorSlot == ColorSlot::EyeWhite || sub.colorSlot == ColorSlot::EyeIris ||
                sub.colorSlot == ColorSlot::EyePupil || sub.colorSlot == ColorSlot::LipTone) {
                continue;
            }
            drawMat_.maps[MATERIAL_MAP_DIFFUSE].color = {20, 24, 36, 110};
        }

        if (sub.doubleSided) rlDisableBackfaceCulling();
        DrawMesh(sub.gpuMesh, drawMat_, identity);
        if (sub.doubleSided) rlEnableBackfaceCulling();
    }
    if (!shadowOnly) {
        lastSkinMs_ = (GetTime() - skinStart) * 1000.0;
    }

    DrawDynamicEquipment(pose, palette, pbr, shadowOnly);
}

void HDFighterRig::DrawDynamicEquipment(const HumanRigPose& pose, const HDFighterPalette& palette,
                                        const DuelPBRRenderer& pbr, bool shadowOnly) const {
    if (fighter_ != FighterId::Alina) return;
    const BoneFrame& chest = pose.bones[static_cast<int>(BoneId::Chest)];
    float t = pose.animTime;

    // 1. ALINA'S SCULPTED ARTICULATED AERODYNAMIC CYBER-VALKYRIE THRUSTER WINGS (Spring-Driven!)
    float wingFlap = std::sin(t * (pose.wingsFlared ? 18.0f : 4.2f)) * (pose.wingsFlared ? 0.12f : 0.042f) + pose.wingFlapBoost;
    float spread = std::clamp(pose.wingSpread, 0.70f, 1.30f);
    Vector3 hub = Add3(chest.origin, Add3(Scale3(chest.fwd, -0.15f), Scale3(chest.up, 0.05f)));

    drawMat_.shader = pbr.GetShader();

    for (int side = -1; side <= 1; side += 2) {
        float s = static_cast<float>(side);
        const float angles[3]  = {0.46f, 0.14f, -0.22f};
        const float lengths[3] = {0.82f, 0.64f, 0.46f};
        const float widths[3]  = {0.115f, 0.095f, 0.078f};

        for (int b = 0; b < 3; ++b) {
            float len = lengths[b] * (0.85f + spread * 0.25f);
            Vector3 root = Add3(hub, Add3(Scale3(chest.rgt, s * 0.07f), Scale3(chest.up, (1 - b) * 0.045f)));
            Vector3 tip  = Add3(hub, Add3(
                Scale3(chest.fwd, -0.26f - len * 0.44f - wingFlap * (1.0f - b * 0.24f)),
                Add3(Scale3(chest.rgt, s * (0.16f + len * 0.90f * spread)),
                     Scale3(chest.up, angles[b] * len + wingFlap * 0.38f))));

            if (!shadowOnly) {
                if (b == 1) {
                    pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.16f, 0.92f));
                    DrawAerodynamicBlade(root, tip, chest.fwd, widths[b], 0.018f, {236, 242, 250, 255}, drawMat_);
                } else {
                    pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(b == 0 ? 1.85f : 1.75f));
                    Color c = (b == 0) ? ColorAlpha(palette.accent, 0.92f)
                                       : ColorAlpha({255, 86, 184, 255}, 0.92f);
                    DrawAerodynamicBlade(root, tip, chest.fwd, widths[b], 0.015f, c, drawMat_);
                }
            } else {
                DrawAerodynamicBlade(root, tip, chest.fwd, widths[b], 0.015f, {20, 24, 36, 90}, drawMat_);
            }
        }
    }

    // 2. ALINA'S SOLID 3D TWIN FOREARM CYBER-CHAINSAWS (Chrome Core + Twin Plasma Blade Bars + Mounted Saw Teeth!)
    if (pose.chainsawsActive && !shadowOnly) {
        const BoneId foreBones[2] = {BoneId::LForearm, BoneId::RForearm};
        const BoneId handBones[2] = {BoneId::LHand,    BoneId::RHand};
        for (int arm = 0; arm < 2; ++arm) {
            const BoneFrame& fb = pose.bones[static_cast<int>(foreBones[arm])];
            const BoneFrame& hb = pose.bones[static_cast<int>(handBones[arm])];
            Vector3 sawDir = Norm3(Sub3(hb.origin, fb.origin), fb.up);
            Vector3 sawBase = Add3(fb.origin, Scale3(sawDir, 0.06f));
            Vector3 sawTip  = Add3(hb.origin, Scale3(sawDir, 0.58f));
            Vector3 sawSide = Norm3(Cross3(sawDir, chest.up), fb.rgt);
            Vector3 sawUp   = Norm3(Cross3(sawSide, sawDir), fb.fwd);

            // Solid brushed-chrome forearm shroud & central chainsaw guide spine!
            pbr.SetMaterial(DuelPBRRenderer::PresetMetal(0.18f, 0.94f));
            DrawAerodynamicBlade(sawBase, Add3(hb.origin, Scale3(sawDir, 0.16f)), sawSide, 0.062f, 0.036f, {220, 228, 240, 255}, drawMat_);
            DrawAerodynamicBlade(hb.origin, sawTip, sawSide, 0.034f, 0.016f, {196, 206, 222, 255}, drawMat_);

            // Thick glowing dual plasma chainsaw blade edges (Cyan upper + Rose-Magenta lower!)
            pbr.SetMaterial(DuelPBRRenderer::PresetEmissive(2.35f));
            Vector3 railA0 = Add3(hb.origin, Scale3(sawUp,  0.032f));
            Vector3 railA1 = Add3(sawTip,    Scale3(sawUp,  0.020f));
            Vector3 railB0 = Add3(hb.origin, Scale3(sawUp, -0.032f));
            Vector3 railB1 = Add3(sawTip,    Scale3(sawUp, -0.020f));
            DrawAerodynamicBlade(railA0, railA1, sawSide, 0.022f, 0.014f, palette.accent, drawMat_);
            DrawAerodynamicBlade(railB0, railB1, sawSide, 0.022f, 0.014f, {255, 68, 174, 255}, drawMat_);

            // Sharp sculpted revolving energy saw-blade teeth mounted flush ON the rails (ZERO floating balls!)
            float toothPhase = std::fmod(t * 24.0f, 1.0f);
            for (int th = 0; th < 7; ++th) {
                float u = (static_cast<float>(th) + toothPhase) / 7.0f;
                Vector3 tpA = Add3(railA0, Scale3(Sub3(railA1, railA0), u));
                Vector3 tpB = Add3(railB0, Scale3(Sub3(railB1, railB0), 1.0f - u));
                DrawAerodynamicBlade(tpA, Add3(Add3(tpA, Scale3(sawUp, 0.030f)), Scale3(sawDir, 0.022f)),
                                     sawSide, 0.014f, 0.008f, {235, 252, 255, 255}, drawMat_);
                DrawAerodynamicBlade(tpB, Add3(Add3(tpB, Scale3(sawUp, -0.030f)), Scale3(sawDir, -0.022f)),
                                     sawSide, 0.014f, 0.008f, {255, 212, 240, 255}, drawMat_);
            }
        }
    }
}

// =============================================================================
// HDModelRegistry Implementation
// =============================================================================
HDModelRegistry::~HDModelRegistry() {
    Unload();
}

bool HDModelRegistry::HasHDModel(FighterId fighter) {
    // Batch 1 (Step-by-step per model): Ryuji (Mishima) & Alina (Alisa-style)!
    return fighter == FighterId::Ryuji || fighter == FighterId::Alina;
}

void HDModelRegistry::Init() {
    if (initialized_) return;
    for (int i = 0; i < FIGHTER_COUNT; ++i) {
        FighterId id = static_cast<FighterId>(i);
        if (HasHDModel(id)) {
            models_[static_cast<size_t>(i)].BuildForFighter(id);
        }
    }
    initialized_ = true;
}

void HDModelRegistry::Unload() {
    if (!initialized_) return;
    for (auto& m : models_) {
        m.Unload();
    }
    initialized_ = false;
}

const HDFighterRig* HDModelRegistry::GetModel(FighterId fighter) const {
    if (!initialized_ || !HasHDModel(fighter)) return nullptr;
    const auto& m = models_[static_cast<size_t>(fighter)];
    return m.IsBuilt() ? &m : nullptr;
}

HumanRigPose HDModelRegistry::BuildRigPoseFromJoints(
    Vector3 pelvis, Vector3 waist, Vector3 chest, Vector3 head,
    Vector3 torsoFwd, Vector3 torsoRgt, Vector3 torsoUp,
    Vector3 chestFwd, Vector3 chestRgt,
    Vector3 lSh, Vector3 lElb, Vector3 lHand,
    Vector3 rSh, Vector3 rElb, Vector3 rHand,
    Vector3 lHip, Vector3 lKnee, Vector3 lFoot,
    Vector3 rHip, Vector3 rKnee, Vector3 rFoot,
    Vector3 fwdFlat, Vector3 rgtFlat,
    float animTime, bool wingsFlared, bool chainsawsActive,
    bool electricFist, bool fireFist, bool hitFlash) {

    HumanRigPose pose{};
    pose.animTime = animTime;
    pose.wingsFlared = wingsFlared;
    pose.chainsawsActive = chainsawsActive;
    pose.electricFist = electricFist;
    pose.fireFist = fireFist;
    pose.hitFlash = hitFlash;

    auto buildLimbFrame = [](Vector3 start, Vector3 end, Vector3 hintFwd, Vector3 fallbackUp) -> BoneFrame {
        Vector3 up = Norm3(Sub3(end, start), {0.0f, -1.0f, 0.0f});
        Vector3 hint = hintFwd;
        if (std::fabs(Dot3(Norm3(hint, {1, 0, 0}), up)) > 0.92f) {
            hint = fallbackUp;
        }
        Vector3 rgt = Norm3(Cross3(hint, up), {0.0f, 0.0f, -1.0f});
        Vector3 fwd = Norm3(Cross3(up, rgt), {1.0f, 0.0f, 0.0f});
        return {start, fwd, rgt, up};
    };

    // Spine & Head frames (smoothly interpolated from Pelvis -> Waist -> Chest -> Neck -> Head)
    pose.bones[static_cast<int>(BoneId::Pelvis)] = {pelvis, torsoFwd, torsoRgt, torsoUp};
    Vector3 waistFwd = Norm3(Add3(torsoFwd, chestFwd), torsoFwd);
    Vector3 waistRgt = Norm3(Cross3(waistFwd, torsoUp), torsoRgt);
    waistFwd = Norm3(Cross3(torsoUp, waistRgt), waistFwd);
    pose.bones[static_cast<int>(BoneId::Waist)]  = {waist, waistFwd, waistRgt, torsoUp};
    pose.bones[static_cast<int>(BoneId::Chest)]  = {chest, chestFwd, chestRgt, torsoUp};

    Vector3 neckPos = Scale3(Add3(chest, head), 0.52f);
    Vector3 neckUp  = Norm3(Sub3(head, chest), torsoUp);
    Vector3 headFwd = Norm3(Add3(Scale3(chestFwd, 0.45f), Scale3(fwdFlat, 0.55f)), fwdFlat);
    Vector3 headRgt = Norm3(Cross3(headFwd, neckUp), chestRgt);
    headFwd = Norm3(Cross3(neckUp, headRgt), headFwd);
    pose.bones[static_cast<int>(BoneId::Neck)] = {neckPos, headFwd, headRgt, neckUp};
    pose.bones[static_cast<int>(BoneId::Head)] = {head, headFwd, headRgt, neckUp};

    // Arms (twist-free IK plane framing!)
    Vector3 lArmHint = Norm3(Add3(Scale3(chestFwd, 0.65f), Scale3(torsoUp, 0.35f)), chestFwd);
    Vector3 rArmHint = Norm3(Add3(Scale3(chestFwd, 0.65f), Scale3(torsoUp, 0.35f)), chestFwd);
    pose.bones[static_cast<int>(BoneId::LUpperArm)] = buildLimbFrame(lSh, lElb, lArmHint, torsoUp);
    pose.bones[static_cast<int>(BoneId::LForearm)]  = buildLimbFrame(lElb, lHand, lArmHint, torsoUp);
    pose.bones[static_cast<int>(BoneId::LHand)]     = pose.bones[static_cast<int>(BoneId::LForearm)];
    pose.bones[static_cast<int>(BoneId::LHand)].origin = lHand;

    pose.bones[static_cast<int>(BoneId::RUpperArm)] = buildLimbFrame(rSh, rElb, rArmHint, torsoUp);
    pose.bones[static_cast<int>(BoneId::RForearm)]  = buildLimbFrame(rElb, rHand, rArmHint, torsoUp);
    pose.bones[static_cast<int>(BoneId::RHand)]     = pose.bones[static_cast<int>(BoneId::RForearm)];
    pose.bones[static_cast<int>(BoneId::RHand)].origin = rHand;

    // Legs
    Vector3 lKneeHint = Norm3(Add3(Scale3(fwdFlat, 0.72f), Scale3(Sub3(lKnee, Scale3(Add3(lHip, lFoot), 0.5f)), 0.28f)), fwdFlat);
    Vector3 rKneeHint = Norm3(Add3(Scale3(fwdFlat, 0.72f), Scale3(Sub3(rKnee, Scale3(Add3(rHip, rFoot), 0.5f)), 0.28f)), fwdFlat);
    pose.bones[static_cast<int>(BoneId::LThigh)] = buildLimbFrame(lHip, lKnee, lKneeHint, {0, 1, 0});
    pose.bones[static_cast<int>(BoneId::LShin)]  = buildLimbFrame(lKnee, lFoot, lKneeHint, {0, 1, 0});
    pose.bones[static_cast<int>(BoneId::RThigh)] = buildLimbFrame(rHip, rKnee, rKneeHint, {0, 1, 0});
    pose.bones[static_cast<int>(BoneId::RShin)]  = buildLimbFrame(rKnee, rFoot, rKneeHint, {0, 1, 0});

    // Feet: flat on ground when planted, aligned with shin kick vector when airborne!
    auto buildFootFrame = [&](Vector3 knee, Vector3 foot) -> BoneFrame {
        if (foot.y < 0.24f) {
            return {foot, fwdFlat, rgtFlat, {0.0f, 1.0f, 0.0f}};
        }
        Vector3 kickFwd = Norm3(Sub3(foot, knee), fwdFlat);
        Vector3 kickRgt = Norm3(Cross3(kickFwd, {0.0f, 1.0f, 0.0f}), rgtFlat);
        Vector3 kickUp  = Norm3(Cross3(kickRgt, kickFwd), {0.0f, 1.0f, 0.0f});
        return {foot, kickFwd, kickRgt, kickUp};
    };
    pose.bones[static_cast<int>(BoneId::LFoot)] = buildFootFrame(lKnee, lFoot);
    pose.bones[static_cast<int>(BoneId::RFoot)] = buildFootFrame(rKnee, rFoot);

    return pose;
}

} // namespace trp::duel
