#pragma once
#include "core/CommonTypes.h"
namespace fw {
struct Particle {
    ParticleKind kind = ParticleKind::Spark;
    glm::vec3 position{0.f}, velocity{0.f}, acceleration{0.f};
    glm::vec3 color{1.f};
    float age = 0.f, lifetime = 2.f, size = .12f;
    float alpha = 1.f, brightness = 4.f, drag = .3f;
    bool secondary = false;         // 二次火花必须清除此标志
};

}
