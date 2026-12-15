#include <algorithm>

#include "Trail.h"

namespace fw {
    //fxy：我的实现是把dt时间内spark当作匀速运动，在上次生成trail的位置往下0.1s、0.2s...dt的位置分别生成trail，trail的参数来自于spark
void emitTrail(Particle& spark, float dt, std::vector<Particle>& output) {
        if(spark.kind == ParticleKind::Trail || spark.alpha <= 0.15f || dt <= 0.f){
            return;
        }

        auto curPos =spark.position;
        auto nextPos = spark.position + spark.velocity * dt;

        float t;

        for(t = spark.lastTrailTime + 0.1f; t < spark.age + dt; t += 0.1f){
            Particle trail;
            trail.kind = ParticleKind::Trail;
            trail.position = curPos + (nextPos - curPos) * ((t - spark.lastTrailTime) / (spark.age + dt - spark.lastTrailTime));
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

        spark.lastTrailTime = t - 0.1f;
    }
}