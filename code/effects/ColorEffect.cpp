#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "ColorEffect.h"

namespace fw {
namespace {
// 同一朵烟花的火花初速度各不相同，用它生成每颗火花独立且与帧率无关的种子。
float hashSeed(const glm::vec3& v) {
    std::uint32_t bits[3];
    std::memcpy(bits, &v, sizeof(bits));
    std::uint32_t h = 2166136261u;
    for (auto b : bits) h = (h ^ b) * 16777619u;
    h ^= h >> 15;
    h *= 0x2c1b3c6du;
    h ^= h >> 12;
    return static_cast<float>(h & 0xffffffu) / 16777216.f;
}

float smoothstep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
}

// 外观只取决于年龄与寿命，与帧率无关：
// 刚爆开时白热 → 烟花本色 → 尾声褪成暗橙红余烬；闪烁频率和相位每颗火花各不相同，越到尾声越明显。
void updateColor(Particle& spark, const RenderSettings& settings) {
    if (spark.initialColor.x < 0.f) spark.initialColor = spark.color;
    if (spark.initialBrightness < 0.f) spark.initialBrightness = spark.brightness;
    if (spark.seed < 0.f) spark.seed = hashSeed(spark.velocity);

    spark.alpha = std::clamp(spark.alpha, 0.f, 1.f);
    const float t = spark.lifetime > 0.f ? std::clamp(spark.age / spark.lifetime, 0.f, 1.f) : 1.f;
    float brightness = spark.initialBrightness;

    if (settings.gradient) {
        const glm::vec3 base = spark.initialColor;
        const float hot = 1.f - smoothstep(0.f, .14f, t);
        const float ember = smoothstep(.5f, 1.f, t);
        const float peak = std::max({base.x, base.y, base.z, .6f});
        const glm::vec3 emberColor = glm::vec3(1.f, .38f, .11f) * peak;
        glm::vec3 color = glm::mix(base, emberColor, .75f * ember);
        color = glm::mix(color, glm::vec3(1.f, .96f, .88f), .6f * hot);
        spark.color = color;
        brightness *= (1.f + .6f * hot) * (1.f - .5f * ember);
    } else {
        spark.color = spark.initialColor;
    }

    if (settings.twinkle) {
        const float frequency = 13.f + 19.f * spark.seed;
        const float wave = .5f + .5f * std::sin(spark.age * frequency + spark.seed * 97.f);
        const float amount = .12f + .7f * smoothstep(.3f, 1.f, t);
        brightness *= 1.f - amount + amount * wave * wave * 1.4f;
    }
    spark.brightness = brightness;
}
}
