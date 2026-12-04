#include "core/ParticleSystem.hpp"

#include <algorithm>
#include <cmath>

namespace trp {

namespace {
    float RandFloat(float minVal, float maxVal) {
        return minVal + (static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f) * (maxVal - minVal);
    }

    void DrawStarShape(Vector2 center, float radius, float rotationDeg, Color color) {
        constexpr int points = 4;
        float rad = rotationDeg * DEG2RAD;
        for (int i = 0; i < points; ++i) {
            float angle = rad + i * (PI / 2.0f);
            float nextAngle = angle + PI / 4.0f;
            Vector2 outer = {center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
            Vector2 inner1 = {center.x + std::cos(angle - PI / 4.0f) * (radius * 0.35f),
                              center.y + std::sin(angle - PI / 4.0f) * (radius * 0.35f)};
            Vector2 inner2 = {center.x + std::cos(nextAngle) * (radius * 0.35f),
                              center.y + std::sin(nextAngle) * (radius * 0.35f)};
            DrawTriangle(center, inner2, outer, color);
            DrawTriangle(center, outer, inner1, color);
        }
    }
}

void ParticleSystem::Clear() {
    particles_.clear();
}

void ParticleSystem::Spawn(const Particle& p) {
    if (particles_.size() < 600) {
        particles_.push_back(p);
    }
}

void ParticleSystem::EmitBurst(Vector2 pos, Color color, int count,
                               float minSpeed, float maxSpeed,
                               float minSize, float maxSize,
                               float lifetime, ParticleShape shape) {
    for (int i = 0; i < count; ++i) {
        float angle = RandFloat(0.0f, 2.0f * PI);
        float speed = RandFloat(minSpeed, maxSpeed);
        Particle p;
        p.pos = pos;
        p.vel = {std::cos(angle) * speed, std::sin(angle) * speed};
        p.size = RandFloat(minSize, maxSize);
        p.endSize = 0.0f;
        p.maxLife = RandFloat(lifetime * 0.7f, lifetime * 1.2f);
        p.life = p.maxLife;
        p.drag = 0.92f;
        p.rotation = RandFloat(0.0f, 360.0f);
        p.rotSpeed = RandFloat(-240.0f, 240.0f);
        p.color = color;
        p.shape = shape;
        Spawn(p);
    }
}

void ParticleSystem::EmitDust(Vector2 pos, Color color, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.pos = {pos.x + RandFloat(-6.0f, 6.0f), pos.y + RandFloat(-3.0f, 3.0f)};
        p.vel = {RandFloat(-24.0f, 24.0f), RandFloat(-30.0f, -8.0f)};
        p.size = RandFloat(3.5f, 6.5f);
        p.endSize = 0.5f;
        p.maxLife = RandFloat(0.25f, 0.42f);
        p.life = p.maxLife;
        p.drag = 0.90f;
        p.color = color;
        p.shape = ParticleShape::Circle;
        Spawn(p);
    }
}

void ParticleSystem::EmitRing(Vector2 pos, Color color, float startRadius, float endRadius, float lifetime) {
    Particle p;
    p.pos = pos;
    p.vel = {0.0f, 0.0f};
    p.size = startRadius;
    p.endSize = endRadius;
    p.maxLife = lifetime;
    p.life = lifetime;
    p.drag = 1.0f;
    p.color = color;
    p.shape = ParticleShape::Ring;
    Spawn(p);
}

void ParticleSystem::Update(float dt) {
    for (auto& p : particles_) {
        p.life -= dt;
        p.vel.y += p.gravity * dt;
        float damping = std::pow(p.drag, dt * 60.0f);
        p.vel.x *= damping;
        p.vel.y *= damping;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.rotation += p.rotSpeed * dt;
    }

    particles_.erase(
        std::remove_if(particles_.begin(), particles_.end(),
                       [](const Particle& p) { return p.life <= 0.0f; }),
        particles_.end());
}

void ParticleSystem::Draw() const {
    for (const auto& p : particles_) {
        float t = 1.0f - std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        float alpha = (1.0f - t) * (static_cast<float>(p.color.a) / 255.0f);
        Color c = ColorAlpha(p.color, alpha);
        float currentSize = p.size + (p.endSize - p.size) * t;

        switch (p.shape) {
            case ParticleShape::Circle:
                DrawCircleV(p.pos, std::max(0.5f, currentSize), c);
                break;
            case ParticleShape::Square: {
                Rectangle rect{p.pos.x, p.pos.y, currentSize * 2.0f, currentSize * 2.0f};
                DrawRectanglePro(rect, {currentSize, currentSize}, p.rotation, c);
                break;
            }
            case ParticleShape::Ring:
                DrawRing(p.pos, std::max(0.0f, currentSize - 3.0f), currentSize, 0.0f, 360.0f, 28, c);
                break;
            case ParticleShape::Star:
                DrawStarShape(p.pos, std::max(1.0f, currentSize), p.rotation, c);
                break;
        }
    }
}

} // namespace trp
