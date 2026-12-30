#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/duel/DuelLogic.hpp"
#include "games/duel/DuelPBR.hpp"
#include "games/duel/DuelAnimation.hpp"
#include "games/duel/DuelArena.hpp"
#include "games/duel/DuelGearMesh.hpp"
#include <array>
#include <string>
#include <vector>

namespace trp {

class DuelScene : public Scene {
public:
    DuelScene();
    ~DuelScene() override;

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    bool Uses3D() const override { return true; }
    void Draw3D(const InputManager& input) const override;
    void Draw(const InputManager& input) const override;

    bool CanPauseNow() const override { return phase_ == DuelPhase::Fighting && !sim_.IsMatchOver(); }
    void QuickStartFight(duel::ArenaTheme arena = duel::ArenaTheme::DojoTaman, bool demoRage = false,
                         duel::FighterId p1 = duel::FighterId::Ryuji,
                         duel::FighterId p2 = duel::FighterId::Alina,
                         bool demoAction = false,
                         duel::MoveId p1DemoMove = duel::MoveId::ForwardPunch,
                         duel::MoveId p2DemoMove = duel::MoveId::ForwardPunch);
    void QuickStartInspect(duel::FighterId fighter);

    // Live 3D PBR Cozy Dressing Room Turntable shared with Rumah Tupi & Rara!
    void DrawWardrobeTurntable3D(float tupiYawRad, float raraYawRad,
                                 float tupiHop, float raraHop,
                                 float tupiEmote, float raraEmote,
                                 float visualTime,
                                 bool tupiReady, bool raraReady) const;

private:
    enum class DuelPhase {
        CharacterSelect,
        Fighting,
        Inspection
    };

    struct Spark3D {
        Vector3 pos{0.0f, 1.0f, 0.0f};
        Vector3 vel{0.0f, 0.0f, 0.0f};
        Color color{WHITE};
        float radius = 0.14f;
        float streakLen = 0.28f; // Directional elongated impact spark needle!
        float life = 0.0f;
        float maxLife = 0.35f;
    };

    struct GroundDust3D {
        Vector3 pos{0.0f, 0.05f, 0.0f};
        Vector3 vel{0.0f, 0.2f, 0.0f};
        Color color{230, 212, 184, 255};
        float radius = 0.12f;
        float growRate = 0.65f;
        float life = 0.0f;
        float maxLife = 0.42f;
    };

    struct MotionTrailQuad {
        Vector3 tipA{0.0f, 0.0f, 0.0f};
        Vector3 baseA{0.0f, 0.0f, 0.0f};
        Vector3 tipB{0.0f, 0.0f, 0.0f};
        Vector3 baseB{0.0f, 0.0f, 0.0f};
        Color color{WHITE};
        float life = 0.0f;
        float maxLife = 0.16f;
    };

    struct ShockRing3D {
        Vector3 pos{0.0f, 1.0f, 0.0f};
        Vector3 normal{0.0f, 1.0f, 0.0f}; // Axis perpendicular to ring plane!
        Color color{255, 214, 72, 255};
        float startRadius = 0.14f;
        float maxRadius = 1.25f;
        float tubeWidth = 0.055f;
        float life = 0.24f;
        float maxLife = 0.24f;
    };

    struct ImpactFlash3D {
        Vector3 pos{0.0f, 1.0f, 0.0f};
        Color coreColor{WHITE};
        Color rayColor{255, 214, 72, 255};
        float maxScale = 0.58f;
        float rotDeg = 0.0f;
        float life = 0.14f;
        float maxLife = 0.14f;
    };

    struct CalloutBanner {
        std::string text;
        Color color{WHITE};
        int side = 0; // -1 left (P1), +1 right (P2), 0 center
        float life = 0.0f;
        float maxLife = 0.95f;
    };

    void Init3DResources();
    void Unload3DResources();
    void DrawLitSphere(Vector3 pos, float radius, Color col) const;
    void DrawLitEllipsoid(Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                          float scaleF, float scaleR, float scaleU, Color col) const;
    void DrawLitBox(Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                    float scaleF, float scaleR, float scaleU, Color col) const;
    void DrawLitCone(Vector3 basePos, Vector3 fwd, Vector3 rgt, Vector3 up,
                     float radius, float height, Color col) const;
    void DrawLitLimb(Vector3 a, Vector3 b, float radius, Color col) const;
    void DrawHumanLimb(Vector3 a, Vector3 b, float rA, float rB, Color col) const;
    void DrawOrganicBone(Vector3 a, Vector3 b, float thickness, Color col) const;
    void DrawLitCylinder(Vector3 basePos, float radius, float height, Color col) const;
    void DrawSculptedModel(const Model& model, Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                           float scale, Color tint = WHITE) const;
    void DrawSculptedModelEx(const Model& model, Vector3 pos, Vector3 fwd, Vector3 rgt, Vector3 up,
                             Vector3 scaleXYZ, Color tint = WHITE) const;
    void DrawSlimRing3D(Vector3 pos, Vector3 normal, float radius, float tubeWidth, Color col, int segs = 24) const;

    void UpdateCharacterSelect(float dt, const InputManager& input, SceneManager& manager);
    void StartFightWithSelectedFighters();
    void ProcessEvents();
    void SpawnGroundDust(Vector3 pos, int count, float speed, float baseRadius, Color col);
    void SpawnShockRing(Vector3 pos, Vector3 normal, Color col, float startR, float maxR, float tubeW, float life);
    void SpawnImpactFlash(Vector3 pos, Color coreCol, Color rayCol, float maxScale, float life);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    // 3D Rendering (Chibi 3D Tupi & Rara with 14 Mokujin Fighting Styles!)
    void Draw3DSelectStage() const;
    void Draw3DFightStage() const;
    void Draw3DInspectStage() const;
    void Draw3DArenaEnvironment() const;
    void DrawCombatVFX3D() const;
    void DrawChibiFighter3D(const duel::FighterState& f, bool showPreviewChainsaws = false,
                            const duel::FighterPoseParams* poseOverride = nullptr,
                            bool forceWardrobeMode = false) const;
    void DrawFighterPreview3D(PlayerId player, duel::FighterId style, Vector3 pos,
                              float yaw, float time, bool locked) const;

    // 2D Fighting HUD (Beveled Metallic AAA Style), Style Select & Victory Overlay
    void DrawCharacterSelectUI(const InputManager& input) const;
    void DrawFightingHUD(const InputManager& input) const;
    void DrawInspectUI() const;
    void DrawBeveledHealthBar(Rectangle rect, float hpFrac, float trailFrac, bool drainRightToLeft,
                              bool lowRage, Color accent) const;
    void DrawMatchOverOverlay() const;

    DuelPhase phase_ = DuelPhase::CharacterSelect;
    duel::FighterId inspectFighter_ = duel::FighterId::Ryuji;
    std::array<int, PLAYER_COUNT> selectIndex_{0, 1}; // P1 default: Karate Petir, P2 default: Sayap Jet!
    std::array<bool, PLAYER_COUNT> mokujinMode_{false, false}; // Random fighting style every round (Mokujin!)
    std::array<bool, PLAYER_COUNT> useWardrobeCostume_{false, false}; // false = Fighting Style uniform (default), true = Rumah Tupi & Rara outfit/hat!
    std::array<bool, PLAYER_COUNT> selectReady_{false, false};
    duel::ArenaTheme selectedArena_ = duel::ArenaTheme::DojoTaman;
    float selectLockDelay_ = 0.0f;
    int lastObservedRound_ = 1;

    duel::DuelSimulation sim_;
    std::array<duel::FighterAnimController, PLAYER_COUNT> animControllers_{};
    ParticleSystem particles_;
    std::vector<Spark3D> sparks3d_;
    std::vector<GroundDust3D> dust3d_;
    std::vector<ShockRing3D> shockRings3d_;
    std::vector<ImpactFlash3D> flashes3d_;
    mutable std::vector<MotionTrailQuad> trails3d_;
    mutable std::array<Vector3, 8> prevTrailTips_{};
    mutable std::array<Vector3, 8> prevTrailBases_{};
    mutable std::array<bool, 8> prevTrailValid_{false, false, false, false, false, false, false, false};
    std::vector<CalloutBanner> callouts_;

    // Lightweight PBR lighting pipeline & 3D Arena Renderer
    bool resourcesReady_ = false;
    duel::DuelPBRRenderer pbr_;
    duel::DuelArenaRenderer arenaRenderer_;
    Shader defaultShader_{};
    Model sphereModel_{};
    Model cylModel_{};
    Model taperedLimbModel_{};
    Model boxModel_{};
    Model coneModel_{};
    Model tupiHeadModel_{};
    Model tupiTailModel_{};
    Model raraHeadModel_{};
    Model raraEarModel_{};
    duel::DuelGearModels gear_{};

    // Smooth 3D camera state (framed heroically for Chibi 3D Tupi & Rara!)
    Vector3 camPos_{0.0f, 2.15f, 6.2f};
    Vector3 camTarget_{0.0f, 0.85f, 0.0f};

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    bool demoActionFreeze_ = false;
    bool resultRecorded_ = false;
    int endSelection_ = 0; // 0=Rematch, 1=Ganti Gaya, 2=Playground
};

} // namespace trp
