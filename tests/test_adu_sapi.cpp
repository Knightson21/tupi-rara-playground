#include "games/adusapi/AduSapiLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::adusapi;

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

void StepSeconds(AduSapiSimulation& sim, float seconds, float dt = 1.0f / 60.0f) {
    int steps = static_cast<int>(std::round(seconds / dt));
    for (int i = 0; i < steps; ++i) {
        sim.Update(dt);
    }
}

const CowEntity* FindCow(const AduSapiSimulation& sim, int id) {
    for (const auto& c : sim.GetCows()) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

void TestCowSpecsAndSpeeds() {
    AduSapiSimulation sim(42);
    int sId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 0, 300.0f);
    int mId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Medium, 1, 300.0f);
    int lId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 2, 300.0f);

    StepSeconds(sim, 1.0f);

    const CowEntity* s = FindCow(sim, sId);
    const CowEntity* m = FindCow(sim, mId);
    const CowEntity* l = FindCow(sim, lId);
    Expect(s && m && l && (s->x > m->x) && (m->x > l->x),
           "Single cow speed ordering: Small > Medium > Large");
}

void TestEqualWeightStalemate() {
    AduSapiSimulation sim(42);
    // Medium (weight 2) vs Medium (weight 2)
    int tId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Medium, 2, 550.0f);
    int rId = sim.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 2, 730.0f);

    StepSeconds(sim, 2.0f);

    const CowEntity* t = FindCow(sim, tId);
    const CowEntity* r = FindCow(sim, rId);
    Expect(t && r && t->isClashing && r->isClashing, "Equal weight cows enter clash state");
    Expect(t && r && std::fabs(t->velX) < 0.01f && std::fabs(r->velX) < 0.01f,
           "Equal weight clash results in stalemate (vel == 0)");

    float seamBefore = (t->x + r->x) * 0.5f;
    StepSeconds(sim, 1.0f);
    t = FindCow(sim, tId);
    r = FindCow(sim, rId);
    float seamAfter = (t->x + r->x) * 0.5f;
    Expect(std::fabs(seamAfter - seamBefore) < 0.5f,
           "Stalemate contact seam stays stationary");
}

void TestHeavierPushesLighter() {
    AduSapiSimulation sim(42);
    // Tupi Large (weight 4) vs Rara Medium (weight 2) -> Tupi pushes right
    int tId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 1, 560.0f);
    int rId = sim.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 1, 660.0f);

    StepSeconds(sim, 1.5f);
    const CowEntity* t = FindCow(sim, tId);
    const CowEntity* r = FindCow(sim, rId);
    Expect(t && r && t->velX > 0.0f && r->velX > 0.0f && r->isBeingPushed && !t->isBeingPushed,
           "Large cow (4) pushes Medium cow (2) backward");
    Expect(r && r->x > 700.0f, "Medium cow is pushed well to the right of its start");
}

void TestGroupWeightStacking() {
    AduSapiSimulation sim(42);
    // Tupi: 3 Small cows (1 + 1 + 1 = 3) vs Rara: 1 Medium cow (2) -> Tupi group pushes right!
    int t1 = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 3, 550.0f);
    int t2 = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 3, 495.0f);
    int t3 = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 3, 440.0f);
    int r1 = sim.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 3, 630.0f);

    StepSeconds(sim, 2.0f);
    const CowEntity* r = FindCow(sim, r1);
    const CowEntity* leadT = FindCow(sim, t1);
    (void)t2;
    (void)t3;
    Expect(leadT && r && leadT->velX > 0.0f && r->velX > 0.0f && r->isBeingPushed,
           "3x Small (total weight 3) pushes 1x Medium (weight 2)");

    // Now test 2x Medium + 1x Small (2+2+1 = 5) vs 1x Large (4)
    AduSapiSimulation sim2(99);
    sim2.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 0, 720.0f);
    sim2.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 0, 790.0f);
    sim2.SpawnCowDirect(PlayerId::Rara, CowType::Small,  0, 850.0f);
    int tLarge = sim2.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 0, 620.0f);

    StepSeconds(sim2, 2.2f);
    const CowEntity* tl = FindCow(sim2, tLarge);
    Expect(tl && tl->velX < 0.0f && tl->isBeingPushed && tl->x < 600.0f,
           "Rara convoy (2+2+1 = 5) pushes Tupi Large (4) backward to the left");
}

void TestBoostReversalAndCooldown() {
    AduSapiSimulation sim(42);
    // Tupi Medium (2) vs Rara Large (4) -> normally Rara wins 4 > 2
    int tId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Medium, 2, 560.0f);
    int rId = sim.SpawnCowDirect(PlayerId::Rara, CowType::Large, 2, 650.0f);

    StepSeconds(sim, 0.5f);
    const CowEntity* t = FindCow(sim, tId);
    Expect(t && t->velX < 0.0f, "Before Boost: Rara Large (4) pushes Tupi Medium (2)");

    // Activate Tupi Boost (+3 weight -> 2 + 3 = 5 > 4!)
    bool activated = sim.TryActivateBoost(PlayerId::Tupi);
    Expect(activated, "Tupi Boost activates when off cooldown");
    Expect(!sim.TryActivateBoost(PlayerId::Tupi), "Tupi Boost cannot be re-triggered during 8s cooldown");

    StepSeconds(sim, 0.8f);
    t = FindCow(sim, tId);
    const CowEntity* r = FindCow(sim, rId);
    Expect(t && r && t->velX > 0.0f && r->velX > 0.0f && r->isBeingPushed,
           "During Boost: Tupi Medium (2 + 3 = 5) reverses push against Rara Large (4)");

    // After Boost expires (3.0s total), Rara Large (4) should regain upper hand
    StepSeconds(sim, 2.6f);
    t = FindCow(sim, tId);
    Expect(t && t->velX < 0.0f, "After Boost expires: Rara Large (4) resumes pushing Tupi Medium (2)");
}

void TestGoalBreachDamageAndVictory() {
    AduSapiSimulation sim(7);

    // Send 1 Small (10), 1 Medium (20), 1 Large (35) from Tupi to Rara -> total 65 damage -> Rara HP = 35
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small,  0, LANE_RIGHT_X - 60.0f);
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Medium, 1, LANE_RIGHT_X - 70.0f);
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large,  2, LANE_RIGHT_X - 80.0f);

    StepSeconds(sim, 2.0f);
    Expect(sim.GetPlayer(PlayerId::Rara).hp == 35,
           "Goal breach damages match spec: 10 + 20 + 35 = 65 dmg (Rara HP == 35)");
    Expect(!sim.IsGameOver(), "Match continues while both players have HP > 0");

    // Send 1 more Large (35) -> Rara HP drops to 0 -> Tupi wins!
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 3, LANE_RIGHT_X - 60.0f);
    StepSeconds(sim, 1.5f);
    Expect(sim.GetPlayer(PlayerId::Rara).hp == 0 && sim.IsGameOver() && sim.GetWinner() == PlayerId::Tupi,
           "HP reaching 0 triggers Game Over with Tupi as winner");
}

void TestPushedDefenderEjectedWithoutSelfDamage() {
    AduSapiSimulation sim(12);
    // Rara Large pushes Tupi Small all the way back to Tupi's goal
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 4, LANE_LEFT_X + 90.0f);
    sim.SpawnCowDirect(PlayerId::Rara, CowType::Large, 4, LANE_LEFT_X + 165.0f);

    StepSeconds(sim, 3.0f);
    // Tupi should only take 35 damage from Rara's Large cow, NOT 10 from Tupi's own ejected Small cow!
    Expect(sim.GetPlayer(PlayerId::Tupi).hp == MAX_HP - 35,
           "Pushed-back own cow is ejected without self-damage; opposing Large deals 35 dmg");
}

void TestNoOverlapInvariant() {
    AduSapiSimulation sim(123);
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large,  2, 300.0f);
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Small,  2, 220.0f);
    sim.SpawnCowDirect(PlayerId::Rara, CowType::Medium, 2, 820.0f);
    sim.SpawnCowDirect(PlayerId::Rara, CowType::Small,  2, 920.0f);

    bool overlapped = false;
    for (int step = 0; step < 300; ++step) {
        sim.Update(1.0f / 60.0f);
        const auto& cows = sim.GetCows();
        for (size_t i = 0; i < cows.size(); ++i) {
            for (size_t j = i + 1; j < cows.size(); ++j) {
                if (cows[i].lane != cows[j].lane) continue;
                float dist = std::fabs(cows[i].x - cows[j].x);
                float minDist = cows[i].halfWidth + cows[j].halfWidth - 1.5f;
                if (dist < minDist) {
                    overlapped = true;
                }
            }
        }
    }
    Expect(!overlapped, "No cow overlap or tunneling across 5-second multi-cow lane battle");
}

void TestRocketGoldenAndSuddenDeath() {
    AduSapiSimulation sim(99);

    // 1. Sapi Roket is much faster than Sapi Kecil
    const auto& rocketSpec = GetCowSpec(CowType::Rocket);
    const auto& smallSpec = GetCowSpec(CowType::Small);
    Expect(rocketSpec.baseSpeed > smallSpec.baseSpeed * 1.5f && rocketSpec.weight == 2,
           "Sapi Roket has ultra-high speed and weight 2");

    // 2. Sapi Emas (weight 5) pushes back Sapi Besar (weight 4)!
    int gId = sim.SpawnCowDirect(PlayerId::Tupi, CowType::Golden, 1, 560.0f);
    int lId = sim.SpawnCowDirect(PlayerId::Rara, CowType::Large, 1, 660.0f);
    StepSeconds(sim, 0.8f);
    const CowEntity* g = FindCow(sim, gId);
    const CowEntity* l = FindCow(sim, lId);
    Expect(g && l && g->velX > 0.0f && l->velX > 0.0f,
           "Sapi Emas (weight 5) overpowers and pushes back Sapi Besar (weight 4)");

    // 3. Sudden Death triggers after 75s and halves spawn cooldown!
    Expect(!sim.IsSuddenDeath(), "Match starts outside Sudden Death");
    sim.SetMatchTime(SUDDEN_DEATH_TIME - 0.05f);
    StepSeconds(sim, 0.1f);
    Expect(sim.IsSuddenDeath(), "Reaching 75s triggers Sudden Death");
    Expect(std::fabs(sim.GetCurrentSpawnCooldownMax() - SPAWN_COOLDOWN * 0.5f) < 0.01f,
           "Sudden Death doubles cow spawn rate (0.5x cooldown)");
}

void TestStampedeUltiLaunch() {
    AduSapiSimulation sim(77);
    // Even if normal Boost is on cooldown, 100% Stampede charge triggers Super Stampede!
    sim.GetPlayerMutable(PlayerId::Tupi).boostCooldown = 5.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).stampedeCharge = 100.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).selectedLane = 2;

    bool triggered = sim.TryActivateBoost(PlayerId::Tupi);
    Expect(triggered, "100% Stampede triggers via TryActivateBoost even while normal Boost is on cooldown");
    const auto& p = sim.GetPlayer(PlayerId::Tupi);
    Expect(p.stampedeCharge < 0.01f && p.stampedesUsed == 1 && p.boostTimer > 0.0f,
           "Stampede consumes 100% charge, increments counter, and activates Boost");

    int tupiCows = 0;
    int largeCount = 0;
    int laneMask = 0;
    for (const auto& c : sim.GetCows()) {
        if (c.owner == PlayerId::Tupi) {
            tupiCows++;
            if (c.type == CowType::Large) largeCount++;
            laneMask |= (1 << c.lane);
        }
    }
    int distinctLanes = 0;
    for (int l = 0; l < LANE_COUNT; ++l) {
        if (laneMask & (1 << l)) distinctLanes++;
    }
    Expect(tupiCows == 3 && distinctLanes == 3 && largeCount == 1,
           "Super Stampede launches 3 cows (1 Large + 2 Medium) across 3 distinct lanes");

    bool sawEvent = false;
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == SimEventType::StampedeTriggered && ev.actor == PlayerId::Tupi) sawEvent = true;
    }
    Expect(sawEvent, "Super Stampede emits SimEventType::StampedeTriggered");
}

void TestRodeoMudPatchHazard() {
    AduSapiSimulation sim1(88);
    sim1.SpawnMudDirect(1, 560.0f, 12.0f);
    int mudSmallId   = sim1.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 1, 510.0f);
    int clearSmallId = sim1.SpawnCowDirect(PlayerId::Tupi, CowType::Small, 0, 510.0f);

    const CowEntity* ms = FindCow(sim1, mudSmallId);
    Expect(ms && sim1.IsCowSlowedByMud(*ms), "Small cow inside MudPatch is flagged as slowed by mud");

    StepSeconds(sim1, 0.5f);
    ms = FindCow(sim1, mudSmallId);
    const CowEntity* cs = FindCow(sim1, clearSmallId);
    Expect(ms && cs && (ms->x - 510.0f) < (cs->x - 510.0f) * 0.72f,
           "Small cow inside MudPatch moves significantly slower than Small cow on dry grass");

    AduSapiSimulation sim2(89);
    sim2.SpawnMudDirect(1, 560.0f, 12.0f);
    int mudLargeId   = sim2.SpawnCowDirect(PlayerId::Rara, CowType::Large, 1, 610.0f);
    int clearLargeId = sim2.SpawnCowDirect(PlayerId::Rara, CowType::Large, 2, 610.0f);

    const CowEntity* ml = FindCow(sim2, mudLargeId);
    Expect(ml && !sim2.IsCowSlowedByMud(*ml), "Large cow ignores MudPatch and powers through at full speed");

    StepSeconds(sim2, 0.5f);
    ml = FindCow(sim2, mudLargeId);
    const CowEntity* cl = FindCow(sim2, clearLargeId);
    Expect(ml && cl && std::fabs((610.0f - ml->x) - (610.0f - cl->x)) < 1.5f,
           "Large cow inside MudPatch moves at the exact same speed as on dry grass");
}

} // namespace

int main() {
    TestCowSpecsAndSpeeds();
    TestEqualWeightStalemate();
    TestHeavierPushesLighter();
    TestGroupWeightStacking();
    TestBoostReversalAndCooldown();
    TestGoalBreachDamageAndVictory();
    TestPushedDefenderEjectedWithoutSelfDamage();
    TestNoOverlapInvariant();
    TestRocketGoldenAndSuddenDeath();
    TestStampedeUltiLaunch();
    TestRodeoMudPatchHazard();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
