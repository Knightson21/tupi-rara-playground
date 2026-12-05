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
    Expect(singleJumpHeight > 110.0f && singleJumpHeight < 135.0f,
           "Single jump height (~120px) cannot reach 140px high balcony alone");

    // Place Rara right above Tupi's head at x = 115 so walking right brings them beside the balcony (x = 230)
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    auto& rara = sim.GetPlayerMutable(PlayerId::Rara);
    tupi.rect.x = 115.0f;
    tupi.rect.y = 620.0f - PLAYER_H;
    rara.rect.x = 115.0f;
    rara.rect.y = tupi.rect.y - PLAYER_H - 6.0f;
    rara.vel = {0.0f, 40.0f};

    StepFrames(sim, 8);
    Expect(sim.GetPlayer(PlayerId::Rara).standingOnPartner,
           "Rara lands and stands cleanly on Tupi's head (Head-Stacking)");

    // Tupi walks right -> Rara rides smoothly on Tupi's head up to x ~ 175 (right beside x = 230 balcony)
    float raraStartX = sim.GetPlayer(PlayerId::Rara).rect.x;
    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 15, walkRight, {});
    Expect(sim.GetPlayer(PlayerId::Rara).rect.x > raraStartX + 40.0f &&
           sim.GetPlayer(PlayerId::Rara).standingOnPartner,
           "Bottom player carries top player horizontally while head-stacked");

    // Rara jumps from Tupi's head while moving right -> clears and lands atop the 140px balcony (y = 480)!
    float minBottomStacked = 620.0f;
    PlatformerCommand p2JumpRight;
    p2JumpRight.jumpPressed = true;
    p2JumpRight.moveX = 1.0f;
    for (int i = 0; i < 48; ++i) {
        PlatformerCommand cmd = p2JumpRight;
        if (i > 0) cmd.jumpPressed = false;
        sim.Update(1.0f / 60.0f, {}, cmd);
        float b = sim.GetPlayer(PlayerId::Rara).rect.y + PLAYER_H;
        if (b < minBottomStacked) minBottomStacked = b;
    }
    const auto& raraAfter = sim.GetPlayer(PlayerId::Rara);
    Expect(minBottomStacked < 475.0f && raraAfter.onGround &&
           std::fabs((raraAfter.rect.y + PLAYER_H) - 480.0f) < 1.0f,
           "Head-stack jump clears and lands cleanly atop the 140px balcony (y = 480)");
}

void TestCratePushPullRespawnAndButtonGate() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 5);

    // Level 1 crate starts at x = 700, Blue Button at x = 846..926, Blue Gate at index 0
    float crateStartX = sim.GetCrates()[0].rect.x;

    // Position Tupi directly left of the crate
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = crateStartX - PLAYER_W - 1.0f;
    tupi.rect.y = 620.0f - PLAYER_H;

    // 1. Single player simply walking into crate -> pushes automatically without needing Action 2!
    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 65, walkRight, {});
    float cratePushedX = sim.GetCrates()[0].rect.x;
    Expect(cratePushedX > crateStartX + 120.0f,
           "Walking into crate pushes it smoothly without needing Action 2");
    Expect(sim.GetButtons()[0].pressed,
           "Crate resting on Blue Floor Button activates the button");

    // Let Gate animate open
    StepFrames(sim, 25);
    Expect(sim.GetMechanisms()[0].active && sim.GetMechanisms()[0].openAmount > 0.9f,
           "Activated Blue Button opens Blue Gate");

    // 2. Holding Action 2 while walking AWAY pulls the crate back (prevents soft-lock!)
    PlatformerCommand pullLeft;
    pullLeft.moveX = -1.0f;
    pullLeft.pushHeld = true;
    StepFrames(sim, 30, pullLeft, {});
    Expect(sim.GetCrates()[0].rect.x < cratePushedX - 40.0f,
           "Holding Action 2 while moving away pulls crate back (anti soft-lock)");

    // 3. Test pushing together (both players move faster than solo!)
    sim.LoadLevel(0);
    StepFrames(sim, 5);
    float c0 = sim.GetCrates()[0].rect.x;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = c0 - PLAYER_W - 1.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = c0 - PLAYER_W - 1.0f;
    StepFrames(sim, 25, walkRight, walkRight);
    Expect(sim.GetCrates()[0].rect.x > c0 + 60.0f,
           "Both players pushing together move crate even faster");

    // 4. Test crate pit-respawn in Level 3: push crate onto bridge (x < 710), then step off blue button -> bridge turns off -> crate falls & respawns!
    sim.LoadLevel(2);
    StepFrames(sim, 5);
    float l3CrateSpawnX = sim.GetCrates()[0].spawn.x;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = l3CrateSpawnX + CRATE_SIZE + 1.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 620.0f - PLAYER_H;
    bool crateOverPit = false;
    bool sawRespawn = false;
    for (int f = 0; f < 260; ++f) {
        PlatformerCommand cmd;
        if (!crateOverPit) {
            cmd.moveX = -1.0f;
            if (sim.GetCrates()[0].rect.x < 700.0f) {
                crateOverPit = true;
            }
        } else if (sim.GetPlayer(PlayerId::Tupi).rect.x < 920.0f) {
            // Walk right off the blue button (780..860) so the bridge deactivates
            cmd.moveX = 1.0f;
        }
        sim.Update(1.0f / 60.0f, cmd, {});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == LabirinEventType::CrateRespawned) sawRespawn = true;
        }
        if (sawRespawn) break;
    }
    Expect(sawRespawn && std::fabs(sim.GetCrates()[0].rect.x - l3CrateSpawnX) < 1.0f,
           "Crate falling into pit automatically respawns at its starting spot");
}

void TestSpikeAndPitInstantRestart() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 4);

    // Move Tupi onto Level 1 spikes (x = 560..620, y = 604..620)
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = 576.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 574.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRestartCount() == 1 && sim.GetPlayer(PlayerId::Tupi).rect.x < 120.0f,
           "Touching spikes triggers instant level restart");

    // Test pit fall in Level 2 (pit at x = 440..680)
    sim.LoadLevel(1);
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = 520.0f;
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
    TestCratePushPullRespawnAndButtonGate();
    TestSpikeAndPitInstantRestart();
    TestKeyAndThreeLevelProgression();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
