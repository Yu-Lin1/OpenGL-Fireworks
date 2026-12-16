#pragma once
#include <cstdint>
#include <vector>
#include "SceneConfig.h"

namespace fw {
// 右手系，Y 向上，湖面 y=0。长度用米，时间用秒，颜色用线性 RGB。
enum class FireworkType { Sphere, Ring, Heart, Willow, Spiral };
enum class CameraMode { Free, Fixed, Orbit, Cinematic };
enum class ParticleKind { Rocket, Spark, Trail };

struct FireworkConfig {
    FireworkType type = FireworkType::Sphere;
    glm::vec3 origin{scene::origin};
    glm::vec3 color{1.f, .45f, .08f};
    int count = 600;                // 主爆炸火花数
    float speed = 18.f;             // 爆炸扩散速度
    float height = scene::burstHeight;            // 相对于 origin 的爆炸高度
    bool secondary = false;
};

struct LaunchEvent {
    glm::vec3 position{0.f}, color{1.f};
    FireworkType type = FireworkType::Sphere;
    float intensity = 1.f, radius = 1.f;
    double time = 0.0;
};
struct ExplosionEvent {
    glm::vec3 position{0.f}, color{1.f};
    bool secondary = false;
    FireworkType type = FireworkType::Sphere;
    float intensity = 1.f, radius = 1.f;
    double time = 0.0;
};
using Explosions = std::vector<ExplosionEvent>;

struct PointLight {
    glm::vec3 position{0.f}, color{1.f};
    float intensity = 100.f, age = 0.f, lifetime = 1.f, radius = 1.f;
};
using Lights = std::vector<PointLight>;

struct RenderSettings {
    bool hdr = true, dynamicLighting = true;
    float bloomStrength = 1.f;
    bool bloom = true, reflection = true, ripples = true;
    bool trails = true, twinkle = true, gradient = true;
    float exposure = 1.f, gamma = 2.2f;
};

struct View {
    glm::mat4 view{1.f}, projection{1.f};
    glm::vec3 eye{0.f};
};
struct WaterImpact {
    glm::vec3 position;
    glm::vec3 color;
};
struct ReflectionMap {
    unsigned int texture = 0;       // 借用 GL_TEXTURE_2D，0 表示关闭
    glm::mat4 viewProjection{1.f};
};
struct AudioSettings {
    bool sound = true, music = false, muted = false;
    float volume = 1.f;
};
enum class Show { Classic, Romantic, Finale };
struct Controls {
    AudioSettings audio{};
    Show show = Show::Classic;
    CameraMode camera = CameraMode::Free;

    FireworkConfig firework{};
    RenderSettings render{};
    bool automatic = false, paused = false;
};
struct Commands {
    bool toggleFullscreen = false;
    bool launch = false, reset = false, quit = false; // 仅当前帧有效
};
} // namespace fw
