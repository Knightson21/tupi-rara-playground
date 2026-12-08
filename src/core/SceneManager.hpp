#pragma once

#include "core/InputManager.hpp"
#include "core/Scene.hpp"
#include <memory>
#include <unordered_map>

namespace trp {

struct PlaygroundStats {
    int aduSapiTupiWins = 0;
    int aduSapiRaraWins = 0;
    int bentengWins = 0;
    int labirinClears = 0;
    float labirinBestTime = 0.0f;
    int duelTupiWins = 0;
    int duelRaraWins = 0;
    int bolaTupiWins = 0;
    int bolaRaraWins = 0;
};

class SceneManager {
public:
    void RegisterScene(SceneType type, std::unique_ptr<Scene> scene);
    void SetInitialScene(SceneType type);

    // Smooth fade transition to another scene
    void RequestSceneChange(SceneType target);
    void RequestRestartCurrent();
    void RequestExit() { exitRequested_ = true; }
    bool IsExitRequested() const { return exitRequested_; }

    void Update(float dt, const InputManager& input);
    bool CurrentSceneUses3D() const;
    void Draw3D(const InputManager& input) const;
    void Draw(const InputManager& input) const;

    SceneType GetCurrentSceneType() const { return currentType_; }
    bool IsPaused() const { return paused_; }
    bool IsTransitioning() const { return transitionState_ != TransitionState::None; }

    // Session trophy & scoreboard helpers
    const PlaygroundStats& GetStats() const { return stats_; }
    void RecordAduSapiWin(PlayerId winner);
    void RecordBentengWin();
    void RecordLabirinClear(float clearTimeSeconds);
    void RecordDuelWin(PlayerId winner);
    void RecordBolaWin(PlayerId winner);

private:
    enum class TransitionState {
        None,
        FadeOut,
        FadeIn
    };

    void SwitchSceneImmediate(SceneType target);
    void UpdatePauseMenu(const InputManager& input);
    void DrawPauseMenu() const;

    std::unordered_map<SceneType, std::unique_ptr<Scene>> scenes_;
    Scene* currentScene_ = nullptr;
    SceneType currentType_ = SceneType::Hub;
    SceneType pendingType_ = SceneType::Hub;
    bool pendingRestart_ = false;
    bool exitRequested_ = false;

    TransitionState transitionState_ = TransitionState::None;
    float fadeAlpha_ = 0.0f;
    float fadeSpeed_ = 3.2f;

    bool paused_ = false;
    int pauseSelection_ = 0; // 0 = Resume, 1 = Restart, 2 = Back to Playground
    float pauseAnimTime_ = 0.0f;

    PlaygroundStats stats_{};
};

} // namespace trp
