#include "core/AudioManager.hpp"

#include "core/SettingsManager.hpp"
#include "raylib.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

namespace trp {

namespace AudioManager {

namespace {
    bool gReady = false;
    Sound gSfxMove{};
    Sound gSfxConfirm{};
    Sound gSfxBack{};
    Sound gSfxHover{};
    Sound gSfxEnter{};
    Sound gSfxHop{};
    Sound gBgmLoop{};
    float gBgmTimer = 0.0f;
    float gBgmDuration = 0.0f;

    Sound BuildToneSound(float startFreq, float endFreq, float durationSec, float amplitude, bool triangleWave = false) {
        constexpr int sampleRate = 22050;
        int frameCount = std::max(1, static_cast<int>(sampleRate * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        float phase = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(frameCount);
            float freq = startFreq + (endFreq - startFreq) * t;
            phase += 2.0f * PI * freq / static_cast<float>(sampleRate);
            float env = std::sin(PI * std::min(1.0f, t * 8.0f)) * (1.0f - t);
            float wave = triangleWave ? (2.0f / PI) * std::asin(std::sin(phase)) : std::sin(phase);
            float sample = wave * env * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 30000.0f);
        }

        Wave w{};
        w.frameCount = static_cast<unsigned int>(frameCount);
        w.sampleRate = sampleRate;
        w.sampleSize = 16;
        w.channels = 1;
        w.data = pcm;

        Sound s = LoadSoundFromWave(w);
        UnloadWave(w); // frees pcm
        return s;
    }

    Sound BuildCheerfulMusicLoop(float& outDuration) {
        // Gentle, warm marimba/music-box playground melody (C major pentatonic, 8 seconds seamless loop)
        constexpr int sampleRate = 22050;
        const float notes[16] = {
            523.25f, 659.25f, 783.99f, 659.25f,
            587.33f, 659.25f, 783.99f, 880.00f,
            783.99f, 659.25f, 587.33f, 523.25f,
            587.33f, 659.25f, 523.25f, 392.00f
        };
        const float bass[8] = {
            261.63f, 196.00f, 220.00f, 196.00f,
            174.61f, 196.00f, 261.63f, 196.00f
        };
        constexpr float noteDur = 0.48f;
        outDuration = noteDur * 16.0f;
        int frameCount = static_cast<int>(sampleRate * outDuration);
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(sampleRate);
            int nIdx = std::min(15, static_cast<int>(sec / noteDur));
            float localT = (sec - nIdx * noteDur) / noteDur;
            float env = std::min(1.0f, localT * 14.0f) * std::exp(-localT * 3.4f);

            float mel = std::sin(2.0f * PI * notes[nIdx] * sec) * env * 0.22f;
            int bIdx = std::min(7, nIdx / 2);
            float bLocal = (sec - bIdx * (noteDur * 2.0f)) / (noteDur * 2.0f);
            float bEnv = std::min(1.0f, bLocal * 10.0f) * std::exp(-bLocal * 2.2f);
            float low = std::sin(2.0f * PI * bass[bIdx] * sec) * bEnv * 0.16f;

            float sVal = mel + low;
            pcm[i] = static_cast<int16_t>(std::clamp(sVal, -1.0f, 1.0f) * 28000.0f);
        }

        Wave w{};
        w.frameCount = static_cast<unsigned int>(frameCount);
        w.sampleRate = sampleRate;
        w.sampleSize = 16;
        w.channels = 1;
        w.data = pcm;

        Sound s = LoadSoundFromWave(w);
        UnloadWave(w);
        return s;
    }
}

void Init() {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        gReady = false;
        return;
    }

    gSfxMove    = BuildToneSound(520.0f, 660.0f, 0.075f, 0.35f, true);
    gSfxConfirm = BuildToneSound(523.0f, 880.0f, 0.16f, 0.42f, true);
    gSfxBack    = BuildToneSound(440.0f, 290.0f, 0.12f, 0.34f, true);
    gSfxHover   = BuildToneSound(600.0f, 760.0f, 0.11f, 0.32f, false);
    gSfxEnter   = BuildToneSound(523.0f, 1046.0f, 0.26f, 0.45f, true);
    gSfxHop     = BuildToneSound(340.0f, 620.0f, 0.12f, 0.32f, false);
    gBgmLoop    = BuildCheerfulMusicLoop(gBgmDuration);
    gBgmTimer   = 0.0f;
    gReady      = true;

    ApplySettings();
}

void Shutdown() {
    if (!gReady) return;
    UnloadSound(gSfxMove);
    UnloadSound(gSfxConfirm);
    UnloadSound(gSfxBack);
    UnloadSound(gSfxHover);
    UnloadSound(gSfxEnter);
    UnloadSound(gSfxHop);
    UnloadSound(gBgmLoop);
    CloseAudioDevice();
    gReady = false;
}

void ApplySettings() {
    if (!gReady) return;
    const auto& cfg = SettingsManager::Get();
    SetMasterVolume(cfg.masterVolume);

    float sfxVol = cfg.sfxEnabled ? cfg.sfxVolume : 0.0f;
    SetSoundVolume(gSfxMove, sfxVol);
    SetSoundVolume(gSfxConfirm, sfxVol);
    SetSoundVolume(gSfxBack, sfxVol);
    SetSoundVolume(gSfxHover, sfxVol);
    SetSoundVolume(gSfxEnter, sfxVol);
    SetSoundVolume(gSfxHop, sfxVol);

    float musVol = cfg.musicEnabled ? (cfg.musicVolume * 0.55f) : 0.0f;
    SetSoundVolume(gBgmLoop, musVol);
    if (!cfg.musicEnabled && IsSoundPlaying(gBgmLoop)) {
        StopSound(gBgmLoop);
    }
}

void Update(float dt, bool inMenuOrHub) {
    if (!gReady) return;
    const auto& cfg = SettingsManager::Get();

    if (!cfg.musicEnabled || cfg.masterVolume <= 0.001f || cfg.musicVolume <= 0.001f) {
        if (IsSoundPlaying(gBgmLoop)) StopSound(gBgmLoop);
        return;
    }

    float targetVol = inMenuOrHub ? (cfg.musicVolume * 0.55f) : (cfg.musicVolume * 0.30f);
    SetSoundVolume(gBgmLoop, targetVol);

    gBgmTimer -= dt;
    if (gBgmTimer <= 0.0f || !IsSoundPlaying(gBgmLoop)) {
        PlaySound(gBgmLoop);
        gBgmTimer = gBgmDuration - 0.05f;
    }
}

void PlaySfx(SfxType type) {
    if (!gReady) return;
    const auto& cfg = SettingsManager::Get();
    if (!cfg.sfxEnabled || cfg.masterVolume <= 0.001f || cfg.sfxVolume <= 0.001f) return;

    switch (type) {
        case SfxType::UiMove:          PlaySound(gSfxMove); break;
        case SfxType::UiConfirm:       PlaySound(gSfxConfirm); break;
        case SfxType::UiBack:          PlaySound(gSfxBack); break;
        case SfxType::AttractionHover: PlaySound(gSfxHover); break;
        case SfxType::AttractionEnter: PlaySound(gSfxEnter); break;
        case SfxType::Hop:             PlaySound(gSfxHop); break;
    }
}

} // namespace AudioManager

} // namespace trp
