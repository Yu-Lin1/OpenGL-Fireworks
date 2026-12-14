#include "Trail.h"

namespace fw {
    //fxy：我的实现是把dt时间内spark当作匀速运动，在当前位置和下一个位置之间线性生成10个trail，trail的参数来自于spark
void emitTrail(const Particle& spark, float dt, std::vector<Particle>& output) {
        if(spark.kind == ParticleKind::Trail || spark.alpha <= 0.15f || dt <= 0.f){
            return;
        }

        auto curPos =spark.position;
        auto nextPos = spark.position + spark.velocity * dt;

        for(double t = 0; t < 1.0; t += 0.3){
            Particle trail;
            trail.kind = ParticleKind::Trail;
            trail.position = curPos + (nextPos - curPos) * static_cast<float>(t);
            trail.velocity = spark.velocity * 0.15f;
            trail.acceleration = glm::vec3(0.f);
            trail.color = spark.color;
            trail.age = 0.f;
            trail.lifetime = spark.lifetime * 0.05f;
            trail.size = spark.size * 0.55f;
            trail.alpha = spark.alpha * 0.55f;
            trail.brightness = spark.brightness * 0.45f;
            trail.drag = 2.0f;
            trail.secondary = false;
            output.push_back(trail);
        }
    }
}