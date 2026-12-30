#include "core/SceneManager.hpp"

#include "core/AudioManager.hpp"
#include "core/Constants.hpp"
#include "core/PlayerBot.hpp"
#include "core/SaveManager.hpp"
#include "graphics/UIHelper.hpp"
#include "raylib.h"
#include <algorithm>
#include <string>

namespace trp {

void SceneManager::RegisterScene(SceneType type, std::unique_ptr<Scene> scene) {
    scenes_[type] = std::move(scene);
}

void SceneManager::SetInitialScene(SceneType type) {
    SwitchSceneImmediate(type);
    transitionState_ = TransitionState::FadeIn;
    fadeAlpha_ = 1.0f;
}

void SceneManager::RequestSceneChange(SceneType target) {
    if (transitionState_ == TransitionState::FadeOut) {
        return;
    }
    paused_ = false;
    pendingType_ = target;
    pendingRestart_ = false;
    transitionState_ = TransitionState::FadeOut;
}

void SceneManager::RequestRestartCurrent() {
    if (transitionState_ == TransitionState::FadeOut) {
        return;
    }
    paused_ = false;
    pendingType_ = currentType_;
    pendingRestart_ = true;
    transitionState_ = TransitionState::FadeOut;
}

void SceneManager::SwitchSceneImmediate(SceneType target) {
    auto it = scenes_.find(target);
    if (it == scenes_.end()) {
        return;
    }
    if (currentScene_) {
        currentScene_->OnExit(*this);
    }
    currentType_ = target;
    currentScene_ = it->second.get();
    paused_ = false;
    pauseSelection_ = 0;
    currentScene_->OnEnter(*this);
}

void SceneManager::Update(float dt, const InputManager& input) {
    if (!currentScene_) {
        return;
    }

    // Handle smooth fade transitions
    if (transitionState_ == TransitionState::FadeOut) {
        fadeAlpha_ += fadeSpeed_ * dt;
        if (fadeAlpha_ >= 1.0f) {
            fadeAlpha_ = 1.0f;
            if (pendingRestart_) {
                currentScene_->Reset();
                pendingRestart_ = false;
            } else {
                SwitchSceneImmediate(pendingType_);
            }
            transitionState_ = TransitionState::FadeIn;
        }
        return;
    }

    if (transitionState_ == TransitionState::FadeIn) {
        fadeAlpha_ -= fadeSpeed_ * dt;
        if (fadeAlpha_ <= 0.0f) {
            fadeAlpha_ = 0.0f;
            transitionState_ = TransitionState::None;
        }
    }

    bot::SmartDropInController::UpdateToast(dt);
    if (IsKeyPressed(KEY_F2)) {
        bot::SmartDropInController::CycleP2Mode();
        AudioManager::PlaySfx(SfxType::UiConfirm);
    }

    // Handle Pause toggle & Pause menu in mini-games
    if (paused_) {
        pauseAnimTime_ += dt;
        UpdatePauseMenu(input);
        return;
    }

    if (currentType_ != SceneType::MainMenu &&
        bot::SmartDropInController::TryAutoTakeover(input.GetState(PlayerId::Rara))) {
        AudioManager::PlaySfx(SfxType::LevelUp);
    }

    if (currentScene_->CanPauseNow() && input.IsAnyPausePressed()) {
        paused_ = true;
        pauseSelection_ = 0;
        pauseAnimTime_ = 0.0f;
        AudioManager::PlaySfx(SfxType::UiConfirm);
        return;
    }

    currentScene_->Update(dt, input, *this);
}

void SceneManager::RecordAduSapiWin(PlayerId winner) {
    if (winner == PlayerId::Tupi) {
        stats_.aduSapiTupiWins++;
    } else {
        stats_.aduSapiRaraWins++;
    }
    lastStarsEarned_ = 15;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordBentengWin() {
    stats_.bentengWins++;
    lastStarsEarned_ = 25;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordLabirinClear(float clearTimeSeconds) {
    stats_.labirinClears++;
    if (stats_.labirinBestTime <= 0.0f || clearTimeSeconds < stats_.labirinBestTime) {
        stats_.labirinBestTime = clearTimeSeconds;
    }
    lastStarsEarned_ = 20;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordDuelWin(PlayerId winner) {
    if (winner == PlayerId::Tupi) {
        stats_.duelTupiWins++;
    } else {
        stats_.duelRaraWins++;
    }
    lastStarsEarned_ = 15;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordBolaWin(PlayerId winner) {
    if (winner == PlayerId::Tupi) {
        stats_.bolaTupiWins++;
    } else {
        stats_.bolaRaraWins++;
    }
    lastStarsEarned_ = 15;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordZombieWin() {
    stats_.zombieWins++;
    lastStarsEarned_ = 25;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::RecordZombieEndlessBest(int flagsSurvived) {
    if (flagsSurvived > stats_.zombieEndlessBestFlag) {
        stats_.zombieEndlessBestFlag = flagsSurvived;
        lastStarsEarned_ = std::max(10, flagsSurvived * 5);
        SaveManager::AddPlaygroundStars(lastStarsEarned_);
        SaveManager::SyncStatsAndSave(stats_);
    }
}

void SceneManager::RecordSportWin(PlayerId winner) {
    if (winner == PlayerId::Tupi) {
        stats_.sportTupiWins++;
    } else {
        stats_.sportRaraWins++;
    }
    lastStarsEarned_ = 15;
    SaveManager::AddPlaygroundStars(lastStarsEarned_);
    SaveManager::SyncStatsAndSave(stats_);
}

void SceneManager::UpdatePauseMenu(const InputManager& input) {
    constexpr int optionCount = 3;

    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed()) {
        paused_ = false;
        AudioManager::PlaySfx(SfxType::UiBack);
        return;
    }

    int prev = pauseSelection_;
    if (input.IsAnyUpPressed()) {
        pauseSelection_ = (pauseSelection_ + optionCount - 1) % optionCount;
    }
    if (input.IsAnyDownPressed()) {
        pauseSelection_ = (pauseSelection_ + 1) % optionCount;
    }

    // Calibrated mouse hover & click on pause menu buttons
    const float panelW = 468.0f;
    const float panelH = 360.0f;
    const Rectangle panel{(SCREEN_WIDTH - panelW) * 0.5f, (SCREEN_HEIGHT - panelH) * 0.5f, panelW, panelH};
    bool clickedBtn = false;
    for (int i = 0; i < optionCount; ++i) {
        Rectangle btn{panel.x + 52.0f, panel.y + 108.0f + i * 66.0f, panel.width - 104.0f, 50.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) {
            pauseSelection_ = i;
        }
        if (input.IsMouseClicked(btn)) {
            pauseSelection_ = i;
            clickedBtn = true;
        }
    }

    if (pauseSelection_ != prev) {
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    if (input.IsAnyConfirmPressed() || clickedBtn) {
        AudioManager::PlaySfx(pauseSelection_ == 0 ? SfxType::UiBack : SfxType::UiConfirm);
        switch (pauseSelection_) {
            case 0: // Resume
                paused_ = false;
                break;
            case 1: // Restart
                RequestRestartCurrent();
                break;
            case 2: // Back to Gedung Olahraga (for BolaTaman) or Playground
                RequestSceneChange(currentType_ == SceneType::BolaTaman ? SceneType::GedungOlahraga : SceneType::Hub);
                break;
        }
    }
}

bool SceneManager::CurrentSceneUses3D() const {
    return currentScene_ && currentScene_->Uses3D();
}

void SceneManager::Draw3D(const InputManager& input) const {
    if (currentScene_ && currentScene_->Uses3D()) {
        currentScene_->Draw3D(input);
    }
}

void SceneManager::Draw(const InputManager& input) const {
    if (currentScene_) {
        currentScene_->Draw(input);
    }

    if (paused_) {
        DrawPauseMenu();
    }

    // Subtle notification toast (e.g. if hidden F2 dev test toggle is pressed)
    const auto& toast = bot::SmartDropInController::GetToast();
    if (toast.timer > 0.0f && !toast.text.empty()) {
        float alpha = std::clamp(toast.timer * 1.8f, 0.0f, 1.0f);
        int textW = UIHelper::MeasureTextSmooth(toast.text.c_str(), 18);
        float w = static_cast<float>(std::max(320, textW + 56));
        float h = 42.0f;
        float slideY = (1.0f - std::min(1.0f, (toast.maxTimer - toast.timer) * 6.0f)) * -24.0f;
        Rectangle box{(SCREEN_WIDTH - w) * 0.5f, 14.0f + slideY, w, h};
        DrawRectangleRounded(box, 0.42f, 10, ColorAlpha({24, 32, 48, 255}, 0.94f * alpha));
        DrawRectangleRoundedLinesEx(box, 0.42f, 10, 2.6f, ColorAlpha(toast.accent, alpha));
        UIHelper::DrawCenteredOutlinedText(toast.text.c_str(), SCREEN_WIDTH / 2, static_cast<int>(box.y + 11.0f),
                                           18, ColorAlpha(WHITE, alpha), ColorAlpha(Palette::INK, alpha), 2);
    }

    if (fadeAlpha_ > 0.001f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, std::clamp(fadeAlpha_, 0.0f, 1.0f)));
    }
}

void SceneManager::DrawPauseMenu() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.64f));

    const float panelW = 468.0f;
    const float panelH = 360.0f;
    const Rectangle panel{
        (SCREEN_WIDTH - panelW) * 0.5f,
        (SCREEN_HEIGHT - panelH) * 0.5f,
        panelW,
        panelH
    };

    UIHelper::DrawPanel(panel, Palette::UI_PANEL, ColorAlpha(Palette::UI_GOLD, 0.85f), 0.10f, 3.0f);

    UIHelper::DrawGamepadIcon({panel.x + 48.0f, panel.y + 44.0f}, 1.05f, Palette::TUPI_PRIMARY);
    UIHelper::DrawGamepadIcon({panel.x + panel.width - 48.0f, panel.y + 44.0f}, 1.05f, Palette::RARA_PRIMARY);

    UIHelper::DrawCenteredTextShadow("JEDA", static_cast<int>(panel.x + panel.width * 0.5f),
                                     static_cast<int>(panel.y + 24), 34, Palette::UI_GOLD);
    UIHelper::DrawCenteredText(GetSceneDisplayName(currentType_),
                               static_cast<int>(panel.x + panel.width * 0.5f),
                               static_cast<int>(panel.y + 64), 17, Palette::UI_MUTED);

    const char* labels[3] = {
        "Resume",
        "Restart",
        (currentType_ == SceneType::BolaTaman) ? "Kembali ke Gedung Olahraga" : "Kembali ke Playground"
    };
    const Color accents[3] = {
        Palette::UI_GREEN,
        Palette::TUPI_ACCENT,
        Palette::TUPI_PRIMARY
    };

    for (int i = 0; i < 3; ++i) {
        Rectangle btn{
            panel.x + 52.0f,
            panel.y + 108.0f + i * 66.0f,
            panel.width - 104.0f,
            50.0f
        };
        UIHelper::DrawMenuButton(btn, labels[i], i == pauseSelection_, accents[i], pauseAnimTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi   |   Start / Esc: Resume",
                               SCREEN_WIDTH / 2, static_cast<int>(panel.y + panel.height - 28),
                               13, Palette::UI_MUTED);
}

} // namespace trp
