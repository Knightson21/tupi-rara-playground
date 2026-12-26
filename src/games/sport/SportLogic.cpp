#include "games/sport/SportLogic.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp::sport {

namespace {

constexpr float kPi = 3.14159265358979323846f;

float ClampF(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

} // namespace

// ============================================================================
// 1. TENIS TAMAN
// ============================================================================
TennisMatch::TennisMatch() {
    Reset();
}

void TennisMatch::Reset() {
    players_[0] = TennisPlayer{};
    players_[0].x = 0.14f;
    players_[0].y = 0.50f;
    players_[0].swingRightHand = true;

    players_[1] = TennisPlayer{};
    players_[1].x = 0.86f;
    players_[1].y = 0.50f;
    players_[1].swingRightHand = false;

    server_ = 0;
    rallyCount_ = 0;
    bestRally_ = 0;
    pointPauseTimer_ = 0.0f;
    bannerText_.clear();
    finished_ = false;
    winner_ = -1;
    PrepareServe(server_);
}

void TennisMatch::SetupDemoShowcase() {
    Reset();
    players_[0].score = 4;
    players_[1].score = 3;
    players_[0].x = 0.20f;
    players_[0].y = 0.46f;
    players_[0].swingTimer = 0.20f;
    players_[0].hitFlash = 0.35f;
    players_[1].x = 0.80f;
    players_[1].y = 0.56f;
    serving_ = false;
    rallyCount_ = 6;
    bestRally_ = 6;
    ball_.x = 0.26f;
    ball_.y = 0.46f;
    ball_.z = 0.22f;
    ball_.vx = 0.64f;
    ball_.vy = 0.14f;
    ball_.vz = 0.36f;
    ball_.lastHitter = 0;
    ball_.isSmash = true;
    ball_.inPlay = true;
    bannerText_ = "SMASH KILAT!!";
}

void TennisMatch::PrepareServe(int serverIdx) {
    server_ = serverIdx;
    serving_ = true;
    serveBobTime_ = 0.0f;
    rallyCount_ = 0;

    players_[0].x = 0.14f;
    players_[0].y = 0.52f;
    players_[0].swingTimer = 0.0f;
    players_[0].swingCooldown = 0.0f;

    players_[1].x = 0.86f;
    players_[1].y = 0.48f;
    players_[1].swingTimer = 0.0f;
    players_[1].swingCooldown = 0.0f;

    ball_ = TennisBall{};
    ball_.x = (server_ == 0) ? (players_[0].x + 0.055f) : (players_[1].x - 0.055f);
    ball_.y = players_[server_].y;
    ball_.z = 0.22f;
    ball_.lastHitter = server_;
    ball_.inPlay = false;
}

void TennisMatch::AwardPoint(int scorerIdx, const char* reason, std::vector<SportEvent>& events) {
    players_[scorerIdx].score++;
    pointPauseTimer_ = 1.35f;
    ball_.inPlay = false;

    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s  -  POIN %s!", reason, (scorerIdx == 0) ? "TUPI" : "RARA");
    bannerText_ = buf;

    SportEvent ev;
    ev.type = SportSfxEvent::Score;
    ev.player = scorerIdx;
    ev.x = ball_.x;
    ev.y = ball_.y;
    ev.callout = bannerText_;
    events.push_back(ev);

    int s0 = players_[0].score;
    int s1 = players_[1].score;
    bool reachedWin = ((s0 >= kTargetScore || s1 >= kTargetScore) && std::abs(s0 - s1) >= 2) ||
                      (s0 >= kMaxCapScore || s1 >= kMaxCapScore);
    if (reachedWin) {
        finished_ = true;
        winner_ = (s0 > s1) ? 0 : 1;
        SportEvent winEv;
        winEv.type = SportSfxEvent::MatchWin;
        winEv.player = winner_;
        winEv.callout = (winner_ == 0) ? "JUARA TENIS: TUPI!" : "JUARA TENIS: RARA!";
        events.push_back(winEv);
    } else {
        server_ = 1 - server_;
    }
}

void TennisMatch::Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events) {
    if (finished_) {
        return;
    }

    const std::array<SportCommand, 2> cmds{p1, p2};

    for (int i = 0; i < 2; ++i) {
        auto& pl = players_[i];
        if (pl.swingTimer > 0.0f) pl.swingTimer = std::max(0.0f, pl.swingTimer - dt);
        if (pl.swingCooldown > 0.0f) pl.swingCooldown = std::max(0.0f, pl.swingCooldown - dt);
        if (pl.hitFlash > 0.0f) pl.hitFlash = std::max(0.0f, pl.hitFlash - dt);
    }

    if (pointPauseTimer_ > 0.0f) {
        pointPauseTimer_ -= dt;
        if (pointPauseTimer_ <= 0.0f) {
            pointPauseTimer_ = 0.0f;
            bannerText_.clear();
            PrepareServe(server_);
        }
        return;
    }

    // Player movement on their respective court halves (snappy Wii-Sports arcade movement!)
    constexpr float kSpeedX = 0.60f;
    constexpr float kSpeedY = 0.90f;
    for (int i = 0; i < 2; ++i) {
        auto& pl = players_[i];
        const auto& c = cmds[i];
        pl.x += c.moveX * kSpeedX * dt;
        pl.y += c.moveY * kSpeedY * dt;
        if (i == 0) {
            pl.x = ClampF(pl.x, 0.05f, 0.43f);
        } else {
            pl.x = ClampF(pl.x, 0.57f, 0.95f);
        }
        pl.y = ClampF(pl.y, 0.10f, 0.90f);
    }

    constexpr float kGravity = 1.38f;
    // Exact ballistic shot solver: guarantees every serve, normal return, smash & lob
    // arcs gracefully over the net and lands cleanly INSIDE the opponent's court!
    auto launchBallisticShot = [&](int hitterIdx, float targetX, float targetY, float baseFlightT, float minNetZ) {
        float flightT = baseFlightT;
        float vx = 0.0f;
        float vy = 0.0f;
        float vz = 0.0f;
        for (int iter = 0; iter < 4; ++iter) {
            vx = (targetX - ball_.x) / flightT;
            vy = (targetY - ball_.y) / flightT;
            vz = (0.5f * kGravity * flightT * flightT - ball_.z) / flightT;
            if (std::fabs(vx) > 0.001f) {
                float tNet = (0.50f - ball_.x) / vx;
                if (tNet > 0.0f && tNet < flightT) {
                    float zNet = ball_.z + vz * tNet - 0.5f * kGravity * tNet * tNet;
                    if (zNet < minNetZ) {
                        flightT += 0.10f;
                        continue;
                    }
                }
            }
            break;
        }
        ball_.vx = vx;
        ball_.vy = vy;
        ball_.vz = vz;
        ball_.lastHitter = hitterIdx;
        ball_.bouncesOnSide = 0;
    };

    // Serve phase
    if (serving_) {
        serveBobTime_ += dt;
        const auto& srvPl = players_[server_];
        const auto& srvCmd = cmds[server_];
        ball_.x = (server_ == 0) ? (srvPl.x + 0.055f) : (srvPl.x - 0.055f);
        ball_.y = srvPl.y;
        ball_.z = 0.22f + std::sin(serveBobTime_ * 4.4f) * 0.05f;

        if (srvCmd.action1Pressed || srvCmd.action2Pressed) {
            bool lobServe = srvCmd.action2Pressed;
            serving_ = false;
            ball_.inPlay = true;
            ball_.isSmash = false;
            ball_.isLob = lobServe;

            float targetX = (server_ == 0)
                ? ClampF(0.76f + srvCmd.moveX * 0.08f, 0.64f, 0.88f)
                : ClampF(0.24f + srvCmd.moveX * 0.08f, 0.12f, 0.36f);
            float targetY = ClampF(0.50f + srvCmd.moveY * 0.28f, 0.18f, 0.82f);
            float flightT = lobServe ? 1.38f : 1.02f;
            launchBallisticShot(server_, targetX, targetY, flightT, lobServe ? 0.34f : 0.14f);

            players_[server_].swingTimer = 0.30f;
            players_[server_].swingCooldown = 0.22f;
            players_[server_].swingIsLob = lobServe;
            players_[server_].hitFlash = 0.20f;
            rallyCount_ = 1;
            bestRally_ = std::max(bestRally_, rallyCount_);

            SportEvent ev;
            ev.type = SportSfxEvent::Hit;
            ev.player = server_;
            ev.x = ball_.x;
            ev.y = ball_.y;
            ev.callout = lobServe ? "SERVIS LOB!" : "SERVIS!";
            events.push_back(ev);
        }
        return;
    }

    // Trigger swings during rally (generous 0.30s active window!)
    for (int i = 0; i < 2; ++i) {
        auto& pl = players_[i];
        const auto& c = cmds[i];
        if (pl.swingCooldown <= 0.0f && (c.action1Pressed || c.action2Pressed)) {
            pl.swingTimer = 0.30f;
            pl.swingCooldown = 0.22f;
            pl.swingIsLob = c.action2Pressed;
            pl.swingRightHand = (ball_.y >= pl.y);
        }
    }

    // Ball motion & floatier arcade gravity
    float prevX = ball_.x;
    ball_.x += ball_.vx * dt;
    ball_.y += ball_.vy * dt;
    ball_.z += ball_.vz * dt;
    ball_.vz -= kGravity * dt;

    // Reset side bounce counter when ball crosses net
    if ((prevX < 0.50f && ball_.x >= 0.50f) || (prevX > 0.50f && ball_.x <= 0.50f)) {
        ball_.bouncesOnSide = 0;
        if (ball_.z < 0.015f) {
            // Only ground-skimming misfires catch the net
            AwardPoint(1 - ball_.lastHitter, "KENA NET!", events);
            return;
        } else if (ball_.z < 0.09f) {
            // Exciting net cord lift!
            ball_.vz = std::max(ball_.vz, 0.24f);
            ball_.vx *= 0.92f;
        }
    }

    // Check racket hit contact for both players during generous active swing window
    for (int i = 0; i < 2; ++i) {
        auto& pl = players_[i];
        if (pl.swingTimer <= 0.02f || ball_.lastHitter == i) {
            continue;
        }
        // Allow hitting anywhere on your half (plus generous net volley reach)
        bool onMyHalf = (i == 0) ? (ball_.x <= 0.56f) : (ball_.x >= 0.44f);
        if (!onMyHalf) continue;

        float dx = ball_.x - pl.x;
        float dy = ball_.y - pl.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (std::fabs(dx) <= 0.195f && std::fabs(dy) <= 0.235f && ball_.z <= 0.72f) {
            const auto& c = cmds[i];
            bool isLob = pl.swingIsLob;
            bool isSmash = (!isLob && dist <= 0.12f && ball_.z >= 0.08f && ball_.z <= 0.46f);

            float speedBoost = 1.0f + std::min(rallyCount_, 8) * 0.022f;
            // Directional court targeting: Left/Right controls depth (drop shot vs deep), Up/Down controls cross-court angle!
            float depthShift = (i == 0) ? (c.moveX * 0.11f) : (-c.moveX * 0.11f);
            float baseTargetX = (i == 0) ? (isSmash ? 0.80f : (isLob ? 0.84f : 0.77f))
                                         : (isSmash ? 0.20f : (isLob ? 0.16f : 0.23f));
            float targetX = (i == 0) ? ClampF(baseTargetX + depthShift, 0.62f, 0.90f)
                                     : ClampF(baseTargetX - depthShift, 0.10f, 0.38f);
            float targetY = ClampF(0.50f + c.moveY * 0.34f, 0.14f, 0.86f);

            float distX = std::max(0.24f, std::fabs(targetX - ball_.x));
            float baseFlightT = 0.95f;
            float minNetZ = 0.14f;
            if (isSmash) {
                baseFlightT = ClampF((distX / 0.92f) / speedBoost, 0.56f, 0.82f);
                minNetZ = 0.12f;
            } else if (isLob) {
                baseFlightT = ClampF(distX / 0.46f, 1.22f, 1.50f);
                minNetZ = 0.38f;
            } else {
                baseFlightT = ClampF((distX / 0.70f) / speedBoost, 0.76f, 1.08f);
                minNetZ = 0.16f;
            }

            launchBallisticShot(i, targetX, targetY, baseFlightT, minNetZ);
            ball_.isSmash = isSmash;
            ball_.isLob = isLob;
            pl.hitFlash = isSmash ? 0.36f : 0.20f;
            rallyCount_++;
            bestRally_ = std::max(bestRally_, rallyCount_);

            SportEvent ev;
            ev.type = isSmash ? SportSfxEvent::Smash : SportSfxEvent::Hit;
            ev.player = i;
            ev.x = ball_.x;
            ev.y = ball_.y;
            ev.value = rallyCount_;
            if (isSmash) {
                ev.callout = "SMASH KILAT!!";
                bannerText_ = "SMASH KILAT!!";
            } else if (isLob) {
                ev.callout = "LOB TINGGI!";
            }
            events.push_back(ev);
            break;
        }
    }

    // Ground bounce check (forgiving outer court lines so rallies keep flowing!)
    if (ball_.z <= 0.0f) {
        ball_.z = 0.0f;
        ball_.vz = std::fabs(ball_.vz) * 0.72f;
        if (ball_.vz < 0.20f) ball_.vz = 0.20f;
        ball_.bouncesOnSide++;
        ball_.isSmash = false;

        SportEvent bEv;
        bEv.type = SportSfxEvent::Bounce;
        bEv.x = ball_.x;
        bEv.y = ball_.y;
        events.push_back(bEv);

        bool outBounds = (ball_.y < 0.03f || ball_.y > 0.97f || ball_.x < -0.02f || ball_.x > 1.02f);
        if (ball_.bouncesOnSide == 1 && outBounds) {
            AwardPoint(1 - ball_.lastHitter, "OUT!", events);
            return;
        }
        if (ball_.bouncesOnSide >= 2) {
            int receiverSide = (ball_.x < 0.50f) ? 0 : 1;
            AwardPoint(1 - receiverSide, (rallyCount_ <= 1) ? "ACE!" : "MASUK!", events);
            return;
        }
    }

    // Far out-of-bounds backwall safety
    if (ball_.x < -0.10f || ball_.x > 1.10f || ball_.y < -0.18f || ball_.y > 1.18f) {
        if (ball_.bouncesOnSide >= 1) {
            int receiverSide = (ball_.x < 0.50f) ? 0 : 1;
            AwardPoint(1 - receiverSide, "POIN BERSIH!", events);
        } else {
            AwardPoint(1 - ball_.lastHitter, "OUT!", events);
        }
    }
}

// ============================================================================
// 2. BOLING CERIA (Simultaneous Dual-Lane 10-Pin Bowling)
// ============================================================================
BowlingMatch::BowlingMatch() {
    Reset();
}

void BowlingMatch::Reset() {
    for (int i = 0; i < 2; ++i) {
        lanes_[i] = BowlingLane{};
        ResetPins(lanes_[i]);
    }
    finished_ = false;
    winner_ = -1;
}

void BowlingMatch::SetupDemoShowcase() {
    Reset();
    // Tupi mid-roll smashing right into the 1-3 pocket!
    lanes_[0].currentFrame = 2;
    lanes_[0].frames[0] = {10, 0, 20, true, false, true};
    lanes_[0].frames[1] = {7, 3, 15, false, true, true};
    lanes_[0].totalScore = 35;
    lanes_[0].phase = BowlingPhase::Rolling;
    lanes_[0].ballActive = true;
    lanes_[0].ballX = 0.04f;
    lanes_[0].ballY = 0.42f;
    lanes_[0].ballVx = -0.04f;
    lanes_[0].ballVy = 0.92f;
    lanes_[0].callout = "STRIKE!!";
    lanes_[0].calloutTimer = 1.6f;

    // Rara aiming with dramatic sweeping hook curve into the 1-3 pocket!
    lanes_[1].currentFrame = 2;
    lanes_[1].frames[0] = {8, 2, 15, false, true, true};
    lanes_[1].frames[1] = {10, 0, 20, true, false, true};
    lanes_[1].totalScore = 35;
    lanes_[1].phase = BowlingPhase::Power;
    lanes_[1].aimX = -0.48f;
    lanes_[1].spin = 0.76f;
    lanes_[1].power = 0.88f;
    lanes_[1].ballX = lanes_[1].aimX;
    lanes_[1].ballY = 0.10f;
}

void BowlingMatch::ResetPins(BowlingLane& lane) {
    // Classic 10-pin triangle (1, 2, 3, 4 rows) centered on lane x=0
    constexpr float kStartY = 0.79f;
    constexpr float kRowDy = 0.052f;
    constexpr float kColDx = 0.165f;
    int idx = 0;
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col <= row; ++col) {
            BowlingPin pin;
            pin.x = (static_cast<float>(col) - static_cast<float>(row) * 0.5f) * kColDx;
            pin.y = kStartY + static_cast<float>(row) * kRowDy;
            pin.standing = true;
            lane.pins[idx++] = pin;
        }
    }
}

int BowlingMatch::CountStandingPins(const BowlingLane& lane) const {
    int count = 0;
    for (const auto& p : lane.pins) {
        if (p.standing) ++count;
    }
    return count;
}

void BowlingMatch::Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events) {
    if (finished_) {
        return;
    }

    UpdateLane(0, lanes_[0], p1, dt, events);
    UpdateLane(1, lanes_[1], p2, dt, events);

    if (lanes_[0].phase == BowlingPhase::Done && lanes_[1].phase == BowlingPhase::Done) {
        finished_ = true;
        if (lanes_[0].totalScore > lanes_[1].totalScore) winner_ = 0;
        else if (lanes_[1].totalScore > lanes_[0].totalScore) winner_ = 1;
        else winner_ = -1;

        SportEvent ev;
        ev.type = SportSfxEvent::MatchWin;
        ev.player = winner_;
        ev.callout = (winner_ == 0) ? "JUARA BOLING: TUPI!" : (winner_ == 1 ? "JUARA BOLING: RARA!" : "BOLING SERI!");
        events.push_back(ev);
    }
}

void BowlingMatch::UpdateLane(int idx, BowlingLane& lane, const SportCommand& cmd, float dt, std::vector<SportEvent>& events) {
    if (lane.calloutTimer > 0.0f) {
        lane.calloutTimer = std::max(0.0f, lane.calloutTimer - dt);
    }

    if (lane.phase == BowlingPhase::Done) {
        return;
    }

    if (lane.phase == BowlingPhase::Aim) {
        lane.aimX = ClampF(lane.aimX + cmd.moveX * 0.85f * dt, -0.68f, 0.68f);
        // Up/Down adjusts spin hook cleanly
        lane.spin = ClampF(lane.spin - cmd.moveY * 1.45f * dt, -1.0f, 1.0f);
        // Action 2 (G/L/[Kotak]) quick-cycles: Straight -> Right Hook -> Left Hook!
        if (cmd.action2Pressed) {
            if (std::fabs(lane.spin) < 0.15f) lane.spin = 0.72f;
            else if (lane.spin > 0.0f) lane.spin = -0.72f;
            else lane.spin = 0.0f;
        }
        lane.ballX = lane.aimX;
        lane.ballY = 0.09f;
        lane.ballActive = false;
        lane.inGutter = false;

        if (cmd.action1Pressed) {
            lane.phase = BowlingPhase::Power;
            lane.power = 0.42f;
            lane.powerDir = 1.0f;
        }
        return;
    }

    if (lane.phase == BowlingPhase::Power) {
        // Smoother, easier-to-time Wii power gauge
        lane.power += lane.powerDir * 0.78f * dt;
        if (lane.power >= 1.0f) {
            lane.power = 1.0f;
            lane.powerDir = -1.0f;
        } else if (lane.power <= 0.35f) {
            lane.power = 0.35f;
            lane.powerDir = 1.0f;
        }

        // Intuitive Wii-Bowling curve aiming during Power phase: Left/Right (or Up/Down) bends the hook arrow live!
        float curveInput = (std::fabs(cmd.moveX) > 0.08f) ? cmd.moveX : (-cmd.moveY);
        lane.spin = ClampF(lane.spin + curveInput * 1.55f * dt, -1.0f, 1.0f);
        if (cmd.action2Pressed) {
            if (std::fabs(lane.spin) < 0.15f) lane.spin = 0.72f;
            else if (lane.spin > 0.0f) lane.spin = -0.72f;
            else lane.spin = 0.0f;
        }

        if (cmd.action1Pressed) {
            lane.phase = BowlingPhase::Rolling;
            lane.ballActive = true;
            lane.ballX = lane.aimX;
            lane.ballY = 0.10f;
            lane.ballVx = lane.spin * 0.36f;
            lane.ballVy = 0.78f + lane.power * 0.50f;
            lane.inGutter = false;
            lane.pinsAtRollStart = CountStandingPins(lane);

            SportEvent ev;
            ev.type = SportSfxEvent::Throw;
            ev.player = idx;
            ev.x = lane.ballX;
            ev.y = lane.ballY;
            events.push_back(ev);
        }
        return;
    }

    // Update scattered pins in both Rolling & Settling phases
    auto stepPins = [&](bool allowBallHit) {
        // Generous Wii-Sports strike pocket & domino chain radii!
        constexpr float kBallR = 0.142f;
        constexpr float kPinR = 0.064f;
        bool anyNewHit = false;

        if (allowBallHit && lane.ballActive && !lane.inGutter) {
            for (auto& pin : lane.pins) {
                if (!pin.standing) continue;
                float dx = pin.x - lane.ballX;
                float dy = pin.y - lane.ballY;
                float dist = std::sqrt(dx * dx + dy * dy);
                float minDist = kBallR + kPinR;
                if (dist < minDist) {
                    float nx = (dist > 0.0001f) ? (dx / dist) : 0.0f;
                    float ny = (dist > 0.0001f) ? (dy / dist) : 1.0f;
                    pin.standing = false;
                    float speed = std::sqrt(lane.ballVx * lane.ballVx + lane.ballVy * lane.ballVy);
                    pin.vx = nx * speed * 1.24f + lane.ballVx * 0.55f + (nx >= 0.0f ? 0.16f : -0.16f);
                    pin.vy = ny * speed * 1.32f + 0.38f;
                    pin.fallDir = (nx >= 0.0f) ? 1.0f : -1.0f;
                    lane.ballVx -= nx * 0.045f;
                    lane.ballVy *= 0.96f;
                    anyNewHit = true;
                }
            }
        }

        // Pin-to-pin chain domino collisions!
        for (int a = 0; a < BowlingLane::kPinCount; ++a) {
            auto& pa = lane.pins[a];
            if (pa.standing) continue;

            pa.x += pa.vx * dt;
            pa.y += pa.vy * dt;
            pa.vx *= std::max(0.0f, 1.0f - 2.0f * dt);
            pa.vy *= std::max(0.0f, 1.0f - 2.0f * dt);
            pa.fallAngle = ClampF(pa.fallAngle + pa.fallDir * 280.0f * dt, -92.0f, 92.0f);

            float speedA = std::sqrt(pa.vx * pa.vx + pa.vy * pa.vy);
            if (speedA < 0.10f) continue;

            for (int b = 0; b < BowlingLane::kPinCount; ++b) {
                if (a == b || !lane.pins[b].standing) continue;
                auto& pb = lane.pins[b];
                float dx = pb.x - pa.x;
                float dy = pb.y - pa.y;
                float dist = std::sqrt(dx * dx + dy * dy);
                if (dist < kPinR * 2.75f) {
                    float nx = (dist > 0.0001f) ? (dx / dist) : 0.0f;
                    float ny = (dist > 0.0001f) ? (dy / dist) : 1.0f;
                    pb.standing = false;
                    pb.vx = nx * speedA * 1.02f + pa.vx * 0.38f;
                    pb.vy = ny * speedA * 1.02f + pa.vy * 0.38f;
                    pb.fallDir = (nx >= 0.0f) ? 1.0f : -1.0f;
                    anyNewHit = true;
                }
            }
        }

        if (anyNewHit) {
            SportEvent ev;
            ev.type = SportSfxEvent::PinHit;
            ev.player = idx;
            ev.x = lane.ballX;
            ev.y = lane.ballY;
            events.push_back(ev);
        }
    };

    if (lane.phase == BowlingPhase::Rolling) {
        if (!lane.inGutter) {
            if (lane.ballY > 0.16f) {
                lane.ballVx += lane.spin * 1.95f * dt;
                // Fun responsive mid-roll after-touch spin steering with Left/Right!
                if (lane.ballY < 0.76f && std::fabs(cmd.moveX) > 0.08f) {
                    lane.ballVx += cmd.moveX * 1.25f * dt;
                }
            }
            lane.ballX += lane.ballVx * dt;
            lane.ballY += lane.ballVy * dt;
            lane.ballSpinAngle += (lane.ballVy * 12.0f + std::fabs(lane.ballVx) * 8.0f) * dt;

            if (std::fabs(lane.ballX) > 0.79f && lane.ballY < 0.78f) {
                lane.inGutter = true;
                lane.ballX = (lane.ballX > 0.0f) ? 0.88f : -0.88f;
                lane.ballVx = 0.0f;
                lane.callout = "GUTTER!";
                lane.calloutTimer = 1.2f;

                SportEvent ev;
                ev.type = SportSfxEvent::Gutter;
                ev.player = idx;
                ev.x = lane.ballX;
                ev.y = lane.ballY;
                ev.callout = "GUTTER!";
                events.push_back(ev);
            }
        } else {
            lane.ballY += lane.ballVy * dt;
        }

        stepPins(true);

        if (lane.ballY >= 1.06f) {
            lane.ballActive = false;
            lane.phase = BowlingPhase::Settling;
            lane.settleTimer = 0.95f;
        }
        return;
    }

    if (lane.phase == BowlingPhase::Settling) {
        stepPins(false);
        lane.settleTimer -= dt;
        if (lane.settleTimer <= 0.0f) {
            int remaining = CountStandingPins(lane);
            int knockedThisRoll = std::max(0, lane.pinsAtRollStart - remaining);
            auto& fr = lane.frames[lane.currentFrame];

            if (lane.rollInFrame == 0) {
                fr.roll1 = knockedThisRoll;
                if (remaining == 0) {
                    // STRIKE! (+10 bonus!)
                    fr.roll2 = 0;
                    fr.isStrike = true;
                    fr.frameScore = 10 + 10;
                    fr.completed = true;
                    lane.totalScore += fr.frameScore;
                    lane.callout = "STRIKE!! +20";
                    lane.calloutTimer = 1.55f;

                    SportEvent ev;
                    ev.type = SportSfxEvent::Strike;
                    ev.player = idx;
                    ev.value = 20;
                    ev.callout = "STRIKE!!";
                    events.push_back(ev);

                    lane.currentFrame++;
                    lane.rollInFrame = 0;
                    if (lane.currentFrame >= BowlingLane::kTotalFrames) {
                        lane.phase = BowlingPhase::Done;
                    } else {
                        ResetPins(lane);
                        lane.phase = BowlingPhase::Aim;
                    }
                } else {
                    // Proceed to Roll 2 with remaining standing pins
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), "+%d PIN!", knockedThisRoll);
                    lane.callout = (knockedThisRoll == 0 && lane.inGutter) ? "GUTTER!" : buf;
                    lane.calloutTimer = 1.05f;
                    lane.rollInFrame = 1;
                    // Remove knocked pins off the deck cleanly
                    for (auto& pin : lane.pins) {
                        if (!pin.standing) {
                            pin.x = 5.0f;
                            pin.y = 5.0f;
                        }
                    }
                    lane.phase = BowlingPhase::Aim;
                }
            } else {
                fr.roll2 = knockedThisRoll;
                fr.completed = true;
                if (remaining == 0) {
                    fr.isSpare = true;
                    fr.frameScore = 10 + 5; // SPARE bonus!
                    lane.totalScore += fr.frameScore;
                    lane.callout = "SPARE!! +15";
                    lane.calloutTimer = 1.55f;

                    SportEvent ev;
                    ev.type = SportSfxEvent::Spare;
                    ev.player = idx;
                    ev.value = 15;
                    ev.callout = "SPARE!!";
                    events.push_back(ev);
                } else {
                    fr.frameScore = fr.roll1 + fr.roll2;
                    lane.totalScore += fr.frameScore;
                    char buf[32];
                    std::snprintf(buf, sizeof(buf), "FRAME: +%d", fr.frameScore);
                    lane.callout = buf;
                    lane.calloutTimer = 1.15f;
                }

                lane.currentFrame++;
                lane.rollInFrame = 0;
                if (lane.currentFrame >= BowlingLane::kTotalFrames) {
                    lane.phase = BowlingPhase::Done;
                } else {
                    ResetPins(lane);
                    lane.phase = BowlingPhase::Aim;
                }
            }
        }
    }
}

// ============================================================================
// 3. PANAHAN TARGET (Wii Sports Resort Simultaneous 2P Archery)
// ============================================================================
ArcheryMatch::ArcheryMatch() {
    Reset();
}

void ArcheryMatch::Reset() {
    archers_[0] = ArcherSlot{};
    archers_[1] = ArcherSlot{};
    archers_[0].swayPhase = 0.0f;
    archers_[1].swayPhase = 1.7f;
    round_ = 1;
    roundPauseTimer_ = 0.0f;
    targetMotionTime_ = 0.0f;
    finished_ = false;
    winner_ = -1;
    SetupRound(1);
}

void ArcheryMatch::SetupDemoShowcase() {
    Reset();
    SetupRound(3);
    archers_[0].totalScore = 18;
    archers_[1].totalScore = 16;
    archers_[0].stuckArrows = {{0.04f, -0.03f, 10, 1}, {-0.18f, 0.12f, 8, 2}};
    archers_[1].stuckArrows = {{-0.15f, -0.10f, 8, 1}, {0.20f, 0.08f, 8, 2}};
    archers_[0].state = ArcherState::Drawing;
    archers_[0].aimX = -0.10f;
    archers_[0].aimY = -0.06f;
    archers_[0].drawProgress = 0.86f;
    archers_[1].state = ArcherState::Landed;
    archers_[1].lastShotScore = 10;
    archers_[1].totalScore = 26;
    archers_[1].stuckArrows.push_back({0.02f, 0.04f, 10, 3});
    archers_[1].callout = "BULLSEYE 10!!";
    archers_[1].calloutTimer = 1.5f;
}

int ArcheryMatch::EvaluateTargetScore(float dx, float dy) {
    float dist = std::sqrt(dx * dx + dy * dy);
    if (dist <= 0.16f) return 10;
    if (dist <= 0.31f) return 8;
    if (dist <= 0.47f) return 6;
    if (dist <= 0.63f) return 4;
    if (dist <= 0.80f) return 2;
    return 0;
}

void ArcheryMatch::SetupRound(int roundNumber) {
    round_ = roundNumber;
    targetMotionTime_ = 0.0f;
    targetX_ = 0.0f;
    targetY_ = 0.0f;

    // Friendly progressive breeze table across the 5 rounds (classic Wii Archery fun!)
    static constexpr float kWindTable[kTotalRounds][2] = {
        { 0.00f,  0.00f}, // Round 1: Calm
        { 0.09f, -0.02f}, // Round 2: Soft right breeze
        {-0.14f,  0.04f}, // Round 3: Gentle left-down breeze
        { 0.17f, -0.06f}, // Round 4: Moderate breeze + slow drifting target
        {-0.20f,  0.07f}  // Round 5: Championship breeze + smooth moving target
    };
    int idx = std::clamp(round_ - 1, 0, kTotalRounds - 1);
    windX_ = kWindTable[idx][0];
    windY_ = kWindTable[idx][1];

    for (int i = 0; i < 2; ++i) {
        auto& a = archers_[i];
        a.state = ArcherState::Aiming;
        a.aimX = (i == 0) ? -0.14f : 0.14f;
        a.aimY = 0.08f;
        a.drawProgress = 0.0f;
        a.holdTime = 0.0f;
        a.steadyTimer = 0.0f;
        a.steadyUsedThisRound = false;
        a.arrowFlightT = 0.0f;
    }
}

void ArcheryMatch::ReleaseArrow(int idx, ArcherSlot& a, std::vector<SportEvent>& events) {
    float power = ClampF(a.drawProgress, 0.25f, 1.0f);
    a.state = ArcherState::ArrowInFlight;
    a.arrowStartX = a.aimX;
    a.arrowStartY = a.aimY;
    a.arrowPower = power;
    a.arrowFlightT = 0.0f;

    // Gentle wind drift + light gravity drop inversely scaled by bow draw power
    float windFactor = 0.92f - 0.35f * power;
    float drop = (1.0f - power) * 0.14f;
    a.arrowTargetX = a.aimX + windX_ * windFactor;
    a.arrowTargetY = a.aimY + windY_ * windFactor + drop;

    SportEvent ev;
    ev.type = SportSfxEvent::ArrowRelease;
    ev.player = idx;
    ev.x = a.aimX;
    ev.y = a.aimY;
    events.push_back(ev);
}

void ArcheryMatch::UpdateArcher(int idx, ArcherSlot& a, const SportCommand& cmd, float dt, std::vector<SportEvent>& events) {
    if (a.calloutTimer > 0.0f) {
        a.calloutTimer = std::max(0.0f, a.calloutTimer - dt);
    }
    if (a.steadyTimer > 0.0f) {
        a.steadyTimer = std::max(0.0f, a.steadyTimer - dt);
    }

    if (a.state == ArcherState::Aiming || a.state == ArcherState::Drawing) {
        a.swayPhase += dt * (a.state == ArcherState::Drawing ? 1.45f : 1.85f);
        float swayAmp = (a.steadyTimer > 0.0f) ? 0.012f : ((a.state == ArcherState::Drawing) ? 0.055f : 0.085f);
        float swayX = std::cos(a.swayPhase) * swayAmp * dt;
        float swayY = std::sin(a.swayPhase * 1.45f) * swayAmp * dt;

        float moveSpd = (a.state == ArcherState::Drawing) ? 0.72f : 1.02f;
        a.aimX = ClampF(a.aimX + cmd.moveX * moveSpd * dt + swayX, -0.95f, 0.95f);
        a.aimY = ClampF(a.aimY + cmd.moveY * moveSpd * dt + swayY, -0.95f, 0.95f);

        if (cmd.action2Pressed && !a.steadyUsedThisRound) {
            a.steadyUsedThisRound = true;
            a.steadyTimer = 2.40f;
            a.callout = "FOKUS TENANG!";
            a.calloutTimer = 0.85f;
        }

        if (a.state == ArcherState::Aiming) {
            if (cmd.action1Pressed || cmd.action1Down) {
                a.state = ArcherState::Drawing;
                a.drawProgress = 0.16f;
                a.holdTime = 0.0f;

                SportEvent ev;
                ev.type = SportSfxEvent::BowDraw;
                ev.player = idx;
                events.push_back(ev);
            }
        } else {
            // Drawing bowstring smoothly & quickly
            a.drawProgress = ClampF(a.drawProgress + dt * 1.55f, 0.0f, 1.0f);
            a.holdTime += dt;

            if (!cmd.action1Down) {
                if (a.drawProgress >= 0.25f) {
                    ReleaseArrow(idx, a, events);
                } else {
                    a.state = ArcherState::Aiming;
                    a.drawProgress = 0.0f;
                }
            } else if (a.holdTime >= 4.5f) {
                // Generous arm patience before auto-release!
                ReleaseArrow(idx, a, events);
            }
        }
        return;
    }

    if (a.state == ArcherState::ArrowInFlight) {
        a.arrowFlightT += dt / 0.40f;
        if (a.arrowFlightT >= 1.0f) {
            a.arrowFlightT = 1.0f;
            a.state = ArcherState::Landed;

            float dx = a.arrowTargetX - targetX_;
            float dy = a.arrowTargetY - targetY_;
            int pts = EvaluateTargetScore(dx, dy);
            a.lastShotScore = pts;
            a.totalScore += pts;
            a.stuckArrows.push_back({dx, dy, pts, round_});

            if (pts == 10) {
                a.callout = "BULLSEYE 10!!";
            } else if (pts >= 6) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "TEPAT +%d!", pts);
                a.callout = buf;
            } else if (pts > 0) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "+%d POIN", pts);
                a.callout = buf;
            } else {
                a.callout = "MELESET!";
            }
            a.calloutTimer = 1.4f;

            SportEvent ev;
            ev.type = (pts == 10) ? SportSfxEvent::Bullseye : SportSfxEvent::Hit;
            ev.player = idx;
            ev.x = a.arrowTargetX;
            ev.y = a.arrowTargetY;
            ev.value = pts;
            ev.callout = a.callout;
            events.push_back(ev);
        }
    }
}

void ArcheryMatch::Step(float dt, const SportCommand& p1, const SportCommand& p2, std::vector<SportEvent>& events) {
    if (finished_) {
        return;
    }

    // Gentle moving targets in Rounds 4 and 5!
    if (round_ >= 4 && roundPauseTimer_ <= 0.0f) {
        targetMotionTime_ += dt;
        float ampX = (round_ == 4) ? 0.16f : 0.22f;
        float ampY = (round_ == 4) ? 0.00f : 0.08f;
        float spd = (round_ == 4) ? 0.90f : 1.15f;
        targetX_ = std::sin(targetMotionTime_ * spd) * ampX;
        targetY_ = std::sin(targetMotionTime_ * spd * 1.3f) * ampY;
    }

    if (roundPauseTimer_ > 0.0f) {
        roundPauseTimer_ -= dt;
        if (roundPauseTimer_ <= 0.0f) {
            roundPauseTimer_ = 0.0f;
            if (round_ >= kTotalRounds) {
                finished_ = true;
                if (archers_[0].totalScore > archers_[1].totalScore) winner_ = 0;
                else if (archers_[1].totalScore > archers_[0].totalScore) winner_ = 1;
                else winner_ = -1;

                SportEvent ev;
                ev.type = SportSfxEvent::MatchWin;
                ev.player = winner_;
                ev.callout = (winner_ == 0) ? "JUARA PANAHAN: TUPI!" : (winner_ == 1 ? "JUARA PANAHAN: RARA!" : "PANAHAN SERI!");
                events.push_back(ev);
            } else {
                SetupRound(round_ + 1);
            }
        }
        return;
    }

    UpdateArcher(0, archers_[0], p1, dt, events);
    UpdateArcher(1, archers_[1], p2, dt, events);

    if (archers_[0].state == ArcherState::Landed && archers_[1].state == ArcherState::Landed) {
        roundPauseTimer_ = 1.35f;
    }
}

} // namespace trp::sport
