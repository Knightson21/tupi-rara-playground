#include "games/bola/BolaLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::bola;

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

void TestPowerKickDashAndGoal() {
    BolaSimulation sim;
    sim.ResetMatch();

    // Position Tupi right behind center ball facing right toward Rara's goal
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.pos = {FIELD_CENTER_X - 42.0f, FIELD_CENTER_Y};
    tupi.facing = {1.0f, 0.0f};
    // Move Rara out of the way to test clean shot into right goal
    sim.GetPlayerMutable(PlayerId::Rara).pos = {FIELD_RIGHT - 180.0f, FIELD_TOP + 60.0f};

    BolaCommand kick;
    kick.move = {1.0f, 0.0f};
    kick.kickPressed = true;
    sim.Update(1.0f / 60.0f, kick, {});

    Expect(sim.GetBall().vel.x > 550.0f, "Power Kick launches soccer ball rapidly toward opponent goal");

    // Step frames until ball enters Right Goal (Tupi scores!)
    bool scored = false;
    for (int i = 0; i < 120; ++i) {
        sim.Update(1.0f / 60.0f, {}, {});
        if (sim.GetScore(PlayerId::Tupi) == 1) {
            scored = true;
            break;
        }
    }
    Expect(scored && sim.IsGoalCelebration(), "Ball crossing right goal mouth scores 1 goal for Tupi");

    // Wait out goal celebration -> kickoff resets ball to center
    for (int i = 0; i < 120; ++i) sim.Update(1.0f / 60.0f, {}, {});
    Expect(!sim.IsGoalCelebration() && std::fabs(sim.GetBall().pos.x - FIELD_CENTER_X) < 1.0f,
           "After goal celebration, ball resets to center for kickoff");
}

void TestFiveGoalsWinsMatch() {
    BolaSimulation sim;
    sim.ResetMatch();

    for (int g = 0; g < GOALS_TO_WIN; ++g) {
        sim.GetBallMutable().pos = {FIELD_RIGHT + 16.0f, FIELD_CENTER_Y};
        sim.GetBallMutable().vel = {300.0f, 0.0f};
        sim.Update(1.0f / 60.0f, {}, {});
        if (!sim.IsMatchOver()) {
            for (int i = 0; i < 120; ++i) sim.Update(1.0f / 60.0f, {}, {});
        }
    }

    Expect(sim.IsMatchOver() && sim.GetWinner() == PlayerId::Tupi &&
           sim.GetScore(PlayerId::Tupi) == GOALS_TO_WIN,
           "First player to reach 5 goals wins Bola Taman immediately");
}

void TestGoldenGoalTiebreaker() {
    BolaSimulation sim;
    sim.ResetMatch();

    // Run 90s clock down to 0 while tied 0-0 -> enters Golden Goal!
    for (int i = 0; i < 91 * 60; ++i) {
        sim.Update(1.0f / 60.0f, {}, {});
        if (sim.IsGoldenGoal()) break;
    }
    Expect(sim.IsGoldenGoal() && !sim.IsMatchOver(),
           "Tied score at 00:00 triggers Golden Goal overtime");

    // Rara scores into Left Goal -> wins immediately!
    sim.GetBallMutable().pos = {FIELD_LEFT - 16.0f, FIELD_CENTER_Y};
    sim.GetBallMutable().vel = {-300.0f, 0.0f};
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.IsMatchOver() && sim.GetWinner() == PlayerId::Rara,
           "Scoring in Golden Goal wins the match immediately");
}

void TestFieldPowerUps() {
    BolaSimulation sim;
    sim.ResetMatch();

    // 1. Giant Ball expands ball radius to 1.8x
    sim.SpawnPowerUpDirect(PowerUpType::GiantBall, sim.GetPlayer(PlayerId::Tupi).pos);
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(!sim.GetFieldPowerUp().active && sim.GetCurrentBallRadius() > BALL_RADIUS * 1.7f,
           "Picking up GiantBall expands soccer ball radius to 1.8x");

    // 2. Turbo Boots boosts collector speed
    sim.SpawnPowerUpDirect(PowerUpType::TurboBoots, sim.GetPlayer(PlayerId::Tupi).pos);
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetPlayer(PlayerId::Tupi).turboTimer > 6.0f,
           "Picking up TurboBoots activates speed boost timer on collector");

    // 3. Ice Freeze freezes the OPPONENT (Rara)
    sim.SpawnPowerUpDirect(PowerUpType::IceFreeze, sim.GetPlayer(PlayerId::Tupi).pos);
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetPlayer(PlayerId::Rara).freezeTimer > 2.5f &&
           sim.GetPlayer(PlayerId::Tupi).freezeTimer <= 0.0f,
           "Picking up IceFreeze freezes the opponent without affecting collector");
}

} // namespace

int main() {
    TestPowerKickDashAndGoal();
    TestFiveGoalsWinsMatch();
    TestGoldenGoalTiebreaker();
    TestFieldPowerUps();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
