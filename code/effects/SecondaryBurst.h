#pragma once
#include "particle/Particle.h"
namespace fw {
std::vector<Particle> secondaryBurst(const ExplosionEvent& event, std::uint32_t seed);
}
