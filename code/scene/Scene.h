#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class Scene {
public:
    Scene();
    ~Scene();
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // 输入本步新爆炸，维护并衰减光源。
    void update(float dt, const Explosions& events, bool enableLighting);
    const Lights& lights() const;
    void drawSkyAndGround(const View& view) const;
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
