#include "games/zombie/ZombieLogic.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace trp;
using namespace trp::zombie;

namespace {

int gFailures = 0;

void Check(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "[FAIL] %s\n", msg);
        ++gFailures;
    } else {
        std::printf("[PASS] %s\n", msg);
    }
}

void TestSunCollectionAndMagnet() {
    ZombieSimulation sim(101);
    sim.SetAutoSpawnEnabled(false);

    int initialSun = sim.GetSun();
    Check(initialSun == STARTING_SUN, "Starts with STARTING_SUN (150)");

    // Spawn a sun right next to Tupi so hero magnet picks it up
    Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
    sim.SpawnSunDirect({tupiPos.x + 28.0f, tupiPos.y}, tupiPos.y, SUN_ORB_VALUE, false);
    for (int i = 0; i < 15; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(sim.GetSun() == initialSun + SUN_ORB_VALUE, "Hero magnet picks up nearby Sun orb (+25)");

    // Spawn a distant sun and collect it via click helper
    Vector2 farPt{900.0f, 500.0f};
    sim.SpawnSunDirect(farPt, farPt.y, SUN_ORB_VALUE, false);
    bool picked = sim.CollectSunAtPoint({farPt.x + 10.0f, farPt.y - 6.0f}, 36.0f);
    Check(picked, "CollectSunAtPoint collects orb within click radius");
    Check(sim.GetSun() == initialSun + SUN_ORB_VALUE * 2, "Sun bank increments after click collect");
}

void TestSunflowerAndPeashooterKill() {
    ZombieSimulation sim(202);
    sim.SetAutoSpawnEnabled(false);
    sim.SetSun(500);

    bool plantedSun = sim.TryPlantAt(PlayerId::Tupi, PlantType::Sunflower, 0, 0);
    bool plantedPea = sim.TryPlantAt(PlayerId::Rara, PlantType::Peashooter, 0, 1);
    Check(plantedSun && plantedPea, "Tupi & Rara can plant Sunflower and Peashooter");
    Check(sim.GetSun() == 500 - 50 - 100, "Planting deducts exact Sun costs");

    // Incompatible non-fusion plant on an occupied tile is rejected (Peashooter+Peashooter fuses into Repeater!)
    bool dup = sim.TryPlantAt(PlayerId::Rara, PlantType::SnowPea, 0, 0);
    Check(!dup, "Cannot plant incompatible seed on occupied Sunflower tile");

    // Move heroes away so they don't interfere
    sim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    sim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);

    // Spawn Basic zombie in row 0
    sim.SpawnZombieDirect(ZombieType::Basic, 0, LAWN_LEFT + 6.5f * CELL_W);
    Check(sim.GetZombies().size() == 1, "Spawned Basic zombie in row 0");

    bool sawSunOrb = false;
    for (int i = 0; i < 60 * 14; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        if (!sim.GetSunOrbs().empty()) sawSunOrb = true;
    }
    Check(sawSunOrb, "Sunflower produces a Sun orb over time");
    Check(sim.GetZombies().empty(), "Peashooter peas kill Basic zombie in same lane");
    Check(sim.GetTotalZombiesKilled() >= 1, "Total zombies killed increments");
}

void TestSnowPeaChillAndRepeater() {
    ZombieSimulation sim(303);
    sim.SetAutoSpawnEnabled(false);
    sim.SetSun(800);

    sim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    sim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);

    // Authentic PvZ Fusion: Peashooter + IceShroom -> SnowPea!
    Check(sim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 0), "Base Peashooter planted at (1,0)");
    Check(sim.TryPlantAt(PlayerId::Rara, PlantType::IceShroom, 1, 0), "Fused IceShroom -> SnowPea at (1,0)");
    Check(sim.GetPlantAt(1, 0) != nullptr && sim.GetPlantAt(1, 0)->type == PlantType::SnowPea,
          "Tile (1,0) transformed into SnowPea via Peashooter + IceShroom");
    sim.SpawnZombieDirect(ZombieType::Buckethead, 1, LAWN_LEFT + 3.0f * CELL_W);

    bool chilled = false;
    for (int i = 0; i < 60 * 3; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        if (!sim.GetZombies().empty() && sim.GetZombies()[0].chillTimer > 0.1f) {
            chilled = true;
            break;
        }
    }
    Check(chilled, "SnowPea applies chill debuff to zombie");

    // Authentic PvZ Fusion: Peashooter + Peashooter -> Repeater (fires 2 peas per volley!)
    sim.GetHeroMutable(PlayerId::Tupi).seedCooldowns.fill(0.0f);
    sim.GetHeroMutable(PlayerId::Rara).seedCooldowns.fill(0.0f);
    Check(sim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 2, 0), "Base Peashooter planted at (2,0)");
    Check(sim.TryPlantAt(PlayerId::Rara, PlantType::Peashooter, 2, 0), "Stacked Peashooter -> Repeater at (2,0)");
    Check(sim.GetPlantAt(2, 0) != nullptr && sim.GetPlantAt(2, 0)->type == PlantType::Repeater,
          "Tile (2,0) transformed into Repeater via Peashooter + Peashooter");
    sim.SpawnZombieDirect(ZombieType::Buckethead, 2, LAWN_LEFT + 7.0f * CELL_W);
    int repeaterShots = 0;
    for (int i = 0; i < 60 * 2; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::PeaFired &&
                std::fabs(ev.pos.y - ZombieSimulation::GetCellCenter(2, 0).y) < 25.0f) {
                ++repeaterShots;
            }
        }
    }
    Check(repeaterShots >= 2, "Repeater fires at least 2 peas in its burst volley");
}

void TestWallNutRepairAndCherryBomb() {
    ZombieSimulation sim(404);
    sim.SetAutoSpawnEnabled(false);
    sim.SetSun(600);

    sim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    sim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);

    Check(sim.TryPlantAt(PlayerId::Tupi, PlantType::WallNut, 2, 3), "WallNut planted");
    Vector2 wnPos = ZombieSimulation::GetCellCenter(2, 3);
    sim.SpawnZombieDirect(ZombieType::Basic, 2, wnPos.x + 28.0f);

    // Let zombie chew Wall-Nut for 3.5 seconds (drops below 85% First-Aid repair threshold)
    for (int i = 0; i < 210; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(!sim.GetPlants().empty() && sim.GetPlants()[0].hp < sim.GetPlants()[0].maxHp,
          "Zombie damages WallNut while chewing");

    // Wall-Nut First Aid repair when re-planting WallNut on damaged WallNut
    sim.GetHeroMutable(PlayerId::Tupi).seedCooldowns[static_cast<int>(PlantType::WallNut)] = 0.0f;
    bool repaired = sim.TryPlantAt(PlayerId::Tupi, PlantType::WallNut, 2, 3);
    Check(repaired && sim.GetPlants()[0].hp >= sim.GetPlants()[0].maxHp - 0.1f,
          "Re-planting WallNut on damaged WallNut repairs it to full HP");

    // CherryBomb 3x3 blast kills zombies across rows 1, 2, 3!
    sim.SpawnZombieDirect(ZombieType::Conehead, 1, ZombieSimulation::GetCellCenter(1, 5).x);
    sim.SpawnZombieDirect(ZombieType::Conehead, 2, ZombieSimulation::GetCellCenter(2, 6).x);
    sim.SpawnZombieDirect(ZombieType::Basic, 3, ZombieSimulation::GetCellCenter(3, 5).x);
    Check(sim.TryPlantAt(PlayerId::Rara, PlantType::CherryBomb, 2, 5), "CherryBomb planted");

    bool exploded = false;
    for (int i = 0; i < 90; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::CherryExploded) exploded = true;
        }
    }
    Check(exploded, "CherryBomb detonates after short fuse");
    Check(sim.GetZombies().size() == 1, "CherryBomb 3x3 blast eliminates all 3 surrounding zombies (leaving distant row-2 chewer)");
}

void TestActiveHeroDirectCombat() {
    ZombieSimulation sim(505);
    sim.SetAutoSpawnEnabled(false);

    // Tupi stands right in front of a Basic zombie and uses Shovel Smash
    Vector2 tPos = ZombieSimulation::GetCellCenter(1, 3);
    sim.GetHeroMutable(PlayerId::Tupi).pos = tPos;
    sim.GetHeroMutable(PlayerId::Tupi).facing = {1.0f, 0.0f};
    sim.SpawnZombieDirect(ZombieType::Basic, 1, tPos.x + 48.0f);
    float zBeforeX = sim.GetZombies()[0].x;
    float zBeforeHp = sim.GetZombies()[0].hp;

    GardenerCommand p1Cmd{};
    p1Cmd.attackPressed = true;
    sim.Update(1.0f / 60.0f, p1Cmd, GardenerCommand{});
    for (int i = 0; i < 12; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(!sim.GetZombies().empty() && sim.GetZombies()[0].hp < zBeforeHp,
          "Tupi Garden Shovel Smash damages zombie directly");
    Check(!sim.GetZombies().empty() && sim.GetZombies()[0].x > zBeforeX,
          "Tupi Shovel Smash knocks zombie backward");

    // Rara stands in row 3 and throws Carrot Swipe / shot which chills & damages
    Vector2 rPos = ZombieSimulation::GetCellCenter(3, 3);
    sim.GetHeroMutable(PlayerId::Rara).pos = rPos;
    sim.GetHeroMutable(PlayerId::Rara).facing = {1.0f, 0.0f};
    sim.SpawnZombieDirect(ZombieType::Conehead, 3, rPos.x + 56.0f);
    float rBeforeHp = sim.GetZombies().back().hp;

    GardenerCommand p2Cmd{};
    p2Cmd.attackPressed = true;
    sim.Update(1.0f / 60.0f, GardenerCommand{}, p2Cmd);
    for (int i = 0; i < 15; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(sim.GetZombies().back().hp < rBeforeHp && sim.GetZombies().back().chillTimer > 0.0f,
          "Rara Carrot Swipe & Shot damages and chills zombie directly");
}

void TestLawnMowerAndDefeatAndVictory() {
    ZombieSimulation sim(606);
    sim.SetAutoSpawnEnabled(false);

    sim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    sim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);

    // First porch breach in row 0 triggers Lawn Mower and wipes all zombies in row 0!
    sim.SpawnZombieDirect(ZombieType::Basic, 0, LAWN_LEFT - 12.0f);
    sim.SpawnZombieDirect(ZombieType::Buckethead, 0, LAWN_LEFT + 300.0f);

    bool mowerTriggered = false;
    for (int i = 0; i < 180; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::MowerTriggered) mowerTriggered = true;
        }
    }
    Check(mowerTriggered, "First porch breach triggers Row 0 Lawn Mower");
    Check(sim.GetZombies().empty(), "Lawn Mower clears every zombie along Row 0");
    Check(sim.GetMowers()[0].state == MowerState::Spent, "Row 0 Lawn Mower becomes Spent after sweep");
    Check(sim.GetPhase() == MatchPhase::Playing, "Match continues after first mower save");

    // Second breach on the spent Row 0 triggers Defeat!
    sim.SpawnZombieDirect(ZombieType::Basic, 0, LAWN_LEFT - 26.0f);
    sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    Check(sim.GetPhase() == MatchPhase::Defeat, "Second porch breach on spent row triggers Defeat");

    // Victory check when final wave is spawned and all zombies are cleared
    ZombieSimulation winSim(707);
    winSim.SetAutoSpawnEnabled(false);
    winSim.ForceFinalWaveClearedCheck();
    winSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    Check(winSim.GetPhase() == MatchPhase::Victory, "Clearing final wave with 0 zombies triggers Victory");

    // Seamless ContinueToEndless from Classic Victory keeps garden & starts Endless Flag 3 (+100 Sun!)
    int sunBeforeCont = winSim.GetSun();
    winSim.ContinueToEndless();
    Check(winSim.IsEndless() && winSim.GetPhase() == MatchPhase::Playing &&
          winSim.GetEndlessFlag() == 3 && winSim.GetFlagsSurvived() == 2 &&
          winSim.GetSun() == sunBeforeCont + 100,
          "ContinueToEndless transitions Classic Victory into Endless Flag 3 with +100 Sun");
}

void TestSurvivalEndlessMode() {
    ZombieSimulation sim(808, GameMode::Endless);
    Check(sim.IsEndless() && sim.GetSun() == 200 && sim.GetEndlessFlag() == 1,
          "Endless mode starts with 200 Sun at Flag 1");

    // Trigger Endless Flag 1 Huge Wave
    sim.AdvanceEndlessToHugeWave();
    bool sawHugeWave1 = false;
    sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == ZombieEventType::HugeWaveStarted && ev.value == 1) sawHugeWave1 = true;
    }
    Check(sawHugeWave1 && !sim.GetZombies().empty(),
          "Endless Flag 1 Huge Wave spawns zombies and emits HugeWaveStarted(1)");

    // Clear all zombies in Flag 1 using Lawn Mowers / CherryBombs -> simulate clear via mower breach?
    // Even cleaner: plant CherryBombs or trigger Mowers on rows, or let's verify Mower repair on Flag 2!
    // Trigger Row 0 mower to become Spent first:
    sim.SetSun(900);
    sim.SpawnZombieDirect(ZombieType::Basic, 0, LAWN_LEFT - 12.0f);
    for (int i = 0; i < 160; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(sim.GetMowers()[0].state == MowerState::Spent, "Row 0 Lawn Mower spent during Endless Flag 1");

    // Wipe remaining Flag 1 zombies with CherryBombs across the lawn
    for (int r = 0; r < ROWS; ++r) {
        for (int c = 6; c <= 8; ++c) {
            sim.SetSun(900);
            sim.GetHeroMutable(PlayerId::Tupi).seedCooldowns[static_cast<int>(PlantType::CherryBomb)] = 0.0f;
            sim.TryPlantAt(PlayerId::Tupi, PlantType::CherryBomb, r, c);
        }
    }
    int sunBeforeClear = sim.GetSun();
    bool sawFlag1Cleared = false;
    for (int i = 0; i < 180; ++i) {
        sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : sim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::EndlessFlagCleared && ev.value == 1) sawFlag1Cleared = true;
        }
        if (sawFlag1Cleared) break;
    }
    Check(sawFlag1Cleared && sim.GetFlagsSurvived() == 1 && sim.GetEndlessFlag() == 2 &&
          sim.GetPhase() == MatchPhase::Playing && sim.IsInEndlessBreather() &&
          sim.GetSun() >= sunBeforeClear + 100,
          "Clearing Endless Flag 1 grants +100 Sun, enters breather, advances to Flag 2 (never ends on Victory!)");

    // Fast-forward to Flag 2 Huge Wave and clear it -> verifies Spent Mower auto-repair every 2 flags!
    sim.AdvanceEndlessToHugeWave();
    sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    Check(!sim.GetZombies().empty(), "Endless Flag 2 Huge Wave spawns escalating zombies");
    // Drop CherryBombs to clear Flag 2 zombies
    for (int step = 0; step < 3; ++step) {
        for (int r = 0; r < ROWS; ++r) {
            sim.SetSun(900);
            sim.GetHeroMutable(PlayerId::Rara).seedCooldowns[static_cast<int>(PlantType::CherryBomb)] = 0.0f;
            sim.TryPlantAt(PlayerId::Rara, PlantType::CherryBomb, r, 8);
        }
        for (int i = 0; i < 70; ++i) {
            sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        }
    }
    Check(sim.GetFlagsSurvived() >= 2 && sim.GetEndlessFlag() >= 3,
          "Clearing Endless Flag 2 increments flagsSurvived to 2 and advances to Flag 3");
    Check(sim.GetMowers()[0].state == MowerState::Ready,
          "Clearing every 2nd Endless Flag automatically repairs Spent Lawn Mowers back to Ready!");
}

void TestAdventure50AndSurvival11AndNewEntities() {
    // 1. Verify all 50 Adventure Levels (1-1 .. 5-10) across 5 classic PvZ Biomes!
    Check(ADVENTURE_LEVEL_COUNT == 50, "Adventure has exactly 50 levels (1-1 .. 5-10)");
    Check(GetAdventureLevelSpec(1).biome == LawnBiome::Day && GetAdventureLevelSpec(1).hasSkySun,
          "Level 1-1 is Day biome with Sky Sun");
    Check(GetAdventureLevelSpec(11).biome == LawnBiome::Night && !GetAdventureLevelSpec(11).hasSkySun &&
          GetAdventureLevelSpec(11).hasGraves,
          "Level 2-1 is Night biome without Sky Sun and with Graves");
    Check(GetAdventureLevelSpec(21).biome == LawnBiome::Pool && GetAdventureLevelSpec(21).hasPoolLane,
          "Level 3-1 is Pool biome with middle Pool lane");
    Check(GetAdventureLevelSpec(31).biome == LawnBiome::Fog && GetAdventureLevelSpec(31).hasFog &&
          GetAdventureLevelSpec(31).hasPoolLane,
          "Level 4-1 is Fog biome with Pool and Fog");
    Check(GetAdventureLevelSpec(50).biome == LawnBiome::Roof && GetAdventureLevelSpec(50).isBossLevel,
          "Level 5-10 is Roof biome Dr. Zomboss Boss level");

    // 2. Verify all 11 Classic PvZ Survival Modes (5 Normal + 5 Hard + 1 Pool Endless)
    Check(SURVIVAL_MODE_COUNT == 11, "Survival has exactly 11 classic PvZ modes");
    for (int i = 0; i < 5; ++i) {
        const auto& sp = GetSurvivalModeSpec(i);
        Check(sp.targetFlags == 5 && !sp.isHard && !sp.isEndless, "Normal Survival modes 0..4 have 5 flags");
    }
    for (int i = 5; i < 10; ++i) {
        const auto& sp = GetSurvivalModeSpec(i);
        Check(sp.targetFlags == 10 && sp.isHard && !sp.isEndless, "Hard Survival modes 5..9 have 10 flags");
    }
    const auto& endlessSp = GetSurvivalModeSpec(10);
    Check(endlessSp.isEndless && endlessSp.targetFlags == 0 && endlessSp.biome == LawnBiome::Pool,
          "Survival #11 (index 10) is Pool Endless with infinite flags");

    // 3. Left-half Pool (cols 0..4) Lily Pad extra cost (+25 Sun) vs right-half grass (cols 5..8)
    ZombieSimulation poolSim;
    poolSim.StartAdventureLevel(21, 901);
    poolSim.SetAutoSpawnEnabled(false);
    poolSim.SetSun(500);
    Check(poolSim.GetEffectivePlantCost(PlantType::Peashooter, POOL_ROW, 2) == 125,
          "Left-half pool lane (col 2) adds +25 Sun automatic Lily Pad cost");
    Check(poolSim.GetEffectivePlantCost(PlantType::Peashooter, POOL_ROW, 6) == 100,
          "Right-half grass on Row 2 (col 6) has standard 100 Sun cost (no Lily Pad)");
    Check(poolSim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, POOL_ROW, 2),
          "Planting on left-half Pool row succeeds with Lily Pad");
    Check(poolSim.GetSun() == 500 - 125 && poolSim.GetPlants()[0].onLilyPad,
          "Pool plant on col 2 deducts 125 Sun and flags onLilyPad = true");
    Check(poolSim.TryPlantAt(PlayerId::Rara, PlantType::WallNut, POOL_ROW, 6),
          "Planting on right-half grass of Row 2 succeeds without Lily Pad");
    Check(!poolSim.GetPlants().back().onLilyPad,
          "Plant on col 6 of Row 2 sits on grass (onLilyPad = false)");
    Check(poolSim.IsPointInPool(ZombieSimulation::GetCellCenter(POOL_ROW, 2)) &&
              !poolSim.IsPointInPool(ZombieSimulation::GetCellCenter(POOL_ROW, 6)),
          "IsPointInPool detects left-half water and excludes right-half grass");
    poolSim.SpawnZombieDirect(ZombieType::Basic, POOL_ROW, ZombieSimulation::GetCellCenter(POOL_ROW, 6).x);
    Check(!poolSim.GetZombies().back().inPool, "Zombie spawned on right-half grass (col 6) starts out of pool");
    poolSim.SpawnZombieDirect(ZombieType::Basic, POOL_ROW, ZombieSimulation::GetCellCenter(POOL_ROW, 3).x);
    Check(poolSim.GetZombies().back().inPool, "Zombie inside left-half pool (col 3) wears ducky floatie");

    // 4. Potato Mine arms after 5s and detonates on stepping zombie (SPUDOW!)
    ZombieSimulation mineSim;
    mineSim.StartAdventureLevel(13, 902);
    mineSim.SetAutoSpawnEnabled(false);
    mineSim.SetSun(400);
    mineSim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    mineSim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);
    Check(mineSim.TryPlantAt(PlayerId::Tupi, PlantType::PotatoMine, 0, 2), "Potato Mine planted for 25 Sun");
    Check(!mineSim.GetPlants()[0].armed, "Potato Mine starts unarmed");
    for (int i = 0; i < 60 * 6; ++i) {
        mineSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(!mineSim.GetPlants().empty() && mineSim.GetPlants()[0].armed, "Potato Mine arms after 5 seconds");
    mineSim.SpawnZombieDirect(ZombieType::Buckethead, 0, ZombieSimulation::GetCellCenter(0, 2).x + 12.0f);
    bool potatoBoom = false;
    for (int i = 0; i < 10; ++i) {
        mineSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : mineSim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::PotatoExploded) potatoBoom = true;
        }
    }
    Check(potatoBoom, "Armed Potato Mine explodes when zombie steps on it");

    // 5. Jalapeno clears entire row & melts Fog!
    ZombieSimulation fogSim;
    fogSim.StartAdventureLevel(34, 903);
    fogSim.SetAutoSpawnEnabled(false);
    fogSim.SetSun(500);
    fogSim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    fogSim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);
    fogSim.SpawnZombieDirect(ZombieType::Newspaper, 1, LAWN_LEFT + 7.5f * CELL_W);
    fogSim.SpawnZombieDirect(ZombieType::Conehead, 1, LAWN_LEFT + 3.0f * CELL_W);
    Check(fogSim.TryPlantAt(PlayerId::Rara, PlantType::Jalapeno, 1, 1), "Jalapeno planted in Fog biome");
    bool burned = false;
    for (int i = 0; i < 60; ++i) {
        fogSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : fogSim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::JalapenoBurned) burned = true;
        }
    }
    Check(burned && fogSim.GetZombies().empty() && fogSim.GetFogClearTimer() > 5.0f,
          "Jalapeno wipes all zombies in row and clears Fog temporarily");

    // 6. Survival Normal (5 Flags) wins cleanly after 5th flag!
    ZombieSimulation survSim;
    survSim.StartSurvivalMode(0, 904);
    Check(survSim.GetMode() == GameMode::SurvivalFixed && survSim.GetTotalFlags() == 5,
          "Survival: Siang starts in SurvivalFixed mode with 5 target flags");
}

void TestFullHeightNightPoolAndFusionAndShovel() {
    // 1. 4-column full-height Pool (cols 0..3 across ALL 5 rows) & Nighttime atmosphere for Pool + Boss 5-10
    ZombieSimulation poolSim;
    poolSim.StartAdventureLevel(21, 951);
    Check(poolSim.IsNightAtmosphere(), "Pool stage (3-1) uses classic PvZ nighttime atmosphere");
    for (int r = 0; r < ROWS; ++r) {
        Check(poolSim.IsPoolTile(r, 0) && poolSim.IsPoolTile(r, 3),
              "Pool columns 0..3 are water on every row 0..4");
        Check(!poolSim.IsPoolTile(r, 4) && !poolSim.IsPoolTile(r, 8),
              "Columns 4..8 are grass on every row 0..4");
    }
    Check(poolSim.IsPointInPool(ZombieSimulation::GetCellCenter(0, 1)) &&
              poolSim.IsPointInPool(ZombieSimulation::GetCellCenter(4, 3)) &&
              !poolSim.IsPointInPool(ZombieSimulation::GetCellCenter(0, 4)),
          "IsPointInPool covers full-height cols 0..3 and excludes cols 4..8");

    ZombieSimulation daySim, roofNormalSim, bossRoofSim;
    daySim.StartAdventureLevel(1, 952);
    roofNormalSim.StartAdventureLevel(41, 953);
    bossRoofSim.StartAdventureLevel(50, 954);
    Check(!daySim.IsNightAtmosphere() && !roofNormalSim.IsNightAtmosphere(),
          "Day (1-1) and normal Roof (5-1) are daytime");
    Check(bossRoofSim.IsNightAtmosphere() && bossRoofSim.IsBossLevel(),
          "Dr. Zomboss Roof Boss (5-10) uses classic PvZ stormy nighttime atmosphere");

    // 2. PvZ Fusion recipes (symmetric lookup + direct Seed-on-Plant Fusion)
    PlantType fusedOut = PlantType::Peashooter;
    Check(TryGetFusionResult(PlantType::Sunflower, PlantType::Sunflower, fusedOut) &&
              fusedOut == PlantType::TwinSunflower,
          "Sunflower + Sunflower fuses into TwinSunflower");
    Check(TryGetFusionResult(PlantType::Jalapeno, PlantType::Peashooter, fusedOut) &&
              fusedOut == PlantType::FlamePeashooter,
          "Jalapeno + Peashooter (symmetric) fuses into FlamePeashooter");
    Check(TryGetFusionResult(PlantType::Repeater, PlantType::Repeater, fusedOut) &&
              fusedOut == PlantType::GatlingPea,
          "Repeater + Repeater fuses into GatlingPea");

    ZombieSimulation fSim;
    fSim.StartAdventureLevel(1, 955);
    fSim.SetAutoSpawnEnabled(false);
    fSim.SetSun(1000);
    Check(fSim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 1, 5), "Plant base Peashooter at (1,5)");
    Check(fSim.CanFuseAt(PlantType::Jalapeno, 1, 5, &fusedOut) && fusedOut == PlantType::FlamePeashooter,
          "CanFuseAt detects FlamePeashooter fusion on (1,5)");
    Check(fSim.TryPlantAt(PlayerId::Rara, PlantType::Jalapeno, 1, 5), "Direct seed-on-plant Fusion succeeds");
    const PlantEntity* flame = fSim.GetPlantAt(1, 5);
    Check(flame != nullptr && flame->type == PlantType::FlamePeashooter,
          "Tile (1,5) transformed into FlamePeashooter");

    // 3. Pick-up Plant & Carry onto another plant for FREE Fusion!
    Check(fSim.TryPlantAt(PlayerId::Tupi, PlantType::WallNut, 2, 5), "Plant WallNut at (2,5)");
    Check(fSim.TryPlantAt(PlayerId::Rara, PlantType::SnowPea, 2, 6), "Plant SnowPea at (2,6)");
    int sunBeforePickup = fSim.GetSun();
    Check(fSim.TryPickupOrDropPlant(PlayerId::Tupi, 2, 6), "Tupi lifts SnowPea from (2,6)");
    Check(fSim.GetHero(PlayerId::Tupi).carryingPlant &&
              fSim.GetHero(PlayerId::Tupi).carriedType == PlantType::SnowPea &&
              fSim.GetPlantAt(2, 6) == nullptr,
          "SnowPea is lifted off the lawn into Tupi's hands");
    Check(fSim.TryPickupOrDropPlant(PlayerId::Tupi, 2, 5), "Tupi drops SnowPea onto WallNut at (2,5) to fuse!");
    const PlantEntity* frostNut = fSim.GetPlantAt(2, 5);
    Check(!fSim.GetHero(PlayerId::Tupi).carryingPlant &&
              frostNut != nullptr && frostNut->type == PlantType::FrostNut &&
              fSim.GetSun() == sunBeforePickup,
          "Carried fusion produces FrostNut at (2,5) for FREE (0 Sun spent)");

    // 4. Shovel dig-up removes plant cleanly & refunds +25 Sun!
    int sunBeforeShovel = fSim.GetSun();
    Check(fSim.TryShovelPlantAt(PlayerId::Rara, 2, 5), "Shovel digs up FrostNut at (2,5)");
    Check(fSim.GetPlantAt(2, 5) == nullptr && fSim.GetSun() == sunBeforeShovel + SHOVEL_REFUND_SUN,
          "Shovel removes plant and refunds +25 Sun");
    Check(!fSim.TryShovelPlantAt(PlayerId::Rara, 2, 5), "Shovel on empty tile returns false");

    // 5. Authentic PvZ: Fusion Wiki Chains (Pea+Pea->Repeater, Cherry-bomber Super Fusion,
    //    Potato-shooter +50 Sun refund, Healthy Wall-nut + Wall-nut -> Giant Wall-nut bowling!)
    Check(TryGetFusionResult(PlantType::Peashooter, PlantType::Peashooter, fusedOut) &&
              fusedOut == PlantType::Repeater,
          "Wiki Rule: Peashooter + Peashooter fuses into Repeater");
    Check(TryGetFusionResult(PlantType::CherryPeashooter, PlantType::CherryBomb, fusedOut) &&
              fusedOut == PlantType::CherryBomber &&
              GetPlantSpec(PlantType::CherryBomber).tier == FusionTier::Super,
          "Wiki Super Chain: Cherry-shooter + Cherry Bomb fuses into Cherry-bomber (Tier 3 Super)");
    Check(TryGetFusionResult(PlantType::GatlingPea, PlantType::SnowPea, fusedOut) &&
              fusedOut == PlantType::GatlingSnowPea &&
              GetPlantSpec(PlantType::GatlingSnowPea).tier == FusionTier::Upgraded,
          "Wiki Upgraded Chain: Gatling Pea + Snow Pea fuses into Gatling Snow Pea (Tier 2 Upgraded)");

    ZombieSimulation wikiSim;
    wikiSim.StartAdventureLevel(1, 956);
    wikiSim.SetAutoSpawnEnabled(false);
    wikiSim.SetSun(1000);
    // Potato-shooter returns +50 Sun on fusion!
    Check(wikiSim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 0, 2), "Plant Peashooter at (0,2)");
    int sunBeforePotFuse = wikiSim.GetSun();
    Check(wikiSim.TryPlantAt(PlayerId::Rara, PlantType::PotatoMine, 0, 2), "Fuse PotatoMine -> Potato-shooter");
    Check(wikiSim.GetPlantAt(0, 2)->type == PlantType::PotatoShooter &&
              wikiSim.GetSun() == sunBeforePotFuse - 25 + 50,
          "Potato-shooter fuses and immediately returns +50 Sun");

    // Healthy Wall-nut + Wall-nut -> Giant Wall-nut rolls down lane and crushes zombie!
    wikiSim.SpawnZombieDirect(ZombieType::Basic, 3, ZombieSimulation::GetCellCenter(3, 5).x);
    Check(wikiSim.TryPlantAt(PlayerId::Tupi, PlantType::WallNut, 3, 2), "Plant healthy WallNut at (3,2)");
    Check(wikiSim.TryPlantAt(PlayerId::Rara, PlantType::WallNut, 3, 2), "Fuse healthy WallNut -> Giant Wall-nut");
    Check(wikiSim.GetPlantAt(3, 2) != nullptr && wikiSim.GetPlantAt(3, 2)->type == PlantType::GiantWallNut,
          "Healthy WallNut + WallNut produces Bowling Giant Wall-nut");
    for (int i = 0; i < 120; ++i) {
        wikiSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(wikiSim.GetZombies().empty(), "Bowling Giant Wall-nut rolls down the lane and crushes zombie");
}

void TestZombieDamageStatesAndArmorStages() {
    // 1. Verify 3-stage armor thresholds for Conehead, Buckethead, Football, and Newspaper
    Check(GetZombieArmorStage(ZombieType::Conehead, 1.0f) == 3 &&
              GetZombieArmorStage(ZombieType::Conehead, 0.55f) == 2 &&
              GetZombieArmorStage(ZombieType::Conehead, 0.40f) == 1 &&
              GetZombieArmorStage(ZombieType::Conehead, 0.25f) == 0,
          "Conehead degrades cleanly through armor stages 3 -> 2 -> 1 -> 0");
    Check(GetZombieArmorStage(ZombieType::Buckethead, 1.0f) == 3 &&
              GetZombieArmorStage(ZombieType::Buckethead, 0.52f) == 2 &&
              GetZombieArmorStage(ZombieType::Buckethead, 0.35f) == 1 &&
              GetZombieArmorStage(ZombieType::Buckethead, 0.20f) == 0,
          "Buckethead degrades cleanly through armor stages 3 -> 2 -> 1 -> 0");
    Check(GetZombieArmorStage(ZombieType::Newspaper, 1.0f) == 3 &&
              GetZombieArmorStage(ZombieType::Newspaper, 0.62f) == 2 &&
              GetZombieArmorStage(ZombieType::Newspaper, 0.45f) == 0,
          "Newspaper degrades cleanly Intact (3) -> Torn (2) -> Shredded/Enraged (0)");

    // 2. Verify live simulation triggers ZombieArmorBroken and ZombieArmDropped at <50% HP
    ZombieSimulation sim;
    sim.StartAdventureLevel(1, 961);
    sim.SetAutoSpawnEnabled(false);
    int coneId = sim.SpawnZombieDirect(ZombieType::Conehead, 2, ZombieSimulation::GetCellCenter(2, 6).x);
    Check(!sim.GetZombies().empty() && sim.GetZombies().back().lastArmorStage == 3,
          "Newly spawned Conehead starts at armor stage 3");

    // Drop HP to 55% (armor stage 2) -> expect ZombieArmorBroken, NOT arm drop yet
    for (auto& z : sim.GetZombiesMutable()) {
        if (z.id == coneId) z.hp = z.maxHp * 0.55f;
    }
    sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    bool sawArmorBreak = false;
    bool sawArmDrop = false;
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == ZombieEventType::ZombieArmorBroken) sawArmorBreak = true;
        if (ev.type == ZombieEventType::ZombieArmDropped) sawArmDrop = true;
    }
    Check(sawArmorBreak && !sawArmDrop, "Crossing 66% HP emits ZombieArmorBroken without dropping arm yet");

    // Drop HP to 42% (<= 50% HP & armor stage 1) -> expect BOTH ZombieArmDropped and ZombieArmorBroken!
    for (auto& z : sim.GetZombiesMutable()) {
        if (z.id == coneId) z.hp = z.maxHp * 0.42f;
    }
    sim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    sawArmorBreak = false;
    sawArmDrop = false;
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == ZombieEventType::ZombieArmorBroken) sawArmorBreak = true;
        if (ev.type == ZombieEventType::ZombieArmDropped) sawArmDrop = true;
    }
    Check(sawArmorBreak && sawArmDrop && sim.GetZombies().back().armDropTriggered,
          "Crossing 50% HP emits ZombieArmDropped and further armor degradation emits ZombieArmorBroken");
}

void TestAuthenticPvzFusionOverhaul() {
    Check(PLANT_COUNT == 8 && TOTAL_PLANT_TYPES == 37,
          "Seed Bank has 8 Pure Base Plants and 37 total plants (8 Base + 29 PvZ Fusions)");
    Check(static_cast<int>(PlantType::IceShroom) == 2 && static_cast<int>(PlantType::Chomper) == 5,
          "IceShroom (Slot 2) and Chomper (Slot 5) occupy pure base Seed Bank slots");
    Check(GetPlantSpec(PlantType::Repeater).isFusion && GetPlantSpec(PlantType::SnowPea).isFusion,
          "Repeater and SnowPea are authentic Fusion hybrids (not base seeds)");

    PlantType out = PlantType::Sunflower;
    Check(TryGetFusionResult(PlantType::Peashooter, PlantType::IceShroom, out) && out == PlantType::SnowPea,
          "Peashooter + IceShroom -> SnowPea");
    Check(TryGetFusionResult(PlantType::Peashooter, PlantType::Peashooter, out) && out == PlantType::Repeater,
          "Peashooter + Peashooter -> Repeater");
    Check(TryGetFusionResult(PlantType::Repeater, PlantType::Peashooter, out) && out == PlantType::GatlingPea,
          "Repeater + Peashooter -> GatlingPea");
    Check(TryGetFusionResult(PlantType::FlamePeashooter, PlantType::IceShroom, out) && out == PlantType::FrostFirePea,
          "BlazePea + IceShroom -> FrostFirePea (Super Fusion)");
    Check(TryGetFusionResult(PlantType::SnowPea, PlantType::Jalapeno, out) && out == PlantType::FrostFirePea,
          "SnowPea + Jalapeno -> FrostFirePea (Super Fusion)");
    Check(TryGetFusionResult(PlantType::Sunflower, PlantType::IceShroom, out) && out == PlantType::FrostSunflower,
          "Sunflower + IceShroom -> FrostSunflower");
    Check(TryGetFusionResult(PlantType::Chomper, PlantType::Peashooter, out) && out == PlantType::PeaChomper,
          "Chomper + Peashooter -> PeaChomper");
    Check(TryGetFusionResult(PlantType::Chomper, PlantType::WallNut, out) && out == PlantType::NutChomper,
          "Chomper + WallNut -> NutChomper");
    Check(TryGetFusionResult(PlantType::Chomper, PlantType::Sunflower, out) && out == PlantType::SunChomper,
          "Chomper + Sunflower -> SunChomper");
    Check(TryGetFusionResult(PlantType::Chomper, PlantType::IceShroom, out) && out == PlantType::FrostChomper,
          "Chomper + IceShroom -> FrostChomper");
    Check(TryGetFusionResult(PlantType::Chomper, PlantType::CherryBomb, out) && out == PlantType::CherryChomper,
          "Chomper + CherryBomb -> CherryChomper (Super Fusion)");

    // 1. Ice-shroom Global Freeze freezes all zombies across all lanes and halts movement!
    ZombieSimulation iceSim(971);
    iceSim.SetAutoSpawnEnabled(false);
    iceSim.SetSun(500);
    iceSim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    iceSim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);
    iceSim.SpawnZombieDirect(ZombieType::Buckethead, 0, LAWN_LEFT + 6.0f * CELL_W);
    iceSim.SpawnZombieDirect(ZombieType::Conehead, 3, LAWN_LEFT + 7.0f * CELL_W);
    Check(iceSim.TryPlantAt(PlayerId::Tupi, PlantType::IceShroom, 2, 2), "IceShroom planted on empty tile");
    bool sawIceFreeze = false;
    for (int i = 0; i < 60; ++i) {
        iceSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : iceSim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::IceShroomFrozen) sawIceFreeze = true;
        }
    }
    Check(sawIceFreeze, "IceShroom detonates and emits IceShroomFrozen event");
    Check(iceSim.GetZombies().size() == 2 &&
          iceSim.GetZombies()[0].freezeTimer > 2.5f && iceSim.GetZombies()[1].freezeTimer > 2.5f &&
          iceSim.GetZombies()[0].chillTimer > 9.0f,
          "IceShroom globally freezes all zombies across rows with 3.5s freeze + 8s chill");
    float xFrozenStart = iceSim.GetZombies()[0].x;
    for (int i = 0; i < 30; ++i) {
        iceSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
    }
    Check(std::fabs(iceSim.GetZombies()[0].x - xFrozenStart) < 0.01f,
          "Frozen zombie does not move while encased in Ice-shroom ice block");

    // 2. Chomper devours Basic zombie whole and enters chewing state!
    ZombieSimulation chompSim(972);
    chompSim.SetAutoSpawnEnabled(false);
    chompSim.SetSun(800);
    chompSim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    chompSim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);
    Check(chompSim.TryPlantAt(PlayerId::Tupi, PlantType::Chomper, 1, 2), "Chomper planted at (1,2)");
    chompSim.SpawnZombieDirect(ZombieType::Conehead, 1, ZombieSimulation::GetCellCenter(1, 3).x);
    bool sawChomp = false;
    for (int i = 0; i < 45; ++i) {
        chompSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        for (const auto& ev : chompSim.GetFrameEvents()) {
            if (ev.type == ZombieEventType::ChomperDevoured) sawChomp = true;
        }
    }
    Check(sawChomp && chompSim.GetZombies().empty() &&
          chompSim.GetPlantAt(1, 2) != nullptr && chompSim.GetPlantAt(1, 2)->chewTimer > 8.0f,
          "Chomper devours Conehead whole and enters 11s chew state");

    // 3. Pea-Chomper shoots peas even while chewing!
    Check(chompSim.TryPlantAt(PlayerId::Rara, PlantType::Chomper, 2, 1), "Chomper planted at (2,1)");
    Check(chompSim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 2, 1), "Fused Peashooter -> PeaChomper at (2,1)");
    chompSim.SpawnZombieDirect(ZombieType::Basic, 2, ZombieSimulation::GetCellCenter(2, 2).x);
    chompSim.SpawnZombieDirect(ZombieType::Buckethead, 2, ZombieSimulation::GetCellCenter(2, 7).x);
    bool firedWhileChewing = false;
    for (int i = 0; i < 120; ++i) {
        chompSim.Update(1.0f / 60.0f, GardenerCommand{}, GardenerCommand{});
        const PlantEntity* pc = chompSim.GetPlantAt(2, 1);
        if (pc != nullptr && pc->chewTimer > 0.0f) {
            for (const auto& ev : chompSim.GetFrameEvents()) {
                if (ev.type == ZombieEventType::PeaFired) firedWhileChewing = true;
            }
        }
    }
    Check(firedWhileChewing, "Pea-Chomper continues firing peas while chewing a devoured zombie");
}

} // namespace

int main() {
    TestSunCollectionAndMagnet();
    TestSunflowerAndPeashooterKill();
    TestSnowPeaChillAndRepeater();
    TestWallNutRepairAndCherryBomb();
    TestActiveHeroDirectCombat();
    TestLawnMowerAndDefeatAndVictory();
    TestSurvivalEndlessMode();
    TestAdventure50AndSurvival11AndNewEntities();
    TestFullHeightNightPoolAndFusionAndShovel();
    TestZombieDamageStatesAndArmorStages();
    TestAuthenticPvzFusionOverhaul();

    if (gFailures > 0) {
        std::fprintf(stderr, "ZombieCoopTests FAILED with %d failure(s).\n", gFailures);
        return EXIT_FAILURE;
    }
    std::printf("All ZombieCoopTests PASSED!\n");
    return EXIT_SUCCESS;
}
