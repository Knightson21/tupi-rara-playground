#include "games/duel/DuelPBR.hpp"

#include <algorithm>
#include <cmath>

namespace trp::duel {

namespace {

constexpr const char* PBR_VS_330 = R"(
#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexColor;

uniform mat4 mvp;
uniform mat4 matModel;

out vec3 fragPos;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragColor;

void main() {
    vec4 worldPos = matModel * vec4(vertexPosition, 1.0);
    fragPos = worldPos.xyz;
    fragTexCoord = vertexTexCoord;
    mat3 normalMat = transpose(inverse(mat3(matModel)));
    fragNormal = normalize(normalMat * vertexNormal);
    fragColor = vertexColor;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

constexpr const char* PBR_FS_330 = R"(
#version 330
in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;

uniform vec4 colDiffuse;

uniform vec3 uViewPos;
uniform vec3 uKeyDir;
uniform vec3 uKeyColor;
uniform vec3 uRimDir;
uniform vec3 uRimColor;
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;

uniform vec3 uImpactPos;
uniform vec3 uImpactColor;
uniform float uImpactIntensity;

uniform vec4 uMatParams; // x: roughness, y: metallic, z: sssStrength, w: sheenOrEmissive
uniform int uMatType;
uniform int uShadowPass;
uniform float uTime;

out vec4 finalColor;

const float PI = 3.14159265359;

// Fast 2D UV-anchored procedural noise (ZERO world-space swimming during skeletal animation!)
float Hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float ValueNoise2D(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = Hash21(i);
    float b = Hash21(i + vec2(1.0, 0.0));
    float c = Hash21(i + vec2(0.0, 1.0));
    float d = Hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// Compute screen-space UV Tangent & Bitangent (TBN) in GLSL 330 — 100% NaN-proof even on flat cylinder caps!
bool ComputeUVTangentBasis(vec3 N, vec3 pos, vec2 uv, out vec3 T, out vec3 B) {
    vec3 dp1 = dFdx(pos);
    vec3 dp2 = dFdy(pos);
    vec2 duv1 = dFdx(uv);
    vec2 duv2 = dFdy(uv);

    float uvEnergy = dot(duv1, duv1) + dot(duv2, duv2);
    vec3 dp2perp = cross(dp2, N);
    vec3 dp1perp = cross(N, dp1);
    vec3 rawT = dp2perp * duv1.x + dp1perp * duv2.x;
    vec3 rawB = dp2perp * duv1.y + dp1perp * duv2.y;
    float lenT = dot(rawT, rawT);
    float lenB = dot(rawB, rawB);

    if (uvEnergy < 1e-8 || lenT < 1e-10 || lenB < 1e-10) {
        vec3 up = (abs(N.y) < 0.98) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        T = normalize(cross(up, N));
        B = normalize(cross(N, T));
        return false;
    }

    float invmax = inversesqrt(max(lenT, lenB));
    T = normalize(rawT * invmax);
    B = normalize(rawB * invmax);
    return true;
}

// Cook-Torrance GGX Microfacet PBR functions (strictly energy conserving!)
float DistributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;
    float denom = (NdotH2 * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 0.0001);
}

float GeometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

float GeometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    float NdotV = max(dot(N, V), 0.0);
    float NdotL = max(dot(N, L), 0.0);
    return GeometrySchlickGGX(NdotV, roughness) * GeometrySchlickGGX(NdotL, roughness);
}

vec3 FresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 FresnelSchlickRoughness(float cosTheta, vec3 F0, float roughness) {
    return F0 + (max(vec3(1.0 - roughness), F0) - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

vec3 EvalEnvironmentIBL(vec3 R, vec3 skyCol, vec3 groundCol, vec3 keyDir, vec3 keyCol, float roughness) {
    float upMask = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 horizonCol = mix(groundCol, skyCol, 0.52) * 1.10;
    vec3 env = mix(groundCol * 0.65, mix(horizonCol, skyCol * 1.08, smoothstep(0.45, 0.94, upMask)), smoothstep(0.18, 0.65, upMask));
    float sunDot = max(dot(R, keyDir), 0.0);
    float sunPow = mix(96.0, 4.0, roughness * roughness);
    env += keyCol * pow(sunDot, sunPow) * mix(0.55, 0.04, roughness);
    return env;
}

vec3 ACESFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

vec3 EvalDirectionalLight(vec3 N, vec3 T, vec3 B, vec3 V, vec3 L, vec3 radiance, vec3 albedo,
                          float roughness, float metallic, float sssStrength,
                          float fabricSheen, int matType, vec3 F0) {
    vec3 H = normalize(V + L);
    float NdotL = max(dot(N, L), 0.0);
    float NdotV = max(dot(N, V), 0.001);

    // Cook-Torrance Specular
    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    vec3 F = FresnelSchlick(max(dot(H, V), 0.0), F0);
    vec3 specular = (NDF * G * F) / max(4.0 * NdotV * max(NdotL, 0.001), 0.001);

    // Human Skin: restrained dual-lobe organic specular (NEVER plastic/waxy!)
    if (matType == 1) {
        float NDF2 = DistributionGGX(N, H, clamp(roughness * 0.68, 0.30, 0.62));
        specular = (specular * 0.72 + (NDF2 * G * F) / max(4.0 * NdotV * max(NdotL, 0.001), 0.001) * 0.28) * 0.62;
    }
    // Hair: UV-aligned Kajiya-Kay Anisotropic Specular scaled by hair albedo (keeps dark hair rich, NEVER silver!)
    else if (matType == 5) {
        vec3 strandDir = normalize(B + N * 0.14);
        float BdotH = dot(strandDir, H);
        float sinBH = sqrt(max(1.0 - BdotH * BdotH, 0.0));
        float primaryBand = pow(sinBH, 54.0) * 0.14;
        vec3 strandDir2 = normalize(B - N * 0.12);
        float BdotH2 = dot(strandDir2, H);
        float sinBH2 = sqrt(max(1.0 - BdotH2 * BdotH2, 0.0));
        float secondaryBand = pow(sinBH2, 18.0) * 0.08;
        vec3 tintSpec = mix(albedo * 1.45 + vec3(0.03), vec3(0.65), 0.18);
        vec3 hairSpec = tintSpec * primaryBand + (albedo * 0.85 + vec3(0.02)) * secondaryBand;
        specular = mix(specular * 0.18, hairSpec, 0.82);
    }

    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    vec3 diffuse = kD * albedo / PI;

    vec3 direct = (diffuse + specular) * radiance * NdotL;

    // Pre-integrated warm Subsurface Scattering across human skin terminator!
    if (sssStrength > 0.001) {
        float rawNdotL = dot(N, L);
        float wrap = clamp((rawNdotL + 0.50) / 1.50, 0.0, 1.0);
        float sssBand = smoothstep(-0.38, 0.14, rawNdotL) * (1.0 - smoothstep(0.10, 0.65, rawNdotL));
        vec3 sssTint = vec3(0.96, 0.30, 0.18);
        direct += (albedo / PI) * sssTint * radiance * (sssBand * 0.52 + max(wrap - NdotL, 0.0) * 0.30) * sssStrength;
        // Subtle warm translucent rim through ears & nose
        float backGlow = pow(clamp(dot(V, -L + N * 0.35), 0.0, 1.0), 3.0) * (1.0 - NdotV);
        direct += albedo * sssTint * radiance * backGlow * 0.22 * sssStrength;
    }

    // Woven fabric Charlie grazing microfiber sheen (gives cotton/silk real tactile textile feel!)
    if ((matType == 2 || matType == 13) && fabricSheen > 0.001) {
        float grazing = pow(1.0 - NdotV, 3.2);
        direct += mix(albedo, vec3(1.0), 0.30) * radiance * grazing * (0.22 + 0.78 * NdotL) * fabricSheen * 0.24;
    }

    // Stylized Plush Fur (Party Animals / Mario Odyssey velvet): Charlie inverted-Gaussian rim-fuzz + soft warm wrap!
    if (matType == 12 && fabricSheen > 0.001) {
        float sinTheta = sqrt(max(1.0 - NdotV * NdotV, 0.0));
        float charlieSheen = pow(sinTheta, 2.2) * (0.45 + 0.55 * (1.0 - NdotV));
        vec3 fuzzTint = mix(albedo * 1.48, vec3(1.0, 0.95, 0.89), 0.34);
        // Soft plush wrapped diffuse keeps shadows warm & velvety instead of harsh clay!
        float rawNL = dot(N, L);
        float softWrap = clamp((rawNL + 0.42) / 1.42, 0.0, 1.0);
        vec3 wrapTint = mix(albedo * vec3(1.12, 0.92, 0.86), albedo, 0.45);
        direct += (wrapTint / PI) * radiance * max(softWrap - NdotL, 0.0) * 0.42;
        direct += fuzzTint * radiance * charlieSheen * (0.34 + 0.66 * softWrap) * fabricSheen * 0.36;
    }

    return direct;
}

void main() {
    if (uShadowPass == 1) {
        finalColor = vec4(0.05, 0.04, 0.10, 0.20);
        return;
    }

    vec3 N0 = normalize(fragNormal);
    vec3 V = normalize(uViewPos - fragPos);
    vec3 T, B;
    bool hasValidUV = ComputeUVTangentBasis(N0, fragPos, fragTexCoord, T, B);

    // Linearize sRGB albedo + baked vertex AO / anatomical sculpt shading
    vec3 rawCol = clamp(colDiffuse.rgb * fragColor.rgb, 0.0, 1.25);
    vec3 albedo = pow(max(rawCol, vec3(0.001)), vec3(2.2));
    float alpha = colDiffuse.a * fragColor.a;

    float roughness = clamp(uMatParams.x, 0.06, 0.98);
    float metallic = clamp(uMatParams.y, 0.0, 1.0);
    float rawParamZ = uMatParams.z;
    float sssStrength = (uMatType == 13) ? 0.0 : clamp(rawParamZ, 0.0, 1.0);
    float sheenOrEmissive = uMatParams.w;

    // UV-ANCHORED PROCEDURAL NORMAL BUMP & MICRO-DETAIL (Zero world-space swimming & zero NaN!)
    vec3 N = N0;
    vec2 uv = fragTexCoord;

    if (uMatType == 6) {
        // HDR Emissive Energy (Chainsaws, Reactor Cores, Thruster Feathers)
        float NdotV_e = max(dot(N0, V), 0.001);
        float fres = pow(1.0 - NdotV_e, 2.2);
        vec3 glow = albedo * (sheenOrEmissive + fres * 1.40) + vec3(0.24) * fres;
        vec3 mapped = ACESFilm(glow);
        finalColor = vec4(pow(mapped, vec3(1.0 / 2.2)), alpha);
        return;
    }

    if (hasValidUV) {
        if (uMatType == 2) {
            float twU = sin((uv.x * 90.0 + uv.y * 45.0) * PI);
            float twV = sin((uv.y * 90.0 - uv.x * 45.0) * PI);
            float clothNoise = ValueNoise2D(uv * 28.0);
            N = normalize(N0 + T * (twU * 0.055) + B * (twV * 0.055));
            albedo *= (0.94 + 0.08 * clothNoise + 0.025 * twU * twV);
            roughness = clamp(roughness + (clothNoise - 0.5) * 0.08, 0.64, 0.96);
        } else if (uMatType == 1) {
            float p0 = ValueNoise2D(uv * 68.0);
            float p1 = ValueNoise2D(uv * 68.0 + vec2(0.08, 0.0));
            float p2 = ValueNoise2D(uv * 68.0 + vec2(0.0, 0.08));
            N = normalize(N0 + T * ((p1 - p0) * 0.09) + B * ((p2 - p0) * 0.09));
            roughness = clamp(roughness + (p0 - 0.5) * 0.10, 0.46, 0.72);
        } else if (uMatType == 3) {
            float g0 = ValueNoise2D(uv * 48.0);
            float g1 = ValueNoise2D(uv * 48.0 + vec2(0.10, 0.0));
            float g2 = ValueNoise2D(uv * 48.0 + vec2(0.0, 0.10));
            N = normalize(N0 + T * ((g1 - g0) * 0.22) + B * ((g2 - g0) * 0.22));
            roughness = clamp(roughness + (g0 - 0.5) * 0.14, 0.22, 0.54);
            albedo *= (0.94 + 0.10 * g0);
        } else if (uMatType == 4) {
            float m0 = ValueNoise2D(vec2(uv.x * 72.0, uv.y * 10.0));
            float m1 = ValueNoise2D(vec2(uv.x * 72.0 + 0.15, uv.y * 10.0));
            N = normalize(N0 + T * ((m1 - m0) * 0.10));
            roughness = clamp(roughness + (m0 - 0.5) * 0.10, 0.14, 0.42);
        } else if (uMatType == 5) {
            float s0 = sin(uv.x * 38.0 + ValueNoise2D(uv * 16.0) * 3.0);
            float s1 = cos(uv.x * 38.0 + ValueNoise2D(uv * 16.0) * 3.0);
            N = normalize(N0 + T * (s1 * 0.12));
            albedo *= (0.86 + 0.20 * (s0 * 0.5 + 0.5));
        } else if (uMatType == 12) {
            // Clean Matte Velvet Anime Chibi fur (spotless cheeks, ultra-soft subtle micro-softness!)
            float f0 = ValueNoise2D(vec2(uv.x * 26.0, uv.y * 42.0));
            albedo *= (0.985 + 0.025 * f0);
            roughness = 0.88;
        } else if (uMatType == 13) {
            // PatternedCloth: UV-anchored tailored clothing fabrics & stitched patterns!
            int pat = int(floor(rawParamZ + 0.5));
            float knit = ValueNoise2D(uv * 42.0);
            albedo *= (0.97 + 0.04 * knit);
            if (pat == 1) {
                // Horizontal Sailor Stripes (Pole-free horizontal navy & white bands!)
                float band = fract(fragPos.y * 9.5);
                float stripe = smoothstep(0.42, 0.48, band) * (1.0 - smoothstep(0.84, 0.90, band));
                vec3 navy = vec3(0.03, 0.16, 0.54);
                albedo = mix(albedo, navy, stripe);
                N = normalize(N0 + vec3(0.0, (stripe - 0.5) * 0.03, 0.0));
            } else if (pat == 2) {
                // Vertical Captain Jersey Stripes (Pole-free radial vertical team stripes!)
                float az = atan(N0.z, N0.x) / (2.0 * PI) + 0.5;
                float band = fract(az * 8.0);
                float stripe = smoothstep(0.44, 0.50, band) * (1.0 - smoothstep(0.84, 0.90, band));
                albedo = mix(vec3(0.86, 0.88, 0.92), albedo, stripe);
            } else if (pat == 3) {
                // Pleated Skirt / Martial Gi Folds (Radial 3D knife-pleat normal shading!)
                float ang = uv.x * 16.0 * 2.0 * PI;
                float pleat = sin(ang);
                float pleatSlope = cos(ang);
                N = normalize(N0 + T * (pleatSlope * 0.18));
                albedo *= (0.90 + 0.12 * (pleat * 0.5 + 0.5));
                roughness = 0.84;
            } else if (pat == 4) {
                // Cozy Quilted Winter Parka (Pole-free horizontal puffy baffles + seam crease!)
                float bPhase = fragPos.y * 12.0 * 2.0 * PI;
                float puff = sin(bPhase);
                float puffSlope = cos(bPhase);
                float seam = smoothstep(-0.95, -0.68, puff);
                N = normalize(N0 + vec3(0.0, puffSlope * 0.14, 0.0));
                albedo *= mix(0.84, 1.03, seam);
                roughness = 0.78;
            } else if (pat == 5) {
                // Woven Denim / Explorer Canvas (Fine diagonal twill + rugged micro-grain!)
                float twill = sin((uv.x * 84.0 + uv.y * 84.0) * PI);
                float grain = ValueNoise2D(uv * 52.0);
                N = normalize(N0 + T * (twill * 0.04) + B * ((grain - 0.5) * 0.05));
                albedo *= (0.94 + 0.08 * grain + 0.025 * twill);
                roughness = 0.86;
            } else {
                // CottonKnit (pat == 0): Crisp clean anime cotton
                roughness = 0.85;
            }
        }
    }

    // World-space AAA Environmental PBR materials (zero UV stretching on floors, stone walls, ocean & foliage!)
    if (uMatType == 8) {
        // WoodPlanks: natural timber grain + plank seam grooves + per-plank tonal warmth!
        vec2 wp = (abs(N0.y) > 0.55) ? fragPos.xz : vec2(fragPos.x + fragPos.z, fragPos.y);
        float plankIdx = floor(wp.y * 2.4);
        float plankFrac = fract(wp.y * 2.4);
        float boardSeed = Hash21(vec2(plankIdx, floor((wp.x + plankIdx * 1.37) * 0.45)));
        float seamY = smoothstep(0.0, 0.045, plankFrac) * smoothstep(1.0, 0.955, plankFrac);
        float buttFrac = fract((wp.x + plankIdx * 1.37) * 0.45);
        float seamX = smoothstep(0.0, 0.025, buttFrac) * smoothstep(1.0, 0.975, buttFrac);
        float seam = min(seamY, seamX);
        float grain = sin(wp.y * 54.0 + ValueNoise2D(vec2(wp.x * 2.5, wp.y * 14.0)) * 4.5);
        float fineN = ValueNoise2D(wp * 12.0);
        albedo *= (0.86 + 0.18 * boardSeed + 0.06 * grain) * mix(0.46, 1.0, seam);
        roughness = clamp(roughness + (fineN - 0.5) * 0.16 + (1.0 - seam) * 0.28, 0.32, 0.88);
        vec3 sideAxis = (abs(N0.y) > 0.55) ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
        vec3 tanAxis = normalize(cross(sideAxis, N0));
        float grooveTilt = (plankFrac < 0.06 ? -0.25 : (plankFrac > 0.94 ? 0.25 : 0.0));
        N = normalize(N0 + sideAxis * (grooveTilt + grain * 0.045) + tanAxis * ((fineN - 0.5) * 0.06));
    } else if (uMatType == 9) {
        // CarvedStone: staggered ashlar masonry blocks + recessed mortar + mineral weathering!
        vec2 sp = (abs(N0.y) > 0.55) ? fragPos.xz : vec2(fragPos.x + fragPos.z, fragPos.y);
        float row = floor(sp.y * 1.35);
        float colShift = mod(row, 2.0) * 0.5;
        vec2 cell = vec2(sp.x * 1.15 + colShift, sp.y * 1.35);
        vec2 fcell = fract(cell);
        float blockTone = Hash21(floor(cell));
        float mortar = smoothstep(0.0, 0.055, fcell.x) * smoothstep(1.0, 0.945, fcell.x) *
                       smoothstep(0.0, 0.065, fcell.y) * smoothstep(1.0, 0.935, fcell.y);
        float grit0 = ValueNoise2D(sp * 8.5);
        float grit1 = ValueNoise2D(sp * 8.5 + vec2(0.14, 0.0));
        float grit2 = ValueNoise2D(sp * 8.5 + vec2(0.0, 0.14));
        albedo *= (0.82 + 0.24 * blockTone + 0.10 * (grit0 - 0.5)) * mix(0.42, 1.0, mortar);
        roughness = clamp(roughness + (grit0 - 0.5) * 0.16 + (1.0 - mortar) * 0.14, 0.58, 0.96);
        vec3 upRef = (abs(N0.y) < 0.95) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 sT = normalize(cross(upRef, N0));
        vec3 sB = normalize(cross(N0, sT));
        N = normalize(N0 + sT * ((grit1 - grit0) * 0.42) + sB * ((grit2 - grit0) * 0.42));
    } else if (uMatType == 10) {
        // OceanWater: animated multi-wave ripples + shoreline foam + sparkling sunset Fresnel!
        vec2 wp = fragPos.xz;
        float rDist = length(wp);
        float w1 = sin(wp.x * 1.45 + uTime * 1.9 + sin(wp.y * 0.85) * 1.2);
        float w2 = cos(wp.y * 1.85 - uTime * 1.55 + wp.x * 0.65);
        float w3 = sin((wp.x - wp.y) * 3.1 + uTime * 2.6) * 0.45;
        float nx = (cos(wp.x * 1.45 + uTime * 1.9) * 0.11 + cos((wp.x - wp.y) * 3.1 + uTime * 2.6) * 0.07);
        float nz = (-sin(wp.y * 1.85 - uTime * 1.55) * 0.11 - cos((wp.x - wp.y) * 3.1 + uTime * 2.6) * 0.07);
        N = normalize(vec3(nx, 1.0, nz));
        float waveHeight = (w1 + w2 + w3) * 0.16;
        albedo = mix(albedo * 0.72, albedo * 1.18, clamp(waveHeight + 0.5, 0.0, 1.0));
        // Gentle pulsing shoreline seafoam ring around the tropical island sandbank!
        float shoreR = max(sheenOrEmissive, 8.2);
        float shoreWave = sin(rDist * 4.5 - uTime * 2.4) * 0.5 + 0.5;
        float shoreMask = smoothstep(shoreR + 2.4, shoreR - 0.1, rDist);
        float foam = shoreMask * smoothstep(0.45, 0.92, shoreWave + shoreMask * 0.45);
        albedo = mix(albedo, vec3(0.92, 0.95, 0.98), foam * 0.75);
        roughness = mix(0.08, 0.62, foam);
    } else if (uMatType == 11) {
        // Foliage: organic leaf clusters + warm backlit subsurface sun glow!
        float lf = ValueNoise2D(fragPos.xz * 4.2 + fragPos.y * 3.1);
        float lf2 = ValueNoise2D(fragPos.xy * 7.5 - fragPos.z * 2.3);
        albedo *= (0.80 + 0.30 * lf + 0.12 * (lf2 - 0.5));
        roughness = clamp(roughness + (lf2 - 0.5) * 0.14, 0.50, 0.88);
        vec3 upRef = (abs(N0.y) < 0.95) ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 fT = normalize(cross(upRef, N0));
        vec3 fB = normalize(cross(N0, fT));
        N = normalize(N0 + fT * ((lf - 0.5) * 0.35) + fB * ((lf2 - 0.5) * 0.35));
    }

    float NdotV = max(dot(N, V), 0.001);
    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    if (uMatType == 1) {
        F0 = vec3(0.028); // Physically accurate human skin dielectric reflectance (prevents plastic shine!)
    } else if (uMatType == 12) {
        F0 = vec3(0.015); // Pure matte velvet plush fur (zero plastic glare!)
    } else if (uMatType == 7) {
        F0 = vec3(0.04);
        roughness = 0.22;
    } else if (uMatType == 10) {
        F0 = vec3(0.022); // Water dielectric IOR 1.33!
    }

    vec3 keyDir = normalize(uKeyDir);
    vec3 rimDir = normalize(uRimDir);

    vec3 hdrColor;

    // ANIME CHIBI 2-TONE CEL-SHADING + THIN WARM DARK-BROWN TOON INK OUTLINE
    // Applied cleanly to PlushFur (12) and PatternedCloth (13) so Tupi & Rara match their 2D storybook sprites!
    if (uMatType == 12 || uMatType == 13) {
        float nlKey = dot(N, keyDir);
        // Crisp yet anti-aliased 2-tone anime shadow terminator
        float celBand = smoothstep(0.04, 0.16, nlKey);
        // Warm rosy-peach cel shadow tint (NEVER muddy grey!)
        vec3 shadowCol = albedo * vec3(0.76, 0.65, 0.70);
        vec3 litCol    = albedo * (vec3(0.96, 0.94, 0.91) + clamp(uKeyColor, 0.0, 2.2) * 0.16);
        hdrColor = mix(shadowCol, litCol, celBand);

        // Subtle crisp anime rim highlight on back-lit edge
        float rawNV = max(dot(N0, V), 0.0);
        float animeRim = smoothstep(0.62, 0.74, 1.0 - rawNV) * smoothstep(-0.15, 0.45, dot(N0, rimDir) + 0.35);
        hdrColor += mix(albedo * 0.55, vec3(1.0, 0.95, 0.88), 0.45) * animeRim * 0.32;

        // Dynamic impact flash glow still responds during Duel hits!
        if (uImpactIntensity > 0.01) {
            vec3 toLight = uImpactPos - fragPos;
            float dist = length(toLight);
            float atten = 1.0 / (1.0 + 0.40 * dist + 0.32 * dist * dist);
            hdrColor += albedo * uImpactColor * (uImpactIntensity * atten * 0.22);
        }

        // Thin Warm Espresso-Brown Toon Silhouette Ink Outline (matches 2D Palette::INK!)
        float inkEdge = 1.0 - smoothstep(0.18, 0.29, rawNV);
        vec3 warmInkLinear = vec3(0.055, 0.024, 0.016);
        hdrColor = mix(hdrColor, warmInkLinear, inkEdge * 0.84);
    } else if (uMatType == 7) {
        // Crisp Anime Chibi Eyes: rich velvety flat-lit espresso/berry color with subtle soft top shine (no creepy glassy bulge!)
        float nlEye = dot(N, keyDir) * 0.5 + 0.5;
        hdrColor = albedo * mix(0.86, 1.12, nlEye);
        vec3 H = normalize(V + keyDir);
        float softGlint = pow(max(dot(N, H), 0.0), 96.0) * 0.45;
        hdrColor += vec3(softGlint);
    } else {
        // Standard AAA PBR path for Arenas, Wood, Stone, Metal, Leather, Water & Foliage
        vec3 Lo = EvalDirectionalLight(N, T, B, V, keyDir, uKeyColor, albedo, roughness, metallic, sssStrength, sheenOrEmissive, uMatType, F0);
        Lo += EvalDirectionalLight(N, T, B, V, rimDir, uRimColor, albedo, roughness, metallic, sssStrength * 0.5, sheenOrEmissive, uMatType, F0);

        if (uImpactIntensity > 0.01) {
            vec3 toLight = uImpactPos - fragPos;
            float dist = length(toLight);
            vec3 L = toLight / max(dist, 0.001);
            float atten = 1.0 / (1.0 + 0.35 * dist + 0.28 * dist * dist);
            vec3 impactRad = uImpactColor * (uImpactIntensity * atten);
            Lo += EvalDirectionalLight(N, T, B, V, L, impactRad, albedo, roughness, metallic, sssStrength * 0.7, sheenOrEmissive, uMatType, F0);
        }

        vec3 F_ibl = FresnelSchlickRoughness(NdotV, F0, roughness);
        vec3 kD_ibl = (vec3(1.0) - F_ibl) * (1.0 - metallic);
        float hemi = N.y * 0.5 + 0.5;
        vec3 ambientIrradiance = mix(uGroundColor, uSkyColor, hemi);
        vec3 diffuseIBL = ambientIrradiance * albedo * kD_ibl;

        vec3 R = reflect(-V, N);
        vec3 envSpec = EvalEnvironmentIBL(R, uSkyColor, uGroundColor, keyDir, uKeyColor, roughness);
        float iblSpecScale = (uMatType == 1 || uMatType == 2) ? 0.24 : 1.0;
        vec3 specularIBL = envSpec * F_ibl * mix(0.88, 0.14, roughness * roughness) * iblSpecScale;

        float edgeRim = pow(1.0 - NdotV, 3.8) * smoothstep(-0.2, 0.65, N.y + 0.35);
        vec3 rimKick = uRimColor * edgeRim * mix(0.06, 0.22, metallic);

        hdrColor = diffuseIBL + specularIBL + Lo + rimKick;
    }

    // ACES Filmic Tone Mapping + Gamma Correction
    vec3 mapped = ACESFilm(hdrColor);
    vec3 srgb = pow(max(mapped, vec3(0.0)), vec3(1.0 / 2.2));
    finalColor = vec4(srgb, alpha);
}
)";

} // namespace

DuelPBRRenderer::~DuelPBRRenderer() {
    Unload();
}

void DuelPBRRenderer::Init() {
    if (ready_) return;
    shader_ = LoadShaderFromMemory(PBR_VS_330, PBR_FS_330);
    if (shader_.id == 0) return;

    locViewPos_         = GetShaderLocation(shader_, "uViewPos");
    locKeyDir_          = GetShaderLocation(shader_, "uKeyDir");
    locKeyColor_        = GetShaderLocation(shader_, "uKeyColor");
    locRimDir_          = GetShaderLocation(shader_, "uRimDir");
    locRimColor_        = GetShaderLocation(shader_, "uRimColor");
    locSkyColor_        = GetShaderLocation(shader_, "uSkyColor");
    locGroundColor_     = GetShaderLocation(shader_, "uGroundColor");
    locImpactPos_       = GetShaderLocation(shader_, "uImpactPos");
    locImpactColor_     = GetShaderLocation(shader_, "uImpactColor");
    locImpactIntensity_ = GetShaderLocation(shader_, "uImpactIntensity");
    locMatParams_       = GetShaderLocation(shader_, "uMatParams");
    locMatType_         = GetShaderLocation(shader_, "uMatType");
    locShadowPass_      = GetShaderLocation(shader_, "uShadowPass");
    locTime_            = GetShaderLocation(shader_, "uTime");

    ready_ = true;
}

void DuelPBRRenderer::Unload() {
    if (!ready_) return;
    if (IsWindowReady() && shader_.id > 0) {
        UnloadShader(shader_);
    }
    shader_ = {};
    ready_ = false;
}

void DuelPBRRenderer::BeginStage(const Camera3D& cam, const StageLightingRig& rig) const {
    if (!ready_) return;
    float viewPos[3] = {cam.position.x, cam.position.y, cam.position.z};
    float keyDir[3] = {rig.keyDir.x, rig.keyDir.y, rig.keyDir.z};
    float keyCol[3] = {rig.keyColor.x, rig.keyColor.y, rig.keyColor.z};
    float rimDir[3] = {rig.rimDir.x, rig.rimDir.y, rig.rimDir.z};
    float rimCol[3] = {rig.rimColor.x, rig.rimColor.y, rig.rimColor.z};
    float skyCol[3] = {rig.skyColor.x, rig.skyColor.y, rig.skyColor.z};
    float gndCol[3] = {rig.groundColor.x, rig.groundColor.y, rig.groundColor.z};

    SetShaderValue(shader_, locViewPos_, viewPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locKeyDir_, keyDir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locKeyColor_, keyCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locRimDir_, rimDir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locRimColor_, rimCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locSkyColor_, skyCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locGroundColor_, gndCol, SHADER_UNIFORM_VEC3);

    SetImpactLight({0.0f, 1.5f, 0.0f}, WHITE, 0.0f);
    SetShadowPass(false);
    SetMaterial(PresetFabric(0.75f, 0.15f));
}

void DuelPBRRenderer::SetTime(float timeSec) const {
    if (!ready_) return;
    SetShaderValue(shader_, locTime_, &timeSec, SHADER_UNIFORM_FLOAT);
}

void DuelPBRRenderer::SetImpactLight(Vector3 pos, Color col, float intensity) const {
    if (!ready_) return;
    float p[3] = {pos.x, pos.y, pos.z};
    float c[3] = {
        std::pow(static_cast<float>(col.r) / 255.0f, 2.2f),
        std::pow(static_cast<float>(col.g) / 255.0f, 2.2f),
        std::pow(static_cast<float>(col.b) / 255.0f, 2.2f)
    };
    SetShaderValue(shader_, locImpactPos_, p, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locImpactColor_, c, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader_, locImpactIntensity_, &intensity, SHADER_UNIFORM_FLOAT);
}

void DuelPBRRenderer::SetMaterial(const PBRMaterialParams& mat) const {
    if (!ready_) return;
    float params[4] = {mat.roughness, mat.metallic, mat.sssStrength, mat.sheenOrEmissive};
    int typeInt = static_cast<int>(mat.type);
    SetShaderValue(shader_, locMatParams_, params, SHADER_UNIFORM_VEC4);
    SetShaderValue(shader_, locMatType_, &typeInt, SHADER_UNIFORM_INT);
}

void DuelPBRRenderer::SetShadowPass(bool enabled) const {
    if (!ready_) return;
    int v = enabled ? 1 : 0;
    SetShaderValue(shader_, locShadowPass_, &v, SHADER_UNIFORM_INT);
}

PBRMaterialParams DuelPBRRenderer::PresetSkin() {
    // Tuned non-plastic human skin: higher matte micro-roughness + strong warm SSS!
    return {PBRMaterialType::HumanSkin, 0.56f, 0.0f, 0.80f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetFabric(float roughness, float sheen) {
    return {PBRMaterialType::WovenFabric, roughness, 0.0f, 0.0f, sheen};
}

PBRMaterialParams DuelPBRRenderer::PresetLeather(float roughness) {
    return {PBRMaterialType::Leather, roughness, 0.06f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetMetal(float roughness, float metallic) {
    return {PBRMaterialType::BrushedMetal, roughness, metallic, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetHair() {
    return {PBRMaterialType::HairAniso, 0.42f, 0.0f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetEmissive(float intensity) {
    return {PBRMaterialType::EmissiveEnergy, 0.2f, 0.0f, 0.0f, intensity};
}

PBRMaterialParams DuelPBRRenderer::PresetEye() {
    return {PBRMaterialType::EyeGloss, 0.06f, 0.0f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetWood(float roughness) {
    return {PBRMaterialType::WoodPlanks, roughness, 0.0f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetStone(float roughness) {
    return {PBRMaterialType::CarvedStone, roughness, 0.0f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetWater(float shorelineRadius) {
    return {PBRMaterialType::OceanWater, 0.09f, 0.0f, 0.0f, shorelineRadius};
}

PBRMaterialParams DuelPBRRenderer::PresetFoliage(float roughness) {
    return {PBRMaterialType::Foliage, roughness, 0.0f, 0.35f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetPlushFur(float roughness, float fuzz) {
    return {PBRMaterialType::PlushFur, roughness, 0.0f, 0.16f, fuzz};
}

PBRMaterialParams DuelPBRRenderer::PresetPatternedCloth(ClothPattern pattern, float roughness, float sheen) {
    return {PBRMaterialType::PatternedCloth, roughness, 0.0f, static_cast<float>(static_cast<int>(pattern)), sheen};
}

StageLightingRig DuelPBRRenderer::GetSelectStageRig() {
    StageLightingRig rig;
    rig.keyDir      = {0.48f, 0.72f, 0.50f};
    rig.keyColor    = {2.65f, 2.46f, 2.24f};
    rig.rimDir      = {-0.62f, 0.44f, -0.64f};
    rig.rimColor    = {0.95f, 1.55f, 2.50f}; // Dramatic tournament blue-cyan rim!
    rig.skyColor    = {0.32f, 0.42f, 0.66f};
    rig.groundColor = {0.14f, 0.16f, 0.26f};
    return rig;
}

StageLightingRig DuelPBRRenderer::GetNeutralStudioRig() {
    StageLightingRig rig;
    rig.keyDir      = {0.45f, 0.68f, 0.58f};
    rig.keyColor    = {2.45f, 2.40f, 2.32f};
    rig.rimDir      = {-0.58f, 0.42f, -0.70f};
    rig.rimColor    = {1.10f, 1.15f, 1.25f};
    rig.skyColor    = {0.48f, 0.50f, 0.54f};
    rig.groundColor = {0.26f, 0.26f, 0.28f};
    return rig;
}

int DuelPBRRenderer::CountBoundUniforms() const {
    if (!ready_) return 0;
    const int locs[TOTAL_CUSTOM_UNIFORMS] = {
        locViewPos_, locKeyDir_, locKeyColor_, locRimDir_, locRimColor_,
        locSkyColor_, locGroundColor_, locImpactPos_, locImpactColor_,
        locImpactIntensity_, locMatParams_, locMatType_, locShadowPass_, locTime_
    };
    int bound = 0;
    for (int l : locs) {
        if (l >= 0) bound++;
    }
    return bound;
}

StageLightingRig DuelPBRRenderer::GetArenaRig(ArenaTheme arena) {
    StageLightingRig rig;
    if (arena == ArenaTheme::PantaiSunset) {
        rig.keyDir      = {0.32f, 0.54f, 0.78f};
        rig.keyColor    = {2.85f, 1.92f, 1.24f};
        rig.rimDir      = {-0.28f, 0.36f, -0.88f};
        rig.rimColor    = {2.45f, 1.25f, 0.58f};
        rig.skyColor    = {0.72f, 0.44f, 0.62f};
        rig.groundColor = {0.42f, 0.28f, 0.18f};
    } else if (arena == ArenaTheme::AtapKastil) {
        rig.keyDir      = {0.52f, 0.76f, 0.40f};
        rig.keyColor    = {1.95f, 2.15f, 2.65f};
        rig.rimDir      = {-0.60f, 0.42f, -0.68f};
        rig.rimColor    = {1.45f, 0.92f, 2.20f};
        rig.skyColor    = {0.32f, 0.40f, 0.72f};
        rig.groundColor = {0.18f, 0.20f, 0.30f};
    } else {
        rig.keyDir      = {0.48f, 0.80f, 0.42f};
        rig.keyColor    = {2.65f, 2.48f, 2.18f};
        rig.rimDir      = {-0.58f, 0.45f, -0.68f};
        rig.rimColor    = {0.92f, 1.38f, 1.88f};
        rig.skyColor    = {0.58f, 0.76f, 0.98f};
        rig.groundColor = {0.38f, 0.32f, 0.22f};
    }
    return rig;
}

void DuelPBRRenderer::BuildPlanarShadowMatrix(Vector3 lightDir, float groundY, float outMat16[16]) {
    float ly = std::max(lightDir.y, 0.35f);
    float sx = -lightDir.x / ly;
    float sz = -lightDir.z / ly;
    outMat16[0]  = 1.0f; outMat16[1]  = 0.0f; outMat16[2]  = 0.0f; outMat16[3]  = 0.0f;
    outMat16[4]  = sx;   outMat16[5]  = 0.002f; outMat16[6] = sz;  outMat16[7]  = 0.0f;
    outMat16[8]  = 0.0f; outMat16[9]  = 0.0f; outMat16[10] = 1.0f; outMat16[11] = 0.0f;
    outMat16[12] = -sx * groundY;
    outMat16[13] = groundY;
    outMat16[14] = -sz * groundY;
    outMat16[15] = 1.0f;
}

} // namespace trp::duel
