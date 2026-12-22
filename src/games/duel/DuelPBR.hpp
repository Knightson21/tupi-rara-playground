#pragma once

#include "games/duel/DuelLogic.hpp"
#include "raylib.h"

namespace trp::duel {

enum class PBRMaterialType : int {
    Standard = 0,
    HumanSkin = 1,
    WovenFabric = 2,
    Leather = 3,
    BrushedMetal = 4,
    HairAniso = 5,
    EmissiveEnergy = 6,
    EyeGloss = 7,
    WoodPlanks = 8,
    CarvedStone = 9,
    OceanWater = 10,
    Foliage = 11,
    PlushFur = 12,
    PatternedCloth = 13
};

enum class ClothPattern : int {
    CottonKnit = 0,
    SailorStripes = 1,
    JerseyStripes = 2,
    PleatedFolds = 3,
    QuiltedParka = 4,
    DenimCanvas = 5
};

struct PBRMaterialParams {
    PBRMaterialType type = PBRMaterialType::Standard;
    float roughness = 0.55f;
    float metallic = 0.0f;
    float sssStrength = 0.0f;
    float sheenOrEmissive = 0.0f;
};

struct StageLightingRig {
    Vector3 keyDir{0.48f, 0.78f, 0.42f};
    Vector3 keyColor{2.45f, 2.30f, 2.08f};
    Vector3 rimDir{-0.58f, 0.42f, -0.70f};
    Vector3 rimColor{0.95f, 1.32f, 1.85f};
    Vector3 skyColor{0.58f, 0.72f, 0.94f};
    Vector3 groundColor{0.34f, 0.28f, 0.22f};
};

class DuelPBRRenderer {
public:
    DuelPBRRenderer() = default;
    ~DuelPBRRenderer();

    DuelPBRRenderer(const DuelPBRRenderer&) = delete;
    DuelPBRRenderer& operator=(const DuelPBRRenderer&) = delete;

    void Init();
    void Unload();
    bool IsReady() const { return ready_; }
    Shader GetShader() const { return shader_; }

    // Configure per-frame camera & cinematic arena lighting rig
    void BeginStage(const Camera3D& cam, const StageLightingRig& rig) const;
    void SetTime(float timeSec) const;
    void SetImpactLight(Vector3 pos, Color col, float intensity) const;
    void SetMaterial(const PBRMaterialParams& mat) const;
    void SetShadowPass(bool enabled) const;

    // Presets tuned for stylized plush PBR & arena authenticity
    static PBRMaterialParams PresetSkin();
    static PBRMaterialParams PresetFabric(float roughness = 0.84f, float sheen = 0.42f);
    static PBRMaterialParams PresetLeather(float roughness = 0.34f);
    static PBRMaterialParams PresetMetal(float roughness = 0.22f, float metallic = 0.92f);
    static PBRMaterialParams PresetHair();
    static PBRMaterialParams PresetEmissive(float intensity = 2.4f);
    static PBRMaterialParams PresetEye();
    static PBRMaterialParams PresetWood(float roughness = 0.52f);
    static PBRMaterialParams PresetStone(float roughness = 0.82f);
    static PBRMaterialParams PresetWater(float shorelineRadius = 8.8f);
    static PBRMaterialParams PresetFoliage(float roughness = 0.68f);
    static PBRMaterialParams PresetPlushFur(float roughness = 0.78f, float fuzz = 0.65f);
    static PBRMaterialParams PresetPatternedCloth(ClothPattern pattern, float roughness = 0.80f, float sheen = 0.38f);

    static StageLightingRig GetSelectStageRig();
    static StageLightingRig GetNeutralStudioRig();
    static StageLightingRig GetArenaRig(ArenaTheme arena);

    int CountBoundUniforms() const;
    static constexpr int TOTAL_CUSTOM_UNIFORMS = 14;

    // Build oblique planar projection matrix onto y = groundY along lightDir
    static void BuildPlanarShadowMatrix(Vector3 lightDir, float groundY, float outMat16[16]);

private:
    bool ready_ = false;
    Shader shader_{};

    int locViewPos_ = -1;
    int locKeyDir_ = -1;
    int locKeyColor_ = -1;
    int locRimDir_ = -1;
    int locRimColor_ = -1;
    int locSkyColor_ = -1;
    int locGroundColor_ = -1;
    int locImpactPos_ = -1;
    int locImpactColor_ = -1;
    int locImpactIntensity_ = -1;
    int locMatParams_ = -1;
    int locMatType_ = -1;
    int locShadowPass_ = -1;
    int locTime_ = -1;
};

} // namespace trp::duel
