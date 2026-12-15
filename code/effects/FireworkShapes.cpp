#include <algorithm>
#include <cmath>
#include <random>

#include "FireworkShapes.h"

namespace fw {
namespace {
double random01(std::mt19937& rng) {
    return std::uniform_real_distribution<double>(0.0, 1.0)(rng);
}
} // namespace

//fxy：根据不同的烟花类型，计算火花的速度向量，考虑世界坐标系下的 up 和 right 方向，返回速度向量
glm::vec3 getv(const FireworkConfig& config, glm::vec3 dir, glm::vec3 up, glm::vec3 right, std::mt19937& rng) {
    glm::vec3 front = glm::normalize(glm::cross(up, right));
    glm::mat3 rot{right, up, front};

    glm::vec3 res{.1f};

    if(config.type == FireworkType::Sphere) {
        res = dir;
    }
    if(config.type == FireworkType::Ring) {
        dir.y = (random01(rng) - 0.5f) * 0.02f;
        res = glm::normalize(dir);
    }
    if(config.type == FireworkType::Heart) {
        // Local XY describes the upright heart; local Z adds a shallow 3D shell.
        // With up=+Y and right=+Z, its broad face is therefore in world YZ.
        const float theta = std::atan2(dir.x, dir.y);
        const float s = std::sin(theta);
        const float c = std::cos(theta);
        const float heartX = 16.f * s * s * s;
        const float heartY = 13.f * c - 5.f * std::cos(2.f * theta)
                           - 2.f * std::cos(3.f * theta) - std::cos(4.f * theta);
        const glm::vec3 heart(heartX / 17.f, heartY / 17.f, 0.05f * dir.z);
        res = heart;
    }
    if(config.type == FireworkType::Willow) {
        // Flatten and bias the burst slightly downward; gravity makes it droop.
        const glm::vec3 willow(dir.x, 0.55f * dir.y - 0.18f, dir.z);
        res = willow;
    }
    if(config.type == FireworkType::Spiral) {
        // A four-turn vortex in the local XZ plane, with a small vertical wobble.
        const float u = 0.5f * (dir.y + 1.f);
        const float azimuthJitter = 0.12f * std::atan2(dir.z, dir.x);
        const float theta = 8.f * 3.14159265358979323846f * u + azimuthJitter;
        const float radius = 0.08f + 0.92f * u;
        const float vertical = 0.05f * dir.x;
        const glm::vec3 spiral(radius * std::cos(theta), vertical,
                               radius * std::sin(theta));
        res = spiral;
    }

    return (rot * res) * config.speed;
}

//fxy：使用seed作为随机种子生成当前烟花的世界坐标系下的up和right方向
//并生成config.count个火花的速度方向，调用getv产生速度向量
//所有火花在center位置生成
//返回一个包含所有火花的vector
std::vector<Particle> makePattern(const FireworkConfig& config, glm::vec3 center, std::uint32_t seed){
    std::mt19937 rng(seed);

    glm::vec3 up = {(random01(rng) - 0.5f), 0.0f, (random01(rng) - 0.5f)};
    double x = 3.1415926f * random01(rng);
    glm::vec3 right = {std::cos(x), 0.0f, std::sin(x)};

    up.y = std::sqrt(1 - up.x * up.x - up.z * up.z);
    right = glm::normalize(right - glm::dot(right, up) * up);

    std::vector<Particle> sparks;

    for(int i = 0; i < config.count; ++i) {
        glm::vec3 dir{random01(rng) - 0.5f, random01(rng) - 0.5f, random01(rng) - 0.5f};
        dir = glm::normalize(dir);

        Particle spark;
        spark.kind = ParticleKind::Spark;
        spark.position = center;
        spark.velocity = getv(config, dir, up, right, rng);
        spark.acceleration = {0.f, 0.f, 0.f};
        spark.color = config.color;
        spark.age = 0.f;
        spark.lifetime = 2.f + 1.f * random01(rng);
        spark.size = .12f;
        spark.alpha = 1.f;
        spark.brightness = 4.f;
        spark.drag = .3f;
        spark.secondary = config.secondary && (i % std::max(1, config.count / 8) == 0) && (i / std::max(1, config.count / 8) < 8);
        sparks.push_back(spark);
    }

    return sparks;
}
}
