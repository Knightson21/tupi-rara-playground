#include "scenes/RumahScene.hpp"

#include "core/AudioManager.hpp"
#include "core/Customization.hpp"
#include "core/InputManager.hpp"
#include "core/SaveManager.hpp"
#include "core/SceneManager.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "graphics/UIHelper.hpp"
#include "scenes/DuelScene.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace trp {

namespace {

constexpr float kDefaultTupiYaw = PI * 0.5f - 0.30f;
constexpr float kDefaultRaraYaw = PI * 0.5f + 0.30f;
constexpr int kCardsPerPage = 7;

Rectangle GetP1PanelRect() { return {24.0f, 428.0f, 604.0f, 240.0f}; }
Rectangle GetP2PanelRect() { return {652.0f, 428.0f, 604.0f, 240.0f}; }
Rectangle GetP1StageRect() { return {24.0f, 82.0f, 604.0f, 340.0f}; }
Rectangle GetP2StageRect() { return {652.0f, 82.0f, 604.0f, 340.0f}; }

// Top HUD geometry for LiveInterior & Decorate modes
Rectangle GetBackHubBtnRect() { return {16.0f, 10.0f, 136.0f, 42.0f}; }
Rectangle GetRoomTabRect(int idx) { return {162.0f + idx * 120.0f, 10.0f, 114.0f, 42.0f}; }
Rectangle GetHappyBadgeRect() { return {532.0f, 10.0f, 206.0f, 42.0f}; }
Rectangle GetStarBadgeInteriorRect() { return {748.0f, 10.0f, 150.0f, 42.0f}; }
Rectangle GetModeToggleBtnRect() { return {908.0f, 10.0f, 174.0f, 42.0f}; }
Rectangle GetWardrobeShortcutRect() { return {1090.0f, 10.0f, 174.0f, 42.0f}; }

// Decorate Drawer geometry (y = 512..710, zero overlap with Decorate RoomViewport!)
Rectangle GetDrawerRect() { return {22.0f, 512.0f, 1236.0f, 196.0f}; }
Rectangle GetCatTabRect(int tab) { return {36.0f + tab * 144.0f, 520.0f, 136.0f, 32.0f}; }
Rectangle GetRotateBtnRect() { return {522.0f, 520.0f, 124.0f, 32.0f}; }
Rectangle GetRemoveBtnRect() { return {654.0f, 520.0f, 124.0f, 32.0f}; }
Rectangle GetResetRoomBtnRect() { return {786.0f, 520.0f, 130.0f, 32.0f}; }
Rectangle GetPrevPageBtnRect() { return {1052.0f, 520.0f, 48.0f, 32.0f}; }
Rectangle GetNextPageBtnRect() { return {1196.0f, 520.0f, 48.0f, 32.0f}; }
Rectangle GetCatalogCardRect(int slot) {
    return {40.0f + slot * 172.0f, 560.0f, 162.0f, 114.0f};
}

int GetCatalogCountForTab(int tab) {
    if (tab == 0) return static_cast<int>(home::FurnitureId::Count);
    if (tab == 1) return static_cast<int>(home::WallpaperId::Count);
    return static_cast<int>(home::FlooringId::Count);
}

int GetTotalPagesForTab(int tab) {
    int cnt = GetCatalogCountForTab(tab);
    return std::max(1, (cnt + kCardsPerPage - 1) / kCardsPerPage);
}

} // namespace

RumahScene::RumahScene() {
    Reset();
}

void RumahScene::OnEnter(SceneManager& manager) {
    (void)manager;
    SaveManager::EvaluateTrophies();
    worldEnv_.SyncToDeviceClockNow();
    Reset();
}

void RumahScene::OnExit(SceneManager& manager) {
    (void)manager;
    const auto& save = SaveManager::Get();
    CustomizationStore::SanitizeLockedItems(PlayerId::Tupi, save.trophyMask, save.shopUnlockedMask);
    CustomizationStore::SanitizeLockedItems(PlayerId::Rara, save.trophyMask, save.shopUnlockedMask);
    SaveManager::SyncCustomizationAndSave();
}

void RumahScene::Reset() {
    mode_ = RumahMode::LiveInterior;
    currentRoom_ = home::RoomId::RuangTamu;
    roomFadeAlpha_ = 0.0f;
    catalogTab_ = 0;
    catalogPage_ = 0;
    activeCatalogOwner_ = 0;

    for (int i = 0; i < PLAYER_COUNT; ++i) {
        players_[i] = WardrobePlayer{};
        avatars_[i] = InteriorAvatar{};
        decorCursors_[i] = DecorPlayer{};
    }
    players_[0].yawRad = kDefaultTupiYaw;
    players_[1].yawRad = kDefaultRaraYaw;
    decorCursors_[0].gx = 3;
    decorCursors_[0].gy = 2;
    decorCursors_[1].gx = 6;
    decorCursors_[1].gy = 2;

    EnterRoom(home::RoomId::RuangTamu, 0);

    particles_.Clear();
    visualTime_ = 0.0f;
    trailPreviewTimer_ = 0.0f;
    inputGuard_ = 0.28f;
    toastTimer_ = 0.0f;
    toastText_.clear();
    draggingStage_ = -1;
    exiting_ = false;
}

void RumahScene::QuickShowcaseDemo() {
    Reset();
    mode_ = RumahMode::Wardrobe3D;
    SaveManager::GetMutable().playgroundStars = std::max(SaveManager::Get().playgroundStars, 120);
    auto& t = CustomizationStore::GetMutable(PlayerId::Tupi);
    t.headwear = HeadwearType::Crown;
    t.outfit = OutfitType::HeroCape;
    t.accessory = AccessoryType::PilotGoggles;
    t.trail = TrailType::GoldenStars;

    auto& r = CustomizationStore::GetMutable(PlayerId::Rara);
    r.headwear = HeadwearType::CowHorns;
    r.outfit = OutfitType::RoyalTunic;
    r.accessory = AccessoryType::MiniBackpack;
    r.trail = TrailType::Rainbow;

    players_[0].yawRad = PI * 0.5f - 0.52f;
    players_[0].userRotated = true;
    players_[1].yawRad = PI * 0.5f + 0.62f;
    players_[1].userRotated = true;
    players_[1].selectedRow = 0;
}

void RumahScene::QuickShowcaseInterior(home::RoomId room, bool decorateMode, bool nightMode) {
    Reset();
    SaveManager::GetMutable().playgroundStars = std::max(SaveManager::Get().playgroundStars, 120);
    currentRoom_ = room;
    mode_ = decorateMode ? RumahMode::Decorate : RumahMode::LiveInterior;
    if (nightMode) {
        worldEnv_.SetOverride(SeasonType::Winter, DayPeriod::Malam, WeatherType::LightSnow, true);
    } else {
        worldEnv_.SetOverride(SeasonType::Spring, DayPeriod::Pagi, WeatherType::PetalBreeze, true);
    }

    auto& homeData = SaveManager::GetMutable().homeDecor;
    auto& rm = homeData.rooms[static_cast<size_t>(room)];

    if (room == home::RoomId::RuangTamu && !decorateMode) {
        // Cozy showcase: place a warm Fireplace & Aquarium if space allows, sit Tupi & Rara on the sofa!
        EnterRoom(room, 0);
        // Seat both Tupi & Rara on CozySofa or show them enjoying the living room!
        for (int i = 0; i < static_cast<int>(rm.items.size()); ++i) {
            if (rm.items[static_cast<size_t>(i)].id == home::FurnitureId::CozySofa) {
                const auto vp = home::HomeInteriorRenderer::GetViewport(false);
                int fw = 2, fh = 1;
                home::GetFootprint(rm.items[static_cast<size_t>(i)].id, rm.items[static_cast<size_t>(i)].rotation, fw, fh);
                Rectangle sr = vp.FootprintToRect(rm.items[static_cast<size_t>(i)].gridX,
                                                  rm.items[static_cast<size_t>(i)].gridY, fw, fh);
                avatars_[0].sitting = true;
                avatars_[0].seatedItemIdx = i;
                avatars_[0].seatSlot = 0;
                avatars_[0].pos = {sr.x + sr.width * 0.28f, sr.y + sr.height * 0.56f};
                avatars_[0].facing = {0.0f, 1.0f};
                avatars_[0].bubbleText = "Nyaman!";
                avatars_[0].bubbleTimer = 2.0f;

                avatars_[1].sitting = true;
                avatars_[1].seatedItemIdx = i;
                avatars_[1].seatSlot = 1;
                avatars_[1].pos = {sr.x + sr.width * 0.72f, sr.y + sr.height * 0.56f};
                avatars_[1].facing = {0.0f, 1.0f};
                avatars_[1].bubbleText = "Seru nonton!";
                avatars_[1].bubbleTimer = 2.0f;
                break;
            }
        }
    } else if (room == home::RoomId::KamarTidur && !decorateMode) {
        // Showcase cozy starry bedroom with Tupi sleeping on TupiBed and Rara reading/waving!
        rm.wallpaper = home::WallpaperId::BintangMalam;
        rm.flooring = home::FlooringId::KayuWalnut;
        EnterRoom(room, 0);
        const auto vp = home::HomeInteriorRenderer::GetViewport(false);
        for (int i = 0; i < static_cast<int>(rm.items.size()); ++i) {
            if (rm.items[static_cast<size_t>(i)].id == home::FurnitureId::TupiBed) {
                Rectangle br = vp.FootprintToRect(rm.items[static_cast<size_t>(i)].gridX,
                                                  rm.items[static_cast<size_t>(i)].gridY, 2, 1);
                avatars_[0].sleeping = true;
                avatars_[0].seatedItemIdx = i;
                avatars_[0].pos = {br.x + br.width * 0.52f, br.y + br.height * 0.58f};
            }
        }
        avatars_[1].pos = vp.GridToWorldCenter(5.0f, 3.0f);
        avatars_[1].emoteTimer = 0.8f;
        avatars_[1].bubbleText = "Malam hangat!";
        avatars_[1].bubbleTimer = 2.0f;
    } else if (decorateMode) {
        // Showcase Decorate Mode with P1 carrying a Fireplace on a green-valid open spot & P2 browsing the grid!
        EnterRoom(room, 0);
        decorCursors_[0].gx = 6;
        decorCursors_[0].gy = 4;
        decorCursors_[0].carrying = true;
        decorCursors_[0].carryId = home::FurnitureId::Fireplace;
        decorCursors_[0].carryRotation = 0;
        decorCursors_[1].gx = 7;
        decorCursors_[1].gy = 2;
        decorCursors_[1].carrying = false;
        catalogTab_ = 0;
        catalogPage_ = 2; // Show unlockable Star Catalog items (Fireplace, Gramophone, Arcade, Piano, Aquarium!)
    } else {
        EnterRoom(room, 0);
    }
    roomFadeAlpha_ = 0.0f;
    inputGuard_ = 0.0f;
}

void RumahScene::ShowToast(const std::string& text, Color color, float duration) {
    toastText_ = text;
    toastColor_ = color;
    toastTimer_ = duration;
}

void RumahScene::StandUpAvatar(int idx) {
    auto& av = avatars_[static_cast<size_t>(idx)];
    if (!av.sitting && !av.sleeping) return;
    av.sitting = false;
    av.sleeping = false;
    av.seatedItemIdx = -1;
    // Gently nudge avatar onto nearest clear tile center if overlapping solid furniture
    const auto vp = home::HomeInteriorRenderer::GetViewport(false);
    if (PointHitsSolidFurniture(av.pos, 16.0f)) {
        Vector2 offsets[4] = {{0.0f, 44.0f}, {0.0f, -44.0f}, {56.0f, 0.0f}, {-56.0f, 0.0f}};
        for (const auto& off : offsets) {
            Vector2 cand{av.pos.x + off.x, av.pos.y + off.y};
            Rectangle fl = vp.FloorRect();
            cand.x = std::clamp(cand.x, fl.x + 28.0f, fl.x + fl.width - 28.0f);
            cand.y = std::clamp(cand.y, fl.y + 28.0f, fl.y + fl.height - 28.0f);
            if (!PointHitsSolidFurniture(cand, 16.0f)) {
                av.pos = cand;
                break;
            }
        }
    }
    av.hopVel = 160.0f;
}

void RumahScene::EnterRoom(home::RoomId newRoom, int entrySide) {
    currentRoom_ = newRoom;
    roomFadeAlpha_ = 0.42f;
    const auto vp = home::HomeInteriorRenderer::GetViewport(false);
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        avatars_[i].sitting = false;
        avatars_[i].sleeping = false;
        avatars_[i].seatedItemIdx = -1;
        avatars_[i].nearbyItemIdx = -1;
        avatars_[i].nearbyPrompt.clear();
        if (entrySide < 0) {
            // Arrived from West doorway -> spawn near West side
            avatars_[i].pos = vp.GridToWorldCenter(1.15f, 2.2f + i * 0.7f);
            avatars_[i].facing = {1.0f, 0.0f};
        } else if (entrySide > 0) {
            // Arrived from East doorway -> spawn near East side
            avatars_[i].pos = vp.GridToWorldCenter(8.85f, 2.2f + i * 0.7f);
            avatars_[i].facing = {-1.0f, 0.0f};
        } else {
            // South front entry / center
            avatars_[i].pos = vp.GridToWorldCenter(4.1f + i * 0.9f, 4.7f);
            avatars_[i].facing = {0.0f, -1.0f};
        }
    }
}

bool RumahScene::PointHitsSolidFurniture(Vector2 pos, float radius) const {
    const auto vp = home::HomeInteriorRenderer::GetViewport(false);
    const auto& room = SaveManager::Get().homeDecor.rooms[static_cast<size_t>(currentRoom_)];
    for (const auto& item : room.items) {
        const auto& def = home::GetFurnitureDef(item.id);
        if (def.isFloorRug) continue;
        int fw = 1, fh = 1;
        home::GetFootprint(item.id, item.rotation, fw, fh);
        Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
        Rectangle hit{r.x + 8.0f, r.y + 10.0f, r.width - 16.0f, r.height - 16.0f};
        if (CheckCollisionCircleRec(pos, radius, hit)) {
            return true;
        }
    }
    return false;
}

void RumahScene::InteractWithFurniture(int playerIdx, int itemIdx, SceneManager& manager) {
    (void)manager;
    auto& room = SaveManager::GetMutable().homeDecor.rooms[static_cast<size_t>(currentRoom_)];
    if (itemIdx < 0 || itemIdx >= static_cast<int>(room.items.size())) return;

    auto& item = room.items[static_cast<size_t>(itemIdx)];
    const auto& def = home::GetFurnitureDef(item.id);
    const auto vp = home::HomeInteriorRenderer::GetViewport(false);
    int fw = 1, fh = 1;
    home::GetFootprint(item.id, item.rotation, fw, fh);
    Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
    Vector2 itemCenter{r.x + r.width * 0.5f, r.y + r.height * 0.5f};

    auto& av = avatars_[static_cast<size_t>(playerIdx)];
    auto& other = avatars_[static_cast<size_t>(1 - playerIdx)];

    switch (def.action) {
        case home::InteractAction::OpenWardrobe: {
            AudioManager::PlaySfx(SfxType::AttractionEnter);
            mode_ = RumahMode::Wardrobe3D;
            players_[0].ready = false;
            players_[1].ready = false;
            inputGuard_ = 0.25f;
            ShowToast("Lemari Kostum 3D dibuka! Putar 360 & ganti gaya!", Palette::UI_GOLD, 2.2f);
            break;
        }
        case home::InteractAction::Sit: {
            int usedSlot = -1;
            if (other.sitting && other.seatedItemIdx == itemIdx) {
                usedSlot = other.seatSlot;
            }
            if (usedSlot >= 0 && def.seatCapacity < 2) {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                av.bubbleText = "Penuh!";
                av.bubbleTimer = 1.2f;
                return;
            }
            int slot = (usedSlot == 0) ? 1 : 0;
            av.sitting = true;
            av.sleeping = false;
            av.seatedItemIdx = itemIdx;
            av.seatSlot = slot;
            float sx = (def.seatCapacity >= 2) ? (r.x + r.width * (slot == 0 ? 0.30f : 0.70f)) : itemCenter.x;
            av.pos = {sx, r.y + r.height * 0.56f};
            av.facing = {0.0f, 1.0f};
            av.hopVel = 180.0f;
            av.bubbleText = "Nyaman!";
            av.bubbleTimer = 1.6f;
            AudioManager::PlaySfx(SfxType::Hop);
            particles_.EmitBurst(av.pos, Palette::UI_GOLD, 8, 30.0f, 110.0f, 3.0f, 6.0f, 0.45f, ParticleShape::Star);
            break;
        }
        case home::InteractAction::Sleep: {
            if (other.sleeping && other.seatedItemIdx == itemIdx && def.seatCapacity < 2) {
                AudioManager::PlaySfx(SfxType::HazardBuzz);
                av.bubbleText = "Sudah dipakai!";
                av.bubbleTimer = 1.2f;
                return;
            }
            av.sleeping = true;
            av.sitting = false;
            av.seatedItemIdx = itemIdx;
            av.pos = {itemCenter.x, r.y + r.height * 0.58f};
            av.facing = {0.0f, 1.0f};
            av.hopVel = 150.0f;
            av.bubbleText = "Selamat tidur...";
            av.bubbleTimer = 1.6f;
            AudioManager::PlaySfx(SfxType::Hop);
            break;
        }
        case home::InteractAction::ToggleLight:
        case home::InteractAction::ToggleMedia: {
            item.isOn = !item.isOn;
            SaveManager::GetMutable().homeDecor.hasCustomLayout = true;
            SaveManager::Save();
            AudioManager::PlaySfx(item.isOn ? SfxType::UiConfirm : SfxType::UiBack);
            av.emoteTimer = 0.65f;
            av.bubbleText = item.isOn ? "Menyala!" : "Dimatikan";
            av.bubbleTimer = 1.4f;
            particles_.EmitBurst(itemCenter, item.isOn ? Palette::UI_GOLD : Color{180, 196, 224, 255},
                                 10, 40.0f, 130.0f, 3.0f, 6.5f, 0.50f, ParticleShape::Star);
            break;
        }
        case home::InteractAction::TeaSnack: {
            AudioManager::PlaySfx(SfxType::LevelClear);
            av.hopVel = 200.0f;
            av.emoteTimer = 0.9f;
            av.bubbleText = "Teh & kue enak!";
            av.bubbleTimer = 1.8f;
            particles_.EmitBurst(itemCenter, Palette::RARA_PRIMARY, 12, 35.0f, 130.0f, 3.5f, 7.0f, 0.55f, ParticleShape::Star);
            break;
        }
        case home::InteractAction::InspectEmote: {
            AudioManager::PlaySfx(SfxType::UiMove);
            av.hopVel = 170.0f;
            av.emoteTimer = 0.75f;
            av.bubbleText = (item.id == home::FurnitureId::TrophyShelf) ? "Koleksi piala!"
                          : (item.id == home::FurnitureId::Bookshelf)   ? "Cerita seru!"
                          : (item.id == home::FurnitureId::ArtEasel)    ? "Lukisan keren!"
                                                                        : "Indah sekali!";
            av.bubbleTimer = 1.6f;
            particles_.EmitBurst(itemCenter, Palette::UI_GOLD, 8, 30.0f, 100.0f, 3.0f, 5.5f, 0.45f, ParticleShape::Circle);
            break;
        }
        default: break;
    }
}

void RumahScene::Update(float dt, const InputManager& input, SceneManager& manager) {
    visualTime_ += dt;
    toastTimer_ = std::max(0.0f, toastTimer_ - dt);
    roomFadeAlpha_ = std::max(0.0f, roomFadeAlpha_ - dt * 2.2f);
    worldEnv_.Update(dt);
    particles_.Update(dt);

    if (exiting_) return;

    if (inputGuard_ > 0.0f) {
        inputGuard_ = std::max(0.0f, inputGuard_ - dt);
        return;
    }

    if (mode_ == RumahMode::Wardrobe3D) {
        UpdateWardrobeMode(dt, input, manager);
    } else if (mode_ == RumahMode::Decorate) {
        UpdateDecorateMode(dt, input, manager);
    } else {
        UpdateLiveInterior(dt, input, manager);
    }
}

void RumahScene::UpdateLiveInterior(float dt, const InputManager& input, SceneManager& manager) {
    // 1. Top HUD clicks (Back to Hub, Room Switcher, Mode Dekorasi, Lemari 3D)
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(GetBackHubBtnRect())) {
        AudioManager::PlaySfx(SfxType::UiBack);
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }
    for (int r = 0; r < home::ROOM_COUNT; ++r) {
        if (input.IsMouseClicked(GetRoomTabRect(r)) && static_cast<int>(currentRoom_) != r) {
            AudioManager::PlaySfx(SfxType::UiMove);
            EnterRoom(static_cast<home::RoomId>(r), 0);
            return;
        }
    }
    if (input.IsMouseClicked(GetModeToggleBtnRect())) {
        AudioManager::PlaySfx(SfxType::UiConfirm);
        for (int i = 0; i < PLAYER_COUNT; ++i) StandUpAvatar(i);
        mode_ = RumahMode::Decorate;
        inputGuard_ = 0.16f;
        ShowToast("Mode Dekorasi aktif! Tata, putar & beli furnitur bareng 2P!", Palette::UI_GREEN, 2.5f);
        return;
    }
    if (input.IsMouseClicked(GetWardrobeShortcutRect())) {
        AudioManager::PlaySfx(SfxType::AttractionEnter);
        mode_ = RumahMode::Wardrobe3D;
        players_[0].ready = false;
        players_[1].ready = false;
        inputGuard_ = 0.22f;
        return;
    }

    const auto vp = home::HomeInteriorRenderer::GetViewport(false);
    const Rectangle floorR = vp.FloorRect();
    const auto& room = SaveManager::Get().homeDecor.rooms[static_cast<size_t>(currentRoom_)];

    // 2. Update both P1 Tupi & P2 Rara free movement + furniture proximity + doorway transitions!
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& pi = input.GetState(static_cast<PlayerId>(i));
        auto& av = avatars_[static_cast<size_t>(i)];

        av.emoteTimer = std::max(0.0f, av.emoteTimer - dt);
        av.bubbleTimer = std::max(0.0f, av.bubbleTimer - dt);
        if (av.hopHeight > 0.0f || av.hopVel > 0.0f) {
            av.hopHeight += av.hopVel * dt;
            av.hopVel -= 980.0f * dt;
            if (av.hopHeight < 0.0f) {
                av.hopHeight = 0.0f;
                av.hopVel = 0.0f;
            }
        }

        // Action 2 (G / L / Circle) enters Decorate Mode anytime!
        if (pi.action2Pressed) {
            AudioManager::PlaySfx(SfxType::UiConfirm);
            for (int k = 0; k < PLAYER_COUNT; ++k) StandUpAvatar(k);
            mode_ = RumahMode::Decorate;
            activeCatalogOwner_ = i;
            inputGuard_ = 0.16f;
            ShowToast("Mode Dekorasi aktif! Tata, putar & beli furnitur bareng 2P!", Palette::UI_GREEN, 2.5f);
            return;
        }

        Vector2 mv = pi.move;
        float len = std::hypot(mv.x, mv.y);
        if (av.sitting || av.sleeping) {
            av.isMoving = false;
            if (len > 0.35f || pi.action1Pressed) {
                StandUpAvatar(i);
                AudioManager::PlaySfx(SfxType::Hop);
            }
            continue;
        }

        av.isMoving = (len > 0.08f);
        if (av.isMoving) {
            float speed = 225.0f;
            Vector2 dir{mv.x / len, mv.y / len};
            av.facing = dir;
            av.walkPhase += dt * 11.5f;

            // Slide X then Y against room walls & solid furniture
            Vector2 nextX{std::clamp(av.pos.x + dir.x * speed * dt, floorR.x + 22.0f, floorR.x + floorR.width - 22.0f), av.pos.y};
            if (!PointHitsSolidFurniture(nextX, 15.0f)) av.pos.x = nextX.x;

            Vector2 nextY{av.pos.x, std::clamp(av.pos.y + dir.y * speed * dt, floorR.y + 18.0f, floorR.y + floorR.height - 16.0f)};
            if (!PointHitsSolidFurniture(nextY, 15.0f)) av.pos.y = nextY.y;

            // Trail sparkle when walking
            if (std::fmod(av.walkPhase, 2.8f) < dt * 11.5f) {
                CharacterRenderer::EmitTrailParticle(particles_, static_cast<PlayerId>(i), av.pos, visualTime_);
            }
        }

        // Check doorway transitions between rooms!
        float gxFloat = (av.pos.x - vp.floorX) / vp.tileW;
        float gyFloat = (av.pos.y - vp.floorY) / vp.tileH;
        if (gyFloat >= 2.0f && gyFloat <= 4.0f) {
            if (gxFloat < 0.38f && (currentRoom_ == home::RoomId::RuangTamu || currentRoom_ == home::RoomId::DapurHobi)) {
                AudioManager::PlaySfx(SfxType::UiMove);
                home::RoomId nextR = (currentRoom_ == home::RoomId::RuangTamu) ? home::RoomId::KamarTidur : home::RoomId::RuangTamu;
                EnterRoom(nextR, +1);
                return;
            }
            if (gxFloat > static_cast<float>(home::ROOM_GRID_COLS) - 0.38f &&
                (currentRoom_ == home::RoomId::RuangTamu || currentRoom_ == home::RoomId::KamarTidur)) {
                AudioManager::PlaySfx(SfxType::UiMove);
                home::RoomId nextR = (currentRoom_ == home::RoomId::RuangTamu) ? home::RoomId::DapurHobi : home::RoomId::RuangTamu;
                EnterRoom(nextR, -1);
                return;
            }
        }

        // South front exit mat in Ruang Tamu
        bool onFrontMat = (currentRoom_ == home::RoomId::RuangTamu &&
                           gxFloat >= 3.8f && gxFloat <= 6.2f && gyFloat >= 5.35f);

        // Find nearest interactive solid furniture within reach
        int bestIdx = -1;
        float bestDist = 78.0f;
        for (int f = 0; f < static_cast<int>(room.items.size()); ++f) {
            const auto& item = room.items[static_cast<size_t>(f)];
            const auto& def = home::GetFurnitureDef(item.id);
            if (def.action == home::InteractAction::None) continue;
            int fw = 1, fh = 1;
            home::GetFootprint(item.id, item.rotation, fw, fh);
            Rectangle r = vp.FootprintToRect(item.gridX, item.gridY, fw, fh);
            float cx = std::clamp(av.pos.x, r.x, r.x + r.width);
            float cy = std::clamp(av.pos.y, r.y, r.y + r.height);
            float d = std::hypot(av.pos.x - cx, av.pos.y - cy);
            if (d < bestDist) {
                bestDist = d;
                bestIdx = f;
            }
        }

        av.nearbyItemIdx = bestIdx;
        const char* actKey = (i == 0) ? "F" : "K";
        if (onFrontMat && bestIdx < 0) {
            av.nearbyPrompt = std::string("[") + actKey + "] Keluar ke Alun-Alun";
            if (pi.action1Pressed) {
                AudioManager::PlaySfx(SfxType::UiBack);
                exiting_ = true;
                manager.RequestSceneChange(SceneType::Hub);
                return;
            }
        } else if (bestIdx >= 0) {
            const auto& item = room.items[static_cast<size_t>(bestIdx)];
            const auto& def = home::GetFurnitureDef(item.id);
            if (def.action == home::InteractAction::OpenWardrobe) {
                av.nearbyPrompt = std::string("[") + actKey + "] Buka Lemari Kostum 3D";
            } else if (def.action == home::InteractAction::Sit) {
                av.nearbyPrompt = std::string("[") + actKey + "] Duduk di " + def.name;
            } else if (def.action == home::InteractAction::Sleep) {
                av.nearbyPrompt = std::string("[") + actKey + "] Tidur di " + def.name;
            } else if (def.action == home::InteractAction::ToggleLight || def.action == home::InteractAction::ToggleMedia) {
                av.nearbyPrompt = std::string("[") + actKey + "] " + (item.isOn ? "Matikan " : "Nyalakan ") + def.name;
            } else {
                av.nearbyPrompt = std::string("[") + actKey + "] " + def.shortDesc;
            }

            if (pi.action1Pressed) {
                InteractWithFurniture(i, bestIdx, manager);
            }
        } else {
            av.nearbyPrompt.clear();
            if (pi.action1Pressed && av.hopHeight <= 0.01f) {
                av.hopVel = 220.0f;
                AudioManager::PlaySfx(SfxType::Hop);
            }
        }
    }
}

void RumahScene::SelectCatalogFurnitureForPlayer(int playerIdx, home::FurnitureId id) {
    auto& dc = decorCursors_[static_cast<size_t>(playerIdx)];
    if (dc.carrying && dc.carryingFromRoom) {
        // Put previously picked-up room item back first so it's never lost!
        auto& room = SaveManager::GetMutable().homeDecor.rooms[static_cast<size_t>(currentRoom_)];
        home::PlaceFurniture(room, currentRoom_, dc.carryId, dc.pickedItemOriginalX,
                             dc.pickedItemOriginalY, dc.pickedItemOriginalRot, dc.pickedItemIsOn);
    }
    dc.carrying = true;
    dc.carryingFromRoom = false;
    dc.carryId = id;
    dc.carryRotation = 0;
    dc.pickedItemIsOn = true;
}

void RumahScene::UpdateDecorateMode(float dt, const InputManager& input, SceneManager& manager) {
    (void)dt;
    auto& homeData = SaveManager::GetMutable().homeDecor;
    auto& room = homeData.rooms[static_cast<size_t>(currentRoom_)];
    const auto vp = home::HomeInteriorRenderer::GetViewport(true);

    auto finishDecorate = [&]() {
        // Return any carried room-moved item safely before exiting Decorate Mode
        for (int i = 0; i < PLAYER_COUNT; ++i) {
            auto& dc = decorCursors_[static_cast<size_t>(i)];
            if (dc.carrying && dc.carryingFromRoom) {
                home::PlaceFurniture(room, currentRoom_, dc.carryId, dc.pickedItemOriginalX,
                                     dc.pickedItemOriginalY, dc.pickedItemOriginalRot, dc.pickedItemIsOn);
            }
            dc.carrying = false;
            dc.carryingFromRoom = false;
        }
        SaveManager::Save();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        mode_ = RumahMode::LiveInterior;
        EnterRoom(currentRoom_, 0);
        inputGuard_ = 0.16f;
        ShowToast("Tata letak rumah tersimpan otomatis!", Palette::UI_GREEN, 2.0f);
    };

    // 1. Top HUD clicks
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(GetModeToggleBtnRect())) {
        finishDecorate();
        return;
    }
    if (input.IsMouseClicked(GetBackHubBtnRect())) {
        finishDecorate();
        exiting_ = true;
        manager.RequestSceneChange(SceneType::Hub);
        return;
    }
    if (input.IsMouseClicked(GetWardrobeShortcutRect())) {
        finishDecorate();
        mode_ = RumahMode::Wardrobe3D;
        return;
    }
    for (int r = 0; r < home::ROOM_COUNT; ++r) {
        if (input.IsMouseClicked(GetRoomTabRect(r)) && static_cast<int>(currentRoom_) != r) {
            for (int i = 0; i < PLAYER_COUNT; ++i) {
                auto& dc = decorCursors_[static_cast<size_t>(i)];
                if (dc.carrying && dc.carryingFromRoom) {
                    home::PlaceFurniture(room, currentRoom_, dc.carryId, dc.pickedItemOriginalX,
                                         dc.pickedItemOriginalY, dc.pickedItemOriginalRot, dc.pickedItemIsOn);
                }
                dc.carrying = false;
                dc.carryingFromRoom = false;
            }
            AudioManager::PlaySfx(SfxType::UiMove);
            currentRoom_ = static_cast<home::RoomId>(r);
            roomFadeAlpha_ = 0.35f;
            return;
        }
    }

    // 2. Catalog Drawer Tabs & Action Buttons
    for (int t = 0; t < 3; ++t) {
        if (input.IsMouseClicked(GetCatTabRect(t))) {
            if (catalogTab_ != t) {
                catalogTab_ = t;
                catalogPage_ = 0;
                AudioManager::PlaySfx(SfxType::UiMove);
            }
        }
    }
    int totalPages = GetTotalPagesForTab(catalogTab_);
    if (input.IsMouseClicked(GetPrevPageBtnRect())) {
        catalogPage_ = (catalogPage_ + totalPages - 1) % totalPages;
        AudioManager::PlaySfx(SfxType::UiMove);
    }
    if (input.IsMouseClicked(GetNextPageBtnRect())) {
        catalogPage_ = (catalogPage_ + 1) % totalPages;
        AudioManager::PlaySfx(SfxType::UiMove);
    }

    // Rotate / Remove / Reset buttons for active player
    if (input.IsMouseClicked(GetRotateBtnRect())) {
        auto& dc = decorCursors_[static_cast<size_t>(activeCatalogOwner_)];
        if (dc.carrying) {
            dc.carryRotation = (dc.carryRotation + 1) % 4;
            AudioManager::PlaySfx(SfxType::UiMove);
        } else {
            int idx = home::FindTopFurnitureAt(room, dc.gx, dc.gy, true);
            if (idx >= 0) {
                int nextRot = (room.items[static_cast<size_t>(idx)].rotation + 1) % 4;
                if (home::MoveOrRotateFurniture(room, currentRoom_, idx,
                                                room.items[static_cast<size_t>(idx)].gridX,
                                                room.items[static_cast<size_t>(idx)].gridY, nextRot)) {
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::UiMove);
                } else {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                }
            }
        }
    }
    if (input.IsMouseClicked(GetRemoveBtnRect())) {
        auto& dc = decorCursors_[static_cast<size_t>(activeCatalogOwner_)];
        if (dc.carrying) {
            dc.carrying = false;
            dc.carryingFromRoom = false;
            homeData.hasCustomLayout = true;
            SaveManager::Save();
            AudioManager::PlaySfx(SfxType::UiBack);
        } else {
            int idx = home::FindTopFurnitureAt(room, dc.gx, dc.gy, true);
            if (idx >= 0) {
                home::RemoveFurniture(room, idx);
                homeData.hasCustomLayout = true;
                SaveManager::Save();
                AudioManager::PlaySfx(SfxType::UiBack);
                ShowToast("Furnitur disimpan kembali ke Katalog!", Palette::UI_GOLD, 1.6f);
            }
        }
    }
    if (input.IsMouseClicked(GetResetRoomBtnRect())) {
        home::HomeState defHome = home::CreateDefaultHomeState();
        room = defHome.rooms[static_cast<size_t>(currentRoom_)];
        homeData.hasCustomLayout = true;
        for (auto& dc : decorCursors_) {
            dc.carrying = false;
            dc.carryingFromRoom = false;
        }
        SaveManager::Save();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        ShowToast("Tata letak ruangan dikembalikan ke setelan awal!", Palette::UI_GOLD, 2.0f);
    }

    // 3. Catalog Cards Click (Furnitur / Wallpaper / Lantai)
    int itemCount = GetCatalogCountForTab(catalogTab_);
    int startIdx = catalogPage_ * kCardsPerPage;
    for (int slot = 0; slot < kCardsPerPage; ++slot) {
        int idIdx = startIdx + slot;
        if (idIdx >= itemCount) break;
        Rectangle card = GetCatalogCardRect(slot);
        bool keyPick = IsKeyPressed(KEY_ONE + slot);
        if (input.IsMouseClicked(card) || keyPick) {
            if (catalogTab_ == 0) {
                home::FurnitureId fid = static_cast<home::FurnitureId>(idIdx);
                const auto& def = home::GetFurnitureDef(fid);
                if (home::IsFurnitureUnlocked(fid, homeData.furnitureUnlockedMask)) {
                    SelectCatalogFurnitureForPlayer(activeCatalogOwner_, fid);
                    AudioManager::PlaySfx(SfxType::UiConfirm);
                } else if (SaveManager::BuyHomeFurniture(fid)) {
                    SelectCatalogFurnitureForPlayer(activeCatalogOwner_, fid);
                    AudioManager::PlaySfx(SfxType::LevelClear);
                    ShowToast(std::string("TERBUKA! ") + def.name + " (-" + std::to_string(def.starCost) + " Bintang)",
                              Palette::UI_GREEN, 2.6f);
                } else {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                    ShowToast("Bintang belum cukup! Butuh " + std::to_string(def.starCost) + " Bintang Taman.",
                              Palette::UI_RED, 2.0f);
                }
            } else if (catalogTab_ == 1) {
                home::WallpaperId wid = static_cast<home::WallpaperId>(idIdx);
                const auto& def = home::GetWallpaperDef(wid);
                if (home::IsWallpaperUnlocked(wid, homeData.themeUnlockedMask)) {
                    room.wallpaper = wid;
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::UiConfirm);
                    ShowToast(std::string("Wallpaper diganti: ") + def.name, Palette::UI_GREEN, 1.8f);
                } else if (SaveManager::BuyHomeWallpaper(wid)) {
                    room.wallpaper = wid;
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::LevelClear);
                    ShowToast(std::string("WALLPAPER TERBUKA! ") + def.name, Palette::UI_GREEN, 2.4f);
                } else {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                    ShowToast("Bintang belum cukup! Butuh " + std::to_string(def.starCost) + " Bintang.", Palette::UI_RED, 2.0f);
                }
            } else {
                home::FlooringId flid = static_cast<home::FlooringId>(idIdx);
                const auto& def = home::GetFlooringDef(flid);
                if (home::IsFlooringUnlocked(flid, homeData.themeUnlockedMask)) {
                    room.flooring = flid;
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::UiConfirm);
                    ShowToast(std::string("Lantai diganti: ") + def.name, Palette::UI_GREEN, 1.8f);
                } else if (SaveManager::BuyHomeFlooring(flid)) {
                    room.flooring = flid;
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::LevelClear);
                    ShowToast(std::string("LANTAI TERBUKA! ") + def.name, Palette::UI_GREEN, 2.4f);
                } else {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                    ShowToast("Bintang belum cukup! Butuh " + std::to_string(def.starCost) + " Bintang.", Palette::UI_RED, 2.0f);
                }
            }
        }
    }

    // 4. Direct Mouse Hover & Click on the Room Grid (The Sims-style effortless decorating for P1!)
    Vector2 mPos = input.GetMouseVirtualPos();
    Rectangle floorR = vp.FloorRect();
    bool mouseInFloor = CheckCollisionPointRec(mPos, floorR);
    if (mouseInFloor) {
        int mgx = std::clamp(static_cast<int>((mPos.x - vp.floorX) / vp.tileW), 0, home::ROOM_GRID_COLS - 1);
        int mgy = std::clamp(static_cast<int>((mPos.y - vp.floorY) / vp.tileH), 0, home::ROOM_GRID_ROWS - 1);
        if (visualTime_ > 0.35f && input.IsMouseMoved()) {
            decorCursors_[0].gx = mgx;
            decorCursors_[0].gy = mgy;
            activeCatalogOwner_ = 0;
        }
        if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            auto& dc = decorCursors_[0];
            if (dc.carrying) {
                dc.carryRotation = (dc.carryRotation + 1) % 4;
                AudioManager::PlaySfx(SfxType::UiMove);
            } else {
                int idx = home::FindTopFurnitureAt(room, mgx, mgy, true);
                if (idx >= 0) {
                    int nextRot = (room.items[static_cast<size_t>(idx)].rotation + 1) % 4;
                    if (home::MoveOrRotateFurniture(room, currentRoom_, idx,
                                                    room.items[static_cast<size_t>(idx)].gridX,
                                                    room.items[static_cast<size_t>(idx)].gridY, nextRot)) {
                        homeData.hasCustomLayout = true;
                        SaveManager::Save();
                        AudioManager::PlaySfx(SfxType::UiMove);
                    }
                }
            }
        }
    }

    // 5. Dual Independent 2P Grid Cursors (P1 WASD + F/G/Q/E + Mouse, P2 Arrows + K/L/U/O!)
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        const auto& pi = input.GetState(static_cast<PlayerId>(i));
        auto& dc = decorCursors_[static_cast<size_t>(i)];

        int dx = (pi.rightPressed ? 1 : 0) - (pi.leftPressed ? 1 : 0);
        int dy = (pi.downPressed ? 1 : 0) - (pi.upPressed ? 1 : 0);
        if (dx != 0 || dy != 0) {
            dc.gx = std::clamp(dc.gx + dx, 0, home::ROOM_GRID_COLS - 1);
            dc.gy = std::clamp(dc.gy + dy, 0, home::ROOM_GRID_ROWS - 1);
            activeCatalogOwner_ = i;
            AudioManager::PlaySfx(SfxType::UiMove);
        }

        // Rotate: Q/E for P1, U/O for P2, or Gamepad L1/R1
        bool rotL = (i == 0) ? (IsKeyPressed(KEY_Q) || pi.l1Pressed) : (IsKeyPressed(KEY_U) || pi.l1Pressed);
        bool rotR = (i == 0) ? (IsKeyPressed(KEY_E) || pi.r1Pressed) : (IsKeyPressed(KEY_O) || pi.r1Pressed);
        if (rotL || rotR) {
            int delta = rotR ? 1 : 3;
            if (dc.carrying) {
                dc.carryRotation = (dc.carryRotation + delta) % 4;
                AudioManager::PlaySfx(SfxType::UiMove);
            } else {
                int idx = home::FindTopFurnitureAt(room, dc.gx, dc.gy, true);
                if (idx >= 0) {
                    int nextRot = (room.items[static_cast<size_t>(idx)].rotation + delta) % 4;
                    if (home::MoveOrRotateFurniture(room, currentRoom_, idx,
                                                    room.items[static_cast<size_t>(idx)].gridX,
                                                    room.items[static_cast<size_t>(idx)].gridY, nextRot)) {
                        homeData.hasCustomLayout = true;
                        SaveManager::Save();
                        AudioManager::PlaySfx(SfxType::UiMove);
                    } else {
                        AudioManager::PlaySfx(SfxType::HazardBuzz);
                    }
                }
            }
        }

        // Action 1 (F / K / Cross) OR P1 Left-Click inside floor grid: Place OR Pick Up!
        bool confirm = pi.action1Pressed || (i == 0 && mouseInFloor && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
        if (confirm) {
            activeCatalogOwner_ = i;
            if (dc.carrying) {
                if (home::PlaceFurniture(room, currentRoom_, dc.carryId, dc.gx, dc.gy,
                                         dc.carryRotation, dc.pickedItemIsOn) >= 0) {
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::UiConfirm);
                    Vector2 fxPos = vp.GridToWorldCenter(static_cast<float>(dc.gx), static_cast<float>(dc.gy));
                    particles_.EmitBurst(fxPos, Palette::UI_GOLD, 12, 35.0f, 130.0f, 3.0f, 6.5f, 0.45f, ParticleShape::Star);
                    // Keep carrying if placing from catalog so players can place multiple chairs easily,
                    // release if moving an existing item from the room!
                    if (dc.carryingFromRoom) {
                        dc.carrying = false;
                        dc.carryingFromRoom = false;
                    }
                } else {
                    AudioManager::PlaySfx(SfxType::HazardBuzz);
                    ShowToast("Area terhalang atau menutupi pintu!", Palette::UI_RED, 1.5f);
                }
            } else {
                // Pick up existing furniture under cursor to move it!
                int idx = home::FindTopFurnitureAt(room, dc.gx, dc.gy, true);
                if (idx >= 0) {
                    const auto item = room.items[static_cast<size_t>(idx)];
                    dc.carrying = true;
                    dc.carryingFromRoom = true;
                    dc.carryId = item.id;
                    dc.carryRotation = item.rotation;
                    dc.pickedItemOriginalX = item.gridX;
                    dc.pickedItemOriginalY = item.gridY;
                    dc.pickedItemOriginalRot = item.rotation;
                    dc.pickedItemIsOn = item.isOn;
                    home::RemoveFurniture(room, idx);
                    AudioManager::PlaySfx(SfxType::Hop);
                }
            }
        }

        // Action 2 (G / L / Circle): Cancel carry OR remove item under cursor!
        if (pi.action2Pressed) {
            if (dc.carrying) {
                dc.carrying = false;
                dc.carryingFromRoom = false;
                homeData.hasCustomLayout = true;
                SaveManager::Save();
                AudioManager::PlaySfx(SfxType::UiBack);
            } else {
                int idx = home::FindTopFurnitureAt(room, dc.gx, dc.gy, true);
                if (idx >= 0) {
                    home::RemoveFurniture(room, idx);
                    homeData.hasCustomLayout = true;
                    SaveManager::Save();
                    AudioManager::PlaySfx(SfxType::UiBack);
                    ShowToast("Furnitur disimpan ke Katalog!", Palette::UI_GOLD, 1.5f);
                }
            }
        }
    }
}

void RumahScene::TriggerCelebrate(int idx, Vector2 burstPos, bool bigGold) {
    players_[idx].hopVel = bigGold ? 290.0f : 220.0f;
    players_[idx].emoteTimer = bigGold ? 1.15f : 0.65f;
    Color col = (idx == 0) ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    particles_.EmitBurst(burstPos, Palette::UI_GOLD, bigGold ? 24 : 10, 50.0f, bigGold ? 220.0f : 150.0f,
                         3.5f, bigGold ? 8.5f : 7.0f, bigGold ? 0.72f : 0.45f, ParticleShape::Star);
    particles_.EmitRing(burstPos, bigGold ? Palette::UI_GOLD : col, 12.0f, bigGold ? 76.0f : 52.0f, 0.38f);
}

bool RumahScene::TryBuyCurrentLockedItem(int idx, Vector2 burstPos) {
    PlayerId pid = static_cast<PlayerId>(idx);
    const auto& lo = CustomizationStore::Get(pid);
    const auto& save = SaveManager::Get();
    int row = players_[idx].selectedRow;

    uint32_t shopBit = 0u;
    int cost = 0;
    const char* itemName = nullptr;

    if (row == 0 && !CustomizationStore::IsHeadwearUnlocked(lo.headwear, save.trophyMask, save.shopUnlockedMask)) {
        shopBit = CustomizationStore::GetHeadwearShopBit(lo.headwear);
        cost = CustomizationStore::GetHeadwearStarCost(lo.headwear);
        itemName = CustomizationStore::GetHeadwearName(pid, lo.headwear);
    } else if (row == 1 && !CustomizationStore::IsOutfitUnlocked(lo.outfit, save.trophyMask, save.shopUnlockedMask)) {
        shopBit = CustomizationStore::GetOutfitShopBit(lo.outfit);
        cost = CustomizationStore::GetOutfitStarCost(lo.outfit);
        itemName = CustomizationStore::GetOutfitName(pid, lo.outfit);
    } else {
        return false;
    }

    if (shopBit == 0u || cost <= 0) return false;

    if (SaveManager::SpendPlaygroundStars(cost, shopBit)) {
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::LevelClear);
        TriggerCelebrate(idx, burstPos, true);
        ShowToast(std::string("TERBUKA! ") + itemName + " (-" + std::to_string(cost) + " Bintang)", Palette::UI_GREEN, 2.6f);
        return true;
    }

    AudioManager::PlaySfx(SfxType::HazardBuzz);
    ShowToast("Bintang belum cukup! Butuh " + std::to_string(cost) + " Bintang Taman.", Palette::UI_RED, 2.2f);
    return true;
}

void RumahScene::UpdateWardrobeMode(float dt, const InputManager& input, SceneManager& manager) {
    (void)manager;
    trailPreviewTimer_ -= dt;
    if (trailPreviewTimer_ <= 0.0f) {
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Tupi, {326.0f, 386.0f}, visualTime_);
        CharacterRenderer::EmitTrailParticle(particles_, PlayerId::Rara, {954.0f, 386.0f}, visualTime_);
        trailPreviewTimer_ = 0.16f;
    }

    auto exitWardrobeToHouse = [&]() {
        const auto& save = SaveManager::Get();
        CustomizationStore::SanitizeLockedItems(PlayerId::Tupi, save.trophyMask, save.shopUnlockedMask);
        CustomizationStore::SanitizeLockedItems(PlayerId::Rara, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiBack);
        mode_ = RumahMode::LiveInterior;
        inputGuard_ = 0.22f;
    };

    Rectangle backBtn{20.0f, 16.0f, 168.0f, 44.0f};
    if (input.IsAnyPausePressed() || input.IsAnyCancelPressed() || input.IsMouseClicked(backBtn)) {
        exitWardrobeToHouse();
        return;
    }

    Vector2 mPos = input.GetMouseVirtualPos();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(mPos, GetP1StageRect())) {
            draggingStage_ = 0;
            lastDragX_ = mPos.x;
        } else if (CheckCollisionPointRec(mPos, GetP2StageRect())) {
            draggingStage_ = 1;
            lastDragX_ = mPos.x;
        }
    }
    if (draggingStage_ >= 0) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float dx = mPos.x - lastDragX_;
            if (std::fabs(dx) > 0.5f) {
                players_[draggingStage_].yawRad += dx * 0.012f;
                players_[draggingStage_].userRotated = true;
                lastDragX_ = mPos.x;
            }
        } else {
            draggingStage_ = -1;
        }
    }

    UpdateWardrobePlayer(0, dt, input.GetState(PlayerId::Tupi), input, GetP1PanelRect(), GetP1StageRect());
    UpdateWardrobePlayer(1, dt, input.GetState(PlayerId::Rara), input, GetP2PanelRect(), GetP2StageRect());

    if (players_[0].ready && players_[1].ready) {
        exitWardrobeToHouse();
    }
}

void RumahScene::UpdateWardrobePlayer(int idx, float dt, const PlayerInputState& input,
                                      const InputManager& globalInput, Rectangle panel, Rectangle stageZone) {
    auto& wp = players_[idx];
    PlayerId pid = static_cast<PlayerId>(idx);
    const auto& save = SaveManager::Get();
    Vector2 burstPos{stageZone.x + stageZone.width * 0.5f, stageZone.y + stageZone.height * 0.55f};

    if (wp.hopHeight > 0.0f || wp.hopVel > 0.0f) {
        wp.hopHeight += wp.hopVel * dt;
        wp.hopVel -= 980.0f * dt;
        if (wp.hopHeight < 0.0f) {
            wp.hopHeight = 0.0f;
            wp.hopVel = 0.0f;
        }
    }
    wp.emoteTimer = std::max(0.0f, wp.emoteTimer - dt);

    float rotDir = 0.0f;
    if (idx == 0) {
        if (IsKeyDown(KEY_Q) || input.l1Down) rotDir -= 1.0f;
        if (IsKeyDown(KEY_E) || input.r1Down) rotDir += 1.0f;
    } else {
        if (IsKeyDown(KEY_U) || input.l1Down) rotDir -= 1.0f;
        if (IsKeyDown(KEY_O) || input.r1Down) rotDir += 1.0f;
    }

    float pedCx = stageZone.x + stageZone.width * 0.5f;
    Rectangle rotLeftBtn{pedCx - 178.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    Rectangle rotRightBtn{pedCx + 102.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && globalInput.IsMouseHovered(rotLeftBtn)) rotDir -= 1.0f;
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && globalInput.IsMouseHovered(rotRightBtn)) rotDir += 1.0f;

    if (std::fabs(rotDir) > 0.01f) {
        wp.yawRad += rotDir * 2.35f * dt;
        wp.userRotated = true;
    } else if (!wp.userRotated) {
        float baseYaw = (idx == 0) ? kDefaultTupiYaw : kDefaultRaraYaw;
        wp.yawRad = baseYaw + std::sin(visualTime_ * 0.95f + idx * 1.4f) * 0.22f;
    }

    constexpr int rowCount = 5;
    int prevRow = wp.selectedRow;
    if (input.upPressed) {
        wp.selectedRow = (wp.selectedRow + rowCount - 1) % rowCount;
        wp.ready = false;
    }
    if (input.downPressed) {
        wp.selectedRow = (wp.selectedRow + 1) % rowCount;
        wp.ready = false;
    }

    auto cycleRow = [&](int row, int delta) {
        wp.ready = false;
        if (row == 0)      CustomizationStore::CycleHeadwear(pid, delta);
        else if (row == 1) CustomizationStore::CycleOutfit(pid, delta);
        else if (row == 2) CustomizationStore::CycleAccessory(pid, delta);
        else if (row == 3) CustomizationStore::CycleTrail(pid, delta);
        else return;
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::Hop);
        TriggerCelebrate(idx, burstPos, false);
    };

    if (input.leftPressed) cycleRow(wp.selectedRow, -1);
    if (input.rightPressed) cycleRow(wp.selectedRow, +1);

    if (input.action1Pressed) {
        if (wp.selectedRow == 4) {
            CustomizationStore::SanitizeLockedItems(pid, save.trophyMask, save.shopUnlockedMask);
            SaveManager::SyncCustomizationAndSave();
            wp.ready = !wp.ready;
            AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
            if (wp.ready) TriggerCelebrate(idx, burstPos, true);
        } else if (!TryBuyCurrentLockedItem(idx, burstPos)) {
            cycleRow(wp.selectedRow, +1);
        }
    }

    if (input.action2Pressed) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, burstPos, false);
    }

    float rowY0 = panel.y + 12.0f;
    for (int r = 0; r < 4; ++r) {
        Rectangle rowRect{panel.x + 14.0f, rowY0 + r * 44.0f, panel.width - 28.0f, 38.0f};
        Rectangle buyBtn{rowRect.x + rowRect.width - 142.0f, rowRect.y + 5.0f, 134.0f, 28.0f};
        if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(rowRect)) wp.selectedRow = r;
        if (globalInput.IsMouseClicked(buyBtn)) {
            wp.selectedRow = r;
            if (TryBuyCurrentLockedItem(idx, burstPos)) continue;
        }
        if (globalInput.IsMouseClicked(rowRect)) {
            wp.selectedRow = r;
            int dir = (globalInput.GetMouseVirtualPos().x < rowRect.x + rowRect.width * 0.45f) ? -1 : +1;
            cycleRow(r, dir);
        }
    }

    Rectangle randBtn{panel.x + 14.0f, panel.y + 190.0f, 178.0f, 38.0f};
    if (globalInput.IsMouseClicked(randBtn)) {
        wp.ready = false;
        CustomizationStore::Randomize(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        AudioManager::PlaySfx(SfxType::UiConfirm);
        TriggerCelebrate(idx, burstPos, false);
    }

    Rectangle readyBtn{panel.x + 202.0f, panel.y + 190.0f, panel.width - 216.0f, 38.0f};
    if (globalInput.IsMouseMoved() && globalInput.IsMouseHovered(readyBtn)) wp.selectedRow = 4;
    if (globalInput.IsMouseClicked(readyBtn)) {
        wp.selectedRow = 4;
        CustomizationStore::SanitizeLockedItems(pid, save.trophyMask, save.shopUnlockedMask);
        SaveManager::SyncCustomizationAndSave();
        wp.ready = !wp.ready;
        AudioManager::PlaySfx(wp.ready ? SfxType::UiConfirm : SfxType::UiBack);
        if (wp.ready) TriggerCelebrate(idx, burstPos, true);
    }

    if (wp.selectedRow != prevRow) AudioManager::PlaySfx(SfxType::UiMove);
}

void RumahScene::Draw3D(const InputManager& input) const {
    (void)input;
    if (mode_ != RumahMode::Wardrobe3D || !turntable3d_) return;
    turntable3d_->DrawWardrobeTurntable3D(
        players_[0].yawRad, players_[1].yawRad,
        players_[0].hopHeight, players_[1].hopHeight,
        players_[0].emoteTimer, players_[1].emoteTimer,
        visualTime_,
        players_[0].ready, players_[1].ready);
}

void RumahScene::Draw(const InputManager& input) const {
    if (mode_ == RumahMode::Wardrobe3D) {
        DrawWardrobeOverlay(input);
        return;
    }

    const bool decorateMode = (mode_ == RumahMode::Decorate);
    const auto vp = home::HomeInteriorRenderer::GetViewport(decorateMode);
    const auto& room = SaveManager::Get().homeDecor.rooms[static_cast<size_t>(currentRoom_)];

    std::array<home::RoomAvatarRender, PLAYER_COUNT> avRender{};
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        avRender[i].id = static_cast<PlayerId>(i);
        avRender[i].visual.pos = avatars_[i].pos;
        avRender[i].visual.facing = avatars_[i].facing;
        avRender[i].visual.walkPhase = avatars_[i].walkPhase;
        avRender[i].visual.isMoving = avatars_[i].isMoving;
        avRender[i].visual.hopHeight = avatars_[i].hopHeight;
        avRender[i].visual.emoteTimer = avatars_[i].emoteTimer;
        avRender[i].visual.scale = 0.88f;
        avRender[i].visual.showNameTag = true;
        avRender[i].sitting = avatars_[i].sitting;
        avRender[i].sleeping = avatars_[i].sleeping;
        avRender[i].emoteBubbleTimer = avatars_[i].bubbleTimer;
        avRender[i].emoteBubbleText = avatars_[i].bubbleText;
    }

    std::array<home::DecorCursorRender, PLAYER_COUNT> curRender{};
    for (int i = 0; i < PLAYER_COUNT; ++i) {
        curRender[i].active = decorateMode;
        curRender[i].id = static_cast<PlayerId>(i);
        curRender[i].gx = decorCursors_[i].gx;
        curRender[i].gy = decorCursors_[i].gy;
        curRender[i].carryingItem = decorCursors_[i].carrying;
        curRender[i].previewId = decorCursors_[i].carryId;
        curRender[i].previewRotation = decorCursors_[i].carryRotation;
        curRender[i].validPlacement = home::CanPlaceFurniture(room, currentRoom_, decorCursors_[i].carryId,
                                                              decorCursors_[i].gx, decorCursors_[i].gy,
                                                              decorCursors_[i].carryRotation, -1);
    }

    home::HomeInteriorRenderer::DrawRoom(
        currentRoom_, room, vp, worldEnv_.GetSnapshot(),
        avRender, decorateMode, curRender,
        avatars_[0].nearbyItemIdx, avatars_[1].nearbyItemIdx,
        SaveManager::CountUnlockedTrophies(), visualTime_);

    particles_.Draw();

    if (roomFadeAlpha_ > 0.01f) {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, ColorAlpha({24, 18, 14, 255}, roomFadeAlpha_));
    }

    DrawInteriorHud(input);

    if (decorateMode) {
        DrawDecorateDrawer(input);
    } else {
        // Bottom 2P Cozy Interaction Prompt Strip (y = 636..710, zero overlap with dollhouse!)
        Rectangle bar{22.0f, 636.0f, 1236.0f, 70.0f};
        UIHelper::DrawPanel(bar, ColorAlpha({32, 26, 22, 255}, 0.94f), Color{186, 134, 84, 255}, 0.22f, 2.4f);

        // P1 Status Pill
        Rectangle p1Box{34.0f, 646.0f, 366.0f, 50.0f};
        UIHelper::DrawPanel(p1Box, ColorAlpha({52, 34, 24, 255}, 0.95f), Palette::TUPI_PRIMARY, 0.25f, 2.0f);
        const char* p1Text = avatars_[0].sitting  ? "Tupi sedang duduk santai (Gerak/F: Berdiri)"
                           : avatars_[0].sleeping ? "Tupi sedang tidur nyenyak Zzz..."
                           : !avatars_[0].nearbyPrompt.empty() ? avatars_[0].nearbyPrompt.c_str()
                                                               : "P1 Tupi: WASD Jalan | F Interaksi | G Dekor";
        UIHelper::DrawOutlinedText("P1 TUPI", static_cast<int>(p1Box.x + 12.0f), static_cast<int>(p1Box.y + 6.0f), 12, Palette::TUPI_PRIMARY, Palette::INK, 1);
        UIHelper::DrawTextSmooth(p1Text, static_cast<int>(p1Box.x + 12.0f), static_cast<int>(p1Box.y + 24.0f), 14, WHITE);

        // Center Happy Home Tip
        const auto hha = home::ComputeHappyHomeScore(SaveManager::Get().homeDecor);
        UIHelper::DrawCenteredText(hha.nextTip.c_str(), SCREEN_WIDTH / 2, 650, 13, Color{255, 232, 168, 255});
        UIHelper::DrawCenteredText("Pintu samping: Pindah ruang | Lemari 3D: Ganti kostum",
                                   SCREEN_WIDTH / 2, 672, 12, Palette::UI_MUTED);

        // P2 Status Pill
        Rectangle p2Box{880.0f, 646.0f, 366.0f, 50.0f};
        UIHelper::DrawPanel(p2Box, ColorAlpha({52, 28, 42, 255}, 0.95f), Palette::RARA_PRIMARY, 0.25f, 2.0f);
        const char* p2Text = avatars_[1].sitting  ? "Rara sedang duduk santai (Gerak/K: Berdiri)"
                           : avatars_[1].sleeping ? "Rara sedang tidur nyenyak Zzz..."
                           : !avatars_[1].nearbyPrompt.empty() ? avatars_[1].nearbyPrompt.c_str()
                                                               : "P2 Rara: Panah Jalan | K Interaksi | L Dekor";
        UIHelper::DrawOutlinedText("P2 RARA", static_cast<int>(p2Box.x + 12.0f), static_cast<int>(p2Box.y + 6.0f), 12, Palette::RARA_PRIMARY, Palette::INK, 1);
        UIHelper::DrawTextSmooth(p2Text, static_cast<int>(p2Box.x + 12.0f), static_cast<int>(p2Box.y + 24.0f), 14, WHITE);
    }

    // Toast notification
    if (toastTimer_ > 0.0f && !toastText_.empty()) {
        float a = std::min(1.0f, toastTimer_ * 1.8f);
        Rectangle tBox{SCREEN_WIDTH * 0.5f - 250.0f, 62.0f, 500.0f, 36.0f};
        DrawRectangleRounded(tBox, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.94f * a));
        DrawRectangleRoundedLinesEx(tBox, 0.45f, 8, 2.4f, ColorAlpha(toastColor_, a));
        UIHelper::DrawCenteredOutlinedText(toastText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(tBox.y + 8.0f),
                                           15, ColorAlpha(toastColor_, a), ColorAlpha(Palette::INK, a), 1);
    }
}

void RumahScene::DrawInteriorHud(const InputManager& input) const {
    const bool decorateMode = (mode_ == RumahMode::Decorate);
    const auto& save = SaveManager::Get();
    const auto hha = home::ComputeHappyHomeScore(save.homeDecor);

    // Subtle dark wooden top bar frame
    DrawRectangle(0, 0, SCREEN_WIDTH, 60, Color{34, 24, 18, 232});
    DrawLineEx({0.0f, 60.0f}, {static_cast<float>(SCREEN_WIDTH), 60.0f}, 2.4f, Color{154, 106, 66, 255});

    // 1. Back to Alun-Alun button
    Rectangle backR = GetBackHubBtnRect();
    bool hBack = input.IsMouseHovered(backR);
    UIHelper::DrawGlossyRect(backR, hBack ? Color{248, 152, 68, 255} : Color{216, 114, 48, 255},
                             Color{166, 76, 26, 255}, hBack ? Palette::UI_GOLD : WHITE, 0.36f, 2.0f);
    UIHelper::DrawCenteredOutlinedText("< Alun-Alun", static_cast<int>(backR.x + backR.width * 0.5f),
                                       static_cast<int>(backR.y + 11.0f), 15, WHITE, Palette::INK, 1);

    // 2. 3 Room Switcher Tabs
    for (int r = 0; r < home::ROOM_COUNT; ++r) {
        Rectangle tabR = GetRoomTabRect(r);
        bool active = (static_cast<int>(currentRoom_) == r);
        bool hov = input.IsMouseHovered(tabR);
        Color top = active ? Color{236, 184, 72, 255} : (hov ? Color{96, 72, 52, 255} : Color{62, 46, 36, 255});
        Color bot = active ? Color{186, 128, 36, 255} : Color{42, 32, 24, 255};
        UIHelper::DrawGlossyRect(tabR, top, bot, active ? WHITE : Color{162, 126, 86, 200}, 0.32f, active ? 2.2f : 1.5f);
        UIHelper::DrawCenteredOutlinedText(home::GetRoomName(static_cast<home::RoomId>(r)),
                                           static_cast<int>(tabR.x + tabR.width * 0.5f),
                                           static_cast<int>(tabR.y + 12.0f), 13,
                                           active ? WHITE : Color{238, 224, 202, 255}, Palette::INK, 1);
    }

    // 3. Happy Home Score & Rank Badge
    Rectangle hhaR = GetHappyBadgeRect();
    UIHelper::DrawPanel(hhaR, Color{48, 38, 28, 255}, Palette::UI_GOLD, 0.34f, 2.0f);
    char hhaTxt[48];
    std::snprintf(hhaTxt, sizeof(hhaTxt), "Happy Home %s | %d", hha.rank, hha.totalScore);
    UIHelper::DrawCenteredOutlinedText(hhaTxt, static_cast<int>(hhaR.x + hhaR.width * 0.5f),
                                       static_cast<int>(hhaR.y + 11.0f), 14, Palette::UI_GOLD, Palette::INK, 1);

    // 4. Bintang Taman Currency Pill
    Rectangle starR = GetStarBadgeInteriorRect();
    UIHelper::DrawPanel(starR, Color{44, 34, 18, 255}, Palette::UI_GOLD, 0.34f, 2.0f);
    UIHelper::DrawComicStarburst({starR.x + 22.0f, starR.y + 21.0f}, 5.5f, 11.5f, 5, -18.0f, Palette::UI_GOLD, Palette::INK);
    char starTxt[32];
    std::snprintf(starTxt, sizeof(starTxt), "Bintang: %d", save.playgroundStars);
    UIHelper::DrawOutlinedText(starTxt, static_cast<int>(starR.x + 40.0f), static_cast<int>(starR.y + 11.0f),
                               15, Palette::UI_GOLD, Palette::INK, 1);

    // 5. Mode Dekorasi / Selesai Dekor Toggle
    Rectangle modeR = GetModeToggleBtnRect();
    bool hMode = input.IsMouseHovered(modeR);
    Color mTop = decorateMode ? (hMode ? Color{96, 226, 126, 255} : Color{56, 186, 88, 255})
                              : (hMode ? Color{82, 198, 232, 255} : Color{44, 154, 196, 255});
    Color mBot = decorateMode ? Color{34, 134, 58, 255} : Color{28, 108, 146, 255};
    UIHelper::DrawGlossyRect(modeR, mTop, mBot, hMode ? Palette::UI_GOLD : WHITE, 0.36f, 2.2f);
    UIHelper::DrawCenteredOutlinedText(decorateMode ? "Selesai Dekor" : "Mode Dekorasi",
                                       static_cast<int>(modeR.x + modeR.width * 0.5f),
                                       static_cast<int>(modeR.y + 11.0f), 15, WHITE, Palette::INK, 1);

    // 6. Lemari Kostum 3D Shortcut
    Rectangle wardR = GetWardrobeShortcutRect();
    bool hWard = input.IsMouseHovered(wardR);
    UIHelper::DrawGlossyRect(wardR, hWard ? Color{252, 132, 178, 255} : Color{226, 92, 146, 255},
                             Color{164, 52, 102, 255}, hWard ? Palette::UI_GOLD : WHITE, 0.36f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("Lemari Kostum 3D", static_cast<int>(wardR.x + wardR.width * 0.5f),
                                       static_cast<int>(wardR.y + 11.0f), 14, WHITE, Palette::INK, 1);
}

void RumahScene::DrawDecorateDrawer(const InputManager& input) const {
    const auto& save = SaveManager::Get();
    const auto& homeData = save.homeDecor;
    const auto& room = homeData.rooms[static_cast<size_t>(currentRoom_)];

    Rectangle drawer = GetDrawerRect();
    UIHelper::DrawPanel(drawer, Color{34, 28, 24, 248}, Color{212, 162, 102, 255}, 0.08f, 2.6f);

    // 1. Category Tabs (Furnitur / Wallpaper / Lantai)
    const char* tabNames[3] = {"Furnitur (28)", "Wallpaper (6)", "Lantai (6)"};
    for (int t = 0; t < 3; ++t) {
        Rectangle tr = GetCatTabRect(t);
        bool active = (catalogTab_ == t);
        bool hov = input.IsMouseHovered(tr);
        UIHelper::DrawGlossyRect(tr, active ? Color{234, 178, 62, 255} : (hov ? Color{88, 72, 58, 255} : Color{56, 46, 38, 255}),
                                 active ? Color{186, 126, 32, 255} : Color{38, 30, 26, 255},
                                 active ? WHITE : Color{168, 134, 96, 180}, 0.34f, active ? 2.0f : 1.4f);
        UIHelper::DrawCenteredOutlinedText(tabNames[t], static_cast<int>(tr.x + tr.width * 0.5f),
                                           static_cast<int>(tr.y + 8.0f), 13, WHITE, Palette::INK, 1);
    }

    // 2. Quick Decor Tool Buttons (Putar / Hapus / Reset)
    auto drawToolBtn = [&](Rectangle r, const char* txt, Color top, Color bot) {
        bool hov = input.IsMouseHovered(r);
        UIHelper::DrawGlossyRect(r, hov ? Color{252, 198, 86, 255} : top, bot, hov ? WHITE : Color{214, 176, 126, 200}, 0.34f, 1.6f);
        UIHelper::DrawCenteredOutlinedText(txt, static_cast<int>(r.x + r.width * 0.5f),
                                           static_cast<int>(r.y + 8.0f), 12, WHITE, Palette::INK, 1);
    };
    drawToolBtn(GetRotateBtnRect(), "Putar [Q/E]", Color{76, 136, 196, 255}, Color{48, 94, 148, 255});
    drawToolBtn(GetRemoveBtnRect(), "Simpan [G/L]", Color{186, 86, 76, 255}, Color{134, 52, 46, 255});
    drawToolBtn(GetResetRoomBtnRect(), "Reset Ruang", Color{118, 88, 64, 255}, Color{78, 56, 38, 255});

    // 3. Pagination Controls
    int totalPages = GetTotalPagesForTab(catalogTab_);
    drawToolBtn(GetPrevPageBtnRect(), "<", Color{84, 68, 54, 255}, Color{52, 40, 32, 255});
    char pageTxt[24];
    std::snprintf(pageTxt, sizeof(pageTxt), "Hal %d/%d", catalogPage_ + 1, totalPages);
    UIHelper::DrawCenteredOutlinedText(pageTxt, 1148, 528, 13, Palette::UI_GOLD, Palette::INK, 1);
    drawToolBtn(GetNextPageBtnRect(), ">", Color{84, 68, 54, 255}, Color{52, 40, 32, 255});

    // 4. 7 Illustrated Catalog Cards!
    int count = GetCatalogCountForTab(catalogTab_);
    int startIdx = catalogPage_ * kCardsPerPage;
    for (int slot = 0; slot < kCardsPerPage; ++slot) {
        int idIdx = startIdx + slot;
        if (idIdx >= count) break;
        Rectangle card = GetCatalogCardRect(slot);
        bool hov = input.IsMouseHovered(card);
        Rectangle thumb{card.x + 8.0f, card.y + 6.0f, card.width - 16.0f, 56.0f};

        bool unlocked = true;
        bool equipped = false;
        int cost = 0;
        const char* itemName = "";
        char sizeTag[12] = "";

        if (catalogTab_ == 0) {
            home::FurnitureId fid = static_cast<home::FurnitureId>(idIdx);
            const auto& def = home::GetFurnitureDef(fid);
            unlocked = home::IsFurnitureUnlocked(fid, homeData.furnitureUnlockedMask);
            equipped = (decorCursors_[0].carrying && decorCursors_[0].carryId == fid) ||
                       (decorCursors_[1].carrying && decorCursors_[1].carryId == fid);
            cost = def.starCost;
            itemName = def.name;
            std::snprintf(sizeTag, sizeof(sizeTag), "%dx%d", def.baseW, def.baseH);
        } else if (catalogTab_ == 1) {
            home::WallpaperId wid = static_cast<home::WallpaperId>(idIdx);
            const auto& def = home::GetWallpaperDef(wid);
            unlocked = home::IsWallpaperUnlocked(wid, homeData.themeUnlockedMask);
            equipped = (room.wallpaper == wid);
            cost = def.starCost;
            itemName = def.name;
        } else {
            home::FlooringId flid = static_cast<home::FlooringId>(idIdx);
            const auto& def = home::GetFlooringDef(flid);
            unlocked = home::IsFlooringUnlocked(flid, homeData.themeUnlockedMask);
            equipped = (room.flooring == flid);
            cost = def.starCost;
            itemName = def.name;
        }

        Color border = equipped ? Palette::UI_GOLD : (hov ? WHITE : (unlocked ? Color{156, 128, 96, 220} : Color{128, 86, 86, 220}));
        Color bg = equipped ? Color{76, 62, 42, 255} : (hov ? Color{68, 56, 48, 255} : Color{48, 40, 36, 255});
        UIHelper::DrawPanel(card, bg, border, 0.14f, (equipped || hov) ? 2.4f : 1.6f);

        if (catalogTab_ == 0) {
            home::HomeInteriorRenderer::DrawFurnitureThumbnail(static_cast<home::FurnitureId>(idIdx), thumb, visualTime_, unlocked);
            if (sizeTag[0] != '\0') {
                DrawRectangleRounded({thumb.x + thumb.width - 30.0f, thumb.y + 3.0f, 27.0f, 16.0f}, 0.4f, 4, Color{42, 32, 24, 210});
                UIHelper::DrawCenteredText(sizeTag, static_cast<int>(thumb.x + thumb.width - 16.5f), static_cast<int>(thumb.y + 4.5f), 10, Color{255, 236, 184, 255});
            }
        } else if (catalogTab_ == 1) {
            home::HomeInteriorRenderer::DrawWallpaperSwatch(static_cast<home::WallpaperId>(idIdx), thumb);
        } else {
            home::HomeInteriorRenderer::DrawFlooringSwatch(static_cast<home::FlooringId>(idIdx), thumb);
        }

        UIHelper::DrawCenteredText(itemName, static_cast<int>(card.x + card.width * 0.5f), static_cast<int>(card.y + 67.0f), 12,
                                   unlocked ? WHITE : Color{226, 204, 188, 255});

        Rectangle pill{card.x + 12.0f, card.y + 85.0f, card.width - 24.0f, 22.0f};
        if (equipped) {
            UIHelper::DrawGlossyRect(pill, Color{238, 184, 54, 255}, Color{186, 128, 28, 255}, WHITE, 0.45f, 1.4f);
            UIHelper::DrawCenteredOutlinedText(catalogTab_ == 0 ? "DIPEGANG" : "TERPASANG",
                                               static_cast<int>(pill.x + pill.width * 0.5f),
                                               static_cast<int>(pill.y + 4.0f), 11, WHITE, Palette::INK, 1);
        } else if (unlocked) {
            UIHelper::DrawGlossyRect(pill, Color{64, 182, 92, 255}, Color{38, 134, 62, 255}, Color{206, 248, 214, 220}, 0.45f, 1.4f);
            UIHelper::DrawCenteredOutlinedText(catalogTab_ == 0 ? "TARUH" : "PAKAI",
                                               static_cast<int>(pill.x + pill.width * 0.5f),
                                               static_cast<int>(pill.y + 4.0f), 11, WHITE, Palette::INK, 1);
        } else {
            bool canBuy = (save.playgroundStars >= cost);
            UIHelper::DrawGlossyRect(pill, canBuy ? Color{228, 168, 42, 255} : Color{112, 74, 52, 255},
                                     canBuy ? Color{176, 114, 22, 255} : Color{76, 48, 36, 255},
                                     Palette::UI_GOLD, 0.45f, 1.4f);
            char costTxt[28];
            std::snprintf(costTxt, sizeof(costTxt), "BELI %d BINTANG", cost);
            UIHelper::DrawCenteredOutlinedText(costTxt, static_cast<int>(pill.x + pill.width * 0.5f),
                                               static_cast<int>(pill.y + 4.0f), 10, WHITE, Palette::INK, 1);
        }
    }

    // 5. Micro controls hint along bottom of drawer
    UIHelper::DrawCenteredText("P1: WASD/Mouse Kursor | F/Klik Taruh & Angkat | Q/E/Klik Kanan Putar | G Simpan   ||   P2: Panah + K/L + U/O   ||   Angka 1-7: Pilih Kartu",
                               SCREEN_WIDTH / 2, 684, 12, Color{228, 214, 192, 255});
}

void RumahScene::DrawWardrobeOverlay(const InputManager& input) const {
    if (!turntable3d_) {
        DrawCozyFallbackInterior();
    }

    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, 86, ColorAlpha({46, 30, 18, 255}, 0.56f), ColorAlpha({46, 30, 18, 255}, 0.0f));

    Rectangle backBtn{20.0f, 16.0f, 168.0f, 44.0f};
    bool backHover = input.IsMouseHovered(backBtn);
    UIHelper::DrawGlossyRect(backBtn,
                             backHover ? Color{255, 168, 72, 255} : Color{234, 128, 52, 255},
                             backHover ? Color{212, 108, 34, 255} : Color{186, 86, 28, 255},
                             backHover ? Palette::UI_GOLD : WHITE, 0.38f, 2.2f);
    UIHelper::DrawCenteredOutlinedText("< KE RUMAH", static_cast<int>(backBtn.x + backBtn.width * 0.5f),
                                       static_cast<int>(backBtn.y + 12.0f), 16, WHITE, Palette::INK, 1);

    Rectangle header{272.0f, 8.0f, 566.0f, 66.0f};
    UIHelper::DrawWoodBanner(header, 0.24f);
    UIHelper::DrawCenteredOutlinedText("LEMARI KOSTUM 3D", static_cast<int>(header.x + header.width * 0.5f),
                                       14, 30, Palette::UI_GOLD, {62, 32, 16, 255}, 3);
    UIHelper::DrawCenteredOutlinedText("Putar 360 Derajat & Beli Kostum dengan Bintang Taman!",
                                       static_cast<int>(header.x + header.width * 0.5f),
                                       49, 13, {255, 240, 206, 255}, Palette::INK, 1);

    const auto& save = SaveManager::Get();
    Rectangle starBadge{854.0f, 16.0f, 212.0f, 44.0f};
    UIHelper::DrawPanel(starBadge, ColorAlpha({44, 34, 18, 255}, 0.94f), Palette::UI_GOLD, 0.38f, 2.4f);
    UIHelper::DrawComicStarburst({starBadge.x + 26.0f, starBadge.y + 22.0f}, 6.5f, 13.5f, 5, -18.0f, Palette::UI_GOLD, Palette::INK);
    char starTxt[36];
    std::snprintf(starTxt, sizeof(starTxt), "Bintang: %d", save.playgroundStars);
    UIHelper::DrawOutlinedText(starTxt, static_cast<int>(starBadge.x + 48.0f), static_cast<int>(starBadge.y + 12.0f),
                               17, Palette::UI_GOLD, Palette::INK, 1);

    Rectangle trophyBadge{1076.0f, 16.0f, 184.0f, 44.0f};
    UIHelper::DrawPanel(trophyBadge, ColorAlpha(Palette::UI_PANEL, 0.94f), Palette::TUPI_SECONDARY, 0.38f, 2.2f);
    UIHelper::DrawTrophyIcon({trophyBadge.x + 24.0f, trophyBadge.y + 22.0f}, 0.68f, Palette::UI_GOLD);
    char trTxt[32];
    std::snprintf(trTxt, sizeof(trTxt), "Trofi: %d / %d", SaveManager::CountUnlockedTrophies(),
                  static_cast<int>(TrophyId::Count));
    UIHelper::DrawOutlinedText(trTxt, static_cast<int>(trophyBadge.x + 46.0f), static_cast<int>(trophyBadge.y + 12.0f),
                               16, WHITE, Palette::INK, 1);

    DrawWardrobePanel(0, GetP1PanelRect(), GetP1StageRect(), input.GetState(PlayerId::Tupi), input);
    DrawWardrobePanel(1, GetP2PanelRect(), GetP2StageRect(), input.GetState(PlayerId::Rara), input);

    particles_.Draw();

    if (toastTimer_ > 0.0f && !toastText_.empty()) {
        float a = std::min(1.0f, toastTimer_ * 1.8f);
        Rectangle tBox{SCREEN_WIDTH * 0.5f - 230.0f, 92.0f, 460.0f, 40.0f};
        DrawRectangleRounded(tBox, 0.45f, 8, ColorAlpha(Palette::UI_PANEL, 0.94f * a));
        DrawRectangleRoundedLinesEx(tBox, 0.45f, 8, 2.6f, ColorAlpha(toastColor_, a));
        UIHelper::DrawCenteredOutlinedText(toastText_.c_str(), SCREEN_WIDTH / 2, static_cast<int>(tBox.y + 9.0f),
                                           16, ColorAlpha(toastColor_, a), ColorAlpha(Palette::INK, a), 1);
    }

    DrawRectangle(0, SCREEN_HEIGHT - 44, SCREEN_WIDTH, 44, Color{28, 24, 22, 244});
    DrawLineEx({0.0f, static_cast<float>(SCREEN_HEIGHT - 44)}, {static_cast<float>(SCREEN_WIDTH), static_cast<float>(SCREEN_HEIGHT - 44)}, 2.0f, Palette::INK);
    UIHelper::DrawCenteredText("P1: W/S Pilih | A/D Ganti | Q/E Putar 360 | F Beli/Siap   ||   P2: Panah Pilih/Ganti | U/O Putar 360 | K Beli/Siap   ||   Drag Mouse: Putar",
                               SCREEN_WIDTH / 2, SCREEN_HEIGHT - 29, 13, Palette::UI_TEXT);
}

void RumahScene::DrawCozyFallbackInterior() const {
    ClearBackground({248, 232, 206, 255});
    for (int x = 0; x < SCREEN_WIDTH; x += 48) {
        DrawRectangle(x, 0, 24, SCREEN_HEIGHT, {242, 222, 192, 255});
    }
    DrawRectangle(0, 410, SCREEN_WIDTH, SCREEN_HEIGHT - 410, Palette::WOOD_LIGHT);
}

void RumahScene::DrawWardrobePanel(int idx, Rectangle panel, Rectangle stageZone,
                                   const PlayerInputState& input, const InputManager& globalInput) const {
    const bool isTupi = (idx == 0);
    const PlayerId pid = static_cast<PlayerId>(idx);
    const auto& wp = players_[idx];
    const auto& loadout = CustomizationStore::Get(pid);
    const auto& save = SaveManager::Get();
    const Color accent = isTupi ? Palette::TUPI_PRIMARY : Palette::RARA_PRIMARY;
    const Color accentDark = isTupi ? Palette::TUPI_DARK : Palette::RARA_DARK;

    Rectangle namePill{isTupi ? (stageZone.x + 12.0f) : (stageZone.x + stageZone.width - 196.0f),
                       stageZone.y + 10.0f, 184.0f, 32.0f};
    UIHelper::DrawGlossyRect(namePill, accent, accentDark, WHITE, 0.45f, 2.0f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "P1 TUPI (TUPAI)" : "P2 RARA (KELINCI)",
                                       static_cast<int>(namePill.x + namePill.width * 0.5f),
                                       static_cast<int>(namePill.y + 7.0f), 14, WHITE, Palette::INK, 1);

    float pedCx = stageZone.x + stageZone.width * 0.5f;
    Rectangle rotLeftBtn{pedCx - 178.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    Rectangle rotRightBtn{pedCx + 102.0f, stageZone.y + stageZone.height - 42.0f, 76.0f, 32.0f};
    bool hL = globalInput.IsMouseHovered(rotLeftBtn);
    bool hR = globalInput.IsMouseHovered(rotRightBtn);
    UIHelper::DrawGlossyRect(rotLeftBtn, hL ? Color{96, 118, 152, 240} : Color{44, 52, 70, 224},
                             Color{26, 32, 46, 224}, hL ? Palette::UI_GOLD : accent, 0.45f, 1.8f);
    UIHelper::DrawGlossyRect(rotRightBtn, hR ? Color{96, 118, 152, 240} : Color{44, 52, 70, 224},
                             Color{26, 32, 46, 224}, hR ? Palette::UI_GOLD : accent, 0.45f, 1.8f);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "< Q" : "< U", static_cast<int>(rotLeftBtn.x + 38.0f),
                                       static_cast<int>(rotLeftBtn.y + 7.0f), 14, WHITE, Palette::INK, 1);
    UIHelper::DrawCenteredOutlinedText(isTupi ? "E >" : "O >", static_cast<int>(rotRightBtn.x + 38.0f),
                                       static_cast<int>(rotRightBtn.y + 7.0f), 14, WHITE, Palette::INK, 1);

    bool hwLocked = !CustomizationStore::IsHeadwearUnlocked(loadout.headwear, save.trophyMask, save.shopUnlockedMask);
    bool outLocked = !CustomizationStore::IsOutfitUnlocked(loadout.outfit, save.trophyMask, save.shopUnlockedMask);
    if (hwLocked || outLocked) {
        Rectangle lockTag{isTupi ? (stageZone.x + 12.0f) : (stageZone.x + stageZone.width - 196.0f),
                          stageZone.y + 48.0f, 184.0f, 26.0f};
        DrawRectangleRounded(lockTag, 0.45f, 6, ColorAlpha({168, 42, 52, 255}, 0.92f));
        DrawRectangleRoundedLinesEx(lockTag, 0.45f, 6, 1.8f, Palette::UI_GOLD);
        UIHelper::DrawCenteredOutlinedText("PREVIEW TOKO BINTANG", static_cast<int>(lockTag.x + lockTag.width * 0.5f),
                                           static_cast<int>(lockTag.y + 6.0f), 11, Palette::UI_GOLD, Palette::INK, 1);
    }

    UIHelper::DrawPanel(panel, ColorAlpha({30, 34, 46, 255}, 0.95f), accent, 0.08f, 2.8f);

    const char* rowLabels[4] = {"TOPI & PITA", "KOSTUM / BAJU", "AKSESORIS", "EFEK JEJAK"};
    const char* rowValues[4] = {
        CustomizationStore::GetHeadwearName(pid, loadout.headwear),
        CustomizationStore::GetOutfitName(pid, loadout.outfit),
        CustomizationStore::GetAccessoryName(loadout.accessory),
        CustomizationStore::GetTrailName(pid, loadout.trail)
    };
    bool rowLocked[4] = {hwLocked, outLocked, false, false};
    int rowCosts[4] = {
        hwLocked ? CustomizationStore::GetHeadwearStarCost(loadout.headwear) : 0,
        outLocked ? CustomizationStore::GetOutfitStarCost(loadout.outfit) : 0,
        0, 0
    };
    const char* rowHints[4] = {
        hwLocked ? CustomizationStore::GetHeadwearUnlockHint(loadout.headwear) : "",
        outLocked ? CustomizationStore::GetOutfitUnlockHint(loadout.outfit) : "",
        "", ""
    };

    float rowY0 = panel.y + 12.0f;
    for (int r = 0; r < 4; ++r) {
        bool sel = (wp.selectedRow == r);
        Rectangle rowRect{panel.x + 14.0f, rowY0 + r * 44.0f, panel.width - 28.0f, 38.0f};
        Color bgTop = rowLocked[r] ? Color{76, 42, 54, 255} : (sel ? Color{66, 90, 132, 255} : Color{40, 50, 70, 255});
        Color bgBot = rowLocked[r] ? Color{52, 28, 38, 255} : (sel ? Color{46, 66, 102, 255} : Color{28, 36, 52, 255});
        Color rim = rowLocked[r] ? Palette::UI_GOLD : (sel ? Palette::UI_GOLD : ColorAlpha(WHITE, 0.18f));
        UIHelper::DrawGlossyRect(rowRect, bgTop, bgBot, rim, 0.28f, sel ? 2.4f : 1.4f);

        UIHelper::DrawTextSmooth(rowLabels[r], static_cast<int>(rowRect.x + 12.0f), static_cast<int>(rowRect.y + 12.0f),
                                 11, sel ? Palette::UI_GOLD : Palette::UI_MUTED);

        std::string valTxt = sel ? (std::string("< ") + rowValues[r] + " >") : rowValues[r];
        UIHelper::DrawOutlinedText(valTxt.c_str(), static_cast<int>(rowRect.x + 128.0f),
                                   static_cast<int>(rowRect.y + 10.0f), 16,
                                   rowLocked[r] ? Color{255, 224, 178, 255} : WHITE, Palette::INK, 1);

        if (rowLocked[r] && rowCosts[r] > 0) {
            bool canAfford = (save.playgroundStars >= rowCosts[r]);
            Rectangle buyBtn{rowRect.x + rowRect.width - 142.0f, rowRect.y + 5.0f, 134.0f, 28.0f};
            bool hBuy = globalInput.IsMouseHovered(buyBtn);
            Color bTop = canAfford ? (hBuy ? Color{92, 226, 118, 255} : Color{56, 186, 86, 255}) : Color{118, 86, 46, 255};
            Color bBot = canAfford ? Color{36, 136, 62, 255} : Color{82, 58, 32, 255};
            UIHelper::DrawGlossyRect(buyBtn, bTop, bBot, Palette::UI_GOLD, 0.45f, 1.8f);
            char buyTxt[32];
            std::snprintf(buyTxt, sizeof(buyTxt), "BELI %d BINTANG", rowCosts[r]);
            UIHelper::DrawCenteredOutlinedText(buyTxt, static_cast<int>(buyBtn.x + buyBtn.width * 0.5f),
                                               static_cast<int>(buyBtn.y + 7.0f), 11, WHITE, Palette::INK, 1);

            if (rowHints[r][0] != '\0') {
                int hw = UIHelper::MeasureTextSmooth(rowHints[r], 10);
                UIHelper::DrawTextSmooth(rowHints[r], static_cast<int>(buyBtn.x - hw - 8.0f),
                                         static_cast<int>(rowRect.y + 13.0f), 10, Palette::UI_GOLD);
            }
        }
    }

    const char* randHint = input.gamepadConnected ? "[Kotak] Acak Gaya" : (isTupi ? "G: Acak Gaya" : "L: Acak Gaya");
    Rectangle randBtn{panel.x + 14.0f, panel.y + 190.0f, 178.0f, 38.0f};
    bool hRand = globalInput.IsMouseHovered(randBtn);
    UIHelper::DrawGlossyRect(randBtn, hRand ? Color{255, 212, 82, 255} : Color{238, 176, 44, 255},
                             {194, 122, 22, 255}, WHITE, 0.40f, 1.8f);
    UIHelper::DrawCenteredOutlinedText(randHint, static_cast<int>(randBtn.x + randBtn.width * 0.5f),
                                       static_cast<int>(randBtn.y + 10.0f), 14, WHITE, Palette::INK, 1);

    Rectangle readyBtn{panel.x + 202.0f, panel.y + 190.0f, panel.width - 216.0f, 38.0f};
    const char* readyLbl = wp.ready ? "SIAP! (Menunggu Rekan)" : "SIAP & KEMBALI KE RUMAH";
    UIHelper::DrawMenuButton(readyBtn, readyLbl, wp.selectedRow == 4 || wp.ready,
                             wp.ready ? Palette::UI_GREEN : accent, visualTime_);
}

} // namespace trp
