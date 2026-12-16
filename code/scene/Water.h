#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class Water {
public:
    Water();
    ~Water();
    Water(const Water&) = delete;
    Water& operator=(const Water&) = delete;

    void addImpacts(const std::vector<WaterImpact>& impacts, float time);
    void resetImpacts();
    void draw(const View& view, const Lights& lights, ReflectionMap reflection,
              float simulationTime, const RenderSettings& settings) const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
