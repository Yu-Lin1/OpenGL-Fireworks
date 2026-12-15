#include <algorithm>

#include "Trail.h"

namespace fw {
    //fxy：我的实现是把dt时间内spark当作匀速运动，在dt内与最近的0.1s对齐，然后没0.1s产生一颗trail，trail的参数来自于spark
void emitTrail(Particle& spark, float dt, std::vector<Particle>& output) {
        if(spark.kind == ParticleKind::Trail || spark.alpha <= 0.15f || dt <= 0.f){
            return;
        }

        auto curPos =spark.position;
        auto nextPos = spark.position - spark.velocity * dt;

        float t;
        
        for(t = std::floor(spark.age * 10.f) * 0.1f + 0.1000001f; t <= spark.age + dt; t += 0.1f){
            Particle trail;
            trail.kind = ParticleKind::Trail;
            trail.position = curPos + (nextPos - curPos) * ((t - std::floor(spark.age * 10.f) * 0.1f + 0.1f) / (spark.age + dt - std::floor(spark.age * 10.f) * 0.1f + 0.1f));
            trail.velocity = glm::vec3(0.f);
            trail.acceleration = glm::vec3(0.f);
            trail.color = spark.color;
            trail.alpha = spark.alpha * 0.5f;
            trail.brightness = spark.brightness * 0.5f;
            trail.size = spark.size * 0.5f;
            trail.age = 0.f;
            trail.lifetime = 1.f;

            output.push_back(trail);
        }
    }
}