#pragma once

#include "core/Constants.hpp"
#include "raylib.h"
#include <array>
#include <vector>

namespace trp {

namespace duel {

constexpr float ARENA_LEFT = 70.0f;
constexpr float ARENA_RIGHT = 1210.0f;
constexpr float FLOOR_Y = 602.0f;

constexpr float FIGHTER_W = 40.0f;
constexpr float FIGHTER_H = 54.0f;
constexpr float MOVE_SPEED = 310.0f;
constexpr float JUMP_VEL = -590.0f;
constexpr float GRAVITY = 1480.0f;
constexpr float MAX_FALL = 820.0f;

constexpr float MAX_HP = 100.0f;
constexpr int ROUNDS_TO_WIN = 2; // Best of 3
constexpr float ROUND_TIME_LIMIT = 60.0f;
constexpr float SPECIAL_COOLDOWN = 3.5f;

struct DuelCommand {
    float moveX = 0.0f;
    bool jumpPressed = false;   // Up / W / ArrowUp
    bool blockHeld = false;     // Down / S / ArrowDown
    bool attackPressed = false; // Action 1 (F / K / A)
    bool specialPressed = false;// Action 2 (G / L / X)
};

enum class PowerupKind {
    Heal,
    Energy
};

struct ArenaPowerup {
    Vector2 pos{0.0f, 0.0f};
    PowerupKind kind = PowerupKind::Heal;
    float life = 10.0f;
};

struct SpecialProjectile {
    PlayerId owner = PlayerId::Rara;
    Vector2 pos{0.0f, 0.0f};
    float velX = 0.0f;
    float radius = 20.0f;
    float damage = 20.0f;
    float life = 1.6f;
    bool active = true;
};

struct FighterState {
    PlayerId id = PlayerId::Tupi;
    Rectangle rect{0.0f, 0.0f, FIGHTER_W, FIGHTER_H};
    Vector2 vel{0.0f, 0.0f};
    float facing = 1.0f; // +1 right, -1 left
    float hp = MAX_HP;

    bool onGround = false;
    int jumpsRemaining = 2; // Supports responsive double-jump
    bool blocking = false;

    // 3-hit melee combo
    float attackTimer = 0.0f;      // Active swing visual & hitbox window
    float attackCooldown = 0.0f;   // Cooldown before next strike
    int comboStep = 0;             // 1, 2, 3
    float comboWindow = 0.0f;      // Time left to chain next combo hit
    bool currentSwingHit = false;  // Prevent multi-hit per swing

    // Special move (Tupi: Blazing Fox Dash, Rara: Star Ribbon Wave)
    float specialCooldown = 0.0f;
    float dashTimer = 0.0f;
    bool dashHit = false;

    // Combat feedback
    float hitstunTimer = 0.0f;
    float hitFlashTimer = 0.0f;
    float walkPhase = 0.0f;
    bool isMoving = false;
    int hitsLanded = 0;
};

enum class DuelEventType {
    HitLanded,
    HitBlocked,
    SpecialUsed,
    PowerupCollected,
    RoundEnded,
    MatchEnded
};

struct DuelEvent {
    DuelEventType type;
    Vector2 pos{0.0f, 0.0f};
    PlayerId actor = PlayerId::Tupi;
    int value = 0; // damage or combo step
};

class DuelSimulation {
public:
    DuelSimulation();

    void ResetMatch();
    void StartRound();
    void Update(float dt, const DuelCommand& p1Cmd, const DuelCommand& p2Cmd);

    const FighterState& GetFighter(PlayerId id) const;
    FighterState& GetFighterMutable(PlayerId id);
    const std::vector<Rectangle>& GetPlatforms() const { return platforms_; }
    const std::vector<SpecialProjectile>& GetProjectiles() const { return projectiles_; }
    const std::vector<ArenaPowerup>& GetPowerups() const { return powerups_; }

    int GetRoundNumber() const { return roundNumber_; }
    int GetRoundsWon(PlayerId id) const { return roundsWon_[static_cast<int>(id)]; }
    float GetRoundTimer() const { return roundTimer_; }
    float GetRoundBannerTimer() const { return roundBannerTimer_; }
    bool IsRoundOver() const { return roundOver_; }
    bool IsMatchOver() const { return matchOver_; }
    PlayerId GetRoundWinner() const { return roundWinner_; }
    PlayerId GetMatchWinner() const { return matchWinner_; }
    const std::vector<DuelEvent>& GetFrameEvents() const { return frameEvents_; }

private:
    void UpdateFighter(int idx, float dt, const DuelCommand& cmd);
    void ResolveMeleeAttacks();
    void UpdateProjectiles(float dt);
    void UpdatePowerups(float dt);
    void ApplyHit(int attackerIdx, int victimIdx, float baseDamage, float knockX, float knockY, int comboTag);
    void FinishRound(PlayerId winner);

    std::array<FighterState, PLAYER_COUNT> fighters_{};
    std::array<int, PLAYER_COUNT> roundsWon_{0, 0};
    std::vector<Rectangle> platforms_;
    std::vector<SpecialProjectile> projectiles_;
    std::vector<ArenaPowerup> powerups_;

    int roundNumber_ = 1;
    float roundTimer_ = ROUND_TIME_LIMIT;
    float roundBannerTimer_ = 0.0f;
    float roundTransitionTimer_ = 0.0f;
    float powerupSpawnTimer_ = 7.5f;

    bool roundOver_ = false;
    bool matchOver_ = false;
    PlayerId roundWinner_ = PlayerId::Tupi;
    PlayerId matchWinner_ = PlayerId::Tupi;

    std::vector<DuelEvent> frameEvents_;
};

} // namespace duel

} // namespace trp
