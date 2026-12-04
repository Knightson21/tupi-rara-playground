#include "games/labirin/LabirinLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::labirin;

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

void StepFrames(LabirinSimulation& sim, int frames,
                const PlatformerCommand& p1 = {}, const PlatformerCommand& p2 = {},
                float dt = 1.0f / 60.0f) {
    for (int i = 0; i < frames; ++i) {
        PlatformerCommand c1 = p1;
        PlatformerCommand c2 = p2;
        if (i > 0) {
            c1.jumpPressed = false;
            c2.jumpPressed = false;
        }
        sim.Update(dt, c1, c2);
    }
}

void TestHeadStackingAndCarry() {
    LabirinSimulation sim;
    sim.LoadLevel(0);

    // Let both settle on ground
    StepFrames(sim, 5);

    // Measure single jump peak height from ground (floor y = 620, player bottom = 620)
    float startBottom = sim.GetPlayer(PlayerId::Tupi).rect.y + PLAYER_H;
    float minBottomSingle = startBottom;
    PlatformerCommand jumpCmd;
    jumpCmd.jumpPressed = true;
    for (int i = 0; i < 45; ++i) {
        sim.Update(1.0f / 60.0f, (i == 0) ? jumpCmd : PlatformerCommand{}, {});
        float b = sim.GetPlayer(PlayerId::Tupi).rect.y + PLAYER_H;
        if (b < minBottomSingle) minBottomSingle = b;
    }
    float singleJumpHeight = startBottom - minBottomSingle;
    Expect(singleJumpHeight > 95.0f && singleJumpHeight < 120.0f,
           "Single jump height (~108px) cannot reach 130px high balcony alone");

    // Place Rara right above Tupi's head at x = 110 so walking right brings them beside the balcony (x = 220)
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    auto& rara = sim.GetPlayerMutable(PlayerId::Rara);
    tupi.rect.x = 110.0f;
    tupi.rect.y = 620.0f - PLAYER_H;
    rara.rect.x = 110.0f;
    rara.rect.y = tupi.rect.y - PLAYER_H - 6.0f;
    rara.vel = {0.0f, 40.0f};

    StepFrames(sim, 8);
    Expect(sim.GetPlayer(PlayerId::Rara).standingOnPartner,
           "Rara lands and stands cleanly on Tupi's head (Head-Stacking)");

    // Tupi walks right -> Rara rides smoothly on Tupi's head up to x ~ 170 (right beside x = 220 balcony)
    float raraStartX = sim.GetPlayer(PlayerId::Rara).rect.x;
    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 15, walkRight, {});
    Expect(sim.GetPlayer(PlayerId::Rara).rect.x > raraStartX + 40.0f &&
           sim.GetPlayer(PlayerId::Rara).standingOnPartner,
           "Bottom player carries top player horizontally while head-stacked");

    // Rara jumps from Tupi's head while moving right -> clears and lands atop the 130px balcony (y = 490)!
    float minBottomStacked = 620.0f;
    PlatformerCommand p2JumpRight;
    p2JumpRight.jumpPressed = true;
    p2JumpRight.moveX = 1.0f;
    for (int i = 0; i < 45; ++i) {
        PlatformerCommand cmd = p2JumpRight;
        if (i > 0) cmd.jumpPressed = false;
        sim.Update(1.0f / 60.0f, {}, cmd);
        float b = sim.GetPlayer(PlayerId::Rara).rect.y + PLAYER_H;
        if (b < minBottomStacked) minBottomStacked = b;
    }
    const auto& raraAfter = sim.GetPlayer(PlayerId::Rara);
    Expect(minBottomStacked < 485.0f && raraAfter.onGround &&
           std::fabs((raraAfter.rect.y + PLAYER_H) - 490.0f) < 1.0f,
           "Head-stack jump clears and lands cleanly atop the 130px balcony (y = 490)");
}

void TestHeavyCratePushingAndButtonGate() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 5);

    // Level 1 crate starts at x = 690, Blue Button at x = 824, Blue Gate at index 0
    float crateStartX = sim.GetCrates()[0].rect.x;

    // Position Tupi directly left of the crate
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = crateStartX - PLAYER_W - 1.0f;
    tupi.rect.y = 620.0f - PLAYER_H;

    // 1. Single player pushing WITHOUT Action 2 -> heavy crate resists
    PlatformerCommand walkOnly;
    walkOnly.moveX = 1.0f;
    StepFrames(sim, 12, walkOnly, {});
    Expect(std::fabs(sim.GetCrates()[0].rect.x - crateStartX) < 1.0f,
           "Heavy crate resists casual single-player bump without Action 2");

    // 2. Single player holding Action 2 -> pushes heavy crate right smoothly!
    PlatformerCommand pushA2;
    pushA2.moveX = 1.0f;
    pushA2.pushHeld = true;
    StepFrames(sim, 65, pushA2, {});
    Expect(sim.GetCrates()[0].rect.x > crateStartX + 100.0f,
           "Holding Action 2 pushes heavy crate smoothly");
    Expect(sim.GetButtons()[0].pressed,
           "Crate resting on Blue Floor Button activates the button");

    // Let Gate animate open
    StepFrames(sim, 25);
    Expect(sim.GetMechanisms()[0].active && sim.GetMechanisms()[0].openAmount > 0.9f,
           "Activated Blue Button opens Blue Gate");

    // 3. Test pushing together (both players without Action 2)
    sim.LoadLevel(0);
    StepFrames(sim, 5);
    float c0 = sim.GetCrates()[0].rect.x;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = c0 - PLAYER_W - 1.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = c0 - PLAYER_W - 1.0f;
    StepFrames(sim, 25, walkOnly, walkOnly);
    Expect(sim.GetCrates()[0].rect.x > c0 + 40.0f,
           "Both players pushing together move heavy crate without needing Action 2");
}

void TestSpikeAndPitInstantRestart() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 4);

    // Move Tupi onto Level 1 spikes (x = 560..632, y = 604..620)
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = 580.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 574.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRestartCount() == 1 && sim.GetPlayer(PlayerId::Tupi).rect.x < 120.0f,
           "Touching spikes triggers instant level restart");

    // Test pit fall in Level 2 (pit at x = 420..660)
    sim.LoadLevel(1);
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = 500.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.y = ROOM_BOTTOM + 10.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRestartCount() == 2 && sim.GetPlayer(PlayerId::Rara).rect.x < 180.0f,
           "Falling into pit triggers instant level restart");
}

void TestKeyAndThreeLevelProgression() {
    LabirinSimulation sim;
    sim.ResetAll();

    for (int lvl = 0; lvl < LEVEL_COUNT; ++lvl) {
        Expect(sim.GetCurrentLevelIndex() == lvl, "Loaded expected level index");
        Expect(!sim.IsKeyCollected(), "Key starts uncollected in new level");

        // Move Tupi to Key position -> collects Key
        Vector2 k = sim.GetKeyPos();
        sim.GetPlayerMutable(PlayerId::Tupi).rect.x = k.x - PLAYER_W * 0.5f;
        sim.GetPlayerMutable(PlayerId::Tupi).rect.y = k.y - PLAYER_H * 0.5f;
        sim.Update(1.0f / 60.0f, {}, {});
        Expect(sim.IsKeyCollected(), "Touching Golden Key collects it");

        // Only Tupi enters Exit Door -> should NOT clear yet
        Rectangle door = sim.GetExitDoor();
        sim.GetPlayerMutable(PlayerId::Tupi).rect.x = door.x + 12.0f;
        sim.GetPlayerMutable(PlayerId::Tupi).rect.y = door.y + door.height - PLAYER_H;
        sim.Update(1.0f / 60.0f, {}, {});
        Expect(sim.GetCurrentLevelIndex() == lvl && !sim.IsAllCleared(),
               "Single player at Exit Door waits for partner");

        // Rara joins at Exit Door -> clears level (or finishes all 3 levels!)
        sim.GetPlayerMutable(PlayerId::Rara).rect.x = door.x + 18.0f;
        sim.GetPlayerMutable(PlayerId::Rara).rect.y = door.y + door.height - PLAYER_H;
        sim.Update(1.0f / 60.0f, {}, {});
    }

    Expect(sim.IsAllCleared(), "Clearing Level 3 with both players triggers Victory");
}

} // namespace

int main() {
    TestHeadStackingAndCarry();
    TestHeavyCratePushingAndButtonGate();
    TestSpikeAndPitInstantRestart();
    TestKeyAndThreeLevelProgression();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
