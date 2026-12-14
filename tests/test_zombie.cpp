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

    // Duplicate plant on same tile is rejected
    bool dup = sim.TryPlantAt(PlayerId::Tupi, PlantType::Peashooter, 0, 1);
    Check(!dup, "Cannot double-plant Peashooter on occupied tile");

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
    sim.SetSun(600);

    sim.GetHeroMutable(PlayerId::Tupi).pos = ZombieSimulation::GetCellCenter(4, 0);
    sim.GetHeroMutable(PlayerId::Rara).pos = ZombieSimulation::GetCellCenter(4, 1);

    Check(sim.TryPlantAt(PlayerId::Tupi, PlantType::SnowPea, 1, 0), "SnowPea planted");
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

    // Repeater fires 2 peas per volley
    Check(sim.TryPlantAt(PlayerId::Rara, PlantType::Repeater, 2, 0), "Repeater planted");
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
}

} // namespace

int main() {
    TestSunCollectionAndMagnet();
    TestSunflowerAndPeashooterKill();
    TestSnowPeaChillAndRepeater();
    TestWallNutRepairAndCherryBomb();
    TestActiveHeroDirectCombat();
    TestLawnMowerAndDefeatAndVictory();

    if (gFailures > 0) {
        std::fprintf(stderr, "ZombieCoopTests FAILED with %d failure(s).\n", gFailures);
        return EXIT_FAILURE;
    }
    std::printf("All ZombieCoopTests PASSED!\n");
    return EXIT_SUCCESS;
}
