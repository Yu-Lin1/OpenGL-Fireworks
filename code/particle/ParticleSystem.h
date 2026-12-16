#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class ParticleSystem {
public:
    ParticleSystem();
    ~ParticleSystem();
    ParticleSystem(const ParticleSystem&) = delete;
    ParticleSystem& operator=(const ParticleSystem&) = delete;

    LaunchEvent launch(const FireworkConfig& config, double time);
    // 返回本步所有新爆炸，包括二次爆炸。每步只调用一次。
    Explosions update(float dt, double time, const RenderSettings& settings);
    const std::vector<WaterImpact>& waterImpacts() const;
    void draw(const View& view) const;
    std::size_t particleCount() const;
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
