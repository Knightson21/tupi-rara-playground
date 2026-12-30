#include "core/PlayerBot.hpp"
#include "core/SettingsManager.hpp"
#include "games/adusapi/AduSapiLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::bot;
using namespace trp::adusapi;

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

void TestSmartDropInTakeoverAndCycle() {
    auto& s = SettingsManager::GetMutable();
    s.p2AiEnabled = true;
    s.aiDifficulty = AiDifficulty::Normal;

    // 1. Neutral input must NOT trigger takeover
    PlayerInputState idle{};
    Expect(!HasHumanInput(idle) && !SmartDropInController::TryAutoTakeover(idle) && s.p2AiEnabled,
           "SmartDropIn: Idle P2 input preserves AI control");

    // 2. Intentional P2 movement or button press immediately hands control to P2 Human!
    PlayerInputState p2Act{};
    p2Act.action1Pressed = true;
    Expect(HasHumanInput(p2Act) && SmartDropInController::TryAutoTakeover(p2Act) && !s.p2AiEnabled,
           "SmartDropIn: P2 action immediately triggers human takeover");
    Expect(!SmartDropInController::GetToast().text.empty() && SmartDropInController::GetToast().timer > 0.5f,
           "SmartDropIn: Takeover displays notification toast");

    // 3. CycleP2Mode traverses 2P -> Easy -> Normal -> Pro -> 2P cleanly
    SmartDropInController::CycleP2Mode();
    bool c1 = s.p2AiEnabled && s.aiDifficulty == AiDifficulty::Easy;
    SmartDropInController::CycleP2Mode();
    bool c2 = s.p2AiEnabled && s.aiDifficulty == AiDifficulty::Normal;
    SmartDropInController::CycleP2Mode();
    bool c3 = s.p2AiEnabled && s.aiDifficulty == AiDifficulty::Pro;
    SmartDropInController::CycleP2Mode();
    bool c4 = !s.p2AiEnabled;
    Expect(c1 && c2 && c3 && c4, "SmartDropIn: CycleP2Mode cycles 2P -> Santai -> Normal -> Pro -> 2P");
}

void TestAduSapiBotDefenseAndIntercept() {
    AduSapiSimulation sim(42);
    sim.GetPlayerMutable(PlayerId::Rara).selectedLane = 0;
    sim.GetPlayerMutable(PlayerId::Rara).spawnCooldown = 0.0f;
    // Place an unblocked dangerous Tupi cow threatening lane 4 near Rara's barn!
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 4, LANE_RIGHT_X - 180.0f);

    AduSapiBot bot;
    bot.Reset(1337u);

    bool spawnedOnThreatLane = false;
    for (int f = 0; f < 90; ++f) {
        AduSapiBotAction act = bot.Update(1.0f / 60.0f, sim, AiDifficulty::Pro);
        if (act.laneMoveDelta != 0) sim.MoveLaneSelection(PlayerId::Rara, act.laneMoveDelta);
        if (act.spawnCow) {
            if (sim.GetPlayer(PlayerId::Rara).selectedLane == 4 && sim.TrySpawnCow(PlayerId::Rara)) {
                spawnedOnThreatLane = true;
                break;
            }
            sim.TrySpawnCow(PlayerId::Rara);
        }
        sim.Update(1.0f / 60.0f);
    }
    Expect(spawnedOnThreatLane, "AduSapiBot: Pro CPU detects and intercepts unblocked lane threat");
}

void TestAduSapiBotTacticalBoost() {
    AduSapiSimulation sim(99);
    sim.GetPlayerMutable(PlayerId::Rara).boostCooldown = 0.0f;
    // Create a clash on lane 2 where Tupi's Large cow (weight 3) is pushing Rara's Small cow (weight 1)!
    sim.SpawnCowDirect(PlayerId::Tupi, CowType::Large, 2, 620.0f);
    sim.SpawnCowDirect(PlayerId::Rara, CowType::Small, 2, 675.0f);
    sim.Update(0.05f); // Register active clash with pushDir > 0

    AduSapiBot bot;
    bot.Reset(777u);
    bool boosted = false;
    for (int f = 0; f < 30; ++f) {
        AduSapiBotAction act = bot.Update(1.0f / 60.0f, sim, AiDifficulty::Normal);
        if (act.activateBoost && sim.TryActivateBoost(PlayerId::Rara)) {
            boosted = true;
            break;
        }
        sim.Update(1.0f / 60.0f);
    }
    Expect(boosted, "AduSapiBot: Activates Boost tactically when losing an active clash");
}

void TestAduSapiBotHeadlessMatch() {
    const AiDifficulty diffs[3] = {AiDifficulty::Easy, AiDifficulty::Normal, AiDifficulty::Pro};
    for (int i = 0; i < 3; ++i) {
        AduSapiSimulation sim(100u + static_cast<uint32_t>(i));
        AduSapiBot bot;
        bot.Reset(500u + static_cast<uint32_t>(i));

        // Run 12 seconds headless
        for (int f = 0; f < 720; ++f) {
            if (sim.IsGameOver()) break;
            AduSapiBotAction act = bot.Update(1.0f / 60.0f, sim, diffs[i]);
            if (act.laneMoveDelta != 0) sim.MoveLaneSelection(PlayerId::Rara, act.laneMoveDelta);
            if (act.spawnCow) sim.TrySpawnCow(PlayerId::Rara);
            if (act.activateBoost) sim.TryActivateBoost(PlayerId::Rara);
            sim.Update(1.0f / 60.0f);
        }
        Expect(sim.GetPlayer(PlayerId::Rara).cowsSent >= 4,
               std::string("AduSapiBot: Headless match sends cows reliably on ") + GetDifficultyName(diffs[i]));
    }
}

} // namespace

int main() {
    TestSmartDropInTakeoverAndCycle();
    TestAduSapiBotDefenseAndIntercept();
    TestAduSapiBotTacticalBoost();
    TestAduSapiBotHeadlessMatch();

    std::cout << "\nPlayer Bot Test Summary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
