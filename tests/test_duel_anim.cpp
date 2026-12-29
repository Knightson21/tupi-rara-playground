#include "games/duel/DuelAnimation.hpp"
#include "games/duel/DuelLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::duel;

namespace {

int testsPassed = 0;
int testsFailed = 0;

void Expect(bool cond, const std::string& name) {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
        testsPassed++;
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        testsFailed++;
    }
}

bool IsFiniteVec3(Vector3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool IsFinitePose(const FighterPoseParams& p) {
    return std::isfinite(p.heightScale) && std::isfinite(p.extraYaw) &&
           std::isfinite(p.bodyPitch) && std::isfinite(p.bodyRoll) &&
           std::isfinite(p.hipYaw) && std::isfinite(p.torsoTwist) &&
           std::isfinite(p.headYawBias) && std::isfinite(p.lElbowTuck) &&
           std::isfinite(p.rElbowTuck) && std::isfinite(p.lFootYaw) &&
           std::isfinite(p.rFootYaw) && std::isfinite(p.lFootHeelLift) &&
           std::isfinite(p.rFootHeelLift) && std::isfinite(p.hipY) &&
           std::isfinite(p.hipShiftF) && std::isfinite(p.hipShiftR) &&
           std::isfinite(p.wingSpread) && std::isfinite(p.wingFlapBoost) &&
           IsFiniteVec3(p.lHandOff) && IsFiniteVec3(p.rHandOff) &&
           IsFiniteVec3(p.lFootOff) && IsFiniteVec3(p.rFootOff) &&
           IsFiniteVec3(p.clothSway) && IsFiniteVec3(p.hairSway);
}

float Dist3(Vector3 a, Vector3 b) {
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

void TestSixPhaseAttackCurveSync() {
    const MoveDef& ewgf = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::ForwardPunch);
    const MoveDef& sweep = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::LowSweep);

    // 1. Anticipation phase occurs strictly before startup ends
    SixPhaseSample early = FighterAnimController::EvalSixPhaseAttackCurve(ewgf, ewgf.startup * 0.35f);
    Expect(early.phase == AttackTimelinePhase::Anticipation && early.windup > 0.2f && !early.inActiveWindow,
           "SixPhase: Anticipation windup precedes active window");

    // 2. Peak extension occurs strictly inside [startup, startup + active]
    SixPhaseSample contact = FighterAnimController::EvalSixPhaseAttackCurve(ewgf, ewgf.startup + ewgf.active * 0.45f);
    Expect(contact.phase == AttackTimelinePhase::Contact && contact.inActiveWindow && contact.ext >= 0.96f,
           "SixPhase: Contact peak synced 1:1 with MoveDef active frames");

    // 3. Recovery phase decays smoothly toward 0 at end of total duration
    float totalDur = ewgf.startup + ewgf.active + ewgf.recovery;
    SixPhaseSample recEnd = FighterAnimController::EvalSixPhaseAttackCurve(ewgf, totalDur * 0.98f);
    Expect(recEnd.phase == AttackTimelinePhase::Recovery && !recEnd.inActiveWindow && recEnd.ext < 0.12f,
           "SixPhase: Recovery settles smoothly back to neutral");

    // 4. Low Sweep kick also hits Contact peak strictly inside its own MoveDef active window
    SixPhaseSample sweepPeak = FighterAnimController::EvalSixPhaseAttackCurve(sweep, sweep.startup + sweep.active * 0.5f);
    Expect(sweepPeak.inActiveWindow && sweepPeak.ext >= 0.95f,
           "SixPhase: LowSweepKick active hit timing synchronized");
}

void TestCrossfadeSpeeds() {
    const float speeds[3] = {1.0f, 0.25f, 2.0f}; // Normal, Slow Motion, High Speed
    const char* labels[3] = {"Normal 1.0x", "Slow-Mo 0.25x", "High-Speed 2.0x"};

    for (int s = 0; s < 3; ++s) {
        FighterState f{};
        f.player = PlayerId::Tupi;
        f.fighter = FighterId::Ryuji;
        f.state = FighterActionState::Idle;
        f.facingYaw = 0.0f;

        FighterAnimController ctrl;
        ctrl.Reset(f);

        bool allFinite = true;
        float maxSingleFrameHipJump = 0.0f;
        float maxSingleFrameHandJump = 0.0f;
        FighterPoseParams prev = ctrl.GetCurrentPose();

        float dt = (1.0f / 60.0f) * speeds[s];
        for (int frame = 0; frame < 90; ++frame) {
            if (frame == 15) {
                f.state = FighterActionState::WalkForward;
                f.vel = {3.8f, 0.0f, 0.0f};
            } else if (frame == 35) {
                f.state = FighterActionState::Attacking;
                f.currentMove = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::ForwardPunch);
                f.moveTimer = 0.0f;
                f.vel = {1.2f, 0.0f, 0.0f};
            } else if (frame == 65) {
                f.state = FighterActionState::Idle;
                f.vel = {0.0f, 0.0f, 0.0f};
            }

            f.animTime += dt;
            if (f.state == FighterActionState::Attacking) {
                f.moveTimer += dt;
            }
            f.pos.x += f.vel.x * dt;

            ctrl.Update(dt, f, 0.0f, false, false, false, false);
            const auto& cur = ctrl.GetCurrentPose();
            if (!IsFinitePose(cur)) allFinite = false;

            float hipDelta = std::fabs(cur.hipY - prev.hipY);
            float handDelta = Dist3(cur.rHandOff, prev.rHandOff);
            if (hipDelta > maxSingleFrameHipJump) maxSingleFrameHipJump = hipDelta;
            if (handDelta > maxSingleFrameHandJump) maxSingleFrameHandJump = handDelta;
            prev = cur;
        }

        // Even at 2.0x speed, crossfading prevents jarring instant teleports!
        // Note: Electric Wind God Fist is an explosive 0.12s (7-frame) uppercut traveling ~1.2m -> ~0.35-0.55m/frame peak punch speed!
        float hipLimit = (speeds[s] > 1.5f) ? 0.25f : 0.14f;
        float handLimit = (speeds[s] > 1.5f) ? 1.15f : 0.58f;
        if (!allFinite || maxSingleFrameHipJump >= hipLimit || maxSingleFrameHandJump >= handLimit) {
            std::cerr << "  [DIAG " << labels[s] << "] hipJump=" << maxSingleFrameHipJump
                      << " handJump=" << maxSingleFrameHandJump << "\n";
        }
        Expect(allFinite && maxSingleFrameHipJump < hipLimit && maxSingleFrameHandJump < handLimit,
               std::string("Crossfade smoothness at ") + labels[s]);
    }
}

void TestInterruptedAttackAndReactions() {
    FighterState f{};
    f.player = PlayerId::Tupi;
    f.fighter = FighterId::Ryuji;
    f.state = FighterActionState::Idle;

    FighterAnimController ctrl;
    ctrl.Reset(f);

    // Begin Electric Wind Fist startup
    f.state = FighterActionState::Attacking;
    f.currentMove = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::ForwardPunch);
    f.moveTimer = 0.04f;
    ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, false, false);
    Expect(ctrl.GetActiveClip() == AnimClipId::Attack && ctrl.GetActivePriority() == AnimPriority::Attack,
           "InterruptedAttack: Enters Attack clip with Attack priority");

    // Interrupt mid-startup with Heavy Launch Hit!
    ctrl.OnHitReceived(true, true, {-1.0f, 1.0f, 0.0f});
    f.state = FighterActionState::Airborne;
    f.pos.y = 0.9f;
    f.vel = {-2.2f, 4.5f, 0.0f};
    ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, false, false);
    Expect(ctrl.GetActiveClip() == AnimClipId::Launch && ctrl.GetActivePriority() == AnimPriority::Reaction,
           "InterruptedAttack: Reaction cleanly preempts mid-startup Attack");

    // Land into Knockdown -> verify GroundSlamImpact event fires!
    f.state = FighterActionState::Knockdown;
    f.pos.y = 0.0f;
    f.vel = {0.0f, 0.0f, 0.0f};
    bool slamFired = false;
    for (int i = 0; i < 6; ++i) {
        f.animTime += 1.0f / 60.0f;
        ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, false, false);
        for (const auto& ev : ctrl.GetFrameEvents()) {
            if (ev.type == AnimEventType::GroundSlamImpact) slamFired = true;
        }
    }
    Expect(slamFired, "InterruptedAttack: Airborne -> Knockdown emits GroundSlamImpact event");

    // Recover from Knockdown -> GetUp -> Idle smoothly!
    f.state = FighterActionState::Idle;
    for (int i = 0; i < 30; ++i) {
        f.animTime += 1.0f / 60.0f;
        ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, false, false);
    }
    Expect(ctrl.GetActiveClip() == AnimClipId::Idle && IsFinitePose(ctrl.GetCurrentPose()),
           "InterruptedAttack: Recovers cleanly back to Idle");
}

void TestSimultaneousCombatEvents() {
    DuelSimulation sim;
    sim.SetFighterSelection(FighterId::Ryuji, FighterId::Alina);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.85f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {+0.85f, 0.0f, 0.0f};

    FighterAnimController c0, c1;
    c0.Reset(sim.GetFighter(PlayerId::Tupi));
    c1.Reset(sim.GetFighter(PlayerId::Rara));

    bool sawContactPeak = false;
    bool sawWingJetBurst = false;
    bool allFinite = true;

    for (int frame = 0; frame < 95; ++frame) {
        DuelCommand p1{}, p2{};
        if (frame == 2) {
            // Alina opens with ChainsawRush (wings flared + chainsaws) while Ryuji holds back to guard!
            p1.moveX = -1.0f;
            p2.moveX = -1.0f;
            p2.punchPressed = true;
        } else if (frame > 2 && frame < 24) {
            p1.moveX = -1.0f; // Ryuji guards the multi-hit chainsaw rush
        } else if (frame == 36) {
            // Simultaneous counter exchange!
            p1.moveX = 1.0f;
            p1.punchPressed = true;
            p2.moveX = -1.0f;
            p2.kickPressed = true;
        } else if (frame == 64) {
            p1.crouchHeld = true;
            p1.kickPressed = true;
            p2.moveX = 1.0f;
        }

        sim.Update(1.0f / 60.0f, p1, p2);
        bool inHitStop = (sim.GetHitstopTimer() > 0.0f);

        for (const auto& ev : sim.GetFrameEvents()) {
            int actor = (ev.actor == PlayerId::Tupi) ? 0 : 1;
            int vic = 1 - actor;
            auto& actorCtrl = (actor == 0) ? c0 : c1;
            auto& vicCtrl = (vic == 0) ? c0 : c1;
            if (ev.type == DuelEventType::HitBlocked) {
                actorCtrl.OnGuardHit(false, {-1.0f, 0.0f, 0.0f});
            } else if (ev.type == DuelEventType::HitLanded || ev.type == DuelEventType::ChainsawHit ||
                       ev.type == DuelEventType::CounterHit || ev.type == DuelEventType::LauncherHit) {
                vicCtrl.OnHitReceived(ev.type != DuelEventType::HitLanded, ev.type == DuelEventType::LauncherHit, {1.0f, 0.2f, 0.0f});
            }
        }

        c0.Update(1.0f / 60.0f, sim.GetFighter(PlayerId::Tupi), sim.GetRoundBannerTimer(),
                  sim.IsMatchOver(), false, inHitStop, false);
        c1.Update(1.0f / 60.0f, sim.GetFighter(PlayerId::Rara), sim.GetRoundBannerTimer(),
                  sim.IsMatchOver(), false, inHitStop, false);

        for (const auto& aev : c0.GetFrameEvents()) {
            if (aev.type == AnimEventType::AttackContactPeak) sawContactPeak = true;
        }
        for (const auto& aev : c1.GetFrameEvents()) {
            if (aev.type == AnimEventType::AttackContactPeak) sawContactPeak = true;
            if (aev.type == AnimEventType::WingJetBurst) sawWingJetBurst = true;
        }
        if (!IsFinitePose(c0.GetCurrentPose()) || !IsFinitePose(c1.GetCurrentPose())) {
            allFinite = false;
        }
    }

    if (!(allFinite && sawContactPeak && sawWingJetBurst)) {
        std::cerr << "  [DIAG Simultaneous] finite=" << allFinite
                  << " contactPeak=" << sawContactPeak
                  << " wingJet=" << sawWingJetBurst << "\n";
    }
    Expect(allFinite && sawContactPeak && sawWingJetBurst,
           "SimultaneousCombat: Dual fighters emit synchronized ContactPeak & WingJetBurst with finite poses");
}

void TestGroundContactAndNoFloating() {
    FighterState ryuji{};
    ryuji.fighter = FighterId::Ryuji;
    ryuji.state = FighterActionState::Idle;

    FighterPoseParams idlePose = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::Idle, 0.5f, 0.0f, false);
    FighterPoseParams guardPose = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::HighGuard, 0.2f, 0.0f, false);
    FighterPoseParams lowGuardPose = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::LowGuard, 0.2f, 0.0f, false);

    bool ryujiGrounded = (idlePose.lFootOff.z >= 0.05f && idlePose.lFootOff.z <= 0.12f) &&
                         (idlePose.rFootOff.z >= 0.05f && idlePose.rFootOff.z <= 0.12f) &&
                         (guardPose.lFootOff.z >= 0.05f && guardPose.lFootOff.z <= 0.12f) &&
                         (lowGuardPose.rFootOff.z >= 0.05f && lowGuardPose.rFootOff.z <= 0.12f);
    Expect(ryujiGrounded, "GroundContact: Ryuji stays solidly planted in Idle, HighGuard, and LowGuard");

    FighterState alina{};
    alina.fighter = FighterId::Alina;
    alina.state = FighterActionState::Idle;
    FighterPoseParams alinaHover = FighterAnimController::EvaluateTargetPose(alina, AnimClipId::Idle, 0.4f, 0.0f, false);
    Expect(alinaHover.hoverLift > 0.05f && alinaHover.rFootOff.z > 0.12f,
           "GroundContact: Alina cyber-valkyrie hover stance lifts gracefully off floor");

    ryuji.state = FighterActionState::Airborne;
    FighterPoseParams launched = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::Launch, 0.2f, 0.0f, false);
    Expect(launched.lFootOff.z > 0.25f && launched.rFootOff.z > 0.20f,
           "GroundContact: Launch raises feet clearly above ground");
}

void TestSecondaryMotionSprings() {
    SpringVec3 spring;
    spring.Reset();
    spring.ApplyImpulse({12.0f, -8.0f, 10.0f});

    bool bounded = true;
    constexpr float maxAmp = 0.25f;
    for (int i = 0; i < 180; ++i) {
        spring.Update(1.0f / 60.0f, {0.0f, 0.0f, 0.0f}, 96.0f, 14.0f, maxAmp);
        float len = std::sqrt(spring.value.x * spring.value.x +
                              spring.value.y * spring.value.y +
                              spring.value.z * spring.value.z);
        if (!IsFiniteVec3(spring.value) || len > maxAmp + 0.002f) {
            bounded = false;
        }
    }
    float finalLen = std::sqrt(spring.value.x * spring.value.x +
                               spring.value.y * spring.value.y +
                               spring.value.z * spring.value.z);
    Expect(bounded && finalLen < 0.015f,
           "SecondaryMotion: SpringVec3 remains bounded under heavy impulse and settles smoothly");
}

void TestHitStopSync() {
    FighterState f{};
    f.player = PlayerId::Tupi;
    f.fighter = FighterId::Ryuji;
    f.state = FighterActionState::Attacking;
    f.currentMove = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::ForwardPunch);
    f.moveTimer = f.currentMove.startup + f.currentMove.active * 0.4f;

    FighterAnimController ctrl;
    ctrl.SnapToState(f);
    FighterPoseParams beforeFreeze = ctrl.GetCurrentPose();

    for (int i = 0; i < 5; ++i) {
        ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, true, false);
    }
    FighterPoseParams duringFreeze = ctrl.GetCurrentPose();
    float drift = Dist3(beforeFreeze.rHandOff, duringFreeze.rHandOff);
    Expect(drift < 0.001f && duringFreeze.electricFist,
           "HitStopSync: Active impact pose holds cleanly frozen during hit-stop frames");
}

void TestNonRubberyPhysicsAndMultiSprings() {
    FighterState f{};
    f.player = PlayerId::Rara;
    f.fighter = FighterId::Alina;
    f.state = FighterActionState::Airborne;

    // 1. Velocity-driven Launch pitch transitions smoothly without midair sine-wave rubber wobble!
    f.vel = {0.0f, 6.0f, 0.0f};
    FighterPoseParams rising = FighterAnimController::EvaluateTargetPose(f, AnimClipId::Launch, 0.10f, 0.0f, false);
    f.vel = {0.0f, -6.0f, 0.0f};
    FighterPoseParams falling = FighterAnimController::EvaluateTargetPose(f, AnimClipId::Launch, 0.35f, 0.0f, false);
    Expect(rising.bodyPitch > falling.bodyPitch && rising.bodyPitch < -0.4f && falling.bodyPitch > -1.4f,
           "NonRubberyPhysics: Launch pitch tracks vertical velocity smoothly without floppy oscillation");

    // 2. Multi-part springs (ear, tail, ribbon) react to AirTech & Hit impulses and stay strictly clamped!
    FighterAnimController ctrl;
    f.state = FighterActionState::Idle;
    f.vel = {0.0f, 0.0f, 0.0f};
    ctrl.Reset(f);
    ctrl.OnHitReceived(true, true, {-1.0f, 1.0f, 0.2f});
    ctrl.OnAirTechEscape({1.0f, 0.8f, 0.0f});

    bool allBounded = true;
    for (int i = 0; i < 120; ++i) {
        ctrl.Update(1.0f / 60.0f, f, 0.0f, false, false, false, false);
        const auto& p = ctrl.GetCurrentPose();
        auto vLen = [](Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
        if (vLen(p.earSway) > 0.145f || vLen(p.tailSway) > 0.165f || vLen(p.ribbonSway) > 0.185f ||
            !IsFiniteVec3(p.earSway) || !IsFiniteVec3(p.tailSway) || !IsFiniteVec3(p.ribbonSway)) {
            allBounded = false;
        }
    }
    const auto& finalP = ctrl.GetCurrentPose();
    auto vLen = [](Vector3 v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
    Expect(allBounded && vLen(finalP.earSway) < 0.01f && vLen(finalP.tailSway) < 0.01f && vLen(finalP.ribbonSway) < 0.01f,
           "NonRubberyPhysics: Ear, tail, and ribbon springs stay strictly bounded and settle crisply");
}

void TestCombatBiomechanicsAndBalance() {
    // 1. RightStraight: strong hip torque, rear heel lift, tight anti-T-pose elbows, natural ~50% head follow
    {
        FighterState ryuji{};
        ryuji.player = PlayerId::Tupi;
        ryuji.fighter = FighterId::Ryuji;
        ryuji.state = FighterActionState::Attacking;
        ryuji.currentMove = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::Jab2); // RightStraight
        ryuji.moveTimer = ryuji.currentMove.startup + ryuji.currentMove.active * 0.45f;

        FighterPoseParams straight = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::Attack, 0.1f, 0.0f, false);
        bool ok = IsFinitePose(straight) &&
                  std::fabs(straight.hipYaw) > 0.45f &&
                  straight.rFootHeelLift > 0.04f &&
                  straight.lElbowTuck >= 0.80f && straight.rElbowTuck >= 0.75f &&
                  straight.headYawBias >= 0.40f && straight.headYawBias <= 0.65f;
        if (!ok) {
            std::cerr << "  [DIAG RightStraight] hipYaw=" << straight.hipYaw
                      << " rHeel=" << straight.rFootHeelLift
                      << " lTuck=" << straight.lElbowTuck
                      << " rTuck=" << straight.rElbowTuck
                      << " headBias=" << straight.headYawBias << "\n";
        }
        Expect(ok, "Biomechanics: RightStraight drives hip rotation, rear heel pivot, and anti-T-pose elbows");
    }

    // 2. HighKick (Roundhouse): full hip turn-over, planted left foot pivot, CoM shift onto support foot, tucked guard
    {
        FighterState taiga{};
        taiga.player = PlayerId::Rara;
        taiga.fighter = FighterId::Taiga;
        taiga.state = FighterActionState::Attacking;
        taiga.currentMove = DuelSimulation::GetMove(FighterId::Taiga, MoveId::Kick3); // HighKick
        taiga.moveTimer = taiga.currentMove.startup + taiga.currentMove.active * 0.45f;

        FighterPoseParams highKick = FighterAnimController::EvaluateTargetPose(taiga, AnimClipId::Attack, 0.1f, 0.0f, false);
        bool ok = IsFinitePose(highKick) &&
                  highKick.supportFoot == -1 &&
                  std::fabs(highKick.hipYaw) > 0.70f &&
                  std::fabs(highKick.lFootYaw) > 0.75f &&
                  highKick.hipShiftR < -0.05f &&
                  highKick.lElbowTuck >= 0.80f && highKick.rElbowTuck >= 0.80f;
        if (!ok) {
            std::cerr << "  [DIAG HighKick] support=" << highKick.supportFoot
                      << " hipYaw=" << highKick.hipYaw
                      << " lFootYaw=" << highKick.lFootYaw
                      << " hipShiftR=" << highKick.hipShiftR
                      << " lTuck=" << highKick.lElbowTuck
                      << " rTuck=" << highKick.rElbowTuck << "\n";
        }
        Expect(ok, "Biomechanics: Roundhouse HighKick pivots support foot, turns hips over, and tracks CoM balance");
    }

    // 3. FrontKick (Snap/Thrust): anchors on left support foot with automatic CoM shift and counter-lean
    {
        FighterState ryuji{};
        ryuji.player = PlayerId::Tupi;
        ryuji.fighter = FighterId::Ryuji;
        ryuji.state = FighterActionState::Attacking;
        ryuji.currentMove = DuelSimulation::GetMove(FighterId::Ryuji, MoveId::Kick1); // FrontKick
        ryuji.moveTimer = ryuji.currentMove.startup + ryuji.currentMove.active * 0.45f;

        FighterPoseParams frontKick = FighterAnimController::EvaluateTargetPose(ryuji, AnimClipId::Attack, 0.1f, 0.0f, false);
        bool ok = IsFinitePose(frontKick) &&
                  frontKick.supportFoot == -1 &&
                  frontKick.hipShiftR < -0.04f &&
                  frontKick.bodyPitch < -0.08f &&
                  frontKick.lElbowTuck >= 0.78f && frontKick.rElbowTuck >= 0.78f;
        if (!ok) {
            std::cerr << "  [DIAG FrontKick] support=" << frontKick.supportFoot
                      << " hipShiftR=" << frontKick.hipShiftR
                      << " pitch=" << frontKick.bodyPitch
                      << " lTuck=" << frontKick.lElbowTuck
                      << " rTuck=" << frontKick.rElbowTuck << "\n";
        }
        Expect(ok, "Biomechanics: FrontKick shifts CoM onto planted leg with counter-lean and tucked guard");
    }
}

} // namespace

int main() {
    TestSixPhaseAttackCurveSync();
    TestCrossfadeSpeeds();
    TestInterruptedAttackAndReactions();
    TestSimultaneousCombatEvents();
    TestGroundContactAndNoFloating();
    TestSecondaryMotionSprings();
    TestHitStopSync();
    TestNonRubberyPhysicsAndMultiSprings();
    TestCombatBiomechanicsAndBalance();

    std::cout << "\nDuel Animation Test Summary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
