#include "particle/ParticlePhysics.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace fw::detail {

namespace {
// 检查三维向量的三个分量是否均为有效有限数（排除 NaN / Inf）
bool isFiniteVec3(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
} // namespace

void validateConfig(const FireworkConfig& config) {
    if (!isFiniteVec3(config.origin) || !isFiniteVec3(config.color)) {
        throw std::invalid_argument("FireworkConfig contains non-finite origin or color");
    }
    if (config.count <= 0) {
        throw std::invalid_argument("FireworkConfig::count must be positive");
    }
    if (!std::isfinite(config.speed) || config.speed <= 0.f) {
        throw std::invalid_argument("FireworkConfig::speed must be positive");
    }
    if (!std::isfinite(config.height) || config.height <= 0.f) {
        throw std::invalid_argument("FireworkConfig::height must be positive");
    }
}

float solveAscentVelocity(float height, float drag, float gravity) {
    if (height <= 0.f || gravity <= 0.f) return 0.f;
    // 无阻力时直接退化为自由落体公式 v0 = sqrt(2gh)
    if (drag <= 1e-6f) {
        return std::sqrt(2.f * gravity * height);
    }

    // 含线性阻力竖直上抛 dv/dt = -g - k*v 的解析顶点高度方程：
    //   H(v0) = v0/k - (g/k^2) * ln(1 + k*v0/g)
    // 其导数 dH/dv0 = v0 / (g + k*v0) 严格为正，使用牛顿迭代快速收敛求 v0
    const double h = static_cast<double>(height);
    const double k = static_cast<double>(drag);
    const double g = static_cast<double>(gravity);

    double v = std::sqrt(2.0 * g * h) + 0.5 * k * h;
    for (int i = 0; i < 12; ++i) {
        const double ratio = 1.0 + (k * v) / g;
        const double f = (v / k) - (g / (k * k)) * std::log(ratio) - h;
        const double df = v / (g + k * v);
        if (df <= 1e-12) break;
        const double step = f / df;
        v = std::max(0.01, v - step);
        if (std::abs(step) < 1e-6) break;
    }
    return static_cast<float>(v);
}

float estimateAscentDuration(float initialSpeed, float drag, float gravity) {
    if (initialSpeed <= 0.f || gravity <= 0.f) return 0.f;
    if (drag <= 1e-6f) return initialSpeed / gravity;
    // 顶点时刻 T = (1/k) * ln(1 + k*v0/g)
    return std::log(1.f + (drag * initialSpeed) / gravity) / drag;
}

Firework createFirework(const FireworkConfig& config, double launchTime) {
    validateConfig(config);

    Firework fw{};
    fw.config = config;
    fw.launchedAt = launchTime;

    // 按目标爆炸高度反算火箭初速度及预计到达顶点的时长
    const float v0 = solveAscentVelocity(config.height, kRocketDrag, scene::gravity);
    const float tApex = estimateAscentDuration(v0, kRocketDrag, scene::gravity);

    Particle& rocket = fw.rocket;
    rocket.kind = ParticleKind::Rocket;
    rocket.position = config.origin;
    rocket.velocity = glm::vec3(0.f, v0, 0.f);
    rocket.acceleration = glm::vec3(0.f);
    // 升空弹头混合暖金火光与烟花主色，视觉更接近真实礼花弹引信
    rocket.color = glm::mix(glm::vec3(1.f, 0.85f, 0.55f), config.color, 0.35f);
    rocket.age = 0.f;
    rocket.lifetime = std::max(0.15f, tApex * 1.15f); // 留 15% 兜底寿命避免异常未炸
    rocket.size = 0.22f;
    rocket.alpha = 1.f;
    rocket.brightness = 5.5f;
    rocket.drag = kRocketDrag;
    rocket.secondary = false;

    return fw;
}

LaunchEvent makeLaunchEvent(const Firework& firework) {
    LaunchEvent event{};
    event.position = firework.config.origin;
    event.color = firework.config.color;
    event.type = firework.config.type;
    event.intensity = std::clamp(0.8f + 0.0015f * static_cast<float>(firework.config.count), 0.8f, 2.5f);
    event.radius = std::clamp(firework.config.speed * 0.25f, 2.f, 8.f);
    event.time = firework.launchedAt;
    return event;
}

ExplosionEvent makeExplosionEvent(const Firework& firework, glm::vec3 position, double time) {
    ExplosionEvent event{};
    event.position = position;
    event.color = firework.config.color;
    event.secondary = false;
    event.type = firework.config.type;
    // 光源强度与半径已按成员四 Lighting 的 Blinn-Phong 衰减公式标定（默认约 power=9, radius=27m）
    event.intensity = std::clamp(6.f + 0.005f * static_cast<float>(firework.config.count), 6.f, 12.f);
    event.radius = std::clamp(firework.config.speed * 1.5f, 18.f, 40.f);
    event.time = time;
    return event;
}

ExplosionEvent makeSecondaryExplosionEvent(const Particle& spark, double time) {
    ExplosionEvent event{};
    event.position = spark.position;
    event.color = spark.color;
    event.secondary = true;
    event.type = FireworkType::Sphere;
    // 二次子爆的光强和照明范围弱于主爆炸，突出主次层次感
    event.intensity = 4.2f;
    event.radius = 15.f;
    event.time = time;
    return event;
}

} // namespace fw::detail
