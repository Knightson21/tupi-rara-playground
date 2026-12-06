#pragma once

#include "core/ParticleSystem.hpp"
#include "core/Scene.hpp"

namespace trp {

class MainMenuScene : public Scene {
public:
    MainMenuScene();

    void OnEnter(SceneManager& manager) override;
    void Reset() override;
    void Update(float dt, const InputManager& input, SceneManager& manager) override;
    void Draw(const InputManager& input) const override;

    bool SupportsPause() const override { return false; }

private:
    enum class SubPanel {
        None,
        Settings,
        HowToPlay,
        About
    };

    void UpdateMainButtons(const InputManager& input, SceneManager& manager);
    void UpdateSettingsPanel(const InputManager& input);

    void DrawParkEntranceBackground() const;
    void DrawLogo() const;
    void DrawCharacterShowcase() const;
    void DrawMainButtons() const;
    void DrawSettingsModal() const;
    void DrawHowToPlayModal(const InputManager& input) const;
    void DrawAboutModal() const;

    SubPanel activePanel_ = SubPanel::None;
    int menuSelection_ = 0;     // 0=Mulai, 1=Pengaturan, 2=Cara Bermain, 3=Tentang
    int settingsSelection_ = 0; // 0..7

    float elapsedTime_ = 0.0f;
    float ambientTimer_ = 0.0f;
    float inputGuard_ = 0.0f;
    ParticleSystem particles_;
};

} // namespace trp
