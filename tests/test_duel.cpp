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

void TestFourteenDistinctHumanTekkenFighters() {
    const auto& ryuji   = DuelSimulation::GetProfile(FighterId::Ryuji);
    const auto& alina   = DuelSimulation::GetProfile(FighterId::Alina);
    const auto& taiga   = DuelSimulation::GetProfile(FighterId::Taiga);
    const auto& bara    = DuelSimulation::GetProfile(FighterId::Bara);
    const auto& leon    = DuelSimulation::GetProfile(FighterId::Leon);
    const auto& kael    = DuelSimulation::GetProfile(FighterId::Kael);
    const auto& tariq   = DuelSimulation::GetProfile(FighterId::Tariq);
    const auto& zara    = DuelSimulation::GetProfile(FighterId::Zara);
    const auto& kenshin = DuelSimulation::GetProfile(FighterId::Kenshin);
    const auto& meilin  = DuelSimulation::GetProfile(FighterId::Meilin);
    const auto& drago   = DuelSimulation::GetProfile(FighterId::Drago);
    const auto& sergei  = DuelSimulation::GetProfile(FighterId::Sergei);
    const auto& titan   = DuelSimulation::GetProfile(FighterId::Titan);
    const auto& claire  = DuelSimulation::GetProfile(FighterId::Claire);

    Expect(FIGHTER_COUNT == 14 && alina.hasWingsAndChainsaws && leon.hasBoxingGloves &&
           kenshin.hasKatana && zara.hasMysticClaw &&
           claire.sidestepSpeed > alina.sidestepSpeed && titan.maxHp >= bara.maxHp &&
           tariq.stance == FighterStance::DesertFalcon && zara.stance == FighterStance::ZafinaTarantula &&
           meilin.walkSpeed > ryuji.walkSpeed && drago.stance != sergei.stance && taiga.stance != kael.stance,
           "All 14 human fighters have unique stances, gear (Alisa wings, Katana, Azazel claw), and distinct stats");

    MoveDef ryujiEwgf   = DuelSimulation::GetMove(FighterId::Ryuji,   MoveId::ForwardPunch);
    MoveDef alinaSaw    = DuelSimulation::GetMove(FighterId::Alina,   MoveId::ForwardPunch);
    MoveDef tariqSlide  = DuelSimulation::GetMove(FighterId::Tariq,   MoveId::LowSweep);
    MoveDef tariqHop    = DuelSimulation::GetMove(FighterId::Tariq,   MoveId::ForwardKick);
    MoveDef zaraClaw    = DuelSimulation::GetMove(FighterId::Zara,    MoveId::ForwardPunch);
    MoveDef zaraSpider  = DuelSimulation::GetMove(FighterId::Zara,    MoveId::LowSweep);
    MoveDef kenshinSpin = DuelSimulation::GetMove(FighterId::Kenshin, MoveId::ForwardPunch);
    MoveDef dragoJab4   = DuelSimulation::GetMove(FighterId::Drago,   MoveId::Jab4);
    MoveDef sergeiWr2   = DuelSimulation::GetMove(FighterId::Sergei,  MoveId::ForwardPunch);
    MoveDef titanThrow  = DuelSimulation::GetMove(FighterId::Titan,   MoveId::Throw);
    MoveDef titanDrop   = DuelSimulation::GetMove(FighterId::Titan,   MoveId::ForwardKick);
    MoveDef claireMatt  = DuelSimulation::GetMove(FighterId::Claire,  MoveId::ForwardKick);

    Expect(ryujiEwgf.anim == MoveAnimStyle::ElectricUppercut &&
           alinaSaw.anim == MoveAnimStyle::ChainsawRush && alinaSaw.multiHit &&
           tariqSlide.anim == MoveAnimStyle::DesertSlide && tariqHop.anim == MoveAnimStyle::HopkickLaunch && tariqHop.launchVelY > 7.0f &&
           zaraClaw.anim == MoveAnimStyle::MysticClaw && zaraSpider.anim == MoveAnimStyle::SpiderCrawl &&
           kenshinSpin.anim == MoveAnimStyle::BladeSpin && kenshinSpin.multiHit &&
           dragoJab4.id == MoveId::Jab4 && sergeiWr2.anim == MoveAnimStyle::SupermanPunch &&
           titanThrow.damage >= 28.0f && titanDrop.anim == MoveAnimStyle::DropKick &&
           claireMatt.anim == MoveAnimStyle::MatterhornKick && claireMatt.launchVelY > 7.5f,
           "All 14 fighters have authentic distinct Tekken movesets & non-Mokujin signature animations");
}

void TestAlinaMultiHitChainsawAndSidestepStrike() {
    DuelSimulation sim;
    sim.SetFighterSelection(FighterId::Alina, FighterId::Ryuji);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.75f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {+0.75f, 0.0f, 0.0f};

    // Alina Forward+Punch = Chainsaw Destructive Rush (multi-hit 2x!)
    DuelCommand sawRush;
    sawRush.moveX = 1.0f;
    sawRush.punchPressed = true;
    DuelCommand walkIn;
    walkIn.moveX = -1.0f;

    int sawEvents = 0;
    for (int f = 0; f < 35; ++f) {
        DuelCommand c1 = (f == 0) ? sawRush : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == DuelEventType::ChainsawHit) sawEvents++;
        }
    }
    Expect(sawEvents >= 2 && sim.GetFighter(PlayerId::Tupi).comboHits >= 2,
           "Alina's Alisa-style Chainsaw Destructive Rush lands rapid multi-hit combo");

    // Tekken Sidestep Strike (Up -> Punch cancels sidestep into SidestepStrike!)
    sim.ResetMatch();
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.80f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {+0.80f, 0.0f, 0.0f};
    DuelCommand ss;
    ss.sidestepUp = true;
    Step(sim, 4, ss, {});
    DuelCommand ssPunch;
    ssPunch.punchPressed = true;
    sim.Update(1.0f / 60.0f, ssPunch, {});
    Expect(sim.GetFighter(PlayerId::Tupi).state == FighterActionState::Attacking &&
           sim.GetFighter(PlayerId::Tupi).currentMove.id == MoveId::SidestepStrike,
           "Pressing Attack during 3D Sidestep executes special tracking Tekken Sidestep Strike");
}

void TestHighMidLowGuardAndThrow() {
    DuelSimulation sim;
    sim.SetFighterSelection(FighterId::Ryuji, FighterId::Alina);

    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};

    DuelCommand jab;
    jab.punchPressed = true;
    DuelCommand standGuard;
    standGuard.moveX = 1.0f;
    Step(sim, 14, jab, standGuard);
    Expect(std::fabs(sim.GetFighter(PlayerId::Rara).hp - sim.GetFighter(PlayerId::Rara).maxHp) < 0.1f,
           "Standing guard blocks High Jab cleanly with 0 damage");

    Step(sim, 30);

    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};
    DuelCommand lowSweep;
    lowSweep.crouchHeld = true;
    lowSweep.kickPressed = true;
    float hpBeforeLow = sim.GetFighter(PlayerId::Rara).hp;
    Step(sim, 18, lowSweep, standGuard);
    Expect(sim.GetFighter(PlayerId::Rara).hp < hpBeforeLow - 8.0f,
           "Tekken Hell Sweep breaks standing guard and deals damage");
    Expect(sim.GetFighter(PlayerId::Rara).trailHp > sim.GetFighter(PlayerId::Rara).hp,
           "Trailing damage HP bar lags smoothly behind real HP on clean hit");

    Step(sim, 40);
    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};
    float hpBeforeCrouchBlock = sim.GetFighter(PlayerId::Rara).hp;
    DuelCommand crouchGuard;
    crouchGuard.crouchHeld = true;
    Step(sim, 18, lowSweep, crouchGuard);
    Expect(std::fabs(sim.GetFighter(PlayerId::Rara).hp - hpBeforeCrouchBlock) < 0.1f,
           "Crouching Low Guard blocks Low Sweep cleanly");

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
    sim.SetFighterSelection(FighterId::Ryuji, FighterId::Bara);

    sim.GetFighterMutable(PlayerId::Tupi).pos = {-0.65f, 0.0f, 0.0f};
    sim.GetFighterMutable(PlayerId::Rara).pos = {0.65f, 0.0f, 0.0f};

    DuelCommand launcher;
    launcher.moveX = 1.0f;
    launcher.punchPressed = true;
    DuelCommand walkIn;
    walkIn.moveX = -1.0f;

    bool sawAirborne = false;
    for (int f = 0; f < 30; ++f) {
        DuelCommand c1 = (f == 0) ? launcher : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        if (sim.GetFighter(PlayerId::Rara).state == FighterActionState::Airborne &&
            sim.GetFighter(PlayerId::Rara).pos.y > 0.35f) {
            sawAirborne = true;
        }
    }
    Expect(sawAirborne, "Ryuji Electric Wind Fist pops opponent cleanly into air for juggle combos");

    // Test Tekken Wall Splat with Bara's Burning Deathfist near right arena wall!
    sim.SetFighterSelection(FighterId::Bara, FighterId::Ryuji);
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
    Expect(sawWallSplat, "Bara's Burning Deathfist triggers Tekken Wall Splat against 3D arena edge");
}

void TestSidestepAndBestOfThreeRounds() {
    DuelSimulation sim;
    sim.SetFighterSelection(FighterId::Taiga, FighterId::Kael);

    DuelCommand ss;
    ss.sidestepUp = true;
    float zBefore = sim.GetFighter(PlayerId::Tupi).pos.z;
    Step(sim, 12, ss, {});
    Expect(std::fabs(sim.GetFighter(PlayerId::Tupi).pos.z - zBefore) > 0.5f,
           "Up press executes smooth 3D Sidestep moving into 3D arena depth");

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

    sim.SetFighterSelection(FighterId::Alina, FighterId::Ryuji);
    auto& p1 = sim.GetFighterMutable(PlayerId::Tupi);
    auto& p2 = sim.GetFighterMutable(PlayerId::Rara);
    p1.pos = {-0.75f, 0.0f, 0.0f};
    p2.pos = {+0.75f, 0.0f, 0.0f};

    p1.hp = p1.maxHp * 0.25f;
    Expect(p1.IsInRage(), "Fighter enters Rage mode when HP drops to or below 30%");

    DuelCommand rageCmd;
    rageCmd.throwPressed = true;
    DuelCommand walkIn;
    walkIn.moveX = -1.0f;
    float p2HpBefore = p2.hp;
    bool sawRageEvent = false;
    for (int f = 0; f < 45; ++f) {
        DuelCommand c1 = (f == 0) ? rageCmd : DuelCommand{};
        sim.Update(1.0f / 60.0f, c1, walkIn);
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == DuelEventType::RageArtUsed) sawRageEvent = true;
        }
    }
    Expect(sawRageEvent && !p1.IsInRage() && p1.rageArtUsed,
           "P+K in Rage executes character-specific Rage Art and consumes Rage for the round");
    Expect(p2.hp <= p2HpBefore - 28.0f,
           "Alina's multi-hit Valkyrie Chainsaw Rage Art deals massive super damage (>= 28 dmg)");
}

void TestMokujinModePerRoundRandomization() {
    DuelSimulation sim;
    sim.SetFighterSelection(FighterId::Ryuji, FighterId::Alina);
    sim.SetMokujinMode(true, true, 4242u);
    sim.ResetMatch();

    Expect(sim.IsMokujinMode(PlayerId::Tupi) && sim.IsMokujinMode(PlayerId::Rara),
           "Mokujin mode flag reports active for both players");
    FighterId r1P1 = sim.GetFighter(PlayerId::Tupi).fighter;
    FighterId r1P2 = sim.GetFighter(PlayerId::Rara).fighter;

    // Trigger Round 2 transition
    sim.GetFighterMutable(PlayerId::Rara).hp = 0.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Step(sim, 150);

    FighterId r2P1 = sim.GetFighter(PlayerId::Tupi).fighter;
    FighterId r2P2 = sim.GetFighter(PlayerId::Rara).fighter;
    Expect(sim.GetRoundNumber() == 2 && r2P1 != r1P1 && r2P2 != r1P2,
           "Mokujin mode rolls fresh distinct fighting styles at Round 2 start");
}

} // namespace

int main() {
    TestFourteenDistinctHumanTekkenFighters();
    TestAlinaMultiHitChainsawAndSidestepStrike();
    TestHighMidLowGuardAndThrow();
    TestLauncherAirJuggleAndWallSplat();
    TestSidestepAndBestOfThreeRounds();
    TestArenasAndRageArt();
    TestMokujinModePerRoundRandomization();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
