#include "games/duel/DuelAnimation.hpp"

#include <algorithm>
#include <cmath>

namespace trp::duel {

namespace {

float LerpF(float a, float b, float t) { return a + (b - a) * t; }
Vector3 LerpV3(Vector3 a, Vector3 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
float Clamp01(float x) { return std::clamp(x, 0.0f, 1.0f); }
float Smoothstep01(float x) {
    float t = Clamp01(x);
    return t * t * (3.0f - 2.0f * t);
}
float EaseInOutQuad(float x) {
    float t = Clamp01(x);
    return (t < 0.5f) ? (2.0f * t * t) : (1.0f - std::pow(-2.0f * t + 2.0f, 2.0f) * 0.5f);
}
float WrapAngleDelta(float a, float b) {
    float d = b - a;
    while (d > PI) d -= 2.0f * PI;
    while (d < -PI) d += 2.0f * PI;
    return d;
}

} // namespace

// =============================================================================
// Critically-Damped 2nd-Order Spring Physics (Secondary Motion — Zero Instability!)
// =============================================================================
void SpringVec3::Reset() {
    value = {0.0f, 0.0f, 0.0f};
    vel   = {0.0f, 0.0f, 0.0f};
}

void SpringVec3::ApplyImpulse(Vector3 impulse) {
    vel.x += impulse.x;
    vel.y += impulse.y;
    vel.z += impulse.z;
}

void SpringVec3::Update(float dt, Vector3 target, float stiffness, float damping, float maxAmp) {
    // Substep if dt is large to guarantee unconditional numerical stability even at slow/fast time scales!
    int steps = (dt > 0.02f) ? 2 : 1;
    float h = std::clamp(dt / static_cast<float>(steps), 0.0f, 0.025f);
    for (int s = 0; s < steps; ++s) {
        float ax = (target.x - value.x) * stiffness - vel.x * damping;
        float ay = (target.y - value.y) * stiffness - vel.y * damping;
        float az = (target.z - value.z) * stiffness - vel.z * damping;
        vel.x += ax * h;
        vel.y += ay * h;
        vel.z += az * h;
        value.x += vel.x * h;
        value.y += vel.y * h;
        value.z += vel.z * h;
    }
    float len = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
    if (len > maxAmp && len > 0.0001f) {
        float sc = maxAmp / len;
        value.x *= sc; value.y *= sc; value.z *= sc;
        vel.x *= 0.65f; vel.y *= 0.65f; vel.z *= 0.65f;
    }
}

// =============================================================================
// 6-Phase Tekken Combat Attack Timing Curve (Synced 1:1 to MoveDef Frame Data!)
// =============================================================================
SixPhaseSample FighterAnimController::EvalSixPhaseAttackCurve(const MoveDef& move, float moveTimer) {
    SixPhaseSample out{};
    float startup  = std::max(move.startup, 0.03f);
    float active   = std::max(move.active, 0.04f);
    float recovery = std::max(move.recovery, 0.06f);
    float total    = startup + active + recovery;
    float t        = std::clamp(moveTimer, 0.0f, total);
    out.progress   = t / total;

    float antEnd = startup * 0.48f;
    float actStart = startup;
    float actEnd = startup + active;
    float followEnd = actEnd + recovery * 0.32f;

    if (t < antEnd) {
        // Phase 1: Anticipation (Weight coils back, shoulders load!)
        out.phase = AttackTimelinePhase::Anticipation;
        float u = Clamp01(t / std::max(antEnd, 0.001f));
        out.windup = std::sin(u * PI * 0.5f);
        out.ext = 0.0f;
        out.follow = 0.0f;
    } else if (t < actStart) {
        // Phase 2: Explosive Acceleration (C1-smooth whip into target with zero velocity snap!)
        out.phase = AttackTimelinePhase::Acceleration;
        float u = Clamp01((t - antEnd) / std::max(actStart - antEnd, 0.001f));
        out.windup = 1.0f - Smoothstep01(u);
        out.ext = Smoothstep01(u) * 0.96f;
        out.follow = 0.0f;
    } else if (t <= actEnd) {
        // Phase 3: Contact & Active Impact (Peak kinetic extension synchronized with hit detection!)
        out.phase = AttackTimelinePhase::Contact;
        float u = Clamp01((t - actStart) / active);
        out.inActiveWindow = true;
        out.windup = 0.0f;
        // Slight crisp kinetic overshoot (1.06) right at mid-contact!
        out.ext = 0.96f + std::sin(u * PI) * 0.10f;
        out.follow = u * 0.35f;
    } else if (t < followEnd) {
        // Phase 4: Follow-Through (Rotational momentum carries naturally past contact!)
        out.phase = AttackTimelinePhase::FollowThrough;
        float u = Clamp01((t - actEnd) / std::max(followEnd - actEnd, 0.001f));
        out.windup = 0.0f;
        out.ext = LerpF(0.96f, 0.62f, Smoothstep01(u));
        out.follow = LerpF(0.35f, 1.0f, Smoothstep01(u));
    } else {
        // Phase 5 & 6: Controlled Recoil & Balanced Stance Recovery!
        out.phase = AttackTimelinePhase::Recovery;
        float u = Clamp01((t - followEnd) / std::max(total - followEnd, 0.001f));
        float ease = EaseInOutQuad(u);
        out.windup = 0.0f;
        out.ext = LerpF(0.62f, 0.0f, ease);
        out.follow = LerpF(1.0f, 0.0f, ease);
    }

    return out;
}

// =============================================================================
// Animation State Machine, Priority, Crossfade & Layered Blending
// =============================================================================
AnimPriority FighterAnimController::GetClipPriority(AnimClipId clip) {
    switch (clip) {
        case AnimClipId::Idle:
        case AnimClipId::IdlePersonality: return AnimPriority::Idle;
        case AnimClipId::WalkForward:
        case AnimClipId::WalkBack:
        case AnimClipId::SidestepLeft:
        case AnimClipId::SidestepRight:
        case AnimClipId::Turn:            return AnimPriority::Locomotion;
        case AnimClipId::HighGuard:
        case AnimClipId::LowGuard:        return AnimPriority::Defense;
        case AnimClipId::Attack:          return AnimPriority::Attack;
        case AnimClipId::GuardReaction:
        case AnimClipId::GuardBreak:
        case AnimClipId::LightHit:
        case AnimClipId::HeavyHit:
        case AnimClipId::Launch:
        case AnimClipId::WallSplat:
        case AnimClipId::Knockdown:
        case AnimClipId::GroundImpact:
        case AnimClipId::GetUp:           return AnimPriority::Reaction;
        case AnimClipId::Intro:
        case AnimClipId::Victory:
        case AnimClipId::Defeat:
        case AnimClipId::Taunt:           return AnimPriority::Presentation;
    }
    return AnimPriority::Idle;
}

float FighterAnimController::GetCrossfadeDuration(AnimClipId from, AnimClipId to) {
    // Instant crisp responsiveness for hit impacts, blocks, and attacks; lush smooth blend for idle/walk/victory!
    if (to == AnimClipId::LightHit || to == AnimClipId::HeavyHit || to == AnimClipId::Launch ||
        to == AnimClipId::GuardReaction || to == AnimClipId::GroundImpact) {
        return 0.040f;
    }
    if (to == AnimClipId::Attack) {
        return (from == AnimClipId::Attack) ? 0.045f : 0.055f;
    }
    if (to == AnimClipId::HighGuard || to == AnimClipId::LowGuard) {
        return 0.065f;
    }
    if (to == AnimClipId::GetUp || to == AnimClipId::Knockdown || to == AnimClipId::WallSplat) {
        return 0.085f;
    }
    if (to == AnimClipId::WalkForward || to == AnimClipId::WalkBack ||
        to == AnimClipId::SidestepLeft || to == AnimClipId::SidestepRight) {
        return 0.095f;
    }
    return 0.135f;
}

// Automatic Center-of-Mass (CoM) Body Balance Track:
// Shifts pelvis directly over the planted support foot and adds proportional counter-lean
// whenever a single-leg kick extends forward/upward (strict Tekken martial biomechanics!)
void ApplyBodyBalanceTrack(FighterPoseParams& p) {
    if (p.supportFoot == 0 || p.hoverLift > 0.08f) return;

    const Vector3& supFoot  = (p.supportFoot < 0) ? p.lFootOff : p.rFootOff;
    const Vector3& kickFoot = (p.supportFoot < 0) ? p.rFootOff : p.lFootOff;

    float kickHeight = std::max(0.0f, kickFoot.z - 0.14f);
    float kickFwd    = std::max(0.0f, kickFoot.x - supFoot.x);
    float balanceW   = Clamp01(kickHeight * 1.15f + kickFwd * 0.45f);
    if (balanceW < 0.02f) return;

    // 1. Shift pelvis laterally right over the supporting ankle (base of support!)
    float targetShiftR = supFoot.y * 0.72f;
    p.hipShiftR = LerpF(p.hipShiftR, targetShiftR, balanceW * 0.82f);

    // 2. Keep fore-aft CoM anchored near support foot rather than falling forward
    float targetShiftF = supFoot.x * 0.55f + kickFwd * 0.14f;
    p.hipShiftF = LerpF(p.hipShiftF, targetShiftF, balanceW * 0.48f);

    // 3. Physical counter-balance lean away from high/extended kicking leg
    float counterPitch = -std::clamp(kickHeight * 0.16f + kickFwd * 0.10f, 0.0f, 0.24f);
    float counterRoll  = static_cast<float>(p.supportFoot) * std::clamp(kickHeight * 0.20f, 0.0f, 0.24f);
    p.bodyPitch = std::clamp(p.bodyPitch + counterPitch * 0.50f, -0.68f, 0.55f);
    p.bodyRoll  = std::clamp(p.bodyRoll  + counterRoll  * 0.55f, -0.58f, 0.58f);
}

FighterPoseParams FighterAnimController::BlendPoses(const FighterPoseParams& a, const FighterPoseParams& b,
                                                    float lowerAlpha, float upperAlpha) {
    FighterPoseParams r = b;
    float la = Smoothstep01(lowerAlpha);
    float ua = Smoothstep01(upperAlpha);

    // Lower-body & root grounding blend (prevents foot snapping & sliding!)
    r.hipY          = LerpF(a.hipY,          b.hipY,          la);
    r.hipShiftF     = LerpF(a.hipShiftF,     b.hipShiftF,     la);
    r.hipShiftR     = LerpF(a.hipShiftR,     b.hipShiftR,     la);
    r.hoverLift     = LerpF(a.hoverLift,     b.hoverLift,     la);
    r.hipYaw        = LerpF(a.hipYaw,        b.hipYaw,        la);
    r.lFootYaw      = LerpF(a.lFootYaw,      b.lFootYaw,      la);
    r.rFootYaw      = LerpF(a.rFootYaw,      b.rFootYaw,      la);
    r.lFootHeelLift = LerpF(a.lFootHeelLift, b.lFootHeelLift, la);
    r.rFootHeelLift = LerpF(a.rFootHeelLift, b.rFootHeelLift, la);
    r.lFootOff      = LerpV3(a.lFootOff,     b.lFootOff,      la);
    r.rFootOff      = LerpV3(a.rFootOff,     b.rFootOff,      la);
    r.extraYaw      = a.extraYaw + WrapAngleDelta(a.extraYaw, b.extraYaw) * la;

    // Upper-body combat & reaction blend (snappy punches, crisp guard & hit snapback!)
    r.bodyPitch     = LerpF(a.bodyPitch,     b.bodyPitch,     ua);
    r.bodyRoll      = LerpF(a.bodyRoll,      b.bodyRoll,      ua);
    r.torsoTwist    = LerpF(a.torsoTwist,    b.torsoTwist,    ua);
    r.headYawBias   = LerpF(a.headYawBias,   b.headYawBias,   ua);
    r.lElbowTuck    = LerpF(a.lElbowTuck,    b.lElbowTuck,    ua);
    r.rElbowTuck    = LerpF(a.rElbowTuck,    b.rElbowTuck,    ua);
    r.lHandOff      = LerpV3(a.lHandOff,     b.lHandOff,      ua);
    r.rHandOff      = LerpV3(a.rHandOff,     b.rHandOff,      ua);

    return r;
}

void FighterAnimController::Reset(const FighterState& f) {
    initialized_ = true;
    activeClip_ = AnimClipId::Idle;
    activePriority_ = AnimPriority::Idle;
    clipTime_ = 0.0f;
    idlePersonalityTimer_ = 0.0f;
    crossfadeTime_ = 1.0f;
    crossfadeDuration_ = 0.08f;
    guardReactionTimer_ = 0.0f;
    guardBroken_ = false;
    heavyHitTimer_ = 0.0f;
    groundImpactTimer_ = 0.0f;
    tauntTimer_ = 0.0f;
    wasAirborne_ = false;
    wasInActiveAttack_ = false;
    lastWalkStepSign_ = 0;
    prevPos_ = f.pos;
    prevYaw_ = f.facingYaw;
    earSpring_.Reset();
    tailSpring_.Reset();
    ribbonSpring_.Reset();
    wingSpreadCurr_ = 0.84f;
    wingSpreadVel_ = 0.0f;
    frameEvents_.clear();

    blendedPose_ = EvaluateTargetPose(f, AnimClipId::Idle, 0.0f, 0.0f, false);
    fromPose_ = blendedPose_;
}

void FighterAnimController::SnapToState(const FighterState& f, bool showPreviewChainsaws) {
    if (!initialized_) Reset(f);
    AnimClipId clip = ResolveDesiredClip(f, 0.0f, false, false);
    activeClip_ = clip;
    activePriority_ = GetClipPriority(clip);
    clipTime_ = f.animTime;
    crossfadeTime_ = crossfadeDuration_;
    blendedPose_ = EvaluateTargetPose(f, clip, clipTime_, 0.0f, showPreviewChainsaws);
    fromPose_ = blendedPose_;
    prevPos_ = f.pos;
    prevYaw_ = f.facingYaw;
    wingSpreadCurr_ = blendedPose_.wingsFlared ? 1.14f : 0.84f;
    blendedPose_.wingSpread = wingSpreadCurr_;
}

void FighterAnimController::OnHitReceived(bool heavy, bool launched, Vector3 knockDir) {
    // Crisp capped impulses — snappy cartoon impact snapback without rubbery whip!
    float mag = launched ? 1.55f : (heavy ? 1.25f : 0.80f);
    earSpring_.ApplyImpulse({knockDir.x * mag * 0.85f, 0.35f * mag, knockDir.z * mag * 0.85f});
    tailSpring_.ApplyImpulse({knockDir.x * mag * 0.95f, 0.25f * mag, knockDir.z * mag * 0.95f});
    ribbonSpring_.ApplyImpulse({knockDir.x * mag, 0.30f * mag, knockDir.z * mag});
    if (heavy && !launched) {
        heavyHitTimer_ = 0.28f;
    }
}

void FighterAnimController::OnGuardHit(bool guardBroken, Vector3 knockDir) {
    guardReactionTimer_ = guardBroken ? 0.32f : 0.16f;
    guardBroken_ = guardBroken;
    float mag = guardBroken ? 1.15f : 0.65f;
    earSpring_.ApplyImpulse({knockDir.x * mag * 0.75f, 0.14f, knockDir.z * mag * 0.75f});
    tailSpring_.ApplyImpulse({knockDir.x * mag * 0.80f, 0.10f, knockDir.z * mag * 0.80f});
    ribbonSpring_.ApplyImpulse({knockDir.x * mag * 0.85f, 0.12f, knockDir.z * mag * 0.85f});
}

void FighterAnimController::OnGroundSlam() {
    groundImpactTimer_ = 0.22f;
    earSpring_.ApplyImpulse({0.0f, 0.95f, 0.0f});
    tailSpring_.ApplyImpulse({0.0f, 0.85f, 0.0f});
    ribbonSpring_.ApplyImpulse({0.0f, 1.05f, 0.0f});
    frameEvents_.push_back({AnimEventType::GroundSlamImpact, {0.0f, 0.04f, 0.0f}});
}

void FighterAnimController::OnAirTechEscape(Vector3 flipDir) {
    earSpring_.ApplyImpulse({-flipDir.x * 1.05f, -0.55f, -flipDir.z * 1.05f});
    tailSpring_.ApplyImpulse({-flipDir.x * 1.15f, -0.45f, -flipDir.z * 1.15f});
    ribbonSpring_.ApplyImpulse({-flipDir.x * 1.25f, -0.50f, -flipDir.z * 1.25f});
}

void FighterAnimController::TriggerTaunt() {
    if (activePriority_ <= AnimPriority::Locomotion) {
        tauntTimer_ = 0.85f;
    }
}

AnimClipId FighterAnimController::ResolveDesiredClip(const FighterState& f, float roundBannerTimer,
                                                     bool matchOver, bool isWinner) const {
    if (f.state == FighterActionState::Victory || (matchOver && isWinner)) return AnimClipId::Victory;
    if (matchOver && !isWinner) return AnimClipId::Defeat;
    if (roundBannerTimer > 0.55f && f.state == FighterActionState::Idle) return AnimClipId::Intro;

    if (f.state == FighterActionState::Airborne) return AnimClipId::Launch;
    if (f.state == FighterActionState::WallSplat) return AnimClipId::WallSplat;
    if (f.state == FighterActionState::Knockdown) {
        if (groundImpactTimer_ > 0.01f) return AnimClipId::GroundImpact;
        if (f.knockdownTimer < 0.26f) return AnimClipId::GetUp;
        return AnimClipId::Knockdown;
    }
    if (f.state == FighterActionState::HitStun) {
        return (heavyHitTimer_ > 0.01f || f.stunTimer > 0.22f) ? AnimClipId::HeavyHit : AnimClipId::LightHit;
    }
    if (f.state == FighterActionState::BlockStun || guardReactionTimer_ > 0.01f) {
        return guardBroken_ ? AnimClipId::GuardBreak : AnimClipId::GuardReaction;
    }
    if (f.state == FighterActionState::Attacking) return AnimClipId::Attack;
    if (f.state == FighterActionState::Crouch) return AnimClipId::LowGuard;
    if (f.state == FighterActionState::Sidestep) {
        Vector3 rgt{-std::sin(f.facingYaw), 0.0f, std::cos(f.facingYaw)};
        float sideDot = f.sidestepDir.x * rgt.x + f.sidestepDir.z * rgt.z;
        return (sideDot < 0.0f) ? AnimClipId::SidestepLeft : AnimClipId::SidestepRight;
    }
    if (f.state == FighterActionState::WalkForward) return AnimClipId::WalkForward;
    if (f.state == FighterActionState::WalkBack) {
        return (f.isGuardActive) ? AnimClipId::HighGuard : AnimClipId::WalkBack;
    }
    if (f.isGuardActive) return AnimClipId::HighGuard;
    if (tauntTimer_ > 0.01f) return AnimClipId::Taunt;
    if (idlePersonalityTimer_ > 3.6f) return AnimClipId::IdlePersonality;
    return AnimClipId::Idle;
}

void FighterAnimController::Update(float dt, const FighterState& f, float roundBannerTimer, bool matchOver,
                                   bool isWinner, bool inHitStop, bool showPreviewChainsaws) {
    frameEvents_.clear();
    if (!initialized_) {
        Reset(f);
    }

    float effDt = inHitStop ? (dt * 0.08f) : dt; // Crisp Tekken hit-stop freeze keeps tension razor-sharp!

    guardReactionTimer_ = std::max(0.0f, guardReactionTimer_ - effDt);
    if (guardReactionTimer_ <= 0.0f) guardBroken_ = false;
    heavyHitTimer_      = std::max(0.0f, heavyHitTimer_ - effDt);
    groundImpactTimer_  = std::max(0.0f, groundImpactTimer_ - effDt);
    tauntTimer_         = std::max(0.0f, tauntTimer_ - effDt);

    // Detect landing from Airborne -> Knockdown or ground recovery
    bool nowAirborne = (f.pos.y > 0.14f || f.state == FighterActionState::Airborne);
    if (wasAirborne_ && !nowAirborne) {
        if (f.state == FighterActionState::Knockdown) {
            OnGroundSlam();
        } else {
            earSpring_.ApplyImpulse({0.0f, -0.62f, 0.0f});
            tailSpring_.ApplyImpulse({0.0f, -0.58f, 0.0f});
            ribbonSpring_.ApplyImpulse({0.0f, -0.72f, 0.0f});
            frameEvents_.push_back({AnimEventType::Footstep, {0.0f, 0.04f, 0.0f}});
        }
    }
    wasAirborne_ = nowAirborne;

    if (f.state == FighterActionState::Idle && !f.isGuardActive) {
        idlePersonalityTimer_ += effDt;
        if (idlePersonalityTimer_ > 5.2f) idlePersonalityTimer_ = 0.0f;
    } else {
        idlePersonalityTimer_ = 0.0f;
    }

    AnimClipId desired = ResolveDesiredClip(f, roundBannerTimer, matchOver, isWinner);
    if (desired != activeClip_) {
        fromPose_ = blendedPose_;
        crossfadeDuration_ = GetCrossfadeDuration(activeClip_, desired);
        crossfadeTime_ = 0.0f;
        activeClip_ = desired;
        activePriority_ = GetClipPriority(desired);
        clipTime_ = 0.0f;
    } else {
        clipTime_ += effDt;
    }

    crossfadeTime_ = std::min(crossfadeTime_ + effDt, crossfadeDuration_);
    float baseAlpha = (crossfadeDuration_ > 0.0001f) ? (crossfadeTime_ / crossfadeDuration_) : 1.0f;

    // Layered upper-body vs lower-body blend speed:
    // Fast attacks, light hits, and guard reactions snap upper body faster while lower body settles weight smoothly!
    float upperAlpha = baseAlpha;
    float lowerAlpha = baseAlpha;
    if (activeClip_ == AnimClipId::Attack || activeClip_ == AnimClipId::LightHit ||
        activeClip_ == AnimClipId::GuardReaction || activeClip_ == AnimClipId::HighGuard) {
        upperAlpha = Clamp01(baseAlpha * 1.45f);
        lowerAlpha = Clamp01(baseAlpha * 0.88f);
    }

    FighterPoseParams target = EvaluateTargetPose(f, activeClip_, clipTime_, roundBannerTimer, showPreviewChainsaws);
    blendedPose_ = BlendPoses(fromPose_, target, lowerAlpha, upperAlpha);

    // Emit synchronized animation events (attack contact peak, footsteps, sweeps, jet wing burst!)
    if (activeClip_ == AnimClipId::Attack) {
        SixPhaseSample sp = EvalSixPhaseAttackCurve(f.currentMove, f.moveTimer);
        if (sp.inActiveWindow && !wasInActiveAttack_) {
            frameEvents_.push_back({AnimEventType::AttackContactPeak, {0.65f, 1.25f, 0.0f}});
            if (f.currentMove.anim == MoveAnimStyle::LowSweepKick || f.currentMove.anim == MoveAnimStyle::DesertSlide ||
                f.currentMove.anim == MoveAnimStyle::ThrusterSlide || f.currentMove.anim == MoveAnimStyle::SpiderCrawl) {
                frameEvents_.push_back({AnimEventType::SweepDust, {0.25f, 0.05f, 0.0f}});
            }
            if (blendedPose_.wingsFlared) {
                frameEvents_.push_back({AnimEventType::WingJetBurst, {-0.35f, 1.25f, 0.0f}});
            }
        }
        wasInActiveAttack_ = sp.inActiveWindow;
    } else {
        wasInActiveAttack_ = false;
    }

    if (activeClip_ == AnimClipId::WalkForward || activeClip_ == AnimClipId::WalkBack) {
        const auto& prof = DuelSimulation::GetProfile(f.fighter);
        if (!prof.hasWingsAndChainsaws) {
            float s = std::sin(f.animTime * 10.5f);
            int sign = (s >= 0.0f) ? 1 : -1;
            if (lastWalkStepSign_ != 0 && sign != lastWalkStepSign_) {
                frameEvents_.push_back({AnimEventType::Footstep, {0.0f, 0.04f, 0.0f}});
            }
            lastWalkStepSign_ = sign;
        }
    } else {
        lastWalkStepSign_ = 0;
    }

    // Update critically-damped Secondary Motion Springs (high damping ratio zeta ~0.82 -> crisp, zero rubber wobble!)
    float safeDt = std::max(dt, 0.001f);
    Vector3 worldVel{
        (f.pos.x - prevPos_.x) / safeDt,
        (f.pos.y - prevPos_.y) / safeDt,
        (f.pos.z - prevPos_.z) / safeDt
    };
    // Clamp velocity spike on round reset teleports!
    if (std::fabs(worldVel.x) > 18.0f || std::fabs(worldVel.z) > 18.0f) {
        worldVel = {0.0f, 0.0f, 0.0f};
        earSpring_.Reset();
        tailSpring_.Reset();
        ribbonSpring_.Reset();
    }
    float yawVel = WrapAngleDelta(prevYaw_, f.facingYaw) / safeDt;
    if (std::fabs(yawVel) > 18.0f) yawVel = 0.0f;

    Vector3 rgtFlat{-std::sin(f.facingYaw), 0.0f, std::cos(f.facingYaw)};
    // Ears, tail & ribbons trail crisply behind linear acceleration & spin without stretching!
    Vector3 earTarget{
        -worldVel.x * 0.018f - rgtFlat.x * yawVel * 0.012f,
        -worldVel.y * 0.014f,
        -worldVel.z * 0.018f - rgtFlat.z * yawVel * 0.012f
    };
    Vector3 tailTarget{
        -worldVel.x * 0.022f - rgtFlat.x * yawVel * 0.020f,
        -worldVel.y * 0.016f,
        -worldVel.z * 0.022f - rgtFlat.z * yawVel * 0.020f
    };
    Vector3 ribbonTarget{
        -worldVel.x * 0.030f - rgtFlat.x * yawVel * 0.018f,
        -worldVel.y * 0.020f,
        -worldVel.z * 0.030f - rgtFlat.z * yawVel * 0.018f
    };

    earSpring_.Update(effDt, earTarget, 148.0f, 21.5f, 0.14f);
    tailSpring_.Update(effDt, tailTarget, 112.0f, 18.5f, 0.16f);
    ribbonSpring_.Update(effDt, ribbonTarget, 96.0f, 16.5f, 0.18f);

    float targetSpread = blendedPose_.wingsFlared ? 1.18f : (0.84f + std::min(std::fabs(worldVel.x) * 0.04f, 0.16f));
    float wingAcc = (targetSpread - wingSpreadCurr_) * 85.0f - wingSpreadVel_ * 16.0f;
    wingSpreadVel_ += wingAcc * std::min(effDt, 0.025f);
    wingSpreadCurr_ = std::clamp(wingSpreadCurr_ + wingSpreadVel_ * std::min(effDt, 0.025f), 0.72f, 1.28f);

    blendedPose_.earSway       = earSpring_.value;
    blendedPose_.tailSway      = tailSpring_.value;
    blendedPose_.ribbonSway    = ribbonSpring_.value;
    blendedPose_.hairSway      = earSpring_.value;
    blendedPose_.clothSway     = ribbonSpring_.value;
    blendedPose_.wingSpread    = wingSpreadCurr_;
    blendedPose_.wingFlapBoost = std::clamp(wingSpreadVel_ * 0.08f, -0.10f, 0.14f);

    prevPos_ = f.pos;
    prevYaw_ = f.facingYaw;
}

// =============================================================================
// Full Base + 14-Fighter Character-Specific Procedural Pose Evaluator
// =============================================================================
FighterPoseParams FighterAnimController::EvaluateTargetPose(const FighterState& f, AnimClipId clip,
                                                            float clipTime, float roundBannerTimer,
                                                            bool showPreviewChainsaws) {
    const auto& prof = DuelSimulation::GetProfile(f.fighter);
    FighterPoseParams p{};
    p.isFemale = (prof.bodyType == FighterBodyType::AgileFemale);

    if (prof.bodyType == FighterBodyType::AgileFemale) {
        p.heightScale = 0.96f; p.shoulderHalf = 0.185f; p.hipHalf = 0.130f;
        p.waistR = 0.105f; p.chestR = 0.145f; p.limbScale = 0.84f;
    } else if (prof.bodyType == FighterBodyType::HeavyMuscular) {
        p.heightScale = 1.08f; p.shoulderHalf = 0.275f; p.hipHalf = 0.155f;
        p.waistR = 0.165f; p.chestR = 0.225f; p.limbScale = 1.18f;
    } else if (prof.bodyType == FighterBodyType::LeanMale) {
        p.heightScale = 1.01f; p.shoulderHalf = 0.215f; p.hipHalf = 0.130f;
        p.waistR = 0.125f; p.chestR = 0.172f; p.limbScale = 0.94f;
    }

    float H = p.heightScale;
    float t = f.animTime;
    float breath = std::sin(t * 4.2f) * 0.020f;
    p.hipY = 0.92f * H + breath;
    p.chainsawsActive = showPreviewChainsaws;

    // -------------------------------------------------------------------------
    // 1. CHARACTER-SPECIFIC FIGHTING IDLE STANCES (ALL 14 UNIQUE PERSONALITIES)
    // -------------------------------------------------------------------------
    switch (prof.stance) {
        case FighterStance::KarateMishima: {
            p.hipY = 0.87f * H + std::sin(t * 4.4f) * 0.018f;
            p.bodyPitch = 0.10f;
            p.torsoTwist = 0.24f + std::sin(t * 2.2f) * 0.03f;
            p.lHandOff = {0.42f, -0.18f, 1.32f + breath};
            p.rHandOff = {0.14f,  0.22f, 1.10f - breath};
            p.lFootOff = {0.26f, -0.18f, 0.07f};
            p.rFootOff = {-0.28f, 0.20f, 0.07f};
            break;
        }
        case FighterStance::AlisaHover: {
            p.hoverLift = 0.09f + std::sin(t * 3.6f) * 0.042f;
            p.hipY = 0.94f * H + p.hoverLift;
            p.bodyPitch = 0.06f;
            p.bodyRoll = std::sin(t * 2.1f) * 0.045f;
            p.torsoTwist = -0.14f + std::cos(t * 2.1f) * 0.04f;
            p.lHandOff = {0.32f, -0.24f, 1.24f + p.hoverLift + std::sin(t * 3.6f) * 0.03f};
            p.rHandOff = {0.24f,  0.26f, 1.18f + p.hoverLift - std::sin(t * 3.6f) * 0.03f};
            p.lFootOff = {0.12f, -0.14f, 0.09f + p.hoverLift * 0.65f};
            p.rFootOff = {-0.18f, 0.14f, 0.13f + p.hoverLift * 0.85f};
            break;
        }
        case FighterStance::TaekwondoFlamingo: {
            float bounce = std::fabs(std::sin(t * 6.8f));
            p.hipY = 0.91f * H + bounce * 0.060f;
            p.torsoTwist = 0.34f;
            p.lHandOff = {0.28f, -0.18f, 1.34f + bounce * 0.05f};
            p.rHandOff = {0.06f,  0.24f, 1.24f + bounce * 0.05f};
            p.lFootOff = {0.28f, -0.16f, 0.07f + bounce * 0.11f};
            p.rFootOff = {-0.26f, 0.18f, 0.07f};
            break;
        }
        case FighterStance::PowerBrawler: {
            p.hipY = 0.89f * H + std::sin(t * 3.4f) * 0.022f;
            p.bodyPitch = 0.13f;
            p.torsoTwist = -0.18f;
            p.lHandOff = {0.36f, -0.32f, 1.26f + breath};
            p.rHandOff = {0.28f,  0.34f, 1.16f - breath};
            p.lFootOff = {0.24f, -0.26f, 0.08f};
            p.rFootOff = {-0.26f, 0.26f, 0.08f};
            break;
        }
        case FighterStance::BoxerPeekaboo: {
            float weave = std::sin(t * 5.6f);
            float bob = std::fabs(std::cos(t * 5.6f));
            p.hipY = 0.88f * H - bob * 0.055f;
            p.hipShiftR = weave * 0.12f;
            p.bodyPitch = 0.16f;
            p.bodyRoll = weave * 0.14f;
            p.torsoTwist = weave * 0.22f;
            p.lHandOff = {0.38f, -0.12f + weave * 0.10f, 1.38f - bob * 0.06f};
            p.rHandOff = {0.34f,  0.14f + weave * 0.10f, 1.36f - bob * 0.06f};
            p.lFootOff = {0.22f, -0.22f, 0.07f};
            p.rFootOff = {-0.24f, 0.22f, 0.07f};
            break;
        }
        case FighterStance::CapoeiraGinga: {
            float ginga = std::sin(t * 4.4f);
            float stepDip = std::fabs(std::cos(t * 4.4f));
            p.hipY = 0.83f * H - stepDip * 0.06f;
            p.hipShiftR = ginga * 0.19f;
            p.bodyPitch = 0.15f;
            p.bodyRoll = -ginga * 0.15f;
            p.torsoTwist = ginga * 0.36f;
            p.lHandOff = {0.34f - ginga * 0.16f, -0.24f + ginga * 0.18f, 1.24f + ginga * 0.08f};
            p.rHandOff = {0.34f + ginga * 0.16f,  0.24f + ginga * 0.18f, 1.24f - ginga * 0.08f};
            p.lFootOff = {0.16f + ginga * 0.26f, -0.24f, 0.07f + std::max(0.0f, -ginga) * 0.08f};
            p.rFootOff = {0.16f - ginga * 0.26f,  0.24f, 0.07f + std::max(0.0f,  ginga) * 0.08f};
            break;
        }
        case FighterStance::DesertFalcon: {
            p.hipY = 0.91f * H + std::sin(t * 3.8f) * 0.018f;
            p.bodyPitch = 0.08f;
            p.torsoTwist = 0.28f;
            p.lHandOff = {0.42f, -0.14f, 1.38f + breath};
            p.rHandOff = {0.22f,  0.18f, 1.22f - breath};
            p.lFootOff = {0.24f, -0.18f, 0.07f};
            p.rFootOff = {-0.26f, 0.18f, 0.07f};
            break;
        }
        case FighterStance::ZafinaTarantula: {
            float sway = std::sin(t * 3.2f);
            p.hipY = 0.68f * H + std::sin(t * 6.4f) * 0.025f;
            p.hipShiftR = sway * 0.14f;
            p.bodyPitch = 0.36f;
            p.bodyRoll = sway * 0.14f;
            p.torsoTwist = -0.32f + sway * 0.18f;
            p.lHandOff = {0.44f, -0.26f + sway * 0.08f, 0.98f + sway * 0.06f};
            p.rHandOff = {0.36f,  0.30f + sway * 0.08f, 1.18f - sway * 0.06f};
            p.lFootOff = {0.32f, -0.24f, 0.07f};
            p.rFootOff = {-0.30f, 0.24f, 0.07f};
            break;
        }
        case FighterStance::SamuraiSword: {
            float sway = std::sin(t * 3.4f);
            p.hipY = 0.86f * H + std::sin(t * 3.4f) * 0.03f;
            p.bodyPitch = 0.12f;
            p.torsoTwist = -0.36f;
            p.lHandOff = {0.38f, -0.16f, 1.36f + sway * 0.03f};
            p.rHandOff = {0.28f,  0.30f, 1.04f - sway * 0.03f};
            p.lFootOff = {0.26f, -0.20f, 0.07f};
            p.rFootOff = {-0.26f, 0.22f, 0.07f};
            break;
        }
        case FighterStance::PhoenixKungFu: {
            float circle = std::sin(t * 5.0f), cosC = std::cos(t * 5.0f);
            p.hipY = 0.78f * H + std::fabs(circle) * 0.035f;
            p.bodyPitch = 0.16f;
            p.torsoTwist = 0.22f + circle * 0.14f;
            p.lHandOff = {0.38f + cosC * 0.06f, -0.18f + circle * 0.06f, 1.18f + circle * 0.05f};
            p.rHandOff = {0.22f - cosC * 0.06f,  0.22f - circle * 0.06f, 1.06f - circle * 0.05f};
            p.lFootOff = {0.24f, -0.16f, 0.07f};
            p.rFootOff = {-0.24f, 0.18f, 0.07f};
            break;
        }
        case FighterStance::DragonJKD: {
            float hop = std::fabs(std::sin(t * 8.2f));
            p.hipY = 0.89f * H + hop * 0.055f;
            p.bodyPitch = 0.10f;
            p.torsoTwist = 0.36f;
            p.lHandOff = {0.44f + hop * 0.05f, -0.14f, 1.34f + hop * 0.04f};
            p.rHandOff = {0.16f,  0.22f, 1.24f + hop * 0.04f};
            p.lFootOff = {0.28f, -0.18f, 0.07f + hop * 0.07f};
            p.rFootOff = {-0.26f, 0.18f, 0.07f};
            break;
        }
        case FighterStance::SamboCommando: {
            p.hipY = 0.86f * H + std::sin(t * 3.0f) * 0.016f;
            p.bodyPitch = 0.22f;
            p.torsoTwist = 0.24f;
            p.lHandOff = {0.44f, -0.16f, 1.26f};
            p.rHandOff = {0.10f,  0.26f, 1.14f};
            p.lFootOff = {0.26f, -0.22f, 0.07f};
            p.rFootOff = {-0.28f, 0.22f, 0.07f};
            break;
        }
        case FighterStance::LuchaWrestler: {
            float bounce = std::fabs(std::sin(t * 5.2f));
            p.hipY = 0.83f * H + bounce * 0.045f;
            p.bodyPitch = 0.24f;
            p.torsoTwist = -0.12f;
            p.lHandOff = {0.40f, -0.34f, 1.18f + bounce * 0.04f};
            p.rHandOff = {0.36f,  0.34f, 1.14f + bounce * 0.04f};
            p.lFootOff = {0.26f, -0.28f, 0.08f};
            p.rFootOff = {-0.26f, 0.28f, 0.08f};
            break;
        }
        case FighterStance::ElegantSavate: {
            float grace = std::sin(t * 4.0f);
            p.hipY = 0.94f * H + std::fabs(grace) * 0.032f;
            p.bodyPitch = -0.02f;
            p.torsoTwist = 0.26f;
            p.lHandOff = {0.32f, -0.20f, 1.38f + grace * 0.03f};
            p.rHandOff = {0.16f,  0.24f, 1.22f - grace * 0.03f};
            p.lFootOff = {0.22f, -0.14f, 0.07f};
            p.rFootOff = {-0.22f, 0.14f, 0.09f + std::max(0.0f, grace) * 0.05f};
            break;
        }
    }

    // -------------------------------------------------------------------------
    // 2. CLIP-SPECIFIC MOVEMENT, DEFENSE, REACTIONS & PRESENTATION!
    // -------------------------------------------------------------------------
    switch (clip) {
        case AnimClipId::Idle:
            break;

        case AnimClipId::IdlePersonality: {
            // Subtle martial artist idle personality (fist clench / shoulder roll / hover spin!)
            float u = std::sin(Clamp01(clipTime / 1.4f) * PI);
            if (prof.hasWingsAndChainsaws) {
                p.wingsFlared = true;
                p.hoverLift += u * 0.06f;
                p.hipY += u * 0.06f;
                p.bodyRoll += u * 0.12f;
                p.lHandOff.z += u * 0.10f;
            } else {
                // Karate shoulder roll & glove-tighten breath
                p.hipY -= u * 0.04f;
                p.torsoTwist += u * 0.16f;
                p.rHandOff.x += u * 0.14f;
                p.rHandOff.z += u * 0.08f;
            }
            break;
        }

        case AnimClipId::WalkForward:
        case AnimClipId::WalkBack: {
            float dir = (clip == AnimClipId::WalkForward) ? 1.0f : -1.0f;
            if (prof.hasWingsAndChainsaws) {
                // Alina jet-wing-assisted combat glide!
                p.wingsFlared = true;
                p.bodyPitch = 0.24f * dir;
                p.hipY = 0.96f * H + 0.13f + std::sin(t * 8.0f) * 0.025f;
                p.lFootOff = {-0.14f * dir, -0.14f, 0.16f};
                p.rFootOff = {-0.28f * dir,  0.14f, 0.22f};
                p.lHandOff = {0.26f, -0.26f, 1.24f};
                p.rHandOff = {0.18f,  0.28f, 1.18f};
            } else {
                // Natural heel-to-toe martial arts footwork with hip bob & counter-arm sway!
                float cyc = std::sin(t * 10.5f);
                float lift = std::cos(t * 10.5f);
                p.hipY += std::fabs(cyc) * 0.036f - 0.015f;
                p.bodyPitch = (dir > 0.0f) ? 0.15f : -0.05f;
                p.torsoTwist += cyc * 0.14f * dir;
                p.lFootOff.x =  cyc * 0.34f * dir;
                p.rFootOff.x = -cyc * 0.34f * dir;
                p.lFootOff.z = 0.07f + std::max(0.0f,  lift * dir) * 0.13f;
                p.rFootOff.z = 0.07f + std::max(0.0f, -lift * dir) * 0.13f;
                p.lHandOff.x -= cyc * 0.07f * dir;
                p.rHandOff.x += cyc * 0.07f * dir;
            }
            break;
        }

        case AnimClipId::SidestepLeft:
        case AnimClipId::SidestepRight: {
            float s = (clip == AnimClipId::SidestepLeft) ? -1.0f : 1.0f;
            float u = std::sin(Clamp01(clipTime / 0.24f) * PI);
            p.hipY = 0.82f * H;
            p.bodyRoll = -s * 0.26f * (0.4f + 0.6f * u);
            p.torsoTwist = s * 0.44f;
            p.hipShiftR = s * 0.14f * u;
            p.lFootOff = {0.14f, -0.24f + s * 0.10f, 0.07f + std::max(0.0f, -s) * 0.12f * u};
            p.rFootOff = {-0.14f, 0.24f + s * 0.10f, 0.07f + std::max(0.0f,  s) * 0.12f * u};
            if (prof.hasWingsAndChainsaws) p.wingsFlared = true;
            break;
        }

        case AnimClipId::Turn: {
            p.torsoTwist = std::sin(Clamp01(clipTime / 0.16f) * PI) * 0.35f;
            break;
        }

        case AnimClipId::HighGuard: {
            // Tight chin-tucked Tekken standing guard (forearms crossed shielding face & temple!)
            p.hipY = 0.85f * H;
            p.bodyPitch = 0.12f;
            p.torsoTwist = 0.18f;
            p.lHandOff = {0.36f, -0.10f, 1.44f};
            p.rHandOff = {0.34f,  0.10f, 1.42f};
            p.lFootOff = {0.24f, -0.20f, 0.07f};
            p.rFootOff = {-0.28f, 0.22f, 0.07f};
            break;
        }

        case AnimClipId::LowGuard: {
            // Grounded crouching Tekken low guard!
            p.hipY = 0.56f * H;
            p.bodyPitch = 0.26f;
            p.lHandOff = {0.38f, -0.16f, 0.96f};
            p.rHandOff = {0.34f,  0.16f, 0.94f};
            p.lFootOff = {0.28f, -0.24f, 0.07f};
            p.rFootOff = {-0.24f, 0.24f, 0.07f};
            break;
        }

        case AnimClipId::GuardReaction: {
            float recoil = std::sin(Clamp01(clipTime / 0.16f) * PI);
            p.hipY = 0.83f * H - recoil * 0.04f;
            p.hipShiftF = -recoil * 0.12f;
            p.bodyPitch = -0.14f * recoil;
            p.lHandOff = {0.34f - recoil * 0.06f, -0.11f, 1.44f};
            p.rHandOff = {0.32f - recoil * 0.06f,  0.11f, 1.42f};
            break;
        }

        case AnimClipId::GuardBreak: {
            float recoil = std::sin(Clamp01(clipTime / 0.30f) * PI);
            p.hipY = 0.82f * H;
            p.hipShiftF = -recoil * 0.20f;
            p.bodyPitch = -0.34f * recoil;
            p.lHandOff = {0.10f, -0.44f, 1.38f};
            p.rHandOff = {0.10f,  0.44f, 1.34f};
            break;
        }

        case AnimClipId::LightHit: {
            float recoil = std::sin(Clamp01(clipTime / 0.18f) * PI);
            p.hipY = 0.87f * H;
            p.hipShiftF = -recoil * 0.10f;
            p.bodyPitch = -0.26f * recoil;
            p.torsoTwist = 0.30f * recoil;
            p.lHandOff = {0.16f, -0.34f, 1.32f};
            p.rHandOff = {0.14f,  0.34f, 1.28f};
            break;
        }

        case AnimClipId::HeavyHit: {
            float recoil = std::sin(Clamp01(clipTime / 0.28f) * PI);
            p.hipY = 0.80f * H - recoil * 0.06f;
            p.hipShiftF = -recoil * 0.22f;
            p.bodyPitch = 0.34f * recoil; // Deep gut-fold stagger!
            p.torsoTwist = -0.42f * recoil;
            p.lHandOff = {0.26f, -0.24f, 1.02f};
            p.rHandOff = {0.22f,  0.26f, 0.98f};
            break;
        }

        case AnimClipId::Launch: {
            // Crisp weighted Smash/Tekken parabola driven by actual vertical velocity (ZERO rubbery midair wobble!)
            float velNorm = std::clamp(f.vel.y / 6.5f, -1.0f, 1.0f);
            p.bodyPitch = LerpF(-1.26f, -0.58f, velNorm * 0.5f + 0.5f);
            p.bodyRoll  = 0.08f * (1.0f - std::fabs(velNorm));
            p.hipY = 0.88f * H;
            // Compact defensive airborne tuck (natural bent arms & curled knees — never stretched or awkward!)
            p.lHandOff = {0.14f, -0.28f, 1.02f};
            p.rHandOff = {0.10f,  0.28f, 0.98f};
            p.lFootOff = {0.26f, -0.16f, 0.42f};
            p.rFootOff = {0.16f,  0.18f, 0.32f};
            break;
        }

        case AnimClipId::WallSplat: {
            p.bodyPitch = -0.52f;
            p.hipY = 0.82f * H;
            p.lHandOff = {-0.06f, -0.34f, 1.24f};
            p.rHandOff = {-0.06f,  0.34f, 1.20f};
            p.lFootOff = {0.24f, -0.18f, 0.12f};
            p.rFootOff = {0.18f,  0.18f, 0.14f};
            break;
        }

        case AnimClipId::GroundImpact: {
            // Crisp damped single thud on mat (weighted impact, zero stretchy limb bounce!)
            float u = Clamp01(clipTime / 0.20f);
            float thudBounce = std::sin(u * PI) * (1.0f - u * 0.65f);
            p.bodyPitch = -1.34f;
            p.hipY = (0.28f + thudBounce * 0.10f) * H;
            p.lHandOff = {-0.20f, -0.34f, 0.24f + thudBounce * 0.08f};
            p.rHandOff = {-0.20f,  0.34f, 0.24f + thudBounce * 0.08f};
            p.lFootOff = {0.42f, -0.16f, 0.14f + thudBounce * 0.08f};
            p.rFootOff = {0.38f,  0.16f, 0.14f + thudBounce * 0.08f};
            break;
        }

        case AnimClipId::Knockdown: {
            // Grounded natural lying-on-back pose with softly bent knees & arms resting cleanly on the mat
            p.bodyPitch = -1.36f;
            p.hipY = 0.27f * H;
            p.lHandOff = {-0.22f, -0.32f, 0.20f};
            p.rHandOff = {-0.22f,  0.32f, 0.20f};
            p.lFootOff = {0.42f, -0.16f, 0.11f};
            p.rFootOff = {0.38f,  0.16f, 0.11f};
            break;
        }

        case AnimClipId::GetUp: {
            float u = Smoothstep01(1.0f - std::clamp(f.knockdownTimer / 0.26f, 0.0f, 1.0f));
            if (prof.hasWingsAndChainsaws) {
                // Alina Mechanical Gyro-Thruster Recovery!
                p.wingsFlared = true;
                p.bodyPitch = LerpF(-1.10f, 0.06f, u);
                p.hipY = LerpF(0.42f, 0.98f, u) * H;
                p.lHandOff = {0.18f, -0.34f, LerpF(0.65f, 1.24f, u)};
                p.rHandOff = {0.18f,  0.34f, LerpF(0.65f, 1.18f, u)};
                p.lFootOff = {0.12f, -0.14f, LerpF(0.14f, 0.12f, u)};
                p.rFootOff = {-0.14f, 0.14f, LerpF(0.18f, 0.14f, u)};
            } else {
                // Martial-arts push-up & knee spring recovery!
                p.bodyPitch = LerpF(-0.90f, 0.14f, u);
                p.hipY = LerpF(0.38f, 0.87f, u) * H;
                p.lHandOff = {0.26f, -0.24f, LerpF(0.32f, 1.26f, u)};
                p.rHandOff = {0.22f,  0.24f, LerpF(0.32f, 1.12f, u)};
                p.lFootOff = {0.24f, -0.18f, 0.07f};
                p.rFootOff = {-0.24f, 0.18f, 0.07f};
            }
            break;
        }

        case AnimClipId::Intro: {
            float u = Smoothstep01(Clamp01((1.15f - roundBannerTimer) / 0.60f));
            if (prof.hasWingsAndChainsaws) {
                // Alina spreads wings & locks cyber-stance flourish!
                p.wingsFlared = true;
                p.chainsawsActive = (u > 0.30f && u < 0.85f);
                p.hoverLift = 0.16f;
                p.hipY = 1.06f * H;
                p.lHandOff = {0.28f, -0.34f, 1.38f};
                p.rHandOff = {0.28f,  0.34f, 1.38f};
            } else {
                // Ryuji martial salute -> drops into Mishima combat stance!
                p.hipY = LerpF(0.98f, 0.87f, u) * H;
                p.torsoTwist = LerpF(0.0f, 0.24f, u);
                p.lHandOff = {0.36f, -0.10f, LerpF(1.36f, 1.32f, u)};
                p.rHandOff = {0.36f,  0.10f, LerpF(1.36f, 1.10f, u)};
            }
            break;
        }

        case AnimClipId::Victory: {
            float pump = std::fabs(std::sin(t * 5.2f));
            p.hipY = (0.94f + pump * 0.05f) * H;
            p.bodyPitch = -0.08f;
            if (prof.hasWingsAndChainsaws) {
                p.wingsFlared = true;
                p.hoverLift = 0.18f + pump * 0.08f;
                p.hipY = 1.08f * H + pump * 0.08f;
                p.lHandOff = {0.24f, -0.34f, 1.56f + pump * 0.10f};
                p.rHandOff = {0.24f,  0.34f, 1.56f + pump * 0.10f};
            } else {
                p.rHandOff = {0.22f,  0.26f, 1.72f + pump * 0.12f};
                p.lHandOff = {0.20f, -0.26f, 1.24f};
            }
            break;
        }

        case AnimClipId::Defeat: {
            p.hipY = 0.44f * H;
            p.bodyPitch = 0.62f;
            p.lHandOff = {0.22f, -0.26f, 0.50f};
            p.rHandOff = {0.22f,  0.26f, 0.50f};
            p.lFootOff = {-0.14f, -0.20f, 0.07f};
            p.rFootOff = {-0.26f,  0.20f, 0.07f};
            break;
        }

        case AnimClipId::Taunt: {
            float u = std::sin(Clamp01(clipTime / 0.85f) * PI);
            p.hipY = 0.94f * H;
            p.bodyPitch = -0.10f * u;
            p.lHandOff = {0.42f, -0.14f, 1.42f + u * 0.16f};
            p.rHandOff = {0.16f,  0.28f, 1.12f};
            if (prof.hasWingsAndChainsaws) p.wingsFlared = true;
            break;
        }

        case AnimClipId::Attack: {
            // -----------------------------------------------------------------
            // 3. 6-PHASE TEKKEN COMBAT ANIMATIONS (STRICT MARTIAL BIOMECHANICS!)
            //    Ground Pivot -> Pelvis hipYaw -> Chest torsoTwist -> Strike!
            // -----------------------------------------------------------------
            SixPhaseSample s = EvalSixPhaseAttackCurve(f.currentMove, f.moveTimer);
            p.attackPhase = s.phase;
            float w = s.windup;
            float ext = s.ext;
            float fol = s.follow;
            float prog = s.progress;
            bool trailActive = (s.phase == AttackTimelinePhase::Acceleration ||
                                s.phase == AttackTimelinePhase::Contact ||
                                s.phase == AttackTimelinePhase::FollowThrough);

            // Style-authentic off-hand posture: hikite hip chamber (Karate/TKD/Samurai/KungFu/Dragon) vs tight chin guard (Boxing/Power)!
            const bool usesHikite = (f.fighter == FighterId::Ryuji || f.fighter == FighterId::Taiga ||
                                     f.fighter == FighterId::Kenshin || f.fighter == FighterId::Meilin ||
                                     f.fighter == FighterId::Drago);
            auto offHandLeft = [&](float pullAmt) -> Vector3 {
                return usesHikite
                    ? Vector3{-0.06f - pullAmt * 0.08f, -0.22f, 0.94f}  // Crisp hikite tucked right on left hip!
                    : Vector3{0.24f, -0.14f, 1.32f};                    // Tight boxing chin-guard!
            };
            auto offHandRight = [&](float pullAmt) -> Vector3 {
                return usesHikite
                    ? Vector3{-0.06f - pullAmt * 0.08f,  0.22f, 0.94f}  // Crisp hikite tucked right on right hip!
                    : Vector3{0.22f,  0.14f, 1.32f};                    // Tight boxing chin-guard!
            };

            switch (f.currentMove.anim) {
                case MoveAnimStyle::LeftJab: {
                    // Snappy lead jab: quick hip snap (+hipYaw) -> lead shoulder drive, rear hand locked tight!
                    p.hipShiftF = -w * 0.05f + ext * 0.16f;
                    p.hipYaw    = -0.14f * w + (0.34f * ext + 0.08f * fol);
                    p.torsoTwist = -0.10f * w + (0.28f * ext + 0.06f * fol);
                    p.bodyPitch = 0.10f + 0.09f * ext;
                    p.lFootYaw  = 0.18f * ext;
                    p.rFootYaw  = 0.24f * ext;
                    p.rFootHeelLift = 0.04f * ext;
                    p.lElbowTuck = 0.86f;
                    p.rElbowTuck = 0.94f;
                    p.lHandOff = {0.30f - w * 0.14f + ext * 0.84f, -0.04f, 1.44f + ext * 0.04f};
                    p.rHandOff = offHandRight(ext);
                    p.lFootOff = {0.26f + ext * 0.06f, -0.17f, 0.07f};
                    p.rFootOff = {-0.24f, 0.19f, 0.07f};
                    p.trailLeftHand = trailActive;
                    break;
                }
                case MoveAnimStyle::RightStraight: {
                    // Power cross / Deathfist: rear heel lifts & pivots in -> full pelvis torque (-hipYaw) -> chest whips through!
                    bool isDeathfist = (f.fighter == FighterId::Bara && f.currentMove.damage >= 22.0f);
                    p.fireFist = isDeathfist && (s.phase != AttackTimelinePhase::Recovery);
                    p.hipShiftF = -w * (isDeathfist ? 0.16f : 0.08f) + ext * (isDeathfist ? 0.42f : 0.26f);
                    p.hipShiftR = -0.06f * ext;
                    p.hipY = (0.85f - w * 0.06f - ext * 0.04f) * H;
                    p.hipYaw    = 0.24f * w - (isDeathfist ? 0.72f : 0.60f) * ext - 0.12f * fol;
                    p.torsoTwist = 0.18f * w - (isDeathfist ? 0.36f : 0.30f) * ext - 0.08f * fol;
                    p.bodyPitch = (isDeathfist ? 0.30f : 0.22f) * ext;
                    p.lFootYaw  = -0.22f * ext;
                    p.rFootYaw  = -0.58f * ext;
                    p.rFootHeelLift = 0.08f * ext;
                    p.lElbowTuck = 0.92f;
                    p.rElbowTuck = 0.86f;
                    p.rHandOff = {0.18f - w * 0.22f + ext * (isDeathfist ? 1.12f : 0.98f), 0.02f, isDeathfist ? 1.38f : 1.44f};
                    p.lHandOff = offHandLeft(ext);
                    p.lFootOff = {0.30f + ext * 0.08f, -0.18f, 0.07f};
                    p.rFootOff = {-0.28f, 0.20f, 0.07f};
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::ElectricUppercut: {
                    // MISHIMA ELECTRIC WIND GOD FIST: deep crouch-dash coil -> explosive hip corkscrew upward!
                    p.electricFist = (s.phase != AttackTimelinePhase::Recovery);
                    p.hipShiftF = -w * 0.10f + ext * 0.32f;
                    p.hipShiftR = -0.06f * ext;
                    p.hipY = (0.82f - w * 0.18f + ext * 0.16f) * H;
                    p.hipYaw    = 0.46f * w - (0.62f * ext + 0.14f * fol);
                    p.torsoTwist = 0.24f * w - (0.34f * ext + 0.08f * fol);
                    p.bodyPitch = 0.24f * w - 0.14f * ext;
                    p.bodyRoll  = 0.14f * w - 0.12f * ext;
                    p.lFootYaw  = -0.26f * ext;
                    p.rFootYaw  = -0.62f * ext;
                    p.rFootHeelLift = 0.09f * ext;
                    p.lElbowTuck = 0.94f;
                    p.rElbowTuck = 0.90f; // Elbow stays directly underneath rising uppercut fist!
                    p.rHandOff = {0.20f - w * 0.14f + ext * 0.58f, 0.14f * w + 0.02f,
                                  0.82f - w * 0.14f + ext * 1.04f};
                    p.lHandOff = offHandLeft(ext);
                    p.lFootOff = {0.36f + ext * 0.08f, -0.18f, 0.07f};
                    p.rFootOff = {-0.26f, 0.20f, 0.07f + ext * 0.06f};
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::UppercutLaunch: {
                    p.hipShiftF = -w * 0.08f + ext * 0.24f;
                    p.hipY = (0.80f - w * 0.12f + ext * 0.18f) * H;
                    p.hipYaw    = 0.34f * w - (0.50f * ext + 0.10f * fol);
                    p.torsoTwist = 0.18f * w - (0.28f * ext + 0.06f * fol);
                    p.bodyPitch = 0.18f * w - 0.10f * ext;
                    p.rFootYaw  = -0.48f * ext;
                    p.rFootHeelLift = 0.07f * ext;
                    p.lElbowTuck = 0.92f;
                    p.rElbowTuck = 0.90f;
                    p.rHandOff = {0.24f - w * 0.14f + ext * 0.50f, 0.04f, 0.86f - w * 0.12f + ext * 0.92f};
                    p.lHandOff = offHandLeft(ext);
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::SpinBackfist: {
                    p.extraYaw = prog * 2.0f * PI;
                    p.headYawBias = 0.85f;
                    p.hipShiftF = -w * 0.06f + ext * 0.22f;
                    p.hipYaw    = -0.20f * w + (0.45f * ext + 0.12f * fol);
                    p.torsoTwist = -0.14f * w + (0.36f * ext + 0.10f * fol);
                    p.lElbowTuck = 0.90f;
                    p.rElbowTuck = 0.42f;
                    p.rHandOff = {0.28f + ext * 0.56f, 0.12f - fol * 0.16f, 1.34f};
                    p.lHandOff = offHandLeft(ext);
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::DoublePalmThrust: {
                    p.hipShiftF = -w * 0.14f + ext * 0.28f;
                    p.bodyPitch = 0.26f * ext;
                    p.rFootHeelLift = 0.06f * ext;
                    p.lElbowTuck = 0.88f;
                    p.rElbowTuck = 0.88f;
                    p.lHandOff = {0.28f - w * 0.20f + ext * 0.58f, -0.12f, 1.30f};
                    p.rHandOff = {0.28f - w * 0.20f + ext * 0.58f,  0.12f, 1.30f};
                    p.trailLeftHand = trailActive;
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::FrontKick: {
                    // Mae Geri: planted left foot pivots outward (-0.38 rad), pelvis shifts onto left leg, knee chambers then snaps!
                    p.supportFoot = -1;
                    p.lFootYaw  = -0.38f * std::max(w, ext);
                    p.hipYaw    = 0.16f * w - (0.34f * ext + 0.08f * fol);
                    p.torsoTwist = 0.12f * ext; // Slight upper-body counter-balance keeps chest squared & balanced!
                    p.bodyPitch = -0.14f * ext;
                    p.bodyRoll  = -0.10f * ext;
                    p.lElbowTuck = 0.90f;
                    p.rElbowTuck = 0.90f;
                    p.rFootOff = {0.18f - w * 0.04f + ext * 0.78f, 0.04f, 0.26f + w * 0.36f + ext * 0.84f};
                    p.lFootOff = {-0.12f, -0.16f, 0.07f};
                    // Tight martial guard during front kick (ZERO T-pose!)
                    p.lHandOff = {0.26f, -0.16f, 1.28f};
                    p.rHandOff = {0.14f,  0.18f, 1.18f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::HighKick: {
                    // Tekken Roundhouse (Mawashi Geri):
                    // Left support foot pivots -62 deg -> pelvis turns over -54 deg (hipYaw = -0.94!) -> CoM counter-lean!
                    p.supportFoot = -1;
                    p.lFootYaw  = -1.08f * std::max(w * 0.65f, ext);
                    p.hipYaw    = 0.20f * w - (0.94f * ext + 0.16f * fol);
                    p.torsoTwist = 0.24f * ext; // Counter-torque keeps guard facing opponent while hips turn over!
                    p.bodyPitch = -0.22f * ext;
                    p.bodyRoll  = -0.34f * ext;
                    p.lElbowTuck = 0.92f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.20f + ext * 0.74f, 0.08f - ext * 0.18f, 0.30f + w * 0.38f + ext * 1.20f};
                    p.lFootOff = {-0.12f, -0.16f, 0.07f};
                    // Compact diagonal counter-balance guard (left guards ribs/chin, right drops tight by hip!)
                    p.lHandOff = {0.22f, -0.16f, 1.26f};
                    p.rHandOff = {0.06f,  0.22f, 0.96f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::SpinHeelKick: {
                    float arc = std::sin(prog * PI);
                    p.extraYaw = prog * 2.0f * PI;
                    p.headYawBias = 0.88f;
                    p.hipYaw = -0.45f * ext;
                    p.hipY = (0.92f + arc * 0.30f) * H;
                    p.bodyPitch = -0.24f * ext;
                    p.bodyRoll  = -0.20f * ext;
                    p.lElbowTuck = 0.90f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.22f + ext * 0.74f, 0.08f, 0.38f + ext * 1.12f};
                    p.lFootOff = {-0.16f, -0.16f, 0.20f + arc * 0.24f};
                    p.lHandOff = {0.18f, -0.18f, 1.24f};
                    p.rHandOff = {0.08f,  0.20f, 1.06f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::LowSweepKick: {
                    // MISHIMA HELL SWEEP: low spinning pivot on left foot/hand, hip drives low shin whip!
                    p.extraYaw = (f.fighter == FighterId::Ryuji) ? (prog * 1.85f * PI) : (prog * 1.35f * PI);
                    p.headYawBias = 0.82f;
                    p.hipY = 0.46f * H;
                    p.hipYaw = -0.55f * ext;
                    p.bodyPitch = 0.28f;
                    p.lElbowTuck = 0.82f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.26f + ext * 0.74f, 0.10f, 0.11f};
                    p.lFootOff = {-0.18f, -0.20f, 0.07f};
                    p.lHandOff = {0.14f, -0.26f, 0.34f};
                    p.rHandOff = {0.04f,  0.22f, 0.74f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::ShoulderRam: {
                    p.hipShiftF = -w * 0.14f + ext * 0.34f;
                    p.hipYaw    = -0.22f * w + 0.44f * ext;
                    p.torsoTwist = -0.14f * w + 0.32f * ext;
                    p.bodyPitch = 0.38f * ext;
                    p.rFootYaw  = 0.38f * ext;
                    p.rFootHeelLift = 0.08f * ext;
                    p.lElbowTuck = 0.94f;
                    p.rElbowTuck = 0.94f;
                    p.lHandOff = {0.34f + ext * 0.22f, -0.14f, 1.16f};
                    p.rHandOff = {0.04f,  0.22f, 1.04f};
                    p.trailLeftHand = trailActive;
                    break;
                }
                case MoveAnimStyle::OverheadSlam: {
                    p.hipShiftF = -w * 0.08f + ext * 0.24f;
                    p.bodyPitch = -0.20f * w + 0.34f * ext;
                    p.lElbowTuck = 0.82f;
                    p.rElbowTuck = 0.82f;
                    p.lHandOff = {0.32f + ext * 0.44f, -0.14f, 1.82f + w * 0.14f - ext * 0.90f};
                    p.rHandOff = {0.32f + ext * 0.44f,  0.14f, 1.82f + w * 0.14f - ext * 0.90f};
                    p.trailLeftHand = trailActive;
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::ThrowSlam: {
                    p.hipShiftF = ext * 0.24f;
                    p.hipYaw = -0.45f * ext;
                    p.torsoTwist = -0.24f * ext;
                    p.bodyPitch = 0.28f * ext;
                    p.lElbowTuck = 0.86f;
                    p.rElbowTuck = 0.86f;
                    p.lHandOff = {0.42f + ext * 0.36f, -0.18f, 1.32f + ext * 0.20f - fol * 0.32f};
                    p.rHandOff = {0.42f + ext * 0.36f,  0.18f, 1.32f + ext * 0.20f - fol * 0.32f};
                    break;
                }
                case MoveAnimStyle::DualSawSlash: {
                    p.chainsawsActive = true;
                    p.wingsFlared = true;
                    p.hipShiftF = -w * 0.10f + ext * 0.26f;
                    p.hipYaw    = -0.22f * w + (0.34f * ext + 0.10f * fol);
                    p.torsoTwist = -0.18f * w + (0.30f * ext + 0.08f * fol);
                    p.bodyPitch = 0.20f * ext;
                    p.lElbowTuck = 0.82f;
                    p.rElbowTuck = 0.82f;
                    p.lHandOff = {0.32f - w * 0.16f + ext * 0.48f, -0.20f + ext * 0.12f, 1.28f};
                    p.rHandOff = {0.32f - w * 0.16f + ext * 0.48f,  0.20f - ext * 0.12f, 1.24f};
                    p.trailLeftHand = trailActive;
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::ChainsawRush: {
                    p.chainsawsActive = true;
                    p.wingsFlared = true;
                    p.hoverLift = 0.14f + ext * 0.08f;
                    p.hipShiftF = -w * 0.10f + ext * 0.36f;
                    p.hipY = 0.96f * H + p.hoverLift;
                    p.bodyPitch = -0.10f * w + 0.28f * ext;
                    p.lElbowTuck = 0.84f;
                    p.rElbowTuck = 0.84f;
                    float sawCross = std::sin(prog * PI * 3.0f) * 0.12f;
                    p.lHandOff = {0.36f - w * 0.14f + ext * 0.54f, -0.16f + sawCross, 1.26f + sawCross * 0.35f};
                    p.rHandOff = {0.36f - w * 0.14f + ext * 0.54f,  0.16f - sawCross, 1.22f - sawCross * 0.35f};
                    p.lFootOff = {-0.14f, -0.14f, 0.18f};
                    p.rFootOff = {-0.28f,  0.14f, 0.24f};
                    p.trailLeftHand = trailActive;
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::FlyingWingKick: {
                    p.wingsFlared = true;
                    float arc = std::sin(prog * PI);
                    p.hoverLift = 0.16f + arc * 0.42f;
                    p.hipShiftF = -w * 0.12f + ext * 0.32f;
                    p.hipY = 0.96f * H + p.hoverLift;
                    p.hipYaw = -0.45f * ext;
                    p.bodyPitch = -0.44f * ext;
                    p.bodyRoll  = -0.18f * ext;
                    p.lElbowTuck = 0.84f;
                    p.rElbowTuck = 0.84f;
                    p.rFootOff = {0.28f + ext * 0.74f, 0.04f, 0.62f + arc * 0.56f};
                    p.lFootOff = {-0.22f, -0.16f, 0.38f + arc * 0.40f};
                    p.lHandOff = {0.10f, -0.24f, 1.28f + arc * 0.26f};
                    p.rHandOff = {-0.06f, 0.24f, 1.18f + arc * 0.24f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::ThrusterSlide: {
                    p.wingsFlared = true;
                    p.hipShiftF = ext * 0.30f;
                    p.hipY = 0.44f * H;
                    p.hipYaw = -0.35f * ext;
                    p.bodyPitch = -0.50f * ext;
                    p.lElbowTuck = 0.84f;
                    p.rElbowTuck = 0.84f;
                    p.rFootOff = {0.34f + ext * 0.70f, 0.06f, 0.12f};
                    p.lFootOff = {-0.12f, -0.18f, 0.10f};
                    p.lHandOff = {-0.08f, -0.24f, 0.66f};
                    p.rHandOff = {-0.08f,  0.24f, 0.66f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::WeaveHook: {
                    // Slip & Hook: deep knee weave -> explosive hip whip + horizontal hook elbow (rElbowTuck = 0.30)!
                    float dip = std::sin(prog * PI);
                    p.hipShiftF = -w * 0.12f + ext * 0.26f;
                    p.hipY = (0.85f - w * 0.14f) * H;
                    p.hipShiftR = -0.16f * dip;
                    p.hipYaw    = 0.34f * w - (0.64f * ext + 0.14f * fol);
                    p.torsoTwist = 0.22f * w - (0.36f * ext + 0.10f * fol);
                    p.bodyRoll  = -0.22f * w + 0.18f * ext;
                    p.bodyPitch = 0.22f * ext;
                    p.rFootYaw  = -0.52f * ext;
                    p.rFootHeelLift = 0.08f * ext;
                    p.lElbowTuck = 0.94f;
                    p.rElbowTuck = 0.30f; // Authentic bent horizontal boxing hook!
                    p.rHandOff = {0.32f + ext * 0.56f, 0.22f * w - ext * 0.24f, 1.32f};
                    p.lHandOff = offHandLeft(ext);
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::GingaCartwheel: {
                    float arc = std::sin(prog * PI);
                    p.hipY = (0.86f + arc * 0.36f) * H;
                    p.bodyRoll = arc * 2.15f;
                    p.extraYaw = prog * PI;
                    p.headYawBias = 0.85f;
                    p.lHandOff = {0.06f, -0.24f, std::max(0.08f, 1.15f - arc * 1.05f)};
                    p.rHandOff = {0.16f,  0.30f, 0.95f - arc * 0.45f};
                    p.rFootOff = {0.22f + ext * 0.76f, 0.10f, 0.22f + arc * 1.42f};
                    p.lFootOff = {-0.12f, -0.18f, 0.18f + arc * 0.90f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::BackflipKick: {
                    float arc = std::sin(prog * PI);
                    if (prof.hasWingsAndChainsaws) p.wingsFlared = true;
                    p.hipY = (0.94f + arc * 0.54f) * H;
                    p.bodyPitch = -arc * 2.1f;
                    p.lElbowTuck = 0.88f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.18f + ext * 0.72f, 0.08f, 0.35f + arc * 1.40f};
                    p.lFootOff = {-0.14f, -0.14f, 0.25f + arc * 1.10f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::DesertSlide: {
                    p.hipShiftF = ext * 0.40f;
                    p.hipY = 0.38f * H;
                    p.hipYaw = -0.40f * ext;
                    p.bodyPitch = -0.64f * ext;
                    p.lElbowTuck = 0.84f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.40f + ext * 0.62f, 0.06f, 0.11f};
                    p.lFootOff = {-0.22f, -0.18f, 0.14f};
                    p.lHandOff = {-0.20f, -0.26f, 0.32f};
                    p.rHandOff = {0.14f,  0.22f, 0.62f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::HopkickLaunch: {
                    // Shaheen/Tekken Hopkick: rising knee launch with hip turn-over & tight guard!
                    float arc = std::sin(prog * PI);
                    p.supportFoot = (arc < 0.25f) ? -1 : 0;
                    p.lFootYaw = -0.45f * ext;
                    p.hipShiftF = ext * 0.22f;
                    p.hipY = (0.92f + arc * 0.38f) * H;
                    p.hipYaw = -0.52f * ext;
                    p.torsoTwist = 0.18f * ext;
                    p.bodyPitch = -0.24f * ext;
                    p.bodyRoll  = -0.16f * ext;
                    p.lElbowTuck = 0.90f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.30f + ext * 0.66f, 0.04f, 0.56f + arc * 0.84f};
                    p.lFootOff = {-0.14f, -0.16f, 0.22f + arc * 0.32f};
                    p.lHandOff = {0.20f, -0.20f, 1.32f + arc * 0.22f};
                    p.rHandOff = {0.06f,  0.20f, 1.18f + arc * 0.22f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::MysticClaw: {
                    p.hipShiftF = -w * 0.12f + ext * 0.32f;
                    p.hipY = 0.74f * H;
                    p.hipYaw    = 0.34f * w - (0.58f * ext + 0.10f * fol);
                    p.torsoTwist = 0.22f * w - (0.36f * ext + 0.08f * fol);
                    p.bodyPitch = 0.32f;
                    p.rFootYaw  = -0.48f * ext;
                    p.rFootHeelLift = 0.07f * ext;
                    p.lElbowTuck = 0.86f;
                    p.rElbowTuck = 0.78f;
                    p.rHandOff = {0.34f + ext * 0.70f, 0.06f - ext * 0.18f, 1.18f + ext * 0.20f};
                    p.lHandOff = {-0.04f, -0.24f, 1.00f};
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::SpiderCrawl: {
                    p.hipShiftF = ext * 0.34f;
                    p.hipY = 0.42f * H;
                    p.bodyPitch = 0.76f;
                    p.bodyRoll = std::sin(prog * PI * 2.0f) * 0.22f;
                    p.lHandOff = {0.42f + ext * 0.32f, -0.22f, 0.18f};
                    p.rHandOff = {0.44f + ext * 0.54f,  0.20f, 0.24f};
                    p.lFootOff = {-0.30f, -0.24f, 0.07f};
                    p.rFootOff = {-0.20f,  0.24f, 0.12f};
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::KatanaSlash: {
                    // Iaido / Kenjutsu Slash: front foot plants, hips whip through (-hipYaw), left hand anchors scabbard/hip!
                    p.hipShiftF = -w * 0.10f + ext * 0.28f;
                    p.hipYaw    = 0.40f * w - (0.64f * ext + 0.14f * fol);
                    p.torsoTwist = 0.26f * w - (0.42f * ext + 0.10f * fol);
                    p.bodyPitch = 0.18f * ext;
                    p.lFootYaw  = -0.24f * ext;
                    p.rFootYaw  = -0.54f * ext;
                    p.rFootHeelLift = 0.08f * ext;
                    p.lElbowTuck = 0.92f;
                    p.rElbowTuck = 0.74f;
                    p.rHandOff = {0.32f + ext * 0.60f, 0.28f * w - ext * 0.30f, 1.42f - ext * 0.30f};
                    p.lHandOff = {-0.04f, -0.24f, 0.96f}; // Left hand stays anchored near hip Saya!
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::BladeSpin: {
                    float arc = std::sin(prog * PI);
                    p.extraYaw = prog * 4.0f * PI;
                    p.headYawBias = 0.92f;
                    p.hipY = (0.96f + arc * 0.36f) * H;
                    p.lElbowTuck = 0.86f;
                    p.rElbowTuck = 0.72f;
                    p.rHandOff = {0.26f, 0.28f, 1.58f + arc * 0.34f};
                    p.lHandOff = {-0.14f, -0.26f, 1.24f + arc * 0.32f};
                    p.lFootOff = {0.08f, -0.16f, 0.24f + arc * 0.40f};
                    p.rFootOff = {-0.12f, 0.16f, 0.28f + arc * 0.40f};
                    p.trailRightHand = true;
                    break;
                }
                case MoveAnimStyle::SupermanPunch: {
                    float arc = std::sin(prog * PI);
                    p.hipShiftF = -w * 0.10f + ext * 0.34f;
                    p.hipY = (0.94f + arc * 0.30f) * H;
                    p.hipYaw    = 0.26f * w - 0.56f * ext;
                    p.torsoTwist = 0.16f * w - 0.32f * ext;
                    p.bodyPitch = 0.34f * ext;
                    p.lElbowTuck = 0.92f;
                    p.rElbowTuck = 0.86f;
                    p.rHandOff = {0.42f + ext * 0.54f, 0.04f, 1.36f + arc * 0.20f};
                    p.lHandOff = offHandLeft(ext);
                    p.rFootOff = {-0.38f, 0.18f, 0.28f + arc * 0.30f};
                    p.lFootOff = {0.06f, -0.18f, 0.18f + arc * 0.22f};
                    p.trailRightHand = trailActive;
                    break;
                }
                case MoveAnimStyle::DropKick: {
                    float arc = std::sin(prog * PI);
                    p.hipShiftF = ext * 0.28f;
                    p.hipY = (0.96f + arc * 0.36f) * H;
                    p.bodyPitch = -1.06f * ext;
                    p.lElbowTuck = 0.86f;
                    p.rElbowTuck = 0.86f;
                    p.lFootOff = {0.38f + ext * 0.60f, -0.12f, 0.84f + arc * 0.36f};
                    p.rFootOff = {0.38f + ext * 0.60f,  0.12f, 0.84f + arc * 0.36f};
                    p.lHandOff = {-0.18f, -0.26f, 0.96f + arc * 0.18f};
                    p.rHandOff = {-0.18f,  0.26f, 0.96f + arc * 0.18f};
                    p.trailLeftFoot = trailActive;
                    p.trailRightFoot = trailActive;
                    break;
                }
                case MoveAnimStyle::MatterhornKick: {
                    // Lili/Savate high vertical crescent kick anchored over pivoted left leg!
                    float arc = std::sin(prog * PI);
                    p.supportFoot = -1;
                    p.lFootYaw = -0.68f * ext;
                    p.hipShiftF = ext * 0.14f;
                    p.hipY = (0.84f + arc * 0.28f) * H;
                    p.hipYaw = -0.64f * ext;
                    p.torsoTwist = 0.22f * ext;
                    p.bodyPitch = -0.32f * ext;
                    p.bodyRoll  = -0.24f * ext;
                    p.lElbowTuck = 0.90f;
                    p.rElbowTuck = 0.88f;
                    p.rFootOff = {0.26f + ext * 0.56f, 0.04f, 0.34f + ext * 1.48f};
                    p.lFootOff = {-0.12f, -0.14f, 0.07f};
                    p.lHandOff = {0.16f, -0.18f, 0.94f};
                    p.rHandOff = {0.06f,  0.20f, 1.24f};
                    p.trailRightFoot = trailActive;
                    break;
                }
                default: break;
            }
            if (f.currentMove.id == MoveId::RageArt) {
                if (prof.hasWingsAndChainsaws) {
                    p.wingsFlared = true;
                    p.chainsawsActive = true;
                    p.trailLeftHand = true;
                }
                if (f.fighter == FighterId::Ryuji) p.electricFist = true;
                if (f.fighter == FighterId::Bara) p.fireFist = true;
                p.trailRightHand = true;
            }
            break;
        }
    }

    ApplyBodyBalanceTrack(p);
    return p;
}

} // namespace trp::duel
