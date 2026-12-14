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

out vec4 finalColor;

const float PI = 3.14159265359;

// Smooth procedural micro-detail hash for cloth weave, skin pores & brushed metal
float Hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float ValueNoise3D(vec3 p) {
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float n000 = Hash31(i + vec3(0,0,0));
    float n100 = Hash31(i + vec3(1,0,0));
    float n010 = Hash31(i + vec3(0,1,0));
    float n110 = Hash31(i + vec3(1,1,0));
    float n001 = Hash31(i + vec3(0,0,1));
    float n101 = Hash31(i + vec3(1,0,1));
    float n011 = Hash31(i + vec3(0,1,1));
    float n111 = Hash31(i + vec3(1,1,1));
    float nx00 = mix(n000, n100, f.x);
    float nx10 = mix(n010, n110, f.x);
    float nx01 = mix(n001, n101, f.x);
    float nx11 = mix(n011, n111, f.x);
    return mix(mix(nx00, nx10, f.y), mix(nx01, nx11, f.y), f.z);
}

// Cook-Torrance GGX Microfacet PBR functions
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
    vec3 horizonCol = mix(groundCol, skyCol, 0.55) * 1.18;
    vec3 env = mix(groundCol * 0.72, mix(horizonCol, skyCol * 1.15, smoothstep(0.42, 0.92, upMask)), smoothstep(0.18, 0.65, upMask));
    // Crisp specular sun/stage reflection disk softened by roughness
    float sunDot = max(dot(R, keyDir), 0.0);
    float sunPow = mix(96.0, 4.0, roughness * roughness);
    env += keyCol * pow(sunDot, sunPow) * mix(0.65, 0.08, roughness);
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

vec3 EvalDirectionalLight(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 albedo,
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

    // Skin dual-lobe soft sheen + realistic warm Subsurface Scattering wrap
    if (matType == 1) {
        float NDF2 = DistributionGGX(N, H, clamp(roughness * 0.55, 0.14, 0.45));
        specular = specular * 0.68 + (NDF2 * G * F) / max(4.0 * NdotV * max(NdotL, 0.001), 0.001) * 0.32;
    }
    // Hair Anisotropic Kajiya-Kay shifted highlight band along hair flow
    else if (matType == 5) {
        vec3 T = normalize(cross(N, vec3(0.0, 0.0, 1.0)) + vec3(0.0, 1.0, 0.0));
        vec3 Tshift = normalize(T + N * 0.18);
        float TdotH = dot(Tshift, H);
        float sinTH = sqrt(max(1.0 - TdotH * TdotH, 0.0));
        float hairSpec = pow(sinTH, 36.0) * 0.42 + pow(sinTH, 12.0) * 0.14;
        specular = mix(specular, (albedo * 0.55 + vec3(0.45)) * hairSpec, 0.72);
    }

    vec3 kD = (vec3(1.0) - F) * (1.0 - metallic);
    vec3 diffuse = kD * albedo / PI;

    vec3 direct = (diffuse + specular) * radiance * NdotL;

    // Pre-integrated warm Subsurface Scattering across human skin terminator!
    if (sssStrength > 0.001) {
        float rawNdotL = dot(N, L);
        float wrap = clamp((rawNdotL + 0.48) / 1.48, 0.0, 1.0);
        float sssBand = smoothstep(-0.35, 0.12, rawNdotL) * (1.0 - smoothstep(0.08, 0.62, rawNdotL));
        vec3 sssTint = vec3(0.96, 0.30, 0.18);
        direct += (albedo / PI) * sssTint * radiance * (sssBand * 0.46 + max(wrap - NdotL, 0.0) * 0.28) * sssStrength;
        // Back-scatter rim glow through ears, nose & cheeks
        float backGlow = pow(clamp(dot(V, -L + N * 0.35), 0.0, 1.0), 3.0) * (1.0 - NdotV);
        direct += albedo * sssTint * radiance * backGlow * 0.24 * sssStrength;
    }

    // Woven fabric Charlie grazing velvet sheen
    if (matType == 2 && fabricSheen > 0.001) {
        float grazing = pow(1.0 - NdotV, 3.0);
        direct += mix(albedo, vec3(1.0), 0.35) * radiance * grazing * (0.20 + 0.80 * NdotL) * fabricSheen * 0.26;
    }

    return direct;
}

void main() {
    if (uShadowPass == 1) {
        // Silky-smooth directional cast ground shadow
        finalColor = vec4(0.05, 0.04, 0.10, 0.20);
        return;
    }

    vec3 N = normalize(fragNormal);
    vec3 V = normalize(uViewPos - fragPos);
    float NdotV = max(dot(N, V), 0.001);

    // Linearize sRGB albedo + baked vertex AO / anatomical sculpt shading
    vec3 rawCol = clamp(colDiffuse.rgb * fragColor.rgb, 0.0, 1.25);
    vec3 albedo = pow(max(rawCol, vec3(0.001)), vec3(2.2));
    float alpha = colDiffuse.a * fragColor.a;

    float roughness = clamp(uMatParams.x, 0.06, 0.98);
    float metallic = clamp(uMatParams.y, 0.0, 1.0);
    float sssStrength = clamp(uMatParams.z, 0.0, 1.0);
    float sheenOrEmissive = uMatParams.w;

    // Procedural micro-detail breakup so surfaces NEVER look like smooth plastic!
    if (uMatType == 2) {
        // Woven cloth fine twill weave + subtle fabric fold shading
        float weave = sin(fragTexCoord.x * 160.0) * sin(fragTexCoord.y * 160.0);
        float micro = ValueNoise3D(fragPos * 26.0);
        albedo *= (0.95 + 0.07 * micro + 0.025 * weave);
        roughness = clamp(roughness + (micro - 0.5) * 0.10, 0.55, 0.96);
    } else if (uMatType == 1) {
        // Subtle organic skin pore & tone variation
        float pore = ValueNoise3D(fragPos * 42.0);
        roughness = clamp(roughness + (pore - 0.5) * 0.08, 0.28, 0.62);
    } else if (uMatType == 3) {
        // Leather pebble grain
        float grain = ValueNoise3D(fragPos * 54.0);
        roughness = clamp(roughness + (grain - 0.5) * 0.14, 0.18, 0.58);
        albedo *= (0.94 + 0.10 * grain);
    } else if (uMatType == 4) {
        // Brushed anisotropic metal micro-streaks
        float brush = ValueNoise3D(vec3(fragPos.x * 48.0, fragPos.y * 12.0, fragPos.z * 48.0));
        roughness = clamp(roughness + (brush - 0.5) * 0.12, 0.10, 0.48);
    } else if (uMatType == 5) {
        // Fine hair strand brightness streaking along vertical UV
        float strand = sin(fragTexCoord.x * 110.0 + ValueNoise3D(fragPos * 14.0) * 4.0) * 0.5 + 0.5;
        albedo *= (0.86 + 0.24 * strand);
    } else if (uMatType == 6) {
        // HDR Emissive Energy (Chainsaw blades, Electric aura, Reactor cores, Wing blades)
        float fres = pow(1.0 - NdotV, 2.2);
        vec3 glow = albedo * (sheenOrEmissive + fres * 1.45) + vec3(0.28) * fres;
        vec3 mapped = ACESFilm(glow);
        finalColor = vec4(pow(mapped, vec3(1.0 / 2.2)), alpha);
        return;
    }

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    if (uMatType == 7) {
        // Wet glossy eye cornea catchlight
        F0 = vec3(0.06);
        roughness = 0.07;
    }

    vec3 keyDir = normalize(uKeyDir);
    vec3 rimDir = normalize(uRimDir);

    // 1. Key Light + Opposing Cinematic Rim Light
    vec3 Lo = EvalDirectionalLight(N, V, keyDir, uKeyColor, albedo, roughness, metallic, sssStrength, sheenOrEmissive, uMatType, F0);
    Lo += EvalDirectionalLight(N, V, rimDir, uRimColor, albedo, roughness, metallic, sssStrength * 0.5, sheenOrEmissive, uMatType, F0);

    // 2. Dynamic Combat Impact Point Light (Chainsaws, Electric Wind Fist, Rage Art!)
    if (uImpactIntensity > 0.01) {
        vec3 toLight = uImpactPos - fragPos;
        float dist = length(toLight);
        vec3 L = toLight / max(dist, 0.001);
        float atten = 1.0 / (1.0 + 0.35 * dist + 0.28 * dist * dist);
        vec3 impactRad = uImpactColor * (uImpactIntensity * atten);
        Lo += EvalDirectionalLight(N, V, L, impactRad, albedo, roughness, metallic, sssStrength * 0.7, sheenOrEmissive, uMatType, F0);
    }

    // 3. Hemisphere Sky-Ground IBL Diffuse + Specular Environment Probe
    vec3 F_ibl = FresnelSchlickRoughness(NdotV, F0, roughness);
    vec3 kD_ibl = (vec3(1.0) - F_ibl) * (1.0 - metallic);
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambientIrradiance = mix(uGroundColor, uSkyColor, hemi);
    vec3 diffuseIBL = ambientIrradiance * albedo * kD_ibl;

    vec3 R = reflect(-V, N);
    vec3 envSpec = EvalEnvironmentIBL(R, uSkyColor, uGroundColor, keyDir, uKeyColor, roughness);
    vec3 specularIBL = envSpec * F_ibl * mix(0.88, 0.16, roughness * roughness);

    // Subtle dramatic fighter silhouette rim for crisp 1080p readability against any stage
    float edgeRim = pow(1.0 - NdotV, 3.6) * smoothstep(-0.2, 0.65, N.y + 0.35);
    vec3 rimKick = uRimColor * edgeRim * mix(0.10, 0.24, metallic);

    vec3 hdrColor = diffuseIBL + specularIBL + Lo + rimKick;

    // Subtle glossy cornea catchlight glint on eyes
    if (uMatType == 7) {
        vec3 H = normalize(V + keyDir);
        float glint = pow(max(dot(N, H), 0.0), 140.0) * 2.2;
        hdrColor += vec3(glint);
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
    SetMaterial(PresetFabric(0.65f, 0.15f));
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
    return {PBRMaterialType::HumanSkin, 0.44f, 0.0f, 0.72f, 0.0f};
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
    return {PBRMaterialType::HairAniso, 0.34f, 0.04f, 0.0f, 0.0f};
}

PBRMaterialParams DuelPBRRenderer::PresetEmissive(float intensity) {
    return {PBRMaterialType::EmissiveEnergy, 0.2f, 0.0f, 0.0f, intensity};
}

PBRMaterialParams DuelPBRRenderer::PresetEye() {
    return {PBRMaterialType::EyeGloss, 0.08f, 0.0f, 0.0f, 0.0f};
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

StageLightingRig DuelPBRRenderer::GetArenaRig(ArenaTheme arena) {
    StageLightingRig rig;
    if (arena == ArenaTheme::PantaiSunset) {
        // Golden hour Tekken 7 Infinite Azure / Sunset beach dramatic backlight!
        rig.keyDir      = {0.32f, 0.54f, 0.78f};
        rig.keyColor    = {2.85f, 1.92f, 1.24f};
        rig.rimDir      = {-0.28f, 0.36f, -0.88f};
        rig.rimColor    = {2.45f, 1.25f, 0.58f};
        rig.skyColor    = {0.72f, 0.44f, 0.62f};
        rig.groundColor = {0.42f, 0.28f, 0.18f};
    } else if (arena == ArenaTheme::AtapKastil) {
        // Cool moonlit castle rooftop with crisp silver-blue rim!
        rig.keyDir      = {0.52f, 0.76f, 0.40f};
        rig.keyColor    = {1.95f, 2.15f, 2.65f};
        rig.rimDir      = {-0.60f, 0.42f, -0.68f};
        rig.rimColor    = {1.45f, 0.92f, 2.20f};
        rig.skyColor    = {0.32f, 0.40f, 0.72f};
        rig.groundColor = {0.18f, 0.20f, 0.30f};
    } else {
        // Warm sunlit Dojo Taman with crisp sky bounce!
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
    // OpenGL column-major oblique projection matrix onto plane y = groundY
    // x' = x + sx * (y - groundY)
    // y' = groundY
    // z' = z + sz * (y - groundY)
    outMat16[0]  = 1.0f; outMat16[1]  = 0.0f; outMat16[2]  = 0.0f; outMat16[3]  = 0.0f;
    outMat16[4]  = sx;   outMat16[5]  = 0.002f; outMat16[6] = sz;  outMat16[7]  = 0.0f;
    outMat16[8]  = 0.0f; outMat16[9]  = 0.0f; outMat16[10] = 1.0f; outMat16[11] = 0.0f;
    outMat16[12] = -sx * groundY;
    outMat16[13] = groundY;
    outMat16[14] = -sz * groundY;
    outMat16[15] = 1.0f;
}

} // namespace trp::duel
