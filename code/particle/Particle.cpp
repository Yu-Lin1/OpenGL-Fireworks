#include "particle/ParticlePhysics.h"
#include <algorithm>
#include <cmath>

namespace fw::detail {

void integrateParticle(Particle& particle, float dt) {
    // 推进粒子已存活时间
    particle.age += dt;

    // 使用指数衰减模拟空气阻力：相比线性欧拉 (1 - k*dt)，在任意步长和高阻力下都无条件稳定，不会反向弹跳
    const float drag = std::max(0.f, particle.drag);
    if (drag > 0.f) {
        particle.velocity *= std::exp(-drag * dt);
    }

    // 合成外力加速度与重力（拖尾余烬较轻，受重力影响更小）
    const float gravityScale =
        (particle.kind == ParticleKind::Trail) ? kTrailGravityScale : 1.f;
    glm::vec3 totalAccel = particle.acceleration;
    totalAccel.y -= scene::gravity * gravityScale;

    // 半隐式欧拉积分：先更新速度再更新位置，能量表现更稳定
    particle.velocity += totalAccel * dt;
    particle.position += particle.velocity * dt;
}

float computeBaseAlpha(const Particle& particle) {
    if (particle.lifetime <= 0.f) return 0.f;
    const float t = std::clamp(particle.age / particle.lifetime, 0.f, 1.f);
    // 前半程保持高亮饱满，接近寿命终点时平滑衰减归零
    const float fade = 1.f - t * t;
    return std::clamp(fade * std::sqrt(std::max(0.f, 1.f - t)), 0.f, 1.f);
}

void updateTrailVisuals(Particle& trail, float dt) {
    if (trail.lifetime <= 0.f) {
        trail.alpha = 0.f;
        return;
    }
    const float t = std::clamp(trail.age / trail.lifetime, 0.f, 1.f);
    const float remaining = 1.f - t;
    // 拖尾按平方速率淡出，同时亮度和半径随时间指数收缩，形成细长余烬效果
    trail.alpha = remaining * remaining;
    trail.brightness = std::max(0.15f, trail.brightness * std::exp(-1.4f * dt));
    trail.size = std::max(0.02f, trail.size * std::exp(-0.55f * dt));
}

bool isParticleExpired(const Particle& particle) {
    // 寿命耗尽或落到湖面（y = 0）以下即判定失效并回收
    if (particle.lifetime <= 0.f || particle.age >= particle.lifetime) return true;
    if (particle.position.y < scene::lake) return true;
    return false;
}

} // namespace fw::detail
