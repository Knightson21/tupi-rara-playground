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
            c1.action2Pressed = false;
            c2.action2Pressed = false;
        }
        sim.Update(dt, c1, c2);
    }
}

void TestHeadStackingAndCarry() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 5);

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

    float raraStartX = sim.GetPlayer(PlayerId::Rara).rect.x;
    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 15, walkRight, {});
    Expect(sim.GetPlayer(PlayerId::Rara).rect.x > raraStartX + 40.0f &&
           sim.GetPlayer(PlayerId::Rara).standingOnPartner,
           "Bottom player carries top player horizontally while head-stacked");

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

    float crateStartX = sim.GetCrates()[0].rect.x;
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = crateStartX - PLAYER_W - 1.0f;
    tupi.rect.y = 620.0f - PLAYER_H;

    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 65, walkRight, {});
    float cratePushedX = sim.GetCrates()[0].rect.x;
    Expect(cratePushedX > crateStartX + 120.0f,
           "Walking into crate pushes it smoothly without needing Action 2");
    Expect(sim.GetButtons()[0].pressed,
           "Crate resting on Blue Floor Button activates the button");

    StepFrames(sim, 25);
    Expect(sim.GetMechanisms()[0].active && sim.GetMechanisms()[0].openAmount > 0.9f,
           "Activated Blue Button opens Blue Gate");

    PlatformerCommand pullLeft;
    pullLeft.moveX = -1.0f;
    pullLeft.pushHeld = true;
    StepFrames(sim, 30, pullLeft, {});
    Expect(sim.GetCrates()[0].rect.x < cratePushedX - 40.0f,
           "Holding Action 2 while moving away pulls crate back (anti soft-lock)");

    sim.LoadLevel(0);
    StepFrames(sim, 5);
    float c0 = sim.GetCrates()[0].rect.x;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = c0 - PLAYER_W - 1.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = c0 - PLAYER_W - 1.0f;
    StepFrames(sim, 25, walkRight, walkRight);
    Expect(sim.GetCrates()[0].rect.x > c0 + 60.0f,
           "Both players pushing together move crate even faster");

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

void TestSpringPadBounce() {
    LabirinSimulation sim;
    sim.LoadLevel(3); // Level 4: Lompatan Jamur
    StepFrames(sim, 4);

    Expect(!sim.GetSprings().empty(), "Level 4 has Mushroom Spring Pads");
    const auto& sp = sim.GetSprings()[0];
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = sp.rect.x + 10.0f;
    tupi.rect.y = sp.rect.y - PLAYER_H - 2.0f;
    tupi.vel = {0.0f, 30.0f};

    bool sawBounce = false;
    float minBottom = 620.0f;
    for (int f = 0; f < 45; ++f) {
        sim.Update(1.0f / 60.0f, {}, {});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == LabirinEventType::SpringBounced) sawBounce = true;
        }
        float b = sim.GetPlayer(PlayerId::Tupi).rect.y + PLAYER_H;
        if (b < minBottom) minBottom = b;
    }
    Expect(sawBounce, "Stepping on Mushroom Spring Pad triggers SpringBounced event");
    Expect(minBottom < 395.0f, "Spring Pad launches player cleanly above 210px balcony (y = 410)");
}

void TestPermanentLeverSwitch() {
    LabirinSimulation sim;
    sim.LoadLevel(4); // Level 5: Tuas Rahasia
    StepFrames(sim, 4);

    Expect(sim.GetLevers().size() >= 2, "Level 5 has permanent Blue & Gold levers");
    const auto& lv = sim.GetLevers()[0];
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = lv.rect.x;
    tupi.rect.y = lv.rect.y + lv.rect.height - PLAYER_H;

    PlatformerCommand flipCmd;
    flipCmd.action2Pressed = true;
    bool sawFlip = false;
    sim.Update(1.0f / 60.0f, flipCmd, {});
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == LabirinEventType::LeverFlipped) sawFlip = true;
    }
    Expect(sawFlip && sim.GetLevers()[0].activated, "Pressing Action 2 near Lever flips it permanently");

    // Walk far away from lever -> channel 0 bridge stays permanently active!
    tupi.rect.x = 60.0f;
    tupi.rect.y = 620.0f - PLAYER_H;
    StepFrames(sim, 20);
    Expect(sim.GetMechanisms()[0].active, "Flipped Lever keeps Blue Bridge active permanently after leaving");
}

void TestMovingPlatformCarry() {
    LabirinSimulation sim;
    sim.LoadLevel(5); // Level 6: Lift Kerja Sama
    StepFrames(sim, 4);

    Expect(sim.GetMovingPlatforms().size() >= 2, "Level 6 has horizontal auto-lift & vertical button-lift");

    // 1. Auto horizontal lift carries Tupi cleanly across chasm
    const auto& hLift = sim.GetMovingPlatforms()[0];
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = hLift.rect.x + 24.0f;
    tupi.rect.y = hLift.rect.y - PLAYER_H;
    tupi.vel = {0.0f, 0.0f};
    float startX = tupi.rect.x;
    StepFrames(sim, 50);
    Expect(sim.GetPlayer(PlayerId::Tupi).rect.x > startX + 70.0f,
           "Auto horizontal lift carries standing player smoothly without slipping");

    // 2. Blue button activates vertical lift and lifts Rara upward!
    const auto& btn = sim.GetButtons()[0];
    const auto& vLift = sim.GetMovingPlatforms()[1];
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = btn.rect.x + 15.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 620.0f - PLAYER_H;
    auto& rara = sim.GetPlayerMutable(PlayerId::Rara);
    rara.rect.x = vLift.rect.x + 24.0f;
    rara.rect.y = vLift.rect.y - PLAYER_H;
    float raraStartY = rara.rect.y;
    StepFrames(sim, 70);
    Expect(sim.GetPlayer(PlayerId::Rara).rect.y < raraStartY - 120.0f,
           "Button-controlled vertical lift carries partner cleanly up toward upper balcony");
}

void TestTimedFloorButton() {
    LabirinSimulation sim;
    sim.LoadLevel(6); // Level 7: Kejar Waktu!
    StepFrames(sim, 4);

    const auto& btn = sim.GetButtons()[0];
    Expect(btn.timedDuration > 4.0f, "Level 7 uses Timed Floor Buttons (>4s duration)");

    // Step onto timed button briefly
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    tupi.rect.x = btn.rect.x + 16.0f;
    tupi.rect.y = 620.0f - PLAYER_H;
    StepFrames(sim, 3);
    Expect(sim.GetButtons()[0].pressed && sim.GetMechanisms()[0].active,
           "Stepping on Timed Button activates Blue Bridge");

    // Walk away off button -> bridge stays active while timer counts down!
    tupi.rect.x = 60.0f;
    StepFrames(sim, 60); // 1 second later
    Expect(sim.GetButtons()[0].timerRemaining > 3.5f && sim.GetMechanisms()[0].active,
           "Timed Button keeps Bridge active after stepping off while timer counts down");

    // Fast-forward past timedDuration -> bridge deactivates cleanly
    StepFrames(sim, 320);
    Expect(sim.GetButtons()[0].timerRemaining <= 0.01f && !sim.GetMechanisms()[0].active,
           "Timed Button deactivates Bridge cleanly when timer reaches zero");
}

void TestSpikeAndPitInstantRestart() {
    LabirinSimulation sim;
    sim.LoadLevel(0);
    StepFrames(sim, 4);

    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = 576.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 574.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRestartCount() == 1 && sim.GetPlayer(PlayerId::Tupi).rect.x < 120.0f,
           "Touching spikes triggers instant level restart");

    sim.LoadLevel(1);
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = 520.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.y = ROOM_BOTTOM + 10.0f;
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetRestartCount() == 2 && sim.GetPlayer(PlayerId::Rara).rect.x < 180.0f,
           "Falling into pit triggers instant level restart");
}

void TestPicoParkHeavyCrateAndTwoPlayerButton() {
    // 1. Level 9: Heavy "2P" Crate refuses solo push, rattles, and slides smoothly when pushed by BOTH!
    LabirinSimulation sim;
    sim.LoadLevel(8); // Level 9: Dorong Berdua!
    StepFrames(sim, 4);

    Expect(!sim.GetCrates().empty() && sim.GetCrates()[0].heavyTwoPlayer,
           "Level 9 spawns Heavy 2P Pico Park Crate");
    float startX = sim.GetCrates()[0].rect.x;

    // Tupi pushes alone -> crate rattles but does NOT move!
    auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
    auto& rara = sim.GetPlayerMutable(PlayerId::Rara);
    tupi.rect.x = startX - PLAYER_W - 1.0f;
    tupi.rect.y = 620.0f - PLAYER_H;
    rara.rect.x = 40.0f;
    rara.rect.y = 620.0f - PLAYER_H;

    PlatformerCommand walkRight;
    walkRight.moveX = 1.0f;
    StepFrames(sim, 20, walkRight, {});
    Expect(std::fabs(sim.GetCrates()[0].rect.x - startX) < 0.5f && sim.GetCrates()[0].nudgeShake > 0.01f,
           "Heavy 2P Crate refuses solo push and gives rattle feedback");

    // Rara joins behind Tupi (chain-push!) -> BOTH push right and slide the Heavy 2P Crate!
    rara.rect.x = tupi.rect.x - PLAYER_W - 2.0f;
    rara.rect.y = 620.0f - PLAYER_H;
    StepFrames(sim, 30, walkRight, walkRight);
    Expect(sim.GetCrates()[0].rect.x > startX + 70.0f,
           "Heavy 2P Crate slides smoothly when Tupi & Rara chain-push together");

    // 2. Level 10: 2P Sync Weight Button requires 2 bodies simultaneously!
    sim.LoadLevel(9); // Level 10: Timbangan Kembar
    StepFrames(sim, 4);

    const auto& btn = sim.GetButtons()[0];
    Expect(btn.requiredWeight == 2, "Level 10 uses 2P Sync Weight Button (requiredWeight == 2)");

    // Only Tupi stands on it -> currentWeight == 1, NOT active yet
    sim.GetPlayerMutable(PlayerId::Tupi).rect.x = btn.rect.x + 20.0f;
    sim.GetPlayerMutable(PlayerId::Tupi).rect.y = 620.0f - PLAYER_H;
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = 50.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.y = 620.0f - PLAYER_H;
    StepFrames(sim, 5);
    Expect(sim.GetButtons()[0].currentWeight == 1 && !sim.GetButtons()[0].pressed && !sim.GetMechanisms()[0].active,
           "2P Weight Button does NOT activate with only 1 player");

    // Rara steps onto it too -> currentWeight == 2 -> Blue Bridge activates!
    sim.GetPlayerMutable(PlayerId::Rara).rect.x = btn.rect.x + 62.0f;
    sim.GetPlayerMutable(PlayerId::Rara).rect.y = 620.0f - PLAYER_H;
    StepFrames(sim, 5);
    Expect(sim.GetButtons()[0].currentWeight == 2 && sim.GetButtons()[0].pressed && sim.GetMechanisms()[0].active,
           "2P Weight Button activates Blue Bridge when BOTH Tupi & Rara stand on it");
}

void TestSecretStarsAndAllFifteenLevelsProgression() {
    LabirinSimulation sim;
    sim.ResetAll();
    Expect(LEVEL_COUNT == 15, "Labirin contains 15 progressive Pico Park co-op stages");

    for (int lvl = 0; lvl < LEVEL_COUNT; ++lvl) {
        Expect(sim.GetCurrentLevelIndex() == lvl, "Loaded expected stage index " + std::to_string(lvl + 1));
        Expect(!sim.IsKeyCollected(), "Key starts uncollected in stage " + std::to_string(lvl + 1));
        Expect(sim.HasStar() && !sim.IsStarCollected(), "Secret Gold Star present in stage " + std::to_string(lvl + 1));

        // Collect Secret Gold Star
        Vector2 st = sim.GetStarPos();
        sim.GetPlayerMutable(PlayerId::Rara).rect.x = st.x - PLAYER_W * 0.5f;
        sim.GetPlayerMutable(PlayerId::Rara).rect.y = st.y - PLAYER_H * 0.5f;
        sim.Update(1.0f / 60.0f, {}, {});
        Expect(sim.IsStarCollected(), "Touching Secret Gold Star collects it in stage " + std::to_string(lvl + 1));

        // Collect Golden Key
        Vector2 k = sim.GetKeyPos();
        sim.GetPlayerMutable(PlayerId::Tupi).rect.x = k.x - PLAYER_W * 0.5f;
        sim.GetPlayerMutable(PlayerId::Tupi).rect.y = k.y - PLAYER_H * 0.5f;
        sim.Update(1.0f / 60.0f, {}, {});
        Expect(sim.IsKeyCollected(), "Touching Golden Key collects it in stage " + std::to_string(lvl + 1));

        // Only Tupi enters Exit Door -> waits for Rara
        Rectangle door = sim.GetExitDoor();
        sim.GetPlayerMutable(PlayerId::Tupi).rect.x = door.x + 12.0f;
        sim.GetPlayerMutable(PlayerId::Tupi).rect.y = door.y + door.height - PLAYER_H;
        sim.Update(1.0f / 60.0f, {}, {});
        Expect(sim.GetCurrentLevelIndex() == lvl && !sim.IsAllCleared(),
               "Single player at Exit Door waits for partner in stage " + std::to_string(lvl + 1));

        // Rara joins at Exit Door -> clears stage (or finishes all 15!)
        sim.GetPlayerMutable(PlayerId::Rara).rect.x = door.x + 18.0f;
        sim.GetPlayerMutable(PlayerId::Rara).rect.y = door.y + door.height - PLAYER_H;
        sim.Update(1.0f / 60.0f, {}, {});
    }

    Expect(sim.IsAllCleared(), "Clearing Stage 15 with both players triggers Labirin Victory");
}

void TestAllFifteenStagesSolvabilityAudit() {
    LabirinSimulation sim;

    // 1. Geometry Audit across ALL 15 stages: zero springs blocked overhead by solid ceilings!
    for (int lvl = 0; lvl < LEVEL_COUNT; ++lvl) {
        sim.LoadLevel(lvl);
        for (size_t si = 0; si < sim.GetSprings().size(); ++si) {
            const auto& sp = sim.GetSprings()[si];
            bool blockedOverhead = false;
            for (const auto& s : sim.GetSolids()) {
                // Skip top room ceiling (y <= ROOM_TOP + 20)
                if (s.y <= ROOM_TOP + 20.0f) continue;
                bool horizOverlap = (sp.rect.x < s.x + s.width) && (sp.rect.x + sp.rect.width > s.x);
                bool aboveSpring = (s.y + s.height <= sp.rect.y) && (sp.rect.y - (s.y + s.height) < 220.0f);
                if (horizOverlap && aboveSpring) {
                    blockedOverhead = true;
                }
            }
            for (const auto& mp : sim.GetMovingPlatforms()) {
                bool horizOverlap = (sp.rect.x < mp.rect.x + mp.rect.width) && (sp.rect.x + sp.rect.width > mp.rect.x);
                bool aboveSpring = (mp.rect.y + mp.rect.height <= sp.rect.y) && (sp.rect.y - (mp.rect.y + mp.rect.height) < 220.0f);
                if (horizOverlap && aboveSpring) {
                    blockedOverhead = true;
                }
            }
            Expect(!blockedOverhead,
                   "Stage " + std::to_string(lvl + 1) + " Spring #" + std::to_string(si + 1) +
                   " has 100% open sky overhead (no ceiling or lift head-bonk)");
        }

        // Also ensure no vertical lift shaft intersects a bridge or solid overhead!
        for (size_t mi = 0; mi < sim.GetMovingPlatforms().size(); ++mi) {
            const auto& mp = sim.GetMovingPlatforms()[mi];
            if (std::fabs(mp.endPos.y - mp.startPos.y) < 10.0f) continue;
            float topY = std::min(mp.startPos.y, mp.endPos.y);
            float botY = std::max(mp.startPos.y, mp.endPos.y);
            Rectangle shaft{mp.startPos.x + 2.0f, topY - PLAYER_H, mp.size.x - 4.0f, (botY - topY) + PLAYER_H};
            bool shaftBlocked = false;
            for (const auto& m : sim.GetMechanisms()) {
                if (m.kind == MechanismKind::Bridge) {
                    bool ov = (shaft.x < m.rect.x + m.rect.width) && (shaft.x + shaft.width > m.rect.x) &&
                              (shaft.y < m.rect.y + m.rect.height) && (shaft.y + shaft.height > m.rect.y);
                    if (ov) shaftBlocked = true;
                }
            }
            Expect(!shaftBlocked,
                   "Stage " + std::to_string(lvl + 1) + " Vertical Lift #" + std::to_string(mi + 1) +
                   " shaft is 100% unobstructed by bridges");
        }
    }

    // 2. Stage 8 & Stage 15: Flipping permanent Purple Lever makes Vertical Lift oscillate up AND return down!
    for (int lvl : {7, 14}) {
        sim.LoadLevel(lvl);
        StepFrames(sim, 3);
        const auto& lv = sim.GetLevers()[0];
        auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
        tupi.rect.x = lv.rect.x;
        tupi.rect.y = lv.rect.y + lv.rect.height - PLAYER_H;
        PlatformerCommand flip{};
        flip.action2Pressed = true;
        sim.Update(1.0f / 60.0f, flip, {});
        Expect(sim.GetLevers()[0].activated, "Stage " + std::to_string(lvl + 1) + " Purple Lever activates");

        float minY = 999.0f;
        float maxYAfterPeak = 0.0f;
        bool reachedTop = false;
        for (int f = 0; f < 300; ++f) {
            sim.Update(1.0f / 60.0f, {}, {});
            float ly = sim.GetMovingPlatforms()[0].rect.y;
            if (ly < minY) minY = ly;
            if (ly <= sim.GetMovingPlatforms()[0].endPos.y + 2.0f) reachedTop = true;
            if (reachedTop && ly > maxYAfterPeak) maxYAfterPeak = ly;
        }
        Expect(reachedTop && maxYAfterPeak > minY + 120.0f,
               "Stage " + std::to_string(lvl + 1) + " lever-controlled lift oscillates UP and returns DOWN (anti soft-lock)");
    }

    // 3. Stage 10: Spring bounces player cleanly above Canopy y=410 without hitting underside!
    sim.LoadLevel(9);
    StepFrames(sim, 3);
    {
        const auto& sp = sim.GetSprings()[0];
        auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
        tupi.rect.x = sp.rect.x + 12.0f;
        tupi.rect.y = sp.rect.y - PLAYER_H - 2.0f;
        tupi.vel = {0.0f, 30.0f};
        float minBottom = 620.0f;
        for (int f = 0; f < 45; ++f) {
            PlatformerCommand right{};
            right.moveX = (f > 18) ? 1.0f : 0.0f;
            sim.Update(1.0f / 60.0f, right, {});
            float b = sim.GetPlayer(PlayerId::Tupi).rect.y + PLAYER_H;
            if (b < minBottom) minBottom = b;
        }
        Expect(minBottom < 395.0f, "Stage 10 Spring launches cleanly above Key Canopy (y=410)");
    }

    // 4. Stage 11: Flipping Blue Lever activates Blue Lift from ground floor up to Tier 1 (y=480) + all 3 springs clear Tier 2!
    sim.LoadLevel(10);
    StepFrames(sim, 3);
    {
        Expect(sim.GetMovingPlatforms().size() == 2, "Stage 11 has Blue & Gold ground-to-Tier-1 elevator lifts");
        const auto& lv = sim.GetLevers()[0];
        auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
        auto& rara = sim.GetPlayerMutable(PlayerId::Rara);
        tupi.rect.x = lv.rect.x;
        tupi.rect.y = lv.rect.y + lv.rect.height - PLAYER_H;
        const auto& blueLift = sim.GetMovingPlatforms()[0];
        rara.rect.x = blueLift.rect.x + 20.0f;
        rara.rect.y = blueLift.rect.y - PLAYER_H;
        float raraStartY = rara.rect.y;
        PlatformerCommand flip{};
        flip.action2Pressed = true;
        sim.Update(1.0f / 60.0f, flip, {});
        StepFrames(sim, 75);
        Expect(sim.GetPlayer(PlayerId::Rara).rect.y < raraStartY - 100.0f,
               "Stage 11 Blue Lever lift carries ground partner smoothly up to Tier 1");

        // Verify center Spring #2 launches cleanly above Exit Cloud y=270!
        const auto& sp2 = sim.GetSprings()[1];
        tupi.rect.x = sp2.rect.x + 12.0f;
        tupi.rect.y = sp2.rect.y - PLAYER_H - 2.0f;
        tupi.vel = {0.0f, 30.0f};
        float minBottom = 620.0f;
        for (int f = 0; f < 45; ++f) {
            sim.Update(1.0f / 60.0f, {}, {});
            float b = sim.GetPlayer(PlayerId::Tupi).rect.y + PLAYER_H;
            if (b < minBottom) minBottom = b;
        }
        Expect(minBottom < 260.0f, "Stage 11 Center Spring launches cleanly above Exit Cloud (y=270)");
    }

    // 5. Stage 14: Flush auto-lift ferries Left Crate smoothly across chasm + Heavy 2P Crate reaches Gold Button unobstructed!
    sim.LoadLevel(13);
    StepFrames(sim, 3);
    {
        const auto& hLift = sim.GetMovingPlatforms()[0];
        Expect(std::fabs(hLift.startPos.y - 620.0f) < 0.5f,
               "Stage 14 Horizontal Auto-Lift is flush with floor (y=620) for smooth crate pushing");

        // Push left crate right onto the docked auto-lift
        auto& tupi = sim.GetPlayerMutable(PlayerId::Tupi);
        tupi.rect.x = sim.GetCrates()[0].rect.x - PLAYER_W - 1.0f;
        tupi.rect.y = 620.0f - PLAYER_H;
        PlatformerCommand right{};
        right.moveX = 1.0f;
        // Wait for lift to dock back at left or push right onto it right away
        bool crateBoardedLift = false;
        for (int f = 0; f < 220; ++f) {
            sim.Update(1.0f / 60.0f, right, {});
            if (sim.GetCrates()[0].rect.x > 380.0f && sim.GetCrates()[0].rect.y < 600.0f) {
                crateBoardedLift = true;
                break;
            }
        }
        Expect(crateBoardedLift, "Stage 14 Left Crate slides smoothly onto flush Horizontal Auto-Lift");

        // Verify Heavy 2P Crate on right floor pushes unobstructed all the way to Gold Button!
        sim.LoadLevel(13);
        StepFrames(sim, 3);
        const auto& heavy = sim.GetCrates()[1];
        auto& p1 = sim.GetPlayerMutable(PlayerId::Tupi);
        auto& p2 = sim.GetPlayerMutable(PlayerId::Rara);
        p1.rect.x = heavy.rect.x - PLAYER_W - 1.0f;
        p1.rect.y = 620.0f - PLAYER_H;
        p2.rect.x = p1.rect.x - PLAYER_W - 2.0f;
        p2.rect.y = 620.0f - PLAYER_H;
        StepFrames(sim, 90, right, right);
        Expect(sim.GetButtons()[1].pressed && sim.GetMechanisms()[0].active,
               "Stage 14 Heavy 2P Crate glides unobstructed onto Gold Button and opens Exit Gate");
    }
}

} // namespace

int main() {
    TestHeadStackingAndCarry();
    TestCratePushPullRespawnAndButtonGate();
    TestSpringPadBounce();
    TestPermanentLeverSwitch();
    TestMovingPlatformCarry();
    TestTimedFloorButton();
    TestSpikeAndPitInstantRestart();
    TestPicoParkHeavyCrateAndTwoPlayerButton();
    TestSecretStarsAndAllFifteenLevelsProgression();
    TestAllFifteenStagesSolvabilityAudit();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
