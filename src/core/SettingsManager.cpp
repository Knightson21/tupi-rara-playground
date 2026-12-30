#include "core/SettingsManager.hpp"

#include <algorithm>
#include <fstream>
#include <string>

namespace trp {

namespace SettingsManager {

namespace {
    GameSettings gSettings{};
    bool gFullscreenTogglePending = false;
    constexpr const char* SETTINGS_FILE = "tupi_rara_settings.cfg";
}

const GameSettings& Get() {
    return gSettings;
}

GameSettings& GetMutable() {
    return gSettings;
}

void ResetDefaults() {
    gSettings = GameSettings{};
    Save();
}

void Load() {
    std::ifstream in(SETTINGS_FILE);
    if (!in.is_open()) {
        return;
    }

    std::string key;
    while (in >> key) {
        if (key == "masterVolume") {
            float v = 0.8f;
            if (in >> v) gSettings.masterVolume = std::clamp(v, 0.0f, 1.0f);
        } else if (key == "musicVolume") {
            float v = 0.55f;
            if (in >> v) gSettings.musicVolume = std::clamp(v, 0.0f, 1.0f);
        } else if (key == "sfxVolume") {
            float v = 0.85f;
            if (in >> v) gSettings.sfxVolume = std::clamp(v, 0.0f, 1.0f);
        } else if (key == "musicEnabled") {
            int b = 1;
            if (in >> b) gSettings.musicEnabled = (b != 0);
        } else if (key == "sfxEnabled") {
            int b = 1;
            if (in >> b) gSettings.sfxEnabled = (b != 0);
        } else if (key == "fullscreen") {
            int b = 0;
            if (in >> b) gSettings.fullscreen = (b != 0);
        } else if (key == "animQuality") {
            int q = 1;
            if (in >> q) gSettings.animQuality = (q == 0) ? AnimationQuality::Medium : AnimationQuality::High;
        } else if (key == "p2AiEnabled") {
            int b = 0;
            if (in >> b) gSettings.p2AiEnabled = (b != 0);
        } else if (key == "aiDifficulty") {
            int d = 1;
            if (in >> d) gSettings.aiDifficulty = static_cast<AiDifficulty>(std::clamp(d, 0, 2));
        }
    }
}

void Save() {
    std::ofstream out(SETTINGS_FILE, std::ios::trunc);
    if (!out.is_open()) {
        return;
    }
    out << "masterVolume " << gSettings.masterVolume << "\n";
    out << "musicVolume " << gSettings.musicVolume << "\n";
    out << "sfxVolume " << gSettings.sfxVolume << "\n";
    out << "musicEnabled " << (gSettings.musicEnabled ? 1 : 0) << "\n";
    out << "sfxEnabled " << (gSettings.sfxEnabled ? 1 : 0) << "\n";
    out << "fullscreen " << (gSettings.fullscreen ? 1 : 0) << "\n";
    out << "animQuality " << static_cast<int>(gSettings.animQuality) << "\n";
    out << "p2AiEnabled " << (gSettings.p2AiEnabled ? 1 : 0) << "\n";
    out << "aiDifficulty " << static_cast<int>(gSettings.aiDifficulty) << "\n";
}

bool ConsumeFullscreenToggleRequest() {
    bool req = gFullscreenTogglePending;
    gFullscreenTogglePending = false;
    return req;
}

void RequestFullscreenToggle() {
    gFullscreenTogglePending = true;
}

} // namespace SettingsManager

} // namespace trp
