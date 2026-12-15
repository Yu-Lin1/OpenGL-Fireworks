#pragma once
#include "core/CommonTypes.h"
#include <cstddef>

namespace fw {
class Shader;

inline constexpr std::size_t maxSceneLights = 12;

inline PointLight lightFrom(const ExplosionEvent& event) {
    return {event.position, event.color, event.intensity, 0.f, 1.f, event.radius};
}

float currentLightPower(const PointLight& light);

// 上传当前光源及按寿命衰减后的强度，供地面和水面共同使用。
void bindSceneLights(const Shader& shader, const Lights& lights);
} // namespace fw
