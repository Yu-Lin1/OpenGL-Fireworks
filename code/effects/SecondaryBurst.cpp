#include "SecondaryBurst.h"
#include "FireworkShapes.h"

namespace fw {
    std::vector<Particle> secondaryBurst(const ExplosionEvent& event, std::uint32_t seed){
        FireworkConfig config;
        config.type = event.type;
        config.origin = event.position;
        config.color = event.color;
        config.count = static_cast<int>(event.intensity * 10.f);
        config.speed = event.radius * 0.2f;
        config.height = 0.f;
        config.secondary = false;

        return makePattern(config, event.position, seed);
    }
}