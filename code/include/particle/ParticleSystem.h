#pragma once
#include "common/Types.h"
#include <cstddef>
#include <memory>

namespace fw {
class ParticleSystem {
public:
    ParticleSystem();
    ~ParticleSystem();
    ParticleSystem(const ParticleSystem&) = delete;
    ParticleSystem& operator=(const ParticleSystem&) = delete;

    void launch(const FireworkConfig& config);
    // 返回本步所有新爆炸，包括二次爆炸。每步只调用一次。
    Explosions update(float dt, const RenderSettings& settings);
    void draw(const View& view) const;
    std::size_t particleCount() const;
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
