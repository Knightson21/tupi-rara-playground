#pragma once

#include "core/InputManager.hpp"
#include "core/SettingsManager.hpp"
#include "games/adusapi/AduSapiLogic.hpp"
#include <cstdint>
#include <string>

namespace trp {

namespace bot {

// Human-readable Indonesian labels for HUD & Pause Menu (ASCII-safe)
const char* GetDifficultyName(AiDifficulty diff);
std::string GetP2ModeBadgeText();

// Returns true if Player 2 pressed any intentional movement or action input
bool HasHumanInput(const PlayerInputState& pIn);

// Global Smart Drop-In 1P/2P Mode Controller:
// - Cycles mode: 2P Lokal -> AI Santai -> AI Normal -> AI Pro -> 2P Lokal
// - Triggers automatic P2 human takeover whenever P2 presses any control while AI is active!
struct SmartDropInToast {
    std::string text;
    Color accent{Palette::UI_GOLD};
    float timer = 0.0f;
    float maxTimer = 2.4f;
};

class SmartDropInController {
public:
    static void CycleP2Mode();
    static bool TryAutoTakeover(const PlayerInputState& p2Input);
    static void ShowToast(const std::string& text, Color accent, float duration = 2.4f);
    static void UpdateToast(float dt);
    static const SmartDropInToast& GetToast();
};

// ============================================================================
// Adu Sapi Tactical CPU Opponent (Player 2 / Rara)
// ============================================================================
struct AduSapiBotAction {
    int laneMoveDelta = 0; // -1 up, +1 down, 0 stay
    bool spawnCow = false;
    bool activateBoost = false;
};

class AduSapiBot {
public:
    void Reset(uint32_t seed = 0xA5A51234u);

    // Evaluate the 5-lane board and emit smooth, difficulty-tuned P2 actions
    AduSapiBotAction Update(float dt, const adusapi::AduSapiSimulation& sim, AiDifficulty diff);

private:
    float NextRand01();
    int ChooseTargetLane(const adusapi::AduSapiSimulation& sim, AiDifficulty diff);
    bool ShouldTriggerBoost(const adusapi::AduSapiSimulation& sim, AiDifficulty diff) const;

    float decisionTimer_ = 0.25f;
    float laneStepTimer_ = 0.0f;
    int targetLane_ = 2;
    uint32_t rng_ = 0xA5A51234u;
};

} // namespace bot

} // namespace trp
