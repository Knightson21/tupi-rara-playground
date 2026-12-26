#include "games/sport/SportLogic.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace trp::sport;

#define REQUIRE(cond)                                                                                   \
    do {                                                                                                \
        if (!(cond)) {                                                                                  \
            std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " failed: " << #cond << "\n";      \
            std::exit(1);                                                                               \
        }                                                                                               \
    } while (false)

static void TestTennisServeRallyAndScoring() {
    TennisMatch match;
    std::vector<SportEvent> events;

    REQUIRE(match.IsServing());
    REQUIRE(match.GetServer() == 0);

    // P1 serves straight across
    SportCommand p1{};
    SportCommand p2{};
    p1.action1Pressed = true;
    match.Step(1.0f / 60.0f, p1, p2, events);
    REQUIRE(!match.IsServing());
    REQUIRE(match.GetBall().inPlay);
    REQUIRE(match.GetRallyCount() == 1);

    // Let ball travel and bounce twice on Rara's side (Ace!)
    p1.action1Pressed = false;
    bool scored = false;
    for (int f = 0; f < 300; ++f) {
        events.clear();
        match.Step(1.0f / 60.0f, p1, p2, events);
        if (match.GetPlayers()[0].score == 1) {
            scored = true;
            break;
        }
    }
    REQUIRE(scored);
    REQUIRE(match.GetPlayers()[0].score == 1);
    REQUIRE(match.GetPlayers()[1].score == 0);

    // Wait out point pause -> Rara becomes server
    for (int f = 0; f < 120; ++f) {
        match.Step(1.0f / 60.0f, p1, p2, events);
    }
    REQUIRE(match.IsServing());
    REQUIRE(match.GetServer() == 1);

    // Test rally return by P1 after Rara serves
    p2.action1Pressed = true;
    match.Step(1.0f / 60.0f, p1, p2, events);
    p2.action1Pressed = false;

    bool p1Returned = false;
    for (int f = 0; f < 240; ++f) {
        events.clear();
        float dy = match.GetBall().y - match.GetPlayers()[0].y;
        p1.moveY = (dy > 0.02f) ? 1.0f : ((dy < -0.02f) ? -1.0f : 0.0f);
        p1.action1Pressed = (match.GetBall().x < 0.28f && match.GetBall().lastHitter == 1);
        match.Step(1.0f / 60.0f, p1, p2, events);
        if (match.GetRallyCount() >= 2) {
            p1Returned = true;
            break;
        }
    }
    REQUIRE(p1Returned);
    std::cout << "[PASS] TestTennisServeRallyAndScoring\n";
}

static void TestBowlingPinPhysicsAndScoring() {
    BowlingMatch match;
    std::vector<SportEvent> events;
    SportCommand p1{};
    SportCommand p2{};

    // P1 throws a powerful dead-center pocket ball; P2 aims far right into the gutter
    for (int f = 0; f < 50; ++f) {
        p1.moveX = 0.0f;
        p2.moveX = 1.0f;
        p2.moveY = -1.0f;
        match.Step(1.0f / 60.0f, p1, p2, events);
    }
    p2.moveX = 0.0f;
    p2.moveY = 0.0f;

    // Lock aim -> enter Power phase
    p1.action1Pressed = true;
    p2.action1Pressed = true;
    match.Step(1.0f / 60.0f, p1, p2, events);
    REQUIRE(match.GetLanes()[0].phase == BowlingPhase::Power);
    REQUIRE(match.GetLanes()[1].phase == BowlingPhase::Power);
    p1.action1Pressed = false;
    p2.action1Pressed = false;

    // Charge power close to max
    for (int f = 0; f < 30; ++f) {
        match.Step(1.0f / 60.0f, p1, p2, events);
    }

    // Launch!
    p1.action1Pressed = true;
    p2.action1Pressed = true;
    match.Step(1.0f / 60.0f, p1, p2, events);
    REQUIRE(match.GetLanes()[0].phase == BowlingPhase::Rolling);
    p1.action1Pressed = false;
    p2.action1Pressed = false;

    bool p1HitPins = false;
    bool p2Guttered = false;
    for (int f = 0; f < 240; ++f) {
        events.clear();
        match.Step(1.0f / 60.0f, p1, p2, events);
        for (const auto& ev : events) {
            if (ev.player == 0 && (ev.type == SportSfxEvent::PinHit || ev.type == SportSfxEvent::Strike)) {
                p1HitPins = true;
            }
            if (ev.player == 1 && ev.type == SportSfxEvent::Gutter) {
                p2Guttered = true;
            }
        }
    }
    REQUIRE(p1HitPins);
    REQUIRE(p2Guttered);
    REQUIRE(match.GetLanes()[0].frames[0].roll1 >= 5);
    REQUIRE(match.GetLanes()[1].frames[0].roll1 == 0);
    std::cout << "[PASS] TestBowlingPinPhysicsAndScoring\n";
}

static void TestArcheryBullseyeAndRounds() {
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.0f, 0.0f) == 10);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.10f, 0.05f) == 10);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.22f, 0.0f) == 8);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.36f, 0.0f) == 6);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.52f, 0.0f) == 4);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.70f, 0.0f) == 2);
    REQUIRE(ArcheryMatch::EvaluateTargetScore(0.85f, 0.0f) == 0);

    ArcheryMatch match;
    std::vector<SportEvent> events;
    REQUIRE(match.GetRound() == 1);

    for (int r = 1; r <= ArcheryMatch::kTotalRounds; ++r) {
        REQUIRE(match.GetRound() == r);
        SportCommand p1{};
        SportCommand p2{};

        p1.action1Pressed = true;
        p1.action1Down = true;
        p2.action1Pressed = true;
        p2.action1Down = true;
        match.Step(1.0f / 60.0f, p1, p2, events);

        p1.action1Pressed = false;
        p2.action1Pressed = false;
        for (int f = 0; f < 55; ++f) {
            const auto& a0 = match.GetArchers()[0];
            const auto& a1 = match.GetArchers()[1];
            p1.moveX = (match.GetTargetX() - a0.aimX > 0.01f) ? 1.0f : -1.0f;
            p1.moveY = (match.GetTargetY() - a0.aimY > 0.01f) ? 1.0f : -1.0f;
            p2.moveX = (match.GetTargetX() - a1.aimX > 0.01f) ? 1.0f : -1.0f;
            p2.moveY = (match.GetTargetY() - a1.aimY > 0.01f) ? 1.0f : -1.0f;
            match.Step(1.0f / 60.0f, p1, p2, events);
        }

        p1.action1Down = false;
        p2.action1Down = false;
        p1.moveX = p1.moveY = p2.moveX = p2.moveY = 0.0f;

        for (int f = 0; f < 150; ++f) {
            match.Step(1.0f / 60.0f, p1, p2, events);
            if (match.IsFinished() || match.GetRound() > r) {
                break;
            }
        }
    }

    REQUIRE(match.IsFinished());
    REQUIRE(match.GetArchers()[0].totalScore > 0);
    REQUIRE(match.GetArchers()[1].totalScore > 0);
    std::cout << "[PASS] TestArcheryBullseyeAndRounds\n";
}

static void TestTennisNoAccidentalOutsAndBowlingCurves() {
    // 1. Tennis: Aggressive net-position normal, lob, and angled shots NEVER go OUT!
    {
        TennisMatch match;
        std::vector<SportEvent> events;
        SportCommand p1{}, p2{};
        // P1 walks forward toward net & aims full down-angle on serve and lob return
        p1.moveX = 1.0f;
        p1.moveY = 1.0f;
        for (int f = 0; f < 40; ++f) match.Step(1.0f / 60.0f, p1, p2, events);

        p1.action2Pressed = true; // High lob serve from near the net!
        match.Step(1.0f / 60.0f, p1, p2, events);
        p1.action2Pressed = false;
        p1.moveX = 0.0f;
        p1.moveY = 0.0f;

        bool sawOut = false;
        bool sawBounceIn = false;
        for (int f = 0; f < 220; ++f) {
            events.clear();
            match.Step(1.0f / 60.0f, p1, p2, events);
            for (const auto& ev : events) {
                if (ev.type == SportSfxEvent::Bounce && match.GetBall().x > 0.50f && match.GetBall().x < 0.98f &&
                    match.GetBall().y > 0.05f && match.GetBall().y < 0.95f) {
                    sawBounceIn = true;
                }
                if (ev.callout.find("OUT!") != std::string::npos) {
                    sawOut = true;
                }
            }
            if (sawBounceIn || sawOut) break;
        }
        REQUIRE(sawBounceIn);
        REQUIRE(!sawOut);
    }

    // 2. Bowling: Bending curve with A/D during Power phase + mid-roll spin steering curves laterally!
    {
        BowlingMatch match;
        std::vector<SportEvent> events;
        SportCommand p1{}, p2{};

        // P1 starts left (-0.30) and curves RIGHT during Power phase with moveX = +1.0!
        p1.moveX = -1.0f;
        for (int f = 0; f < 24; ++f) match.Step(1.0f / 60.0f, p1, p2, events);
        p1.moveX = 0.0f;
        float startAimX = match.GetLanes()[0].aimX;
        REQUIRE(startAimX < -0.20f);

        // Enter Power phase & bend hook curve RIGHT using moveX = +1.0
        p1.action1Pressed = true;
        match.Step(1.0f / 60.0f, p1, p2, events);
        p1.action1Pressed = false;
        p1.moveX = 1.0f;
        for (int f = 0; f < 25; ++f) match.Step(1.0f / 60.0f, p1, p2, events);
        REQUIRE(match.GetLanes()[0].spin > 0.45f);

        // Launch curved ball and add slight mid-roll steering!
        p1.action1Pressed = true;
        match.Step(1.0f / 60.0f, p1, p2, events);
        p1.action1Pressed = false;
        p1.moveX = 0.5f;
        for (int f = 0; f < 40; ++f) match.Step(1.0f / 60.0f, p1, p2, events);
        REQUIRE(match.GetLanes()[0].ballX > startAimX + 0.18f);
    }

    std::cout << "[PASS] TestTennisNoAccidentalOutsAndBowlingCurves\n";
}

int main() {
    TestTennisServeRallyAndScoring();
    TestBowlingPinPhysicsAndScoring();
    TestArcheryBullseyeAndRounds();
    TestTennisNoAccidentalOutsAndBowlingCurves();
    std::cout << "ALL SPORT WII-GAMES TESTS PASSED!\n";
    return 0;
}
