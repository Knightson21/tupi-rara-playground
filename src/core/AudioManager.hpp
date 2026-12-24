#pragma once

namespace trp {

enum class SfxType {
    // UI & Playground Hub
    UiMove = 0,
    UiConfirm,
    UiBack,
    AttractionHover,
    AttractionEnter,
    Hop,

    // Adu Sapi
    CowMooSmall,
    CowMooMedium,
    CowMooLarge,
    CowClash,
    CowBoost,
    BarnImpact,

    // Pertahankan Benteng
    LaserPew,
    EnemyHit,
    EnemyPop,
    GemCollect,
    LevelUp,
    HammerRepair,
    ReviveChime,
    HeroHurt,

    // Kabur dari Labirin
    SwitchClick,
    SpringBounce,
    LeverFlip,
    KeyChime,
    CrateRespawn,
    LevelClear,
    HazardBuzz,

    // Duel Taman 3D (Tekken 4 Mecha Fight)
    FightHitLight,
    FightHitHeavy,
    FightBlock,
    FightThrow,
    FightWallSplat,
    FightBell,
    FightSidestep,

    // Bola Taman & Global Victory
    BallKick,
    PlayerDash,
    GoalWhistle,
    MatchVictory,

    // Ekspedisi Gerbang LEGO (Indiana Jones 3D Bricks)
    BrickBreak,
    BrickClick,
    BuildComplete,
    StudPickup,
    WhipCrack,

    Count
};

namespace AudioManager {

void Init();
void Shutdown();
void Update(float dt, bool inMenuOrHub);
void ApplySettings();
void PlaySfx(SfxType type);

} // namespace AudioManager

} // namespace trp
