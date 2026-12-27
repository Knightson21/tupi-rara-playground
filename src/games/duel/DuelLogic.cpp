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

    const std::array<FighterProfile, FIGHTER_COUNT> PROFILES = {{
        // 0. RYUJI — Karate Mishima (Kazuya/Jin)
        {
            FighterId::Ryuji, "RYUJI", "Mishima",
            "Karate Mishima (Electric Fist & Hell Sweep)",
            "Maju+P: Electric Wind Fist (Petir Launcher!)",
            "MISHIMA",
            FighterStance::KarateMishima, FighterBodyType::AthleticMale,
            false, false, false, false,
            102.0f, 4.15f, 5.9f, 4, 4, 3,
            {238, 198, 166, 255}, {28, 30, 42, 255},
            {246, 244, 240, 255}, {34, 34, 42, 255}, {62, 186, 255, 255}
        },
        // 1. ALINA — Cyber-Valkyrie (Alisa Bosconovitch)
        {
            FighterId::Alina, "ALINA", "Alisa",
            "Cyber-Valkyrie (Sayap Jet & Gergaji Ganda!)",
            "Maju+P: Chainsaw Rush | Maju+K: Rocket Wing Kick!",
            "ALISA STYLE",
            FighterStance::AlisaHover, FighterBodyType::AgileFemale,
            true, false, false, false,
            96.0f, 4.65f, 6.7f, 4, 5, 3,
            {250, 218, 204, 255}, {246, 134, 182, 255},
            {248, 244, 252, 255}, {194, 44, 118, 255}, {58, 236, 255, 255}
        },
        // 2. TAIGA — Taekwondo Master (Hwoarang)
        {
            FighterId::Taiga, "TAIGA", "Hwoarang",
            "Taekwondo Master (Kombo 4-Tendangan K-K-K-K)",
            "Maju+K: Sky Tornado Heel | K-K-K-K: Flamingo Rush!",
            "TAEKWONDO",
            FighterStance::TaekwondoFlamingo, FighterBodyType::LeanMale,
            false, false, false, false,
            98.0f, 4.55f, 6.3f, 3, 5, 3,
            {236, 194, 158, 255}, {208, 62, 42, 255},
            {242, 244, 250, 255}, {38, 64, 138, 255}, {255, 98, 68, 255}
        },
        // 3. BARA — Street Brawler (Paul)
        {
            FighterId::Bara, "BARA", "Paul",
            "Power Brawler (Burning Deathfist & Giant Swing!)",
            "Maju+P: Burning Deathfist (Wall Splat!)",
            "POWER",
            FighterStance::PowerBrawler, FighterBodyType::HeavyMuscular,
            false, false, false, false,
            116.0f, 3.60f, 5.1f, 5, 3, 5,
            {228, 178, 136, 255}, {242, 198, 68, 255},
            {196, 42, 46, 255}, {44, 46, 58, 255}, {255, 168, 42, 255}
        },
        // 4. LEON — Championship Boxer (Steve Fox)
        {
            FighterId::Leon, "LEON", "Steve",
            "Tinju Juara (4-Hit Flicker P-P-P-P & Weave!)",
            "P-P-P-P: Sonic Flicker | Maju+P: Gazelle Hook!",
            "BOXING",
            FighterStance::BoxerPeekaboo, FighterBodyType::AthleticMale,
            false, true, false, false,
            106.0f, 4.35f, 6.4f, 4, 5, 4,
            {240, 202, 172, 255}, {236, 194, 88, 255},
            {44, 108, 214, 255}, {246, 196, 52, 255}, {255, 76, 82, 255}
        },
        // 5. KAEL — Capoeira Acrobat (Eddy Gordo)
        {
            FighterId::Kael, "KAEL", "Eddy",
            "Capoeira Akrobat (Ginga Sway & Handstand Kick!)",
            "Maju+K: Handstand Cartwheel | Bawah+K: Negativa!",
            "CAPOEIRA",
            FighterStance::CapoeiraGinga, FighterBodyType::LeanMale,
            false, false, false, false,
            98.0f, 4.50f, 6.5f, 3, 5, 3,
            {168, 114, 78, 255}, {34, 28, 26, 255},
            {48, 168, 86, 255}, {244, 240, 224, 255}, {252, 214, 54, 255}
        },
        // 6. TARIQ — Desert Falcon CQC (Shaheen!)
        {
            FighterId::Tariq, "TARIQ", "Shaheen",
            "Desert Falcon CQC (Desert Slide & Hopkick!)",
            "Bawah+K: Desert Slide! | Maju+K: Falcon Hopkick!",
            "SHAHEEN",
            FighterStance::DesertFalcon, FighterBodyType::AthleticMale,
            false, false, false, false,
            104.0f, 4.40f, 6.3f, 4, 5, 4,
            {210, 162, 124, 255}, {34, 28, 30, 255},
            {242, 232, 208, 255}, {178, 38, 48, 255}, {246, 188, 62, 255}
        },
        // 7. ZARA — Ancient Mystic Assassin (Zafina!)
        {
            FighterId::Zara, "ZARA", "Zafina",
            "Mystic Tarantula (Cakar Azazel & Tarantula Crawl!)",
            "Maju+P: Azazel Mystic Claw! | Bawah+K: Spider Crawl!",
            "ZAFINA",
            FighterStance::ZafinaTarantula, FighterBodyType::AgileFemale,
            false, false, false, true,
            96.0f, 4.55f, 6.8f, 4, 5, 3,
            {204, 152, 118, 255}, {28, 24, 34, 255},
            {148, 32, 68, 255}, {76, 36, 118, 255}, {198, 68, 255, 255}
        },
        // 8. KENSHIN — Cyber-Samurai Ninja (Yoshimitsu!)
        {
            FighterId::Kenshin, "KENSHIN", "Yoshi",
            "Cyber-Samurai (Pedang Energi & Blade Helicopter!)",
            "Maju+P: Dragonfly Blade Spin! | P-P-P: Flash Katana!",
            "SAMURAI",
            FighterStance::SamuraiSword, FighterBodyType::LeanMale,
            false, false, true, false,
            100.0f, 4.35f, 6.4f, 4, 4, 3,
            {230, 192, 164, 255}, {38, 42, 54, 255},
            {44, 42, 58, 255}, {198, 44, 56, 255}, {64, 248, 164, 255}
        },
        // 9. MEILIN — Baguazhang Kung Fu (Ling Xiaoyu!)
        {
            FighterId::Meilin, "MEILIN", "Xiaoyu",
            "Kung Fu Phoenix (Stance Rendah & Storming Flower!)",
            "Maju+P: Storming Flower! | Maju+K: Mistrust Launch!",
            "KUNG FU",
            FighterStance::PhoenixKungFu, FighterBodyType::AgileFemale,
            false, false, false, false,
            94.0f, 4.75f, 6.9f, 3, 5, 3,
            {248, 214, 190, 255}, {32, 26, 32, 255},
            {218, 44, 62, 255}, {246, 198, 56, 255}, {255, 162, 72, 255}
        },
        // 10. DRAGO — Jeet Kune Do Dragon (Marshall Law!)
        {
            FighterId::Drago, "DRAGO", "Law",
            "Jeet Kune Do (4-Hit Dragon Rush & Somersault Flip!)",
            "Maju+K: Dragon Somersault Flip! | P-P-P-P: Rush!",
            "DRAGON",
            FighterStance::DragonJKD, FighterBodyType::LeanMale,
            false, false, false, false,
            100.0f, 4.60f, 6.3f, 4, 5, 3,
            {232, 188, 152, 255}, {28, 26, 30, 255},
            {244, 200, 44, 255}, {32, 32, 38, 255}, {255, 92, 46, 255}
        },
        // 11. SERGEI — Sambo Commando (Dragunov!)
        {
            FighterId::Sergei, "SERGEI", "Dragunov",
            "Komando Sambo (Running Wrath & Siberian Low!)",
            "Maju+P: Running Wrath Superman Punch! (Wall Splat!)",
            "SAMBO",
            FighterStance::SamboCommando, FighterBodyType::AthleticMale,
            false, false, false, false,
            110.0f, 4.20f, 5.8f, 5, 4, 4,
            {238, 212, 196, 255}, {36, 36, 44, 255},
            {44, 58, 86, 255}, {178, 38, 48, 255}, {122, 198, 255, 255}
        },
        // 12. TITAN — Lucha Jaguar Wrestler (King!)
        {
            FighterId::Titan, "TITAN", "King",
            "Pegulat Jaguar (Rolling Death Cradle & Drop Kick!)",
            "P+K: Rolling Death Cradle (29 Dmg!) | Maju+K: Dropkick!",
            "WRESTLER",
            FighterStance::LuchaWrestler, FighterBodyType::HeavyMuscular,
            false, false, false, false,
            118.0f, 3.70f, 5.2f, 5, 3, 5,
            {218, 166, 122, 255}, {238, 174, 52, 255},
            {38, 152, 92, 255}, {246, 198, 48, 255}, {255, 196, 48, 255}
        },
        // 13. CLAIRE — Elegant Savate Acrobat (Lili!)
        {
            FighterId::Claire, "CLAIRE", "Lili",
            "Savate Akrobat (Matterhorn Kick & Sidestep Tercepat!)",
            "Maju+K: Matterhorn Ascension! | Sidestep Tercepat!",
            "SAVATE",
            FighterStance::ElegantSavate, FighterBodyType::AgileFemale,
            false, false, false, false,
            96.0f, 4.65f, 7.2f, 4, 5, 3,
            {250, 222, 206, 255}, {248, 216, 108, 255},
            {248, 246, 252, 255}, {198, 38, 62, 255}, {255, 134, 174, 255}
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

const FighterProfile& DuelSimulation::GetProfile(FighterId id) {
    int idx = std::clamp(static_cast<int>(id), 0, FIGHTER_COUNT - 1);
    return PROFILES[idx];
}

MoveDef DuelSimulation::GetMove(FighterId fighter, MoveId move) {
    switch (fighter) {
        // ================================================================
        // 0. RYUJI — Karate Mishima (Kazuya / Jin)
        // ================================================================
        case FighterId::Ryuji:
            switch (move) {
                case MoveId::Jab1:           return {move, "Flash Jab 1",          HitLevel::High,  MoveAnimStyle::LeftJab,          0.08f, 0.08f, 0.16f,  8.0f, 1.88f, 1.9f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Flash Punch 2",        HitLevel::High,  MoveAnimStyle::RightStraight,    0.09f, 0.08f, 0.18f, 10.0f, 1.98f, 2.3f, 2.0f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Mishima Spin Fist",    HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.12f, 0.10f, 0.24f, 14.0f, 2.08f, 2.8f, 4.6f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Demon Fang Low",       HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.13f, 0.09f, 0.25f, 12.0f, 2.05f, 2.1f, 2.4f, 0.0f, true,  false, false};
                case MoveId::Kick1:          return {move, "Karate Front Kick",    HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.11f, 0.09f, 0.21f, 11.0f, 2.08f, 2.2f, 2.4f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Tsunami Heel Kick",    HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.13f, 0.10f, 0.25f, 15.0f, 2.20f, 2.7f, 4.9f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "ELECTRIC WIND FIST!",  HitLevel::Mid,   MoveAnimStyle::ElectricUppercut, 0.12f, 0.10f, 0.25f, 17.0f, 2.12f, 3.6f, 2.2f, 7.2f, false, false, false};
                case MoveId::ForwardKick:    return {move, "Demon Steel Pedal",    HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.14f, 0.10f, 0.27f, 18.0f, 2.28f, 3.5f, 5.8f, 0.0f, false, true,  false};
                case MoveId::CrouchPunch:    return {move, "Twin Piston Upper",    HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.20f, 11.0f, 1.80f, 1.6f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "HELL SWEEP!",          HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.13f, 0.10f, 0.27f, 14.0f, 2.18f, 2.9f, 3.0f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Demon Counter Palm",   HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.12f, 0.09f, 0.23f, 15.0f, 2.00f, 1.8f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Lightning Step Hook",  HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.11f, 0.09f, 0.22f, 15.0f, 2.15f, 2.8f, 3.8f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Ippon Seoi Throw!",    HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.11f, 0.09f, 0.30f, 21.0f, 1.78f, 1.3f, 4.6f, 3.3f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: LIGHTNING GOD FIST!", HitLevel::Mid, MoveAnimStyle::ElectricUppercut, 0.14f, 0.16f, 0.34f, 33.0f, 2.52f, 4.6f, 6.6f, 7.8f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 1. ALINA — Cyber-Valkyrie (Alisa Bosconovitch)
        // ================================================================
        case FighterId::Alina:
            switch (move) {
                case MoveId::Jab1:           return {move, "Cyber Saw Slash 1",    HitLevel::High,  MoveAnimStyle::DualSawSlash,     0.08f, 0.08f, 0.15f,  8.0f, 2.02f, 2.2f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Cross Saw Slash 2",    HitLevel::Mid,   MoveAnimStyle::DualSawSlash,     0.09f, 0.08f, 0.17f,  9.0f, 2.12f, 2.5f, 1.8f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "TWIN SHREDDER SAW!",   HitLevel::Mid,   MoveAnimStyle::ChainsawRush,     0.11f, 0.14f, 0.24f,  9.0f, 2.25f, 3.2f, 4.4f, 0.0f, true,  true,  true};
                case MoveId::MixupKick:      return {move, "Thruster Launch Kick", HitLevel::Mid,   MoveAnimStyle::FlyingWingKick,   0.12f, 0.10f, 0.25f, 13.0f, 2.20f, 3.0f, 2.0f, 6.8f, false, false, false};
                case MoveId::Kick1:          return {move, "Valkyrie Snap Kick",   HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.10f, 0.08f, 0.18f,  9.0f, 2.12f, 2.4f, 1.8f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Wing Crescent Heel",   HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.11f, 0.09f, 0.20f, 11.0f, 2.22f, 2.6f, 2.4f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "Aerial Wing Finish!",  HitLevel::Mid,   MoveAnimStyle::FlyingWingKick,   0.12f, 0.11f, 0.25f, 15.0f, 2.38f, 3.8f, 5.4f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "CHAINSAW DESTRUCTIVE!",HitLevel::Mid,   MoveAnimStyle::ChainsawRush,     0.12f, 0.16f, 0.26f, 10.0f, 2.38f, 4.4f, 5.2f, 0.0f, false, true,  true};
                case MoveId::ForwardKick:    return {move, "ROCKET WING DIVE!",    HitLevel::Mid,   MoveAnimStyle::FlyingWingKick,   0.13f, 0.11f, 0.26f, 16.0f, 2.48f, 4.9f, 2.3f, 7.2f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Cyber Saw",     HitLevel::Mid,   MoveAnimStyle::DualSawSlash,     0.10f, 0.08f, 0.19f, 11.0f, 1.95f, 1.9f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "JET BOOSTER SLIDE!",   HitLevel::Low,   MoveAnimStyle::ThrusterSlide,    0.12f, 0.12f, 0.26f, 13.0f, 2.50f, 5.2f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Backflip Thruster!",   HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.20f, 1.6f, 5.0f, 6.2f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Wing Cyclone Saw!",    HitLevel::Mid,   MoveAnimStyle::ChainsawRush,     0.11f, 0.12f, 0.22f, 14.0f, 2.28f, 3.2f, 4.0f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Rocket Boost Slam!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.28f, 20.0f, 1.82f, 1.6f, 5.0f, 3.8f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: VALKYRIE CHAINSAW!", HitLevel::Mid, MoveAnimStyle::ChainsawRush, 0.13f, 0.18f, 0.34f, 19.0f, 2.68f, 5.4f, 6.6f, 7.8f, true, true, true};
                default: break;
            }
            break;

        // ================================================================
        // 2. TAIGA — Taekwondo Master (Hwoarang)
        // ================================================================
        case FighterId::Taiga:
            switch (move) {
                case MoveId::Jab1:           return {move, "Quick Snap Jab",       HitLevel::High,  MoveAnimStyle::LeftJab,          0.08f, 0.07f, 0.15f,  7.0f, 1.82f, 1.9f, 1.4f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Cross Fist",           HitLevel::High,  MoveAnimStyle::RightStraight,    0.08f, 0.07f, 0.17f,  9.0f, 1.92f, 2.2f, 1.6f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Spin Back Kick",       HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.11f, 0.09f, 0.23f, 14.0f, 2.18f, 2.8f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Peacekeeper Launch",   HitLevel::Mid,   MoveAnimStyle::HighKick,         0.12f, 0.09f, 0.25f, 14.0f, 2.18f, 2.8f, 2.1f, 6.8f, false, false, false};
                case MoveId::Kick1:          return {move, "Flamingo Snap 1",      HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.09f, 0.08f, 0.16f,  8.0f, 2.15f, 2.4f, 1.6f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Flamingo Low 2",       HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.10f, 0.08f, 0.18f,  9.0f, 2.18f, 2.2f, 1.6f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "Flamingo High 3",      HitLevel::High,  MoveAnimStyle::HighKick,         0.10f, 0.08f, 0.20f, 10.0f, 2.25f, 2.5f, 2.0f, 0.0f, true,  false, false};
                case MoveId::Kick4:          return {move, "SKY TORNADO FINISH!",  HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.27f, 16.0f, 2.36f, 3.2f, 6.0f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "Plasma Blade Palm",    HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.11f, 0.09f, 0.22f, 13.0f, 2.08f, 3.6f, 4.4f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "SKY TORNADO HEEL!",    HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.26f, 16.0f, 2.30f, 3.4f, 2.2f, 7.3f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Elbow Cut",     HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 10.0f, 1.78f, 1.5f, 2.0f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "Whipping Low Kick",    HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.12f, 0.10f, 0.24f, 12.0f, 2.28f, 2.7f, 2.4f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Backlash Crescent!",   HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.22f, 1.9f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Flamingo Step Kick",   HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.10f, 0.09f, 0.22f, 14.0f, 2.25f, 3.0f, 3.8f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Hurricanrana Flip!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.28f, 20.0f, 1.78f, 1.5f, 4.8f, 3.6f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: FLAMINGO HURRICANE!", HitLevel::Mid, MoveAnimStyle::SpinHeelKick, 0.13f, 0.16f, 0.34f, 32.0f, 2.55f, 4.9f, 6.4f, 7.9f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 3. BARA — Power Brawler (Paul)
        // ================================================================
        case FighterId::Bara:
            switch (move) {
                case MoveId::Jab1:           return {move, "Heavy Hook Left",      HitLevel::High,  MoveAnimStyle::LeftJab,          0.11f, 0.09f, 0.20f, 10.0f, 1.96f, 1.8f, 2.0f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Heavy Cross Right",    HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.12f, 0.09f, 0.22f, 12.0f, 2.05f, 2.3f, 2.6f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Demolition Hammer!",   HitLevel::Mid,   MoveAnimStyle::OverheadSlam,     0.15f, 0.11f, 0.29f, 18.0f, 2.18f, 2.7f, 5.6f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Titan Knee Smash",     HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.14f, 0.10f, 0.25f, 15.0f, 2.08f, 2.8f, 4.6f, 0.0f, false, true,  false};
                case MoveId::Kick1:          return {move, "Iron Boot Kick",       HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.14f, 0.10f, 0.23f, 13.0f, 2.08f, 2.2f, 3.0f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Brawler Axe Slam",     HitLevel::Mid,   MoveAnimStyle::OverheadSlam,     0.16f, 0.10f, 0.29f, 17.0f, 2.18f, 2.8f, 5.8f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "BURNING DEATHFIST!!",  HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.15f, 0.11f, 0.31f, 26.0f, 2.36f, 4.4f, 7.4f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "Iron Shoulder Ram",    HitLevel::Mid,   MoveAnimStyle::ShoulderRam,      0.15f, 0.12f, 0.28f, 20.0f, 2.28f, 4.6f, 6.4f, 0.0f, false, true,  false};
                case MoveId::CrouchPunch:    return {move, "Shredder Uppercut!",   HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.13f, 0.09f, 0.24f, 14.0f, 1.90f, 1.6f, 2.4f, 6.6f, false, false, false};
                case MoveId::LowSweep:       return {move, "Earthquake Stomp",     HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.15f, 0.11f, 0.29f, 16.0f, 2.22f, 2.2f, 3.2f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Phoenix Upper Launch!",HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.14f, 0.10f, 0.27f, 18.0f, 2.08f, 2.1f, 2.2f, 7.3f, true,  false, false};
                case MoveId::SidestepStrike: return {move, "Lariat Clothesline!",  HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.13f, 0.10f, 0.26f, 18.0f, 2.22f, 3.2f, 5.6f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "GIANT SWING SLAM!!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.12f, 0.10f, 0.34f, 26.0f, 1.92f, 1.5f, 6.4f, 3.9f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: PHOENIX METEOR!", HitLevel::Mid, MoveAnimStyle::OverheadSlam, 0.16f, 0.16f, 0.36f, 36.0f, 2.60f, 4.7f, 7.8f, 7.4f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 4. LEON — Championship Boxer (Steve Fox)
        // ================================================================
        case FighterId::Leon:
            switch (move) {
                case MoveId::Jab1:           return {move, "Flicker Jab 1",        HitLevel::High,  MoveAnimStyle::LeftJab,          0.08f, 0.07f, 0.14f,  8.0f, 1.98f, 2.1f, 1.4f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Speed Cross 2",        HitLevel::High,  MoveAnimStyle::RightStraight,    0.08f, 0.07f, 0.15f,  9.0f, 2.06f, 2.2f, 1.6f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Body Hook 3",          HitLevel::Mid,   MoveAnimStyle::WeaveHook,        0.09f, 0.08f, 0.17f, 10.0f, 2.12f, 2.4f, 2.0f, 0.0f, true,  false, false};
                case MoveId::Jab4:           return {move, "SONIC UPPER FINISH!",  HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.12f, 0.10f, 0.26f, 16.0f, 2.24f, 3.2f, 5.8f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Weave Liver Blow",     HitLevel::Mid,   MoveAnimStyle::WeaveHook,        0.11f, 0.09f, 0.22f, 15.0f, 2.10f, 2.8f, 5.0f, 0.0f, false, true,  false};
                case MoveId::Kick1:          return {move, "Peekaboo Duck Hook",   HitLevel::Mid,   MoveAnimStyle::WeaveHook,        0.10f, 0.08f, 0.19f, 11.0f, 2.06f, 2.6f, 2.2f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Champion Straight",    HitLevel::High,  MoveAnimStyle::RightStraight,    0.11f, 0.09f, 0.22f, 14.0f, 2.18f, 3.0f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "GAZELLE WEAVE HOOK!",  HitLevel::Mid,   MoveAnimStyle::WeaveHook,        0.12f, 0.10f, 0.25f, 20.0f, 2.30f, 4.2f, 6.2f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "DEMPSEY UPPER LAUNCH!",HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.13f, 0.10f, 0.25f, 16.0f, 2.15f, 3.3f, 2.1f, 7.1f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Crouch Bolo Upper",    HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 11.0f, 1.92f, 1.7f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "Low Ankle Hook",       HitLevel::Low,   MoveAnimStyle::WeaveHook,        0.12f, 0.09f, 0.23f, 12.0f, 2.10f, 2.5f, 2.4f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Counter Bolo Hook!",   HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.11f, 0.09f, 0.22f, 16.0f, 2.12f, 1.9f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Sway Counter Hook!",   HitLevel::Mid,   MoveAnimStyle::WeaveHook,        0.10f, 0.09f, 0.20f, 16.0f, 2.20f, 3.2f, 4.4f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Clinch Body Breaker!", HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.11f, 0.09f, 0.30f, 21.0f, 1.82f, 1.3f, 5.0f, 3.4f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: DEMPSEY RUSH!", HitLevel::Mid, MoveAnimStyle::WeaveHook,       0.13f, 0.18f, 0.34f, 18.0f, 2.52f, 4.9f, 6.8f, 7.5f, true, true, true};
                default: break;
            }
            break;

        // ================================================================
        // 5. KAEL — Capoeira Acrobat (Eddy Gordo)
        // ================================================================
        case FighterId::Kael:
            switch (move) {
                case MoveId::Jab1:           return {move, "Ginga Palm 1",         HitLevel::High,  MoveAnimStyle::LeftJab,          0.09f, 0.08f, 0.16f,  8.0f, 1.86f, 2.0f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Capoeira Elbow 2",     HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.10f, 0.08f, 0.18f, 10.0f, 1.96f, 2.3f, 2.0f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Roda Backhand!",       HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.12f, 0.09f, 0.23f, 14.0f, 2.12f, 2.8f, 4.6f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Handstand Launch!",    HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.12f, 0.10f, 0.25f, 14.0f, 2.24f, 3.0f, 2.2f, 6.9f, false, false, false};
                case MoveId::Kick1:          return {move, "Ginga Low Kick 1",     HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.11f, 0.08f, 0.18f,  9.0f, 2.16f, 2.5f, 1.8f, 0.0f, true,  false, false};
                case MoveId::Kick2:          return {move, "Inverted Spin 2",      HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.11f, 0.09f, 0.21f, 11.0f, 2.24f, 2.8f, 2.4f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "RODA ROUNDHOUSE!",     HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.26f, 16.0f, 2.36f, 3.4f, 5.6f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "Acrobatic Dive Palm",  HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.11f, 0.09f, 0.23f, 14.0f, 2.15f, 3.9f, 4.6f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "CARTWHEEL LAUNCHER!",  HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.13f, 0.11f, 0.26f, 16.0f, 2.38f, 3.8f, 2.2f, 7.4f, true,  false, false};
                case MoveId::CrouchPunch:    return {move, "Negativa Rising Palm", HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 10.0f, 1.85f, 1.7f, 2.0f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "NEGATIVA LOW SWEEP!",  HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.12f, 0.11f, 0.25f, 14.0f, 2.42f, 3.6f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Back-Handspring Kick!",HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.24f, 1.8f, 5.2f, 6.2f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Ginga Tornado Spin!",  HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.11f, 0.10f, 0.23f, 15.0f, 2.30f, 3.2f, 4.2f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Scissors Takedown!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.29f, 21.0f, 1.84f, 1.6f, 5.0f, 3.7f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: RODA TORNADO!", HitLevel::Mid, MoveAnimStyle::GingaCartwheel,  0.13f, 0.17f, 0.34f, 33.0f, 2.60f, 5.0f, 6.6f, 8.0f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 6. TARIQ — Desert Falcon CQC (Shaheen!)
        // ================================================================
        case FighterId::Tariq:
            switch (move) {
                case MoveId::Jab1:           return {move, "Falcon CQC Jab 1",     HitLevel::High,  MoveAnimStyle::LeftJab,          0.08f, 0.08f, 0.15f,  8.0f, 1.94f, 2.0f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Desert Cross 2",       HitLevel::High,  MoveAnimStyle::RightStraight,    0.09f, 0.08f, 0.17f, 10.0f, 2.02f, 2.3f, 1.8f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Sandstorm Elbow 3",    HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.11f, 0.09f, 0.23f, 15.0f, 2.12f, 2.8f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Falcon Knee Mixup",    HitLevel::Mid,   MoveAnimStyle::HopkickLaunch,    0.12f, 0.09f, 0.25f, 14.0f, 2.18f, 2.9f, 2.1f, 6.9f, false, false, false};
                case MoveId::Kick1:          return {move, "Magic 4 Snap Kick",    HitLevel::High,  MoveAnimStyle::FrontKick,        0.09f, 0.08f, 0.19f, 11.0f, 2.16f, 2.3f, 2.2f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Oasis Crescent Heel",  HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.26f, 2.9f, 5.0f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "SANDSTORM RUSH!",      HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.12f, 0.10f, 0.25f, 18.0f, 2.26f, 4.2f, 6.0f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "FALCON HOPKICK!",      HitLevel::Mid,   MoveAnimStyle::HopkickLaunch,    0.12f, 0.10f, 0.25f, 17.0f, 2.28f, 3.6f, 2.2f, 7.4f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "CQC Rising Upper",     HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 11.0f, 1.88f, 1.6f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "DESERT SLIDE!!",       HitLevel::Low,   MoveAnimStyle::DesertSlide,      0.11f, 0.13f, 0.26f, 15.0f, 2.62f, 5.6f, 3.2f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Silent Mirage Back",   HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.12f, 0.09f, 0.23f, 15.0f, 2.18f, 2.0f, 5.0f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Mirage Step Slash!",   HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.10f, 0.09f, 0.21f, 15.0f, 2.22f, 3.2f, 4.2f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "DESERT SURF RIDE!",    HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.30f, 22.0f, 1.84f, 1.5f, 5.4f, 3.6f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: FALCON SANDSTORM!", HitLevel::Mid, MoveAnimStyle::HopkickLaunch, 0.13f, 0.16f, 0.34f, 34.0f, 2.58f, 5.0f, 6.8f, 7.9f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 7. ZARA — Ancient Mystic Assassin (Zafina!)
        // ================================================================
        case FighterId::Zara:
            switch (move) {
                case MoveId::Jab1:           return {move, "Mantis Scratch 1",     HitLevel::High,  MoveAnimStyle::MysticClaw,       0.08f, 0.08f, 0.15f,  8.0f, 2.00f, 2.1f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Serpent Fang 2",       HitLevel::Mid,   MoveAnimStyle::MysticClaw,       0.09f, 0.08f, 0.17f, 10.0f, 2.10f, 2.4f, 1.9f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "AZAZEL REND 3!",       HitLevel::Mid,   MoveAnimStyle::MysticClaw,       0.12f, 0.10f, 0.24f, 15.0f, 2.28f, 3.2f, 5.0f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Scarecrow Launch!",    HitLevel::Mid,   MoveAnimStyle::HighKick,         0.12f, 0.09f, 0.25f, 14.0f, 2.24f, 2.8f, 2.0f, 7.0f, false, false, false};
                case MoveId::Kick1:          return {move, "Mantis Whip 1",        HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.10f, 0.08f, 0.18f,  9.0f, 2.14f, 2.3f, 1.8f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Tarantula Trip 2",     HitLevel::Low,   MoveAnimStyle::SpiderCrawl,      0.11f, 0.09f, 0.20f, 10.0f, 2.26f, 2.9f, 2.0f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "Mystic Moon Heel!",    HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.25f, 15.0f, 2.34f, 3.2f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "AZAZEL MYSTIC CLAW!",  HitLevel::Mid,   MoveAnimStyle::MysticClaw,       0.12f, 0.11f, 0.26f, 20.0f, 2.48f, 4.4f, 6.2f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "SCARECROW RISING!",    HitLevel::Mid,   MoveAnimStyle::HighKick,         0.13f, 0.10f, 0.26f, 16.0f, 2.32f, 3.4f, 2.1f, 7.3f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Viper Rising Claw",    HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 11.0f, 1.98f, 1.8f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "TARANTULA CRAWL!!",    HitLevel::Low,   MoveAnimStyle::SpiderCrawl,      0.11f, 0.13f, 0.25f, 14.0f, 2.54f, 4.8f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Serpent Backflip!",    HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.24f, 1.8f, 5.0f, 6.4f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Baha'i Mirage Claw!",  HitLevel::Mid,   MoveAnimStyle::MysticClaw,       0.10f, 0.10f, 0.22f, 16.0f, 2.36f, 3.4f, 4.4f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Cursed Coil Slam!",    HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.29f, 21.0f, 1.86f, 1.6f, 5.2f, 3.8f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: AZAZEL ECLIPSE!", HitLevel::Mid, MoveAnimStyle::MysticClaw,    0.13f, 0.17f, 0.34f, 34.0f, 2.66f, 5.2f, 6.8f, 7.9f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 8. KENSHIN — Cyber-Samurai Ninja (Yoshimitsu!)
        // ================================================================
        case FighterId::Kenshin:
            switch (move) {
                case MoveId::Jab1:           return {move, "Manji Slash 1",        HitLevel::High,  MoveAnimStyle::KatanaSlash,      0.08f, 0.08f, 0.16f,  8.0f, 2.08f, 2.0f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Cross Blade 2",        HitLevel::Mid,   MoveAnimStyle::KatanaSlash,      0.09f, 0.08f, 0.18f, 10.0f, 2.18f, 2.4f, 1.9f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "FLASH KATANA 3!",      HitLevel::Mid,   MoveAnimStyle::KatanaSlash,      0.11f, 0.10f, 0.24f, 15.0f, 2.32f, 3.0f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Ninja Launch Kick",    HitLevel::Mid,   MoveAnimStyle::HopkickLaunch,    0.12f, 0.09f, 0.25f, 14.0f, 2.18f, 2.8f, 2.1f, 6.9f, false, false, false};
                case MoveId::Kick1:          return {move, "Shinobi Snap Kick",    HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.10f, 0.08f, 0.19f, 10.0f, 2.12f, 2.3f, 2.0f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Manji Spin Heel",      HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.24f, 15.0f, 2.24f, 2.8f, 5.0f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "DRAGONFLY BLADE SPIN!",HitLevel::Mid,   MoveAnimStyle::BladeSpin,        0.12f, 0.16f, 0.27f, 10.0f, 2.42f, 4.2f, 5.2f, 0.0f, true,  true,  true};
                case MoveId::ForwardKick:    return {move, "FLEA JUMP LAUNCH!",    HitLevel::Mid,   MoveAnimStyle::HopkickLaunch,    0.12f, 0.10f, 0.26f, 16.0f, 2.30f, 3.8f, 2.2f, 7.3f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Hilt Cut",      HitLevel::Mid,   MoveAnimStyle::KatanaSlash,      0.10f, 0.08f, 0.19f, 11.0f, 2.04f, 1.7f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "Sweeping Blade Cut!",  HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.12f, 0.10f, 0.26f, 14.0f, 2.38f, 3.0f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Sword Flash Counter!", HitLevel::Mid,   MoveAnimStyle::KatanaSlash,      0.10f, 0.09f, 0.24f, 16.0f, 2.18f, 1.8f, 5.4f, 6.2f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Shadow Step Slash!",   HitLevel::Mid,   MoveAnimStyle::KatanaSlash,      0.10f, 0.09f, 0.22f, 16.0f, 2.30f, 3.2f, 4.4f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Rainbow Drop Slam!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.30f, 21.0f, 1.82f, 1.5f, 5.0f, 3.8f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: MANJI SOUL SLASH!", HitLevel::Mid, MoveAnimStyle::BladeSpin,   0.13f, 0.18f, 0.34f, 19.0f, 2.66f, 5.0f, 6.8f, 7.8f, true, true, true};
                default: break;
            }
            break;

        // ================================================================
        // 9. MEILIN — Baguazhang Kung Fu (Ling Xiaoyu!)
        // ================================================================
        case FighterId::Meilin:
            switch (move) {
                case MoveId::Jab1:           return {move, "Phoenix Palm 1",       HitLevel::High,  MoveAnimStyle::LeftJab,          0.07f, 0.07f, 0.14f,  7.0f, 1.84f, 2.1f, 1.4f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Twin Lotus 2",         HitLevel::High,  MoveAnimStyle::RightStraight,    0.08f, 0.07f, 0.16f,  9.0f, 1.94f, 2.3f, 1.7f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Spinning Lotus Palm",  HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.10f, 0.09f, 0.22f, 13.0f, 2.06f, 2.8f, 4.4f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Phoenix Rise Kick!",   HitLevel::Mid,   MoveAnimStyle::HighKick,         0.11f, 0.09f, 0.24f, 13.0f, 2.12f, 2.8f, 2.0f, 7.0f, false, false, false};
                case MoveId::Kick1:          return {move, "Shooting Star 1",      HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.09f, 0.08f, 0.17f,  9.0f, 2.06f, 2.4f, 1.8f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Lotus Low Sweep 2",    HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.10f, 0.08f, 0.19f, 10.0f, 2.14f, 2.5f, 1.9f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "Phoenix Moon Kick!",   HitLevel::High,  MoveAnimStyle::BackflipKick,     0.11f, 0.10f, 0.24f, 15.0f, 2.24f, 3.0f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "STORMING FLOWER!!",    HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.11f, 0.10f, 0.24f, 18.0f, 2.20f, 4.2f, 6.2f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "MISTRUST LAUNCHER!",   HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.25f, 16.0f, 2.22f, 3.4f, 2.0f, 7.3f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Art of Phoenix Upper", HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.09f, 0.08f, 0.18f, 11.0f, 1.84f, 1.8f, 2.1f, 6.4f, false, false, false};
                case MoveId::LowSweep:       return {move, "Phoenix Tail Sweep!",  HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.11f, 0.10f, 0.23f, 13.0f, 2.26f, 3.2f, 2.6f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "California Roll Kick", HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.12f, 0.10f, 0.24f, 15.0f, 2.20f, 2.0f, 5.0f, 6.4f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Baguazhang Step Palm", HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.09f, 0.09f, 0.20f, 15.0f, 2.18f, 3.2f, 4.2f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Jade Shoulder Flip!",  HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.28f, 20.0f, 1.78f, 1.6f, 4.8f, 3.7f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: HYPNOTIST PHOENIX!", HitLevel::Mid, MoveAnimStyle::DoublePalmThrust, 0.12f, 0.16f, 0.34f, 32.0f, 2.52f, 5.0f, 6.4f, 7.8f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 10. DRAGO — Jeet Kune Do Dragon (Marshall Law!)
        // ================================================================
        case FighterId::Drago:
            switch (move) {
                case MoveId::Jab1:           return {move, "Dragon Jab 1",         HitLevel::High,  MoveAnimStyle::LeftJab,          0.07f, 0.07f, 0.14f,  7.0f, 1.90f, 2.0f, 1.4f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Dragon Straight 2",    HitLevel::High,  MoveAnimStyle::RightStraight,    0.08f, 0.07f, 0.15f,  8.0f, 1.98f, 2.2f, 1.6f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Dragon Knuckle 3",     HitLevel::Mid,   MoveAnimStyle::LeftJab,          0.09f, 0.08f, 0.17f, 10.0f, 2.06f, 2.4f, 2.0f, 0.0f, true,  false, false};
                case MoveId::Jab4:           return {move, "ONE-INCH FINISHER!",   HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.11f, 0.10f, 0.25f, 16.0f, 2.20f, 3.2f, 6.0f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Junkyard Low Kick",    HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.11f, 0.09f, 0.23f, 12.0f, 2.12f, 2.4f, 2.4f, 0.0f, true,  false, false};
                case MoveId::Kick1:          return {move, "Dragon Whip Kick 1",   HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.09f, 0.08f, 0.17f,  9.0f, 2.12f, 2.4f, 1.8f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Side Snap Kick 2",     HitLevel::High,  MoveAnimStyle::HighKick,         0.10f, 0.08f, 0.19f, 11.0f, 2.20f, 2.6f, 2.2f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "SOMERSAULT FLIP 3!",   HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.25f, 16.0f, 2.30f, 3.0f, 5.4f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "DRAGON CANNON!!",      HitLevel::Mid,   MoveAnimStyle::SupermanPunch,    0.12f, 0.10f, 0.25f, 19.0f, 2.34f, 4.4f, 6.4f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "DRAGON SOMERSAULT!",   HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.12f, 0.10f, 0.26f, 17.0f, 2.28f, 3.2f, 2.2f, 7.5f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Dragon Fist",   HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 11.0f, 1.84f, 1.7f, 2.2f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "DRAGON TAIL SWEEP!",   HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.12f, 0.10f, 0.26f, 14.0f, 2.32f, 3.0f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Legend Spin Kick!",    HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.11f, 0.09f, 0.23f, 15.0f, 2.22f, 2.0f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Dragon Step Palm!",    HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.10f, 0.09f, 0.21f, 15.0f, 2.18f, 3.0f, 4.2f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Dragon Knee Throw!",   HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.29f, 21.0f, 1.80f, 1.5f, 5.0f, 3.6f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: ONE-INCH FURY!", HitLevel::Mid, MoveAnimStyle::BackflipKick,   0.13f, 0.16f, 0.34f, 33.0f, 2.58f, 5.0f, 6.6f, 8.0f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 11. SERGEI — Sambo Commando (Sergei Dragunov!)
        // ================================================================
        case FighterId::Sergei:
            switch (move) {
                case MoveId::Jab1:           return {move, "Commando Jab 1",       HitLevel::High,  MoveAnimStyle::LeftJab,          0.09f, 0.08f, 0.16f,  9.0f, 1.98f, 2.0f, 1.6f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Frost Hook 2",         HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.10f, 0.08f, 0.18f, 11.0f, 2.08f, 2.4f, 2.2f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Sambo Hammer 3!",      HitLevel::Mid,   MoveAnimStyle::OverheadSlam,     0.13f, 0.10f, 0.26f, 16.0f, 2.20f, 2.9f, 5.4f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Siberian Knee!",       HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.12f, 0.09f, 0.24f, 14.0f, 2.12f, 2.8f, 4.6f, 0.0f, false, true,  false};
                case MoveId::Kick1:          return {move, "Combat Boot Kick",     HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.11f, 0.09f, 0.21f, 12.0f, 2.14f, 2.4f, 2.6f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Tundra Axe Kick",      HitLevel::Mid,   MoveAnimStyle::OverheadSlam,     0.14f, 0.10f, 0.27f, 16.0f, 2.22f, 2.8f, 5.4f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "RUNNING WRATH (WR2)!", HitLevel::Mid,   MoveAnimStyle::SupermanPunch,    0.12f, 0.11f, 0.26f, 23.0f, 2.52f, 5.2f, 7.0f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "COMMANDO LAUNCHER!",   HitLevel::Mid,   MoveAnimStyle::HopkickLaunch,    0.13f, 0.10f, 0.26f, 17.0f, 2.24f, 3.6f, 2.2f, 7.2f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Sambo Upper",   HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.11f, 0.08f, 0.21f, 13.0f, 1.92f, 1.7f, 2.4f, 6.4f, false, false, false};
                case MoveId::LowSweep:       return {move, "SIBERIAN LOW (d+2)!",  HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.11f, 0.10f, 0.22f, 14.0f, 2.30f, 3.0f, 2.6f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Frost Backhand!",      HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.12f, 0.09f, 0.24f, 16.0f, 2.16f, 2.0f, 5.2f, 0.0f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "Blizzard Step Blow!",  HitLevel::Mid,   MoveAnimStyle::SupermanPunch,    0.11f, 0.10f, 0.23f, 17.0f, 2.30f, 3.6f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "SIBERIAN ARMBAR!!",    HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.11f, 0.10f, 0.32f, 25.0f, 1.88f, 1.5f, 5.8f, 3.7f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: FROSTBITE ASSAULT!", HitLevel::Mid, MoveAnimStyle::SupermanPunch, 0.14f, 0.16f, 0.35f, 35.0f, 2.62f, 5.4f, 7.4f, 7.6f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 12. TITAN — Lucha Jaguar Wrestler (King!)
        // ================================================================
        case FighterId::Titan:
            switch (move) {
                case MoveId::Jab1:           return {move, "Jaguar Chop 1",        HitLevel::High,  MoveAnimStyle::LeftJab,          0.10f, 0.09f, 0.19f, 10.0f, 1.98f, 1.9f, 2.0f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Lucha Hook 2",         HitLevel::Mid,   MoveAnimStyle::RightStraight,    0.11f, 0.09f, 0.21f, 12.0f, 2.06f, 2.3f, 2.5f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Atlas Hammer 3!",      HitLevel::Mid,   MoveAnimStyle::OverheadSlam,     0.15f, 0.11f, 0.28f, 18.0f, 2.20f, 2.8f, 5.8f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Jaguar Knee Strike",   HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.13f, 0.10f, 0.25f, 15.0f, 2.10f, 2.8f, 4.8f, 0.0f, false, true,  false};
                case MoveId::Kick1:          return {move, "Wrestler Big Boot",    HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.13f, 0.10f, 0.23f, 13.0f, 2.16f, 2.4f, 3.2f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Lucha Enzuigiri!",     HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.14f, 0.10f, 0.28f, 17.0f, 2.26f, 3.0f, 5.6f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "JAGUAR CLOTHESLINE!",  HitLevel::Mid,   MoveAnimStyle::ShoulderRam,      0.14f, 0.11f, 0.28f, 22.0f, 2.34f, 4.6f, 6.8f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "JAGUAR DROP KICK!!",   HitLevel::Mid,   MoveAnimStyle::DropKick,         0.14f, 0.12f, 0.30f, 20.0f, 2.56f, 5.2f, 4.6f, 7.0f, false, true,  false};
                case MoveId::CrouchPunch:    return {move, "Jaguar Uppercut!",     HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.12f, 0.09f, 0.23f, 14.0f, 1.92f, 1.6f, 2.4f, 6.8f, false, false, false};
                case MoveId::LowSweep:       return {move, "ALI KICK SWEEP!",      HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.14f, 0.10f, 0.27f, 15.0f, 2.28f, 2.6f, 3.0f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Atlas Launch Upper!",  HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.14f, 0.10f, 0.27f, 17.0f, 2.12f, 2.1f, 2.2f, 7.3f, true,  false, false};
                case MoveId::SidestepStrike: return {move, "Lucha Spinning Chop!", HitLevel::Mid,   MoveAnimStyle::SpinBackfist,     0.12f, 0.10f, 0.25f, 17.0f, 2.24f, 3.2f, 5.4f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "ROLLING DEATH CRADLE!",HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.11f, 0.11f, 0.34f, 29.0f, 1.98f, 1.7f, 6.8f, 4.2f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: JAGUAR POWERBOMB!", HitLevel::Mid, MoveAnimStyle::DropKick,    0.15f, 0.16f, 0.36f, 37.0f, 2.64f, 5.2f, 7.8f, 7.5f, true, true, false};
                default: break;
            }
            break;

        // ================================================================
        // 13. CLAIRE — Elegant Savate Acrobat (Lili!)
        // ================================================================
        case FighterId::Claire:
            switch (move) {
                case MoveId::Jab1:           return {move, "Rose Slap 1",          HitLevel::High,  MoveAnimStyle::LeftJab,          0.08f, 0.07f, 0.15f,  7.0f, 1.92f, 2.1f, 1.5f, 0.0f, false, false, false};
                case MoveId::Jab2:           return {move, "Noble Palm 2",         HitLevel::High,  MoveAnimStyle::RightStraight,    0.08f, 0.08f, 0.16f,  9.0f, 2.02f, 2.4f, 1.8f, 0.0f, false, false, false};
                case MoveId::Jab3:           return {move, "Dew Glide Palm 3!",    HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.11f, 0.09f, 0.23f, 14.0f, 2.16f, 3.0f, 4.8f, 0.0f, true,  true,  false};
                case MoveId::MixupKick:      return {move, "Rose Pirouette Launch",HitLevel::Mid,   MoveAnimStyle::MatterhornKick,   0.12f, 0.10f, 0.25f, 14.0f, 2.24f, 3.0f, 2.0f, 7.2f, false, false, false};
                case MoveId::Kick1:          return {move, "Savate Snap 1",        HitLevel::Mid,   MoveAnimStyle::FrontKick,        0.09f, 0.08f, 0.17f,  9.0f, 2.16f, 2.5f, 1.8f, 0.0f, false, false, false};
                case MoveId::Kick2:          return {move, "Pirouette Cartwheel 2",HitLevel::Mid,   MoveAnimStyle::GingaCartwheel,   0.11f, 0.09f, 0.20f, 11.0f, 2.26f, 2.9f, 2.2f, 0.0f, true,  false, false};
                case MoveId::Kick3:          return {move, "EDELWEISS FINISH!",    HitLevel::High,  MoveAnimStyle::SpinHeelKick,     0.12f, 0.10f, 0.25f, 16.0f, 2.38f, 3.4f, 5.6f, 0.0f, true,  true,  false};
                case MoveId::ForwardPunch:   return {move, "DIVINE STEP PALM!",    HitLevel::Mid,   MoveAnimStyle::DoublePalmThrust, 0.11f, 0.10f, 0.24f, 18.0f, 2.30f, 4.4f, 6.0f, 0.0f, false, true,  false};
                case MoveId::ForwardKick:    return {move, "MATTERHORN ASCENSION!",HitLevel::Mid,   MoveAnimStyle::MatterhornKick,   0.12f, 0.11f, 0.27f, 18.0f, 2.38f, 3.6f, 2.2f, 7.8f, false, false, false};
                case MoveId::CrouchPunch:    return {move, "Rising Rose Palm",     HitLevel::Mid,   MoveAnimStyle::UppercutLaunch,   0.10f, 0.08f, 0.19f, 11.0f, 1.90f, 1.8f, 2.1f, 0.0f, false, false, false};
                case MoveId::LowSweep:       return {move, "EDELWEISS SPIN LOW!",  HitLevel::Low,   MoveAnimStyle::LowSweepKick,     0.11f, 0.10f, 0.24f, 13.0f, 2.36f, 3.4f, 2.8f, 0.0f, true,  false, false};
                case MoveId::BackStrike:     return {move, "Backflip Valse Kick!", HitLevel::Mid,   MoveAnimStyle::BackflipKick,     0.11f, 0.10f, 0.24f, 15.0f, 2.26f, 1.8f, 5.2f, 6.4f, true,  true,  false};
                case MoveId::SidestepStrike: return {move, "DEW GLIDE PIROUETTE!", HitLevel::Mid,   MoveAnimStyle::SpinHeelKick,     0.09f, 0.10f, 0.21f, 17.0f, 2.34f, 3.6f, 4.6f, 0.0f, true,  true,  false};
                case MoveId::Throw:          return {move, "Royal Hurricanrana!",  HitLevel::Throw, MoveAnimStyle::ThrowSlam,        0.10f, 0.09f, 0.28f, 20.0f, 1.82f, 1.6f, 5.0f, 3.8f, true,  true,  false};
                case MoveId::RageArt:        return {move, "RAGE ART: TEMPEST VALSE!", HitLevel::Mid, MoveAnimStyle::MatterhornKick, 0.12f, 0.17f, 0.34f, 33.0f, 2.62f, 5.2f, 6.6f, 8.2f, true, true, false};
                default: break;
            }
            break;
    }
    return MoveDef{};
}

DuelSimulation::DuelSimulation() {
    ResetMatch();
}

void DuelSimulation::SetFighterSelection(FighterId p1Fighter, FighterId p2Fighter) {
    selectedFighters_[0] = p1Fighter;
    selectedFighters_[1] = p2Fighter;
    mokujinMode_ = {false, false};
    ResetMatch();
}

void DuelSimulation::SetMokujinMode(bool p1Mokujin, bool p2Mokujin, unsigned int seed) {
    mokujinMode_[0] = p1Mokujin;
    mokujinMode_[1] = p2Mokujin;
    mokujinRng_ = (seed != 0u) ? seed : 1337u;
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

    auto nextRandIndex = [&]() -> int {
        mokujinRng_ = mokujinRng_ * 1664525u + 1013904223u;
        return static_cast<int>((mokujinRng_ >> 16) % static_cast<unsigned int>(FIGHTER_COUNT));
    };

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        int prevTotalHits = fighters_[i].totalHitsLanded;
        int prevMaxCombo = fighters_[i].maxCombo;

        if (mokujinMode_[i]) {
            int prevStyle = static_cast<int>(selectedFighters_[i]);
            int nextStyle = nextRandIndex();
            if (roundNumber_ > 1 && nextStyle == prevStyle) {
                nextStyle = (nextStyle + 1 + (nextRandIndex() % (FIGHTER_COUNT - 1))) % FIGHTER_COUNT;
            }
            selectedFighters_[i] = static_cast<FighterId>(nextStyle);
        }

        const auto& prof = GetProfile(selectedFighters_[i]);

        fighters_[i] = FighterState{};
        fighters_[i].player = static_cast<PlayerId>(i);
        fighters_[i].fighter = selectedFighters_[i];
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

    if (hitstopTimer_ > 0.0f) {
        hitstopTimer_ = std::max(0.0f, hitstopTimer_ - dt);
        return;
    }

    roundTimer_ = std::max(0.0f, roundTimer_ - dt);

    Vector3 axis01 = NormalizeXZ({fighters_[1].pos.x - fighters_[0].pos.x, 0.0f,
                                  fighters_[1].pos.z - fighters_[0].pos.z},
                                 {1.0f, 0.0f, 0.0f});
    Vector3 bgAxis{axis01.z, 0.0f, -axis01.x};

    float targetCamYaw = std::atan2(axis01.z, axis01.x);
    arenaCameraYaw_ += AngleDiff(targetCamYaw, arenaCameraYaw_) * std::min(1.0f, dt * 6.5f);

    UpdateFighter(0, dt, p1Cmd, axis01, bgAxis);
    UpdateFighter(1, dt, p2Cmd, {-axis01.x, 0.0f, -axis01.z}, bgAxis);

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

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& f = fighters_[i];
        float r = VecLenXZ(f.pos);
        float maxR = ARENA_RADIUS - 0.42f;
        if (r > maxR) {
            Vector3 inward = NormalizeXZ({-f.pos.x, 0.0f, -f.pos.z}, {1.0f, 0.0f, 0.0f});
            f.pos.x = -inward.x * maxR;
            f.pos.z = -inward.z * maxR;

            float impactSpeed = VecLenXZ(f.vel);
            if ((f.state == FighterActionState::HitStun || f.state == FighterActionState::Airborne) &&
                !f.forcedFlipOut && f.invulnTimer <= 0.0f &&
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
                f.vel.x *= 0.35f;
                f.vel.z *= 0.35f;
            }
        }
    }

    ResolveAttacks();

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

    if (f.state == FighterActionState::Sidestep && (cmd.punchPressed || cmd.kickPressed)) {
        return MoveId::SidestepStrike;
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
    MoveDef mv = GetMove(f.fighter, moveId);
    if (mv.id == MoveId::None) return;

    f.state = FighterActionState::Attacking;
    f.currentMove = mv;
    f.moveTimer = 0.0f;
    f.moveHitsConnected = 0;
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
    const auto& prof = GetProfile(f.fighter);
    f.animTime += dt;
    if (f.invulnTimer > 0.0f) {
        f.invulnTimer = std::max(0.0f, f.invulnTimer - dt);
    }

    float forwardInput = (idx == 0) ? cmd.moveX : -cmd.moveX;
    float targetYaw = std::atan2(toOpp.z, toOpp.x);

    if (f.state != FighterActionState::Knockdown && f.state != FighterActionState::Airborne &&
        f.state != FighterActionState::WallSplat && f.state != FighterActionState::Attacking) {
        f.facingYaw += AngleDiff(targetYaw, f.facingYaw) * std::min(1.0f, dt * 14.0f);
    }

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
            f.juggleHitsTaken = 0;
            f.airborneTime = 0.0f;
            f.airTechUsed = false;
            f.forcedFlipOut = false;
            f.invulnTimer = std::max(f.invulnTimer, 0.32f);
            f.state = FighterActionState::Idle;
        }
        return;
    }

    if (f.state == FighterActionState::Airborne) {
        f.airborneTime += dt;

        // Active Defender Escape: AIR TECH / UKEMI!
        // Pressing Up/Sidestep (W/Up/L1), Attack, or Back+Down after brief air hitstun flips safely out of juggles!
        bool techInput = cmd.sidestepUp || cmd.punchPressed || cmd.kickPressed || cmd.throwPressed ||
                         (cmd.crouchHeld && forwardInput < -0.25f);
        if (!f.forcedFlipOut && !f.airTechUsed && (f.airborneTime >= 0.22f || f.juggleHitsTaken >= 1) && techInput) {
            f.airTechUsed = true;
            f.forcedFlipOut = true;
            f.invulnTimer = 0.52f;
            f.juggleHitsTaken = 0;
            f.vel.x = -toOpp.x * 5.2f + sidestepAxis.x * 2.0f;
            f.vel.z = -toOpp.z * 5.2f + sidestepAxis.z * 2.0f;
            f.vel.y = std::max(f.vel.y, 3.6f);

            DuelEvent ev;
            ev.type = DuelEventType::AirTechEscape;
            ev.pos = {f.pos.x, f.pos.y + 0.90f, f.pos.z};
            ev.actor = f.player;
            ev.label = "AIR TECH!";
            frameEvents_.push_back(ev);
        }

        // Progressive gravity scaling prevents infinite floating juggles!
        float gravMult = f.forcedFlipOut ? 1.25f : (1.0f + static_cast<float>(f.juggleHitsTaken) * 0.24f);
        f.vel.y -= GRAVITY_3D * gravMult * dt;
        f.pos.x += f.vel.x * dt;
        f.pos.y += f.vel.y * dt;
        f.pos.z += f.vel.z * dt;
        f.vel.x *= std::max(0.0f, 1.0f - dt * 2.2f);
        f.vel.z *= std::max(0.0f, 1.0f - dt * 2.2f);
        if (f.pos.y <= 0.0f) {
            f.pos.y = 0.0f;
            f.vel = {0.0f, 0.0f, 0.0f};
            bool teched = f.airTechUsed;
            bool flipped = f.forcedFlipOut;
            f.juggleHitsTaken = 0;
            f.airborneTime = 0.0f;
            f.airTechUsed = false;
            f.forcedFlipOut = false;
            if (teched) {
                // Land right on feet with brief grace frames so player can immediately guard or counter!
                f.state = FighterActionState::Idle;
                f.invulnTimer = std::max(f.invulnTimer, 0.25f);
            } else {
                f.state = FighterActionState::Knockdown;
                f.knockdownTimer = flipped ? 0.24f : 0.34f;
                f.invulnTimer = std::max(f.invulnTimer, flipped ? 0.55f : 0.34f);
            }
        }
        return;
    }

    if (f.state == FighterActionState::Knockdown) {
        f.knockdownTimer -= dt;
        if (f.knockdownTimer <= 0.0f) {
            f.juggleHitsTaken = 0;
            f.airborneTime = 0.0f;
            f.airTechUsed = false;
            f.forcedFlipOut = false;
            f.invulnTimer = std::max(f.invulnTimer, 0.32f);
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

    if (f.state == FighterActionState::Attacking) {
        f.moveTimer += dt;
        float totalDur = f.currentMove.startup + f.currentMove.active + f.currentMove.recovery;

        if (f.moveTimer >= f.currentMove.startup * 0.5f) {
            if (cmd.punchPressed) {
                if (f.currentMove.id == MoveId::Jab1) f.bufferedMove = MoveId::Jab2;
                else if (f.currentMove.id == MoveId::Jab2) f.bufferedMove = MoveId::Jab3;
                else if (f.currentMove.id == MoveId::Jab3 &&
                         (f.fighter == FighterId::Leon || f.fighter == FighterId::Drago)) {
                    f.bufferedMove = MoveId::Jab4;
                }
            } else if (cmd.kickPressed) {
                if (f.currentMove.id == MoveId::Jab2) f.bufferedMove = MoveId::MixupKick;
                else if (f.currentMove.id == MoveId::Kick1) f.bufferedMove = MoveId::Kick2;
                else if (f.currentMove.id == MoveId::Kick2 &&
                         (f.fighter == FighterId::Alina || f.fighter == FighterId::Taiga ||
                          f.fighter == FighterId::Kael || f.fighter == FighterId::Zara ||
                          f.fighter == FighterId::Meilin || f.fighter == FighterId::Drago ||
                          f.fighter == FighterId::Claire)) {
                    f.bufferedMove = MoveId::Kick3;
                } else if (f.currentMove.id == MoveId::Kick3 && f.fighter == FighterId::Taiga) {
                    f.bufferedMove = MoveId::Kick4;
                }
            }
        }

        float lungeFade = (f.moveTimer < f.currentMove.startup + f.currentMove.active) ? 4.2f : 11.0f;
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
        f.vel.x *= std::max(0.0f, 1.0f - dt * lungeFade);
        f.vel.z *= std::max(0.0f, 1.0f - dt * lungeFade);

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
        f.isGuardActive = true;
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
        f.isGuardActive = true;
        float backSpeed = prof.walkSpeed * 0.78f * (-forwardInput);
        f.vel = {-toOpp.x * backSpeed, 0.0f, -toOpp.z * backSpeed};
        f.pos.x += f.vel.x * dt;
        f.pos.z += f.vel.z * dt;
    } else {
        f.state = FighterActionState::Idle;
        f.isGuardActive = true;
        f.vel = {0.0f, 0.0f, 0.0f};
    }
}

void DuelSimulation::ResolveAttacks() {
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        auto& atk = fighters_[i];
        int vicIdx = 1 - i;
        auto& vic = fighters_[vicIdx];

        if (atk.state != FighterActionState::Attacking) continue;

        const auto& mv = atk.currentMove;
        int maxHits = mv.multiHit ? 2 : 1;
        if (atk.moveHitsConnected >= maxHits) continue;

        float hitWindowStart = mv.startup + (atk.moveHitsConnected > 0 ? mv.active * 0.52f : 0.0f);
        if (atk.moveTimer < hitWindowStart || atk.moveTimer > mv.startup + mv.active) continue;

        if (vic.state == FighterActionState::Knockdown || vic.invulnTimer > 0.0f || vic.forcedFlipOut) continue;

        Vector3 toVic{vic.pos.x - atk.pos.x, 0.0f, vic.pos.z - atk.pos.z};
        float dist = VecLenXZ(toVic);
        if (dist > mv.range) continue;

        Vector3 dirToVic = NormalizeXZ(toVic, atk.attackDir);
        float alignDot = atk.attackDir.x * dirToVic.x + atk.attackDir.z * dirToVic.z;
        float minDot = mv.homing ? 0.45f : 0.88f;
        if (vic.state == FighterActionState::Sidestep && !mv.homing && alignDot < 0.94f) {
            atk.moveHitsConnected = maxHits;
            DuelEvent ev;
            ev.type = DuelEventType::SidestepEvade;
            ev.pos = {vic.pos.x, 1.1f, vic.pos.z};
            ev.actor = vic.player;
            ev.label = "SIDESTEP!";
            frameEvents_.push_back(ev);
            continue;
        }
        if (alignDot < minDot) continue;

        if ((mv.level == HitLevel::High || mv.level == HitLevel::Throw) && vic.isCrouching && vic.pos.y < 0.2f) {
            continue;
        }
        if (mv.level == HitLevel::Throw && vic.pos.y > 0.25f) {
            continue;
        }

        atk.moveHitsConnected++;
        Vector3 hitPos{(atk.pos.x + vic.pos.x) * 0.5f,
                       (mv.level == HitLevel::Low) ? 0.45f : (1.15f + vic.pos.y),
                       (atk.pos.z + vic.pos.z) * 0.5f};

        bool blocked = false;
        if (vic.isGuardActive && vic.pos.y < 0.1f && vic.state != FighterActionState::Attacking &&
            vic.state != FighterActionState::HitStun && vic.state != FighterActionState::WallSplat) {
            if (mv.level == HitLevel::Low) {
                blocked = vic.isCrouching;
            } else if (mv.level == HitLevel::High || mv.level == HitLevel::Mid) {
                blocked = !vic.isCrouching;
            } else if (mv.level == HitLevel::Throw) {
                blocked = false;
            }
        }

        if (blocked) {
            float chip = (mv.id == MoveId::RageArt) ? 6.0f
                         : ((mv.anim == MoveAnimStyle::ChainsawRush || mv.anim == MoveAnimStyle::BladeSpin ||
                             mv.wallSplat || mv.damage >= 18.0f) ? 2.0f : 0.0f);
            if (chip > 0.0f) {
                vic.hp = std::max(1.0f, vic.hp - chip);
                vic.trailHoldTimer = 0.25f;
            }
            vic.state = FighterActionState::BlockStun;
            vic.stunTimer = 0.16f;
            float pbScale = (mv.multiHit && atk.moveHitsConnected == 1) ? 0.25f : 0.65f;
            vic.vel = {dirToVic.x * mv.pushback * pbScale, 0.0f, dirToVic.z * mv.pushback * pbScale};
            hitstopTimer_ = 0.045f;

            DuelEvent ev;
            ev.type = DuelEventType::HitBlocked;
            ev.pos = hitPos;
            ev.actor = vic.player;
            ev.value = static_cast<int>(chip);
            ev.label = "GUARD";
            frameEvents_.push_back(ev);
        } else {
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

    bool isFirstOfMulti = (mv.multiHit && atk.moveHitsConnected == 1);
    bool alreadyAirborne = (vic.pos.y > 0.12f || vic.state == FighterActionState::Airborne);
    bool launched = false;
    bool juggled = false;

    if (alreadyAirborne) {
        // NEVER reset juggleHitsTaken when already airborne (fixes infinite re-launch bounce loop!)
        vic.juggleHitsTaken++;
        vic.state = FighterActionState::Airborne;
        juggled = true;

        constexpr int kMaxAirJuggleHits = 3;
        if (vic.juggleHitsTaken >= kMaxAirJuggleHits) {
            // Automatic Safe Flip-Out with invulnerability frames so infinite juggling is impossible!
            vic.forcedFlipOut = true;
            vic.invulnTimer = 0.72f;
            float flipKb = std::max(4.6f, mv.pushback * 1.55f);
            vic.vel = {dir.x * flipKb, 3.4f, dir.z * flipKb};
        } else {
            float juggleUp = std::max(2.6f, 4.9f - static_cast<float>(vic.juggleHitsTaken) * 1.1f);
            float kbScale = 1.15f + static_cast<float>(vic.juggleHitsTaken) * 0.24f;
            vic.vel = {dir.x * (mv.pushback * kbScale), juggleUp, dir.z * (mv.pushback * kbScale)};
        }
    } else if (mv.launchVelY > 0.1f && !isFirstOfMulti) {
        vic.state = FighterActionState::Airborne;
        vic.vel = {dir.x * mv.pushback, mv.launchVelY, dir.z * mv.pushback};
        vic.pos.y = std::max(vic.pos.y, 0.12f);
        vic.juggleHitsTaken = 0;
        vic.airborneTime = 0.0f;
        vic.airTechUsed = false;
        vic.forcedFlipOut = false;
        launched = true;
    } else {
        vic.state = FighterActionState::HitStun;
        vic.stunTimer = isFirstOfMulti ? 0.22f : ((mv.wallSplat || counterHit) ? 0.34f : 0.24f);
        float kb = isFirstOfMulti ? (mv.pushback * 0.22f) : (mv.pushback * (counterHit ? 1.2f : 1.0f));
        vic.vel = {dir.x * kb, 0.0f, dir.z * kb};
    }

    hitstopTimer_ = (launched || counterHit || mv.wallSplat || mv.level == HitLevel::Throw) ? 0.085f : 0.048f;

    DuelEvent ev;
    ev.pos = hitPos;
    ev.actor = atk.player;
    ev.value = static_cast<int>(finalDmg);
    if (mv.level == HitLevel::Throw) {
        ev.type = DuelEventType::ThrowLanded;
        ev.label = mv.name;
    } else if (mv.anim == MoveAnimStyle::ChainsawRush || mv.anim == MoveAnimStyle::DualSawSlash ||
               mv.anim == MoveAnimStyle::BladeSpin || mv.anim == MoveAnimStyle::MysticClaw) {
        ev.type = DuelEventType::ChainsawHit;
        ev.label = mv.name;
    } else if (launched) {
        ev.type = DuelEventType::LauncherHit;
        ev.label = "LAUNCHER!";
    } else if (juggled) {
        ev.type = DuelEventType::JuggleHit;
        ev.label = "AIR JUGGLE!";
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
