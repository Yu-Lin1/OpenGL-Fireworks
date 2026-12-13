#pragma once
#include <cstdint>
#include <vector>
#include <glm/glm.hpp>

namespace fw {
// 右手系，Y 向上，湖面 y=0。长度用米，时间用秒，颜色用线性 RGB。
enum class FireworkType { Sphere, Ring, Heart, Willow, Spiral };
enum class ParticleKind { Rocket, Spark, Trail };

struct FireworkConfig {
    FireworkType type = FireworkType::Sphere;
    glm::vec3 origin{0.f};
    glm::vec3 color{1.f, .45f, .08f};
    int count = 600;                // 主爆炸火花数
    float speed = 18.f;             // 爆炸扩散速度
    float height = 40.f;            // 相对于 origin 的爆炸高度
    bool secondary = false;
};

struct Particle {
    ParticleKind kind = ParticleKind::Spark;
    glm::vec3 position{0.f}, velocity{0.f}, acceleration{0.f};
    glm::vec3 color{1.f};
    float age = 0.f, lifetime = 2.f, size = .12f;
    float alpha = 1.f, brightness = 4.f, drag = .3f;
    bool secondary = false;         // 二次火花必须清除此标志
};

struct ExplosionEvent {
    glm::vec3 position{0.f}, color{1.f};
    bool secondary = false;
};
using Explosions = std::vector<ExplosionEvent>;

struct PointLight {
    glm::vec3 position{0.f}, color{1.f};
    float intensity = 100.f, age = 0.f, lifetime = 1.f;
};
using Lights = std::vector<PointLight>;

struct RenderSettings {
    bool bloom = true, reflection = true, ripples = true;
    bool trails = true, twinkle = true, gradient = true;
    float exposure = 1.f, gamma = 2.2f;
};

struct View {
    glm::mat4 view{1.f}, projection{1.f};
    glm::vec3 eye{0.f};
};
struct ReflectionMap {
    unsigned int texture = 0;       // 借用 GL_TEXTURE_2D，0 表示关闭
    glm::mat4 viewProjection{1.f};
};
struct Controls {
    FireworkConfig firework{};
    RenderSettings render{};
    bool automatic = false, paused = false, sound = true, music = false;
};
struct Commands {
    bool launch = false, reset = false, quit = false; // 仅当前帧有效
};
} // namespace fw
