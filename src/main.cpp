#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "core/SettingsManager.hpp"
#include "graphics/UIHelper.hpp"
#include "scenes/AdventureScene.hpp"
#include "scenes/AduSapiScene.hpp"
#include "scenes/MostWantedScene.hpp"
#include "scenes/BolaScene.hpp"
#include "scenes/DuelScene.hpp"
#include "scenes/HubScene.hpp"
#include "scenes/LabirinScene.hpp"
#include "scenes/MainMenuScene.hpp"
#include "scenes/RumahScene.hpp"
#include "scenes/SportScene.hpp"
#include "scenes/ZombieScene.hpp"

#include "raylib.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

namespace {

void ToggleWindowFullscreenSmart(int& savedWidth, int& savedHeight) {
    if (!IsWindowFullscreen()) {
        savedWidth = GetScreenWidth();
        savedHeight = GetScreenHeight();
        int monitor = GetCurrentMonitor();
        SetWindowSize(GetMonitorWidth(monitor), GetMonitorHeight(monitor));
        ToggleFullscreen();
    } else {
        ToggleFullscreen();
        SetWindowSize(savedWidth, savedHeight);
    }
    trp::SettingsManager::GetMutable().fullscreen = IsWindowFullscreen();
    trp::SettingsManager::Save();
}

} // namespace

int main(int argc, char** argv) {
    // Optional automated screenshot capture mode for visual QA verification
    std::string screenshotPath;
    trp::SceneType startScene = trp::SceneType::MainMenu;
    int initW = trp::SCREEN_WIDTH;
    int initH = trp::SCREEN_HEIGHT;
    bool duelInstantFight = false;
    bool duelSunsetDemo = false;
    bool duelShaheenDemo = false;
    bool duelSamuraiDemo = false;
    bool duelBiomechDemo = false;
    bool duelBrawlerDemo = false;
    bool duelKungFuDemo = false;
    int duelInspectFighter = -1;
    bool aduSapiDemo = false;
    bool bolaDemo = false;
    bool rumahDemo = false;
    int rumahInteriorDemo = -1; // 0=Living, 1=Decorate, 2=BedroomNight, 3=Kitchen
    bool zombieDemo = false;
    bool zombieEndlessDemo = false;
    bool zombieAdvMenuDemo = false;
    bool zombieSurvMenuDemo = false;
    bool zombieBossDemo = false;
    int zombieQuickLevel = -1;
    int zombiePlantsDemo = -1; // 0 = Base 8 + WallNut 3 stages, 1 = 20 PvZ Fusion Hybrids
    int zombieAlmanacTab = -1; // 0 = Base, 1 = Fusion, 2 = Zombies
    bool zombieEnemiesDemo = false;
    bool zombieVfxDemo = false;
    int labirinQuickLevel = -1;
    int mwQuickWave = -1;
    bool mwQuickLobby = false;
    bool mwQuickDraft = false;
    bool mwQuickHighNoon = false;
    bool hubGolden = false;
    bool hubTrophy = false;
    bool hubEnvCustom = false;
    trp::SeasonType hubEnvSeason = trp::SeasonType::Spring;
    trp::DayPeriod hubEnvPeriod = trp::DayPeriod::Pagi;
    trp::WeatherType hubEnvWeather = trp::WeatherType::Clear;
    int sportQuickDemo = -1;
    int legoQuickStage = -1; // -1 none, 0..4 stage, 99 map
    bool legoBossShowcase = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshotPath = argv[++i];
        } else if (std::strcmp(argv[i], "--hub") == 0) {
            startScene = trp::SceneType::Hub;
        } else if (std::strcmp(argv[i], "--hubgolden") == 0) {
            startScene = trp::SceneType::Hub;
            hubGolden = true;
        } else if (std::strcmp(argv[i], "--hubenv") == 0 && i + 3 < argc) {
            startScene = trp::SceneType::Hub;
            hubEnvCustom = true;
            const char* sArg = argv[++i];
            const char* pArg = argv[++i];
            const char* wArg = argv[++i];
            if (std::strcmp(sArg, "summer") == 0) hubEnvSeason = trp::SeasonType::Summer;
            else if (std::strcmp(sArg, "autumn") == 0) hubEnvSeason = trp::SeasonType::Autumn;
            else if (std::strcmp(sArg, "winter") == 0) hubEnvSeason = trp::SeasonType::Winter;
            else hubEnvSeason = trp::SeasonType::Spring;

            if (std::strcmp(pArg, "siang") == 0) hubEnvPeriod = trp::DayPeriod::Siang;
            else if (std::strcmp(pArg, "sore") == 0) hubEnvPeriod = trp::DayPeriod::Sore;
            else if (std::strcmp(pArg, "malam") == 0) hubEnvPeriod = trp::DayPeriod::Malam;
            else hubEnvPeriod = trp::DayPeriod::Pagi;

            if (std::strcmp(wArg, "cloudy") == 0) hubEnvWeather = trp::WeatherType::Cloudy;
            else if (std::strcmp(wArg, "rain") == 0) hubEnvWeather = trp::WeatherType::LightRain;
            else if (std::strcmp(wArg, "storm") == 0) hubEnvWeather = trp::WeatherType::RainStorm;
            else if (std::strcmp(wArg, "petals") == 0) hubEnvWeather = trp::WeatherType::PetalBreeze;
            else if (std::strcmp(wArg, "leaves") == 0) hubEnvWeather = trp::WeatherType::AutumnWind;
            else if (std::strcmp(wArg, "snow") == 0) hubEnvWeather = trp::WeatherType::LightSnow;
            else if (std::strcmp(wArg, "blizzard") == 0) hubEnvWeather = trp::WeatherType::SnowBlizzard;
            else hubEnvWeather = trp::WeatherType::Clear;
        } else if (std::strcmp(argv[i], "--hubtrophy") == 0) {
            startScene = trp::SceneType::Hub;
            hubTrophy = true;
        } else if (std::strcmp(argv[i], "--legomap") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 99;
        } else if (std::strcmp(argv[i], "--lego1") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 0;
        } else if (std::strcmp(argv[i], "--lego2") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 1;
        } else if (std::strcmp(argv[i], "--lego3") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 2;
        } else if (std::strcmp(argv[i], "--lego4") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 3;
        } else if (std::strcmp(argv[i], "--legoboss") == 0) {
            startScene = trp::SceneType::GerbangPetualangan;
            legoQuickStage = 4;
            legoBossShowcase = true;
        } else if (std::strcmp(argv[i], "--sport") == 0) {
            startScene = trp::SceneType::GedungOlahraga;
        } else if (std::strcmp(argv[i], "--sporttennis") == 0) {
            startScene = trp::SceneType::GedungOlahraga;
            sportQuickDemo = 0;
        } else if (std::strcmp(argv[i], "--sportbowling") == 0) {
            startScene = trp::SceneType::GedungOlahraga;
            sportQuickDemo = 1;
        } else if (std::strcmp(argv[i], "--sportarchery") == 0) {
            startScene = trp::SceneType::GedungOlahraga;
            sportQuickDemo = 2;
        } else if (std::strcmp(argv[i], "--adusapi") == 0) {
            startScene = trp::SceneType::AduSapi;
        } else if (std::strcmp(argv[i], "--adusapidemo") == 0) {
            startScene = trp::SceneType::AduSapi;
            aduSapiDemo = true;
        } else if (std::strcmp(argv[i], "--bola") == 0) {
            startScene = trp::SceneType::BolaTaman;
        } else if (std::strcmp(argv[i], "--bolademo") == 0) {
            startScene = trp::SceneType::BolaTaman;
            bolaDemo = true;
        } else if (std::strcmp(argv[i], "--zombie") == 0) {
            startScene = trp::SceneType::KebunZombie;
        } else if (std::strcmp(argv[i], "--zombiedemo") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieDemo = true;
        } else if (std::strcmp(argv[i], "--zombieendless") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieEndlessDemo = true;
        } else if (std::strcmp(argv[i], "--zombieadv") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieAdvMenuDemo = true;
        } else if (std::strcmp(argv[i], "--zombiesurv") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieSurvMenuDemo = true;
        } else if (std::strcmp(argv[i], "--zombieboss") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieBossDemo = true;
        } else if (std::strcmp(argv[i], "--zombielevel") == 0 && i + 1 < argc) {
            startScene = trp::SceneType::KebunZombie;
            zombieQuickLevel = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--zombieplants") == 0 && i + 1 < argc) {
            startScene = trp::SceneType::KebunZombie;
            zombiePlantsDemo = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--zombiealmanac") == 0 && i + 1 < argc) {
            startScene = trp::SceneType::KebunZombie;
            zombieAlmanacTab = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--zombieenemies") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieEnemiesDemo = true;
        } else if (std::strcmp(argv[i], "--zombievfx") == 0) {
            startScene = trp::SceneType::KebunZombie;
            zombieVfxDemo = true;
        } else if (std::strcmp(argv[i], "--rumah") == 0) {
            startScene = trp::SceneType::RumahKostum;
        } else if (std::strcmp(argv[i], "--rumahdemo") == 0) {
            startScene = trp::SceneType::RumahKostum;
            rumahDemo = true;
        } else if (std::strcmp(argv[i], "--rumahinterior") == 0) {
            startScene = trp::SceneType::RumahKostum;
            rumahInteriorDemo = 0;
        } else if (std::strcmp(argv[i], "--rumahdecorate") == 0) {
            startScene = trp::SceneType::RumahKostum;
            rumahInteriorDemo = 1;
        } else if (std::strcmp(argv[i], "--rumahbedroom") == 0) {
            startScene = trp::SceneType::RumahKostum;
            rumahInteriorDemo = 2;
        } else if (std::strcmp(argv[i], "--rumahkitchen") == 0) {
            startScene = trp::SceneType::RumahKostum;
            rumahInteriorDemo = 3;
        } else if (std::strcmp(argv[i], "--mostwanted") == 0 || std::strcmp(argv[i], "--benteng") == 0) {
            startScene = trp::SceneType::PertahankanBenteng;
            mwQuickLobby = true;
        } else if ((std::strcmp(argv[i], "--mostwantedwave") == 0 || std::strcmp(argv[i], "--bentengwave") == 0) && i + 1 < argc) {
            startScene = trp::SceneType::PertahankanBenteng;
            mwQuickWave = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--mostwantedhighnoon") == 0) {
            startScene = trp::SceneType::PertahankanBenteng;
            mwQuickWave = 7;
            mwQuickHighNoon = true;
        } else if (std::strcmp(argv[i], "--mostwanteddraft") == 0 || std::strcmp(argv[i], "--bentengshop") == 0) {
            startScene = trp::SceneType::PertahankanBenteng;
            mwQuickDraft = true;
        } else if (std::strcmp(argv[i], "--labirin") == 0) {
            startScene = trp::SceneType::KaburLabirin;
        } else if (std::strcmp(argv[i], "--labirinlevel") == 0 && i + 1 < argc) {
            startScene = trp::SceneType::KaburLabirin;
            labirinQuickLevel = std::atoi(argv[++i]) - 1;
        } else if (std::strcmp(argv[i], "--duel") == 0) {
            startScene = trp::SceneType::DuelTaman;
        } else if (std::strcmp(argv[i], "--duelfight") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelInstantFight = true;
        } else if (std::strcmp(argv[i], "--duelsunset") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelSunsetDemo = true;
        } else if (std::strcmp(argv[i], "--duelshaheen") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelShaheenDemo = true;
        } else if (std::strcmp(argv[i], "--duelsamurai") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelSamuraiDemo = true;
        } else if (std::strcmp(argv[i], "--duelbiomech") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelBiomechDemo = true;
        } else if (std::strcmp(argv[i], "--duelbrawler") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelBrawlerDemo = true;
        } else if (std::strcmp(argv[i], "--duelkungfu") == 0) {
            startScene = trp::SceneType::DuelTaman;
            duelKungFuDemo = true;
        } else if (std::strcmp(argv[i], "--inspect") == 0 && i + 1 < argc) {
            startScene = trp::SceneType::DuelTaman;
            const char* who = argv[++i];
            if (std::strcmp(who, "alina") == 0) duelInspectFighter = static_cast<int>(trp::duel::FighterId::Alina);
            else if (std::strcmp(who, "kenshin") == 0) duelInspectFighter = static_cast<int>(trp::duel::FighterId::Kenshin);
            else duelInspectFighter = static_cast<int>(trp::duel::FighterId::Ryuji);
        } else if (std::strcmp(argv[i], "--1080p") == 0) {
            initW = 1920;
            initH = 1080;
        }
    }

    trp::SettingsManager::Load();
    trp::SaveManager::Load();
    trp::SaveManager::ApplyToCustomizationStore();

    // Native 4x Hardware MSAA + High-DPI rendering directly to display backbuffer (ZERO low-res FBO pixelation!)
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(initW, initH, trp::WINDOW_TITLE);
    trp::InputManager::RegisterPlayStationMappings();
    SetWindowMinSize(640, 360);
    SetTargetFPS(trp::TARGET_FPS);
    // Keep ESC available for menus and pause instead of immediately closing the app
    SetExitKey(KEY_NULL);

    trp::UIHelper::InitFonts();
    trp::AudioManager::Init();

    int savedWinW = initW;
    int savedWinH = initH;
    if (screenshotPath.empty() && trp::SettingsManager::Get().fullscreen && !IsWindowFullscreen()) {
        ToggleWindowFullscreenSmart(savedWinW, savedWinH);
    }

    {
        trp::InputManager inputManager;
        trp::SceneManager sceneManager;
        sceneManager.LoadStats(trp::SaveManager::Get().stats);

        auto aduSapiScenePtr = std::make_unique<trp::AduSapiScene>();
        trp::AduSapiScene* aduSapiRaw = aduSapiScenePtr.get();
        auto duelScenePtr = std::make_unique<trp::DuelScene>();
        trp::DuelScene* duelRaw = duelScenePtr.get();
        auto labirinScenePtr = std::make_unique<trp::LabirinScene>();
        trp::LabirinScene* labirinRaw = labirinScenePtr.get();
        auto mostWantedScenePtr = std::make_unique<trp::MostWantedScene>();
        trp::MostWantedScene* mostWantedRaw = mostWantedScenePtr.get();
        auto bolaScenePtr = std::make_unique<trp::BolaScene>();
        trp::BolaScene* bolaRaw = bolaScenePtr.get();
        auto zombieScenePtr = std::make_unique<trp::ZombieScene>();
        trp::ZombieScene* zombieRaw = zombieScenePtr.get();
        auto sportScenePtr = std::make_unique<trp::SportScene>();
        trp::SportScene* sportRaw = sportScenePtr.get();
        auto advScenePtr = std::make_unique<trp::AdventureScene>();
        trp::AdventureScene* advRaw = advScenePtr.get();
        auto rumahScenePtr = std::make_unique<trp::RumahScene>();
        trp::RumahScene* rumahRaw = rumahScenePtr.get();
        rumahRaw->SetTurntableRenderer(duelRaw);

        auto hubScenePtr = std::make_unique<trp::HubScene>();
        trp::HubScene* hubRaw = hubScenePtr.get();

        sceneManager.RegisterScene(trp::SceneType::MainMenu, std::make_unique<trp::MainMenuScene>());
        sceneManager.RegisterScene(trp::SceneType::Hub, std::move(hubScenePtr));
        sceneManager.RegisterScene(trp::SceneType::AduSapi, std::move(aduSapiScenePtr));
        sceneManager.RegisterScene(trp::SceneType::PertahankanBenteng, std::move(mostWantedScenePtr));
        sceneManager.RegisterScene(trp::SceneType::KaburLabirin, std::move(labirinScenePtr));
        sceneManager.RegisterScene(trp::SceneType::DuelTaman, std::move(duelScenePtr));
        sceneManager.RegisterScene(trp::SceneType::BolaTaman, std::move(bolaScenePtr));
        sceneManager.RegisterScene(trp::SceneType::RumahKostum, std::move(rumahScenePtr));
        sceneManager.RegisterScene(trp::SceneType::KebunZombie, std::move(zombieScenePtr));
        sceneManager.RegisterScene(trp::SceneType::GedungOlahraga, std::move(sportScenePtr));
        sceneManager.RegisterScene(trp::SceneType::GerbangPetualangan, std::move(advScenePtr));

        sceneManager.SetInitialScene(startScene);
        if (hubEnvCustom) {
            hubRaw->QuickSetEnvironment(hubEnvSeason, hubEnvPeriod, hubEnvWeather);
        } else if (hubGolden) {
            hubRaw->QuickSetGoldenHour();
        }
        if (hubTrophy) {
            hubRaw->QuickOpenTrophyModal();
        }
        if (aduSapiDemo) {
            aduSapiRaw->QuickShowcaseDemo();
        }
        if (rumahDemo) {
            rumahRaw->QuickShowcaseDemo();
        } else if (rumahInteriorDemo == 0) {
            rumahRaw->QuickShowcaseInterior(trp::home::RoomId::RuangTamu, false, false);
        } else if (rumahInteriorDemo == 1) {
            rumahRaw->QuickShowcaseInterior(trp::home::RoomId::RuangTamu, true, false);
        } else if (rumahInteriorDemo == 2) {
            rumahRaw->QuickShowcaseInterior(trp::home::RoomId::KamarTidur, false, true);
        } else if (rumahInteriorDemo == 3) {
            rumahRaw->QuickShowcaseInterior(trp::home::RoomId::DapurHobi, false, false);
        }
        if (duelInspectFighter >= 0) {
            duelRaw->QuickStartInspect(static_cast<trp::duel::FighterId>(duelInspectFighter));
        } else if (duelShaheenDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::AtapKastil, false,
                                     trp::duel::FighterId::Tariq, trp::duel::FighterId::Zara, true,
                                     trp::duel::MoveId::ForwardKick, trp::duel::MoveId::ForwardPunch);
        } else if (duelSamuraiDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::DojoTaman, false,
                                     trp::duel::FighterId::Kenshin, trp::duel::FighterId::Titan, true,
                                     trp::duel::MoveId::Jab3, trp::duel::MoveId::ForwardKick);
        } else if (duelBiomechDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::DojoTaman, false,
                                     trp::duel::FighterId::Ryuji, trp::duel::FighterId::Taiga, true,
                                     trp::duel::MoveId::Jab2, trp::duel::MoveId::Kick3);
        } else if (duelBrawlerDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::DojoTaman, true,
                                     trp::duel::FighterId::Bara, trp::duel::FighterId::Leon, true,
                                     trp::duel::MoveId::ForwardPunch, trp::duel::MoveId::ForwardPunch);
        } else if (duelKungFuDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::AtapKastil, false,
                                     trp::duel::FighterId::Meilin, trp::duel::FighterId::Claire, true,
                                     trp::duel::MoveId::ForwardPunch, trp::duel::MoveId::ForwardKick);
        } else if (duelSunsetDemo) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::PantaiSunset, true,
                                     trp::duel::FighterId::Ryuji, trp::duel::FighterId::Alina, true,
                                     trp::duel::MoveId::ForwardPunch, trp::duel::MoveId::ForwardPunch);
        } else if (duelInstantFight) {
            duelRaw->QuickStartFight(trp::duel::ArenaTheme::DojoTaman, false,
                                     trp::duel::FighterId::Tariq, trp::duel::FighterId::Zara, false);
        }
        if (bolaDemo) {
            bolaRaw->QuickShowcaseDemo();
        }
        if (zombieAlmanacTab >= 0) {
            zombieRaw->QuickOpenAlmanac(zombieAlmanacTab);
        } else if (zombieVfxDemo) {
            zombieRaw->QuickShowcaseVfx();
        } else if (zombieEnemiesDemo) {
            zombieRaw->QuickShowcaseAllZombies();
        } else if (zombiePlantsDemo >= 0) {
            zombieRaw->QuickShowcaseAllPlants(zombiePlantsDemo > 0);
        } else if (zombieQuickLevel >= 1) {
            zombieRaw->QuickStartAdventureShowcase(zombieQuickLevel);
        } else if (zombieBossDemo) {
            zombieRaw->QuickStartAdventureShowcase(50);
        } else if (zombieAdvMenuDemo) {
            zombieRaw->QuickOpenAdventureSelect(0);
        } else if (zombieSurvMenuDemo) {
            zombieRaw->QuickOpenSurvivalSelect();
        } else if (zombieEndlessDemo) {
            zombieRaw->QuickShowcaseDemo(true);
        } else if (zombieDemo) {
            zombieRaw->QuickShowcaseDemo(false);
        }
        if (labirinQuickLevel >= 0) {
            labirinRaw->QuickStartLevel(labirinQuickLevel);
        }
        if (mwQuickWave > 0) {
            mostWantedRaw->QuickStartWave(mwQuickWave, mwQuickHighNoon);
        } else if (mwQuickDraft) {
            mostWantedRaw->QuickOpenDraft();
        } else if (mwQuickLobby) {
            mostWantedRaw->QuickShowLobbyWithGold(450);
        }
        if (sportQuickDemo >= 0) {
            sportRaw->QuickStartSport(static_cast<trp::sport::SportEventType>(sportQuickDemo), true);
        }
        if (legoQuickStage == 99) {
            advRaw->QuickOpenMap();
        } else if (legoQuickStage >= 0 && legoQuickStage < trp::adventure::kStageCount) {
            advRaw->QuickStartStage(static_cast<trp::adventure::StageId>(legoQuickStage), legoBossShowcase);
        }

        int frameCounter = 0;

        while (!WindowShouldClose() && !sceneManager.IsExitRequested()) {
            if (IsKeyPressed(KEY_F11) || trp::SettingsManager::ConsumeFullscreenToggleRequest()) {
                ToggleWindowFullscreenSmart(savedWinW, savedWinH);
            }

            float dt = std::min(GetFrameTime(), 0.05f);
            if (dt <= 0.0f) dt = 1.0f / 60.0f;

            // Compute exact 16:9 viewport transform BEFORE polling input so mouse coordinates match 2D UI 1:1
            int winW = GetScreenWidth();
            int winH = GetScreenHeight();
            float scale = std::min(static_cast<float>(winW) / static_cast<float>(trp::SCREEN_WIDTH),
                                   static_cast<float>(winH) / static_cast<float>(trp::SCREEN_HEIGHT));
            int destW = static_cast<int>(trp::SCREEN_WIDTH * scale);
            int destH = static_cast<int>(trp::SCREEN_HEIGHT * scale);
            int destX = (winW - destW) / 2;
            int destY = (winH - destH) / 2;

            inputManager.SetViewportTransform(destX, destY, scale);
            inputManager.Update();
            sceneManager.Update(dt, inputManager);

            trp::SceneType cur = sceneManager.GetCurrentSceneType();
            bool inMenuOrHub = (cur == trp::SceneType::MainMenu || cur == trp::SceneType::Hub || cur == trp::SceneType::RumahKostum);
            trp::AudioManager::Update(dt, inMenuOrHub);

            Camera2D viewportCam{};
            viewportCam.offset = {static_cast<float>(destX), static_cast<float>(destY)};
            viewportCam.target = {0.0f, 0.0f};
            viewportCam.rotation = 0.0f;
            viewportCam.zoom = scale;

            BeginDrawing();
            ClearBackground({18, 22, 30, 255});
            BeginScissorMode(destX, destY, destW, destH);
            if (sceneManager.CurrentSceneUses3D()) {
                sceneManager.Draw3D(inputManager);
            }
            BeginMode2D(viewportCam);
            sceneManager.Draw(inputManager);
            EndMode2D();
            EndScissorMode();
            EndDrawing();

            frameCounter++;
            if (!screenshotPath.empty() && frameCounter >= 25) {
                TakeScreenshot(screenshotPath.c_str());
                break;
            }
        }
    }

    trp::AudioManager::Shutdown();
    trp::UIHelper::ShutdownFonts();
    CloseWindow();
    return 0;
}
