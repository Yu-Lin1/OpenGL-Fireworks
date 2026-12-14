#pragma once
#include "particle/Particle.h"
namespace fw {
struct Firework {
    FireworkConfig config{};
    Particle rocket{ParticleKind::Rocket};
    double launchedAt = 0;
};
}
