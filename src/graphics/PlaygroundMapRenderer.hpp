#pragma once

#include "core/Constants.hpp"
#include "core/Scene.hpp"
#include "core/WorldEnvironment.hpp"
#include "graphics/CharacterRenderer.hpp"
#include "raylib.h"
#include <array>
#include <string>
#include <vector>

namespace trp {

constexpr int HUB_ATTRACTION_COUNT = 8;

struct AttractionRenderInfo {
    SceneType targetScene = SceneType::AduSapi;
    std::string title;
    std::string description;
    std::string statBadge;
    Vector2 center{0.0f, 0.0f};
    Vector2 signPos{0.0f, 0.0f};
    float sortY = 0.0f;
    float interactionRadius = 104.0f;
    Color accentColor{WHITE};
    float reactAmount = 0.0f;
    float activationTimer = 0.0f;
    bool p1Near = false;
    bool p2Near = false;
};

struct HubPlayerRenderInfo {
    PlayerId id = PlayerId::Tupi;
    CharacterVisualState visual{};
};

class PlaygroundMapRenderer {
public:
    PlaygroundMapRenderer();

    void BuildLayout(Rectangle playBounds);

    // Central Alun-Alun is completely open & freely walkable (no obstructive center pond/fountain collider!)
    Vector2 GetPondCenter() const { return pondCenter_; }
    float GetPondCollisionRadiusX() const { return 0.0f; }
    float GetPondCollisionRadiusY() const { return 0.0f; }

    Vector2 GetFountainCenter() const { return plazaCenter_; }
    float GetFountainCollisionRadiusX() const { return 0.0f; }
    float GetFountainCollisionRadiusY() const { return 0.0f; }

    // Legacy helpers retained for compatibility
    static float ComputeGoldenHourFactor(float daylightPhase);
    static const char* GetTimeOfDayLabel(float daylightPhase);

    // Layer 0 + Layer 1 + Layer 2: Seasonal meadow terrain, Alun-Alun promenade ring, open lawn, ground aprons
    void DrawGroundAndPaths(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions,
                            float time, const EnvironmentSnapshot& env) const;

    // Layer 3: Depth-sorted (Y-sorted) attractions, seasonal trees/bushes, benches, lamps, AND Tupi & Rara
    void DrawYSortedWorld(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions,
                          const std::array<HubPlayerRenderInfo, PLAYER_COUNT>& players,
                          float time, const EnvironmentSnapshot& env) const;

    // Layer 4: Butterflies, fireflies & silky crossfaded seasonal weather particles (rain, snow, petals, autumn leaves)
    void DrawAmbientLife(float time, const EnvironmentSnapshot& env) const;

    // Layer 4.5: Smooth Pagi/Siang/Sore/Malam lighting, twilight lantern halos, overcast mist, frost & storm flashes
    void DrawAtmosphericOverlay(float time, const EnvironmentSnapshot& env) const;

    // Layer 5: Grounded wooden attraction plaques & smooth proximity interaction prompts
    void DrawAttractionSignboards(const std::array<AttractionRenderInfo, HUB_ATTRACTION_COUNT>& attractions, float time) const;

private:
    enum class TreeArchetype {
        Oak,
        Blossom,
        Pine
    };

    enum class BushVariant {
        Leafy,
        Flowering,
        Berry
    };

    struct PathRibbon {
        std::vector<Vector2> points;
        float width = 36.0f;
        bool isSecondary = false;
    };

    struct GrassPatch {
        Vector2 pos;
        float rx;
        float ry;
        Color color;
    };

    struct TreeProp {
        Vector2 pos;
        float scale;
        TreeArchetype type;
        Color foliageColor;
        Color accentColor;
        float swayPhase;
    };

    struct BushProp {
        Vector2 pos;
        float scale;
        BushVariant variant;
        Color baseColor;
        Color accentColor;
        float swayPhase;
    };

    struct FlowerPatch {
        Vector2 pos;
        Color colorA;
        Color colorB;
        int count;
        float seed;
    };

    struct RockProp {
        Vector2 pos;
        float rx;
        float ry;
        Color tint;
    };

    struct BenchProp {
        Vector2 pos;
        float width;
        bool angledLeft;
    };

    struct LampProp {
        Vector2 pos;
    };

    struct SignpostProp {
        Vector2 pos;
        bool pointLeft;
        bool pointRight;
    };

    struct PinwheelProp {
        Vector2 pos;
        Color colorA;
        Color colorB;
        float speed;
    };

    struct SteppingStone {
        Vector2 pos;
        float rx;
        float ry;
        Color tint;
    };

    struct Pebble {
        Vector2 pos;
        float radius;
        Color tint;
    };

    struct GrassTuft {
        Vector2 pos;
        float scale;
        float phase;
    };

    struct ButterflyOrbit {
        Vector2 center;
        float rx;
        float ry;
        float speed;
        float phase;
        Color wingColor;
    };

    struct FencePost {
        Vector2 pos;
        bool isCorner;
    };

    enum class SortKind {
        Attraction,
        Player,
        Fountain,
        Tree,
        Bush,
        Bench,
        Lamp,
        Signpost,
        Pinwheel,
        FencePost,
        Cattail
    };

    struct SortItem {
        float sortY;
        SortKind kind;
        int index;
    };

    // Layout builders
    static std::vector<Vector2> SampleQuadratic(Vector2 p0, Vector2 p1, Vector2 p2, int segments);
    static std::vector<Vector2> SampleCubic(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, int segments);
    void BuildPaths();
    void BuildTerrainDetails();
    void BuildPropsAndVegetation();
    void BuildPerimeterFence();

    // Ground & path render helpers
    void DrawMeadowBase(float time, const EnvironmentSnapshot& env) const;
    void DrawLilyPond(float time) const;
    void DrawMergedPathNetwork() const;
    void DrawCentralPlaza(float time, const EnvironmentSnapshot& env) const;
    void DrawCentralFountain(float time, float golden) const;
    void DrawPicnicGlade() const;
    void DrawPerimeterFenceRails() const;
    void DrawAttractionGroundApron(const AttractionRenderInfo& attr, float time) const;

    // Reusable environmental object renderers
    void DrawTree(const TreeProp& tree, float time, const EnvironmentSnapshot& env) const;
    void DrawBush(const BushProp& bush, float time, const EnvironmentSnapshot& env) const;
    void DrawFlowerPatch(const FlowerPatch& patch, float time) const;
    void DrawRock(const RockProp& rock) const;
    void DrawBench(const BenchProp& bench) const;
    void DrawStreetLamp(const LampProp& lamp, float time, float lampGlow) const;
    void DrawWoodenSignpost(const SignpostProp& post) const;
    void DrawPinwheel(const PinwheelProp& pw, float time) const;
    void DrawCattailCluster(Vector2 pos, float time) const;
    void DrawFencePostItem(const FencePost& fp) const;
    void DrawWeatherParticles(float time, WeatherType weather, float intensity, float nightFactor) const;

    // 9 Redesigned physical attraction structure renderers (Y-sorted midground)
    void DrawAttractionStructure(const AttractionRenderInfo& attr, float time) const;
    void DrawRodeoArenaStructure(Vector2 c, float react, float time) const;
    void DrawWantedSaloonStructure(Vector2 c, float react, float time) const;
    void DrawHedgeMazeStructure(Vector2 c, float react, float time) const;
    void DrawDuelArenaStructure(Vector2 c, float react, float time) const;
    void DrawCottageHomeStructure(Vector2 c, float react, float time) const;
    void DrawFootballFieldStructure(Vector2 c, float react, float time) const;
    void DrawZombieGardenStructure(Vector2 c, float react, float time) const;
    void DrawSportsHallStructure(Vector2 c, float react, float time) const;
    void DrawLegoTempleStructure(Vector2 c, float react, float time) const;

    // Grounded wooden plaque & expanded interaction card
    void DrawGroundedWoodSign(const AttractionRenderInfo& attr, float time) const;
    void DrawExpandedPromptCard(const AttractionRenderInfo& attr, float time) const;

    Rectangle playBounds_{68.0f, 96.0f, 1144.0f, 518.0f};
    Vector2 plazaCenter_{628.0f, 366.0f};
    Vector2 pondCenter_{112.0f, 366.0f};
    Vector2 picnicCenter_{406.0f, 364.0f};

    std::vector<GrassPatch> grassPatches_;
    std::vector<PathRibbon> paths_;
    std::vector<SteppingStone> steppingStones_;
    std::vector<Pebble> pebbles_;
    std::vector<GrassTuft> grassTufts_;
    std::vector<FlowerPatch> flowerPatches_;
    std::vector<RockProp> rocks_;

    std::vector<TreeProp> trees_;
    std::vector<BushProp> bushes_;
    std::vector<BenchProp> benches_;
    std::vector<LampProp> lamps_;
    std::vector<SignpostProp> signposts_;
    std::vector<PinwheelProp> pinwheels_;
    std::vector<FencePost> fencePosts_;
    std::vector<Vector2> cattails_;
    std::vector<ButterflyOrbit> butterflies_;

    // Reusable scratch buffer to avoid per-frame allocations during Y-sorting
    mutable std::vector<SortItem> sortBuffer_;
};

} // namespace trp
