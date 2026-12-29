#pragma once

#include "games/duel/DuelLogic.hpp"
#include "raylib.h"
#include <vector>

namespace trp::duel {

enum class AnimClipId : int {
    // Movement
    Idle = 0,
    IdlePersonality,
    WalkForward,
    WalkBack,
    SidestepLeft,
    SidestepRight,
    Turn,
    // Defense
    HighGuard,
    LowGuard,
    GuardReaction,
    GuardBreak,
    // Combat Attacks (synchronized to MoveDef startup/active/recovery)
    Attack,
    // Reactions
    LightHit,
    HeavyHit,
    Launch,
    WallSplat,
    Knockdown,
    GroundImpact,
    GetUp,
    // Presentation
    Intro,
    Victory,
    Defeat,
    Taunt
};

enum class AnimPriority : int {
    Idle = 0,
    Locomotion = 1,
    Defense = 2,
    Attack = 3,
    Reaction = 4,
    Presentation = 5
};

enum class AttackTimelinePhase : int {
    Anticipation = 0,
    Acceleration = 1,
    Contact = 2,
    FollowThrough = 3,
    Recovery = 4
};

struct SixPhaseSample {
    AttackTimelinePhase phase = AttackTimelinePhase::Recovery;
    float windup = 0.0f;       // [0..1] anticipation coil before strike
    float ext = 0.0f;          // [0..1.08] explosive strike extension (peaks inside active frames!)
    float follow = 0.0f;       // [0..1] rotational follow-through momentum
    float progress = 0.0f;     // [0..1] total normalized attack timeline
    bool inActiveWindow = false;
};

struct FighterPoseParams {
    float heightScale = 1.0f;
    float shoulderHalf = 0.23f;
    float hipHalf = 0.135f;
    float waistR = 0.13f;
    float chestR = 0.185f;
    float limbScale = 1.0f;
    bool isFemale = false;

    float extraYaw = 0.0f;
    float hipYaw = 0.0f;        // Pelvis horizontal rotation (kinetic chain root: hips lead chest!)
    float bodyPitch = 0.0f;
    float bodyRoll = 0.0f;
    float torsoTwist = 0.0f;    // Chest twist layered on top of hipYaw
    float headYawBias = 0.50f;  // Natural ~50% head follow relative to total chest yaw (eyes still track opponent!)
    float hoverLift = 0.0f;

    float hipY = 0.92f;
    float hipShiftF = 0.0f;
    float hipShiftR = 0.0f;

    // Anti-T-pose elbow-down pole controls [0=wide hook, 1=tight rib/chin tuck]
    float lElbowTuck = 0.78f;
    float rElbowTuck = 0.78f;

    // Grounded support-foot pivot yaw (radians) & rear heel weight-transfer lift
    float lFootYaw = 0.0f;
    float rFootYaw = 0.0f;
    float lFootHeelLift = 0.0f;
    float rFootHeelLift = 0.0f;

    // CoM Body Balance Track support leg: -1 = left foot planted, +1 = right foot planted, 0 = neutral/airborne
    int supportFoot = 0;

    // Local effector targets: {forward, right, height_from_origin}
    Vector3 lHandOff{0.34f, -0.22f, 1.30f};
    Vector3 rHandOff{0.18f,  0.24f, 1.22f};
    Vector3 lFootOff{0.18f, -0.17f, 0.07f};
    Vector3 rFootOff{-0.22f, 0.19f, 0.07f};

    // Secondary motion spring outputs (strictly clamped angular-inertia drivers — zero rubber stretching!)
    Vector3 clothSway{0.0f, 0.0f, 0.0f};
    Vector3 hairSway{0.0f, 0.0f, 0.0f};
    Vector3 earSway{0.0f, 0.0f, 0.0f};
    Vector3 tailSway{0.0f, 0.0f, 0.0f};
    Vector3 ribbonSway{0.0f, 0.0f, 0.0f};
    float wingSpread = 0.84f;
    float wingFlapBoost = 0.0f;

    // Synchronized VFX / Weapon states
    bool wingsFlared = false;
    bool chainsawsActive = false;
    bool electricFist = false;
    bool fireFist = false;
    bool trailRightHand = false;
    bool trailLeftHand = false;
    bool trailRightFoot = false;
    bool trailLeftFoot = false;
    AttackTimelinePhase attackPhase = AttackTimelinePhase::Recovery;
};

enum class AnimEventType {
    Footstep,
    AttackContactPeak,
    GroundSlamImpact,
    SweepDust,
    WingJetBurst
};

struct AnimEvent {
    AnimEventType type = AnimEventType::Footstep;
    Vector3 localOffset{0.0f, 0.0f, 0.0f};
};

struct SpringVec3 {
    Vector3 value{0.0f, 0.0f, 0.0f};
    Vector3 vel{0.0f, 0.0f, 0.0f};

    void Reset();
    void ApplyImpulse(Vector3 impulse);
    void Update(float dt, Vector3 target, float stiffness, float damping, float maxAmp);
};

// Modular per-fighter Animation State Machine with smooth upper/lower crossfading,
// 6-phase Tekken combat timing, event synchronization, and spring-damper secondary motion!
class FighterAnimController {
public:
    FighterAnimController() = default;

    void Reset(const FighterState& f);

    // Notify animation system of exact combat events from DuelSimulation!
    void OnHitReceived(bool heavy, bool launched, Vector3 knockDir);
    void OnGuardHit(bool guardBroken, Vector3 knockDir);
    void OnGroundSlam();
    void OnAirTechEscape(Vector3 flipDir);
    void TriggerTaunt();

    // Advance crossfade blending, layered upper/lower transitions, and secondary motion springs.
    // Supports normal speed (1.0), slow motion (0.25), high speed (2.0), and hit-stop freeze!
    void Update(float dt, const FighterState& f, float roundBannerTimer, bool matchOver,
                bool isWinner, bool inHitStop, bool showPreviewChainsaws = false);

    // Snap immediately without crossfade (used for clean demo/audit frame setup)
    void SnapToState(const FighterState& f, bool showPreviewChainsaws = false);

    const FighterPoseParams& GetCurrentPose() const { return blendedPose_; }
    AnimClipId GetActiveClip() const { return activeClip_; }
    AnimPriority GetActivePriority() const { return activePriority_; }
    const std::vector<AnimEvent>& GetFrameEvents() const { return frameEvents_; }

    // Pure functional 6-phase Tekken attack envelope synced directly to MoveDef timing!
    static SixPhaseSample EvalSixPhaseAttackCurve(const MoveDef& move, float moveTimer);

    // Compute raw target pose for a single FighterState without history (useful for preview & testing)
    static FighterPoseParams EvaluateTargetPose(const FighterState& f, AnimClipId clip,
                                                float clipTime, float roundBannerTimer,
                                                bool showPreviewChainsaws);

private:
    AnimClipId ResolveDesiredClip(const FighterState& f, float roundBannerTimer,
                                  bool matchOver, bool isWinner) const;
    static AnimPriority GetClipPriority(AnimClipId clip);
    static float GetCrossfadeDuration(AnimClipId from, AnimClipId to);
    static FighterPoseParams BlendPoses(const FighterPoseParams& a, const FighterPoseParams& b,
                                        float lowerAlpha, float upperAlpha);

    bool initialized_ = false;
    AnimClipId activeClip_ = AnimClipId::Idle;
    AnimPriority activePriority_ = AnimPriority::Idle;
    float clipTime_ = 0.0f;
    float idlePersonalityTimer_ = 0.0f;

    // Crossfade transition state (supports layered upper/lower-body blending!)
    FighterPoseParams fromPose_{};
    FighterPoseParams blendedPose_{};
    float crossfadeTime_ = 1.0f;
    float crossfadeDuration_ = 0.08f;

    // Event-triggered overlay reactions (guard recoil, heavy hit recoil, ground bounce, taunt)
    float guardReactionTimer_ = 0.0f;
    bool guardBroken_ = false;
    float heavyHitTimer_ = 0.0f;
    float groundImpactTimer_ = 0.0f;
    float tauntTimer_ = 0.0f;
    bool wasAirborne_ = false;
    bool wasInActiveAttack_ = false;
    int lastWalkStepSign_ = 0;

    // Momentum tracking for critically-damped non-stretching angular secondary motion springs
    Vector3 prevPos_{0.0f, 0.0f, 0.0f};
    float prevYaw_ = 0.0f;
    SpringVec3 earSpring_{};
    SpringVec3 tailSpring_{};
    SpringVec3 ribbonSpring_{};
    float wingSpreadCurr_ = 0.84f;
    float wingSpreadVel_ = 0.0f;

    std::vector<AnimEvent> frameEvents_;
};

} // namespace trp::duel
