#include "core/WorldEnvironment.hpp"
#include <cmath>
#include <iostream>

using namespace trp;

namespace {
int gPassed = 0;
int gFailed = 0;

void Check(bool cond, const char* name) {
    if (cond) {
        std::cout << "[PASS] " << name << "\n";
        ++gPassed;
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        ++gFailed;
    }
}
} // namespace

int main() {
    // 1. Northern Hemisphere 12-month season mapping
    Check(WorldEnvironment::MonthToNorthernSeason(12) == SeasonType::Winter &&
          WorldEnvironment::MonthToNorthernSeason(1)  == SeasonType::Winter &&
          WorldEnvironment::MonthToNorthernSeason(2)  == SeasonType::Winter,
          "Dec-Jan-Feb map to Northern Hemisphere Winter (Musim Dingin)");

    Check(WorldEnvironment::MonthToNorthernSeason(3) == SeasonType::Spring &&
          WorldEnvironment::MonthToNorthernSeason(4) == SeasonType::Spring &&
          WorldEnvironment::MonthToNorthernSeason(5) == SeasonType::Spring,
          "Mar-Apr-May map to Northern Hemisphere Spring (Musim Semi)");

    Check(WorldEnvironment::MonthToNorthernSeason(6) == SeasonType::Summer &&
          WorldEnvironment::MonthToNorthernSeason(7) == SeasonType::Summer &&
          WorldEnvironment::MonthToNorthernSeason(8) == SeasonType::Summer,
          "Jun-Jul-Aug map to Northern Hemisphere Summer (Musim Panas)");

    Check(WorldEnvironment::MonthToNorthernSeason(9)  == SeasonType::Autumn &&
          WorldEnvironment::MonthToNorthernSeason(10) == SeasonType::Autumn &&
          WorldEnvironment::MonthToNorthernSeason(11) == SeasonType::Autumn,
          "Sep-Oct-Nov map to Northern Hemisphere Autumn (Musim Gugur)");

    // 2. 24-hour Pagi / Siang / Sore / Malam mapping + continuous smooth lighting
    Check(WorldEnvironment::HourToDayPeriod(7.5f)  == DayPeriod::Pagi &&
          WorldEnvironment::HourToDayPeriod(13.0f) == DayPeriod::Siang &&
          WorldEnvironment::HourToDayPeriod(17.2f) == DayPeriod::Sore &&
          WorldEnvironment::HourToDayPeriod(21.0f) == DayPeriod::Malam &&
          WorldEnvironment::HourToDayPeriod(2.5f)  == DayPeriod::Malam,
          "24-hour local clock maps accurately to Pagi, Siang, Sore, and Malam");

    float m = 0.0f, g = 0.0f, n = 0.0f;
    WorldEnvironment::ComputeTimeLighting(17.2f, m, g, n);
    Check(g > 0.7f && n < 0.2f, "Sore (17:12) peaks warm goldenFactor smoothly");
    WorldEnvironment::ComputeTimeLighting(22.0f, m, g, n);
    Check(n > 0.95f && g < 0.05f, "Malam (22:00) reaches full smooth twilight nightFactor");
    WorldEnvironment::ComputeTimeLighting(13.0f, m, g, n);
    Check(m < 0.05f && g < 0.05f && n < 0.05f, "Siang (13:00) gives crisp pure daylight");

    // 3. Seasonal weather probability tables (1000 deterministic rolls per season)
    uint32_t rng = 123456u;
    int winterSnow = 0, winterRain = 0;
    for (int i = 0; i < 1000; ++i) {
        WeatherType w = WorldEnvironment::RollWeatherForSeason(SeasonType::Winter, rng);
        if (w == WeatherType::LightSnow || w == WeatherType::SnowBlizzard) ++winterSnow;
        if (w == WeatherType::LightRain || w == WeatherType::RainStorm) ++winterRain;
    }
    Check(winterSnow > 450 && winterRain == 0,
          "Winter rolls snow (~55%) and never rolls summer rain");

    int springPetal = 0, springSnow = 0;
    for (int i = 0; i < 1000; ++i) {
        WeatherType w = WorldEnvironment::RollWeatherForSeason(SeasonType::Spring, rng);
        if (w == WeatherType::PetalBreeze) ++springPetal;
        if (w == WeatherType::LightSnow || w == WeatherType::SnowBlizzard) ++springSnow;
    }
    Check(springPetal > 50 && springSnow == 0,
          "Spring rolls cherry-blossom PetalBreeze and never rolls winter snow");

    int autumnLeaf = 0;
    for (int i = 0; i < 1000; ++i) {
        if (WorldEnvironment::RollWeatherForSeason(SeasonType::Autumn, rng) == WeatherType::AutumnWind) {
            ++autumnLeaf;
        }
    }
    Check(autumnLeaf > 180, "Autumn rolls AutumnWind (~25%) reliably");

    // 4. Smooth transition test (6-second weather crossfade + smooth season/lighting interpolation!)
    WorldEnvironment env(999u);
    env.SetOverride(SeasonType::Spring, DayPeriod::Pagi, WeatherType::Clear, true);
    Check(env.GetSnapshot().seasonWeights[0] > 0.99f && env.GetSnapshot().weatherIntensity > 0.99f,
          "Instant override sets exact initial state cleanly");

    env.SetOverride(SeasonType::Winter, DayPeriod::Malam, WeatherType::LightSnow, false);
    env.Update(2.0f); // Mid-transition (~33% through 6s weather fade!)
    const auto& mid = env.GetSnapshot();
    Check(mid.weatherIntensity > 0.05f && mid.weatherIntensity < 0.95f &&
          mid.previousWeather == WeatherType::Clear &&
          mid.previousWeatherIntensity > 0.05f &&
          mid.nightFactor > 0.1f && mid.nightFactor < 0.99f,
          "Weather crossfade and time-of-day transitions interpolate smoothly without snapping");

    for (int i = 0; i < 80; ++i) env.Update(0.1f); // Advance 8 seconds
    const auto& end = env.GetSnapshot();
    Check(end.weatherIntensity > 0.99f && end.previousWeatherIntensity < 0.01f &&
          end.seasonWeights[3] > 0.98f && end.nightFactor > 0.98f,
          "Smooth transition converges cleanly to target season, night lighting, and snow");

    // 5. Real-time device clock sync sanity
    env.SyncToDeviceClockNow();
    const auto& live = env.GetSnapshot();
    Check(live.usingLiveClock && live.hour >= 0 && live.hour <= 23 &&
          live.month >= 1 && live.month <= 12,
          "SyncToDeviceClockNow reads valid live OS local hour & calendar month");

    std::cout << "\nSummary: " << gPassed << " passed, " << gFailed << " failed.\n";
    return (gFailed == 0) ? 0 : 1;
}
