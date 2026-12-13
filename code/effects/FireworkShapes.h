#pragma once
#include "particle/Particle.h"

namespace fw {
// 在实际爆炸位置生成 config.count 个 Spark，由成员二接管其生命周期。
std::vector<Particle> makePattern(const FireworkConfig& config,
                                  glm::vec3 center, std::uint32_t seed);
}
