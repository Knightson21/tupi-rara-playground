#include "games/benteng/BentengLogic.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

using namespace trp;
using namespace trp::benteng;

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

void StepSeconds(BentengSimulation& sim, float seconds,
                 const HeroCommand& p1 = {}, const HeroCommand& p2 = {},
                 float dt = 1.0f / 60.0f) {
    int steps = static_cast<int>(std::round(seconds / dt));
    for (int i = 0; i < steps; ++i) {
        sim.Update(dt, p1, p2);
    }
}

void TestPreRunWeaponSelectFlow() {
    BentengSimulation sim(11);
    sim.ResetToWeaponSelect(11);
    Expect(sim.GetPhase() == MatchPhase::WeaponSelect, "ResetToWeaponSelect starts in WeaponSelect phase");

    // P1 moves cursor right to StarSMG (1), then right to BubbleShotgun (2) and confirms
    HeroCommand p1Right; p1Right.rightPressed = true;
    sim.Update(1.0f / 60.0f, p1Right, {});
    sim.Update(1.0f / 60.0f, p1Right, {});
    Expect(sim.GetHero(PlayerId::Tupi).weaponSelectCursor == 2, "P1 moves weapon selector cursor independently");

    HeroCommand confirm; confirm.confirmPressed = true;
    sim.Update(1.0f / 60.0f, confirm, {});
    Expect(sim.GetPhase() == MatchPhase::WeaponSelect && sim.GetHero(PlayerId::Tupi).weaponSelectReady,
           "Game waits for P2 ready after P1 readies up");

    // P2 selects FortHammer (5) and confirms -> transitions into Wave 1 Playing!
    sim.GetHeroMutable(PlayerId::Rara).weaponSelectCursor = static_cast<int>(WeaponType::FortHammer);
    sim.Update(1.0f / 60.0f, {}, confirm);
    Expect(sim.GetPhase() == MatchPhase::Playing && sim.GetCurrentWave() == 1,
           "Both players ready starts Wave 1 Playing immediately");
    Expect(sim.GetHero(PlayerId::Tupi).weapons.size() == 1 &&
           sim.GetHero(PlayerId::Tupi).weapons[0].type == WeaponType::BubbleShotgun,
           "P1 receives chosen BubbleShotgun starter weapon");
    Expect(sim.GetHero(PlayerId::Rara).weapons.size() == 1 &&
           sim.GetHero(PlayerId::Rara).weapons[0].type == WeaponType::FortHammer,
           "P2 receives chosen FortHammer starter weapon");
}

void TestAllSixWeaponsAndMaterialDrop() {
    // 1. Slingshot ranged attack & material drop
    {
        BentengSimulation sim(42);
        sim.Reset(42, WeaponType::Slingshot, WeaponType::StarSMG);
        sim.SetAutoSpawnEnabled(false);
        Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
        sim.SpawnEnemyDirect(EnemyType::Swarm, {tupiPos.x - 140.0f, tupiPos.y});
        StepSeconds(sim, 1.4f);
        Expect(sim.GetEnemies().empty(), "Slingshot auto-attack eliminates nearby Swarm enemy");
        Expect(sim.GetTotalKills() == 1, "Kill counter increments to 1");
        Expect(!sim.GetMaterialGems().empty() || sim.GetHero(PlayerId::Tupi).materials > 0,
               "Defeated enemy drops green Material gem");
    }

    // 2. BubbleShotgun spawns 5-pellet spread
    {
        BentengSimulation sim(43);
        sim.Reset(43, WeaponType::BubbleShotgun, WeaponType::StarSMG);
        sim.SetAutoSpawnEnabled(false);
        Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
        sim.SpawnEnemyDirect(EnemyType::Brute, {tupiPos.x - 160.0f, tupiPos.y});
        int maxProj = 0;
        for (int i = 0; i < 40; ++i) {
            sim.Update(1.0f / 60.0f, {}, {});
            if (static_cast<int>(sim.GetProjectiles().size()) > maxProj) {
                maxProj = static_cast<int>(sim.GetProjectiles().size());
            }
        }
        Expect(maxProj >= 5, "BubbleShotgun fires 5-pellet spread volley");
    }

    // 3. WoodSword & FortHammer melee slash & shockwave
    {
        BentengSimulation sim(44);
        sim.Reset(44, WeaponType::WoodSword, WeaponType::FortHammer);
        sim.SetAutoSpawnEnabled(false);
        Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
        Vector2 raraPos = sim.GetHero(PlayerId::Rara).pos;
        sim.SpawnEnemyDirect(EnemyType::Swarm, {tupiPos.x - 75.0f, tupiPos.y});
        sim.SpawnEnemyDirect(EnemyType::Swarm, {raraPos.x + 75.0f, raraPos.y});
        bool sawSlash = false;
        for (int i = 0; i < 55; ++i) {
            sim.Update(1.0f / 60.0f, {}, {});
            if (!sim.GetMeleeSlashes().empty()) sawSlash = true;
        }
        Expect(sawSlash, "WoodSword and FortHammer emit visible MeleeSlashEffect arcs");
        Expect(sim.GetTotalKills() == 2, "Melee weapons kill enemies within reach");
    }

    // 4. ZapWand piercing bolt hits multiple lined-up enemies
    {
        BentengSimulation sim(45);
        sim.Reset(45, WeaponType::ZapWand, WeaponType::Slingshot);
        sim.SetAutoSpawnEnabled(false);
        Vector2 tupiPos = sim.GetHero(PlayerId::Tupi).pos;
        sim.SpawnEnemyDirect(EnemyType::Brute, {tupiPos.x - 140.0f, tupiPos.y});
        sim.SpawnEnemyDirect(EnemyType::Brute, {tupiPos.x - 220.0f, tupiPos.y});
        StepSeconds(sim, 0.8f);
        bool bothDamaged = true;
        for (const auto& e : sim.GetEnemies()) {
            if (e.hp >= e.maxHp) bothDamaged = false;
        }
        Expect(bothDamaged, "ZapWand piercing lightning damages multiple enemies in a line");
    }
}

void TestWeaponAutoMergeAndSlotCap() {
    BentengSimulation sim(50);
    sim.Reset(50, WeaponType::Slingshot, WeaponType::StarSMG);
    auto& p1 = sim.GetHeroMutable(PlayerId::Tupi);

    // Identical Tier 1 + Tier 1 auto-merges into Tier 2 in the SAME slot!
    Expect(sim.AddOrMergeWeapon(p1, WeaponType::Slingshot, 1), "Adding duplicate Tier 1 Slingshot succeeds");
    Expect(p1.weapons.size() == 1 && p1.weapons[0].tier == 2,
           "Two Tier 1 Slingshots auto-merge into Tier 2 without consuming extra slot");

    // Fill remaining 3 slots with distinct weapons up to MAX_WEAPON_SLOTS (4)
    Expect(sim.AddOrMergeWeapon(p1, WeaponType::WoodSword, 1), "Slot 2 accepts WoodSword");
    Expect(sim.AddOrMergeWeapon(p1, WeaponType::ZapWand, 1), "Slot 3 accepts ZapWand");
    Expect(sim.AddOrMergeWeapon(p1, WeaponType::FortHammer, 1), "Slot 4 accepts FortHammer");
    Expect(static_cast<int>(p1.weapons.size()) == MAX_WEAPON_SLOTS, "Hero holds up to 4 orbiting weapons");

    // 5th distinct weapon must be rejected when full
    Expect(!sim.CanAcquireWeapon(p1, WeaponType::BubbleShotgun, 1),
           "Full 4-slot hero cannot add a 5th non-merging weapon");
    // But a matching weapon that auto-merges MUST still be allowed even at 4/4 slots!
    Expect(sim.CanAcquireWeapon(p1, WeaponType::WoodSword, 1),
           "Full 4-slot hero CAN still buy a matching weapon that triggers Tier merge");
    Expect(sim.AddOrMergeWeapon(p1, WeaponType::WoodSword, 1) && p1.weapons[1].tier == 2,
           "Auto-merge succeeds even when all 4 weapon slots are full");
}

void TestWaveClearShopBuyRerollAndNextWave() {
    BentengSimulation sim(66);
    sim.Reset(66, WeaponType::Slingshot, WeaponType::StarSMG);
    sim.SetAutoSpawnEnabled(false);

    // Give both players Materials and finish Wave 1 timer
    sim.GetHeroMutable(PlayerId::Tupi).materials = 60;
    sim.GetHeroMutable(PlayerId::Rara).materials = 60;
    sim.SetWaveTimeRemaining(0.05f);
    StepSeconds(sim, 0.2f);

    Expect(sim.GetPhase() == MatchPhase::Shop, "Finishing Wave 1 transitions into Inter-Wave Shop");

    // Buy a weapon offer (slot 0) and a passive item offer (slot 2)
    int matBefore = sim.GetHero(PlayerId::Tupi).materials;
    Expect(sim.BuyShopOffer(PlayerId::Tupi, 0), "P1 can purchase weapon offer in Shop");
    Expect(sim.GetHero(PlayerId::Tupi).materials < matBefore, "Buying offer deducts Material wallet");
    Expect(sim.BuyShopOffer(PlayerId::Tupi, 2), "P1 can purchase passive item offer in Shop");
    Expect(!sim.BuyShopOffer(PlayerId::Tupi, 2), "Already-purchased offer cannot be bought twice");

    // Reroll shop
    int rerollBefore = sim.GetHero(PlayerId::Rara).rerollCost;
    Expect(sim.RerollShop(PlayerId::Rara), "P2 can Reroll shop offers with Materials");
    Expect(sim.GetHero(PlayerId::Rara).rerollCost > rerollBefore, "Reroll cost escalates after rerolling");

    // Ready both players -> launches Wave 2!
    sim.SetShopReady(PlayerId::Tupi, true);
    Expect(sim.GetPhase() == MatchPhase::Shop, "Shop waits until both players are Ready");
    sim.SetShopReady(PlayerId::Rara, true);
    Expect(sim.GetPhase() == MatchPhase::Playing && sim.GetCurrentWave() == 2,
           "Both players ready launches Wave 2");
}

void TestSpitterBossVictoryAndEndlessMode() {
    // 1. Spitter shoots crimson EnemyProjectile orbs
    {
        BentengSimulation sim(81);
        sim.Reset(81, WeaponType::WoodSword, WeaponType::WoodSword);
        sim.SetAutoSpawnEnabled(false);
        sim.SpawnEnemyDirect(EnemyType::Spitter, {FORTRESS_POS.x, ARENA_TOP + 60.0f});
        bool sawEnemyProj = false;
        for (int i = 0; i < 160; ++i) {
            sim.Update(1.0f / 60.0f, {}, {});
            if (!sim.GetEnemyProjectiles().empty()) {
                sawEnemyProj = true;
                break;
            }
        }
        Expect(sawEnemyProj, "Spitter enemy fires ranged crimson EnemyProjectile orbs");
    }

    // 2. Wave 6 spawns Boss Siege King; defeating Boss triggers Victory; Endless Mode continues to Wave 7+
    {
        BentengSimulation sim(82);
        sim.Reset(82, WeaponType::FortHammer, WeaponType::ZapWand);
        sim.JumpToWave(TARGET_WAVES);
        const EnemyEntity* boss = sim.GetActiveBoss();
        Expect(boss != nullptr && boss->type == EnemyType::Boss, "Wave 6 spawns Siege King Boss");

        // Defeat the Boss by placing it right beside boosted heroes
        sim.SetAutoSpawnEnabled(false);
        sim.GetHeroMutable(PlayerId::Tupi).damageMult = 40.0f;
        sim.GetHeroMutable(PlayerId::Rara).damageMult = 40.0f;
        sim.GetHeroMutable(PlayerId::Tupi).pos = {boss->pos.x - 45.0f, boss->pos.y};
        sim.GetHeroMutable(PlayerId::Rara).pos = {boss->pos.x + 45.0f, boss->pos.y};
        StepSeconds(sim, 2.5f);

        Expect(sim.GetPhase() == MatchPhase::Victory, "Defeating Wave 6 Boss triggers Victory!");

        // Continue into Endless Mode -> enters Shop then launches Wave 7!
        sim.ContinueEndlessMode();
        Expect(sim.IsEndlessMode() && sim.GetPhase() == MatchPhase::Shop,
               "ContinueEndlessMode activates Endless Mode and opens pre-Wave 7 Shop");
        sim.SetShopReady(PlayerId::Tupi, true);
        sim.SetShopReady(PlayerId::Rara, true);
        Expect(sim.GetPhase() == MatchPhase::Playing && sim.GetCurrentWave() == 7,
               "Endless Mode smoothly advances to Wave 7");
    }
}

void TestDashRepairReviveAndDefeat() {
    BentengSimulation sim(55);
    sim.Reset(55, WeaponType::Slingshot, WeaponType::FortHammer);
    sim.SetAutoSpawnEnabled(false);

    // Dash
    float startX = sim.GetHero(PlayerId::Tupi).pos.x;
    HeroCommand dashCmd;
    dashCmd.move = {-1.0f, 0.0f};
    dashCmd.dashPressed = true;
    sim.Update(1.0f / 60.0f, dashCmd, {});
    Expect(sim.GetHero(PlayerId::Tupi).dashTimer > 0.0f && sim.GetHero(PlayerId::Tupi).invulnTimer > 0.0f,
           "Dash activates with invulnerability frames");
    StepSeconds(sim, 0.2f);
    Expect(sim.GetHero(PlayerId::Tupi).pos.x < startX - 80.0f, "Dash propels hero quickly");

    // FortHammer bonus repair near Fortress (+35% faster than base!)
    sim.SetFortressHp(120.0f);
    HeroCommand repairCmd;
    repairCmd.repairHeld = true;
    StepSeconds(sim, 1.0f, {}, repairCmd);
    Expect(sim.GetFortressHp() > 143.0f, "Holding Action 2 with FortHammer repairs Fortress with +35% speed bonus");

    // Revive downed teammate
    auto& tupi = sim.GetHeroMutable(PlayerId::Tupi);
    auto& rara = sim.GetHeroMutable(PlayerId::Rara);
    tupi.hp = 0.0f;
    tupi.downed = true;
    rara.pos = {tupi.pos.x + 28.0f, tupi.pos.y};
    StepSeconds(sim, 2.6f);
    Expect(!tupi.downed && tupi.hp > 40.0f, "Standing near downed partner revives them");

    // Defeat when Fortress HP hits 0
    sim.SetFortressHp(0.0f);
    sim.Update(1.0f / 60.0f, {}, {});
    Expect(sim.GetPhase() == MatchPhase::Defeat && sim.GetDefeatReason() == DefeatReason::FortressDestroyed,
           "Fortress reaching 0 HP triggers Defeat (FortressDestroyed)");

    // Defeat when both players downed
    BentengSimulation simDown(56);
    simDown.Reset(56);
    simDown.SetAutoSpawnEnabled(false);
    simDown.GetHeroMutable(PlayerId::Tupi).downed = true;
    simDown.GetHeroMutable(PlayerId::Rara).downed = true;
    simDown.Update(1.0f / 60.0f, {}, {});
    Expect(simDown.GetPhase() == MatchPhase::Defeat && simDown.GetDefeatReason() == DefeatReason::BothPlayersDowned,
           "Both players downed simultaneously triggers Defeat (BothPlayersDowned)");
}

void TestBuddyComboAndEnhancedRevive() {
    BentengSimulation sim(91);
    sim.Reset(91, WeaponType::Slingshot, WeaponType::StarSMG);
    sim.SetAutoSpawnEnabled(false);

    // 1. Buddy Link activates when Tupi & Rara fight close together and charges Kombo Berdua
    sim.GetHeroMutable(PlayerId::Tupi).pos = {360.0f, 360.0f};
    sim.GetHeroMutable(PlayerId::Rara).pos = {460.0f, 360.0f};
    float meterBefore = sim.GetBuddyComboMeter();
    StepSeconds(sim, 1.0f);
    Expect(sim.IsBuddyLinkActive(), "Buddy Link activates when both heroes stand within 240px");
    Expect(sim.GetBuddyComboMeter() > meterBefore + 2.5f, "Buddy Link passively charges shared Kombo Berdua meter");

    // 2. Triggering Kombo Berdua (Nova Sahabat) at 100% damages & knocks back enemies, heals heroes & Fortress!
    sim.SetBuddyComboMeter(BUDDY_COMBO_MAX);
    sim.GetHeroMutable(PlayerId::Tupi).hp = 60.0f;
    sim.GetHeroMutable(PlayerId::Rara).hp = 60.0f;
    sim.SetFortressHp(150.0f);
    sim.SpawnEnemyDirect(EnemyType::Brute, {410.0f, 300.0f});
    float bruteHpBefore = sim.GetEnemies()[0].hp;

    HeroCommand comboCmd;
    comboCmd.comboPressed = true;
    sim.Update(1.0f / 60.0f, comboCmd, {});
    bool sawComboEvent = false;
    for (const auto& ev : sim.GetFrameEvents()) {
        if (ev.type == SimEventType::BuddyComboTriggered) sawComboEvent = true;
    }
    Expect(sawComboEvent, "Pressing Action 2 at 100% meter triggers BuddyComboTriggered (Nova Sahabat)");
    Expect(sim.GetBuddyComboMeter() < 1.0f && sim.GetBuddyNovaFlash() > 0.5f,
           "Nova Sahabat resets meter and activates shockwave flash");
    Expect(sim.GetHero(PlayerId::Tupi).hp > 80.0f && sim.GetHero(PlayerId::Rara).hp > 80.0f,
           "Nova Sahabat heals both Tupi and Rara");
    Expect(sim.GetFortressHp() > 175.0f, "Nova Sahabat also repairs the Fortress");
    Expect(sim.GetEnemies().empty() || sim.GetEnemies()[0].hp < bruteHpBefore - 90.0f,
           "Nova Sahabat deals heavy AoE damage to nearby enemies");

    // 3. Holding Action 2 speeds up Co-op Revive & grants +35 Kombo Berdua + pushes nearby threats away!
    BentengSimulation simRev(92);
    simRev.Reset(92, WeaponType::WoodSword, WeaponType::WoodSword);
    simRev.SetAutoSpawnEnabled(false);
    auto& p1 = simRev.GetHeroMutable(PlayerId::Tupi);
    auto& p2 = simRev.GetHeroMutable(PlayerId::Rara);
    p1.pos = {340.0f, 360.0f};
    p1.hp = 0.0f;
    p1.downed = true;
    p2.pos = {370.0f, 360.0f};
    simRev.SpawnEnemyDirect(EnemyType::Brute, {340.0f, 310.0f});
    HeroCommand fastRescue;
    fastRescue.repairHeld = true;
    StepSeconds(simRev, 1.35f, {}, fastRescue);
    Expect(!p1.downed && p1.hp > 60.0f, "Holding Action 2 accelerates Co-op Revive (<1.35s!)");
    Expect(simRev.GetBuddyComboMeter() >= 30.0f, "Successful Co-op Revive awards +35 Kombo Berdua bonus");
}

} // namespace

int main() {
    TestPreRunWeaponSelectFlow();
    TestAllSixWeaponsAndMaterialDrop();
    TestWeaponAutoMergeAndSlotCap();
    TestWaveClearShopBuyRerollAndNextWave();
    TestSpitterBossVictoryAndEndlessMode();
    TestDashRepairReviveAndDefeat();
    TestBuddyComboAndEnhancedRevive();

    std::cout << "\nSummary: " << testsPassed << " passed, " << testsFailed << " failed.\n";
    return (testsFailed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
