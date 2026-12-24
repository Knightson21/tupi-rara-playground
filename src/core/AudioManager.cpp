#include "core/AudioManager.hpp"

#include "core/SettingsManager.hpp"
#include "raylib.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace trp {

namespace AudioManager {

namespace {
    constexpr int SFX_COUNT = static_cast<int>(SfxType::Count);
    constexpr int SAMPLE_RATE = 22050;

    bool gReady = false;
    std::array<Sound, SFX_COUNT> gSfx{};
    std::array<double, SFX_COUNT> gLastPlayedTime{};

    Sound gBgmCalm{};
    Sound gBgmAction{};
    float gBgmCalmDur = 0.0f;
    float gBgmActionDur = 0.0f;
    float gBgmTimer = 0.0f;
    bool gPlayingActionBgm = false;

    uint32_t gNoiseState = 0x12345678u;
    float NextNoise() {
        gNoiseState ^= (gNoiseState << 13);
        gNoiseState ^= (gNoiseState >> 17);
        gNoiseState ^= (gNoiseState << 5);
        return (static_cast<float>(gNoiseState & 0xFFFFu) / 32767.5f) - 1.0f;
    }

    Sound FinishWave(int16_t* pcm, int frameCount) {
        Wave w{};
        w.frameCount = static_cast<unsigned int>(frameCount);
        w.sampleRate = SAMPLE_RATE;
        w.sampleSize = 16;
        w.channels = 1;
        w.data = pcm;
        Sound s = LoadSoundFromWave(w);
        UnloadWave(w); // frees pcm
        return s;
    }

    Sound BuildToneSound(float startFreq, float endFreq, float durationSec, float amplitude, bool triangleWave = false) {
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        float phase = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(frameCount);
            float freq = startFreq + (endFreq - startFreq) * t;
            phase += 2.0f * PI * freq / static_cast<float>(SAMPLE_RATE);
            float env = std::sin(PI * std::min(1.0f, t * 8.0f)) * (1.0f - t);
            float wave = triangleWave ? (2.0f / PI) * std::asin(std::sin(phase)) : std::sin(phase);
            float sample = wave * env * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 30000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildNoiseImpactSound(float startFreq, float endFreq, float durationSec, float amplitude, float noiseMix) {
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        float phase = 0.0f;
        float lpNoise = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(frameCount);
            float freq = startFreq + (endFreq - startFreq) * std::pow(t, 0.55f);
            phase += 2.0f * PI * freq / static_cast<float>(SAMPLE_RATE);

            float attack = std::min(1.0f, t * 35.0f);
            float toneEnv = attack * std::exp(-t * 5.5f);
            float noiseEnv = attack * std::exp(-t * 9.5f);

            lpNoise = lpNoise * 0.55f + NextNoise() * 0.45f;
            float tone = std::sin(phase) * (1.0f - noiseMix) * toneEnv;
            float nz = lpNoise * noiseMix * noiseEnv;
            float sample = (tone + nz) * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 30000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildMooSound(float baseFreq, float durationSec, float amplitude) {
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        float phase = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(frameCount);
            // Expressive cartoon "Mooo!" contour: gentle rise then warm droop
            float contour = 1.0f + 0.14f * std::sin(t * PI * 1.15f) - 0.16f * t;
            float vibrato = 1.0f + 0.018f * std::sin(t * 28.0f);
            float freq = baseFreq * contour * vibrato;
            phase += 2.0f * PI * freq / static_cast<float>(SAMPLE_RATE);

            float env = std::min(1.0f, t * 9.0f) * std::min(1.0f, (1.0f - t) * 4.5f);
            // Warm nasal formant blend (1st, 2nd, 3rd harmonics)
            float wave = 0.52f * std::sin(phase) + 0.30f * std::sin(phase * 2.0f) + 0.14f * std::sin(phase * 3.0f);
            float sample = wave * env * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 29000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildArpeggioSound(const float* freqs, int count, float noteDur, float amplitude, bool triangleWave = true) {
        float totalDur = noteDur * static_cast<float>(count) + 0.06f;
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * totalDur));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            int idx = std::min(count - 1, static_cast<int>(sec / noteDur));
            float localT = (sec - static_cast<float>(idx) * noteDur) / noteDur;
            float env = std::min(1.0f, localT * 18.0f) * std::exp(-localT * 3.2f);
            if (idx == count - 1) {
                float tailT = std::clamp((sec - static_cast<float>(idx) * noteDur) / (noteDur + 0.06f), 0.0f, 1.0f);
                env = std::min(1.0f, tailT * 18.0f) * (1.0f - tailT);
            }
            float phase = 2.0f * PI * freqs[idx] * sec;
            float wave = triangleWave ? (2.0f / PI) * std::asin(std::sin(phase)) : std::sin(phase);
            float shimmer = 0.25f * std::sin(phase * 2.0f);
            float sample = (wave + shimmer) * env * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 30000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildBellSound(float baseFreq, float durationSec, float amplitude) {
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            float t = sec / durationSec;
            float attack = std::min(1.0f, t * 45.0f);
            float s1 = std::sin(2.0f * PI * baseFreq * sec) * std::exp(-t * 3.8f) * 0.55f;
            float s2 = std::sin(2.0f * PI * (baseFreq * 2.02f) * sec) * std::exp(-t * 5.8f) * 0.28f;
            float s3 = std::sin(2.0f * PI * (baseFreq * 3.16f) * sec) * std::exp(-t * 8.5f) * 0.17f;
            float sample = (s1 + s2 + s3) * attack * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 30000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildWhistleSound(float durationSec, float amplitude) {
        int frameCount = std::max(1, static_cast<int>(SAMPLE_RATE * durationSec));
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        float phase = 0.0f;
        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            float t = sec / durationSec;
            // Double short-long referee blast
            float blast = (t < 0.28f) ? 1.0f : (t < 0.38f ? 0.0f : 1.0f);
            float trill = 1.0f + 0.032f * std::sin(2.0f * PI * 28.0f * sec);
            float freq = 2680.0f * trill;
            phase += 2.0f * PI * freq / static_cast<float>(SAMPLE_RATE);
            float env = blast * std::min(1.0f, t * 24.0f) * std::min(1.0f, (1.0f - t) * 7.0f);
            float am = 0.78f + 0.22f * std::sin(2.0f * PI * 28.0f * sec);
            float sample = std::sin(phase) * env * am * amplitude;
            pcm[i] = static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 29000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildCheerfulMusicLoop(float& outDuration) {
        // Gentle, warm marimba/music-box playground melody (C major pentatonic, ~7.68s seamless loop)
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
        int frameCount = static_cast<int>(SAMPLE_RATE * outDuration);
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            int nIdx = std::min(15, static_cast<int>(sec / noteDur));
            float localT = (sec - static_cast<float>(nIdx) * noteDur) / noteDur;
            float env = std::min(1.0f, localT * 14.0f) * std::exp(-localT * 3.4f);

            float mel = std::sin(2.0f * PI * notes[nIdx] * sec) * env * 0.22f;
            int bIdx = std::min(7, nIdx / 2);
            float bLocal = (sec - static_cast<float>(bIdx) * (noteDur * 2.0f)) / (noteDur * 2.0f);
            float bEnv = std::min(1.0f, bLocal * 10.0f) * std::exp(-bLocal * 2.2f);
            float low = std::sin(2.0f * PI * bass[bIdx] * sec) * bEnv * 0.16f;

            float sVal = mel + low;
            pcm[i] = static_cast<int16_t>(std::clamp(sVal, -1.0f, 1.0f) * 28000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    Sound BuildActionMusicLoop(float& outDuration) {
        // Upbeat, energetic cartoon arcade rhythm loop (32 eighth-notes, ~7.04s seamless loop)
        const float notes[32] = {
            523.25f, 659.25f, 783.99f, 1046.50f, 880.00f, 783.99f, 659.25f, 783.99f,
            587.33f, 698.46f, 880.00f, 783.99f,  698.46f, 659.25f, 587.33f, 659.25f,
            523.25f, 659.25f, 783.99f, 1046.50f, 987.77f, 880.00f, 783.99f, 880.00f,
            1046.50f, 880.00f, 783.99f, 659.25f, 587.33f, 659.25f, 523.25f, 392.00f
        };
        const float bass[16] = {
            130.81f, 196.00f, 130.81f, 196.00f,
            146.83f, 220.00f, 196.00f, 146.83f,
            130.81f, 196.00f, 164.81f, 220.00f,
            174.61f, 196.00f, 130.81f, 196.00f
        };
        constexpr float noteDur = 0.22f;
        outDuration = noteDur * 32.0f;
        int frameCount = static_cast<int>(SAMPLE_RATE * outDuration);
        auto* pcm = static_cast<int16_t*>(std::malloc(static_cast<size_t>(frameCount) * sizeof(int16_t)));
        if (!pcm) return Sound{};

        for (int i = 0; i < frameCount; ++i) {
            float sec = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            int nIdx = std::min(31, static_cast<int>(sec / noteDur));
            float localT = (sec - static_cast<float>(nIdx) * noteDur) / noteDur;
            float env = std::min(1.0f, localT * 18.0f) * std::exp(-localT * 3.8f);

            float ph = 2.0f * PI * notes[nIdx] * sec;
            float tri = (2.0f / PI) * std::asin(std::sin(ph));
            float mel = (tri * 0.72f + std::sin(ph * 2.0f) * 0.20f) * env * 0.20f;

            int bIdx = std::min(15, nIdx / 2);
            float bLocal = (sec - static_cast<float>(bIdx) * (noteDur * 2.0f)) / (noteDur * 2.0f);
            float bEnv = std::min(1.0f, bLocal * 16.0f) * std::exp(-bLocal * 3.0f);
            float low = std::sin(2.0f * PI * bass[bIdx] * sec) * bEnv * 0.18f;

            // Gentle soft pulse kick on every 4th step
            float kick = 0.0f;
            if ((nIdx % 4) == 0 && localT < 0.35f) {
                float kt = localT / 0.35f;
                kick = std::sin(2.0f * PI * (115.0f - 75.0f * kt) * (localT * noteDur)) * (1.0f - kt) * 0.12f;
            }

            float sVal = mel + low + kick;
            pcm[i] = static_cast<int16_t>(std::clamp(sVal, -1.0f, 1.0f) * 28000.0f);
        }
        return FinishWave(pcm, frameCount);
    }

    double MinCooldownFor(SfxType type) {
        switch (type) {
            case SfxType::LaserPew:     return 0.055;
            case SfxType::EnemyHit:     return 0.050;
            case SfxType::CowClash:     return 0.160;
            case SfxType::HammerRepair: return 0.140;
            case SfxType::GemCollect:   return 0.045;
            case SfxType::StudPickup:   return 0.040;
            case SfxType::BrickClick:   return 0.075;
            default:                    return 0.020;
        }
    }
}

void Init() {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        gReady = false;
        return;
    }

    auto set = [](SfxType t, Sound s) { gSfx[static_cast<int>(t)] = s; };

    // UI & Playground Hub
    set(SfxType::UiMove,          BuildToneSound(520.0f, 660.0f, 0.075f, 0.35f, true));
    set(SfxType::UiConfirm,       BuildToneSound(523.0f, 880.0f, 0.16f, 0.42f, true));
    set(SfxType::UiBack,          BuildToneSound(440.0f, 290.0f, 0.12f, 0.34f, true));
    set(SfxType::AttractionHover, BuildToneSound(600.0f, 760.0f, 0.11f, 0.32f, false));
    set(SfxType::AttractionEnter, BuildToneSound(523.0f, 1046.0f, 0.26f, 0.45f, true));
    set(SfxType::Hop,             BuildToneSound(340.0f, 620.0f, 0.12f, 0.32f, false));

    // Adu Sapi
    set(SfxType::CowMooSmall,  BuildMooSound(310.0f, 0.24f, 0.34f));
    set(SfxType::CowMooMedium, BuildMooSound(215.0f, 0.30f, 0.38f));
    set(SfxType::CowMooLarge,  BuildMooSound(142.0f, 0.38f, 0.44f));
    set(SfxType::CowClash,     BuildNoiseImpactSound(150.0f, 62.0f, 0.14f, 0.38f, 0.45f));
    {
        const float boostNotes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
        set(SfxType::CowBoost, BuildArpeggioSound(boostNotes, 4, 0.065f, 0.42f, true));
    }
    set(SfxType::BarnImpact,   BuildNoiseImpactSound(165.0f, 44.0f, 0.28f, 0.50f, 0.55f));

    // Pertahankan Benteng
    set(SfxType::LaserPew,     BuildToneSound(940.0f, 360.0f, 0.075f, 0.24f, true));
    set(SfxType::EnemyHit,     BuildToneSound(420.0f, 240.0f, 0.055f, 0.24f, false));
    set(SfxType::EnemyPop,     BuildNoiseImpactSound(360.0f, 120.0f, 0.11f, 0.34f, 0.35f));
    {
        const float gemNotes[2] = {880.00f, 1318.51f};
        set(SfxType::GemCollect, BuildArpeggioSound(gemNotes, 2, 0.045f, 0.28f, false));
    }
    {
        const float lvlNotes[5] = {523.25f, 659.25f, 783.99f, 1046.50f, 1318.51f};
        set(SfxType::LevelUp, BuildArpeggioSound(lvlNotes, 5, 0.075f, 0.44f, true));
    }
    set(SfxType::HammerRepair, BuildBellSound(1180.0f, 0.14f, 0.30f));
    {
        const float revNotes[4] = {440.00f, 554.37f, 659.25f, 880.00f};
        set(SfxType::ReviveChime, BuildArpeggioSound(revNotes, 4, 0.08f, 0.42f, false));
    }
    set(SfxType::HeroHurt,     BuildNoiseImpactSound(260.0f, 95.0f, 0.18f, 0.42f, 0.40f));

    // Kabur dari Labirin
    set(SfxType::SwitchClick,  BuildToneSound(780.0f, 1020.0f, 0.065f, 0.32f, true));
    set(SfxType::SpringBounce, BuildToneSound(220.0f, 920.0f, 0.24f, 0.44f, false));
    set(SfxType::LeverFlip,    BuildBellSound(640.0f, 0.16f, 0.36f));
    {
        const float keyNotes[3] = {783.99f, 1046.50f, 1567.98f};
        set(SfxType::KeyChime, BuildArpeggioSound(keyNotes, 3, 0.075f, 0.42f, false));
    }
    set(SfxType::CrateRespawn, BuildToneSound(290.0f, 740.0f, 0.20f, 0.36f, false));
    {
        const float clearNotes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
        set(SfxType::LevelClear, BuildArpeggioSound(clearNotes, 4, 0.09f, 0.44f, true));
    }
    set(SfxType::HazardBuzz,   BuildToneSound(240.0f, 110.0f, 0.22f, 0.38f, true));

    // Duel Taman 3D (Tekken 4 Mecha Fight)
    set(SfxType::FightHitLight,  BuildNoiseImpactSound(240.0f, 85.0f, 0.12f, 0.44f, 0.50f));
    set(SfxType::FightHitHeavy,  BuildNoiseImpactSound(190.0f, 46.0f, 0.24f, 0.56f, 0.58f));
    set(SfxType::FightBlock,     BuildBellSound(860.0f, 0.14f, 0.40f));
    set(SfxType::FightThrow,     BuildNoiseImpactSound(145.0f, 38.0f, 0.28f, 0.54f, 0.48f));
    set(SfxType::FightWallSplat, BuildNoiseImpactSound(130.0f, 34.0f, 0.34f, 0.60f, 0.65f));
    set(SfxType::FightBell,      BuildBellSound(720.0f, 0.62f, 0.46f));
    set(SfxType::FightSidestep,  BuildNoiseImpactSound(640.0f, 260.0f, 0.11f, 0.26f, 0.72f));

    // Bola Taman & Global Victory
    set(SfxType::BallKick,     BuildNoiseImpactSound(210.0f, 68.0f, 0.13f, 0.46f, 0.32f));
    set(SfxType::PlayerDash,   BuildNoiseImpactSound(520.0f, 220.0f, 0.12f, 0.28f, 0.68f));
    set(SfxType::GoalWhistle,  BuildWhistleSound(0.48f, 0.40f));
    {
        const float vicNotes[6] = {523.25f, 659.25f, 783.99f, 659.25f, 783.99f, 1046.50f};
        set(SfxType::MatchVictory, BuildArpeggioSound(vicNotes, 6, 0.095f, 0.48f, true));
    }

    // Ekspedisi Gerbang LEGO (plastic brick clatter, click-clack, stud ping & Indy whip crack!)
    set(SfxType::BrickBreak,   BuildNoiseImpactSound(780.0f, 260.0f, 0.14f, 0.44f, 0.62f));
    set(SfxType::BrickClick,   BuildBellSound(1480.0f, 0.065f, 0.34f));
    {
        const float bldNotes[4] = {587.33f, 739.99f, 880.00f, 1174.66f};
        set(SfxType::BuildComplete, BuildArpeggioSound(bldNotes, 4, 0.075f, 0.46f, true));
    }
    {
        const float studNotes[2] = {1174.66f, 1760.00f};
        set(SfxType::StudPickup, BuildArpeggioSound(studNotes, 2, 0.040f, 0.30f, false));
    }
    set(SfxType::WhipCrack,    BuildNoiseImpactSound(1680.0f, 380.0f, 0.11f, 0.48f, 0.80f));

    gBgmCalm = BuildCheerfulMusicLoop(gBgmCalmDur);
    gBgmAction = BuildActionMusicLoop(gBgmActionDur);
    gBgmTimer = 0.0f;
    gPlayingActionBgm = false;
    gLastPlayedTime.fill(-10.0);
    gReady = true;

    ApplySettings();
}

void Shutdown() {
    if (!gReady) return;
    for (auto& s : gSfx) {
        UnloadSound(s);
    }
    UnloadSound(gBgmCalm);
    UnloadSound(gBgmAction);
    CloseAudioDevice();
    gReady = false;
}

void ApplySettings() {
    if (!gReady) return;
    const auto& cfg = SettingsManager::Get();
    SetMasterVolume(cfg.masterVolume);

    float sfxVol = cfg.sfxEnabled ? cfg.sfxVolume : 0.0f;
    for (auto& s : gSfx) {
        SetSoundVolume(s, sfxVol);
    }

    float calmVol = cfg.musicEnabled ? (cfg.musicVolume * 0.55f) : 0.0f;
    float actVol = cfg.musicEnabled ? (cfg.musicVolume * 0.38f) : 0.0f;
    SetSoundVolume(gBgmCalm, calmVol);
    SetSoundVolume(gBgmAction, actVol);
    if (!cfg.musicEnabled) {
        if (IsSoundPlaying(gBgmCalm)) StopSound(gBgmCalm);
        if (IsSoundPlaying(gBgmAction)) StopSound(gBgmAction);
    }
}

void Update(float dt, bool inMenuOrHub) {
    if (!gReady) return;
    const auto& cfg = SettingsManager::Get();

    if (!cfg.musicEnabled || cfg.masterVolume <= 0.001f || cfg.musicVolume <= 0.001f) {
        if (IsSoundPlaying(gBgmCalm)) StopSound(gBgmCalm);
        if (IsSoundPlaying(gBgmAction)) StopSound(gBgmAction);
        return;
    }

    bool wantAction = !inMenuOrHub;
    if (wantAction != gPlayingActionBgm) {
        if (IsSoundPlaying(gBgmCalm)) StopSound(gBgmCalm);
        if (IsSoundPlaying(gBgmAction)) StopSound(gBgmAction);
        gPlayingActionBgm = wantAction;
        gBgmTimer = 0.0f;
    }

    Sound& activeTrack = gPlayingActionBgm ? gBgmAction : gBgmCalm;
    float activeDur = gPlayingActionBgm ? gBgmActionDur : gBgmCalmDur;
    float targetVol = gPlayingActionBgm ? (cfg.musicVolume * 0.38f) : (cfg.musicVolume * 0.55f);
    SetSoundVolume(activeTrack, targetVol);

    gBgmTimer -= dt;
    if (gBgmTimer <= 0.0f || !IsSoundPlaying(activeTrack)) {
        PlaySound(activeTrack);
        gBgmTimer = activeDur - 0.04f;
    }
}

void PlaySfx(SfxType type) {
    if (!gReady) return;
    int idx = static_cast<int>(type);
    if (idx < 0 || idx >= SFX_COUNT) return;

    const auto& cfg = SettingsManager::Get();
    if (!cfg.sfxEnabled || cfg.masterVolume <= 0.001f || cfg.sfxVolume <= 0.001f) return;

    double now = GetTime();
    if (now - gLastPlayedTime[idx] < MinCooldownFor(type)) {
        return;
    }
    gLastPlayedTime[idx] = now;
    PlaySound(gSfx[idx]);
}

} // namespace AudioManager

} // namespace trp
