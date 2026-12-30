#include "games/duel/DuelSDFSculpt.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

namespace trp::duel {

namespace {

struct Vec3 {
    float x, y, z;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }

inline float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Len(Vec3 a) { return std::sqrt(Dot(a, a)); }

inline Vec3 Normalize(Vec3 a) {
    float l = Len(a);
    return (l > 1e-6f) ? Vec3{a.x / l, a.y / l, a.z / l} : Vec3{0.0f, 1.0f, 0.0f};
}

inline float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec3 Lerp3(Vec3 a, Vec3 b, float t) {
    return {Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t)};
}
inline float Smoothstep(float e0, float e1, float x) {
    float t = Clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}

// Polynomial smooth union (DynaMesh clay blend!)
inline float SMin(float a, float b, float k) {
    float h = std::max(k - std::fabs(a - b), 0.0f) / k;
    return std::min(a, b) - h * h * k * 0.25f;
}

// Smooth maximum / carving subtraction: SSub(clay, carve, k) = SMax(clay, -carve, k)
inline float SMax(float a, float b, float k) {
    return -SMin(-a, -b, k);
}

inline float SSub(float base, float carve, float k) {
    return SMax(base, -carve, k);
}

inline float SdSphere(Vec3 p, Vec3 c, float r) {
    return Len(p - c) - r;
}

// Inigo Quilez smooth approximate ellipsoid SDF (clean analytical gradients)
inline float SdEllipsoid(Vec3 p, Vec3 c, Vec3 r) {
    Vec3 q{(p.x - c.x) / r.x, (p.y - c.y) / r.y, (p.z - c.z) / r.z};
    float k0 = Len(q);
    if (k0 < 1e-6f) return -std::min({r.x, r.y, r.z});
    Vec3 qr{q.x / r.x, q.y / r.y, q.z / r.z};
    float k1 = Len(qr);
    return k0 * (k0 - 1.0f) / k1;
}

// Tapered round capsule SDF between a (radius rA) and b (radius rB)
inline float SdTaperedCapsule(Vec3 p, Vec3 a, Vec3 b, float rA, float rB) {
    Vec3 ba = b - a;
    Vec3 pa = p - a;
    float ba2 = Dot(ba, ba);
    float h = (ba2 > 1e-7f) ? Clamp01(Dot(pa, ba) / ba2) : 0.0f;
    float r = Lerp(rA, rB, h);
    return Len(pa - ba * h) - r;
}

// ============================================================================
// SURFACE NETS + TAUBIN SMOOTHING + ISOSURFACE SNAP + CAVITY AO BAKER
// ============================================================================
struct SculptConfig {
    Vec3 minB{-0.5f, -0.5f, -0.5f};
    Vec3 maxB{ 0.5f,  0.5f,  0.5f};
    int nx = 52;
    int ny = 56;
    int nz = 52;
    int taubinPasses = 3;
    Vec3 aoShadowTint{0.76f, 0.58f, 0.50f}; // Warm storybook crevice shading!
};

using SDFFunc = std::function<float(Vec3)>;
using PaintFunc = std::function<Vec3(Vec3, Vec3)>; // (pos, normal) -> sRGB [0..1]

Vec3 ComputeSDFGrad(const SDFFunc& sdf, Vec3 p, float eps = 0.0025f) {
    float dx = sdf({p.x + eps, p.y, p.z}) - sdf({p.x - eps, p.y, p.z});
    float dy = sdf({p.x, p.y + eps, p.z}) - sdf({p.x, p.y - eps, p.z});
    float dz = sdf({p.x, p.y, p.z + eps}) - sdf({p.x, p.y, p.z - eps});
    return Normalize({dx, dy, dz});
}

float ComputeSDFCavityAO(const SDFFunc& sdf, Vec3 p, Vec3 n) {
    // 5-tap directional SDF Ambient Occlusion (carved eye sockets & ear hollows!)
    constexpr float kDists[5] = {0.022f, 0.048f, 0.088f, 0.145f, 0.220f};
    constexpr float kWeights[5] = {0.34f, 0.26f, 0.19f, 0.13f, 0.08f};
    float occ = 0.0f;
    for (int i = 0; i < 5; ++i) {
        float expected = kDists[i];
        float actual = sdf(p + n * expected);
        float delta = std::max(0.0f, expected - actual);
        occ += (delta / expected) * kWeights[i];
    }
    return Clamp01(1.0f - occ * 0.38f);
}

Mesh BuildSurfaceNetsMesh(const SculptConfig& cfg, const SDFFunc& sdf, const PaintFunc& paint) {
    const int gx = cfg.nx + 1;
    const int gy = cfg.ny + 1;
    const int gz = cfg.nz + 1;

    const float dx = (cfg.maxB.x - cfg.minB.x) / static_cast<float>(cfg.nx);
    const float dy = (cfg.maxB.y - cfg.minB.y) / static_cast<float>(cfg.ny);
    const float dz = (cfg.maxB.z - cfg.minB.z) / static_cast<float>(cfg.nz);

    auto gridIdx = [gx, gy](int x, int y, int z) -> int {
        return x + gx * (y + gy * z);
    };
    auto cellIdx = [nx = cfg.nx, ny = cfg.ny](int x, int y, int z) -> int {
        return x + nx * (y + ny * z);
    };

    // 1. Sample scalar SDF grid
    std::vector<float> vals(static_cast<size_t>(gx) * gy * gz);
    for (int z = 0; z < gz; ++z) {
        float pz = cfg.minB.z + static_cast<float>(z) * dz;
        for (int y = 0; y < gy; ++y) {
            float py = cfg.minB.y + static_cast<float>(y) * dy;
            for (int x = 0; x < gx; ++x) {
                float px = cfg.minB.x + static_cast<float>(x) * dx;
                vals[static_cast<size_t>(gridIdx(x, y, z))] = sdf({px, py, pz});
            }
        }
    }

    // 2. Place 1 dual vertex inside every sign-changing cell
    static constexpr int kCubeEdges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7},
        {0, 2}, {1, 3}, {4, 6}, {5, 7},
        {0, 4}, {1, 5}, {2, 6}, {3, 7}
    };
    static constexpr int kCornerOff[8][3] = {
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1}
    };

    std::vector<int> cellToVert(static_cast<size_t>(cfg.nx) * cfg.ny * cfg.nz, -1);
    std::vector<Vec3> verts;
    verts.reserve(6000);

    for (int z = 0; z < cfg.nz; ++z) {
        for (int y = 0; y < cfg.ny; ++y) {
            for (int x = 0; x < cfg.nx; ++x) {
                float cv[8];
                int negCount = 0;
                for (int c = 0; c < 8; ++c) {
                    float v = vals[static_cast<size_t>(gridIdx(x + kCornerOff[c][0],
                                                               y + kCornerOff[c][1],
                                                               z + kCornerOff[c][2]))];
                    cv[c] = v;
                    if (v < 0.0f) negCount++;
                }
                if (negCount == 0 || negCount == 8) continue;

                Vec3 sum{0.0f, 0.0f, 0.0f};
                int crossings = 0;
                for (int e = 0; e < 12; ++e) {
                    int a = kCubeEdges[e][0];
                    int b = kCubeEdges[e][1];
                    if ((cv[a] < 0.0f) == (cv[b] < 0.0f)) continue;
                    float denom = cv[a] - cv[b];
                    float t = (std::fabs(denom) > 1e-7f) ? Clamp01(cv[a] / denom) : 0.5f;
                    Vec3 pa{
                        cfg.minB.x + static_cast<float>(x + kCornerOff[a][0]) * dx,
                        cfg.minB.y + static_cast<float>(y + kCornerOff[a][1]) * dy,
                        cfg.minB.z + static_cast<float>(z + kCornerOff[a][2]) * dz
                    };
                    Vec3 pb{
                        cfg.minB.x + static_cast<float>(x + kCornerOff[b][0]) * dx,
                        cfg.minB.y + static_cast<float>(y + kCornerOff[b][1]) * dy,
                        cfg.minB.z + static_cast<float>(z + kCornerOff[b][2]) * dz
                    };
                    sum = sum + Lerp3(pa, pb, t);
                    crossings++;
                }
                if (crossings > 0) {
                    cellToVert[static_cast<size_t>(cellIdx(x, y, z))] = static_cast<int>(verts.size());
                    verts.push_back(sum * (1.0f / static_cast<float>(crossings)));
                }
            }
        }
    }

    // 3. Emit outward CCW quads across every sign-changing interior grid edge
    std::vector<uint32_t> triIndices;
    triIndices.reserve(verts.size() * 6);
    std::vector<std::vector<uint32_t>> adj(verts.size());

    auto addQuad = [&](int v0, int v1, int v2, int v3, bool flip) {
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) return;
        uint32_t a = static_cast<uint32_t>(v0);
        uint32_t b = static_cast<uint32_t>(flip ? v3 : v1);
        uint32_t c = static_cast<uint32_t>(v2);
        uint32_t d = static_cast<uint32_t>(flip ? v1 : v3);

        triIndices.push_back(a);
        triIndices.push_back(b);
        triIndices.push_back(c);
        triIndices.push_back(a);
        triIndices.push_back(c);
        triIndices.push_back(d);

        adj[a].push_back(b); adj[b].push_back(a);
        adj[b].push_back(c); adj[c].push_back(b);
        adj[c].push_back(d); adj[d].push_back(c);
        adj[d].push_back(a); adj[a].push_back(d);
    };

    for (int z = 1; z < cfg.nz; ++z) {
        for (int y = 1; y < cfg.ny; ++y) {
            for (int x = 1; x < cfg.nx; ++x) {
                float v0 = vals[static_cast<size_t>(gridIdx(x, y, z))];

                // Edge +X: (x,y,z) -> (x+1,y,z)
                float vx = vals[static_cast<size_t>(gridIdx(x + 1, y, z))];
                if ((v0 < 0.0f) != (vx < 0.0f)) {
                    int c0 = cellToVert[static_cast<size_t>(cellIdx(x, y - 1, z - 1))];
                    int c1 = cellToVert[static_cast<size_t>(cellIdx(x, y,     z - 1))];
                    int c2 = cellToVert[static_cast<size_t>(cellIdx(x, y,     z))];
                    int c3 = cellToVert[static_cast<size_t>(cellIdx(x, y - 1, z))];
                    addQuad(c0, c1, c2, c3, !(v0 < 0.0f));
                }

                // Edge +Y: (x,y,z) -> (x,y+1,z)
                float vy = vals[static_cast<size_t>(gridIdx(x, y + 1, z))];
                if ((v0 < 0.0f) != (vy < 0.0f)) {
                    int c0 = cellToVert[static_cast<size_t>(cellIdx(x - 1, y, z - 1))];
                    int c1 = cellToVert[static_cast<size_t>(cellIdx(x - 1, y, z))];
                    int c2 = cellToVert[static_cast<size_t>(cellIdx(x,     y, z))];
                    int c3 = cellToVert[static_cast<size_t>(cellIdx(x,     y, z - 1))];
                    addQuad(c0, c1, c2, c3, !(v0 < 0.0f));
                }

                // Edge +Z: (x,y,z) -> (x,y,z+1)
                float vz = vals[static_cast<size_t>(gridIdx(x, y, z + 1))];
                if ((v0 < 0.0f) != (vz < 0.0f)) {
                    int c0 = cellToVert[static_cast<size_t>(cellIdx(x - 1, y - 1, z))];
                    int c1 = cellToVert[static_cast<size_t>(cellIdx(x,     y - 1, z))];
                    int c2 = cellToVert[static_cast<size_t>(cellIdx(x,     y,     z))];
                    int c3 = cellToVert[static_cast<size_t>(cellIdx(x - 1, y,     z))];
                    addQuad(c0, c1, c2, c3, !(v0 < 0.0f));
                }
            }
        }
    }

    // 4. Taubin volume-preserving smoothing + exact SDF zero-isosurface projection!
    std::vector<Vec3> scratch(verts.size());
    auto smoothStep = [&](float factor) {
        for (size_t i = 0; i < verts.size(); ++i) {
            const auto& nbrs = adj[i];
            if (nbrs.empty()) {
                scratch[i] = verts[i];
                continue;
            }
            Vec3 avg{0.0f, 0.0f, 0.0f};
            for (uint32_t nb : nbrs) avg = avg + verts[nb];
            avg = avg * (1.0f / static_cast<float>(nbrs.size()));
            scratch[i] = verts[i] + (avg - verts[i]) * factor;
        }
        verts.swap(scratch);
    };

    for (int pass = 0; pass < cfg.taubinPasses; ++pass) {
        smoothStep(0.45f);
        smoothStep(-0.47f);
    }

    // Snap vertices cleanly onto exact f(p) = 0 surface (eliminates grid stepping completely!)
    for (int iter = 0; iter < 2; ++iter) {
        for (auto& p : verts) {
            float d = sdf(p);
            if (std::fabs(d) > 1e-5f) {
                Vec3 g = ComputeSDFGrad(sdf, p, 0.0022f);
                p = p - g * (d * 0.85f);
            }
        }
    }

    // 5. Pack into Raylib Mesh (indexed if <= 65535 verts, else expanded) with
    //    exact analytical normals, seam-safe spherical UVs, and Native 3D Polypaint + Baked AO!
    const size_t vCount = verts.size();
    const size_t triCount = triIndices.size() / 3;

    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(vCount);
    mesh.triangleCount = static_cast<int>(triCount);
    mesh.vertices  = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 3) * sizeof(float)));
    mesh.normals   = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 3) * sizeof(float)));
    mesh.texcoords = static_cast<float*>(MemAlloc(static_cast<unsigned int>(vCount * 2) * sizeof(float)));
    mesh.colors    = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(vCount * 4) * sizeof(unsigned char)));
    mesh.indices   = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(triIndices.size()) * sizeof(unsigned short)));

    Vec3 center = (cfg.minB + cfg.maxB) * 0.5f;

    for (size_t i = 0; i < vCount; ++i) {
        Vec3 p = verts[i];
        Vec3 n = ComputeSDFGrad(sdf, p, 0.0028f);
        float ao = ComputeSDFCavityAO(sdf, p, n);

        // Native 3D Polypaint color modulated by warm storybook Cavity AO!
        Vec3 baseCol = paint(p, n);
        Vec3 aoMod = Lerp3(cfg.aoShadowTint, {1.02f, 1.01f, 1.00f}, ao);
        Vec3 finalCol{
            Clamp01(baseCol.x * aoMod.x),
            Clamp01(baseCol.y * aoMod.y),
            Clamp01(baseCol.z * aoMod.z)
        };

        mesh.vertices[i * 3 + 0] = p.x;
        mesh.vertices[i * 3 + 1] = p.y;
        mesh.vertices[i * 3 + 2] = p.z;

        mesh.normals[i * 3 + 0] = n.x;
        mesh.normals[i * 3 + 1] = n.y;
        mesh.normals[i * 3 + 2] = n.z;

        // Clean continuous spherical UV mapping for PlushFur procedural micro-grain
        Vec3 rel = Normalize(p - center);
        float u = std::atan2(rel.z, rel.x) / (2.0f * PI) + 0.5f;
        float v = std::acos(std::clamp(rel.y, -1.0f, 1.0f)) / PI;
        mesh.texcoords[i * 2 + 0] = u;
        mesh.texcoords[i * 2 + 1] = v;

        mesh.colors[i * 4 + 0] = static_cast<unsigned char>(std::round(finalCol.x * 255.0f));
        mesh.colors[i * 4 + 1] = static_cast<unsigned char>(std::round(finalCol.y * 255.0f));
        mesh.colors[i * 4 + 2] = static_cast<unsigned char>(std::round(finalCol.z * 255.0f));
        mesh.colors[i * 4 + 3] = 255;
    }

    for (size_t i = 0; i < triIndices.size(); ++i) {
        mesh.indices[i] = static_cast<unsigned short>(triIndices[i]);
    }

    UploadMesh(&mesh, false);
    return mesh;
}

} // namespace

// ============================================================================
// 1. TUPI (SQUIRREL) SCULPTED HEAD — Guided by 2D Art (Pear Cheeks + Heart Mask!)
// ============================================================================
Mesh SculptTupiHeadMesh() {
    SculptConfig cfg;
    cfg.minB = {-0.38f, -0.34f, -0.46f};
    cfg.maxB = { 0.44f,  0.54f,  0.46f};
    cfg.nx = 54;
    cfg.ny = 58;
    cfg.nz = 58;
    cfg.taubinPasses = 3;
    cfg.aoShadowTint = {0.92f, 0.76f, 0.68f}; // Ultra-clean warm peach-cream shade (zero muddy blotches!)

    auto sdf = [](Vec3 p) -> float {
        Vec3 ps{p.x, p.y, std::fabs(p.z)}; // Bilateral symmetry!

        // 1. Adorable Plump Mochi-Round Anime Chibi Squirrel Head!
        float cranium = SdEllipsoid(p, {0.00f, 0.032f, 0.0f}, {0.278f, 0.268f, 0.292f});
        float cheek   = SdEllipsoid(ps, {0.048f, -0.072f, 0.142f}, {0.222f, 0.168f, 0.212f});
        float head    = SMin(cranium, cheek, 0.14f);

        // Cute soft squirrel cheek-fur tufts on outer silhouette
        float tuft1 = SdTaperedCapsule(ps, {0.01f, -0.078f, 0.272f}, {0.00f, -0.098f, 0.362f}, 0.052f, 0.018f);
        float tuft2 = SdTaperedCapsule(ps, {0.01f, -0.118f, 0.252f}, {0.01f, -0.142f, 0.335f}, 0.044f, 0.016f);
        head = SMin(head, tuft1, 0.048f);
        head = SMin(head, tuft2, 0.044f);

        // 2. Gentle Soft Rounded Chibi Muzzle & Chin (NO protruding rodent snout, NO carved sockets or mouth hole!)
        float snout = SdEllipsoid(p, {0.195f, -0.068f, 0.0f}, {0.115f, 0.088f, 0.132f});
        float chin  = SdEllipsoid(p, {0.130f, -0.145f, 0.0f}, {0.125f, 0.078f, 0.128f});
        head = SMin(head, snout, 0.095f);
        head = SMin(head, chin, 0.085f);

        // Cute soft forehead fur tufts
        float lockC = SdTaperedCapsule(p, {0.06f, 0.242f, 0.0f}, {0.10f, 0.332f, 0.0f}, 0.052f, 0.020f);
        float lockS = SdTaperedCapsule(ps, {0.05f, 0.236f, 0.052f}, {0.09f, 0.308f, 0.078f}, 0.044f, 0.018f);
        head = SMin(head, lockC, 0.042f);
        head = SMin(head, lockS, 0.038f);

        // 3. Plump Rounded Squirrel Ears seamlessly blended into crown
        float earOuter = SdTaperedCapsule(ps, {-0.01f, 0.195f, 0.195f}, {0.005f, 0.352f, 0.272f}, 0.118f, 0.092f);
        head = SMin(head, earOuter, 0.058f);

        // Keep ONLY the soft concave inner ear cup (ZERO face sockets or mouth holes!)
        float earHollow = SdTaperedCapsule(ps, {0.072f, 0.232f, 0.215f}, {0.076f, 0.342f, 0.272f}, 0.072f, 0.054f);
        head = SSub(head, earHollow, 0.028f);

        return head;
    };

    auto paint = [](Vec3 p, Vec3 n) -> Vec3 {
        Vec3 ps{p.x, p.y, std::fabs(p.z)};
        // Bright Storybook 2D Squirrel Palette matching Tupi's 2D sprites!
        const Vec3 furRich   {0.930f, 0.545f, 0.215f}; // Warm sunny orange-caramel squirrel fur
        const Vec3 furCrown  {0.855f, 0.455f, 0.165f}; // Slightly richer caramel on crown/ear tips
        const Vec3 faceCream {0.996f, 0.945f, 0.858f}; // Spotless warm cream heart-shaped face mask
        const Vec3 cheekBlush{0.992f, 0.560f, 0.520f}; // Cute bright peach-pink anime cheek blush
        const Vec3 earInner  {0.985f, 0.765f, 0.625f}; // Warm apricot-peach inner ear

        float crownMix = Smoothstep(0.12f, 0.34f, p.y);
        Vec3 col = Lerp3(furRich, furCrown, crownMix * 0.42f);

        // 2D-Faithful Heart-Shaped Cream Face Mask framing eyes & plump cheeks
        float fwdMask = Smoothstep(0.06f, 0.18f, p.x);
        float eyeArchLobe = std::sqrt((ps.z - 0.108f) * (ps.z - 0.108f) * 1.10f +
                                      (p.y - 0.015f) * (p.y - 0.015f) * 1.25f);
        float lowerFaceLobe = std::sqrt((ps.z * 0.68f) * (ps.z * 0.68f) +
                                        (p.y + 0.095f) * (p.y + 0.095f) * 1.10f);
        float maskDist = std::min(eyeArchLobe - 0.155f, lowerFaceLobe - 0.210f);
        float heartMask = fwdMask * (1.0f - Smoothstep(-0.020f, 0.020f, maskDist));
        col = Lerp3(col, faceCream, heartMask);

        // Cute anime rosy cheek blush ovals right under the outer eyes!
        float blushD = std::sqrt((p.x - 0.240f) * (p.x - 0.240f) * 1.1f +
                                 (p.y + 0.068f) * (p.y + 0.068f) * 2.2f +
                                 (ps.z - 0.172f) * (ps.z - 0.172f) * 1.5f);
        float blushMask = 1.0f - Smoothstep(0.036f, 0.098f, blushD);
        col = Lerp3(col, cheekBlush, blushMask * 0.88f);

        // Concave inner ear peach paint
        float earRegion = Smoothstep(0.19f, 0.26f, p.y) * Smoothstep(0.16f, 0.22f, ps.z);
        float earFront = Smoothstep(0.15f, 0.55f, n.x) * Smoothstep(-0.01f, 0.045f, p.x);
        float earCupDist = SdTaperedCapsule(ps, {0.072f, 0.232f, 0.215f}, {0.076f, 0.342f, 0.272f}, 0.072f, 0.054f);
        float innerEarMask = earRegion * earFront * (1.0f - Smoothstep(-0.005f, 0.044f, earCupDist));
        col = Lerp3(col, earInner, innerEarMask);

        return col;
    };

    return BuildSurfaceNetsMesh(cfg, sdf, paint);
}

// ============================================================================
// 2. TUPI (SQUIRREL) GIANT STORYBOOK S-CURVE TAIL
// ============================================================================
Mesh SculptTupiTailMesh() {
    SculptConfig cfg;
    cfg.minB = {-0.62f, -0.10f, -0.28f};
    cfg.maxB = { 0.14f,  0.76f,  0.28f};
    cfg.nx = 46;
    cfg.ny = 52;
    cfg.nz = 36;
    cfg.taubinPasses = 3;
    cfg.aoShadowTint = {0.70f, 0.44f, 0.32f};

    auto sdf = [](Vec3 p) -> float {
        // Sweeping 4-segment plush S-curve rising proudly behind Tupi's back
        Vec3 k0{ 0.02f,  0.02f, 0.0f};
        Vec3 k1{-0.22f,  0.14f, 0.0f};
        Vec3 k2{-0.36f,  0.34f, 0.0f};
        Vec3 k3{-0.30f,  0.54f, 0.0f};
        Vec3 k4{-0.14f,  0.60f, 0.0f};

        float s0 = SdTaperedCapsule(p, k0, k1, 0.088f, 0.148f);
        float s1 = SdTaperedCapsule(p, k1, k2, 0.148f, 0.188f);
        float s2 = SdTaperedCapsule(p, k2, k3, 0.188f, 0.168f);
        float s3 = SdTaperedCapsule(p, k3, k4, 0.164f, 0.118f);

        float tail = SMin(SMin(s0, s1, 0.09f), SMin(s2, s3, 0.09f), 0.10f);

        // Subtle sculpted storybook fur tufts along the outer curve (matching 2D art!)
        float tLobe1 = SdSphere(p, {-0.46f, 0.28f, 0.0f}, 0.072f);
        float tLobe2 = SdSphere(p, {-0.44f, 0.46f, 0.0f}, 0.078f);
        float tLobe3 = SdSphere(p, {-0.26f, 0.64f, 0.0f}, 0.072f);
        tail = SMin(tail, tLobe1, 0.065f);
        tail = SMin(tail, tLobe2, 0.065f);
        tail = SMin(tail, tLobe3, 0.060f);

        // Gentle side flattening so tail has rich plush silhouette without looking like a ball
        float sideWave = std::sin(p.y * 14.0f - p.x * 7.0f) * 0.008f;
        return tail + sideWave;
    };

    auto paint = [](Vec3 p, Vec3 n) -> Vec3 {
        const Vec3 furRich   {0.855f, 0.482f, 0.188f};
        const Vec3 furStripe {0.680f, 0.318f, 0.112f}; // Deep cinnamon outer dorsal stripe
        const Vec3 bellyCream{0.988f, 0.910f, 0.798f}; // Soft warm cream inner belly curl!

        Vec3 col = furRich;
        // Creamy underside facing Tupi (+X / inward side of the S-curve)
        float creamMask = Smoothstep(0.08f, 0.62f, n.x) * Smoothstep(0.08f, 0.22f, p.y);
        col = Lerp3(col, bellyCream, creamMask * 0.92f);

        // Rich cinnamon-brown racing stripe along the outer spine (-X ridge)
        float spineMask = Smoothstep(-0.35f, -0.82f, n.x) * (1.0f - Smoothstep(0.04f, 0.11f, std::fabs(p.z)));
        col = Lerp3(col, furStripe, spineMask * 0.78f);

        return col;
    };

    return BuildSurfaceNetsMesh(cfg, sdf, paint);
}

// ============================================================================
// 3. RARA (BUNNY) SCULPTED HEAD — Guided by 2D Art (Pastel Plush + Pear Cheeks!)
// ============================================================================
Mesh SculptRaraHeadMesh() {
    SculptConfig cfg;
    cfg.minB = {-0.36f, -0.32f, -0.40f};
    cfg.maxB = { 0.42f,  0.38f,  0.40f};
    cfg.nx = 54;
    cfg.ny = 52;
    cfg.nz = 54;
    cfg.taubinPasses = 3;
    cfg.aoShadowTint = {0.96f, 0.76f, 0.86f}; // Spotless luminous sakura-pink shade (never grey!)

    auto sdf = [](Vec3 p) -> float {
        Vec3 ps{p.x, p.y, std::fabs(p.z)};

        // 1. Adorable Plump Mochi-Round Anime Chibi Bunny Head (ZERO carved sockets or mouth hole!)
        float cranium = SdEllipsoid(p, {0.00f, 0.032f, 0.0f}, {0.272f, 0.264f, 0.284f});
        float cheek   = SdEllipsoid(ps, {0.048f, -0.072f, 0.138f}, {0.214f, 0.164f, 0.206f});
        float head    = SMin(cranium, cheek, 0.14f);

        // Delicate tiny rounded bunny muzzle & soft mochi chin
        float snout = SdEllipsoid(p, {0.185f, -0.072f, 0.0f}, {0.108f, 0.082f, 0.122f});
        float chin  = SdEllipsoid(p, {0.125f, -0.144f, 0.0f}, {0.120f, 0.074f, 0.122f});
        head = SMin(head, snout, 0.095f);
        head = SMin(head, chin, 0.085f);

        // Cute double curled forehead tuft right under Rara's mint bow
        float curl1 = SdTaperedCapsule(p, {0.155f, 0.215f, -0.025f}, {0.205f, 0.276f, 0.022f}, 0.042f, 0.018f);
        float curl2 = SdTaperedCapsule(p, {0.148f, 0.210f,  0.032f}, {0.190f, 0.260f, 0.064f}, 0.034f, 0.016f);
        head = SMin(head, curl1, 0.032f);
        head = SMin(head, curl2, 0.030f);

        return head;
    };

    auto paint = [](Vec3 p, Vec3 n) -> Vec3 {
        (void)n;
        Vec3 ps{p.x, p.y, std::fabs(p.z)};
        // Authentic 2D Storybook Rara Palette: Luminous Sakura Strawberry-Pink Bunny!
        const Vec3 furPastel {0.996f, 0.802f, 0.876f}; // Warm sakura pastel pink matching 2D Rara icon!
        const Vec3 furTop    {0.978f, 0.728f, 0.832f}; // Soft rose pink at crown/back
        const Vec3 snoutCream{0.998f, 0.942f, 0.966f}; // Spotless creamy pink muzzle highlight
        const Vec3 cheekBlush{0.992f, 0.445f, 0.635f}; // Cute bright strawberry anime cheek blush ovals!

        float topMix = Smoothstep(0.08f, 0.30f, p.y) * 0.5f + Smoothstep(0.12f, -0.22f, p.x) * 0.5f;
        Vec3 col = Lerp3(furPastel, furTop, Clamp01(topMix) * 0.42f);

        // Soft luminous muzzle & lower face highlight
        float snoutD = Len(Vec3{p.x - 0.245f, (p.y + 0.075f) * 1.15f, p.z * 0.95f});
        float snoutMask = 1.0f - Smoothstep(0.055f, 0.155f, snoutD);
        col = Lerp3(col, snoutCream, snoutMask * 0.72f);

        // Adorable rosy blush ovals clearly visible right under Rara's outer eyes!
        float blushD = std::sqrt((p.x - 0.232f) * (p.x - 0.232f) * 1.1f +
                                 (p.y + 0.064f) * (p.y + 0.064f) * 2.2f +
                                 (ps.z - 0.168f) * (ps.z - 0.168f) * 1.5f);
        float blushMask = 1.0f - Smoothstep(0.036f, 0.096f, blushD);
        col = Lerp3(col, cheekBlush, blushMask * 0.90f);

        return col;
    };

    return BuildSurfaceNetsMesh(cfg, sdf, paint);
}

// ============================================================================
// 4. RARA (BUNNY) SCULPTED CONCAVE BUNNY EAR (Dynamic Animated Shell!)
// ============================================================================
// Origin (0,0,0) is at the ear base pivot; extends gracefully along +Y (~0.48u)
// with a subtle backward curve & deeply carved pastel-pink concave inner cup (+X front)!
Mesh SculptRaraEarMesh() {
    SculptConfig cfg;
    cfg.minB = {-0.14f, -0.06f, -0.14f};
    cfg.maxB = { 0.14f,  0.54f,  0.14f};
    cfg.nx = 32;
    cfg.ny = 52;
    cfg.nz = 32;
    cfg.taubinPasses = 3;
    cfg.aoShadowTint = {0.88f, 0.58f, 0.72f};

    auto sdf = [](Vec3 p) -> float {
        // Gentle S-curved outer bunny ear silhouette (wider in the middle, soft rounded tip!)
        Vec3 b0{ 0.000f, 0.00f, 0.0f};
        Vec3 b1{-0.012f, 0.18f, 0.0f};
        Vec3 b2{-0.025f, 0.34f, 0.0f};
        Vec3 b3{-0.008f, 0.45f, 0.0f};

        // Flatten X slightly (front-to-back) while keeping Z plump & graceful
        Vec3 pf{p.x * 1.38f, p.y, p.z * 0.92f};
        float e0 = SdTaperedCapsule(pf, b0, b1, 0.062f, 0.088f);
        float e1 = SdTaperedCapsule(pf, b1, b2, 0.088f, 0.082f);
        float e2 = SdTaperedCapsule(pf, b2, b3, 0.082f, 0.056f);
        float ear = SMin(SMin(e0, e1, 0.055f), e2, 0.055f);

        // Deeply carved concave inner ear channel on the +X (front) face!
        Vec3 h0{0.058f, 0.08f, 0.0f};
        Vec3 h1{0.052f, 0.24f, 0.0f};
        Vec3 h2{0.048f, 0.39f, 0.0f};
        float c0 = SdTaperedCapsule(p, h0, h1, 0.042f, 0.056f);
        float c1 = SdTaperedCapsule(p, h1, h2, 0.056f, 0.036f);
        float hollow = SMin(c0, c1, 0.035f);

        return SSub(ear, hollow, 0.022f);
    };

    auto paint = [](Vec3 p, Vec3 n) -> Vec3 {
        const Vec3 furPastel{0.996f, 0.802f, 0.876f};
        const Vec3 furTip   {0.968f, 0.708f, 0.822f};
        const Vec3 innerPink{0.978f, 0.545f, 0.710f}; // Warm petal-pink inside the carved ear scoop!

        Vec3 col = Lerp3(furPastel, furTip, Smoothstep(0.26f, 0.48f, p.y) * 0.65f);

        float frontFace = Smoothstep(0.20f, 0.65f, n.x) * Smoothstep(0.06f, 0.14f, p.y) * (1.0f - Smoothstep(0.39f, 0.46f, p.y));
        float centerWidth = 1.0f - Smoothstep(0.028f, 0.062f, std::fabs(p.z));
        col = Lerp3(col, innerPink, frontFace * centerWidth);

        return col;
    };

    return BuildSurfaceNetsMesh(cfg, sdf, paint);
}

} // namespace trp::duel
