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

void Step(DuelSimulation& sim, int frames, const DuelCommand& c1 = {}, const DuelCommand& c2 = {}) {
    for (int i = 0; i < frames; ++i) {
        DuelCommand p1 = c1;
        DuelCommand p2 = c2;
        if (i > 0) {
            p1.punchPressed = false;
            p1.kickPressed = false;
            p1.throwPressed = false;
            p1.sidestepUp = false;
            p2.punchPressed = false;
            p2.kickPressed = false;
            p2.throwPressed = false;
            p2.sidestepUp = false;
        }
        sim.Update(1.0f / 60.0f, p1, p2);
    }
}

void TestFourDistinctMechaRosters() {
    const auto& tupi = DuelSimulation::GetProfile(MechaId::MechaTupi);
    const auto& rara = DuelSimulation::GetProfile(MechaId::MechaRara);
    const auto& sapi = DuelSimulation::GetProfile(MechaId::MechaSapi);
    const auto& kastil = DuelSimulation::GetProfile(MechaId::MechaKastil);

    Expect(rara.walkSpeed > tupi.walkSpeed && sapi.maxHp > tupi.maxHp && kastil.maxHp > rara.maxHp,
           "All 4 Mecha fighters have distinct HP and speed profiles");

    MoveDef tupiFwdP = DuelSimulation::GetMove(MechaId::MechaTupi, MoveId::ForwardPunch);
    MoveDef raraFwdK = DuelSimulation::GetMove(MechaId::MechaRara, MoveId::ForwardKick);
    MoveDef sapiFwdP = DuelSimulation::GetMove(MechaId::MechaSapi, MoveId::ForwardPunch);
    MoveDef kastilJab4 = DuelSimulation::GetMove(MechaId::MechaKastil, MoveId::Jab4);

    Expect(tupiFwdP.launchVelY > 6.0f && raraFwdK.launchVelY > 6.0f &&
           sapiFwdP.damage >= 24.0f && sapiFwdP.wallSplat && kastilJab4.id == MoveId::Jab4,
           "Each Mecha has unique Tekken 4 signature movesets (Launchers, Deathfist, 4-hit rush)");
}

void TestHighMidLowGuardAndThrow() {
    DuelSimulation sim;
    sim.SetMechaSelection(MechaId::MechaTupi, MechaId::MechaRara);

    // Position fighters in close melee range (1.3m apart)
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};

    // 1. Standing back-guard blocks High Jab cleanly!
    DuelCommand jab;
    jab.punchPressed = true;
    DuelCommand standGuard;
    standGuard.moveX = 1.0f; // P2 walks right (away from P1) -> active standing guard
    Step(sim, 14, jab, standGuard);
    Expect(std::fabs(sim.GetFighter(PlayerId::Rara).hp - sim.GetFighter(PlayerId::Rara).maxHp) < 0.1f,
           "Standing guard blocks High Jab cleanly with 0 damage");

    // Let stun/recovery clear
    Step(sim, 30);

    // 2. Low Sweep breaks Standing Guard!
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};
    DuelCommand lowSweep;
    lowSweep.crouchHeld = true;
    lowSweep.kickPressed = true;
    float hpBeforeLow = sim.GetFighter(PlayerId::Rara).hp;
    Step(sim, 18, lowSweep, standGuard);
    Expect(sim.GetFighter(PlayerId::Rara).hp < hpBeforeLow - 8.0f,
           "Tekken Low Sweep breaks standing guard and deals damage");
    Expect(sim.GetFighter(PlayerId::Rara).trailHp > sim.GetFighter(PlayerId::Rara).hp,
           "Trailing damage HP bar lags smoothly behind real HP on clean hit");

    // 3. Crouching blocks Low Sweep!
    Step(sim, 40);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};
    float hpBeforeCrouchBlock = sim.GetFighter(PlayerId::Rara).hp;
    DuelCommand crouchGuard;
    crouchGuard.crouchHeld = true;
    Step(sim, 18, lowSweep, crouchGuard);
    Expect(std::fabs(sim.GetFighter(PlayerId::Rara).hp - hpBeforeCrouchBlock) < 0.1f,
           "Crouching Low Guard blocks Low Sweep cleanly");

    // 4. Throw breaks Standing Guard!
    Step(sim, 35);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};
    float hpBeforeThrow = sim.GetFighter(PlayerId::Rara).hp;
    DuelCommand grab;
    grab.throwPressed = true;
    Step(sim, 18, grab, standGuard);
    Expect(sim.GetFighter(PlayerId::Rara).hp <= hpBeforeThrow - 18.0f,
           "Tekken Throw (P+K) breaks standing guard for heavy slam damage");
}

void TestLauncherAirJuggleAndWallSplat() {
    DuelSimulation sim;
    sim.SetMechaSelection(MechaId::MechaTupi, MechaId::MechaSapi);

    // Put Rara walking forward (unguarded) in front of Tupi
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};

    DuelCommand launcher;
    launcher.moveX = 1.0f; // Forward + Punch = Electric Fox Fist Launcher!
    launcher.punchPressed = true;
    DuelCommand walkIn;
    walkIn.moveX = -1.0f; // P2 walks forward (not guarding)

    bool sawAirborne = false;
    for (int f = 0; f < 30; ++f) {
        DuelCommand c1 = (f == 0) ? launcher : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        if (sim.GetFighter(PlayerId::Rara).state == FighterActionState::Airborne &&
            sim.GetFighter(PlayerId::Rara).pos.y > 0.35f) {
            sawAirborne = true;
        }
    }
    Expect(sawAirborne, "Forward+Punch Launcher pops opponent cleanly into air for juggle combos");

    // Test Tekken 4 Wall Splat with Mecha-Sapi's Deathfist near right arena wall!
    sim.SetMechaSelection(MechaId::MechaSapi, MechaId::MechaTupi);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {ARENA_RADIUS - 2.0f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {ARENA_RADIUS - 0.85f, 0.0f, 0.0f};

    bool sawWallSplat = false;
    for (int f = 0; f < 45; ++f) {
        DuelCommand c1 = (f == 0) ? launcher : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == DuelEventType::WallSplat) sawWallSplat = true;
        }
    }
    Expect(sawWallSplat, "Heavy knockback into 3D arena edge triggers Tekken 4 Wall Splat");
}

void TestSidestepAndBestOfThreeRounds() {
    DuelSimulation sim;
    sim.SetMechaSelection(MechaId::MechaTupi, MechaId::MechaRara);

    // Test 3D Sidestep moves fighter along Z depth axis
    DuelCommand ss;
    ss.sidestepUp = true;
    float zBefore = sim.GetFighter(PlayerId::Tupi).pos.z;
    Step(sim, 12, ss, {});
    Expect(std::fabs(sim.GetFighter(PlayerId::Tupi).pos.z - zBefore) > 0.5f,
           "Up press executes smooth 3D Sidestep moving into 3D arena depth");

    // Best-of-3 rounds KO progression
    sim.ResetMatch();
    sim.GetFighterMutable(PlayerId::Rara).hp = 0.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.IsRoundOver() && !sim.IsMatchOver() && sim.GetRoundsWon(PlayerId::Tupi) == 1 && sim.WasPerfectRound(),
           "KO in Round 1 awards Perfect round to Tupi without ending Best-of-3 match");

    Step(sim, 150);
    Expect(sim.GetRoundNumber() == 2 && !sim.IsRoundOver() &&
           std::fabs(sim.GetFighter(PlayerId::Rara).hp - sim.GetFighter(PlayerId::Rara).maxHp) < 0.1f,
           "Round 2 resets positions and restores full HP");

    sim.GetFighterMutable(PlayerId::Rara).hp = 0.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.IsMatchOver() && sim.GetMatchWinner() == PlayerId::Tupi &&
           sim.GetRoundsWon(PlayerId::Tupi) == 2,
           "Winning 2 rounds crowns Match Winner");
}

void TestArenasAndRageArt() {
    DuelSimulation sim;
    sim.SetArena(ArenaTheme::PantaiSunset);
    Expect(sim.GetArena() == ArenaTheme::PantaiSunset &&
           std::string(GetArenaName(ArenaTheme::AtapKastil)) == "ATAP KASTIL",
           "DuelSimulation supports selecting all 3 3D Arenas");

    sim.SetMechaSelection(MechaId::MechaTupi, MechaId::MechaRara);
    auto& p1 = sim.GetFighterMutable(PlayerId::Tupi);
    auto& p2 = sim.GetFighterMutable(PlayerId::Rara);
    p1.pos = {-0.75f, 0.0f, 0.0f};
    p2.pos = {+0.75f, 0.0f, 0.0f};

    // Drop P1 HP below 30% -> Rage activates!
    p1.hp = p1.maxHp * 0.25f;
    Expect(p1.IsInRage(), "Fighter enters Rage mode when HP drops to or below 30%");

    // Press P+K while in Rage against an unguarded walking opponent -> triggers Rage Art once per round!
    DuelCommand rageCmd;
    rageCmd.throwPressed = true;
    DuelCommand walkIn;
    walkIn.moveX = -1.0f;
    float p2HpBefore = p2.hp;
    bool sawRageEvent = false;
    for (int f = 0; f < 40; ++f) {
        DuelCommand c1 = (f == 0) ? rageCmd : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == DuelEventType::RageArtUsed) sawRageEvent = true;
        }
    }
    Expect(sawRageEvent && !p1.IsInRage() && p1.rageArtUsed,
           "P+K in Rage executes character-specific Rage Art and consumes Rage for the round");
    Expect(p2.hp <= p2HpBefore - 28.0f,
           "Clean Rage Art hit deals massive super damage (>= 28 dmg)");
}

} // namespace

int main() {
    TestFourDistinctMechaRosters();
    TestHighMidLowGuardAndThrow();
    TestLauncherAirJuggleAndWallSplat();
    TestSidestepAndBestOfThreeRounds();
    TestArenasAndRageArt();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
