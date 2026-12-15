#include <algorithm>
#include <iostream>
#include "Trail.h"

namespace fw {
    //fxy：我的实现是把dt时间内spark当作匀速运动，在dt内与最近的0.1s对齐，然后没0.1s产生一颗trail，trail的参数来自于spark
void emitTrail(Particle& spark, float dt, std::vector<Particle>& output) {
        if(spark.kind == ParticleKind::Trail || spark.alpha <= 0.15f || dt <= 0.f){
            return;
        }

        auto lstPos = spark.position - spark.velocity * dt;
        auto curPos = spark.position;

        float t, lstT = std::floor((spark.age - dt) * 10.f) * 0.1f + 0.1f, st = spark.age - dt;
        // std::cout << spark.age << " " << lstT << " " << st << " " << dt << std::endl;
        for(t = lstT - 1e-6; t <= spark.age; t += 0.1f){
            std::cout << spark.age << " " << lstT << " " << st << " " << dt << std::endl;
            Particle trail;
            trail.kind = ParticleKind::Trail;
            trail.position = lstPos + (curPos - lstPos) * ((t - st) / (spark.age - st));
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