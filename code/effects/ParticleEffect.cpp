#include "ParticleEffect.h"
#include "ColorEffect.h"
#include "Trail.h"

namespace fw{
    //调用updateColor和emitTrail
    void applyEffects(Particle& particle, float dt, const RenderSettings& settings,
        std::vector<Particle>& newTrails){
            updateColor(particle, settings);
            if(settings.trails){
                emitTrail(particle, dt, newTrails);
            }
        }
}