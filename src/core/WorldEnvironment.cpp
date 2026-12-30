#include "core/WorldEnvironment.hpp"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace trp {

namespace {

constexpr float WEATHER_FADE_DURATION = 6.0f;   // 6-second silky crossfade between weather states

float RangeSmoothstep(float x, float edge0, float edge1) {
    if (std::fabs(edge1 - edge0) < 0.0001f) return (x >= edge1) ? 1.0f : 0.0f;
    float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float PeriodToRepresentativeHour(DayPeriod period) {
    switch (period) {
        case DayPeriod::Pagi:  return 8.5f;   // 08:30
        case DayPeriod::Siang: return 13.0f;  // 13:00
        case DayPeriod::Sore:  return 17.25f; // 17:15 (peak Sore Emas!)
        case DayPeriod::Malam: return 21.5f;  // 21:30 (cozy twilight night!)
    }
    return 9.0f;
}

} // namespace

WorldEnvironment::WorldEnvironment(uint32_t rngSeed) {
    if (rngSeed != 0u) {
        rngState_ = rngSeed;
    } else {
        std::time_t now = std::time(nullptr);
        rngState_ = static_cast<uint32_t>(now) ^ 0x5EA50411u;
        if (rngState_ == 0u) rngState_ = 0x5EA50411u;
    }
    SyncToDeviceClockNow();
}

uint32_t WorldEnvironment::NextRand() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = (x != 0u) ? x : 0x5EA50411u;
    return rngState_;
}

float WorldEnvironment::Smoothstep(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

void WorldEnvironment::ReadLocalClock(int& outMonth, int& outHour, int& outMinute, int& outSecond) const {
    std::time_t now = std::time(nullptr);
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &now);
#else
    localtime_r(&now, &localTm);
#endif
    outMonth  = std::clamp(localTm.tm_mon + 1, 1, 12);
    outHour   = std::clamp(localTm.tm_hour, 0, 23);
    outMinute = std::clamp(localTm.tm_min, 0, 59);
    outSecond = std::clamp(localTm.tm_sec, 0, 59);
}

SeasonType WorldEnvironment::MonthToNorthernSeason(int month1To12) {
    int m = std::clamp(month1To12, 1, 12);
    if (m >= 3 && m <= 5) return SeasonType::Spring;
    if (m >= 6 && m <= 8) return SeasonType::Summer;
    if (m >= 9 && m <= 11) return SeasonType::Autumn;
    return SeasonType::Winter; // Dec (12), Jan (1), Feb (2)
}

DayPeriod WorldEnvironment::HourToDayPeriod(float hourFloat) {
    float h = std::fmod(hourFloat, 24.0f);
    if (h < 0.0f) h += 24.0f;
    if (h >= 5.0f && h < 11.0f)  return DayPeriod::Pagi;
    if (h >= 11.0f && h < 16.0f) return DayPeriod::Siang;
    if (h >= 16.0f && h < 18.5f) return DayPeriod::Sore;
    return DayPeriod::Malam;
}

void WorldEnvironment::ComputeTimeLighting(float hourFloat, float& outMorning, float& outGolden, float& outNight) {
    float h = std::fmod(hourFloat, 24.0f);
    if (h < 0.0f) h += 24.0f;

    // 1. Fresh Morning factor: rises 05:00..06:30, fades 09:30..11:30
    float mUp   = RangeSmoothstep(h, 5.0f, 6.5f);
    float mDown = 1.0f - RangeSmoothstep(h, 9.5f, 11.5f);
    outMorning = std::clamp(mUp * mDown, 0.0f, 1.0f);

    // 2. Warm Golden Hour factor: gentle dawn glow (05:15..07:00) + rich Sore Emas (15:30..19:00, peak ~17:15)
    float dawnGlow = RangeSmoothstep(h, 5.0f, 6.0f) * (1.0f - RangeSmoothstep(h, 6.2f, 7.2f)) * 0.48f;
    float duskGlow = RangeSmoothstep(h, 15.5f, 17.2f) * (1.0f - RangeSmoothstep(h, 17.75f, 19.1f));
    outGolden = std::clamp(std::max(dawnGlow, duskGlow), 0.0f, 1.0f);

    // 3. Cozy Twilight Night factor: smoothly ramps in 17:45..19:15, holds overnight, fades out 04:45..06:15
    if (h >= 17.75f) {
        outNight = RangeSmoothstep(h, 17.75f, 19.25f);
    } else if (h < 6.25f) {
        outNight = 1.0f - RangeSmoothstep(h, 4.75f, 6.25f);
    } else {
        outNight = 0.0f;
    }
}

WeatherType WorldEnvironment::RollWeatherForSeason(SeasonType season, uint32_t& rngState) {
    uint32_t x = (rngState != 0u) ? rngState : 0x5EA50411u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = (x != 0u) ? x : 0x5EA50411u;
    int roll = static_cast<int>(rngState % 100u);

    switch (season) {
        case SeasonType::Spring:
            // Clear 45%, Cloudy 20%, LightRain 25%, PetalBreeze 10%
            if (roll < 45) return WeatherType::Clear;
            if (roll < 65) return WeatherType::Cloudy;
            if (roll < 90) return WeatherType::LightRain;
            return WeatherType::PetalBreeze;

        case SeasonType::Summer:
            // Clear 55%, Cloudy 15%, LightRain 18%, RainStorm 12%
            if (roll < 55) return WeatherType::Clear;
            if (roll < 70) return WeatherType::Cloudy;
            if (roll < 88) return WeatherType::LightRain;
            return WeatherType::RainStorm;

        case SeasonType::Autumn:
            // Clear 30%, Cloudy 25%, AutumnWind 25%, LightRain 20%
            if (roll < 30) return WeatherType::Clear;
            if (roll < 55) return WeatherType::Cloudy;
            if (roll < 80) return WeatherType::AutumnWind;
            return WeatherType::LightRain;

        case SeasonType::Winter:
            // Clear 25%, Cloudy 20%, LightSnow 40%, SnowBlizzard 15%
            if (roll < 25) return WeatherType::Clear;
            if (roll < 45) return WeatherType::Cloudy;
            if (roll < 85) return WeatherType::LightSnow;
            return WeatherType::SnowBlizzard;
    }
    return WeatherType::Clear;
}

float WorldEnvironment::GetWeatherOvercastTarget(WeatherType weather) {
    switch (weather) {
        case WeatherType::Clear:        return 0.0f;
        case WeatherType::PetalBreeze:  return 0.06f;
        case WeatherType::AutumnWind:   return 0.14f;
        case WeatherType::Cloudy:       return 0.42f;
        case WeatherType::LightRain:    return 0.58f;
        case WeatherType::LightSnow:    return 0.36f;
        case WeatherType::RainStorm:    return 0.80f;
        case WeatherType::SnowBlizzard: return 0.62f;
    }
    return 0.0f;
}

void WorldEnvironment::SyncToDeviceClockNow() {
    overrideActive_ = false;
    previewPresetIndex_ = 0;

    int month = 3, hour = 9, minute = 0, second = 0;
    ReadLocalClock(month, hour, minute, second);
    targetHourFloat_ = static_cast<float>(hour) + static_cast<float>(minute) / 60.0f + static_cast<float>(second) / 3600.0f;
    targetSeason_ = MonthToNorthernSeason(month);

    snap_.hour = hour;
    snap_.minute = minute;
    snap_.month = month;
    snap_.usingLiveClock = true;
    snap_.season = targetSeason_;
    snap_.period = HourToDayPeriod(targetHourFloat_);
    ComputeTimeLighting(targetHourFloat_, snap_.morningFactor, snap_.goldenFactor, snap_.nightFactor);

    snap_.seasonWeights = {0.0f, 0.0f, 0.0f, 0.0f};
    snap_.seasonWeights[static_cast<size_t>(targetSeason_)] = 1.0f;

    WeatherType initialWeather = RollWeatherForSeason(targetSeason_, rngState_);
    StartWeatherTransition(initialWeather, true);
    weatherTimer_ = 95.0f + static_cast<float>(NextRand() % 55u);
    clockPollTimer_ = 1.0f;
}

void WorldEnvironment::StartWeatherTransition(WeatherType nextWeather, bool instant) {
    if (instant) {
        prevWeather_ = nextWeather;
        targetWeather_ = nextWeather;
        weatherFadeProgress_ = 1.0f;
        snap_.weather = nextWeather;
        snap_.previousWeather = nextWeather;
        snap_.weatherIntensity = 1.0f;
        snap_.previousWeatherIntensity = 0.0f;
        snap_.overcastFactor = GetWeatherOvercastTarget(nextWeather);
        return;
    }
    if (nextWeather == targetWeather_) return;
    prevWeather_ = targetWeather_;
    targetWeather_ = nextWeather;
    weatherFadeProgress_ = 0.0f;
    snap_.previousWeather = prevWeather_;
    snap_.weather = targetWeather_;
}

void WorldEnvironment::SetOverride(SeasonType season, DayPeriod period, WeatherType weather, bool instant) {
    overrideActive_ = true;
    targetSeason_ = season;
    targetHourFloat_ = PeriodToRepresentativeHour(period);

    snap_.usingLiveClock = false;
    snap_.hour = static_cast<int>(targetHourFloat_);
    snap_.minute = static_cast<int>((targetHourFloat_ - static_cast<float>(snap_.hour)) * 60.0f);
    snap_.season = season;
    snap_.period = period;

    if (instant) {
        ComputeTimeLighting(targetHourFloat_, snap_.morningFactor, snap_.goldenFactor, snap_.nightFactor);
        snap_.seasonWeights = {0.0f, 0.0f, 0.0f, 0.0f};
        snap_.seasonWeights[static_cast<size_t>(season)] = 1.0f;
        StartWeatherTransition(weather, true);
    } else {
        StartWeatherTransition(weather, false);
    }
}

void WorldEnvironment::ClearOverride() {
    overrideActive_ = false;
    previewPresetIndex_ = 0;
    int month = 3, hour = 9, minute = 0, second = 0;
    ReadLocalClock(month, hour, minute, second);
    targetHourFloat_ = static_cast<float>(hour) + static_cast<float>(minute) / 60.0f + static_cast<float>(second) / 3600.0f;
    targetSeason_ = MonthToNorthernSeason(month);
    snap_.usingLiveClock = true;
    snap_.hour = hour;
    snap_.minute = minute;
    snap_.month = month;
    snap_.season = targetSeason_;
    snap_.period = HourToDayPeriod(targetHourFloat_);
    StartWeatherTransition(RollWeatherForSeason(targetSeason_, rngState_), false);
    weatherTimer_ = 95.0f + static_cast<float>(NextRand() % 55u);
}

void WorldEnvironment::CyclePreviewPreset() {
    previewPresetIndex_ = (previewPresetIndex_ + 1) % 5;
    switch (previewPresetIndex_) {
        case 0: ClearOverride(); break; // Back to live device clock & real season!
        case 1: SetOverride(SeasonType::Spring, DayPeriod::Pagi,  WeatherType::PetalBreeze, false); break;
        case 2: SetOverride(SeasonType::Summer, DayPeriod::Siang, WeatherType::LightRain,   false); break;
        case 3: SetOverride(SeasonType::Autumn, DayPeriod::Sore,  WeatherType::AutumnWind,  false); break;
        case 4: SetOverride(SeasonType::Winter, DayPeriod::Malam, WeatherType::LightSnow,   false); break;
    }
}

void WorldEnvironment::Update(float dt) {
    // 1. Poll OS device clock every second when running live
    if (!overrideActive_) {
        clockPollTimer_ -= dt;
        if (clockPollTimer_ <= 0.0f) {
            clockPollTimer_ = 1.0f;
            int month = 3, hour = 9, minute = 0, second = 0;
            ReadLocalClock(month, hour, minute, second);
            targetHourFloat_ = static_cast<float>(hour) + static_cast<float>(minute) / 60.0f + static_cast<float>(second) / 3600.0f;
            SeasonType liveSeason = MonthToNorthernSeason(month);
            if (liveSeason != targetSeason_) {
                targetSeason_ = liveSeason;
                StartWeatherTransition(RollWeatherForSeason(targetSeason_, rngState_), false);
            }
            snap_.hour = hour;
            snap_.minute = minute;
            snap_.month = month;
            snap_.season = targetSeason_;
            snap_.period = HourToDayPeriod(targetHourFloat_);
            snap_.usingLiveClock = true;
        }

        // Probabilistic weather cycle every 90..150 seconds!
        weatherTimer_ -= dt;
        if (weatherTimer_ <= 0.0f) {
            weatherTimer_ = 90.0f + static_cast<float>(NextRand() % 61u);
            WeatherType rolled = RollWeatherForSeason(targetSeason_, rngState_);
            StartWeatherTransition(rolled, false);
        }
    }

    // 2. Framerate-independent silky exponential smoothing for Time-of-Day lighting
    float tgtMorning = 0.0f, tgtGolden = 0.0f, tgtNight = 0.0f;
    ComputeTimeLighting(targetHourFloat_, tgtMorning, tgtGolden, tgtNight);
    float lightLerp = 1.0f - std::exp(-std::max(0.0f, dt) * 1.25f);
    snap_.morningFactor += (tgtMorning - snap_.morningFactor) * lightLerp;
    snap_.goldenFactor  += (tgtGolden  - snap_.goldenFactor)  * lightLerp;
    snap_.nightFactor   += (tgtNight   - snap_.nightFactor)   * lightLerp;

    // 3. Silky-smooth 4-season palette blend weights (sum normalized to 1.0)
    float wSum = 0.0f;
    for (int i = 0; i < 4; ++i) {
        float tgt = (i == static_cast<int>(targetSeason_)) ? 1.0f : 0.0f;
        snap_.seasonWeights[static_cast<size_t>(i)] += (tgt - snap_.seasonWeights[static_cast<size_t>(i)]) * lightLerp;
        wSum += snap_.seasonWeights[static_cast<size_t>(i)];
    }
    if (wSum > 0.0001f) {
        for (auto& w : snap_.seasonWeights) w /= wSum;
    }

    // 4. Silky 6-second Hermite smoothstep weather crossfade!
    if (weatherFadeProgress_ < 1.0f) {
        weatherFadeProgress_ = std::min(1.0f, weatherFadeProgress_ + dt / WEATHER_FADE_DURATION);
    }
    float eased = Smoothstep(weatherFadeProgress_);
    snap_.weather = targetWeather_;
    snap_.previousWeather = prevWeather_;
    snap_.weatherIntensity = eased;
    snap_.previousWeatherIntensity = (targetWeather_ == prevWeather_) ? 0.0f : (1.0f - eased);

    float targetOvercast = GetWeatherOvercastTarget(targetWeather_) * snap_.weatherIntensity
                         + GetWeatherOvercastTarget(prevWeather_) * snap_.previousWeatherIntensity;
    float overcastLerp = 1.0f - std::exp(-std::max(0.0f, dt) * 1.8f);
    snap_.overcastFactor += (targetOvercast - snap_.overcastFactor) * overcastLerp;

    // 5. Occasional gentle distant lightning shimmer during RainStorm
    snap_.lightningFlash = std::max(0.0f, snap_.lightningFlash - dt * 3.2f);
    bool stormActive = (targetWeather_ == WeatherType::RainStorm && snap_.weatherIntensity > 0.55f);
    if (stormActive) {
        stormFlashCooldown_ -= dt;
        if (stormFlashCooldown_ <= 0.0f) {
            snap_.lightningFlash = 0.65f;
            stormFlashCooldown_ = 6.5f + static_cast<float>(NextRand() % 7u);
        }
    }
}

const char* WorldEnvironment::GetPeriodLabel(DayPeriod p) {
    switch (p) {
        case DayPeriod::Pagi:  return "Pagi";
        case DayPeriod::Siang: return "Siang";
        case DayPeriod::Sore:  return "Sore";
        case DayPeriod::Malam: return "Malam";
    }
    return "Pagi";
}

const char* WorldEnvironment::GetSeasonLabel(SeasonType s) {
    switch (s) {
        case SeasonType::Spring: return "Semi";
        case SeasonType::Summer: return "Panas";
        case SeasonType::Autumn: return "Gugur";
        case SeasonType::Winter: return "Dingin";
    }
    return "Semi";
}

const char* WorldEnvironment::GetWeatherLabel(WeatherType w) {
    switch (w) {
        case WeatherType::Clear:        return "Cerah";
        case WeatherType::Cloudy:       return "Berawan";
        case WeatherType::LightRain:    return "Hujan";
        case WeatherType::RainStorm:    return "Badai";
        case WeatherType::PetalBreeze:  return "Sakura";
        case WeatherType::AutumnWind:   return "Angin Daun";
        case WeatherType::LightSnow:    return "Salju";
        case WeatherType::SnowBlizzard: return "Badai Salju";
    }
    return "Cerah";
}

} // namespace trp
