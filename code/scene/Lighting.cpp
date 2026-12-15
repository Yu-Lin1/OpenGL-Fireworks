#include "Lighting.h"
#include "core/Shader.h"
#include <algorithm>
#include <string>

namespace fw {
void bindSceneLights(const Shader& shader, const Lights& lights) {
    const auto count = std::min(lights.size(), maxSceneLights);
    shader.set("lightCount", static_cast<float>(count));
    for (std::size_t i = 0; i < count; ++i) {
        const auto& light = lights[i];
        const std::string prefix = "lights[" + std::to_string(i) + "].";
        const float life = 1.f - std::clamp(light.age / light.lifetime, 0.f, 1.f);
        shader.set((prefix + "position").c_str(), light.position);
        shader.set((prefix + "color").c_str(), light.color);
        shader.set((prefix + "power").c_str(), light.intensity * life * life);
        shader.set((prefix + "radius").c_str(), light.radius);
    }
}
} // namespace fw
