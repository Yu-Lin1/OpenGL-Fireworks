#pragma once
#include "particle/Particle.h"
namespace fw {
void emitTrail(const Particle& spark, float dt, std::vector<Particle>& output);
}
