#include "games/duel/DuelLogic.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace duel {

namespace {
    float VecLenXZ(Vector3 v) {
        return std::sqrt(v.x * v.x + v.z * v.z);
    }

    Vector3 NormalizeXZ(Vector3 v, Vector3 fallback) {
        float l = VecLenXZ(v);
        if (l < 0.0001f) return fallback;
        return {v.x / l, 0.0f, v.z / l};
    }

    float AngleDiff(float target, float current) {
        float d = std::fmod(target - current + PI, 2.0f * PI);
        if (d < 0.0f) d += 2.0f * PI;
        return d - PI;
    }

    const std::array<MechaProfile, MECHA_COUNT> PROFILES = {{
        {
            MechaId::MechaTupi,
            "MECHA-TUPI",
            "Kitsune-01",
            "Karate Mishima (Seimbang & Launcher)",
            "Maju + Pukul: Electric Fox Fist (Launcher!)",
            100.0f, 4.1f, 5.8f, 4, 4, 3,
            {250, 128, 42, 255}, {255, 232, 194, 255}, {58, 190, 255, 255}
        },
        {
            MechaId::MechaRara,
            "MECHA-RARA",
            "Sakura-02",
            "Tendangan Akrobatik (Kombo Cepat K-K-K)",
            "Maju + Tendang: Sky Rabbit Kick (Launcher!)",
            95.0f, 4.6f, 6.4f, 3, 5, 3,
            {248, 112, 174, 255}, {255, 232, 244, 255}, {68, 232, 172, 255}
        },
        {
            MechaId::MechaSapi,
            "MECHA-SAPI",
            "Rodeo-03",
            "Powerhouse & Bantingan (Wall Splat!)",
            "Maju + Pukul: Deathfist Horn Smash!",
            115.0f, 3.5f, 5.0f, 5, 3, 5,
            {244, 242, 238, 255}, {92, 62, 52, 255}, {255, 206, 56, 255}
        },
        {
            MechaId::MechaKastil,
            "MECHA-KASTIL",
            "Aegis-04",
            "Tinju Perisai (Kombo 4-Hit P-P-P-P)",
            "Maju + Tendang: Drawbridge Uppercut!",
            110.0f, 3.7f, 5.2f, 4, 3, 5,
            {82, 146, 224, 255}, {198, 212, 228, 255}, {255, 92, 102, 255}
        }
    }};
}

const char* GetArenaName(ArenaTheme theme) {
    switch (theme) {
        case ArenaTheme::DojoTaman:    return "DOJO TAMAN";
        case ArenaTheme::AtapKastil:   return "ATAP KASTIL";
        case ArenaTheme::PantaiSunset: return "PANTAI SUNSET";
    }
    return "DOJO TAMAN";
}

const MechaProfile& DuelSimulation::GetProfile(MechaId id) {
    int idx = std::clamp(static_cast<int>(id), 0, MECHA_COUNT - 1);
    return PROFILES[idx];
}

MoveDef DuelSimulation::GetMove(MechaId mecha, MoveId move) {
    switch (mecha) {
        case MechaId::MechaTupi:
            switch (move) {
                case MoveId::Jab1:         return {move, "Fox Jab",            HitLevel::High,  MoveAnimStyle::LeftJab,        0.09f, 0.08f, 0.17f,  8.0f, 1.85f, 1.8f, 1.6f, 0.0f, false, false};
                case MoveId::Jab2:         return {move, "Kitsune Straight",   HitLevel::High,  MoveAnimStyle::RightStraight,  0.09f, 0.08f, 0.19f, 10.0f, 1.95f, 2.2f, 2.0f, 0.0f, false, false};
                case MoveId::Jab3:         return {move, "Tail Backfist",      HitLevel::Mid,   MoveAnimStyle::SpinBackfist,   0.13f, 0.10f, 0.25f, 14.0f, 2.05f, 2.6f, 4.4f, 0.0f, true,  true};
                case MoveId::MixupKick:    return {move, "Fox Fang Low",       HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.14f, 0.09f, 0.26f, 12.0f, 2.00f, 2.0f, 2.5f, 0.0f, true,  false};
                case MoveId::Kick1:        return {move, "Karate Front Kick",  HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.12f, 0.09f, 0.22f, 11.0f, 2.05f, 2.2f, 2.4f, 0.0f, false, false};
                case MoveId::Kick2:        return {move, "Crescent Spin Kick", HitLevel::High,  MoveAnimStyle::HighKick,       0.13f, 0.10f, 0.26f, 15.0f, 2.15f, 2.5f, 4.8f, 0.0f, true,  true};
                case MoveId::ForwardPunch: return {move, "Electric Fox Fist!", HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.13f, 0.10f, 0.26f, 16.0f, 2.05f, 3.2f, 2.2f, 6.8f, false, false};
                case MoveId::ForwardKick:  return {move, "Demon Steel Pedal",  HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.15f, 0.10f, 0.28f, 18.0f, 2.25f, 3.4f, 5.8f, 0.0f, false, true};
                case MoveId::CrouchPunch:  return {move, "Rising Fox Upper",   HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.11f, 0.08f, 0.20f, 11.0f, 1.75f, 1.4f, 2.2f, 0.0f, false, false};
                case MoveId::LowSweep:     return {move, "Hell Fox Sweep",     HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.14f, 0.10f, 0.28f, 13.0f, 2.10f, 2.6f, 2.8f, 0.0f, true,  false};
                case MoveId::BackStrike:   return {move, "Counter Palm",       HitLevel::Mid,   MoveAnimStyle::SpinBackfist,   0.12f, 0.09f, 0.24f, 14.0f, 1.95f, 1.6f, 4.6f, 0.0f, true,  true};
                case MoveId::Throw:        return {move, "Ippon Fox Throw",    HitLevel::Throw, MoveAnimStyle::ThrowSlam,      0.11f, 0.09f, 0.30f, 20.0f, 1.75f, 1.2f, 4.5f, 3.2f, true,  true};
                case MoveId::RageArt:      return {move, "RAGE ART: ELECTRO NOVA!", HitLevel::Mid, MoveAnimStyle::UppercutLaunch, 0.14f, 0.14f, 0.34f, 32.0f, 2.45f, 4.4f, 6.4f, 7.6f, true, true};
                default: break;
            }
            break;

        case MechaId::MechaRara:
            switch (move) {
                case MoveId::Jab1:         return {move, "Sakura Palm 1",      HitLevel::High,  MoveAnimStyle::LeftJab,        0.08f, 0.07f, 0.15f,  7.0f, 1.78f, 2.0f, 1.4f, 0.0f, false, false};
                case MoveId::Jab2:         return {move, "Sakura Palm 2",      HitLevel::High,  MoveAnimStyle::RightStraight,  0.08f, 0.07f, 0.16f,  8.0f, 1.85f, 2.2f, 1.6f, 0.0f, false, false};
                case MoveId::Jab3:         return {move, "Ribbon Spin Palm",   HitLevel::Mid,   MoveAnimStyle::SpinBackfist,   0.11f, 0.09f, 0.22f, 12.0f, 1.95f, 2.6f, 4.0f, 0.0f, true,  true};
                case MoveId::MixupKick:    return {move, "Ribbon Launch Kick", HitLevel::Mid,   MoveAnimStyle::HighKick,       0.12f, 0.09f, 0.25f, 13.0f, 2.05f, 2.5f, 2.0f, 6.5f, false, false};
                case MoveId::Kick1:        return {move, "Flamingo Snap",      HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.10f, 0.08f, 0.18f,  9.0f, 2.10f, 2.4f, 1.8f, 0.0f, false, false};
                case MoveId::Kick2:        return {move, "Flamingo Low",       HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.11f, 0.08f, 0.20f, 10.0f, 2.15f, 2.2f, 1.8f, 0.0f, true,  false};
                case MoveId::Kick3:        return {move, "Sky Roundhouse!",    HitLevel::High,  MoveAnimStyle::HighKick,       0.12f, 0.10f, 0.25f, 15.0f, 2.25f, 3.0f, 5.2f, 0.0f, true,  true};
                case MoveId::ForwardPunch: return {move, "Mint Jet Palm",      HitLevel::Mid,   MoveAnimStyle::RightStraight,  0.11f, 0.09f, 0.22f, 13.0f, 2.05f, 3.8f, 4.2f, 0.0f, false, true};
                case MoveId::ForwardKick:  return {move, "Sky Rabbit Launch!", HitLevel::Mid,   MoveAnimStyle::HighKick,       0.13f, 0.10f, 0.25f, 15.0f, 2.20f, 3.2f, 2.0f, 7.1f, false, false};
                case MoveId::CrouchPunch:  return {move, "Bunny Upper Palm",   HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.10f, 0.08f, 0.18f, 10.0f, 1.72f, 1.5f, 2.0f, 0.0f, false, false};
                case MoveId::LowSweep:     return {move, "Ballerina Sweep",    HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.12f, 0.10f, 0.25f, 12.0f, 2.25f, 2.8f, 2.4f, 0.0f, true,  false};
                case MoveId::BackStrike:   return {move, "Backflip Crescent",  HitLevel::Mid,   MoveAnimStyle::HighKick,       0.12f, 0.10f, 0.24f, 14.0f, 2.10f, 1.8f, 4.8f, 0.0f, true,  true};
                case MoveId::Throw:        return {move, "Hurricanrana Flip",  HitLevel::Throw, MoveAnimStyle::ThrowSlam,      0.10f, 0.09f, 0.28f, 19.0f, 1.75f, 1.5f, 4.8f, 3.6f, true,  true};
                case MoveId::RageArt:      return {move, "RAGE ART: SAKURA TEMPEST!", HitLevel::Mid, MoveAnimStyle::HighKick, 0.13f, 0.14f, 0.34f, 31.0f, 2.50f, 4.8f, 6.2f, 7.8f, true, true};
                default: break;
            }
            break;

        case MechaId::MechaSapi:
            switch (move) {
                case MoveId::Jab1:         return {move, "Bull Hook Left",     HitLevel::High,  MoveAnimStyle::LeftJab,        0.11f, 0.09f, 0.20f, 10.0f, 1.92f, 1.8f, 2.0f, 0.0f, false, false};
                case MoveId::Jab2:         return {move, "Bull Hook Right",    HitLevel::Mid,   MoveAnimStyle::RightStraight,  0.12f, 0.09f, 0.22f, 12.0f, 2.00f, 2.2f, 2.6f, 0.0f, false, false};
                case MoveId::Jab3:         return {move, "Rodeo Hammer",       HitLevel::Mid,   MoveAnimStyle::OverheadSlam,   0.16f, 0.11f, 0.30f, 18.0f, 2.15f, 2.6f, 5.5f, 0.0f, true,  true};
                case MoveId::MixupKick:    return {move, "Stampede Knee",      HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.14f, 0.10f, 0.26f, 15.0f, 2.05f, 2.8f, 4.5f, 0.0f, false, true};
                case MoveId::Kick1:        return {move, "Iron Hoof Kick",     HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.14f, 0.10f, 0.24f, 13.0f, 2.05f, 2.2f, 3.0f, 0.0f, false, false};
                case MoveId::Kick2:        return {move, "Titan Stampede",     HitLevel::Mid,   MoveAnimStyle::OverheadSlam,   0.16f, 0.10f, 0.30f, 17.0f, 2.15f, 2.8f, 5.8f, 0.0f, true,  true};
                case MoveId::ForwardPunch: return {move, "DEATHFIST HORN!!",   HitLevel::Mid,   MoveAnimStyle::RightStraight,  0.16f, 0.11f, 0.32f, 25.0f, 2.30f, 4.2f, 7.2f, 0.0f, false, true};
                case MoveId::ForwardKick:  return {move, "Rodeo Shoulder Ram", HitLevel::Mid,   MoveAnimStyle::ShoulderRam,    0.15f, 0.12f, 0.29f, 20.0f, 2.25f, 4.5f, 6.2f, 0.0f, false, true};
                case MoveId::CrouchPunch:  return {move, "Horn Uppercut",      HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.13f, 0.09f, 0.24f, 14.0f, 1.85f, 1.5f, 2.4f, 6.4f, false, false};
                case MoveId::LowSweep:     return {move, "Earthquake Stomp",   HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.16f, 0.11f, 0.30f, 16.0f, 2.20f, 2.2f, 3.2f, 0.0f, true,  false};
                case MoveId::BackStrike:   return {move, "Demolition Launch!", HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.15f, 0.10f, 0.28f, 18.0f, 2.05f, 2.0f, 2.2f, 7.2f, true,  false};
                case MoveId::Throw:        return {move, "GIANT SWING SLAM!",  HitLevel::Throw, MoveAnimStyle::ThrowSlam,      0.12f, 0.10f, 0.34f, 26.0f, 1.88f, 1.4f, 6.2f, 3.8f, true,  true};
                case MoveId::RageArt:      return {move, "RAGE ART: RODEO METEOR!", HitLevel::Mid, MoveAnimStyle::OverheadSlam, 0.16f, 0.15f, 0.36f, 36.0f, 2.55f, 4.5f, 7.6f, 7.2f, true, true};
                default: break;
            }
            break;

        case MechaId::MechaKastil:
            switch (move) {
                case MoveId::Jab1:         return {move, "Aegis Jab 1",        HitLevel::High,  MoveAnimStyle::LeftJab,        0.09f, 0.08f, 0.16f,  8.0f, 1.98f, 1.9f, 1.5f, 0.0f, false, false};
                case MoveId::Jab2:         return {move, "Aegis Cross 2",      HitLevel::High,  MoveAnimStyle::RightStraight,  0.09f, 0.08f, 0.17f,  9.0f, 2.05f, 2.0f, 1.6f, 0.0f, false, false};
                case MoveId::Jab3:         return {move, "Bastion Hook 3",     HitLevel::Mid,   MoveAnimStyle::LeftJab,        0.10f, 0.08f, 0.19f, 10.0f, 2.10f, 2.2f, 2.0f, 0.0f, true,  false};
                case MoveId::Jab4:         return {move, "FORTRESS FINISHER!", HitLevel::Mid,   MoveAnimStyle::ShieldBash,     0.13f, 0.10f, 0.28f, 16.0f, 2.25f, 3.0f, 6.0f, 0.0f, true,  true};
                case MoveId::MixupKick:    return {move, "Shield Breaker",     HitLevel::Mid,   MoveAnimStyle::ShieldBash,     0.14f, 0.10f, 0.26f, 16.0f, 2.15f, 2.8f, 5.6f, 0.0f, false, true};
                case MoveId::Kick1:        return {move, "Iron Boot Kick",     HitLevel::Mid,   MoveAnimStyle::FrontKick,      0.13f, 0.09f, 0.22f, 11.0f, 2.05f, 2.2f, 2.4f, 0.0f, false, false};
                case MoveId::Kick2:        return {move, "Knight Slam Boot",   HitLevel::Mid,   MoveAnimStyle::OverheadSlam,   0.15f, 0.10f, 0.28f, 16.0f, 2.15f, 2.6f, 5.0f, 0.0f, true,  true};
                case MoveId::ForwardPunch: return {move, "Aegis Shield Ram!",  HitLevel::Mid,   MoveAnimStyle::ShieldBash,     0.14f, 0.11f, 0.28f, 20.0f, 2.25f, 3.8f, 6.4f, 0.0f, false, true};
                case MoveId::ForwardKick:  return {move, "Drawbridge Launch!", HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.14f, 0.10f, 0.27f, 17.0f, 2.15f, 3.0f, 2.0f, 6.9f, false, false};
                case MoveId::CrouchPunch:  return {move, "Gauntlet Upper",     HitLevel::Mid,   MoveAnimStyle::UppercutLaunch, 0.11f, 0.08f, 0.20f, 11.0f, 1.90f, 1.6f, 2.2f, 0.0f, false, false};
                case MoveId::LowSweep:     return {move, "Castle Low Sweep",   HitLevel::Low,   MoveAnimStyle::LowSweepKick,   0.14f, 0.10f, 0.27f, 14.0f, 2.20f, 2.2f, 2.8f, 0.0f, true,  false};
                case MoveId::BackStrike:   return {move, "Counter Shield Hook",HitLevel::Mid,   MoveAnimStyle::SpinBackfist,   0.12f, 0.09f, 0.24f, 16.0f, 2.10f, 1.8f, 5.2f, 0.0f, true,  true};
                case MoveId::Throw:        return {move, "Tower Driver Slam",  HitLevel::Throw, MoveAnimStyle::ThrowSlam,      0.12f, 0.10f, 0.32f, 22.0f, 1.82f, 1.2f, 5.0f, 3.4f, true,  true};
                case MoveId::RageArt:      return {move, "RAGE ART: AEGIS JUDGMENT!", HitLevel::Mid, MoveAnimStyle::ShieldBash, 0.15f, 0.14f, 0.35f, 34.0f, 2.50f, 4.6f, 7.2f, 7.4f, true, true};
                default: break;
            }
            break;
    }
    return MoveDef{};
}

DuelSimulation::DuelSimulation() {
    ResetMatch();
}

void DuelSimulation::SetMechaSelection(MechaId p1Mecha, MechaId p2Mecha) {
    selectedMechas_[0] = p1Mecha;
    selectedMechas_[1] = p2Mecha;
    ResetMatch();
}

void DuelSimulation::ResetMatch() {
    roundsWon_ = {0, 0};
    roundNumber_ = 1;
    matchOver_ = false;
    matchWinner_ = PlayerId::Tupi;
    perfectRound_ = false;
    StartRound();
}

void DuelSimulation::StartRound() {
    roundTimer_ = ROUND_TIME_LIMIT;
    roundOver_ = false;
    perfectRound_ = false;
    roundTransitionTimer_ = 0.0f;
    roundBannerTimer_ = 1.55f;
    hitstopTimer_ = 0.0f;
    arenaCameraYaw_ = 0.0f;

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        int prevTotalHits = fighters_[i].totalHitsLanded;
        int prevMaxCombo = fighters_[i].maxCombo;
        const auto& prof = GetProfile(selectedMechas_[i]);

        fighters_[i] = FighterState{};
        fighters_[i].player = static_cast<PlayerId>(i);
        fighters_[i].mecha = selectedMechas_[i];
        fighters_[i].maxHp = prof.maxHp;
        fighters_[i].hp = prof.maxHp;
        fighters_[i].trailHp = prof.maxHp;
        fighters_[i].pos = {(i == 0) ? -2.1f : 2.1f, 0.0f, 0.0f};
        fighters_[i].facingYaw = (i == 0) ? 0.0f : PI;
        fighters_[i].totalHitsLanded = (roundNumber_ == 1) ? 0 : prevTotalHits;
        fighters_[i].maxCombo = (roundNumber_ == 1) ? 0 : prevMaxCombo;
    }
}

void DuelSimulation::Update(float dt, const DuelCommand& p1Cmd, const DuelCommand& p2Cmd) {
    frameEvents_.clear();
    roundBannerTimer_ = std::max(0.0f, roundBannerTimer_ - dt);

    // Smoothly drain trailing damage bars even during hitstop / round end!
    for (auto& f : fighters_) {
        f.hitFlashTimer = std::max(0.0f, f.hitFlashTimer - dt);
        f.comboDisplayTimer = std::max(0.0f, f.comboDisplayTimer - dt);
        if (f.comboDisplayTimer <= 0.0f) {
            f.comboHits = 0;
            f.comboDamage = 0;
        }
        if (f.trailHoldTimer > 0.0f) {
            f.trailHoldTimer = std::max(0.0f, f.trailHoldTimer - dt);
        } else if (f.trailHp > f.hp) {
            f.trailHp = std::max(f.hp, f.trailHp - dt * 52.0f);
        } else {
            f.trailHp = f.hp;
        }
    }

    if (matchOver_) {
        for (auto& f : fighters_) f.animTime += dt;
        return;
    }

    if (roundOver_) {
        for (auto& f : fighters_) f.animTime += dt;
        roundTransitionTimer_ -= dt;
        if (roundTransitionTimer_ <= 0.0f) {
            roundNumber_++;
            StartRound();
        }
        return;
    }

    // Crisp fighting-game Hitstop freeze on impactful hits!
    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::max(0.0f, hitstopTimer_ - dt);
        return;
    }

    roundTimer_ = std::max(0.0f, roundTimer_ - dt);

    // Compute dynamic 3D combat axis between Fighter 0 and Fighter 1 (Tekken 4 3D orbit!)
    Vector3 axis01 = NormalizeXZ({fighters_[1].pos.x - fighters_[0].pos.x, 0.0f,
                                  fighters_[1].pos.z - fighters_[0].pos.z},
                                 {1.0f, 0.0f, 0.0f});
    // Perpendicular vector pointing into 3D background (for Sidestep Up)
    Vector3 bgAxis{axis01.z, 0.0f, -axis01.x};

    // Smoothly rotate camera yaw to follow the 3D battle line
    float targetCamYaw = std::atan2(axis01.z, axis01.x);
    arenaCameraYaw_ += AngleDiff(targetCamYaw, arenaCameraYaw_) * std::min(1.0f, dt * 6.5f);

    UpdateFighter(0, dt, p1Cmd, axis01, bgAxis);
    UpdateFighter(1, dt, p2Cmd, {-axis01.x, 0.0f, -axis01.z}, bgAxis);

    // Prevent fighters overlapping in 3D space (smooth push separation)
    Vector3 diff{fighters_[1].pos.x - fighters_[0].pos.x, 0.0f, fighters_[1].pos.z - fighters_[0].pos.z};
    float dist = VecLenXZ(diff);
    constexpr float minSep = 0.96f;
    if (dist < minSep) {
        Vector3 n = NormalizeXZ(diff, axis01);
        float push = (minSep - dist) * 0.5f;
        fighters_[0].pos.x -= n.x * push;
        fighters_[0].pos.z -= n.z * push;
        fighters_[1].pos.x += n.x * push;
        fighters_[1].pos.z += n.z * push;
    }

    // Enforce circular 3D arena walls & detect Tekken 4 Wall Splat!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& f = fighters_[i];
        float r = VecLenXZ(f.pos);
        float maxR = ARENA_RADIUS - 0.42f;
        if (r > maxR) {
            Vector3 inward = NormalizeXZ({-f.pos.x, 0.0f, -f.pos.z}, {1.0f, 0.0f, 0.0f});
            f.pos.x = -inward.x * maxR;
            f.pos.z = -inward.z * maxR;

            // If slammed into the wall while in heavy hitstun or airborne juggle -> TEKKEN 4 WALL SPLAT!
            float impactSpeed = VecLenXZ(f.vel);
            if ((f.state == FighterActionState::HitStun || f.state == FighterActionState::Airborne) &&
                impactSpeed > 2.2f && f.wallSplatTimer <= 0.0f) {
                f.state = FighterActionState::WallSplat;
                f.wallSplatTimer = 0.65f;
                f.stunTimer = 0.65f;
                f.vel = {inward.x * 1.4f, 1.8f, inward.z * 1.4f};
                f.hp = std::max(0.0f, f.hp - 8.0f);
                f.trailHoldTimer = 0.55f;
                f.hitFlashTimer = 0.25f;
                hitstopTimer_ = 0.08f;

                int atkIdx = 1 - i;
                fighters_[atkIdx].comboHits++;
                fighters_[atkIdx].comboDamage += 8;
                fighters_[atkIdx].comboDisplayTimer = 1.6f;

                DuelEvent ev;
                ev.type = DuelEventType::WallSplat;
                ev.pos = {f.pos.x, 1.3f, f.pos.z};
                ev.actor = fighters_[atkIdx].player;
                ev.value = 8;
                ev.label = "WALL SPLAT!";
                frameEvents_.push_back(ev);
            } else {
                // Smooth slide along wall
                f.vel.x *= 0.35f;
                f.vel.z *= 0.35f;
            }
        }
    }

    ResolveAttacks();

    // Check KO or time-up
    if (!roundOver_) {
        if (fighters_[0].hp <= 0.0f && fighters_[1].hp <= 0.0f) {
            FinishRound(PlayerId::Tupi);
        } else if (fighters_[0].hp <= 0.0f) {
            FinishRound(PlayerId::Rara);
        } else if (fighters_[1].hp <= 0.0f) {
            FinishRound(PlayerId::Tupi);
        } else if (roundTimer_ <= 0.0f) {
            float p0Pct = fighters_[0].hp / fighters_[0].maxHp;
            float p1Pct = fighters_[1].hp / fighters_[1].maxHp;
            FinishRound((p0Pct >= p1Pct) ? PlayerId::Tupi : PlayerId::Rara);
        }
    }
}

MoveId DuelSimulation::ChooseMove(const FighterState& f, const DuelCommand& cmd, float forwardInput) const {
    if (cmd.throwPressed) {
        if (f.IsInRage()) {
            return MoveId::RageArt;
        }
        return MoveId::Throw;
    }

    if (cmd.punchPressed) {
        if (cmd.crouchHeld) return MoveId::CrouchPunch;
        if (forwardInput > 0.45f) return MoveId::ForwardPunch;
        if (forwardInput < -0.45f) return MoveId::BackStrike;
        return MoveId::Jab1;
    }

    if (cmd.kickPressed) {
        if (cmd.crouchHeld) return MoveId::LowSweep;
        if (forwardInput > 0.45f) return MoveId::ForwardKick;
        if (forwardInput < -0.45f) return MoveId::BackStrike;
        return MoveId::Kick1;
    }

    return MoveId::None;
}

void DuelSimulation::StartMove(FighterState& f, MoveId moveId, Vector3 dirToOpp) {
    MoveDef mv = GetMove(f.mecha, moveId);
    if (mv.id == MoveId::None) return;

    f.state = FighterActionState::Attacking;
    f.currentMove = mv;
    f.moveTimer = 0.0f;
    f.moveHitConnected = false;
    f.bufferedMove = MoveId::None;
    f.attackDir = dirToOpp;
    f.isCrouching = (mv.id == MoveId::LowSweep || mv.id == MoveId::CrouchPunch);
    f.isGuardActive = false;
    f.vel.x = dirToOpp.x * mv.lungeSpeed;
    f.vel.z = dirToOpp.z * mv.lungeSpeed;

    if (moveId == MoveId::RageArt) {
        f.rageArtUsed = true;
        hitstopTimer_ = 0.14f;
        DuelEvent ev;
        ev.type = DuelEventType::RageArtUsed;
        ev.pos = {f.pos.x, 1.4f, f.pos.z};
        ev.actor = f.player;
        ev.value = static_cast<int>(mv.damage);
        ev.label = mv.name;
        frameEvents_.push_back(ev);
    }
}

void DuelSimulation::UpdateFighter(int idx, float dt, const DuelCommand& cmd, Vector3 toOpp, Vector3 sidestepAxis) {
    auto& f = fighters_[idx];
    const auto& prof = GetProfile(f.mecha);
    f.animTime += dt;

    // For P0 (left side of screen), moveX > 0 is Forward toward opponent; for P1 (right side), moveX < 0 is Forward!
    float forwardInput = (idx == 0) ? cmd.moveX : -cmd.moveX;
    float targetYaw = std::atan2(toOpp.z, toOpp.x);

    // Smoothly track opponent when grounded & able
    if (f.state != FighterActionState::Knockdown && f.state != FighterActionState::Airborne &&
        f.state != FighterActionState::WallSplat && f.state != FighterActionState::Attacking) {
        f.facingYaw += AngleDiff(targetYaw, f.facingYaw) * std::min(1.0f, dt * 14.0f);
    }

    // Handle Wall Splat / Stun / Airborne / Knockdown states
    if (f.state == FighterActionState::WallSplat) {
        f.wallSplatTimer = std::max(0.0f, f.wallSplatTimer - dt);
        f.stunTimer = std::max(0.0f, f.stunTimer - dt);
        f.vel.y -= GRAVITY_3D * 0.5f * dt;
        f.pos.x += f.vel.x * dt;
        f.pos.y = std::max(0.0f, f.pos.y + f.vel.y * dt);
        f.pos.z += f.vel.z * dt;
        f.vel.x *= std::max(0.0f, 1.0f - dt * 5.0f);
        f.vel.z *= std::max(0.0f, 1.0f - dt * 5.0f);
        if (f.stunTimer <= 0.0f) {
            f.pos.y = 0.0f;
            f.vel = {0.0f, 0.0f, 0.0f};
            f.state = FighterActionState::Idle;
        }
        return;
    }

    if (f.state == FighterActionState::Airborne) {
        f.vel.y -= GRAVITY_3D * dt;
        f.pos.x += f.vel.x * dt;
        f.pos.y += f.vel.y * dt;
        f.pos.z += f.vel.z * dt;
        f.vel.x *= std::max(0.0f, 1.0f - dt * 2.2f);
        f.vel.z *= std::max(0.0f, 1.0f - dt * 2.2f);
        if (f.pos.y <= 0.0f) {
            f.pos.y = 0.0f;
            f.vel = {0.0f, 0.0f, 0.0f};
            f.state = FighterActionState::Knockdown;
            f.knockdownTimer = 0.36f;
        }
        return;
    }

    if (f.state == FighterActionState::Knockdown) {
        f.knockdownTimer -= dt;
        if (f.knockdownTimer <= 0.0f) {
            f.state = FighterActionState::Idle;
        }
        return;
    }

    if (f.state == FighterActionState::HitStun || f.state == FighterActionState::BlockStun) {
        f.stunTimer -= dt;
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
        float friction = (f.state == FighterActionState::HitStun) ? 5.5f : 9.0f;
        f.vel.x *= std::max(0.0f, 1.0f - dt * friction);
        f.vel.z *= std::max(0.0f, 1.0f - dt * friction);
        if (f.stunTimer <= 0.0f) {
            f.state = FighterActionState::Idle;
        }
        return;
    }

    // Active Attacking state + Tekken 4 Dial-a-Combo buffering!
    if (f.state == FighterActionState::Attacking) {
        f.moveTimer += dt;
        float totalDur = f.currentMove.startup + f.currentMove.active + f.currentMove.recovery;

        // Buffer next hit in combo string during startup/active/early recovery
        if (f.moveTimer >= f.currentMove.startup * 0.5f) {
            if (cmd.punchPressed) {
                if (f.currentMove.id == MoveId::Jab1) f.bufferedMove = MoveId::Jab2;
                else if (f.currentMove.id == MoveId::Jab2) f.bufferedMove = MoveId::Jab3;
                else if (f.currentMove.id == MoveId::Jab3 && f.mecha == MechaId::MechaKastil) f.bufferedMove = MoveId::Jab4;
            } else if (cmd.kickPressed) {
                if (f.currentMove.id == MoveId::Jab2) f.bufferedMove = MoveId::MixupKick;
                else if (f.currentMove.id == MoveId::Kick1) f.bufferedMove = MoveId::Kick2;
                else if (f.currentMove.id == MoveId::Kick2 && f.mecha == MechaId::MechaRara) f.bufferedMove = MoveId::Kick3;
            }
        }

        // Smooth lunge deceleration during attack
        float lungeFade = (f.moveTimer < f.currentMove.startup + f.currentMove.active) ? 4.5f : 11.0f;
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
        f.vel.x *= std::max(0.0f, 1.0f - dt * lungeFade);
        f.vel.z *= std::max(0.0f, 1.0f - dt * lungeFade);

        // Chain buffered combo right as active frames end!
        float chainPoint = f.currentMove.startup + f.currentMove.active + 0.04f;
        if (f.bufferedMove != MoveId::None && f.moveTimer >= chainPoint) {
            MoveId nextMv = f.bufferedMove;
            StartMove(f, nextMv, toOpp);
            return;
        }

        if (f.moveTimer >= totalDur) {
            f.state = FighterActionState::Idle;
            f.currentMove = MoveDef{};
            f.isCrouching = false;
        }
        return;
    }

    // Active 3D Sidestep state (can cancel into an attack for classic Tekken Sidestep Punish!)
    if (f.state == FighterActionState::Sidestep) {
        f.sidestepTimer -= dt;
        f.pos.x += f.sidestepDir.x * prof.sidestepSpeed * dt;
        f.pos.z += f.sidestepDir.z * prof.sidestepSpeed * dt;

        MoveId cancelMove = ChooseMove(f, cmd, forwardInput);
        if (cancelMove != MoveId::None) {
            StartMove(f, cancelMove, toOpp);
            return;
        }
        if (f.sidestepTimer <= 0.0f) {
            f.state = FighterActionState::Idle;
        }
        return;
    }

    // Neutral / Walking / Crouching -> check Attacks, 3D Sidestep, or Movement!
    MoveId reqMove = ChooseMove(f, cmd, forwardInput);
    if (reqMove != MoveId::None) {
        StartMove(f, reqMove, toOpp);
        return;
    }

    if (cmd.sidestepUp && !cmd.crouchHeld) {
        f.state = FighterActionState::Sidestep;
        f.sidestepTimer = 0.28f;
        f.sidestepDir = sidestepAxis;
        f.isCrouching = false;
        f.isGuardActive = false;
        return;
    }

    if (cmd.crouchHeld) {
        f.state = FighterActionState::Crouch;
        f.isCrouching = true;
        f.isGuardActive = true; // Crouching guards Low attacks & ducks High attacks!
        f.vel = {0.0f, 0.0f, 0.0f};
        return;
    }

    f.isCrouching = false;
    if (forwardInput > 0.16f) {
        f.state = FighterActionState::WalkForward;
        f.isGuardActive = false;
        f.vel = {toOpp.x * prof.walkSpeed * forwardInput, 0.0f, toOpp.z * prof.walkSpeed * forwardInput};
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
    } else if (forwardInput < -0.16f) {
        f.state = FighterActionState::WalkBack;
        f.isGuardActive = true; // Tekken-style Back-to-Block (guards High & Mid!)
        float backSpeed = prof.walkSpeed * 0.78f * (-forwardInput);
        f.vel = {-toOpp.x * backSpeed, 0.0f, -toOpp.z * backSpeed};
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
    } else {
        f.state = FighterActionState::Idle;
        f.isGuardActive = true; // Tekken 4 Neutral Auto-Guard against standing highs/mids!
        f.vel = {0.0f, 0.0f, 0.0f};
    }
}

void DuelSimulation::ResolveAttacks() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& atk = fighters_[i];
        int vicIdx = 1 - i;
        auto& vic = fighters_[vicIdx];

        if (atk.state != FighterActionState::Attacking || atk.moveHitConnected) continue;

        const auto& mv = atk.currentMove;
        if (atk.moveTimer < mv.startup || atk.moveTimer > mv.startup + mv.active) continue;

        // Invulnerable while lying knocked down on floor
        if (vic.state == FighterActionState::Knockdown) continue;

        Vector3 toVic{vic.pos.x - atk.pos.x, 0.0f, vic.pos.z - atk.pos.z};
        float dist = VecLenXZ(toVic);
        if (dist > mv.range) continue;

        // 3D Alignment check -> Sidestepping perpendicular evades linear attacks!
        Vector3 dirToVic = NormalizeXZ(toVic, atk.attackDir);
        float alignDot = atk.attackDir.x * dirToVic.x + atk.attackDir.z * dirToVic.z;
        float minDot = mv.homing ? 0.45f : 0.88f;
        if (vic.state == FighterActionState::Sidestep && !mv.homing && alignDot < 0.94f) {
            atk.moveHitConnected = true; // Whiffed cleanly!
            DuelEvent ev;
            ev.type = DuelEventType::SidestepEvade;
            ev.pos = {vic.pos.x, 1.1f, vic.pos.z};
            ev.actor = vic.player;
            ev.label = "SIDESTEP!";
            frameEvents_.push_back(ev);
            continue;
        }
        if (alignDot < minDot) continue;

        // High attacks & Throws cleanly whiff over crouching opponents!
        if ((mv.level == HitLevel::High || mv.level == HitLevel::Throw) && vic.isCrouching && vic.pos.y < 0.2f) {
            continue;
        }

        // Throws don't grab airborne opponents
        if (mv.level == HitLevel::Throw && vic.pos.y > 0.25f) {
            continue;
        }

        atk.moveHitConnected = true;
        Vector3 hitPos{(atk.pos.x + vic.pos.x) * 0.5f,
                       (mv.level == HitLevel::Low) ? 0.45f : (1.15f + vic.pos.y),
                       (atk.pos.z + vic.pos.z) * 0.5f};

        // Check Tekken 4 High/Mid/Low Blocking rules!
        bool blocked = false;
        if (vic.isGuardActive && vic.pos.y < 0.1f && vic.state != FighterActionState::Attacking &&
            vic.state != FighterActionState::HitStun && vic.state != FighterActionState::WallSplat) {
            if (mv.level == HitLevel::Low) {
                blocked = vic.isCrouching; // Only Crouch blocks Low!
            } else if (mv.level == HitLevel::High || mv.level == HitLevel::Mid) {
                blocked = !vic.isCrouching; // Standing / Walking Back blocks High & Mid!
            } else if (mv.level == HitLevel::Throw) {
                blocked = false; // Throws break standing guard!
            }
        }

        if (blocked) {
            float chip = (mv.id == MoveId::RageArt) ? 10.0f : ((mv.wallSplat || mv.damage >= 18.0f) ? 2.0f : 0.0f);
            if (chip > 0.0f) {
                vic.hp = std::max(1.0f, vic.hp - chip); // Chip never KOs
                vic.trailHoldTimer = 0.25f;
            }
            vic.state = FighterActionState::BlockStun;
            vic.stunTimer = 0.16f;
            vic.vel = {dirToVic.x * mv.pushback * 0.65f, 0.0f, dirToVic.z * mv.pushback * 0.65f};
            hitstopTimer_ = 0.045f;

            DuelEvent ev;
            ev.type = DuelEventType::HitBlocked;
            ev.pos = hitPos;
            ev.actor = vic.player;
            ev.value = static_cast<int>(chip);
            ev.label = "GUARD";
            frameEvents_.push_back(ev);
        } else {
            // Counter-Hit if victim was in attack startup!
            bool counterHit = (vic.state == FighterActionState::Attacking &&
                               vic.moveTimer < vic.currentMove.startup);
            ApplyCleanHit(i, vicIdx, mv, counterHit, hitPos);
        }
    }
}

void DuelSimulation::ApplyCleanHit(int atkIdx, int vicIdx, const MoveDef& mv, bool counterHit, Vector3 hitPos) {
    auto& atk = fighters_[atkIdx];
    auto& vic = fighters_[vicIdx];

    Vector3 dir = NormalizeXZ({vic.pos.x - atk.pos.x, 0.0f, vic.pos.z - atk.pos.z}, atk.attackDir);

    // Tekken-style combo damage scaling so juggles are rewarding & fair
    int hitNum = atk.comboHits + 1;
    float scale = (hitNum == 1) ? 1.0f : (hitNum == 2 ? 0.85f : (hitNum == 3 ? 0.70f : 0.55f));
    if (counterHit) scale *= 1.25f;

    float finalDmg = std::max(4.0f, std::round(mv.damage * scale));
    vic.hp = std::max(0.0f, vic.hp - finalDmg);
    vic.trailHoldTimer = 0.52f;
    vic.hitFlashTimer = 0.20f;
    vic.currentMove = MoveDef{};
    vic.bufferedMove = MoveId::None;
    vic.isGuardActive = false;

    atk.comboHits = hitNum;
    atk.comboDamage += static_cast<int>(finalDmg);
    atk.comboDisplayTimer = 1.65f;
    atk.totalHitsLanded++;
    if (atk.comboHits > atk.maxCombo) atk.maxCombo = atk.comboHits;

    bool launched = false;
    if (mv.launchVelY > 0.1f) {
        vic.state = FighterActionState::Airborne;
        vic.vel = {dir.x * mv.pushback, mv.launchVelY, dir.z * mv.pushback};
        vic.pos.y = std::max(vic.pos.y, 0.12f);
        launched = true;
    } else if (vic.pos.y > 0.12f || vic.state == FighterActionState::Airborne) {
        // Air Juggle follow-up pop!
        float juggleUp = std::max(2.0f, 4.6f - static_cast<float>(hitNum) * 0.55f);
        vic.state = FighterActionState::Airborne;
        vic.vel = {dir.x * (mv.pushback * 1.15f), juggleUp, dir.z * (mv.pushback * 1.15f)};
    } else {
        vic.state = FighterActionState::HitStun;
        vic.stunTimer = (mv.wallSplat || counterHit) ? 0.34f : 0.24f;
        float kb = mv.pushback * (counterHit ? 1.2f : 1.0f);
        vic.vel = {dir.x * kb, 0.0f, dir.z * kb};
    }

    hitstopTimer_ = (launched || counterHit || mv.wallSplat || mv.level == HitLevel::Throw) ? 0.085f : 0.050f;

    DuelEvent ev;
    ev.pos = hitPos;
    ev.actor = atk.player;
    ev.value = static_cast<int>(finalDmg);
    if (mv.level == HitLevel::Throw) {
        ev.type = DuelEventType::ThrowLanded;
        ev.label = mv.name;
    } else if (launched) {
        ev.type = DuelEventType::LauncherHit;
        ev.label = "LAUNCHER!";
    } else if (counterHit) {
        ev.type = DuelEventType::CounterHit;
        ev.label = "COUNTER!";
    } else if (mv.level == HitLevel::Low) {
        ev.type = DuelEventType::LowHit;
        ev.label = "LOW HIT!";
    } else {
        ev.type = DuelEventType::HitLanded;
        ev.label = mv.name;
    }
    frameEvents_.push_back(ev);
}

void DuelSimulation::FinishRound(PlayerId winner) {
    roundOver_ = true;
    roundWinner_ = winner;
    roundsWon_[static_cast<int>(winner)]++;

    int wIdx = static_cast<int>(winner);
    int lIdx = 1 - wIdx;
    perfectRound_ = (fighters_[wIdx].hp >= fighters_[wIdx].maxHp - 0.1f);
    fighters_[wIdx].state = FighterActionState::Victory;
    fighters_[lIdx].state = FighterActionState::Knockdown;
    fighters_[lIdx].pos.y = 0.0f;

    DuelEvent ev;
    ev.type = DuelEventType::RoundEnded;
    ev.pos = {fighters_[lIdx].pos.x, 1.2f, fighters_[lIdx].pos.z};
    ev.actor = winner;
    ev.value = roundNumber_;
    ev.label = perfectRound_ ? "PERFECT!" : "K.O.!";
    frameEvents_.push_back(ev);

    if (roundsWon_[wIdx] >= ROUNDS_TO_WIN) {
        matchOver_ = true;
        matchWinner_ = winner;
        DuelEvent mev;
        mev.type = DuelEventType::MatchEnded;
        mev.pos = {0.0f, 1.5f, 0.0f};
        mev.actor = winner;
        frameEvents_.push_back(mev);
    } else {
        roundTransitionTimer_ = 2.2f;
    }
}

const FighterState& DuelSimulation::GetFighter(PlayerId id) const {
    return fighters_[static_cast<int>(id)];
}

FighterState& DuelSimulation::GetFighterMutable(PlayerId id) {
    return fighters_[static_cast<int>(id)];
}

} // namespace duel

} // namespace trp
