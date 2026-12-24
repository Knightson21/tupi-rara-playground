#include "games/adventure/AdventureLogic.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace trp::adventure;

#define REQUIRE(cond)                                                                                   \
    do {                                                                                                \
        if (!(cond)) {                                                                                  \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " failed: " << #cond << "\n";      \
            std::exit(1);                                                                               \
        }                                                                                               \
    } while (false)

static void TestStage1SmashAndCoop2xBuild() {
    AdventureWorld world;
    world.LoadStage(StageId::JungleTemple);
    std::vector<AdventureEvent> events;

    REQUIRE(!world.GetBuilds()[0].unlocked);

    // Move Tupi near Crate 0 (-3.0, -1.6) and smash it!
    for (int f = 0; f < 90; ++f) {
        AdventureCommand p1{}, p2{};
        const auto& pl = world.GetPlayers()[0];
        p1.moveX = (-3.4f - pl.pos.x > 0.1f) ? 1.0f : ((-3.4f - pl.pos.x < -0.1f) ? -1.0f : 0.0f);
        p1.moveZ = (-1.6f - pl.pos.z > 0.1f) ? 1.0f : ((-1.6f - pl.pos.z < -0.1f) ? -1.0f : 0.0f);
        if (std::fabs(pl.pos.x - (-3.4f)) < 0.7f && std::fabs(pl.pos.z - (-1.6f)) < 0.7f) {
            p1.attackPressed = true;
        }
        world.Step(1.0f / 60.0f, p1, p2, events);
        if (world.GetBuilds()[0].unlocked) break;
    }
    REQUIRE(world.GetBuilds()[0].unlocked);

    // Compare 1-player vs 2-player simultaneous Hold-to-Build speed (must be 2x faster!)
    // Move both players right beside bridge build (-0.6, 0.0)
    for (int f = 0; f < 160; ++f) {
        AdventureCommand p1{}, p2{};
        for (int i = 0; i < 2; ++i) {
            auto& cmd = (i == 0) ? p1 : p2;
            const auto& pl = world.GetPlayers()[i];
            float dx = -1.1f - pl.pos.x;
            float dz = 0.0f - pl.pos.z;
            cmd.moveX = (dx > 0.1f) ? 1.0f : ((dx < -0.1f) ? -1.0f : 0.0f);
            cmd.moveZ = (dz > 0.1f) ? 1.0f : ((dz < -0.1f) ? -1.0f : 0.0f);
        }
        world.Step(1.0f / 60.0f, p1, p2, events);
    }

    // 10 frames solo build -> record delta
    float pBefore = world.GetBuilds()[0].progress;
    for (int f = 0; f < 10; ++f) {
        AdventureCommand p1{}, p2{};
        p1.buildHeld = true;
        world.Step(1.0f / 60.0f, p1, p2, events);
    }
    float soloDelta = world.GetBuilds()[0].progress - pBefore;

    // 10 frames co-op 2-player build -> should be ~2x soloDelta!
    float pMid = world.GetBuilds()[0].progress;
    for (int f = 0; f < 10; ++f) {
        AdventureCommand p1{}, p2{};
        p1.buildHeld = true;
        p2.buildHeld = true;
        world.Step(1.0f / 60.0f, p1, p2, events);
    }
    float coopDelta = world.GetBuilds()[0].progress - pMid;
    REQUIRE(soloDelta > 0.05f);
    REQUIRE(coopDelta > soloDelta * 1.85f);

    // Finish building the Wooden Bridge!
    for (int f = 0; f < 90; ++f) {
        AdventureCommand p1{}, p2{};
        p1.buildHeld = true;
        p2.buildHeld = true;
        world.Step(1.0f / 60.0f, p1, p2, events);
        if (world.GetBuilds()[0].completed) break;
    }
    REQUIRE(world.GetBuilds()[0].completed);
    REQUIRE(world.GetStudsTotal() >= 250);
    std::cout << "[PASS] TestStage1SmashAndCoop2xBuild\n";
}

static void TestStage2BoulderAndBarricade() {
    AdventureWorld world;
    world.LoadStage(StageId::BoulderTrap);
    std::vector<AdventureEvent> events;

    REQUIRE(world.GetBoulder().enabled);
    REQUIRE(!world.GetBoulder().active);

    // Walk Tupi onto Golden Idol (-3.0, 0.0) -> triggers Giant Rolling Boulder!
    for (int f = 0; f < 120; ++f) {
        AdventureCommand p1{}, p2{};
        const auto& pl = world.GetPlayers()[0];
        p1.moveX = (-3.0f - pl.pos.x > 0.1f) ? 1.0f : -1.0f;
        p1.moveZ = (0.0f - pl.pos.z > 0.1f) ? 1.0f : -1.0f;
        world.Step(1.0f / 60.0f, p1, p2, events);
        if (world.GetBoulder().active) break;
    }
    REQUIRE(world.GetBoulder().active);
    REQUIRE(world.GetBuilds()[0].unlocked);

    // Sprint both players to Barricade (14.2, 0.0) and build it before boulder arrives!
    for (int f = 0; f < 360; ++f) {
        AdventureCommand p1{}, p2{};
        for (int i = 0; i < 2; ++i) {
            auto& cmd = (i == 0) ? p1 : p2;
            const auto& pl = world.GetPlayers()[i];
            if (pl.pos.x < 13.8f) {
                cmd.moveX = 1.0f;
            } else {
                cmd.buildHeld = true;
            }
        }
        world.Step(1.0f / 60.0f, p1, p2, events);
        if (world.GetBoulder().destroyed) break;
    }
    REQUIRE(world.GetBuilds()[0].completed);
    REQUIRE(world.GetBoulder().destroyed);
    REQUIRE(world.IsExitOpen());
    std::cout << "[PASS] TestStage2BoulderAndBarricade\n";
}

static void TestStage5BossFightWhileBuildingAndGrandGate() {
    AdventureWorld world;
    world.LoadStage(StageId::BossAltar);
    std::vector<AdventureEvent> events;

    REQUIRE(world.GetBoss().enabled);
    REQUIRE(world.GetBoss().hp == 3);
    REQUIRE(world.GetBuilds()[0].unlocked); // Phase 1 Catapult ready to build!

    // Helper: walk both players to a BuildProject & build it, then rush and strike stunned Boss!
    auto buildAndStrikePhase = [&](int buildIdx, int expectedHpAfter) {
        const Vec3 bp = world.GetBuilds()[buildIdx].pos;
        for (int f = 0; f < 260; ++f) {
            AdventureCommand p1{}, p2{};
            for (int i = 0; i < 2; ++i) {
                auto& cmd = (i == 0) ? p1 : p2;
                const auto& pl = world.GetPlayers()[i];
                float dx = bp.x - pl.pos.x;
                float dz = bp.z - pl.pos.z;
                if (std::sqrt(dx * dx + dz * dz) > 1.4f) {
                    cmd.moveX = (dx > 0.1f) ? 1.0f : ((dx < -0.1f) ? -1.0f : 0.0f);
                    cmd.moveZ = (dz > 0.1f) ? 1.0f : ((dz < -0.1f) ? -1.0f : 0.0f);
                } else {
                    cmd.buildHeld = true;
                }
            }
            world.Step(1.0f / 60.0f, p1, p2, events);
            if (world.GetBuilds()[buildIdx].completed) break;
        }
        REQUIRE(world.GetBuilds()[buildIdx].completed);
        REQUIRE(world.GetBoss().state == BossState::Stunned);

        // Rush in and punch the stunned Golem!
        for (int f = 0; f < 220; ++f) {
            AdventureCommand p1{}, p2{};
            const auto& pl = world.GetPlayers()[0];
            float dx = world.GetBoss().pos.x - pl.pos.x;
            float dz = world.GetBoss().pos.z - pl.pos.z;
            float d = std::sqrt(dx * dx + dz * dz);
            if (d > 1.8f) {
                p1.moveX = dx / d;
                p1.moveZ = dz / d;
            } else {
                p1.attackPressed = (f % 4 == 0);
            }
            world.Step(1.0f / 60.0f, p1, p2, events);
            if (world.GetBoss().hp == expectedHpAfter) break;
        }
        REQUIRE(world.GetBoss().hp == expectedHpAfter);
    };

    buildAndStrikePhase(0, 2); // Phase 1: Catapult
    buildAndStrikePhase(1, 1); // Phase 2: Whip Crane
    buildAndStrikePhase(2, 0); // Phase 3: Sun Crystal Cannon!

    REQUIRE(world.GetBoss().state == BossState::Defeated);
    REQUIRE(world.GetBuilds()[3].unlocked); // Grand Playground Gate unlocked!

    // Build Grand Playground Gate together!
    const Vec3 gp = world.GetBuilds()[3].pos;
    for (int f = 0; f < 300; ++f) {
        AdventureCommand p1{}, p2{};
        for (int i = 0; i < 2; ++i) {
            auto& cmd = (i == 0) ? p1 : p2;
            const auto& pl = world.GetPlayers()[i];
            float dx = gp.x - pl.pos.x;
            float dz = gp.z - pl.pos.z;
            if (std::sqrt(dx * dx + dz * dz) > 1.8f) {
                cmd.moveX = (dx > 0.1f) ? 1.0f : ((dx < -0.1f) ? -1.0f : 0.0f);
                cmd.moveZ = (dz > 0.1f) ? 1.0f : ((dz < -0.1f) ? -1.0f : 0.0f);
            } else {
                cmd.buildHeld = true;
            }
        }
        world.Step(1.0f / 60.0f, p1, p2, events);
        if (world.IsStageCleared()) break;
    }
    REQUIRE(world.GetBuilds()[3].completed);
    REQUIRE(world.IsExitOpen());
    REQUIRE(world.IsStageCleared());
    std::cout << "[PASS] TestStage5BossFightWhileBuildingAndGrandGate\n";
}

int main() {
    TestStage1SmashAndCoop2xBuild();
    TestStage2BoulderAndBarricade();
    TestStage5BossFightWhileBuildingAndGrandGate();
    std::cout << "ALL LEGO INDIANA JONES ADVENTURE TESTS PASSED!\n";
    return 0;
}
