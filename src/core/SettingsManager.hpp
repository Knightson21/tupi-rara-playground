#pragma once

namespace trp {

enum class AnimationQuality : int {
    Medium = 0,
    High = 1
};

enum class AiDifficulty : int {
    Easy = 0,
    Normal = 1,
    Pro = 2
};

struct GameSettings {
    float masterVolume = 0.80f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.85f;
    bool musicEnabled = true;
    bool sfxEnabled = true;
    bool fullscreen = false;
    AnimationQuality animQuality = AnimationQuality::High;
    bool p2AiEnabled = false;
    AiDifficulty aiDifficulty = AiDifficulty::Normal;
};

namespace SettingsManager {

const GameSettings& Get();
GameSettings& GetMutable();

void Load();
void Save();
void ResetDefaults();

// Request main loop to synchronize actual OS window fullscreen state
bool ConsumeFullscreenToggleRequest();
void RequestFullscreenToggle();

} // namespace SettingsManager

} // namespace trp
