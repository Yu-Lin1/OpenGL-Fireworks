#pragma once
#include "particle/Particle.h"

namespace fw {
// 仅改外观，新增拖尾放进独立缓冲区。不要在这里更新 age 或积分位置。
void applyEffects(Particle& particle, float dt, const RenderSettings& settings,
                  std::vector<Particle>& newTrails);
}
