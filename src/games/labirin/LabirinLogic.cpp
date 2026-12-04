#include "games/labirin/LabirinLogic.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace labirin {

namespace {
    bool Overlaps(Rectangle a, Rectangle b) {
        return (a.x < b.x + b.width) && (a.x + a.width > b.x) &&
               (a.y < b.y + b.height) && (a.y + a.height > b.y);
    }

    bool OverlapsExpandedX(Rectangle a, Rectangle b, float eps) {
        return (a.x - eps < b.x + b.width) && (a.x + a.width + eps > b.x) &&
               (a.y < b.y + b.height - 4.0f) && (a.y + a.height > b.y + 4.0f);
    }
}

Color LabirinSimulation::GetChannelColor(int channel) {
    switch (channel) {
        case 0: return {64, 184, 246, 255};  // Cyan Blue
        case 1: return {255, 196, 58, 255};  // Warm Gold
        default: return {186, 114, 246, 255}; // Violet
    }
}

LabirinSimulation::LabirinSimulation() {
    ResetAll();
}

void LabirinSimulation::ResetAll() {
    allCleared_ = false;
    restartCount_ = 0;
    totalTime_ = 0.0f;
    levelClearFlash_ = 0.0f;
    LoadLevel(0);
}

void LabirinSimulation::LoadLevel(int levelIndex) {
    currentLevel_ = std::clamp(levelIndex, 0, LEVEL_COUNT - 1);
    LevelDefinition def = BuildLevel(currentLevel_);

    levelName_ = def.name;
    levelHint_ = def.hint;
    solids_ = def.solids;
    buttons_ = def.buttons;
    mechanisms_ = def.mechanisms;
    spikes_ = def.spikes;
    keyPos_ = def.keyPos;
    keyCollected_ = false;
    exitDoor_ = def.exitDoor;

    crates_.clear();
    int cid = 1;
    for (const auto& sp : def.crateSpawns) {
        CrateEntity c;
        c.id = cid++;
        c.rect = {sp.x, sp.y, CRATE_SIZE, CRATE_SIZE};
        crates_.push_back(c);
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = LabirinPlayer{};
        players_[i].id = static_cast<PlayerId>(i);
        players_[i].rect = {def.spawns[i].x, def.spawns[i].y, PLAYER_W, PLAYER_H};
        players_[i].facingX = 1.0f;
    }
}

void LabirinSimulation::RestartCurrentLevel() {
    restartCount_++;
    LoadLevel(currentLevel_);
}

LevelDefinition LabirinSimulation::BuildLevel(int index) {
    LevelDefinition def;

    // Outer side walls and top ceiling common to all 3 levels
    def.solids.push_back({0.0f, ROOM_TOP, 20.0f, ROOM_BOTTOM - ROOM_TOP});
    def.solids.push_back({1260.0f, ROOM_TOP, 20.0f, ROOM_BOTTOM - ROOM_TOP});
    def.solids.push_back({0.0f, ROOM_TOP, 1280.0f, 18.0f});

    if (index == 0) {
        // LEVEL 1: "Menara Kerja Sama"
        // Teaches Head-Stacking (130px ledge for Key), Spike Jump, Heavy Crate -> Button -> Gate!
        def.name = "Level 1: Menara Kerja Sama";
        def.hint = "Saling injak (Head-Stack) untuk ambil Kunci di balkon tinggi, lalu dorong kotak ke tombol biru!";

        def.spawns = {Vector2{76.0f, 574.0f}, Vector2{136.0f, 574.0f}};

        // Full ground floor
        def.solids.push_back({20.0f, 620.0f, 1240.0f, 54.0f});
        // High balcony (620 - 490 = 130px > 108px single jump -> requires Head-Stacking!)
        def.solids.push_back({220.0f, 490.0f, 220.0f, 24.0f});
        // Ceiling wall above exit gate so players must open the gate
        def.solids.push_back({948.0f, 84.0f, 44.0f, 406.0f});
        def.solids.push_back({948.0f, 466.0f, 312.0f, 24.0f});

        // Spikes on floor (70px wide -> comfortable jump)
        def.spikes.push_back({{560.0f, 604.0f, 72.0f, 16.0f}});

        // Heavy crate right of spikes to push onto Blue Button
        def.crateSpawns.push_back({690.0f, 574.0f});

        // Blue Floor Button -> opens Blue Gate
        def.buttons.push_back({0, {824.0f, 608.0f, 56.0f, 12.0f}, false});
        def.mechanisms.push_back({0, MechanismKind::Gate, {956.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        // Golden Key atop the 130px head-stack balcony
        def.keyPos = {330.0f, 448.0f};
        // Exit door behind the gate
        def.exitDoor = {1120.0f, 540.0f, 68.0f, 80.0f};
    } else if (index == 1) {
        // LEVEL 2: "Jembatan Jurang"
        // Head-Stack from step to upper ledge -> Key + push Crate #1 left to floor -> Blue Button -> Bridge!
        // Then push Crate #2 onto Gold Button -> Gold Gate -> Jump small pit -> Exit!
        def.name = "Level 2: Jembatan Jurang";
        def.hint = "Head-stack ke balkon atas, ambil Kunci & jatuhkan kotak ke tombol biru untuk munculkan jembatan!";

        def.spawns = {Vector2{68.0f, 574.0f}, Vector2{128.0f, 574.0f}};

        // Left ground (20..420), Pit #1 (420..660), Center ground (660..940), Pit #2 (940..1030), Right ground (1030..1260)
        def.solids.push_back({20.0f, 620.0f, 400.0f, 54.0f});
        def.solids.push_back({660.0f, 620.0f, 280.0f, 54.0f});
        def.solids.push_back({1030.0f, 620.0f, 230.0f, 54.0f});

        // Step 1 on left (90px high -> single jump!)
        def.solids.push_back({52.0f, 530.0f, 148.0f, 22.0f});
        // Upper balcony (530 - 400 = 130px -> requires Head-Stack from Step 1!)
        def.solids.push_back({260.0f, 400.0f, 260.0f, 24.0f});
        // Right stopper on upper balcony so Crate #1 can only be pushed safely to the left floor
        def.solids.push_back({520.0f, 336.0f, 22.0f, 88.0f});

        // Ceiling above Gold Gate on right floor
        def.solids.push_back({1050.0f, 84.0f, 40.0f, 406.0f});
        def.solids.push_back({1050.0f, 466.0f, 210.0f, 24.0f});

        // Crates: #1 on upper balcony (drops to x~225 on left ground), #2 on center ground
        def.crateSpawns.push_back({440.0f, 354.0f});
        def.crateSpawns.push_back({710.0f, 574.0f});

        // Channel 0 (Blue): Button on left ground -> Bridge over Pit #1
        def.buttons.push_back({0, {344.0f, 608.0f, 56.0f, 12.0f}, false});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {420.0f, 620.0f, 240.0f, 24.0f}, 0.0f, false});

        // Channel 1 (Gold): Button on center ground -> Gate on right ground
        def.buttons.push_back({1, {848.0f, 608.0f, 56.0f, 12.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Gate, {1056.0f, 490.0f, 28.0f, 130.0f}, 0.0f, false});

        def.keyPos = {330.0f, 356.0f};
        def.exitDoor = {1150.0f, 540.0f, 68.0f, 80.0f};
    } else {
        // LEVEL 3: "Benteng Labirin Bertingkat"
        // Multi-tier co-op finale:
        // 1. P1 holds Blue Button -> P2 crosses Blue Bridge -> pushes Crate #1 onto Gold Button (activates Upper Gold Bridge)
        // 2. P2 climbs Right Step -> Mid-Right -> crosses Gold Bridge -> drops Crate #2 to Left Ground -> P1 puts Crate #2 on Blue Button!
        // 3. Both meet on Mid-Left -> Head-Stack to Top-Left for Key -> cross back to Exit Platform!
        def.name = "Level 3: Benteng Bertingkat";
        def.hint = "Tahan tombol biru agar rekan menyeberang & buka jembatan atas, jatuhkan kotak, lalu head-stack ambil Kunci!";

        def.spawns = {Vector2{60.0f, 574.0f}, Vector2{112.0f, 574.0f}};

        // Ground floor with central pit (520..760)
        def.solids.push_back({20.0f, 620.0f, 500.0f, 54.0f});
        def.solids.push_back({760.0f, 620.0f, 500.0f, 54.0f});

        // Right climbing step (90px high from 620)
        def.solids.push_back({1130.0f, 530.0f, 130.0f, 22.0f});

        // Middle tier (y = 440): Mid-Right (790..1080) and Mid-Left (290..520)
        def.solids.push_back({790.0f, 440.0f, 290.0f, 24.0f});
        def.solids.push_back({290.0f, 440.0f, 230.0f, 24.0f});

        // Top-Left Key Balcony (440 - 310 = 130px -> requires Head-Stack from Mid-Left!)
        def.solids.push_back({36.0f, 310.0f, 214.0f, 24.0f});

        // Exit Platform (440 - 350 = 90px -> single jump from Mid-Right for both players!)
        def.solids.push_back({1090.0f, 350.0f, 170.0f, 24.0f});

        // Spikes: one small patch on left ground (left of crate drop zone) & one on Mid-Right
        def.spikes.push_back({{164.0f, 604.0f, 60.0f, 16.0f}});
        def.spikes.push_back({{910.0f, 424.0f, 56.0f, 16.0f}});

        // Crates: #1 on right ground (push left onto Gold Button), #2 on Mid-Left (push left off edge to x~265)
        def.crateSpawns.push_back({1040.0f, 574.0f});
        def.crateSpawns.push_back({420.0f, 394.0f});

        // Channel 0 (Blue): Button on Left Ground -> Bridge across bottom pit
        def.buttons.push_back({0, {432.0f, 608.0f, 56.0f, 12.0f}, false});
        def.mechanisms.push_back({0, MechanismKind::Bridge, {520.0f, 620.0f, 240.0f, 24.0f}, 0.0f, false});

        // Channel 1 (Gold): Button on Right Ground -> Upper Gold Bridge between Mid-Right and Mid-Left
        def.buttons.push_back({1, {860.0f, 608.0f, 56.0f, 12.0f}, false});
        def.mechanisms.push_back({1, MechanismKind::Bridge, {520.0f, 440.0f, 270.0f, 24.0f}, 0.0f, false});

        def.keyPos = {118.0f, 266.0f};
        def.exitDoor = {1156.0f, 270.0f, 68.0f, 80.0f};
    }

    return def;
}

void LabirinSimulation::CollectSolidColliders(std::vector<Rectangle>& out) const {
    out.clear();
    out.insert(out.end(), solids_.begin(), solids_.end());
    for (const auto& m : mechanisms_) {
        if (m.kind == MechanismKind::Gate && m.openAmount < 0.85f) {
            // Sliding gate shrinks upward as it opens
            Rectangle gateRect = m.rect;
            gateRect.height = m.rect.height * (1.0f - m.openAmount);
            if (gateRect.height > 4.0f) {
                out.push_back(gateRect);
            }
        } else if (m.kind == MechanismKind::Bridge && m.active) {
            out.push_back(m.rect);
        }
    }
}

bool LabirinSimulation::RectOverlapsAny(Rectangle r, const std::vector<Rectangle>& list, int ignoreCrateIdx) const {
    for (const auto& s : list) {
        if (Overlaps(r, s)) return true;
    }
    for (size_t i = 0; i < crates_.size(); ++i) {
        if (static_cast<int>(i) == ignoreCrateIdx) continue;
        if (Overlaps(r, crates_[i].rect)) return true;
    }
    return false;
}

void LabirinSimulation::Update(float dt, const PlatformerCommand& p1Cmd, const PlatformerCommand& p2Cmd) {
    frameEvents_.clear();
    levelClearFlash_ = std::max(0.0f, levelClearFlash_ - dt * 2.5f);

    if (allCleared_) {
        return;
    }

    totalTime_ += dt;
    std::array<PlatformerCommand, PLAYER_COUNT> cmds = {p1Cmd, p2Cmd};

    UpdateButtonsAndMechanisms(dt);
    UpdateCrates(dt, cmds);
    UpdatePlayers(dt, cmds);
    UpdateButtonsAndMechanisms(0.0f); // Refresh button contact immediately after movement
    CheckHazardsAndObjectives();
}

void LabirinSimulation::UpdateButtonsAndMechanisms(float dt) {
    std::array<bool, 4> channelActive = {false, false, false, false};

    for (auto& btn : buttons_) {
        bool wasPressed = btn.pressed;
        // Slightly raised detection box so standing/resting right on button registers reliably
        Rectangle sensor{btn.rect.x + 4.0f, btn.rect.y - 6.0f, btn.rect.width - 8.0f, btn.rect.height + 6.0f};
        bool nowPressed = false;

        for (const auto& p : players_) {
            if (Overlaps(p.rect, sensor)) {
                nowPressed = true;
                break;
            }
        }
        if (!nowPressed) {
            for (const auto& c : crates_) {
                if (Overlaps(c.rect, sensor)) {
                    nowPressed = true;
                    break;
                }
            }
        }

        btn.pressed = nowPressed;
        if (nowPressed && btn.channel >= 0 && btn.channel < 4) {
            channelActive[btn.channel] = true;
        }
        if (nowPressed != wasPressed) {
            LabirinEvent ev;
            ev.type = LabirinEventType::ButtonToggled;
            ev.pos = {btn.rect.x + btn.rect.width * 0.5f, btn.rect.y};
            ev.value = nowPressed ? 1 : 0;
            frameEvents_.push_back(ev);
        }
    }

    for (auto& m : mechanisms_) {
        bool active = (m.channel >= 0 && m.channel < 4) ? channelActive[m.channel] : false;
        m.active = active;
        if (dt > 0.0f) {
            float target = active ? 1.0f : 0.0f;
            float speed = 4.2f;
            if (m.openAmount < target) {
                m.openAmount = std::min(target, m.openAmount + speed * dt);
            } else if (m.openAmount > target) {
                m.openAmount = std::max(target, m.openAmount - speed * dt);
            }
        }
    }
}

void LabirinSimulation::UpdateCrates(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds) {
    std::vector<Rectangle> envSolids;
    CollectSolidColliders(envSolids);

    for (size_t i = 0; i < crates_.size(); ++i) {
        CrateEntity& crate = crates_[i];
        crate.beingPushed = false;
        crate.nudgeShake = std::max(0.0f, crate.nudgeShake - dt * 5.0f);

        // Determine pushing forces from players standing beside this heavy crate
        int pushRightCount = 0;
        int pushLeftCount = 0;
        bool pushRightAction2 = false;
        bool pushLeftAction2 = false;

        for (int pIdx = 0; pIdx < PLAYER_COUNT; ++pIdx) {
            const auto& p = players_[pIdx];
            const auto& cmd = cmds[pIdx];
            if (!OverlapsExpandedX(p.rect, crate.rect, 6.0f)) continue;

            float pCenterX = p.rect.x + p.rect.width * 0.5f;
            float cCenterX = crate.rect.x + crate.rect.width * 0.5f;

            if (pCenterX < cCenterX && cmd.moveX > 0.25f) {
                pushRightCount++;
                if (cmd.pushHeld) pushRightAction2 = true;
            } else if (pCenterX > cCenterX && cmd.moveX < -0.25f) {
                pushLeftCount++;
                if (cmd.pushHeld) pushLeftAction2 = true;
            }
        }

        // Heavy crate moves if pushed with Action 2 OR pushed together by both players!
        float pushVelX = 0.0f;
        if (pushRightCount >= 2 || pushRightAction2) {
            pushVelX = (pushRightCount >= 2 && pushRightAction2) ? 180.0f
                     : (pushRightCount >= 2 ? 150.0f : 132.0f);
        } else if (pushLeftCount >= 2 || pushLeftAction2) {
            pushVelX = (pushLeftCount >= 2 && pushLeftAction2) ? -180.0f
                     : (pushLeftCount >= 2 ? -150.0f : -132.0f);
        } else if (pushRightCount == 1 || pushLeftCount == 1) {
            // Single player casually bumping without Action 2 -> slight shudder cue
            crate.nudgeShake = 0.35f;
        }

        if (std::fabs(pushVelX) > 0.1f) {
            crate.beingPushed = true;
            float dx = pushVelX * dt;
            Rectangle nextR = crate.rect;
            nextR.x += dx;

            if (!RectOverlapsAny(nextR, envSolids, static_cast<int>(i))) {
                // Also carry any player standing on top of the crate!
                for (auto& p : players_) {
                    bool onTop = (std::fabs((p.rect.y + p.rect.height) - crate.rect.y) < 4.0f) &&
                                 (p.rect.x + p.rect.width > crate.rect.x + 2.0f) &&
                                 (p.rect.x < crate.rect.x + crate.rect.width - 2.0f);
                    if (onTop) {
                        Rectangle pNext = p.rect;
                        pNext.x += dx;
                        if (!RectOverlapsAny(pNext, envSolids)) {
                            p.rect.x += dx;
                        }
                    }
                }
                crate.rect.x += dx;
            }
        }

        // Apply gravity to crate
        crate.velY = std::min(MAX_FALL_SPEED, crate.velY + GRAVITY * dt);
        float dy = crate.velY * dt;
        crate.rect.y += dy;
        crate.onGround = false;

        // Vertical collision against environment solids
        for (const auto& s : envSolids) {
            if (Overlaps(crate.rect, s)) {
                if (crate.velY > 0.0f) {
                    crate.rect.y = s.y - crate.rect.height;
                    crate.velY = 0.0f;
                    crate.onGround = true;
                } else if (crate.velY < 0.0f) {
                    crate.rect.y = s.y + s.height;
                    crate.velY = 0.0f;
                }
            }
        }

        // Vertical collision against other crates
        for (size_t j = 0; j < crates_.size(); ++j) {
            if (i == j) continue;
            if (Overlaps(crate.rect, crates_[j].rect)) {
                if (crate.velY > 0.0f) {
                    crate.rect.y = crates_[j].rect.y - crate.rect.height;
                    crate.velY = 0.0f;
                    crate.onGround = true;
                }
            }
        }
    }
}

void LabirinSimulation::UpdatePlayers(float dt, const std::array<PlatformerCommand, PLAYER_COUNT>& cmds) {
    std::vector<Rectangle> envSolids;
    CollectSolidColliders(envSolids);

    // Track horizontal displacement per player so a partner standing on their head rides smoothly!
    std::array<float, PLAYER_COUNT> deltaX = {0.0f, 0.0f};
    std::array<float, PLAYER_COUNT> prevBottom = {
        players_[0].rect.y + players_[0].rect.height,
        players_[1].rect.y + players_[1].rect.height
    };
    std::array<bool, PLAYER_COUNT> wasStandingOnPartner = {
        players_[0].standingOnPartner,
        players_[1].standingOnPartner
    };

    // 1. Horizontal movement + jump timers
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        const auto& cmd = cmds[i];

        // Jump buffer & coyote time
        if (cmd.jumpPressed) {
            p.jumpBufferTimer = JUMP_BUFFER_TIME;
        } else {
            p.jumpBufferTimer = std::max(0.0f, p.jumpBufferTimer - dt);
        }

        if (p.onGround || p.standingOnPartner) {
            p.coyoteTimer = COYOTE_TIME;
        } else {
            p.coyoteTimer = std::max(0.0f, p.coyoteTimer - dt);
        }

        // Execute jump if buffered and within coyote window
        if (p.jumpBufferTimer > 0.0f && p.coyoteTimer > 0.0f) {
            p.vel.y = PLAYER_JUMP_VEL;
            p.onGround = false;
            p.standingOnPartner = false;
            p.jumpBufferTimer = 0.0f;
            p.coyoteTimer = 0.0f;

            LabirinEvent ev;
            ev.type = LabirinEventType::PlayerJumped;
            ev.pos = {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height};
            ev.actor = p.id;
            frameEvents_.push_back(ev);
        }

        // Horizontal velocity
        float moveX = std::clamp(cmd.moveX, -1.0f, 1.0f);
        p.isMoving = std::fabs(moveX) > 0.12f;
        p.pushingCrate = false;

        if (p.isMoving) {
            p.facingX = (moveX > 0.0f) ? 1.0f : -1.0f;
            p.vel.x = moveX * PLAYER_MOVE_SPEED;
            p.walkPhase += dt * (0.9f + 0.4f * std::fabs(moveX));
        } else {
            p.vel.x = 0.0f;
            p.walkPhase += dt;
        }

        float oldX = p.rect.x;
        p.rect.x += p.vel.x * dt;

        // Resolve horizontal collisions against environment solids
        for (const auto& s : envSolids) {
            if (Overlaps(p.rect, s)) {
                if (p.vel.x > 0.0f) {
                    p.rect.x = s.x - p.rect.width;
                } else if (p.vel.x < 0.0f) {
                    p.rect.x = s.x + s.width;
                }
            }
        }

        // Resolve horizontal collisions against crates (solid obstacles)
        for (const auto& c : crates_) {
            if (Overlaps(p.rect, c.rect)) {
                if (p.vel.x > 0.0f) {
                    p.rect.x = c.rect.x - p.rect.width;
                    p.pushingCrate = true;
                } else if (p.vel.x < 0.0f) {
                    p.rect.x = c.rect.x + c.rect.width;
                    p.pushingCrate = true;
                }
            }
        }

        deltaX[i] = p.rect.x - oldX;
    }

    // 2. Carry riding player horizontally if they were standing on their partner's head!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        int other = 1 - i;
        if (wasStandingOnPartner[i] && std::fabs(deltaX[other]) > 0.001f) {
            Rectangle carried = players_[i].rect;
            carried.x += deltaX[other];
            if (!RectOverlapsAny(carried, envSolids)) {
                players_[i].rect.x = carried.x;
            }
        }
    }

    // 3. Vertical gravity + solid/crate collisions
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& p = players_[i];
        p.vel.y = std::min(MAX_FALL_SPEED, p.vel.y + GRAVITY * dt);
        p.rect.y += p.vel.y * dt;
        p.onGround = false;
        p.standingOnPartner = false;

        for (const auto& s : envSolids) {
            if (Overlaps(p.rect, s)) {
                if (p.vel.y >= 0.0f) {
                    p.rect.y = s.y - p.rect.height;
                    p.vel.y = 0.0f;
                    p.onGround = true;
                } else {
                    p.rect.y = s.y + s.height;
                    p.vel.y = 0.0f;
                }
            }
        }

        for (const auto& c : crates_) {
            if (Overlaps(p.rect, c.rect)) {
                if (p.vel.y >= 0.0f) {
                    p.rect.y = c.rect.y - p.rect.height;
                    p.vel.y = 0.0f;
                    p.onGround = true;
                } else {
                    p.rect.y = c.rect.y + c.rect.height;
                    p.vel.y = 0.0f;
                }
            }
        }
    }

    // 4. Head-Stacking resolution (player landing on top of partner's head!)
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& top = players_[i];
        const auto& bottom = players_[1 - i];

        if (top.vel.y < 0.0f) continue;

        bool horizAligned = (top.rect.x + top.rect.width > bottom.rect.x + 4.0f) &&
                            (top.rect.x < bottom.rect.x + bottom.rect.width - 4.0f);
        float newBottom = top.rect.y + top.rect.height;
        bool crossedHead = (prevBottom[i] <= bottom.rect.y + 12.0f) &&
                           (newBottom >= bottom.rect.y - 1.0f) &&
                           (newBottom <= bottom.rect.y + 22.0f);

        if (horizAligned && crossedHead) {
            top.rect.y = bottom.rect.y - top.rect.height;
            top.vel.y = 0.0f;
            top.standingOnPartner = true;
            top.onGround = true;
        }
    }
}

void LabirinSimulation::CheckHazardsAndObjectives() {
    // 1. Check Spikes & Bottom Pits -> Instant Level Restart!
    for (const auto& p : players_) {
        if (p.rect.y > ROOM_BOTTOM + 6.0f) {
            LabirinEvent ev;
            ev.type = LabirinEventType::LevelRestarted;
            ev.pos = {p.rect.x + p.rect.width * 0.5f, ROOM_BOTTOM - 16.0f};
            ev.actor = p.id;
            frameEvents_.push_back(ev);
            RestartCurrentLevel();
            return;
        }

        // Slightly forgiving inner hitbox for spikes so grazing an edge feels fair
        Rectangle hurtBox{p.rect.x + 5.0f, p.rect.y + 4.0f, p.rect.width - 10.0f, p.rect.height - 6.0f};
        for (const auto& sp : spikes_) {
            if (Overlaps(hurtBox, sp.rect)) {
                LabirinEvent ev;
                ev.type = LabirinEventType::LevelRestarted;
                ev.pos = {p.rect.x + p.rect.width * 0.5f, p.rect.y + p.rect.height * 0.5f};
                ev.actor = p.id;
                frameEvents_.push_back(ev);
                RestartCurrentLevel();
                return;
            }
        }
    }

    // 2. Check Golden Key Pickup
    if (!keyCollected_) {
        Rectangle keyBox{keyPos_.x - 16.0f, keyPos_.y - 16.0f, 32.0f, 32.0f};
        for (const auto& p : players_) {
            if (Overlaps(p.rect, keyBox)) {
                keyCollected_ = true;
                LabirinEvent ev;
                ev.type = LabirinEventType::KeyCollected;
                ev.pos = keyPos_;
                ev.actor = p.id;
                frameEvents_.push_back(ev);
                break;
            }
        }
    }

    // 3. Check Exit Door (requires Key Collected AND both players inside!)
    for (auto& p : players_) {
        p.inExitDoor = Overlaps(p.rect, exitDoor_);
    }

    if (keyCollected_ && players_[0].inExitDoor && players_[1].inExitDoor) {
        if (currentLevel_ + 1 < LEVEL_COUNT) {
            LabirinEvent ev;
            ev.type = LabirinEventType::LevelCleared;
            ev.pos = {exitDoor_.x + exitDoor_.width * 0.5f, exitDoor_.y + exitDoor_.height * 0.5f};
            ev.value = currentLevel_ + 1;
            frameEvents_.push_back(ev);
            levelClearFlash_ = 1.0f;
            LoadLevel(currentLevel_ + 1);
        } else {
            allCleared_ = true;
            LabirinEvent ev;
            ev.type = LabirinEventType::AllLevelsCleared;
            ev.pos = {exitDoor_.x + exitDoor_.width * 0.5f, exitDoor_.y + exitDoor_.height * 0.5f};
            frameEvents_.push_back(ev);
        }
    }
}

const LabirinPlayer& LabirinSimulation::GetPlayer(PlayerId id) const {
    return players_[static_cast<int>(id)];
}

LabirinPlayer& LabirinSimulation::GetPlayerMutable(PlayerId id) {
    return players_[static_cast<int>(id)];
}

} // namespace labirin

} // namespace trp
