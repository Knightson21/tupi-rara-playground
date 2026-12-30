#pragma once

#include "core/InputManager.hpp"
#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"
#include "games/sport/SportLogic.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

class SportScene : public Scene {
public:
    SportScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return phase_ == SportPhase::Playing; }

    // Automated showcase / CLI testing helper
    void QuickStartSport(sport::SportEventType eventType, bool demoShowcase = false);

private:
    enum class SportPhase {
        Lobby = 0,
        Playing,
        MatchOver
    };

    sport::SportCommand BuildCommand(const PlayerInputState& st) const;
    void StartSelectedSport(sport::SportEventType eventType);
    void ProcessSportEvents(const std::vector<sport::SportEvent>& events, SceneManager& manager);

    void UpdateLobby(float dt, const InputManager& input, SceneManager& manager);
    void UpdatePlaying(float dt, const InputManager& input, SceneManager& manager);
    void UpdateMatchOver(float dt, const InputManager& input, SceneManager& manager);

    void DrawLobby(const InputManager& input) const;
    void DrawTennis(const InputManager& input) const;
    void DrawBowling(const InputManager& input) const;
    void DrawArchery(const InputManager& input) const;
    void DrawMatchOver(const InputManager& input) const;

    // Coordinate projection helpers
    Vector2 ProjectTennisCourt(float nx, float ny) const;
    Vector2 ProjectBowlingLane(int laneIdx, float lx, float ly, float* outScale = nullptr) const;
    Vector2 ProjectArcheryTarget(int playerIdx, float tx, float ty) const;

    SportPhase phase_ = SportPhase::Lobby;
    sport::SportEventType selectedSport_ = sport::SportEventType::Tennis;
    int lobbyHoverIdx_ = 0;
    int matchOverSelection_ = 0;

    sport::TennisMatch tennis_{};
    sport::BowlingMatch bowling_{};
    sport::ArcheryMatch archery_{};

    ParticleSystem particles_{};
    float elapsedTime_ = 0.0f;
    float inputGuard_ = 0.0f;
    float bannerTimer_ = 0.0f;
    std::string activeBanner_;
    Color activeBannerColor_{255, 224, 92, 255};
    float screenShake_ = 0.0f;
    float matchSlowMoTimer_ = 0.0f;
    bool pendingMatchOver_ = false;
    std::array<int, 2> bowlingStrikeStreak_{0, 0};

    int matchWinner_ = -1; // 0 = Tupi, 1 = Rara, -1 = Tie
    bool resultRecorded_ = false;
    int statTupiWins_ = 0;
    int statRaraWins_ = 0;
};

} // namespace trp
