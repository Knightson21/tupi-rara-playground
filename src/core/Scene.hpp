#pragma once

namespace trp {

class InputManager;
class SceneManager;

enum class SceneType {
    MainMenu,
    Hub,
    AduSapi,
    PertahankanBenteng,
    KaburLabirin,
    DuelTaman,
    BolaTaman,
    RumahKostum,
    KebunZombie,
    GedungOlahraga,
    GerbangPetualangan
};

inline const char* GetSceneDisplayName(SceneType type) {
    switch (type) {
        case SceneType::MainMenu:           return "Menu Utama";
        case SceneType::Hub:                return "Hub Taman Bermain";
        case SceneType::AduSapi:            return "Adu Sapi";
        case SceneType::PertahankanBenteng: return "Pertahankan Benteng";
        case SceneType::KaburLabirin:       return "Kabur dari Labirin";
        case SceneType::DuelTaman:          return "Duel Taman";
        case SceneType::BolaTaman:          return "Bola Taman";
        case SceneType::RumahKostum:        return "Rumah Tupi & Rara";
        case SceneType::KebunZombie:        return "Kebun Zombie";
        case SceneType::GedungOlahraga:     return "Gedung Olahraga";
        case SceneType::GerbangPetualangan: return "Ekspedisi Gerbang LEGO";
    }
    return "Unknown";
}

class Scene {
public:
    virtual ~Scene() = default;

    virtual void OnEnter(SceneManager& manager) { (void)manager; }
    virtual void OnExit(SceneManager& manager) { (void)manager; }
    virtual void Reset() {}

    virtual void Update(float dt, const InputManager& input, SceneManager& manager) = 0;
    virtual bool Uses3D() const { return false; }
    virtual void Draw3D(const InputManager& input) const { (void)input; }
    virtual void Draw(const InputManager& input) const = 0;

    // Hub does not use the mini-game pause menu; all mini-games do
    virtual bool SupportsPause() const { return true; }
    // Allow scenes to suppress global pause when showing custom modal overlays (e.g., upgrade cards)
    virtual bool CanPauseNow() const { return SupportsPause(); }
};

} // namespace trp
