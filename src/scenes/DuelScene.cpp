#include "scenes/DuelScene.hpp"

#include "core/AudioManager.hpp"
#include "core/InputManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace trp {

using namespace duel;

namespace {
    Vector3 Add3(Vector3 a, Vector3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    Vector3 Scale3(Vector3 v, float s) { return {v.x * s, v.y * s, v.z * s}; }

    Color AltColor(Color c, bool alt) {
        if (!alt) return c;
        // Crisp 2P rival palette tint for mirror matches
        return Color{
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.b) * 7 / 10 + 48, 0, 255)),
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.g) * 8 / 10 + 28, 0, 255)),
            static_cast<unsigned char>(std::clamp(static_cast<int>(c.r) * 9 / 10 + 30, 0, 255)),
            c.a
        };
    }

    // Smooth limb pose helper (local robot space: fwd = forward, rgt = right, up = Y)
    Vector3 LocalToWorld(Vector3 origin, Vector3 fwd, Vector3 rgt, float f, float r, float u) {
        return {
            origin.x + fwd.x * f + rgt.x * r,
            origin.y + u,
            origin.z + fwd.z * f + rgt.z * r
        };
    }

    constexpr const char* TOON_VS_330 = R"(
#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 fragNormal;
void main() {
    fragNormal = normalize(mat3(matModel) * vertexNormal);
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)";

    constexpr const char* TOON_FS_330 = R"(
#version 330
in vec3 fragNormal;
uniform vec4 colDiffuse;
out vec4 finalColor;
void main() {
    vec3 n = normalize(fragNormal);
    vec3 lightDir = normalize(vec3(0.45, 0.82, 0.55));
    float ndl = dot(n, lightDir);
    // Smooth painterly cartoon shading with soft sunlit highlight + warm shadow fill
    float lit = 0.56 + 0.44 * smoothstep(-0.25, 0.85, ndl);
    float spec = pow(max(dot(n, normalize(lightDir + vec3(0.0, 0.25, 0.95))), 0.0), 18.0) * 0.22;
    vec3 shadeTint = mix(vec3(0.84, 0.86, 0.96), vec3(1.04, 1.02, 0.98), clamp(ndl * 0.5 + 0.5, 0.0, 1.0));
    vec3 rgb = colDiffuse.rgb * lit * shadeTint + vec3(spec);
    finalColor = vec4(clamp(rgb, 0.0, 1.0), colDiffuse.a);
}
)";
}

DuelScene::DuelScene() {
    Init3DResources();
    Reset();
}

DuelScene::~DuelScene() {
    Unload3DResources();
}

void DuelScene::Init3DResources() {
    if (resourcesReady_) return;
    toonShader_ = LoadShaderFromMemory(TOON_VS_330, TOON_FS_330);
    sphereModel_ = LoadModelFromMesh(GenMeshSphere(1.0f, 18, 18));
    cylModel_ = LoadModelFromMesh(GenMeshCylinder(1.0f, 1.0f, 16));
    defaultShader_ = sphereModel_.materials[0].shader;
    if (toonShader_.id > 0) {
        sphereModel_.materials[0].shader = toonShader_;
        cylModel_.materials[0].shader = toonShader_;
    }
    resourcesReady_ = true;
}

void DuelScene::Unload3DResources() {
    if (!resourcesReady_) return;
    if (IsWindowReady()) {
        // Restore default shader before UnloadModel so shared toonShader_ is unloaded exactly once
        sphereModel_.materials[0].shader = defaultShader_;
        cylModel_.materials[0].shader = defaultShader_;
        UnloadModel(sphereModel_);
        UnloadModel(cylModel_);
        if (toonShader_.id > 0) {
            UnloadShader(toonShader_);
        }
    }
    resourcesReady_ = false;
}

void DuelScene::DrawLitSphere(Vector3 pos, float radius, Color col) const {
    if (!resourcesReady_) {
        DrawSphere(pos, radius, col);
        return;
    }
    DrawModelEx(sphereModel_, pos, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, radius, radius}, col);
}

void DuelScene::DrawLitCylinder(Vector3 basePos, float radius, float height, Color col) const {
    if (!resourcesReady_) {
        DrawCylinder(basePos, radius, radius, height, 16, col);
        return;
    }
    DrawModelEx(cylModel_, basePos, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, height, radius}, col);
}

void DuelScene::DrawLitLimb(Vector3 a, Vector3 b, float radius, Color col) const {
    if (!resourcesReady_) {
        DrawCylinderEx(a, b, radius, radius, 12, col);
        return;
    }
    Vector3 d{b.x - a.x, b.y - a.y, b.z - a.z};
    float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len < 0.001f) return;

    Vector3 dir{d.x / len, d.y / len, d.z / len};
    // GenMeshCylinder extends from y=0 to y=1 along +Y; compute rotation axis from +Y to dir
    Vector3 axis{dir.z, 0.0f, -dir.x}; // cross((0,1,0), dir) = (dir.z, 0, -dir.x)
    float axisLen = std::sqrt(axis.x * axis.x + axis.z * axis.z);
    float angleDeg = std::acos(std::clamp(dir.y, -1.0f, 1.0f)) * RAD2DEG;
    if (axisLen < 0.0005f) {
        axis = {1.0f, 0.0f, 0.0f};
        angleDeg = (dir.y >= 0.0f) ? 0.0f : 180.0f;
    } else {
        axis.x /= axisLen;
        axis.z /= axisLen;
    }
    DrawModelEx(cylModel_, a, axis, angleDeg, {radius, len, radius}, col);
}

void DuelScene::OnEnter(SceneManager& manager) {
    (void)manager;
    phase_ = DuelPhase::CharacterSelect;
    selectReady_ = {false, false};
    selectLockDelay_ = 0.0f;
    inputGuard_ = 0.30f;
    sparks3d_.clear();
    callouts_.clear();
    particles_.Clear();
}

void DuelScene::Reset() {
    if (phase_ == DuelPhase::Fighting) {
        StartFightWithSelectedMechas();
    } else {
        selectIndex_ = {0, 1};
        selectReady_ = {false, false};
        selectLockDelay_ = 0.0f;
        inputGuard_ = 0.30f;
    }
}

void DuelScene::StartFightWithSelectedMechas() {
    phase_ = DuelPhase::Fighting;
    sim_.SetArena(selectedArena_);
    sim_.SetMechaSelection(static_cast<MechaId>(selectIndex_[0]),
                           static_cast<MechaId>(selectIndex_[1]));
    particles_.Clear();
    sparks3d_.clear();
    callouts_.clear();
    shakeTimer_ = 0.0f;
    shakeIntensity_ = 0.0f;
    confettiTimer_ = 0.0f;
    inputGuard_ = 0.35f;
    resultRecorded_ = false;
    endSelection_ = 0;
    camPos_ = {0.0f, 3.0f, 8.2f};
    camTarget_ = {0.0f, 1.25f, 0.0f};
}

void DuelScene::QuickStartFight(duel::ArenaTheme arena, bool demoRage) {
    selectedArena_ = arena;
    StartFightWithSelectedMechas();
    if (demoRage) {
        auto& f0 = sim_.GetFighterMutable(PlayerId::Tupi);
        f0.hp = f0.maxHp * 0.24f;
        f0.trailHp = f0.maxHp * 0.42f;
        f0.trailHoldTimer = 1.2f;
    }
}

void DuelScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    shakeTimer_ = std::max(0.0f, shakeTimer_ - dt);
    particles_.Update(dt);

    // Update 3D hit sparks
    for (auto it = sparks3d_.begin(); it != sparks3d_.end();) {
        it->life -= dt;
        it->pos.x += it->vel.x * dt;
        it->pos.y += it->vel.y * dt;
        it->pos.z += it->vel.z * dt;
        it->vel.y -= 9.8f * dt;
        if (it->life <= 0.0f) {
            it = sparks3d_.erase(it);
        } else {
            ++it;
        }
    }

    // Update 2D callout banners
    for (auto it = callouts_.begin(); it != callouts_.end();) {
        it->life -= dt;
        if (it->life <= 0.0f) {
            it = callouts_.erase(it);
        } else {
            ++it;
        }
    }

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    if (phase_ == DuelPhase::CharacterSelect) {
        UpdateCharacterSelect(dt, input, manager);
        return;
    }

    if (sim_.IsMatchOver()) {
        if (!resultRecorded_) {
            manager.RecordDuelWin(sim_.GetMatchWinner());
            resultRecorded_ = true;
            inputGuard_ = 0.40f;
        }
        confettiTimer_ -= dt;
        if (confettiTimer_ <= 0.0f) {
            Color cols[4] = {Palette::UI_GOLD, Palette::TUPI_PRIMARY, Palette::RARA_PRIMARY, Palette::UI_GREEN};
            Vector2 pos{static_cast<float>(GetRandomValue(220, SCREEN_WIDTH - 220)), 110.0f};
            particles_.EmitBurst(pos, cols[GetRandomValue(0, 3)], 7, 50.0f, 175.0f, 4.0f, 7.5f, 1.1f, ParticleShape::Square);
            confettiTimer_ = 0.22f;
        }
        UpdateEndMenu(input, manager);
        return;
    }

    auto makeCmd = [&](PlayerId pid) {
        const auto& s = input.GetState(pid);
        DuelCommand cmd;
        cmd.moveX = s.move.x;
        cmd.sidestepUp = s.upPressed;
        cmd.crouchHeld = (s.move.y > 0.48f);
        // Detect simultaneous P + K (Throw!)
        bool bothPressed = (s.action1Pressed && s.action2Down) || (s.action2Pressed && s.action1Down);
        if (bothPressed) {
            cmd.throwPressed = true;
        } else {
            cmd.punchPressed = s.action1Pressed;
            cmd.kickPressed = s.action2Pressed;
        }
        return cmd;
    };

    sim_.Update(dt, makeCmd(PlayerId::Tupi), makeCmd(PlayerId::Rara));
    ProcessEvents();

    // Smooth Tekken 4 dynamic 3D side-orbiting camera!
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    Vector3 mid{
        (f0.pos.x + f1.pos.x) * 0.5f,
        1.18f + (f0.pos.y + f1.pos.y) * 0.35f,
        (f0.pos.z + f1.pos.z) * 0.5f
    };
    float sep = std::sqrt((f1.pos.x - f0.pos.x) * (f1.pos.x - f0.pos.x) +
                          (f1.pos.z - f0.pos.z) * (f1.pos.z - f0.pos.z));
    float camDist = std::clamp(5.6f + sep * 0.72f, 6.2f, 9.6f);
    float camYaw = sim_.GetArenaCameraYaw();
    // Side vector perpendicular to lineDir (so P0 stays on left, P1 on right!)
    Vector3 sideDir{-std::sin(camYaw), 0.0f, std::cos(camYaw)};

    Vector3 desiredPos{
        mid.x + sideDir.x * camDist,
        2.55f + sep * 0.12f,
        mid.z + sideDir.z * camDist
    };

    float smooth = std::min(1.0f, dt * 8.5f);
    camPos_.x += (desiredPos.x - camPos_.x) * smooth;
    camPos_.y += (desiredPos.y - camPos_.y) * smooth;
    camPos_.z += (desiredPos.z - camPos_.z) * smooth;
    camTarget_.x += (mid.x - camTarget_.x) * smooth;
    camTarget_.y += (mid.y - camTarget_.y) * smooth;
    camTarget_.z += (mid.z - camTarget_.z) * smooth;
}

void DuelScene::UpdateCharacterSelect(float dt, const InputManager& input, SceneManager& manager) {
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }

    if (selectReady_[0] && selectReady_[1]) {
        selectLockDelay_ += dt;
        if (selectLockDelay_ >= 0.65f) {
            StartFightWithSelectedMechas();
        }
        return;
    }

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& s = input.GetState(static_cast<PlayerId>(i));
        if (!selectReady_[i]) {
            if (s.leftPressed || s.upPressed) {
                selectIndex_[i] = (selectIndex_[i] + MECHA_COUNT - 1) % MECHA_COUNT;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.rightPressed || s.downPressed) {
                selectIndex_[i] = (selectIndex_[i] + 1) % MECHA_COUNT;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
            if (s.action1Pressed) {
                selectReady_[i] = true;
                AudioManager::PlaySfx(SfxType::UiConfirm);
            }
        } else if (s.action2Pressed) {
            selectReady_[i] = false;
            selectLockDelay_ = 0.0f;
            AudioManager::PlaySfx(SfxType::UiBack);
        }
    }

    // Mouse click support on center 4-robot roster strip, P1/P2 ready bars, and VS quick-start
    float slotW = 80.0f;
    float gap = 10.0f;
    float stripW = MECHA_COUNT * slotW + (MECHA_COUNT - 1) * gap;
    float stripX = (SCREEN_WIDTH - stripW) * 0.5f;
    float stripY = 514.0f;
    for (int m = 0; m < MECHA_COUNT; ++m) {
        Rectangle slot{stripX + m * (slotW + gap), stripY, slotW, 88.0f};
        if (input.IsMouseClicked(slot)) {
            int targetP = !selectReady_[0] ? 0 : (!selectReady_[1] ? 1 : -1);
            if (targetP >= 0) {
                selectIndex_[targetP] = m;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
    }
    const Rectangle cardRects[2] = {
        {36.0f, 434.0f, 412.0f, 226.0f},
        {SCREEN_WIDTH - 448.0f, 434.0f, 412.0f, 226.0f}
    };
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        Rectangle readyBar{cardRects[i].x + 16.0f, cardRects[i].y + cardRects[i].height - 44.0f, cardRects[i].width - 32.0f, 34.0f};
        if (input.IsMouseClicked(readyBar)) {
            selectReady_[i] = !selectReady_[i];
            if (!selectReady_[i]) selectLockDelay_ = 0.0f;
            AudioManager::PlaySfx(selectReady_[i] ? SfxType::UiConfirm : SfxType::UiBack);
        }
    }
    // 3-Arena selector buttons cleanly centered above the 4-robot roster strip
    if (IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_E)) {
        selectedArena_ = static_cast<ArenaTheme>((static_cast<int>(selectedArena_) + 1) % ARENA_COUNT);
        AudioManager::PlaySfx(SfxType::UiMove);
    } else if (IsKeyPressed(KEY_Q)) {
        selectedArena_ = static_cast<ArenaTheme>((static_cast<int>(selectedArena_) + ARENA_COUNT - 1) % ARENA_COUNT);
        AudioManager::PlaySfx(SfxType::UiMove);
    }
    for (int a = 0; a < ARENA_COUNT; ++a) {
        Rectangle aBtn{462.0f + a * 120.0f, 456.0f, 114.0f, 38.0f};
        if (input.IsMouseClicked(aBtn)) {
            selectedArena_ = static_cast<ArenaTheme>(a);
            AudioManager::PlaySfx(SfxType::UiMove);
        }
    }

    Rectangle vsHit{SCREEN_WIDTH * 0.5f - 54.0f, 206.0f, 108.0f, 108.0f};
    if (IsKeyPressed(KEY_ENTER) || input.IsMouseClicked(vsHit)) {
        selectReady_[0] = true;
        selectReady_[1] = true;
        AudioManager::PlaySfx(SfxType::FightBell);
    }
}

void DuelScene::ProcessEvents() {
    auto spawnSparks = [&](Vector3 origin, Color col, int count, float speed) {
        for (int i = 0; i < count; ++i) {
            float a = static_cast<float>(GetRandomValue(0, 359)) * DEG2RAD;
            float el = static_cast<float>(GetRandomValue(-20, 75)) * DEG2RAD;
            float spd = speed * (0.55f + static_cast<float>(GetRandomValue(0, 100)) / 120.0f);
            Spark3D sp;
            sp.pos = origin;
            sp.vel = {std::cos(a) * std::cos(el) * spd, std::sin(el) * spd + 1.4f, std::sin(a) * std::cos(el) * spd};
            sp.color = col;
            sp.radius = 0.09f + static_cast<float>(GetRandomValue(0, 10)) * 0.008f;
            sp.maxLife = 0.34f;
            sp.life = sp.maxLife;
            sparks3d_.push_back(sp);
        }
    };

    for (const auto& ev : sim_.GetFrameEvents()) {
        int side = (ev.actor == PlayerId::Tupi) ? -1 : 1;
        switch (ev.type) {
            case DuelEventType::HitLanded:
                spawnSparks(ev.pos, Palette::UI_GOLD, 10, 4.8f);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.10f;
                shakeIntensity_ = 0.14f;
                break;

            case DuelEventType::CounterHit:
                spawnSparks(ev.pos, {255, 86, 62, 255}, 18, 6.2f);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.22f;
                shakeIntensity_ = 0.28f;
                callouts_.push_back({"COUNTER HIT!", {255, 96, 64, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::LauncherHit:
                spawnSparks(ev.pos, {76, 224, 255, 255}, 18, 6.5f);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.20f;
                shakeIntensity_ = 0.26f;
                callouts_.push_back({"LAUNCHER!", {96, 230, 255, 255}, side, 0.95f, 0.95f});
                break;

            case DuelEventType::LowHit:
                spawnSparks(ev.pos, Palette::UI_AMBER, 12, 4.5f);
                AudioManager::PlaySfx(SfxType::FightHitLight);
                shakeTimer_ = 0.12f;
                shakeIntensity_ = 0.16f;
                callouts_.push_back({"LOW!", Palette::UI_AMBER, side, 0.75f, 0.75f});
                break;

            case DuelEventType::ThrowLanded:
                spawnSparks(ev.pos, Palette::RARA_PRIMARY, 20, 6.0f);
                AudioManager::PlaySfx(SfxType::FightThrow);
                shakeTimer_ = 0.24f;
                shakeIntensity_ = 0.30f;
                callouts_.push_back({ev.label, Palette::UI_GOLD, side, 1.05f, 1.05f});
                break;

            case DuelEventType::RageArtUsed:
                spawnSparks(ev.pos, Palette::UI_RED, 22, 7.6f);
                spawnSparks(ev.pos, Palette::UI_GOLD, 16, 6.4f);
                AudioManager::PlaySfx(SfxType::FightBell);
                AudioManager::PlaySfx(SfxType::FightHitHeavy);
                shakeTimer_ = 0.34f;
                shakeIntensity_ = 0.38f;
                callouts_.push_back({ev.label, Palette::UI_RED, 0, 1.35f, 1.35f});
                break;

            case DuelEventType::HitBlocked:
                spawnSparks(ev.pos, {112, 212, 255, 255}, 8, 3.6f);
                AudioManager::PlaySfx(SfxType::FightBlock);
                break;

            case DuelEventType::WallSplat:
                spawnSparks(ev.pos, {255, 130, 48, 255}, 22, 6.8f);
                AudioManager::PlaySfx(SfxType::FightWallSplat);
                shakeTimer_ = 0.28f;
                shakeIntensity_ = 0.34f;
                callouts_.push_back({"WALL SPLAT!", {255, 168, 56, 255}, side, 1.15f, 1.15f});
                break;

            case DuelEventType::SidestepEvade:
                spawnSparks(ev.pos, Palette::UI_GREEN, 8, 3.4f);
                AudioManager::PlaySfx(SfxType::FightSidestep);
                callouts_.push_back({"3D SIDESTEP!", Palette::UI_GREEN, side, 0.75f, 0.75f});
                break;

            case DuelEventType::RoundEnded:
                spawnSparks(ev.pos, Palette::UI_GOLD, 26, 7.2f);
                AudioManager::PlaySfx(SfxType::FightBell);
                shakeTimer_ = 0.32f;
                shakeIntensity_ = 0.36f;
                break;

            case DuelEventType::MatchEnded:
                AudioManager::PlaySfx(SfxType::MatchVictory);
                break;
        }
    }
}

void DuelScene::UpdateEndMenu(const InputManager& input, SceneManager& manager) {
    constexpr int count = 3;
    int prev = endSelection_;
    if (input.IsAnyUpPressed() || input.IsAnyLeftPressed()) {
        endSelection_ = (endSelection_ + count - 1) % count;
    }
    if (input.IsAnyDownPressed() || input.IsAnyRightPressed()) {
        endSelection_ = (endSelection_ + 1) % count;
    }

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    bool clicked = false;
    for (int i = 0; i < count; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 64.0f, modal.width - 230.0f, 50.0f};
        if (input.IsMouseMoved() && input.IsMouseHovered(btn)) endSelection_ = i;
        if (input.IsMouseClicked(btn)) {
            endSelection_ = i;
            clicked = true;
        }
    }
    if (endSelection_ != prev) AudioManager::PlaySfx(SfxType::UiMove);

    if (input.IsAnyConfirmPressed() || clicked) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        if (endSelection_ == 0) {
            StartFightWithSelectedMechas();
        } else if (endSelection_ == 1) {
            phase_ = DuelPhase::CharacterSelect;
            selectReady_ = {false, false};
            selectLockDelay_ = 0.0f;
            inputGuard_ = 0.30f;
        } else {
            manager.RequestSceneChange(SceneType::Hub);
        }
    } else if (input.IsAnyCancelPressed()) {
        AudioManager::PlaySfx(SfxType::UiBack);
        manager.RequestSceneChange(SceneType::Hub);
    }
}

// ============================================================================
// 3D RENDERING PASS (Full Hardware 4x MSAA, Smooth Articulated 3D Robots!)
// ============================================================================

void DuelScene::Draw3D(const InputManager& input) const {
    (void)input;
    int w = GetScreenWidth();
    int h = GetScreenHeight();
    if (phase_ == DuelPhase::CharacterSelect) {
        DrawRectangleGradientV(0, 0, w, h, {38, 62, 108, 255}, {20, 30, 52, 255});
        Draw3DSelectStage();
    } else {
        ArenaTheme arena = sim_.GetArena();
        if (arena == ArenaTheme::AtapKastil) {
            DrawRectangleGradientV(0, 0, w, h, {24, 28, 66, 255}, {92, 64, 128, 255});
            // Glowing full twilight moon on horizon
            DrawCircle(static_cast<int>(w * 0.78f), static_cast<int>(h * 0.24f), static_cast<float>(h) * 0.085f,
                       ColorAlpha({255, 246, 206, 255}, 0.25f));
            DrawCircle(static_cast<int>(w * 0.78f), static_cast<int>(h * 0.24f), static_cast<float>(h) * 0.055f,
                       {255, 248, 214, 255});
        } else if (arena == ArenaTheme::PantaiSunset) {
            DrawRectangleGradientV(0, 0, w, h, {128, 52, 118, 255}, {255, 152, 66, 255});
            // Giant glowing tropical sunset sun!
            DrawCircle(w / 2, static_cast<int>(h * 0.36f), static_cast<float>(h) * 0.145f,
                       ColorAlpha({255, 214, 88, 255}, 0.35f));
            DrawCircle(w / 2, static_cast<int>(h * 0.36f), static_cast<float>(h) * 0.095f,
                       {255, 224, 104, 255});
        } else {
            DrawRectangleGradientV(0, 0, w, h, {86, 178, 252, 255}, {255, 220, 168, 255});
        }
        Draw3DFightStage();
    }
}

void DuelScene::Draw3DSelectStage() const {
    Camera3D cam{};
    cam.position = {0.0f, 2.38f, 9.35f};
    cam.target = {0.0f, 1.18f, 0.0f};
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 38.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    BeginMode3D(cam);

    DrawLitCylinder({0.0f, 0.30f, 0.0f}, 11.0f, 0.16f, {36, 52, 82, 255});

    auto drawPedestal = [&](Vector3 c, Color accent, bool locked) {
        DrawLitCylinder({c.x, c.y - 0.22f, c.z}, 1.38f, 0.22f, {58, 76, 112, 255});
        DrawLitCylinder({c.x, c.y, c.z}, 1.18f, 0.08f, locked ? Palette::UI_GOLD : accent);
    };
    drawPedestal({-2.55f, 0.68f, 0.4f}, Palette::TUPI_PRIMARY, selectReady_[0]);
    drawPedestal({+2.55f, 0.68f, 0.4f}, Palette::RARA_PRIMARY, selectReady_[1]);

    bool mirror = (selectIndex_[0] == selectIndex_[1]);
    DrawMechaPreview3D(static_cast<MechaId>(selectIndex_[0]), {-2.55f, 0.76f, 0.4f},
                       0.32f + std::sin(visualTime_ * 1.1f) * 0.42f, visualTime_, false, selectReady_[0]);
    DrawMechaPreview3D(static_cast<MechaId>(selectIndex_[1]), {+2.55f, 0.76f, 0.4f},
                       PI - 0.32f - std::sin(visualTime_ * 1.1f) * 0.42f, visualTime_ + 0.7f, mirror, selectReady_[1]);

    EndMode3D();
}

void DuelScene::Draw3DFightStage() const {
    Camera3D cam{};
    cam.position = camPos_;
    cam.target = camTarget_;
    cam.up = {0.0f, 1.0f, 0.0f};
    cam.fovy = 40.0f;
    cam.projection = CAMERA_PERSPECTIVE;

    if (shakeTimer_ > 0.0f) {
        float s = shakeIntensity_ * (shakeTimer_ / 0.28f);
        cam.position.x += std::sin(visualTime_ * 78.0f) * s;
        cam.position.y += std::cos(visualTime_ * 92.0f) * s;
    }

    BeginMode3D(cam);

    Draw3DArenaEnvironment();

    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    bool mirror = (f0.mecha == f1.mecha);

    DrawMechaRobot3D(f0, false);
    DrawMechaRobot3D(f1, mirror);

    for (const auto& sp : sparks3d_) {
        float alpha = std::clamp(sp.life / sp.maxLife, 0.0f, 1.0f);
        DrawSphere(sp.pos, sp.radius * alpha, ColorAlpha(sp.color, alpha));
    }

    EndMode3D();
}

void DuelScene::Draw3DArenaEnvironment() const {
    ArenaTheme arena = sim_.GetArena();

    // Theme palettes
    Color outerGround = {96, 184, 72, 255};
    Color rimCol      = Palette::WOOD_DARK;
    Color floorOuter  = {226, 192, 140, 255};
    Color floorInner  = {242, 214, 166, 255};
    Color centerRing  = {218, 168, 96, 255};
    Color centerCore  = {246, 224, 180, 255};
    Color pillarCol   = Palette::WOOD_MID;
    Color orbCol      = Palette::UI_GOLD;
    Color railCol     = Palette::WOOD_LIGHT;

    if (arena == ArenaTheme::AtapKastil) {
        outerGround = {44, 52, 78, 255};
        rimCol      = {74, 82, 102, 255};
        floorOuter  = {122, 134, 158, 255};
        floorInner  = {148, 160, 184, 255};
        centerRing  = {84, 118, 196, 255};
        centerCore  = {174, 188, 212, 255};
        pillarCol   = {96, 106, 128, 255};
        orbCol      = {92, 218, 255, 255};
        railCol     = {134, 144, 166, 255};
    } else if (arena == ArenaTheme::PantaiSunset) {
        outerGround = {46, 162, 206, 255}; // Sparkling turquoise sunset ocean!
        rimCol      = {146, 86, 42, 255};
        floorOuter  = {222, 164, 96, 255}; // Warm boardwalk wood
        floorInner  = {248, 208, 138, 255}; // Golden beach sand deck
        centerRing  = {242, 114, 68, 255};
        centerCore  = {255, 224, 154, 255};
        pillarCol   = {168, 114, 56, 255};
        orbCol      = {255, 138, 44, 255}; // Tiki torch flame!
        railCol     = {208, 156, 86, 255};
    }

    // Outer ground / ocean / castle vista
    DrawLitCylinder({0.0f, -0.35f, 0.0f}, 24.0f, 0.30f, outerGround);
    if (arena == ArenaTheme::PantaiSunset) {
        // Sandy island beach apron around the circular boardwalk pier
        DrawCylinder({0.0f, -0.22f, 0.0f}, 8.8f, 9.2f, 0.14f, 36, {244, 210, 146, 255});
    }

    // Main circular 3D Tekken-style battle arena floor
    DrawLitCylinder({0.0f, -0.18f, 0.0f}, ARENA_RADIUS + 0.38f, 0.20f, rimCol);
    DrawCylinder({0.0f, -0.02f, 0.0f}, ARENA_RADIUS, ARENA_RADIUS, 0.04f, 36, floorOuter);
    DrawCylinder({0.0f, 0.022f, 0.0f}, ARENA_RADIUS - 0.35f, ARENA_RADIUS - 0.35f, 0.01f, 36, floorInner);
    DrawCylinder({0.0f, 0.032f, 0.0f}, 1.35f, 1.35f, 0.01f, 28, centerRing);
    DrawCylinder({0.0f, 0.038f, 0.0f}, 0.92f, 0.92f, 0.01f, 28, centerCore);

    Vector3 camDir{camPos_.x - camTarget_.x, 0.0f, camPos_.z - camTarget_.z};
    float camLen = std::sqrt(camDir.x * camDir.x + camDir.z * camDir.z);
    if (camLen > 0.001f) {
        camDir.x /= camLen;
        camDir.z /= camLen;
    }

    // 8 Physical 3D Arena Walls & Theme Pillars (Wall-Splat boundary!)
    constexpr int sides = 8;
    for (int i = 0; i < sides; ++i) {
        float a0 = (static_cast<float>(i) / sides) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / sides) * 2.0f * PI;
        Vector3 p0{std::cos(a0) * ARENA_RADIUS, 0.0f, std::sin(a0) * ARENA_RADIUS};
        Vector3 p1{std::cos(a1) * ARENA_RADIUS, 0.0f, std::sin(a1) * ARENA_RADIUS};
        Vector3 midWall{(p0.x + p1.x) * 0.5f, 0.0f, (p0.z + p1.z) * 0.5f};

        float p0Dot = (p0.x * camDir.x + p0.z * camDir.z) / ARENA_RADIUS;
        float segDot = (midWall.x * camDir.x + midWall.z * camDir.z) / ARENA_RADIUS;

        if (p0Dot < 0.52f) {
            DrawLitCylinder({p0.x, 0.0f, p0.z}, arena == ArenaTheme::AtapKastil ? 0.30f : 0.22f,
                            arena == ArenaTheme::AtapKastil ? 2.05f : 1.85f, pillarCol);
            float flicker = (arena == ArenaTheme::PantaiSunset) ? (0.26f + 0.04f * std::sin(visualTime_ * 14.0f + i)) : 0.26f;
            DrawLitSphere({p0.x, arena == ArenaTheme::AtapKastil ? 2.18f : 1.92f, p0.z}, flicker, orbCol);
        } else {
            DrawLitCylinder({p0.x, 0.0f, p0.z}, 0.20f, 0.26f, pillarCol);
        }

        if (segDot < 0.42f) {
            DrawLitLimb({p0.x, 0.45f, p0.z}, {p1.x, 0.45f, p1.z}, 0.08f, railCol);
            DrawLitLimb({p0.x, 1.05f, p0.z}, {p1.x, 1.05f, p1.z}, 0.08f, railCol);
            Color bannerRail = (arena == ArenaTheme::AtapKastil)
                ? ((i % 2 == 0) ? Palette::UI_GOLD : Color{216, 52, 74, 255})
                : ((i % 2 == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY);
            DrawLitLimb({p0.x, 1.48f, p0.z}, {p1.x, 1.48f, p1.z}, 0.06f, bannerRail);
        }
    }

    // Surrounding Theme Scenery (Park Trees / Castle Towers / Tropical Palm Trees!)
    for (int i = 0; i < 10; ++i) {
        float ang = (static_cast<float>(i) / 10.0f) * 2.0f * PI + 0.25f;
        float dist = 9.4f + (i % 2) * 1.6f;
        Vector3 base{std::cos(ang) * dist, -0.05f, std::sin(ang) * dist};
        float treeDot = (base.x * camDir.x + base.z * camDir.z) / dist;
        if (treeDot > 0.55f) continue;

        if (arena == ArenaTheme::AtapKastil) {
            // Distant medieval stone castle spires with glowing royal roofs!
            DrawLitCylinder(base, 0.85f, 3.6f + (i % 3) * 0.7f, {78, 86, 112, 255});
            DrawLitSphere({base.x, 3.7f + (i % 3) * 0.7f, base.z}, 0.98f,
                          (i % 2 == 0) ? Color{64, 124, 212, 255} : Color{186, 54, 88, 255});
        } else if (arena == ArenaTheme::PantaiSunset) {
            // Leaning tropical cartoon palm trees!
            Vector3 top{base.x * 0.94f, 3.2f, base.z * 0.94f};
            DrawLitLimb(base, top, 0.24f, {168, 112, 62, 255});
            for (int fr = 0; fr < 4; ++fr) {
                float fa = fr * PI * 0.5f + ang;
                DrawLitSphere({top.x + std::cos(fa) * 0.95f, top.y - 0.12f, top.z + std::sin(fa) * 0.95f},
                              0.68f, {58, 168, 72, 255});
            }
            DrawLitSphere({top.x, top.y + 0.25f, top.z}, 0.52f, {82, 188, 78, 255});
        } else {
            DrawLitCylinder(base, 0.40f, 2.3f, Palette::WOOD_MID);
            DrawLitSphere({base.x, 2.75f, base.z}, 1.45f, {74, 166, 68, 255});
            DrawLitSphere({base.x + 0.65f, 2.35f, base.z + 0.4f}, 1.05f, {88, 184, 76, 255});
            DrawLitSphere({base.x - 0.65f, 2.40f, base.z - 0.35f}, 1.00f, {64, 152, 64, 255});
        }
    }
}

void DuelScene::DrawMechaPreview3D(MechaId mecha, Vector3 pos, float yaw, float time, bool altPalette, bool locked) const {
    FighterState preview{};
    preview.mecha = mecha;
    preview.pos = pos;
    preview.facingYaw = yaw;
    preview.animTime = time;
    preview.state = locked ? FighterActionState::Victory : FighterActionState::Idle;
    DrawMechaRobot3D(preview, altPalette);
}

void DuelScene::DrawMechaRobot3D(const FighterState& f, bool altPalette) const {
    const auto& prof = DuelSimulation::GetProfile(f.mecha);
    Color primary   = AltColor(prof.armorPrimary, altPalette);
    Color secondary = prof.armorSecondary;
    Color energy    = AltColor(prof.energyColor, altPalette);
    Color jointCol  = {58, 66, 82, 255};
    Color darkTrim  = {42, 34, 48, 255};

    if (f.hitFlashTimer > 0.04f) {
        primary = WHITE;
        secondary = WHITE;
    }

    // Pulsing 3D Fiery Crimson-Gold Rage Aura when HP <= 30%!
    if (f.IsInRage()) {
        float pulse = 0.88f + 0.18f * std::sin(visualTime_ * 14.0f);
        DrawCylinder({f.pos.x, 0.05f, f.pos.z}, 0.92f * pulse, 0.92f * pulse, 0.03f, 24,
                     ColorAlpha(Palette::UI_RED, 0.55f));
        DrawCylinder({f.pos.x, 0.07f, f.pos.z}, 0.72f * pulse, 0.72f * pulse, 0.04f, 24,
                     ColorAlpha(Palette::UI_GOLD, 0.65f));
    }

    // Contact ground shadow directly under robot
    float shadowScale = std::clamp(1.0f - f.pos.y * 0.18f, 0.45f, 1.0f);
    DrawCylinder({f.pos.x, 0.042f, f.pos.z}, 0.66f * shadowScale, 0.66f * shadowScale, 0.008f, 20,
                 ColorAlpha(BLACK, 0.36f * shadowScale));

    Vector3 fwd{std::cos(f.facingYaw), 0.0f, std::sin(f.facingYaw)};
    Vector3 rgt{-fwd.z, 0.0f, fwd.x};

    float bodyW = (f.mecha == MechaId::MechaSapi || f.mecha == MechaId::MechaKastil) ? 1.14f : 0.98f;
    float heightScale = (f.mecha == MechaId::MechaRara) ? 0.96f : (f.mecha == MechaId::MechaSapi ? 1.08f : 1.02f);

    float breath = std::sin(f.animTime * 4.2f) * 0.035f;
    float walkCycle = std::sin(f.animTime * 11.0f);

    float hipY = 0.86f * heightScale + breath;
    float torsoLean = 0.0f;
    float torsoTwist = 0.0f;

    Vector3 lHandOff{0.46f, -0.34f, 1.24f};
    Vector3 rHandOff{0.34f,  0.38f, 1.18f};
    Vector3 lFootOff{0.18f, -0.26f, 0.08f};
    Vector3 rFootOff{-0.20f, 0.26f, 0.08f};

    if (f.state == FighterActionState::WalkForward || f.state == FighterActionState::WalkBack) {
        float dir = (f.state == FighterActionState::WalkForward) ? 1.0f : -1.0f;
        hipY += std::fabs(walkCycle) * 0.05f;
        lFootOff.x = walkCycle * 0.34f * dir;
        rFootOff.x = -walkCycle * 0.34f * dir;
        lFootOff.z = 0.08f + std::max(0.0f, walkCycle * dir) * 0.14f;
        rFootOff.z = 0.08f + std::max(0.0f, -walkCycle * dir) * 0.14f;
        torsoLean = 0.12f * dir;
    } else if (f.state == FighterActionState::Crouch) {
        hipY = 0.56f * heightScale;
        lHandOff = {0.42f, -0.28f, 0.88f};
        rHandOff = {0.38f,  0.28f, 0.88f};
        lFootOff = {0.26f, -0.32f, 0.08f};
        rFootOff = {-0.24f, 0.32f, 0.08f};
    } else if (f.state == FighterActionState::Sidestep) {
        torsoLean = 0.18f;
        hipY -= 0.08f;
    } else if (f.state == FighterActionState::BlockStun) {
        torsoLean = -0.18f;
        lHandOff = {0.48f, -0.18f, 1.32f};
        rHandOff = {0.48f,  0.18f, 1.32f};
    } else if (f.state == FighterActionState::HitStun || f.state == FighterActionState::WallSplat) {
        torsoLean = -0.34f;
        lHandOff = {-0.15f, -0.52f, 1.38f};
        rHandOff = {-0.15f,  0.52f, 1.38f};
    } else if (f.state == FighterActionState::Airborne) {
        float spin = std::sin(f.animTime * 10.0f);
        torsoLean = -0.45f;
        lHandOff = {-0.20f, -0.55f, 1.45f + spin * 0.15f};
        rHandOff = {-0.20f,  0.55f, 1.45f - spin * 0.15f};
        lFootOff = {0.35f, -0.26f, 0.35f};
        rFootOff = {0.20f,  0.26f, 0.25f};
    } else if (f.state == FighterActionState::Knockdown) {
        hipY = 0.26f;
        torsoLean = -0.85f;
        lHandOff = {-0.75f, -0.42f, 0.22f};
        rHandOff = {-0.75f,  0.42f, 0.22f};
        lFootOff = {0.65f, -0.24f, 0.12f};
        rFootOff = {0.65f,  0.24f, 0.12f};
    } else if (f.state == FighterActionState::Victory) {
        float pump = std::fabs(std::sin(f.animTime * 6.5f)) * 0.22f;
        hipY += pump * 0.5f;
        lHandOff = {0.20f, -0.48f, 1.82f + pump};
        rHandOff = {0.20f,  0.48f, 1.82f + pump};
    } else if (f.state == FighterActionState::Attacking) {
        const auto& mv = f.currentMove;
        float ext = 0.0f;
        if (f.moveTimer < mv.startup) {
            ext = -0.35f * (f.moveTimer / std::max(0.01f, mv.startup));
        } else if (f.moveTimer <= mv.startup + mv.active) {
            ext = 1.0f;
        } else {
            float recT = (f.moveTimer - mv.startup - mv.active) / std::max(0.01f, mv.recovery);
            ext = std::max(0.0f, 1.0f - recT);
        }

        switch (mv.anim) {
            case MoveAnimStyle::LeftJab:
                lHandOff = {0.42f + ext * 0.92f, -0.12f, 1.32f};
                torsoTwist = ext * 0.25f;
                break;
            case MoveAnimStyle::RightStraight:
                rHandOff = {0.38f + ext * 1.08f, 0.10f, 1.30f};
                torsoLean = ext * 0.25f;
                torsoTwist = -ext * 0.35f;
                break;
            case MoveAnimStyle::UppercutLaunch:
                rHandOff = {0.45f + ext * 0.65f, 0.14f, 1.00f + ext * 0.95f};
                torsoLean = ext * 0.18f;
                break;
            case MoveAnimStyle::SpinBackfist:
                rHandOff = {0.35f + ext * 0.98f, -0.18f + ext * 0.45f, 1.32f};
                torsoTwist = ext * 0.55f;
                break;
            case MoveAnimStyle::FrontKick:
                rFootOff = {0.20f + ext * 1.15f, 0.12f, 0.15f + ext * 0.92f};
                torsoLean = -ext * 0.22f;
                break;
            case MoveAnimStyle::HighKick:
                rFootOff = {0.15f + ext * 1.08f, 0.18f, 0.20f + ext * 1.38f};
                torsoLean = -ext * 0.32f;
                break;
            case MoveAnimStyle::LowSweepKick:
                hipY = 0.54f * heightScale;
                rFootOff = {0.25f + ext * 1.22f, 0.15f, 0.14f};
                lHandOff = {-0.10f, -0.45f, 0.72f};
                break;
            case MoveAnimStyle::ShoulderRam:
                torsoLean = ext * 0.48f;
                lHandOff = {0.65f + ext * 0.35f, -0.20f, 1.18f};
                rHandOff = {0.10f, 0.42f, 1.05f};
                break;
            case MoveAnimStyle::OverheadSlam:
                lHandOff = {0.45f + ext * 0.75f, -0.16f, 1.85f - ext * 0.85f};
                rHandOff = {0.45f + ext * 0.75f,  0.16f, 1.85f - ext * 0.85f};
                torsoLean = ext * 0.32f;
                break;
            case MoveAnimStyle::ShieldBash:
                lHandOff = {0.50f + ext * 0.95f, -0.18f, 1.26f};
                rHandOff = {0.50f + ext * 0.95f,  0.18f, 1.26f};
                torsoLean = ext * 0.28f;
                break;
            case MoveAnimStyle::ThrowSlam:
                lHandOff = {0.55f + ext * 0.65f, -0.25f, 1.35f + ext * 0.35f};
                rHandOff = {0.55f + ext * 0.65f,  0.25f, 1.35f + ext * 0.35f};
                break;
            default: break;
        }
    }

    Vector3 origin = f.pos;
    Vector3 pelvis = LocalToWorld(origin, fwd, rgt, 0.0f, 0.0f, hipY);
    Vector3 chest  = LocalToWorld(origin, fwd, rgt, torsoLean * 0.55f, 0.0f, hipY + 0.44f * heightScale);
    Vector3 head   = LocalToWorld(origin, fwd, rgt, torsoLean * 0.78f, 0.0f, hipY + 0.86f * heightScale);

    // 1. Articulated Toon-Lit 3D Legs & Armored Boots
    Vector3 lHip = LocalToWorld(pelvis, fwd, rgt, 0.0f, -0.20f * bodyW, -0.05f);
    Vector3 rHip = LocalToWorld(pelvis, fwd, rgt, 0.0f,  0.20f * bodyW, -0.05f);
    Vector3 lFoot = LocalToWorld(origin, fwd, rgt, lFootOff.x, lFootOff.y, lFootOff.z);
    Vector3 rFoot = LocalToWorld(origin, fwd, rgt, rFootOff.x, rFootOff.y, rFootOff.z);
    Vector3 lKnee = Add3(Scale3(Add3(lHip, lFoot), 0.5f), Scale3(fwd, 0.14f));
    Vector3 rKnee = Add3(Scale3(Add3(rHip, rFoot), 0.5f), Scale3(fwd, 0.14f));

    DrawLitLimb(lHip, lKnee, 0.11f * bodyW, secondary);
    DrawLitLimb(lKnee, lFoot, 0.12f * bodyW, primary);
    DrawLitSphere(lKnee, 0.11f, jointCol);
    DrawLitSphere(lFoot, 0.15f * bodyW, darkTrim);

    DrawLitLimb(rHip, rKnee, 0.11f * bodyW, secondary);
    DrawLitLimb(rKnee, rFoot, 0.12f * bodyW, primary);
    DrawLitSphere(rKnee, 0.11f, jointCol);
    DrawLitSphere(rFoot, 0.15f * bodyW, darkTrim);

    // 2. Sculpted Toon-Lit 3D Mecha Pelvis & Torso Armor + Glowing Reactor Core!
    DrawLitSphere(pelvis, 0.25f * bodyW, jointCol);
    DrawLitLimb(pelvis, chest, 0.30f * bodyW, primary);
    DrawLitSphere(chest, 0.35f * bodyW, primary);
    // Chest armor bezel + bright protruding glowing reactor core
    DrawLitSphere(LocalToWorld(chest, fwd, rgt, 0.29f * bodyW, 0.0f, 0.02f), 0.15f * bodyW, darkTrim);
    DrawSphere(LocalToWorld(chest, fwd, rgt, 0.38f * bodyW, 0.0f, 0.02f), 0.105f * bodyW, energy);

    // 3. Articulated Toon-Lit 3D Arms, Shoulder Pauldrons & Oversized Fighting Gauntlets!
    Vector3 lSh = LocalToWorld(chest, fwd, rgt, -torsoTwist * 0.2f, -0.40f * bodyW, 0.06f);
    Vector3 rSh = LocalToWorld(chest, fwd, rgt,  torsoTwist * 0.2f,  0.40f * bodyW, 0.06f);
    Vector3 lHand = LocalToWorld(origin, fwd, rgt, lHandOff.x, lHandOff.y, lHandOff.z * heightScale);
    Vector3 rHand = LocalToWorld(origin, fwd, rgt, rHandOff.x, rHandOff.y, rHandOff.z * heightScale);
    Vector3 lElb = Add3(Scale3(Add3(lSh, lHand), 0.5f), Scale3(rgt, -0.14f));
    Vector3 rElb = Add3(Scale3(Add3(rSh, rHand), 0.5f), Scale3(rgt,  0.14f));

    DrawLitSphere(lSh, 0.19f * bodyW, primary);
    DrawLitSphere(rSh, 0.19f * bodyW, primary);
    DrawLitLimb(lSh, lElb, 0.095f * bodyW, jointCol);
    DrawLitLimb(lElb, lHand, 0.115f * bodyW, secondary);
    DrawLitLimb(rSh, rElb, 0.095f * bodyW, jointCol);
    DrawLitLimb(rElb, rHand, 0.115f * bodyW, secondary);

    float fistR = (f.mecha == MechaId::MechaSapi || f.mecha == MechaId::MechaKastil) ? 0.22f : 0.17f;
    DrawLitSphere(lHand, fistR, (f.mecha == MechaId::MechaKastil) ? secondary : primary);
    DrawLitSphere(rHand, fistR, (f.mecha == MechaId::MechaKastil) ? secondary : primary);

    if (f.mecha == MechaId::MechaKastil) {
        DrawLitSphere(LocalToWorld(lHand, fwd, rgt, 0.08f, -0.10f, 0.0f), 0.22f, primary);
        DrawLitSphere(LocalToWorld(rHand, fwd, rgt, 0.08f,  0.10f, 0.0f), 0.22f, primary);
    }

    if (f.state == FighterActionState::Attacking &&
        f.moveTimer >= f.currentMove.startup &&
        f.moveTimer <= f.currentMove.startup + f.currentMove.active + 0.05f) {
        Vector3 auraPos = (f.currentMove.anim == MoveAnimStyle::FrontKick ||
                           f.currentMove.anim == MoveAnimStyle::HighKick ||
                           f.currentMove.anim == MoveAnimStyle::LowSweepKick)
                              ? rFoot
                              : ((f.currentMove.anim == MoveAnimStyle::LeftJab) ? lHand : rHand);
        DrawSphere(auraPos, 0.30f, ColorAlpha(energy, 0.58f));
    }

    // 4. Expressive Tupi-Rara Styled Toon-Lit 3D Mecha Head + Glowing Visor + Unique Features!
    DrawLitSphere(head, 0.30f, primary);
    DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.20f, 0.0f, -0.07f), 0.17f, secondary);
    DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.22f, -0.11f, 0.05f), 0.075f, darkTrim);
    DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.22f,  0.11f, 0.05f), 0.075f, darkTrim);
    DrawSphere(LocalToWorld(head, fwd, rgt, 0.27f, -0.11f, 0.06f), 0.048f, energy);
    DrawSphere(LocalToWorld(head, fwd, rgt, 0.27f,  0.11f, 0.06f), 0.048f, energy);

    if (f.mecha == MechaId::MechaTupi) {
        DrawCylinderEx(LocalToWorld(head, fwd, rgt, 0.0f, -0.16f, 0.20f),
                       LocalToWorld(head, fwd, rgt, 0.04f, -0.26f, 0.54f), 0.11f, 0.02f, 10, primary);
        DrawCylinderEx(LocalToWorld(head, fwd, rgt, 0.0f,  0.16f, 0.20f),
                       LocalToWorld(head, fwd, rgt, 0.04f,  0.26f, 0.54f), 0.11f, 0.02f, 10, primary);
        float wag = std::sin(f.animTime * 6.0f) * 0.18f;
        Vector3 tBase = LocalToWorld(pelvis, fwd, rgt, -0.25f, 0.0f, 0.05f);
        Vector3 tMid  = LocalToWorld(pelvis, fwd, rgt, -0.62f, wag, 0.28f);
        Vector3 tTip  = LocalToWorld(pelvis, fwd, rgt, -0.82f, wag * 1.4f, 0.55f);
        DrawLitLimb(tBase, tMid, 0.15f, primary);
        DrawLitSphere(tTip, 0.18f, secondary);
    } else if (f.mecha == MechaId::MechaRara) {
        float eBob = std::sin(f.animTime * 5.0f) * 0.05f;
        DrawLitLimb(LocalToWorld(head, fwd, rgt, -0.02f, -0.14f, 0.22f),
                    LocalToWorld(head, fwd, rgt, -0.06f, -0.18f, 0.72f + eBob), 0.085f, primary);
        DrawLitLimb(LocalToWorld(head, fwd, rgt, -0.02f,  0.14f, 0.22f),
                    LocalToWorld(head, fwd, rgt, -0.06f,  0.18f, 0.72f - eBob), 0.085f, primary);
        DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.06f, 0.14f, 0.28f), 0.09f, energy);
        DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.06f, 0.26f, 0.28f), 0.09f, energy);
        DrawLitSphere(LocalToWorld(pelvis, fwd, rgt, -0.32f, 0.0f, 0.04f), 0.16f, secondary);
    } else if (f.mecha == MechaId::MechaSapi) {
        DrawCylinderEx(LocalToWorld(head, fwd, rgt, 0.0f, -0.22f, 0.16f),
                       LocalToWorld(head, fwd, rgt, 0.12f, -0.44f, 0.46f), 0.09f, 0.02f, 10, Palette::UI_GOLD);
        DrawCylinderEx(LocalToWorld(head, fwd, rgt, 0.0f,  0.22f, 0.16f),
                       LocalToWorld(head, fwd, rgt, 0.12f,  0.44f, 0.46f), 0.09f, 0.02f, 10, Palette::UI_GOLD);
        DrawLitSphere(LocalToWorld(head, fwd, rgt, 0.24f, 0.0f, -0.09f), 0.18f, {255, 174, 194, 255});
        DrawLitSphere(LocalToWorld(chest, fwd, rgt, -0.12f, -0.24f, 0.08f), 0.18f, secondary);
    } else if (f.mecha == MechaId::MechaKastil) {
        DrawLitCylinder({head.x, head.y + 0.24f, head.z}, 0.28f, 0.14f, Palette::UI_GOLD);
        DrawLitLimb(LocalToWorld(head, fwd, rgt, 0.0f, 0.0f, 0.34f),
                    LocalToWorld(head, fwd, rgt, -0.26f, 0.0f, 0.62f), 0.07f, Palette::UI_RED);
    }

    if (f.state == FighterActionState::BlockStun) {
        DrawSphere(LocalToWorld(chest, fwd, rgt, 0.52f, 0.0f, 0.05f), 0.56f, ColorAlpha({104, 214, 255, 255}, 0.42f));
    }
}

// ============================================================================
// 2D FIGHTING HUD, CHARACTER SELECT & VICTORY OVERLAY
// ============================================================================

void DuelScene::Draw(const InputManager& input) const {
    if (phase_ == DuelPhase::CharacterSelect) {
        DrawCharacterSelectUI(input);
        return;
    }

    particles_.Draw();

    // Floating side callouts (COUNTER!, LAUNCHER!, WALL SPLAT!, LOW!, 3D SIDESTEP!)
    for (const auto& c : callouts_) {
        float alpha = std::clamp(c.life / c.maxLife, 0.0f, 1.0f);
        float rise = (1.0f - alpha) * 28.0f;
        int x = (c.side < 0) ? 260 : (c.side > 0 ? SCREEN_WIDTH - 260 : SCREEN_WIDTH / 2);
        UIHelper::DrawCenteredOutlinedText(c.text.c_str(), x, static_cast<int>(196.0f - rise),
                                           28, ColorAlpha(c.color, alpha), ColorAlpha(Palette::INK, alpha), 3);
    }

    // Classic Tekken-style Round Start / K.O. / PERFECT! Center Callouts!
    if (sim_.IsRoundOver() && !sim_.IsMatchOver()) {
        const char* bigTxt = sim_.WasPerfectRound() ? "PERFECT!!" : "K.O.!!";
        const char* subTxt = (sim_.GetRoundWinner() == PlayerId::Tupi) ? "RONDE UNTUK TUPI!" : "RONDE UNTUK RARA!";
        Color winCol = (sim_.GetRoundWinner() == PlayerId::Tupi) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 290.0f}, 86.0f, 134.0f, 12, visualTime_ * 28.0f,
                                     ColorAlpha(Palette::UI_GOLD, 0.36f), ColorAlpha(winCol, 0.36f));
        UIHelper::DrawCenteredOutlinedText(bigTxt, SCREEN_WIDTH / 2, 244, 62, Palette::UI_GOLD, Palette::INK, 4);
        UIHelper::DrawCenteredOutlinedText(subTxt, SCREEN_WIDTH / 2, 316, 26, WHITE, Palette::INK, 2);
    } else if (sim_.GetRoundBannerTimer() > 0.01f && !sim_.IsMatchOver()) {
        float t = sim_.GetRoundBannerTimer();
        char rBuf[32];
        std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
        const char* msg = (t > 0.55f) ? rBuf : "FIGHT!!";
        UIHelper::DrawCenteredOutlinedText(msg, SCREEN_WIDTH / 2, 256, (t > 0.55f) ? 54 : 66,
                                           (t > 0.55f) ? WHITE : Palette::UI_GOLD, Palette::INK, 4);
    }

    DrawFightingHUD(input);

    if (sim_.IsMatchOver()) {
        DrawMatchOverOverlay();
    }
}

void DuelScene::DrawCharacterSelectUI(const InputManager& input) const {
    // Top Wooden Banner
    Rectangle header{270.0f, 10.0f, 740.0f, 72.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("DUEL TAMAN 3D - PILIH ROBOT", SCREEN_WIDTH / 2, 18, 30, Palette::UI_GOLD, {62, 30, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Tupi & Rara mengendalikan robot tarung 3D! Pilih robot & tekan Aksi 1 (F / K / A) untuk Siap.",
                                       SCREEN_WIDTH / 2, 54, 13, {255, 240, 206, 255}, Palette::INK, 1);

    // Center "VS" Starburst Emblem between the two live 3D rotating robots!
    UIHelper::DrawComicStarburst({SCREEN_WIDTH * 0.5f, 260.0f}, 34.0f, 54.0f, 10, visualTime_ * 30.0f,
                                 Palette::UI_GOLD, Palette::INK);
    UIHelper::DrawCenteredOutlinedText("VS", SCREEN_WIDTH / 2, 240, 38, WHITE, Palette::INK, 3);

    // P1 & P2 Selected Robot Info Cards (below their live 3D pedestals)
    auto drawInfoCard = [&](int idx, Rectangle r) {
        const bool isTupi = (idx == 0);
        const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
        const auto& prof = DuelSimulation::GetProfile(static_cast<MechaId>(selectIndex_[idx]));
        bool ready = selectReady_[idx];

        UIHelper::DrawPanel(r, ColorAlpha(Palette::UI_PANEL, 0.92f), ready ? Palette::UI_GREEN : accent, 0.14f, 3.0f);

        // Pilot Portrait + Name
        CharacterRenderer::DrawPortrait(static_cast<PlayerId>(idx), {r.x + 34.0f, r.y + 30.0f}, 18.0f);
        std::string title = std::string(isTupi ? "P1 TUPI - " : "P2 RARA - ") + prof.name;
        UIHelper::DrawOutlinedText(title.c_str(), static_cast<int>(r.x + 62.0f), static_cast<int>(r.y + 12.0f),
                                   20, accent, Palette::INK, 1);
        UIHelper::DrawTextSmooth(prof.style, static_cast<int>(r.x + 62.0f), static_cast<int>(r.y + 38.0f), 13, Palette::UI_TEXT);

        // Stat bars (Power / Speed / Defense)
        auto drawStatRow = [&](const char* lbl, int val, float y, Color col) {
            UIHelper::DrawTextSmooth(lbl, static_cast<int>(r.x + 18.0f), static_cast<int>(y), 13, Palette::UI_MUTED);
            for (int b = 0; b < 5; ++b) {
                Rectangle seg{r.x + 96.0f + b * 36.0f, y + 1.0f, 30.0f, 12.0f};
                DrawRectangleRounded(seg, 0.4f, 4, (b < val) ? col : Color{42, 52, 72, 255});
                DrawRectangleRoundedLinesEx(seg, 0.4f, 4, 1.4f, Palette::INK);
            }
        };
        drawStatRow("POWER",   prof.statPower,   r.y + 66.0f, {252, 112, 74, 255});
        drawStatRow("SPEED",   prof.statSpeed,   r.y + 88.0f, {74, 206, 252, 255});
        drawStatRow("DEFENSE", prof.statDefense, r.y + 110.0f, {92, 224, 126, 255});

        // Signature move callout
        Rectangle sigBox{r.x + 16.0f, r.y + 136.0f, r.width - 32.0f, 34.0f};
        DrawRectangleRounded(sigBox, 0.35f, 6, ColorAlpha(prof.energyColor, 0.22f));
        DrawRectangleRoundedLinesEx(sigBox, 0.35f, 6, 1.6f, prof.energyColor);
        UIHelper::DrawCenteredOutlinedText(prof.signatureMove, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(sigBox.y + 9.0f), 14, WHITE, Palette::INK, 1);

        // Ready badge
        Rectangle readyBar{r.x + 16.0f, r.y + r.height - 40.0f, r.width - 32.0f, 28.0f};
        if (ready) {
            UIHelper::DrawGlossyRect(readyBar, {88, 224, 112, 255}, {46, 162, 68, 255}, WHITE, 0.5f, 1.8f);
            UIHelper::DrawCenteredOutlinedText("SIAP BERTARUNG! (Aksi 2: Batal)", static_cast<int>(r.x + r.width * 0.5f),
                                               static_cast<int>(readyBar.y + 6.0f), 14, WHITE, Palette::INK, 1);
        } else {
            const auto& st = input.GetState(static_cast<PlayerId>(idx));
            const char* hint = st.gamepadConnected
                ? "Kiri/Kanan: Ganti Robot  |  Tombol A: PILIH"
                : (isTupi ? "A/D: Ganti Robot  |  F: PILIH" : "Panah: Ganti Robot  |  K: PILIH");
            UIHelper::DrawCenteredText(hint, static_cast<int>(r.x + r.width * 0.5f),
                                       static_cast<int>(readyBar.y + 6.0f), 13, Palette::UI_GOLD);
        }
    };

    drawInfoCard(0, {36.0f, 434.0f, 412.0f, 226.0f});
    drawInfoCard(1, {SCREEN_WIDTH - 448.0f, 434.0f, 412.0f, 226.0f});

    // 3-Arena Picker Strip cleanly centered above the 4-Robot Roster Strip!
    UIHelper::DrawCenteredText("PILIH ARENA 3D (Tab / Klik):", SCREEN_WIDTH / 2, 437, 12, Palette::UI_GOLD);
    const char* arenaShort[ARENA_COUNT] = {"DOJO TAMAN", "ATAP KASTIL", "PANTAI SUNSET"};
    const Color arenaCols[ARENA_COUNT] = {{88, 188, 82, 255}, {116, 134, 212, 255}, {252, 146, 64, 255}};
    for (int a = 0; a < ARENA_COUNT; ++a) {
        Rectangle aBtn{462.0f + a * 120.0f, 456.0f, 114.0f, 38.0f};
        bool sel = (static_cast<int>(selectedArena_) == a);
        bool hov = input.IsMouseHovered(aBtn);
        Color bg = sel ? ColorBrightness(arenaCols[a], -0.15f) : (hov ? Color{54, 68, 96, 240} : Color{32, 42, 62, 235});
        UIHelper::DrawPanel(aBtn, bg, sel ? Palette::UI_GOLD : ColorAlpha(arenaCols[a], 0.55f), 0.30f, sel ? 2.8f : 1.5f);
        UIHelper::DrawCenteredOutlinedText(arenaShort[a], static_cast<int>(aBtn.x + aBtn.width * 0.5f),
                                           static_cast<int>(aBtn.y + 12.0f), 11, WHITE, Palette::INK, 1);
    }

    // Center 4-Robot Roster Strip
    float slotW = 80.0f;
    float gap = 10.0f;
    float stripW = MECHA_COUNT * slotW + (MECHA_COUNT - 1) * gap;
    float stripX = (SCREEN_WIDTH - stripW) * 0.5f;
    float stripY = 514.0f;
    for (int m = 0; m < MECHA_COUNT; ++m) {
        const auto& prof = DuelSimulation::GetProfile(static_cast<MechaId>(m));
        Rectangle slot{stripX + m * (slotW + gap), stripY, slotW, 88.0f};
        bool p1On = (selectIndex_[0] == m);
        bool p2On = (selectIndex_[1] == m);
        Color rim = (p1On && p2On) ? Palette::UI_GOLD : (p1On ? Palette::TUPI_PRIMARY : (p2On ? Palette::RARA_PRIMARY : Palette::UI_BORDER));
        UIHelper::DrawPanel(slot, ColorAlpha(prof.armorPrimary, 0.35f), rim, 0.22f, (p1On || p2On) ? 3.2f : 1.6f);
        DrawCircleV({slot.x + slot.width * 0.5f, slot.y + 34.0f}, 20.0f, Palette::INK);
        DrawCircleV({slot.x + slot.width * 0.5f, slot.y + 34.0f}, 17.0f, prof.armorPrimary);
        DrawCircleV({slot.x + slot.width * 0.5f, slot.y + 34.0f}, 8.0f, prof.energyColor);
        UIHelper::DrawCenteredOutlinedText(prof.codename, static_cast<int>(slot.x + slot.width * 0.5f),
                                           static_cast<int>(slot.y + 62.0f), 11, WHITE, Palette::INK, 1);
        if (p1On) {
            DrawCircleV({slot.x + 14.0f, slot.y + 12.0f}, 9.0f, Palette::TUPI_PRIMARY);
            UIHelper::DrawCenteredText("1", static_cast<int>(slot.x + 14.0f), static_cast<int>(slot.y + 7.0f), 11, WHITE);
        }
        if (p2On) {
            DrawCircleV({slot.x + slot.width - 14.0f, slot.y + 12.0f}, 9.0f, Palette::RARA_PRIMARY);
            UIHelper::DrawCenteredText("2", static_cast<int>(slot.x + slot.width - 14.0f), static_cast<int>(slot.y + 7.0f), 11, WHITE);
        }
    }

    // Bottom footer bar
    DrawRectangle(0, SCREEN_HEIGHT - 40, SCREEN_WIDTH, 40, ColorAlpha(Palette::UI_PANEL, 0.94f));
    UIHelper::DrawCenteredText("Pilih Robot (Tupi: A/D+F | Rara: Panah+K)  |  Tab/Klik: Ganti Arena 3D  |  Enter: Mulai  |  Esc: Kembali",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 27, 13, Palette::UI_TEXT);
}

void DuelScene::DrawTekkenHealthBar(Rectangle rect, float hpFrac, float trailFrac,
                                    bool drainRightToLeft, bool lowRage, Color accent) const {
    float hp = std::clamp(hpFrac, 0.0f, 1.0f);
    float tr = std::clamp(trailFrac, hp, 1.0f);

    // Outer fighting-game dark beveled frame + metallic rim
    DrawRectangleRounded({rect.x - 4.0f, rect.y - 4.0f, rect.width + 8.0f, rect.height + 8.0f}, 0.28f, 10, Palette::INK);
    DrawRectangleRounded({rect.x - 2.0f, rect.y - 2.0f, rect.width + 4.0f, rect.height + 4.0f}, 0.28f, 10,
                         lowRage ? Palette::UI_RED : Color{216, 224, 238, 255});
    DrawRectangleRounded(rect, 0.24f, 10, {28, 24, 34, 255});

    // Helper to compute inner bar rect draining toward center (authentic Tekken 4 look!)
    auto subRect = [&](float frac) {
        float w = (rect.width - 6.0f) * frac;
        float x = drainRightToLeft ? (rect.x + rect.width - 3.0f - w) : (rect.x + 3.0f);
        return Rectangle{x, rect.y + 3.0f, std::max(0.0f, w), rect.height - 6.0f};
    };

    // 1. Smooth trailing crimson-red damage bar
    if (tr > 0.004f) {
        Rectangle trR = subRect(tr);
        DrawRectangleRounded(trR, 0.22f, 8, {226, 46, 56, 255});
    }

    // 2. Active health fill (vibrant emerald -> amber -> flashing rage crimson!)
    if (hp > 0.004f) {
        Rectangle hpR = subRect(hp);
        Color topCol = {98, 234, 92, 255};
        Color botCol = {42, 176, 62, 255};
        if (hp < 0.25f) {
            float flash = 0.5f + 0.5f * std::sin(visualTime_ * 14.0f);
            topCol = ColorLerp({255, 86, 66, 255}, Palette::UI_GOLD, flash * 0.45f);
            botCol = {196, 36, 42, 255};
        } else if (hp < 0.50f) {
            topCol = {255, 214, 62, 255};
            botCol = {232, 138, 28, 255};
        }
        DrawRectangleRounded(hpR, 0.22f, 8, botCol);
        DrawRectangleRounded({hpR.x, hpR.y, hpR.width, hpR.height * 0.52f}, 0.22f, 8, topCol);
        // Gloss highlight line
        if (hpR.width > 12.0f) {
            DrawRectangleRounded({hpR.x + 4.0f, hpR.y + 2.0f, hpR.width - 8.0f, 5.0f}, 0.6f, 6, ColorAlpha(WHITE, 0.42f));
        }
    }

    // Subtle 25% / 50% / 75% fighting-game tick marks
    for (int t = 1; t <= 3; ++t) {
        float tx = rect.x + rect.width * (static_cast<float>(t) * 0.25f);
        DrawLineEx({tx, rect.y + 3.0f}, {tx, rect.y + rect.height - 3.0f}, 1.5f, ColorAlpha(Palette::INK, 0.35f));
    }

    // Subtle team accent underline
    DrawLineEx({rect.x + 6.0f, rect.y + rect.height + 5.0f}, {rect.x + rect.width - 6.0f, rect.y + rect.height + 5.0f},
               3.0f, accent);
}

void DuelScene::DrawFightingHUD(const InputManager& input) const {
    const auto& f0 = sim_.GetFighter(PlayerId::Tupi);
    const auto& f1 = sim_.GetFighter(PlayerId::Rara);
    const auto& p0 = DuelSimulation::GetProfile(f0.mecha);
    const auto& p1 = DuelSimulation::GetProfile(f1.mecha);

    // Subtle dark gradient header vignette (keeps 3D stage airy & cinematic like Tekken 4!)
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 118, ColorAlpha({14, 18, 28, 255}, 0.78f), ColorAlpha(BLACK, 0.0f));

    // Classic Fighting-Game Center 99s Timer Medallion
    Rectangle timerBox{SCREEN_WIDTH * 0.5f - 52.0f, 12.0f, 104.0f, 76.0f};
    UIHelper::DrawWoodBanner(timerBox, 0.30f);
    char rBuf[20], tBuf[16];
    std::snprintf(rBuf, sizeof(rBuf), "ROUND %d", sim_.GetRoundNumber());
    std::snprintf(tBuf, sizeof(tBuf), "%02d", static_cast<int>(std::ceil(sim_.GetRoundTimer())));
    UIHelper::DrawCenteredOutlinedText(rBuf, SCREEN_WIDTH / 2, 18, 13, Palette::UI_GOLD, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(tBuf, SCREEN_WIDTH / 2, 36, 36, WHITE, Palette::INK, 2);

    // P1 Symmetrical Fighting Health Bar (drains left -> right toward center timer!)
    CharacterRenderer::DrawPortrait(PlayerId::Tupi, {48.0f, 48.0f}, 26.0f);
    std::string p1Title = std::string("TUPI - ") + p0.name;
    UIHelper::DrawOutlinedText(p1Title.c_str(), 88, 12, 18, Palette::TUPI_PRIMARY, Palette::INK, 2);
    DrawTekkenHealthBar({88.0f, 38.0f, 484.0f, 28.0f}, f0.hp / f0.maxHp, f0.trailHp / f0.maxHp,
                        true, f0.IsInRage(), Palette::TUPI_PRIMARY);
    // P1 Round Win Orbs
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Tupi);
        Vector2 c{554.0f - r * 30.0f, 80.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.0f, won ? Palette::UI_GOLD : Color{52, 60, 76, 255});
    }
    if (f0.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{88.0f, 74.0f, 216.0f, 24.0f};
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 42, 240}, {244, 152, 32, 245}, pulse * 0.45f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("RAGE ART SIAP! (F+G)", static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 5.0f), 12, WHITE, Palette::INK, 1);
    }

    // P2 Symmetrical Fighting Health Bar (drains right -> left toward center timer!)
    CharacterRenderer::DrawPortrait(PlayerId::Rara, {SCREEN_WIDTH - 48.0f, 48.0f}, 26.0f);
    std::string p2Title = std::string(p1.name) + " - RARA";
    int p2W = UIHelper::MeasureTextSmooth(p2Title.c_str(), 18);
    UIHelper::DrawOutlinedText(p2Title.c_str(), SCREEN_WIDTH - 88 - p2W, 12, 18, Palette::RARA_PRIMARY, Palette::INK, 2);
    DrawTekkenHealthBar({SCREEN_WIDTH - 572.0f, 38.0f, 484.0f, 28.0f}, f1.hp / f1.maxHp, f1.trailHp / f1.maxHp,
                        false, f1.IsInRage(), Palette::RARA_PRIMARY);
    // P2 Round Win Orbs
    for (int r = 0; r < ROUNDS_TO_WIN; ++r) {
        bool won = r < sim_.GetRoundsWon(PlayerId::Rara);
        Vector2 c{SCREEN_WIDTH - 554.0f + r * 30.0f, 80.0f};
        DrawCircleV(c, 10.5f, Palette::INK);
        DrawCircleV(c, 8.0f, won ? Palette::UI_GOLD : Color{52, 60, 76, 255});
    }
    if (f1.IsInRage()) {
        float pulse = 0.55f + 0.45f * std::sin(visualTime_ * 12.0f);
        Rectangle rPill{SCREEN_WIDTH - 304.0f, 74.0f, 216.0f, 24.0f};
        DrawRectangleRounded(rPill, 0.45f, 6, ColorLerp({186, 28, 42, 240}, {244, 152, 32, 245}, pulse * 0.45f));
        DrawRectangleRoundedLinesEx(rPill, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("RAGE ART SIAP! (K+L)", static_cast<int>(rPill.x + rPill.width * 0.5f),
                                           static_cast<int>(rPill.y + 5.0f), 12, WHITE, Palette::INK, 1);
    }

    // Subtle Arena name pill underneath center timer
    UIHelper::DrawCenteredOutlinedText(GetArenaName(sim_.GetArena()), SCREEN_WIDTH / 2, 92, 11, Palette::UI_GOLD, Palette::INK, 1);

    // Dynamic Fighting-Game Combo Counters!
    auto drawComboCounter = [&](const FighterState& f, int x, Color accent) {
        if (f.comboHits >= 2 && f.comboDisplayTimer > 0.01f) {
            char hitBuf[24], dmgBuf[32];
            std::snprintf(hitBuf, sizeof(hitBuf), "%d HITS!", f.comboHits);
            std::snprintf(dmgBuf, sizeof(dmgBuf), "%d DAMAGE", f.comboDamage);
            UIHelper::DrawCenteredOutlinedText(hitBuf, x, 118, 34, Palette::UI_GOLD, Palette::INK, 3);
            UIHelper::DrawCenteredOutlinedText(dmgBuf, x, 154, 16, accent, Palette::INK, 2);
        }
    };
    drawComboCounter(f0, 170, Palette::TUPI_SECONDARY);
    drawComboCounter(f1, SCREEN_WIDTH - 170, Palette::RARA_SECONDARY);

    // Bottom Tekken 4 Moveset Quick-Guide Strip
    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, ColorAlpha(Palette::UI_PANEL, 0.90f));
    const auto& s1 = input.GetState(PlayerId::Tupi);
    const auto& s2 = input.GetState(PlayerId::Rara);
    std::string h1 = s1.gamepadConnected
        ? "P1 [GP0]: Maju/Mundur(Guard) | Atas: 3D Sidestep | Bawah: Low Guard | A: Pukul | X: Tendang | A+X: Banting"
        : "P1 [KB]: A/D Jalan(Guard) | W: 3D Sidestep | S: Jongkok | F: Pukul | G: Tendang | F+G: Banting";
    std::string h2 = s2.gamepadConnected
        ? "P2 [GP1]: Maju/Mundur(Guard) | Atas: 3D Sidestep | Bawah: Low Guard | A: Pukul | X: Tendang | A+X: Banting"
        : "P2 [KB]: Panah Jalan | Atas: 3D Sidestep | Bawah: Jongkok | K: Pukul | L: Tendang | K+L: Banting";
    UIHelper::DrawTextSmooth(h1.c_str(), 18, SCREEN_HEIGHT - 38, 12, Palette::TUPI_SECONDARY);
    int w2 = UIHelper::MeasureTextSmooth(h2.c_str(), 12);
    UIHelper::DrawTextSmooth(h2.c_str(), SCREEN_WIDTH - 18 - w2, SCREEN_HEIGHT - 38, 12, Palette::RARA_SECONDARY);
    UIHelper::DrawCenteredText("Kombo: P-P-P  |  P-P-K  |  K-K  |  Maju+P / Maju+K (Launcher/Wall Splat!)  |  Bawah+K (Low Sweep)  |  Start/Esc: Jeda",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 18, 12, Palette::UI_GOLD);
}

void DuelScene::DrawMatchOverOverlay() const {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha(BLACK, 0.68f));

    bool tupiWon = (sim_.GetMatchWinner() == PlayerId::Tupi);
    Color winColor = tupiWon ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const auto& winFighter = sim_.GetFighter(sim_.GetMatchWinner());
    const auto& winProf = DuelSimulation::GetProfile(winFighter.mecha);

    Rectangle modal{SCREEN_WIDTH * 0.5f - 330.0f, 88.0f, 660.0f, 544.0f};
    UIHelper::DrawPanel(modal, Palette::UI_PANEL, winColor, 0.10f, 3.5f);

    UIHelper::DrawTrophyIcon({modal.x + 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);
    UIHelper::DrawTrophyIcon({modal.x + modal.width - 56.0f, 132.0f}, 1.25f, Palette::UI_GOLD);

    std::string winHead = std::string(tupiWon ? "TUPI (" : "RARA (") + winProf.name + ") JUARA!";
    UIHelper::DrawCenteredOutlinedText(winHead.c_str(), SCREEN_WIDTH / 2, 114, 28, Palette::UI_GOLD, Palette::INK, 3);
    char scoreSub[64];
    std::snprintf(scoreSub, sizeof(scoreSub), "Skor Ronde: Tupi %d - %d Rara",
                  sim_.GetRoundsWon(PlayerId::Tupi), sim_.GetRoundsWon(PlayerId::Rara));
    UIHelper::DrawCenteredText(scoreSub, SCREEN_WIDTH / 2, 154, 18, winColor);

    CharacterVisualState winVS;
    winVS.pos = {SCREEN_WIDTH * 0.5f, 272.0f};
    winVS.facing = {0.0f, 1.0f};
    winVS.walkPhase = visualTime_;
    winVS.hopHeight = std::fabs(std::sin(visualTime_ * 6.0f)) * 16.0f;
    winVS.emoteTimer = 1.0f;
    winVS.scale = 1.32f;
    winVS.showNameTag = false;
    CharacterRenderer::DrawCharacter(sim_.GetMatchWinner(), winVS);

    char tCmb[16], rCmb[16];
    std::snprintf(tCmb, sizeof(tCmb), "%d Hit", sim_.GetFighter(PlayerId::Tupi).maxCombo);
    std::snprintf(rCmb, sizeof(rCmb), "%d Hit", sim_.GetFighter(PlayerId::Rara).maxCombo);
    UIHelper::DrawStatPill({modal.x + 100.0f, 304.0f, 200.0f, 48.0f}, "MAX KOMBO TUPI", tCmb, Palette::TUPI_PRIMARY);
    UIHelper::DrawStatPill({modal.x + modal.width - 300.0f, 304.0f, 200.0f, 48.0f}, "MAX KOMBO RARA", rCmb, Palette::RARA_PRIMARY);

    const char* opts[3] = {"Tanding Ulang", "Ganti Robot", "Kembali ke Playground"};
    for (int i = 0; i < 3; ++i) {
        Rectangle btn{modal.x + 115.0f, 376.0f + i * 64.0f, modal.width - 230.0f, 50.0f};
        UIHelper::DrawMenuButton(btn, opts[i], i == endSelection_, winColor, visualTime_);
    }

    UIHelper::DrawCenteredText("Atas/Bawah: Pilih   |   A / F / K / Enter: Konfirmasi",
                               SCREEN_WIDTH / 2, static_cast<int>(modal.y + modal.height - 26.0f),
                               13, Palette::UI_MUTED);
}

} // namespace trp
