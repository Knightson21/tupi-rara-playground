#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "core/SettingsManager.hpp"
#include "scenes/AduSapiScene.hpp"
#include "scenes/BentengScene.hpp"
#include "scenes/BolaScene.hpp"
#include "scenes/DuelScene.hpp"
#include "scenes/HubScene.hpp"
#include "scenes/LabirinScene.hpp"
#include "scenes/MainMenuScene.hpp"
#include "scenes/RumahScene.hpp"

#include "raylib.h"
#include <algorithm>
#include <memory>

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

int main() {
    trp::SettingsManager::Load();

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(trp::SCREEN_WIDTH, trp::SCREEN_HEIGHT, trp::WINDOW_TITLE);
    SetWindowMinSize(640, 360);
    SetTargetFPS(trp::TARGET_FPS);
    // Keep ESC available for menus and pause instead of immediately closing the app
    SetExitKey(KEY_NULL);

    trp::AudioManager::Init();

    int savedWinW = trp::SCREEN_WIDTH;
    int savedWinH = trp::SCREEN_HEIGHT;
    if (trp::SettingsManager::Get().fullscreen && !IsWindowFullscreen()) {
        ToggleWindowFullscreenSmart(savedWinW, savedWinH);
    }

    // Virtual 1280x720 render target for crisp aspect-preserving scaling in both windowed and fullscreen
    RenderTexture2D renderTarget = LoadRenderTexture(trp::SCREEN_WIDTH, trp::SCREEN_HEIGHT);
    SetTextureFilter(renderTarget.texture, TEXTURE_FILTER_BILINEAR);

    trp::InputManager inputManager;
    trp::SceneManager sceneManager;

    sceneManager.RegisterScene(trp::SceneType::MainMenu, std::make_unique<trp::MainMenuScene>());
    sceneManager.RegisterScene(trp::SceneType::Hub, std::make_unique<trp::HubScene>());
    sceneManager.RegisterScene(trp::SceneType::AduSapi, std::make_unique<trp::AduSapiScene>());
    sceneManager.RegisterScene(trp::SceneType::PertahankanBenteng, std::make_unique<trp::BentengScene>());
    sceneManager.RegisterScene(trp::SceneType::KaburLabirin, std::make_unique<trp::LabirinScene>());
    sceneManager.RegisterScene(trp::SceneType::DuelTaman, std::make_unique<trp::DuelScene>());
    sceneManager.RegisterScene(trp::SceneType::BolaTaman, std::make_unique<trp::BolaScene>());
    sceneManager.RegisterScene(trp::SceneType::RumahKostum, std::make_unique<trp::RumahScene>());

    // Launch directly into the illustrated Main Menu!
    sceneManager.SetInitialScene(trp::SceneType::MainMenu);

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_F11) || trp::SettingsManager::ConsumeFullscreenToggleRequest()) {
            ToggleWindowFullscreenSmart(savedWinW, savedWinH);
        }

        float dt = std::min(GetFrameTime(), 0.05f);

        inputManager.Update();
        sceneManager.Update(dt, inputManager);

        trp::SceneType cur = sceneManager.GetCurrentSceneType();
        bool inMenuOrHub = (cur == trp::SceneType::MainMenu || cur == trp::SceneType::Hub || cur == trp::SceneType::RumahKostum);
        trp::AudioManager::Update(dt, inMenuOrHub);

        // Render scene into 1280x720 virtual framebuffer
        BeginTextureMode(renderTarget);
        sceneManager.Draw(inputManager);
        EndTextureMode();

        // Present letterboxed framebuffer to actual window/fullscreen surface
        int winW = GetScreenWidth();
        int winH = GetScreenHeight();
        float scale = std::min(static_cast<float>(winW) / trp::SCREEN_WIDTH,
                               static_cast<float>(winH) / trp::SCREEN_HEIGHT);
        float destW = trp::SCREEN_WIDTH * scale;
        float destH = trp::SCREEN_HEIGHT * scale;
        float destX = (winW - destW) * 0.5f;
        float destY = (winH - destH) * 0.5f;

        Rectangle sourceRec{0.0f, 0.0f, static_cast<float>(renderTarget.texture.width),
                            -static_cast<float>(renderTarget.texture.height)};
        Rectangle destRec{destX, destY, destW, destH};

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(renderTarget.texture, sourceRec, destRec, {0.0f, 0.0f}, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(renderTarget);
    trp::AudioManager::Shutdown();
    CloseWindow();
    return 0;
}
