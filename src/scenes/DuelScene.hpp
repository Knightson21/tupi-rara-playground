#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/duel/DuelLogic.hpp"
#include "games/duel/DuelPBR.hpp"
#include "games/duel/DuelHumanMesh.hpp"
#include "games/duel/DuelAnimation.hpp"
#include "games/duel/DuelArena.hpp"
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

    void UpdateCharacterSelect(float dt, const InputManager& input, SceneManager& manager);
    void StartFightWithSelectedFighters();
    void ProcessEvents();
    void SpawnGroundDust(Vector3 pos, int count, float speed, float baseRadius, Color col);
    void UpdateEndMenu(const InputManager& input, SceneManager& manager);

    // 3D Rendering
    void Draw3DSelectStage() const;
    void Draw3DFightStage() const;
    void Draw3DInspectStage() const;
    void Draw3DArenaEnvironment() const;
    void DrawCombatVFX3D() const;
    void DrawHumanFighter3D(const duel::FighterState& f, bool altPalette, bool showPreviewChainsaws = false,
                            const duel::FighterPoseParams* poseOverride = nullptr) const;
    void DrawFighterPreview3D(duel::FighterId fighter, Vector3 pos, float yaw, float time, bool altPalette, bool locked) const;

    // 2D Fighting HUD & UI Overlays
    void DrawCharacterSelectUI(const InputManager& input) const;
    void DrawFightingHUD(const InputManager& input) const;
    void DrawInspectUI() const;
    void DrawTekkenHealthBar(Rectangle rect, float hpFrac, float trailFrac, bool drainRightToLeft,
                             bool lowRage, Color accent) const;
    void DrawMatchOverOverlay() const;

    DuelPhase phase_ = DuelPhase::CharacterSelect;
    duel::FighterId inspectFighter_ = duel::FighterId::Ryuji;
    mutable bool inspectLogged_ = false;
    std::array<int, PLAYER_COUNT> selectIndex_{0, 1}; // Defaults to Ryuji (Mishima) vs Alina (Alisa-style!)
    std::array<bool, PLAYER_COUNT> selectReady_{false, false};
    duel::ArenaTheme selectedArena_ = duel::ArenaTheme::DojoTaman;
    float selectLockDelay_ = 0.0f;

    duel::DuelSimulation sim_;
    std::array<duel::FighterAnimController, PLAYER_COUNT> animControllers_{};
    ParticleSystem particles_;
    std::vector<Spark3D> sparks3d_;
    std::vector<GroundDust3D> dust3d_;
    mutable std::vector<MotionTrailQuad> trails3d_;
    mutable std::array<Vector3, 8> prevTrailTips_{};
    mutable std::array<Vector3, 8> prevTrailBases_{};
    mutable std::array<bool, 8> prevTrailValid_{false, false, false, false, false, false, false, false};
    std::vector<CalloutBanner> callouts_;

    // AAA PBR lighting pipeline, Seamless High-Poly Skinned Humanoid Models & 3D Arena Renderer
    bool resourcesReady_ = false;
    duel::DuelPBRRenderer pbr_;
    duel::HDModelRegistry hdModels_;
    duel::DuelArenaRenderer arenaRenderer_;
    Shader defaultShader_{};
    Model sphereModel_{};
    Model cylModel_{};
    Model boxModel_{};
    Model coneModel_{};

    // Smooth 3D camera state
    Vector3 camPos_{0.0f, 2.7f, 7.6f};
    Vector3 camTarget_{0.0f, 1.15f, 0.0f};

    float visualTime_ = 0.0f;
    float shakeTimer_ = 0.0f;
    float shakeIntensity_ = 0.0f;
    float confettiTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    bool demoActionFreeze_ = false;
    bool resultRecorded_ = false;
    int endSelection_ = 0; // 0=Rematch, 1=Ganti Petarung, 2=Playground
};

} // namespace trp
