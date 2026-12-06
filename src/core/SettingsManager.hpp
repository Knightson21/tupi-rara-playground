#pragma once

namespace trp {

enum class AnimationQuality : int {
    Medium = 0,
    High = 1
};

struct GameSettings {
    float masterVolume = 0.80f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.85f;
    bool musicEnabled = true;
    bool sfxEnabled = true;
    bool fullscreen = false;
    AnimationQuality animQuality = AnimationQuality::High;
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
