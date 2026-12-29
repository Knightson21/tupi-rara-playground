#include "games/duel/DuelGearMesh.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace trp::duel {

namespace {

struct V3 {
    float x, y, z;
};

struct Col4 {
    unsigned char r, g, b, a;
};

inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline V3 Cross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline V3 Norm(V3 a) {
    float l = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
    return (l > 1e-6f) ? V3{a.x / l, a.y / l, a.z / l} : V3{0.0f, 1.0f, 0.0f};
}

inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }

inline Col4 LerpCol(Col4 a, Col4 b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(std::round(Lerp(static_cast<float>(a.r), static_cast<float>(b.r), t))),
        static_cast<unsigned char>(std::round(Lerp(static_cast<float>(a.g), static_cast<float>(b.g), t))),
        static_cast<unsigned char>(std::round(Lerp(static_cast<float>(a.b), static_cast<float>(b.b), t))),
        static_cast<unsigned char>(std::round(Lerp(static_cast<float>(a.a), static_cast<float>(b.a), t)))
    };
}

// Lightweight hard-surface mesh builder (supports faceted/hard bevels & smooth lofts!)
class MeshBuilder {
public:
    void AddTri(V3 p0, V3 p1, V3 p2, V3 n0, V3 n1, V3 n2,
                float u0, float v0, float u1, float v1, float u2, float v2,
                Col4 c0, Col4 c1, Col4 c2) {
        PushVert(p0, n0, u0, v0, c0);
        PushVert(p1, n1, u1, v1, c1);
        PushVert(p2, n2, u2, v2, c2);
    }

    void AddFlatTri(V3 p0, V3 p1, V3 p2, Col4 c0, Col4 c1, Col4 c2,
                    float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 0.0f, float u2 = 0.5f, float v2 = 1.0f) {
        V3 n = Norm(Cross(p1 - p0, p2 - p0));
        AddTri(p0, p1, p2, n, n, n, u0, v0, u1, v1, u2, v2, c0, c1, c2);
    }

    void AddFlatQuad(V3 p0, V3 p1, V3 p2, V3 p3, Col4 c0, Col4 c1, Col4 c2, Col4 c3,
                     float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f) {
        V3 n = Norm(Cross(p1 - p0, p2 - p0));
        AddTri(p0, p1, p2, n, n, n, u0, v0, u1, v0, u1, v1, c0, c1, c2);
        AddTri(p0, p2, p3, n, n, n, u0, v0, u1, v1, u0, v1, c0, c2, c3);
    }

    void AddSmoothQuad(V3 p0, V3 p1, V3 p2, V3 p3,
                       V3 n0, V3 n1, V3 n2, V3 n3,
                       float u0, float v0, float u1, float v1,
                       Col4 c0, Col4 c1, Col4 c2, Col4 c3) {
        AddTri(p0, p1, p2, n0, n1, n2, u0, v0, u1, v0, u1, v1, c0, c1, c2);
        AddTri(p0, p2, p3, n0, n2, n3, u0, v0, u1, v1, u0, v1, c0, c2, c3);
    }

    Mesh Build() const {
        Mesh m{};
        int vCount = static_cast<int>(verts_.size() / 3);
        m.vertexCount = vCount;
        m.triangleCount = vCount / 3;
        m.vertices  = static_cast<float*>(MemAlloc(static_cast<unsigned int>(verts_.size()) * sizeof(float)));
        m.normals   = static_cast<float*>(MemAlloc(static_cast<unsigned int>(norms_.size()) * sizeof(float)));
        m.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(uvs_.size()) * sizeof(float)));
        m.colors    = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(cols_.size()) * sizeof(unsigned char)));

        for (size_t i = 0; i < verts_.size(); ++i) m.vertices[i] = verts_[i];
        for (size_t i = 0; i < norms_.size(); ++i) m.normals[i] = norms_[i];
        for (size_t i = 0; i < uvs_.size(); ++i)   m.texcoords[i] = uvs_[i];
        for (size_t i = 0; i < cols_.size(); ++i)  m.colors[i] = cols_[i];
        UploadMesh(&m, false);
        return m;
    }

private:
    void PushVert(V3 p, V3 n, float u, float v, Col4 c) {
        verts_.push_back(p.x); verts_.push_back(p.y); verts_.push_back(p.z);
        norms_.push_back(n.x); norms_.push_back(n.y); norms_.push_back(n.z);
        uvs_.push_back(u);     uvs_.push_back(v);
        cols_.push_back(c.r);  cols_.push_back(c.g);  cols_.push_back(c.b); cols_.push_back(c.a);
    }

    std::vector<float> verts_;
    std::vector<float> norms_;
    std::vector<float> uvs_;
    std::vector<unsigned char> cols_;
};

// Helper: loft a closed cross-section ring (CCW around +Y!) along spine segments with crisp faceted bevels!
struct RingSample {
    std::vector<V3> pts;
    std::vector<Col4> cols;
    float vCoord = 0.0f;
};

void AddLoftedRings(MeshBuilder& mb, const std::vector<RingSample>& rings, bool smoothSideNormals, bool capBottom, bool capTop) {
    if (rings.size() < 2) return;
    const size_t nSeg = rings[0].pts.size();
    const size_t nRings = rings.size();

    // Precompute ring centers for capping
    auto ringCenter = [](const RingSample& r) {
        V3 c{0, 0, 0};
        for (const auto& p : r.pts) c = c + p;
        return c * (1.0f / static_cast<float>(r.pts.size()));
    };

    for (size_t r = 0; r + 1 < nRings; ++r) {
        const auto& r0 = rings[r];
        const auto& r1 = rings[r + 1];
        V3 c0 = ringCenter(r0);
        V3 c1 = ringCenter(r1);
        for (size_t i = 0; i < nSeg; ++i) {
            size_t j = (i + 1) % nSeg;
            float u0 = static_cast<float>(i) / static_cast<float>(nSeg);
            float u1 = static_cast<float>(i + 1) / static_cast<float>(nSeg);
            // Winding: (r0[i], r0[j], r1[j], r1[i]) -> outward when ring goes CCW (+X to -Z) around +Y!
            if (smoothSideNormals) {
                V3 n00 = Norm(r0.pts[i] - c0);
                V3 n01 = Norm(r0.pts[j] - c0);
                V3 n11 = Norm(r1.pts[j] - c1);
                V3 n10 = Norm(r1.pts[i] - c1);
                mb.AddSmoothQuad(r0.pts[i], r0.pts[j], r1.pts[j], r1.pts[i],
                                 n00, n01, n11, n10, u0, r0.vCoord, u1, r1.vCoord,
                                 r0.cols[i], r0.cols[j], r1.cols[j], r1.cols[i]);
            } else {
                mb.AddFlatQuad(r0.pts[i], r0.pts[j], r1.pts[j], r1.pts[i],
                               r0.cols[i], r0.cols[j], r1.cols[j], r1.cols[i],
                               u0, r0.vCoord, u1, r1.vCoord);
            }
        }
    }

    if (capBottom) {
        const auto& rb = rings.front();
        V3 cb = ringCenter(rb);
        for (size_t i = 0; i < nSeg; ++i) {
            size_t j = (i + 1) % nSeg;
            mb.AddFlatTri(cb, rb.pts[j], rb.pts[i], rb.cols[0], rb.cols[j], rb.cols[i]);
        }
    }
    if (capTop) {
        const auto& rt = rings.back();
        V3 ct = ringCenter(rt);
        for (size_t i = 0; i < nSeg; ++i) {
            size_t j = (i + 1) % nSeg;
            mb.AddFlatTri(ct, rt.pts[i], rt.pts[j], rt.cols[0], rt.cols[i], rt.cols[j]);
        }
    }
}

} // namespace

// ============================================================================
// 1. CURVED SHINOGI-ZUKURI SAMURAI KATANA BLADE (Chunky-Heroic Beveled Steel!)
// ============================================================================
// Origin (0,0,0) = blade base right above golden tsuba; extends along +Y to 0.80u
// Curves gracefully backward (-X sori curve), sharp cutting edge faces +X!
Mesh BuildKatanaBladeMesh() {
    MeshBuilder mb;
    constexpr int kSteps = 14;
    std::vector<RingSample> rings;
    rings.reserve(kSteps + 1);

    const Col4 spineCol{156, 174, 198, 255}; // Cool dark gunmetal steel spine
    const Col4 ridgeCol{226, 238, 252, 255}; // Bright specular shinogi bevel ridge
    const Col4 edgeCol {158, 255, 224, 255}; // Gleaming spirit-jade tempered hamon edge!

    for (int s = 0; s <= kSteps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(kSteps);
        float y = t * 0.78f;
        float soriX = -0.095f * t * t; // Classic upward/backward katana curvature!
        // Chunky-heroic width so blade reads boldly in 3D fighting camera; sharp kissaki tip at t > 0.84
        float tipTaper = (t > 0.84f) ? (1.0f - (t - 0.84f) / 0.16f) : 1.0f;
        float wFront = Lerp(0.052f, 0.038f, t) * std::max(0.06f, tipTaper);
        float wBack  = Lerp(0.028f, 0.018f, t) * std::max(0.08f, tipTaper);
        float thick  = Lerp(0.016f, 0.011f, t) * std::max(0.08f, tipTaper);

        // 6-vertex shinogi-zukuri cross-section (CCW around +Y: +X -> -Z -> -X -> +Z!)
        rings.push_back(RingSample{
            {
                {soriX + wFront,       y,  0.0f},          // 0: Razor cutting edge (+X)
                {soriX + wFront * 0.1f, y, -thick},        // 1: Left shinogi bevel ridge (-Z)
                {soriX - wBack,        y, -thick * 0.72f}, // 2: Left spine (-X, -Z)
                {soriX - wBack * 1.12f, y,  0.0f},         // 3: Mune spine peak (-X)
                {soriX - wBack,        y,  thick * 0.72f}, // 4: Right spine (-X, +Z)
                {soriX + wFront * 0.1f, y,  thick}         // 5: Right shinogi bevel ridge (+Z)
            },
            {edgeCol, ridgeCol, spineCol, spineCol, spineCol, ridgeCol},
            t
        });
    }

    AddLoftedRings(mb, rings, false, true, true);
    return mb.Build();
}

// ============================================================================
// 2. CURVED LACQUERED KATANA SAYA (Hip Scabbard with Gold Kojiri & Koiguchi!)
// ============================================================================
Mesh BuildKatanaSayaMesh() {
    MeshBuilder mb;
    constexpr int kSteps = 12;
    constexpr int kSides = 12;
    std::vector<RingSample> rings;

    const Col4 lacquer { 38,  26,  42, 255}; // Glossy dark obsidian-indigo lacquer
    const Col4 goldTrim{246, 202,  82, 255}; // Engraved gold koiguchi & kojiri caps
    const Col4 cordRed {214,  44,  54, 255}; // Crimson braided sageo cord band

    for (int s = 0; s <= kSteps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(kSteps);
        float y = t * 0.80f;
        float soriX = -0.095f * t * t;
        float rx = Lerp(0.044f, 0.036f, t);
        float rz = Lerp(0.025f, 0.021f, t);

        Col4 c = lacquer;
        if (t < 0.08f || t > 0.90f) {
            c = goldTrim;
            rx *= 1.07f;
            rz *= 1.07f;
        } else if (t > 0.22f && t < 0.36f) {
            c = cordRed;
            rx *= 1.10f;
            rz *= 1.10f;
        }

        RingSample rs;
        rs.vCoord = t;
        for (int i = 0; i < kSides; ++i) {
            float a = static_cast<float>(i) / static_cast<float>(kSides) * 2.0f * PI;
            rs.pts.push_back({soriX + std::cos(a) * rx, y, -std::sin(a) * rz});
            rs.cols.push_back(c);
        }
        rings.push_back(std::move(rs));
    }

    AddLoftedRings(mb, rings, true, true, true);
    return mb.Build();
}

// ============================================================================
// 3. SWEPT AERODYNAMIC FEATHERED JET WING FIN (Beveled Diamond Airfoil!)
// ============================================================================
// Origin (0,0,0) = hinge root; extends along +Y to 1.0u (scaled per feather!)
// Broad beveled airfoil lies in the YZ wing-fan plane (width along +/-Z, thin bevel along +/-X)!
Mesh BuildWingFeatherMesh() {
    MeshBuilder mb;
    constexpr int kSteps = 10;
    std::vector<RingSample> rings;

    const Col4 rootCol{226, 248, 255, 255}; // White-hot plasma core near thruster root
    const Col4 midCol { 92, 234, 255, 255}; // Vibrant cyber cyan-aqua body
    const Col4 tipCol {255, 114, 206, 255}; // Luminous neon pink feather tip!

    for (int s = 0; s <= kSteps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(kSteps);
        float y = t;
        // Graceful airfoil camber backward (-X) and broad feathered blade bulge in +/-Z tapering to razor tip!
        float camberX = -0.075f * std::sin(t * PI * 0.85f);
        float sweepZ  = -0.090f * std::sin(t * PI * 0.72f);
        float width   = std::sin(std::pow(t, 0.58f) * PI) * 0.175f + (1.0f - t) * 0.044f;
        float thick   = (1.0f - t * 0.82f) * 0.026f;
        width = std::max(width, 0.008f);
        thick = std::max(thick, 0.005f);

        Col4 cLead = (t < 0.45f) ? LerpCol(rootCol, midCol, t / 0.45f) : LerpCol(midCol, tipCol, (t - 0.45f) / 0.55f);
        Col4 cCore = LerpCol(rootCol, cLead, 0.55f);

        // 4-point beveled diamond airfoil (CCW around +Y: +X -> -Z -> -X -> +Z!)
        rings.push_back(RingSample{
            {
                {camberX + thick, y, sweepZ},                   // 0: Front bevel ridge (+X)
                {camberX,         y, sweepZ - width * 0.65f},   // 1: Swept trailing edge (-Z)
                {camberX - thick, y, sweepZ},                   // 2: Back bevel ridge (-X)
                {camberX,         y, sweepZ + width * 0.58f}    // 3: Leading airfoil edge (+Z)
            },
            {cCore, cLead, cCore, cLead},
            t
        });
    }

    AddLoftedRings(mb, rings, false, true, true);
    return mb.Build();
}

// ============================================================================
// 4. CYBER-VALKYRIE ENERGY CHAINSAW GUIDE BAR (Armored Rounded-Nose Bar!)
// ============================================================================
// Origin (0,0,0) = hand mount; extends forward along +Y to 0.50u
Mesh BuildChainsawBarMesh() {
    MeshBuilder mb;
    constexpr int kSteps = 10;
    std::vector<RingSample> rings;

    const Col4 shellPink {236,  64, 146, 255};
    const Col4 chromeEdge{228, 236, 248, 255};
    const Col4 railCyan  { 84, 232, 255, 255};

    for (int s = 0; s <= kSteps; ++s) {
        float t = static_cast<float>(s) / static_cast<float>(kSteps);
        float y = t * 0.48f;
        // Wide armored housing near wrist (t < 0.25), flat twin-rail bar, rounded nose at tip (t > 0.85)
        float nose = (t > 0.82f) ? std::sqrt(std::max(0.02f, 1.0f - ((t - 0.82f) / 0.18f) * ((t - 0.82f) / 0.18f))) : 1.0f;
        float halfH = (t < 0.22f ? Lerp(0.072f, 0.056f, t / 0.22f) : 0.052f) * nose;
        float halfW = (t < 0.22f ? Lerp(0.036f, 0.020f, t / 0.22f) : 0.017f) * std::max(0.45f, nose);

        Col4 edgeC = (t < 0.24f) ? shellPink : railCyan;
        Col4 faceC = (t < 0.24f) ? chromeEdge : Col4{68, 76, 98, 255};

        // 6-vertex beveled chainsaw bar cross-section (CCW around +Y)
        rings.push_back(RingSample{
            {
                { halfH,        y,  0.0f},
                { halfH * 0.65f, y, -halfW},
                {-halfH * 0.65f, y, -halfW},
                {-halfH,        y,  0.0f},
                {-halfH * 0.65f, y,  halfW},
                { halfH * 0.65f, y,  halfW}
            },
            {edgeC, faceC, faceC, edgeC, faceC, faceC},
            t
        });
    }

    AddLoftedRings(mb, rings, false, true, true);
    return mb.Build();
}

// ============================================================================
// 5. FACETED CRYSTAL MYSTIC CLAW (3-Prong Glowing Violet-Gold Claw!)
// ============================================================================
Mesh BuildMysticClawMesh() {
    MeshBuilder mb;
    const Col4 baseC{148,  44, 224, 255};
    const Col4 midC {224,  96, 255, 255};
    const Col4 tipC {255, 232, 255, 255};

    // 3 curved crystal talons fanned gently across Z
    for (int p = -1; p <= 1; ++p) {
        float zOff = static_cast<float>(p) * 0.042f;
        float len = (p == 0) ? 0.34f : 0.28f;
        float spreadZ = static_cast<float>(p) * 0.035f;
        constexpr int kSteps = 6;
        std::vector<RingSample> rings;
        for (int s = 0; s <= kSteps; ++s) {
            float t = static_cast<float>(s) / static_cast<float>(kSteps);
            float y = t * len;
            float curveX = 0.065f * t * t; // Hooks slightly inward like predator crystal claws!
            float cz = zOff + spreadZ * t;
            float r = Lerp(0.022f, 0.002f, t);
            Col4 c = (t < 0.55f) ? LerpCol(baseC, midC, t / 0.55f) : LerpCol(midC, tipC, (t - 0.55f) / 0.45f);
            rings.push_back(RingSample{
                {
                    {curveX + r * 1.4f, y, cz},
                    {curveX,            y, cz - r * 0.85f},
                    {curveX - r * 0.9f, y, cz},
                    {curveX,            y, cz + r * 0.85f}
                },
                {c, c, c, c},
                t
            });
        }
        AddLoftedRings(mb, rings, false, true, true);
    }
    return mb.Build();
}

// ============================================================================
// 6. 3D WAVY MULTI-FOLD DRAPED CAPE (Real Curved Fabric + Gold Hem Trim!)
// ============================================================================
// Origin (0,0,0) = top shoulder collar attachment; hangs down along -Y (0 -> -0.62u)
// and flares backward (-X) and outward (±Z) with 5 sinusoidal cloth folds!
Mesh BuildPleatedCapeMesh() {
    MeshBuilder mb;
    constexpr int kCols = 14;
    constexpr int kRows = 10;

    auto evalCape = [](float u, float v, float thicknessSign) -> V3 {
        // u in [-1..1] across width (Z), v in [0..1] from collar to bottom hem
        float halfW = Lerp(0.18f, 0.33f, std::pow(v, 0.78f));
        float z = u * halfW;
        float y = -v * 0.62f;
        // Graceful wrap around back shoulders + flared flowing tail + 3D sinusoidal pleats!
        float shoulderWrap = -0.065f * (1.0f - u * u) * (1.0f - v * 0.6f);
        float billow = -0.14f * std::pow(v, 1.35f);
        float pleat = std::sin(u * 4.5f * PI) * (0.012f + 0.026f * v);
        float x = shoulderWrap + billow + pleat + thicknessSign * 0.010f;
        return {x, y, z};
    };

    const Col4 mainCol{255, 255, 255, 255}; // Tinted cleanly by caller's cape color!
    const Col4 foldShade{218, 212, 224, 255};
    const Col4 goldHem{255, 232, 148, 255}; // Warm bright edge accent along bottom hem!

    auto sampleCol = [&](float u, float v) -> Col4 {
        if (v > 0.88f) return goldHem;
        float pleatShadow = 0.5f + 0.5f * std::sin(u * 4.5f * PI);
        return LerpCol(foldShade, mainCol, pleatShadow * 0.8f + 0.2f);
    };

    // Emit outer (-X facing) & inner (+X facing) cloth faces so cape has real 3D thickness from EVERY angle!
    for (int r = 0; r < kRows; ++r) {
        float v0 = static_cast<float>(r) / static_cast<float>(kRows);
        float v1 = static_cast<float>(r + 1) / static_cast<float>(kRows);
        for (int c = 0; c < kCols; ++c) {
            float u0 = -1.0f + 2.0f * static_cast<float>(c) / static_cast<float>(kCols);
            float u1 = -1.0f + 2.0f * static_cast<float>(c + 1) / static_cast<float>(kCols);

            // Outer back face (normal roughly -X)
            V3 b00 = evalCape(u0, v0, -1.0f);
            V3 b10 = evalCape(u1, v0, -1.0f);
            V3 b11 = evalCape(u1, v1, -1.0f);
            V3 b01 = evalCape(u0, v1, -1.0f);
            Col4 c00 = sampleCol(u0, v0), c10 = sampleCol(u1, v0);
            Col4 c11 = sampleCol(u1, v1), c01 = sampleCol(u0, v1);
            // (b00 -> b01 = -Y), (b00 -> b10 = +Z), Cross(-Y, +Z) = -X (outward back!)
            mb.AddFlatQuad(b00, b01, b11, b10, c00, c01, c11, c10,
                           (u0 + 1.0f) * 0.5f, v0, (u1 + 1.0f) * 0.5f, v1);

            // Inner front face (normal roughly +X, slightly warmer darker shade)
            V3 f00 = evalCape(u0, v0, +1.0f);
            V3 f10 = evalCape(u1, v0, +1.0f);
            V3 f11 = evalCape(u1, v1, +1.0f);
            V3 f01 = evalCape(u0, v1, +1.0f);
            Col4 ic0 = LerpCol({170, 160, 175, 255}, c00, 0.72f);
            Col4 ic1 = LerpCol({170, 160, 175, 255}, c11, 0.72f);
            mb.AddFlatQuad(f00, f10, f11, f01, ic0, ic0, ic1, ic1,
                           (u0 + 1.0f) * 0.5f, v0, (u1 + 1.0f) * 0.5f, v1);
        }
    }
    return mb.Build();
}

// ============================================================================
// 7. TIERED LACQUERED SAMURAI SODE SHOULDER ARMOR PLATE!
// ============================================================================
// Origin (0,0,0) = shoulder joint mount; curves outward (+Z) & drapes slightly down (-Y)
Mesh BuildSamuraiSodeMesh() {
    MeshBuilder mb;
    const Col4 crimson{196,  34,  44, 255};
    const Col4 gold   {248, 204,  84, 255};
    const Col4 darkLac{ 42,  32,  46, 255};

    // 3 overlapping curved armor lamellae tiers!
    for (int tier = 0; tier < 3; ++tier) {
        float yTop = 0.075f - tier * 0.056f;
        float yBot = yTop - 0.058f;
        float radTop = 0.115f + tier * 0.014f;
        float radBot = radTop + 0.018f;
        constexpr int kArc = 8;
        for (int i = 0; i < kArc; ++i) {
            float a0 = -0.95f + 1.90f * static_cast<float>(i) / static_cast<float>(kArc);
            float a1 = -0.95f + 1.90f * static_cast<float>(i + 1) / static_cast<float>(kArc);
            // Outer curved plate (+Z outward)
            V3 o00{std::sin(a0) * radTop, yTop, std::cos(a0) * radTop * 0.65f + 0.03f};
            V3 o10{std::sin(a1) * radTop, yTop, std::cos(a1) * radTop * 0.65f + 0.03f};
            V3 o11{std::sin(a1) * radBot, yBot, std::cos(a1) * radBot * 0.65f + 0.03f};
            V3 o01{std::sin(a0) * radBot, yBot, std::cos(a0) * radBot * 0.65f + 0.03f};
            Col4 plateC = (tier == 0) ? gold : ((i == 0 || i == kArc - 1) ? gold : crimson);
            // (o00->o10 = +X), (o00->o01 = -Y) -> Cross(+X, -Y) = -Z, so reverse for +Z outward!
            mb.AddFlatQuad(o00, o01, o11, o10, plateC, plateC, plateC, plateC);
            // Inner dark backing
            V3 i00{o00.x * 0.90f, yTop, o00.z - 0.016f};
            V3 i10{o10.x * 0.90f, yTop, o10.z - 0.016f};
            V3 i11{o11.x * 0.90f, yBot, o11.z - 0.016f};
            V3 i01{o01.x * 0.90f, yBot, o01.z - 0.016f};
            mb.AddFlatQuad(i00, i10, i11, i01, darkLac, darkLac, darkLac, darkLac);
        }
    }
    return mb.Build();
}

// ============================================================================
// 8. SCULPTED CREASED-CROWN & CURVED-BRIM ADVENTURER / COWBOY HAT!
// ============================================================================
// Origin (0,0,0) = hat base resting on head crown; curves cleanly around head
Mesh BuildSculptedHatMesh() {
    MeshBuilder mb;
    constexpr int kSlices = 28;
    const Col4 brimCol {235, 224, 212, 255}; // Light base tinted by caller's hat color!
    const Col4 crownCol{255, 248, 240, 255};
    const Col4 bandCol { 92,  66,  52, 255}; // Dark leather hatband baked cleanly in!

    // Radial profile from outer brim edge -> brim inner -> hatband -> crown side -> pinched center crease!
    struct ProfilePt {
        float rX;
        float rZ;
        float y;
        float brimDip; // Front/back dip vs side upturn!
        float crease;  // Classic adventurer crown center dent!
        Col4 col;
    };
    const ProfilePt prof[] = {
        {0.405f, 0.375f, 0.010f, 1.0f, 0.0f, brimCol},
        {0.412f, 0.382f, 0.026f, 1.0f, 0.0f, brimCol},
        {0.255f, 0.250f, 0.030f, 0.25f, 0.0f, brimCol},
        {0.250f, 0.246f, 0.034f, 0.1f, 0.0f, bandCol},
        {0.246f, 0.242f, 0.072f, 0.0f, 0.0f, bandCol},
        {0.236f, 0.232f, 0.076f, 0.0f, 0.0f, crownCol},
        {0.205f, 0.202f, 0.155f, 0.0f, 0.2f, crownCol},
        {0.150f, 0.145f, 0.195f, 0.0f, 0.7f, crownCol},
        {0.055f, 0.052f, 0.172f, 0.0f, 1.0f, crownCol}
    };

    std::vector<RingSample> rings;
    for (size_t k = 0; k < sizeof(prof) / sizeof(prof[0]); ++k) {
        RingSample rs;
        rs.vCoord = static_cast<float>(k) / 8.0f;
        for (int i = 0; i < kSlices; ++i) {
            float a = static_cast<float>(i) / static_cast<float>(kSlices) * 2.0f * PI;
            float ca = std::cos(a);
            float sa = std::sin(a);
            // Classic Indy/Cowboy curved brim: dips slightly down at front/back (ca^2), curves softly UP on sides (sa^2)!
            float brimWave = prof[k].brimDip * (-0.032f * ca * ca + 0.024f * sa * sa);
            // Pinch-front adventurer dent along top center ridge (sa near 0)!
            float dent = -prof[k].crease * 0.028f * (1.0f - sa * sa);
            float pinchZ = (prof[k].y > 0.10f && ca > 0.15f) ? (1.0f - 0.16f * ca) : 1.0f;
            rs.pts.push_back({ca * prof[k].rX, prof[k].y + brimWave + dent, -sa * prof[k].rZ * pinchZ});
            rs.cols.push_back(prof[k].col);
        }
        rings.push_back(std::move(rs));
    }

    AddLoftedRings(mb, rings, true, true, true);
    return mb.Build();
}

} // namespace trp::duel
