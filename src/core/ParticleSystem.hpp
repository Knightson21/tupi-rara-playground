#pragma once

#include "raylib.h"
#include <vector>

namespace trp {

enum class ParticleShape {
    Circle,
    Square,
    Ring,
    Star
};

struct Particle {
    Vector2 pos{0.0f, 0.0f};
    Vector2 vel{0.0f, 0.0f};
    float size = 4.0f;
    float endSize = 0.0f;
    float life = 0.0f;
    float maxLife = 0.5f;
    float gravity = 0.0f;
    float drag = 0.96f;
    float rotation = 0.0f;
    float rotSpeed = 0.0f;
    Color color = WHITE;
    ParticleShape shape = ParticleShape::Circle;
};

class ParticleSystem {
public:
    void Clear();
    void Update(float dt);
    void Draw() const;

    void Spawn(const Particle& p);

    void EmitBurst(Vector2 pos, Color color, int count = 12,
                   float minSpeed = 50.0f, float maxSpeed = 180.0f,
                   float minSize = 3.0f, float maxSize = 7.0f,
                   float lifetime = 0.45f, ParticleShape shape = ParticleShape::Circle);

    void EmitDust(Vector2 pos, Color color = {235, 224, 198, 200}, int count = 3);
    void EmitRing(Vector2 pos, Color color, float startRadius = 8.0f, float endRadius = 46.0f, float lifetime = 0.35f);

private:
    std::vector<Particle> particles_;
};

} // namespace trp
