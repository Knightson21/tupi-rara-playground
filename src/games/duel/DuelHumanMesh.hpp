#pragma once

#include "games/duel/DuelLogic.hpp"
#include "games/duel/DuelPBR.hpp"
#include "raylib.h"
#include <array>
#include <vector>

namespace trp::duel {

enum class BoneId : int {
    Pelvis = 0,
    Waist,
    Chest,
    Neck,
    Head,
    LUpperArm,
    LForearm,
    LHand,
    RUpperArm,
    RForearm,
    RHand,
    LThigh,
    LShin,
    LFoot,
    RThigh,
    RShin,
    RFoot,
    Count
};

constexpr int BONE_COUNT = static_cast<int>(BoneId::Count);

struct BoneFrame {
    Vector3 origin{0.0f, 0.0f, 0.0f};
    Vector3 fwd{1.0f, 0.0f, 0.0f}; // +X forward
    Vector3 rgt{0.0f, 0.0f, 1.0f}; // +Z right
    Vector3 up{0.0f, 1.0f, 0.0f};  // +Y up
};

struct HumanRigPose {
    std::array<BoneFrame, BONE_COUNT> bones{};
    float animTime = 0.0f;
    float swayPhase = 0.0f;
    Vector3 clothSway{0.0f, 0.0f, 0.0f}; // Critically-damped spring offset (belt tails, pleated skirt, gi hem!)
    Vector3 hairSway{0.0f, 0.0f, 0.0f};  // Critically-damped spring offset for hair locks!
    float wingSpread = 0.84f;            // Spring-smoothed wing flare [0.70..1.25]
    float wingFlapBoost = 0.0f;          // Velocity/thrust-driven wing deflection
    bool wingsFlared = false;
    bool chainsawsActive = false;
    bool electricFist = false;
    bool fireFist = false;
    bool hitFlash = false;
};

enum class ColorSlot : int {
    Skin = 0,
    Hair,
    OutfitPrimary,
    OutfitSecondary,
    Accent,
    Dark,
    PureWhite,
    MetallicSilver,
    MetallicGold,
    EyeWhite,
    EyeIris,
    EyePupil,
    LipTone,
    GloveLeather,
    EmissiveCyan,
    EmissivePink
};

struct SkinnedVertex {
    Vector3 restPos{0.0f, 0.0f, 0.0f};
    Vector3 restNorm{0.0f, 1.0f, 0.0f};
    Vector2 uv{0.0f, 0.0f};
    Color aoColor{255, 255, 255, 255}; // Baked per-vertex AO & subtle anatomical tone
    unsigned char boneIdx[3]{0, 0, 0};
    float boneWeight[3]{1.0f, 0.0f, 0.0f};
    float swayFactor = 0.0f; // Secondary cloth/hair motion amplitude
};

struct SkinnedSubMesh {
    std::vector<SkinnedVertex> vertices;
    std::vector<unsigned short> indices;
    PBRMaterialParams material;
    ColorSlot colorSlot = ColorSlot::Skin;
    bool doubleSided = false;
    bool onlyWhenChainsaws = false;

    // Live GPU Mesh updated smoothly via skinning each draw
    Mesh gpuMesh{};
    bool uploaded = false;
};

struct HDFighterPalette {
    Color skin{240, 200, 174, 255};
    Color hair{28, 28, 36, 255};
    Color outfitPrimary{244, 244, 248, 255};
    Color outfitSecondary{32, 30, 38, 255};
    Color accent{76, 212, 255, 255};
    Color gloveLeather{188, 34, 42, 255};
    Color eyeIris{92, 62, 42, 255};
    Color lipTone{206, 134, 126, 255};
};

struct HDModelStats {
    int vertexCount = 0;
    int triangleCount = 0;
    int subMeshCount = 0;
    double lastSkinMs = 0.0;
};

class HDFighterRig {
public:
    HDFighterRig() = default;
    ~HDFighterRig();

    HDFighterRig(const HDFighterRig&) = delete;
    HDFighterRig& operator=(const HDFighterRig&) = delete;
    HDFighterRig(HDFighterRig&& other) noexcept;
    HDFighterRig& operator=(HDFighterRig&& other) noexcept;

    void BuildForFighter(FighterId fighter);
    void Unload();
    bool IsBuilt() const { return built_; }
    HDModelStats GetStats() const;

    // Skin all sub-meshes to live bone pose & draw with PBR shader
    void DrawPBR(const HumanRigPose& pose, const HDFighterPalette& palette,
                 const DuelPBRRenderer& pbr, bool shadowOnly = false) const;

    // Draw articulated cyber-wings / dynamic chainsaws / weapon accessories using PBR
    void DrawDynamicEquipment(const HumanRigPose& pose, const HDFighterPalette& palette,
                              const DuelPBRRenderer& pbr, bool shadowOnly = false) const;

private:
    void UploadAllSubMeshes();
    void SkinAndUploadSubMesh(SkinnedSubMesh& sub, const HumanRigPose& pose) const;
    Color ResolveSlotColor(ColorSlot slot, const HDFighterPalette& pal, bool hitFlash) const;

    FighterId fighter_ = FighterId::Ryuji;
    bool built_ = false;
    std::array<BoneFrame, BONE_COUNT> restBones_{};
    mutable std::vector<SkinnedSubMesh> subMeshes_;
    mutable Material drawMat_{};
    mutable double lastSkinMs_ = 0.0;
};

class HDModelRegistry {
public:
    HDModelRegistry() = default;
    ~HDModelRegistry();

    void Init();
    void Unload();

    // Returns true for fighters upgraded to the seamless HD skinned mesh system
    static bool HasHDModel(FighterId fighter);

    const HDFighterRig* GetModel(FighterId fighter) const;

    // Build orthonormal 17-bone HumanRigPose directly from DuelScene IK joint positions
    static HumanRigPose BuildRigPoseFromJoints(
        Vector3 pelvis, Vector3 waist, Vector3 chest, Vector3 head,
        Vector3 torsoFwd, Vector3 torsoRgt, Vector3 torsoUp,
        Vector3 chestFwd, Vector3 chestRgt,
        Vector3 lSh, Vector3 lElb, Vector3 lHand,
        Vector3 rSh, Vector3 rElb, Vector3 rHand,
        Vector3 lHip, Vector3 lKnee, Vector3 lFoot,
        Vector3 rHip, Vector3 rKnee, Vector3 rFoot,
        Vector3 fwdFlat, Vector3 rgtFlat,
        float animTime, bool wingsFlared, bool chainsawsActive,
        bool electricFist, bool fireFist, bool hitFlash);

private:
    bool initialized_ = false;
    std::array<HDFighterRig, FIGHTER_COUNT> models_{};
};

} // namespace trp::duel
