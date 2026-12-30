#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace trp {

enum class DayPeriod : int {
    Pagi = 0,   // 05:00 - 10:59
    Siang = 1,  // 11:00 - 15:59
    Sore = 2,   // 16:00 - 18:29
    Malam = 3   // 18:30 - 04:59
};

enum class SeasonType : int {
    Spring = 0, // Northern Hemisphere: Mar, Apr, May (Musim Semi)
    Summer = 1, // Northern Hemisphere: Jun, Jul, Aug (Musim Panas)
    Autumn = 2, // Northern Hemisphere: Sep, Oct, Nov (Musim Gugur)
    Winter = 3  // Northern Hemisphere: Dec, Jan, Feb (Musim Dingin)
};

enum class WeatherType : int {
    Clear = 0,        // Cerah
    Cloudy = 1,       // Berawan
    LightRain = 2,    // Hujan Ringan
    RainStorm = 3,    // Badai Hujan
    PetalBreeze = 4,  // Angin Kelopak (Semi)
    AutumnWind = 5,   // Angin Daun Gugur (Gugur)
    LightSnow = 6,    // Salju Ringan (Dingin)
    SnowBlizzard = 7  // Badai Salju (Dingin)
};

struct EnvironmentSnapshot {
    // Local clock / preview clock info
    int hour = 9;
    int minute = 0;
    int month = 3; // 1..12
    bool usingLiveClock = true;

    DayPeriod period = DayPeriod::Pagi;
    SeasonType season = SeasonType::Spring;
    WeatherType weather = WeatherType::Clear;
    WeatherType previousWeather = WeatherType::Clear;

    // Smooth continuous [0..1] lighting blend weights (Hermite smoothstepped!)
    float morningFactor = 0.0f;
    float goldenFactor = 0.0f;
    float nightFactor = 0.0f;
    float overcastFactor = 0.0f;

    // Smooth 4-season palette blend weights [Spring, Summer, Autumn, Winter] (sum = 1.0)
    std::array<float, 4> seasonWeights{1.0f, 0.0f, 0.0f, 0.0f};

    // Smooth weather crossfade weights (0..1) for seamless 6-second transitions
    float weatherIntensity = 1.0f;
    float previousWeatherIntensity = 0.0f;
    float lightningFlash = 0.0f;
};

class WorldEnvironment {
public:
    explicit WorldEnvironment(uint32_t rngSeed = 0);

    // Sync immediately to the OS local device clock & Northern Hemisphere calendar month
    void SyncToDeviceClockNow();

    // Advance live clock readout, smooth lighting/season interpolation, and probabilistic weather cycle
    void Update(float dt);

    // Set a manual override (for player HUD quick-preview or QA CLI flags). Pass instant=true for CLI screenshots.
    void SetOverride(SeasonType season, DayPeriod period, WeatherType weather, bool instant = false);
    void ClearOverride();
    bool IsOverrideActive() const { return overrideActive_; }

    // Cycle through interactive player preview presets (Auto PC -> Semi Pagi -> Panas Hujan -> Gugur Sore -> Dingin Malam Salju -> Auto PC)
    void CyclePreviewPreset();

    const EnvironmentSnapshot& GetSnapshot() const { return snap_; }

    // Pure testable static helpers
    static SeasonType MonthToNorthernSeason(int month1To12);
    static DayPeriod HourToDayPeriod(float hourFloat);
    static void ComputeTimeLighting(float hourFloat, float& outMorning, float& outGolden, float& outNight);
    static WeatherType RollWeatherForSeason(SeasonType season, uint32_t& rngState);
    static float GetWeatherOvercastTarget(WeatherType weather);
    static float Smoothstep(float t);

    static const char* GetPeriodLabel(DayPeriod p);
    static const char* GetSeasonLabel(SeasonType s);
    static const char* GetWeatherLabel(WeatherType w);

private:
    void ReadLocalClock(int& outMonth, int& outHour, int& outMinute, int& outSecond) const;
    void StartWeatherTransition(WeatherType nextWeather, bool instant);
    uint32_t NextRand();

    EnvironmentSnapshot snap_{};

    bool overrideActive_ = false;
    int previewPresetIndex_ = 0; // 0 = Auto PC
    SeasonType targetSeason_ = SeasonType::Spring;
    float targetHourFloat_ = 9.0f;
    WeatherType targetWeather_ = WeatherType::Clear;
    WeatherType prevWeather_ = WeatherType::Clear;

    float clockPollTimer_ = 0.0f;
    float weatherTimer_ = 110.0f;
    float weatherFadeProgress_ = 1.0f; // 0..1 over WEATHER_FADE_DURATION seconds
    float stormFlashCooldown_ = 5.0f;
    uint32_t rngState_ = 0x5EA50411u;
};

} // namespace trp
