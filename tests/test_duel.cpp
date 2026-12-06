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

void TestMeleeGuardAndSpecials() {
    DuelSimulation sim;
    sim.ResetMatch();

    // Place fighters face-to-face
    auto& tupi = sim.GetFighterMutable(PlayerId::Tupi);
    auto& rara = sim.GetFighterMutable(PlayerId::Rara);
    tupi.rect.x = 500.0f;
    tupi.facing = 1.0f;
    rara.rect.x = 550.0f;
    rara.facing = -1.0f;

    // 1. Unblocked melee hit deals 10 dmg
    DuelCommand atkCmd;
    atkCmd.attackPressed = true;
    sim.Update(1.0f / 60.0f, atkCmd, {});
    Expect(std::fabs(sim.GetFighter(PlayerId::Rara).hp - 90.0f) < 0.1f,
           "Unblocked melee attack deals 10 damage");

    // Wait hitstun & attack cooldown
    for (int i = 0; i < 30; ++i) sim.Update(1.0f / 60.0f, {}, {});

    // 2. Blocking reduces damage by 75% (chip damage ~2.5)
    sim.GetFighterMutable(PlayerId::Tupi).rect.x = 500.0f;
    sim.GetFighterMutable(PlayerId::Rara).rect.x = 550.0f;
    float hpBeforeBlock = sim.GetFighter(PlayerId::Rara).hp;
    DuelCommand blockCmd;
    blockCmd.blockHeld = true;
    sim.Update(1.0f / 60.0f, atkCmd, blockCmd);
    float dmgBlocked = hpBeforeBlock - sim.GetFighter(PlayerId::Rara).hp;
    Expect(dmgBlocked > 1.5f && dmgBlocked < 4.0f,
           "Holding Down blocks attack and reduces damage to ~25% chip");

    // 3. Rara's Star Ribbon Wave projectile hits Tupi from range
    sim.ResetMatch();
    sim.GetFighterMutable(PlayerId::Tupi).rect.x = 400.0f;
    sim.GetFighterMutable(PlayerId::Rara).rect.x = 650.0f;
    sim.GetFighterMutable(PlayerId::Rara).facing = -1.0f;
    DuelCommand specialCmd;
    specialCmd.specialPressed = true;
    sim.Update(1.0f / 60.0f, {}, specialCmd);
    Expect(!sim.GetProjectiles().empty(), "Rara special spawns Star Ribbon Wave projectile");

    for (int i = 0; i < 40; ++i) sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetFighter(PlayerId::Tupi).hp < 85.0f,
           "Rara Star Ribbon Wave projectile travels and damages Tupi");

    // 4. Tupi's Blazing Fox Dash hits Rara
    sim.ResetMatch();
    sim.GetFighterMutable(PlayerId::Tupi).rect.x = 420.0f;
    sim.GetFighterMutable(PlayerId::Tupi).facing = 1.0f;
    sim.GetFighterMutable(PlayerId::Rara).rect.x = 540.0f;
    sim.Update(1.0f / 60.0f, specialCmd, {});
    for (int i = 0; i < 20; ++i) sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetFighter(PlayerId::Rara).hp <= 80.0f,
           "Tupi Blazing Fox Dash lunges forward and deals special damage");
}

void TestBestOfThreeRoundsAndKO() {
    DuelSimulation sim;
    sim.ResetMatch();

    // KO Rara in Round 1
    sim.GetFighterMutable(PlayerId::Rara).hp = 0.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.IsRoundOver() && !sim.IsMatchOver() && sim.GetRoundsWon(PlayerId::Tupi) == 1,
           "KO in Round 1 awards round to Tupi without ending Best-of-3 match");

    // Advance transition into Round 2
    for (int i = 0; i < 140; ++i) sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRoundNumber() == 2 && !sim.IsRoundOver() &&
           std::fabs(sim.GetFighter(PlayerId::Rara).hp - MAX_HP) < 0.1f,
           "Round 2 starts with full HP");

    // KO Rara again in Round 2 -> Match Over!
    sim.GetFighterMutable(PlayerId::Rara).hp = 0.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.IsMatchOver() && sim.GetMatchWinner() == PlayerId::Tupi &&
           sim.GetRoundsWon(PlayerId::Tupi) == 2,
           "Winning 2 rounds wins the Best-of-3 Duel Taman match");
}

} // namespace

int main() {
    TestMeleeGuardAndSpecials();
    TestBestOfThreeRoundsAndKO();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
