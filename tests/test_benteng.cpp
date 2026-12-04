#include "games/benteng/BentengLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::benteng;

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

void StepSeconds(BentengSimulation& sim, float seconds,
                 const HeroCommand& p1 = {}, const HeroCommand& p2 = {},
                 float dt = 1.0f / 60.0f) {
    int steps = static_cast<int>(std::round(seconds / dt));
    for (int i = 0; i < steps; ++i) {
        sim.Update(dt, p1, p2);
    }
}

void TestAutoAttackAndExpDrop() {
    BentengSimulation sim(42);
    sim.SetAutoSpawnEnabled(false);

    // Place a Swarm enemy close to Tupi
    Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
    sim.SpawnEnemyDirect(EnemyType::Swarm, {tupiPos.x - 140.0f, tupiPos.y});

    StepSeconds(sim, 1.5f);
    Expect(sim.GetEnemies().empty(), "Auto-attack kills nearby Swarm enemy automatically");
    Expect(sim.GetTotalKills() == 1, "Kill counter increments to 1");
    Expect(!sim.GetExpGems().empty() || sim.GetTeamExp() > 0, "Defeated enemy drops EXP gem");
}

void TestExpLevelUpAndDualPlayerUpgrades() {
    BentengSimulation sim(100);
    sim.SetAutoSpawnEnabled(false);

    // Drop enough EXP directly on Tupi to fill level 1 bar (8 EXP)
    Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
    sim.SpawnExpGemDirect(tupiPos, 8);
    sim.Update(1.0f / 60.0f, {}, {});

    Expect(sim.GetPhase() == MatchPhase::UpgradeSelection, "Full EXP bar pauses game for Upgrade Selection");
    Expect(sim.GetTeamLevel() == 2, "Team level increases to 2");

    // Verify 3 distinct cards exist
    const auto& cards = sim.GetUpgradeChoices();
    bool allDistinct = (cards[0].type != cards[1].type) &&
                       (cards[1].type != cards[2].type) &&
                       (cards[0].type != cards[2].type);
    Expect(allDistinct, "Upgrade modal presents 3 distinct upgrade cards");

    // P1 moves cursor right and confirms; game must stay paused until P2 also confirms
    HeroCommand p1Right; p1Right.rightPressed = true;
    sim.Update(1.0f / 60.0f, p1Right, {});
    Expect(sim.GetHero(PlayerId::Tupi).cardCursor == 1, "P1 can move upgrade card cursor independently");

    HeroCommand p1Confirm; p1Confirm.confirmPressed = true;
    sim.Update(1.0f / 60.0f, p1Confirm, {});
    Expect(sim.GetPhase() == MatchPhase::UpgradeSelection, "Game remains paused waiting for P2 confirmation");

    // P2 confirms its chosen card -> game resumes!
    HeroCommand p2Confirm; p2Confirm.confirmPressed = true;
    sim.Update(1.0f / 60.0f, {}, p2Confirm);
    Expect(sim.GetPhase() == MatchPhase::Playing, "Game resumes immediately once both players confirm");
}

void TestDashAndFortressRepair() {
    BentengSimulation sim(55);
    sim.SetAutoSpawnEnabled(false);

    // Test Dash (Action 1)
    float startX = sim.GetHero(PlayerId::Tupi).pos.x;
    HeroCommand dashCmd;
    dashCmd.move = {-1.0f, 0.0f};
    dashCmd.dashPressed = true;
    sim.Update(1.0f / 60.0f, dashCmd, {});
    Expect(sim.GetHero(PlayerId::Tupi).dashTimer > 0.0f, "Dash activates on Action 1");
    Expect(sim.GetHero(PlayerId::Tupi).dashCooldown > 1.5f, "Dash sets cooldown");
    Expect(sim.GetHero(PlayerId::Tupi).invulnTimer > 0.0f, "Dash grants brief invulnerability frames");
    StepSeconds(sim, 0.2f);
    Expect(sim.GetHero(PlayerId::Tupi).pos.x < startX - 80.0f, "Dash propels hero quickly in movement direction");

    // Test Fortress Repair (Action 2 near Fortress)
    sim.SetFortressHp(120.0f);
    // Rara starts at FORTRESS_POS.x + 104 which is within REPAIR_RADIUS (118)
    HeroCommand repairCmd;
    repairCmd.repairHeld = true;
    StepSeconds(sim, 1.0f, {}, repairCmd);
    Expect(sim.GetFortressHp() > 135.0f && sim.GetFortressHp() <= FORTRESS_MAX_HP,
           "Holding Action 2 near Fortress repairs Fortress HP");
}

void TestReviveMechanic() {
    BentengSimulation sim(77);
    sim.SetAutoSpawnEnabled(false);

    // Down Tupi and move Rara right next to Tupi
    auto& tupi = sim.GetHeroMutable(PlayerId::Tupi);
    auto& rara = sim.GetHeroMutable(PlayerId::Rara);
    tupi.hp = 0.0f;
    tupi.downed = true;
    rara.pos = {tupi.pos.x + 30.0f, tupi.pos.y};

    StepSeconds(sim, 1.2f);
    Expect(tupi.downed && tupi.beingRevived && tupi.reviveProgress > 1.0f,
           "Standing near downed partner builds revive progress");

    StepSeconds(sim, 1.5f);
    Expect(!tupi.downed && tupi.hp > 50.0f,
           "Downed partner revives after 2.5 seconds of proximity");
}

void TestVictoryAndDefeatConditions() {
    // 1. Victory after surviving 120 seconds
    BentengSimulation simWin(1);
    simWin.SetAutoSpawnEnabled(false);
    simWin.SetElapsedTime(119.5f);
    StepSeconds(simWin, 0.8f);
    Expect(simWin.GetPhase() == MatchPhase::Victory, "Surviving 120 seconds triggers Victory");

    // 2. Defeat when Fortress HP reaches 0
    BentengSimulation simFort(2);
    simFort.SetAutoSpawnEnabled(false);
    simFort.SetFortressHp(0.0f);
    simFort.Update(1.0f / 60.0f, {}, {});
    Expect(simFort.GetPhase() == MatchPhase::Defeat &&
           simFort.GetDefeatReason() == DefeatReason::FortressDestroyed,
           "Fortress HP reaching 0 triggers Defeat (FortressDestroyed)");

    // 3. Defeat when both players are downed simultaneously
    BentengSimulation simDown(3);
    simDown.SetAutoSpawnEnabled(false);
    simDown.GetHeroMutable(PlayerId::Tupi).downed = true;
    simDown.GetHeroMutable(PlayerId::Rara).downed = true;
    simDown.Update(1.0f / 60.0f, {}, {});
    Expect(simDown.GetPhase() == MatchPhase::Defeat &&
           simDown.GetDefeatReason() == DefeatReason::BothPlayersDowned,
           "Both players downed simultaneously triggers Defeat (BothPlayersDowned)");
}

} // namespace

int main() {
    TestAutoAttackAndExpDrop();
    TestExpLevelUpAndDualPlayerUpgrades();
    TestDashAndFortressRepair();
    TestReviveMechanic();
    TestVictoryAndDefeatConditions();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
