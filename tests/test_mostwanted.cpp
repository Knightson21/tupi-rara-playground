#include "games/mostwanted/MostWantedLogic.hpp"
#include <cmath>
#include <iostream>

using namespace trp;
using namespace trp::mostwanted;

namespace {
int gPassed = 0;
int gFailed = 0;

void Check(bool cond, const char* name) {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
        ++gPassed;
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        ++gFailed;
    }
}
} // namespace

static void TestSaloonLobbyAndWeaponSelection() {
    MostWantedSimulation sim(101);
    sim.ResetToSaloonLobby(101);
    Check(sim.GetPhase() == MatchPhase::SaloonLobby, "ResetToSaloonLobby starts in SaloonLobby");

    OutlawCommand p1{};
    p1.rightPressed = true;
    OutlawCommand p2{};
    p2.rightPressed = true;
    sim.Update(1.0f / 60.0f, p1, p2);
    Check(sim.GetHero(PlayerId::Tupi).weaponCursor == 1 &&
          sim.GetHero(PlayerId::Rara).weaponCursor == 2,
          "P1 and P2 independently browse Wild West weapons in Saloon Lobby");

    OutlawCommand confirm{};
    confirm.confirmPressed = true;
    sim.Update(1.0f / 60.0f, confirm, confirm);
    Check(sim.GetPhase() == MatchPhase::Playing &&
          sim.GetHero(PlayerId::Tupi).weapon == CowboyWeapon::CowboyShotgun &&
          sim.GetHero(PlayerId::Rara).weapon == CowboyWeapon::DynamiteToss,
          "Both players confirming launches Playing phase with chosen weapons");
}

static void TestHybridFocusRapidFire() {
    MostWantedSimulation simFocus(202);
    simFocus.Reset(202, CowboyWeapon::TwinRevolver, CowboyWeapon::TwinRevolver);
    simFocus.SetAutoSpawnEnabled(false);
    simFocus.SpawnEnemyDirect(EnemyType::Boss, {820.0f, 360.0f}, BossKind::SheriffBanteng);

    MostWantedSimulation simMoving(202);
    simMoving.Reset(202, CowboyWeapon::TwinRevolver, CowboyWeapon::TwinRevolver);
    simMoving.SetAutoSpawnEnabled(false);
    simMoving.SpawnEnemyDirect(EnemyType::Boss, {820.0f, 360.0f}, BossKind::SheriffBanteng);

    int focusShots = 0;
    int movingShots = 0;
    OutlawCommand idle{};
    OutlawCommand moveCmd{};
    moveCmd.move = {0.0f, 1.0f};

    for (int i = 0; i < 180; ++i) {
        if (i % 30 == 15) moveCmd.move.y = -moveCmd.move.y;
        simFocus.Update(1.0f / 60.0f, idle, idle);
        for (const auto& ev : simFocus.GetFrameEvents()) {
            if (ev.type == SimEventType::ShotFired && ev.actor == PlayerId::Tupi) ++focusShots;
        }
        simMoving.Update(1.0f / 60.0f, moveCmd, idle);
        for (const auto& ev : simMoving.GetFrameEvents()) {
            if (ev.type == SimEventType::ShotFired && ev.actor == PlayerId::Tupi) ++movingShots;
        }
    }

    Check(simFocus.GetHero(PlayerId::Tupi).isFocused && !simMoving.GetHero(PlayerId::Tupi).isFocused,
          "Standing still enables Hybrid Focus mode while moving disables it");
    Check(focusShots >= movingShots * 2 - 2,
          "Focus Rapid-Fire shoots >2x faster than moving auto-fire");
}

static void TestMetaUpgradesAndStartingRelics() {
    std::array<int, META_UPGRADE_COUNT> meta{};
    meta[static_cast<size_t>(MetaUpgradeId::GoldBullets)] = 5;   // +90% DMG
    meta[static_cast<size_t>(MetaUpgradeId::CowboyVest)] = 4;    // +88 Max HP
    meta[static_cast<size_t>(MetaUpgradeId::WantedPoster)] = 4;  // +140% Gold
    meta[static_cast<size_t>(MetaUpgradeId::RelicSatchel)] = 6;  // 2 Starting Relics!

    MostWantedSimulation sim(303);
    sim.Reset(303, CowboyWeapon::TwinRevolver, CowboyWeapon::DynamiteToss, meta);
    const auto& p1 = sim.GetHero(PlayerId::Tupi);
    Check(p1.damageMult > 1.85f && p1.maxHp >= PLAYER_BASE_MAX_HP + 80.0f && p1.goldMult >= 2.35f,
          "Saloon meta-upgrades scale base damage, max HP, and gold multiplier");
    Check(p1.totalRelics == 2,
          "RelicSatchel Lv 6 grants 2 starting relics immediately");

    long long c0 = GetMetaUpgradeCost(MetaUpgradeId::GoldBullets, 0);
    long long c5 = GetMetaUpgradeCost(MetaUpgradeId::GoldBullets, 5);
    Check(c0 > 0 && c5 > c0 * 3, "Saloon upgrade cost escalates exponentially with level");
}

static void TestRelicStackingAndDraft() {
    MostWantedSimulation sim(404);
    sim.Reset(404, CowboyWeapon::TwinRevolver, CowboyWeapon::CowboyShotgun);
    sim.SetAutoSpawnEnabled(false);

    auto& p1 = sim.GetHeroMutable(PlayerId::Tupi);
    sim.ApplyRelicToHero(p1, RelicType::Multishot);
    sim.ApplyRelicToHero(p1, RelicType::Multishot);
    sim.ApplyRelicToHero(p1, RelicType::Ricochet);
    sim.ApplyRelicToHero(p1, RelicType::GiantBullets);
    Check(p1.relicStacks[static_cast<size_t>(RelicType::Multishot)] == 2 && p1.totalRelics == 4,
          "Bounty Relics stack cleanly without cap");

    sim.OpenDraftForShowcase();
    Check(sim.GetPhase() == MatchPhase::LevelUpDraft, "Level-up draft opens LevelUpDraft phase");
    bool p1Ok = sim.PickDraftChoice(PlayerId::Tupi, 0);
    bool stillDraft = (sim.GetPhase() == MatchPhase::LevelUpDraft);
    bool p2Ok = sim.PickDraftChoice(PlayerId::Rara, 1);
    Check(p1Ok && stillDraft && p2Ok && sim.GetPhase() == MatchPhase::Playing,
          "Draft waits for both P1 and P2 picks before resuming Playing");
}

static void TestHighNoonUltiAndRevive() {
    MostWantedSimulation sim(505);
    sim.Reset(505, CowboyWeapon::TwinRevolver, CowboyWeapon::CowboyShotgun);
    sim.SetAutoSpawnEnabled(false);

    auto& p1 = sim.GetHeroMutable(PlayerId::Tupi);
    auto& p2 = sim.GetHeroMutable(PlayerId::Rara);
    p1.hp = 50.0f;
    p2.hp = 60.0f;

    sim.SpawnEnemyDirect(EnemyType::Gunslinger, {760.0f, 360.0f});
    sim.SetHighNoonMeter(HIGH_NOON_MAX);
    Check(sim.IsHighNoonReady(), "High Noon becomes ready at 100% meter");

    OutlawCommand trigger{};
    trigger.specialPressed = true;
    OutlawCommand idle{};
    sim.Update(1.0f / 60.0f, trigger, idle);

    Check(sim.IsHighNoonActive() && sim.GetEnemyTimeScale() < 0.5f,
          "High Noon activates enemy slow-motion (0.35x)");
    Check(sim.GetHero(PlayerId::Tupi).hp > 70.0f && sim.GetHero(PlayerId::Rara).hp > 80.0f,
          "High Noon heals both heroes +25 HP");

    p2.downed = true;
    p2.hp = 0.0f;
    p2.reviveProgress = 0.0f;
    p2.pos = {p1.pos.x + 30.0f, p1.pos.y};

    OutlawCommand holdRevive{};
    holdRevive.specialHeld = true;
    for (int i = 0; i < 85; ++i) {
        sim.Update(1.0f / 60.0f, holdRevive, idle);
    }
    Check(!sim.GetHero(PlayerId::Rara).downed && sim.GetHero(PlayerId::Rara).hp > 40.0f,
          "Holding Action 2 accelerates Co-op Revive and restores partner");
}

static void TestBossVictoryAndEndlessMode() {
    MostWantedSimulation sim(606);
    sim.Reset(606, CowboyWeapon::TwinRevolver, CowboyWeapon::CowboyShotgun);
    sim.SetAutoSpawnEnabled(false);
    sim.JumpToWave(TARGET_WAVES);

    const EnemyEntity* boss = sim.GetActiveBoss();
    Check(boss != nullptr && boss->bossKind == BossKind::SheriffBanteng,
          "Wave 7 spawns final Wanted Boss Sheriff Banteng Besi");

    if (boss) {
        auto& p1 = sim.GetHeroMutable(PlayerId::Tupi);
        p1.damageMult = 250.0f;
        p1.pos = {boss->pos.x - 120.0f, boss->pos.y};
    }

    OutlawCommand idle{};
    for (int i = 0; i < 120 && sim.GetPhase() == MatchPhase::Playing; ++i) {
        sim.Update(1.0f / 60.0f, idle, idle);
    }
    Check(sim.GetPhase() == MatchPhase::Victory && sim.GetRunGoldEarned() > 0 && sim.GetRunBounty() > 5000,
          "Defeating Wave 7 Boss triggers Victory and awards Bounty & Gold");

    sim.ContinueEndlessMode();
    Check(sim.GetPhase() == MatchPhase::Playing && sim.IsEndlessMode() && sim.GetCurrentWave() == TARGET_WAVES + 1,
          "ContinueEndlessMode advances seamlessly into Endless Wave 8+");
}

static void TestFormatMoney() {
    Check(FormatMoney(0) == "$0" &&
          FormatMoney(500) == "$500" &&
          FormatMoney(12500) == "$12,500" &&
          FormatMoney(1500000) == "$1.50M",
          "FormatMoney formats dollars with commas and millions cleanly");
}

static void TestLevelUpDraftClearEventsNoFreeze() {
    MostWantedSimulation sim;
    sim.Reset(99u, CowboyWeapon::TwinRevolver, CowboyWeapon::CowboyShotgun, std::array<int, META_UPGRADE_COUNT>{});
    sim.SetAutoSpawnEnabled(false);

    // Collect enough EXP to trigger LevelUp -> LevelUpDraft
    const Vector2 p1Pos = sim.GetHero(PlayerId::Tupi).pos;
    sim.SpawnPickupDirect(BountyPickup::Kind::ExpStar, p1Pos, 15);
    OutlawCommand idle{};
    sim.Update(1.0f / 60.0f, idle, idle);

    bool sawLevelUp = false;
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == SimEventType::LevelUp) sawLevelUp = true;
    }
    Check(sim.GetPhase() == MatchPhase::LevelUpDraft && sawLevelUp,
          "Leveling up transitions to LevelUpDraft and emits LevelUp event");

    // ClearFrameEvents prevents stale LevelUp replay across paused draft frames!
    sim.ClearFrameEvents();
    Check(sim.GetFrameEvents().empty(),
          "ClearFrameEvents empties consumed events so menuInputGuard never loops");

    // Both players confirm via UpdateDraft commands -> resumes Playing cleanly
    OutlawCommand confirm{};
    confirm.confirmPressed = true;
    sim.Update(1.0f / 60.0f, confirm, confirm);
    Check(sim.GetPhase() == MatchPhase::Playing,
          "P1 & P2 confirming relics exits LevelUpDraft cleanly back to Playing");
}

int main() {
    TestSaloonLobbyAndWeaponSelection();
    TestHybridFocusRapidFire();
    TestMetaUpgradesAndStartingRelics();
    TestRelicStackingAndDraft();
    TestHighNoonUltiAndRevive();
    TestBossVictoryAndEndlessMode();
    TestFormatMoney();
    TestLevelUpDraftClearEventsNoFreeze();
    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
