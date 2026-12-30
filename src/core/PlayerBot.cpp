#include "core/PlayerBot.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace bot {

namespace {
    SmartDropInToast gToast{};
}

const char* GetDifficultyName(AiDifficulty diff) {
    switch (diff) {
        case AiDifficulty::Easy:   return "SANTAI";
        case AiDifficulty::Normal: return "NORMAL";
        case AiDifficulty::Pro:    return "PRO";
    }
    return "NORMAL";
}

std::string GetP2ModeBadgeText() {
    const auto& s = SettingsManager::Get();
    if (!s.p2AiEnabled) {
        return "2P LOKAL";
    }
    return std::string("CPU ") + GetDifficultyName(s.aiDifficulty);
}

bool HasHumanInput(const PlayerInputState& pIn) {
    float moveMagSq = pIn.move.x * pIn.move.x + pIn.move.y * pIn.move.y;
    if (moveMagSq > 0.09f) return true;
    return pIn.upPressed || pIn.downPressed || pIn.leftPressed || pIn.rightPressed ||
           pIn.action1Down || pIn.action1Pressed ||
           pIn.action2Down || pIn.action2Pressed ||
           pIn.psCrossPressed || pIn.psSquarePressed ||
           pIn.psTrianglePressed || pIn.psCirclePressed ||
           pIn.l1Pressed || pIn.r1Pressed;
}

void SmartDropInController::CycleP2Mode() {
    auto& s = SettingsManager::GetMutable();
    if (!s.p2AiEnabled) {
        s.p2AiEnabled = true;
        s.aiDifficulty = AiDifficulty::Easy;
        ShowToast("MODE 1P: RARA CPU (SANTAI)", Palette::TUPI_ACCENT);
    } else if (s.aiDifficulty == AiDifficulty::Easy) {
        s.aiDifficulty = AiDifficulty::Normal;
        ShowToast("MODE 1P: RARA CPU (NORMAL)", Palette::UI_GOLD);
    } else if (s.aiDifficulty == AiDifficulty::Normal) {
        s.aiDifficulty = AiDifficulty::Pro;
        ShowToast("MODE 1P: RARA CPU (PRO!)", Palette::UI_RED);
    } else {
        s.p2AiEnabled = false;
        ShowToast("MODE 2P LOKAL: TUPI & RARA", Palette::RARA_PRIMARY);
    }
    SettingsManager::Save();
}

bool SmartDropInController::TryAutoTakeover(const PlayerInputState& p2Input) {
    auto& s = SettingsManager::GetMutable();
    if (!s.p2AiEnabled) return false;
    if (!HasHumanInput(p2Input)) return false;

    s.p2AiEnabled = false;
    SettingsManager::Save();
    ShowToast("P2 RARA BERGABUNG! (MODE 2P LOKAL)", Palette::RARA_PRIMARY, 2.8f);
    return true;
}

void SmartDropInController::ShowToast(const std::string& text, Color accent, float duration) {
    gToast.text = text;
    gToast.accent = accent;
    gToast.maxTimer = std::max(0.5f, duration);
    gToast.timer = gToast.maxTimer;
}

void SmartDropInController::UpdateToast(float dt) {
    if (gToast.timer > 0.0f) {
        gToast.timer = std::max(0.0f, gToast.timer - dt);
    }
}

const SmartDropInToast& SmartDropInController::GetToast() {
    return gToast;
}

// ============================================================================
// AduSapiBot Implementation
// ============================================================================

void AduSapiBot::Reset(uint32_t seed) {
    rng_ = (seed != 0u) ? seed : 0xA5A51234u;
    decisionTimer_ = 0.25f;
    laneStepTimer_ = 0.0f;
    targetLane_ = 2;
}

float AduSapiBot::NextRand01() {
    rng_ ^= rng_ << 13;
    rng_ ^= rng_ >> 17;
    rng_ ^= rng_ << 5;
    return static_cast<float>(rng_ & 0xFFFFu) / 65535.0f;
}

int AduSapiBot::ChooseTargetLane(const adusapi::AduSapiSimulation& sim, AiDifficulty diff) {
    using namespace adusapi;
    const auto& rara = sim.GetPlayer(PlayerId::Rara);
    const CowSpec& curSpec = GetCowSpec(rara.currentCow);
    const float arenaW = LANE_RIGHT_X - LANE_LEFT_X;

    int bestLane = rara.selectedLane;
    float bestScore = -1e9f;

    for (int lane = 0; lane < LANE_COUNT; ++lane) {
        float tupiWeight = 0.0f;
        float raraWeight = 0.0f;
        float closestTupiX = LANE_LEFT_X;
        bool hasTupi = false;
        bool hasRara = false;

        for (const auto& c : sim.GetCows()) {
            if (c.lane != lane) continue;
            if (c.owner == PlayerId::Tupi) {
                hasTupi = true;
                tupiWeight += static_cast<float>(c.weight);
                if (c.x > closestTupiX) closestTupiX = c.x;
            } else {
                hasRara = true;
                raraWeight += static_cast<float>(c.weight);
            }
        }

        // Check active clash in this lane
        int clashPushDir = 0;
        float clashSeamX = (LANE_LEFT_X + LANE_RIGHT_X) * 0.5f;
        for (const auto& cl : sim.GetActiveClashes()) {
            if (cl.lane == lane) {
                clashPushDir = cl.pushDir;
                clashSeamX = cl.seamX;
                break;
            }
        }

        float score = 0.0f;

        // 1. High priority: unblocked incoming enemy cow approaching Rara's barn!
        if (hasTupi && !hasRara) {
            float progress = std::clamp((closestTupiX - LANE_LEFT_X) / arenaW, 0.0f, 1.0f);
            score += 48.0f + progress * 95.0f + tupiWeight * 9.0f;
        }
        // 2. Active clash where Tupi is pushing Rara backward (pushDir > 0)
        else if (clashPushDir > 0) {
            float danger = std::clamp((clashSeamX - LANE_LEFT_X) / arenaW, 0.0f, 1.0f);
            score += 36.0f + danger * 65.0f + static_cast<float>(curSpec.weight) * 7.0f;
        }
        // 3. Stalemate clash — reinforce to break deadlock!
        else if (hasTupi && hasRara && clashPushDir == 0) {
            score += 24.0f + static_cast<float>(curSpec.weight) * 5.0f;
        }
        // 4. Empty lane attack opportunity (especially for Rocket / Golden / Large!)
        else if (!hasTupi && !hasRara) {
            score += 20.0f;
            if (rara.currentCow == CowType::Rocket) score += 26.0f;
            else if (rara.currentCow == CowType::Golden) score += 18.0f;
            else if (rara.currentCow == CowType::Large) score += 12.0f;
        }
        // 5. Already winning this lane cleanly — usually look elsewhere unless nearly breached
        else if (raraWeight > tupiWeight) {
            score += 4.0f;
        }

        // Slight preference for closer lanes so movement looks natural & decisive
        int dist = std::abs(lane - rara.selectedLane);
        score -= static_cast<float>(dist) * 2.2f;

        // Difficulty-scaled noise: Easy makes playful mistakes, Pro plays sharp!
        float noiseAmp = (diff == AiDifficulty::Easy) ? 28.0f
                       : (diff == AiDifficulty::Normal ? 10.0f : 2.5f);
        score += (NextRand01() - 0.5f) * noiseAmp;

        if (score > bestScore) {
            bestScore = score;
            bestLane = lane;
        }
    }

    return bestLane;
}

bool AduSapiBot::ShouldTriggerBoost(const adusapi::AduSapiSimulation& sim, AiDifficulty diff) const {
    using namespace adusapi;
    const auto& rara = sim.GetPlayer(PlayerId::Rara);
    if (rara.boostCooldown > 0.0f || rara.boostTimer > 0.0f) return false;

    int losingClashes = 0;
    int pushingClashes = 0;
    for (const auto& cl : sim.GetActiveClashes()) {
        if (cl.pushDir > 0) losingClashes++;
        else if (cl.pushDir <= 0 && cl.seamX < (LANE_LEFT_X + LANE_RIGHT_X) * 0.45f) pushingClashes++;
    }

    if (diff == AiDifficulty::Easy) {
        return (losingClashes >= 2);
    }
    if (losingClashes >= 1) return true;
    if (diff == AiDifficulty::Pro && (pushingClashes >= 1 || sim.IsSuddenDeath())) return true;
    return false;
}

AduSapiBotAction AduSapiBot::Update(float dt, const adusapi::AduSapiSimulation& sim, AiDifficulty diff) {
    AduSapiBotAction out{};
    if (sim.IsGameOver()) return out;

    const auto& rara = sim.GetPlayer(PlayerId::Rara);

    // Re-evaluate target lane periodically
    decisionTimer_ -= dt;
    if (decisionTimer_ <= 0.0f) {
        targetLane_ = ChooseTargetLane(sim, diff);
        float baseThink = (diff == AiDifficulty::Easy) ? 0.55f
                        : (diff == AiDifficulty::Normal ? 0.28f : 0.14f);
        if (sim.IsSuddenDeath()) baseThink *= 0.65f;
        decisionTimer_ = baseThink * (0.85f + NextRand01() * 0.30f);
    }

    // Step lane cursor smoothly toward targetLane_
    laneStepTimer_ -= dt;
    if (rara.selectedLane != targetLane_ && laneStepTimer_ <= 0.0f) {
        out.laneMoveDelta = (targetLane_ > rara.selectedLane) ? +1 : -1;
        laneStepTimer_ = (diff == AiDifficulty::Easy) ? 0.19f
                       : (diff == AiDifficulty::Normal ? 0.11f : 0.07f);
    }

    // Spawn cow once aligned with target lane and cooldown is ready
    if (rara.selectedLane == targetLane_ && rara.spawnCooldown <= 0.0f) {
        // Easy bot occasionally hesitates slightly
        float spawnChance = (diff == AiDifficulty::Easy) ? 0.72f : 1.0f;
        if (NextRand01() <= spawnChance) {
            out.spawnCow = true;
            // Immediately trigger a fresh lane pick next frame for the new cow
            decisionTimer_ = std::min(decisionTimer_, 0.08f);
        }
    }

    if (ShouldTriggerBoost(sim, diff)) {
        out.activateBoost = true;
    }

    return out;
}

} // namespace bot

} // namespace trp
