#include "Fireworks.h"

#include <cmath>
#include <iostream>
#include <type_traits>

using namespace fw;

namespace {
bool near(float a, float b, float epsilon = 1e-4f) {
    return std::fabs(a - b) <= epsilon;
}

bool nearVec(const glm::vec3& a, const glm::vec3& b, float epsilon = 1e-4f) {
    return near(a.x, b.x, epsilon) && near(a.y, b.y, epsilon) && near(a.z, b.z, epsilon);
}

bool finiteVec(const glm::vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool checkPattern(FireworkType type) {
    FireworkConfig config;
    config.type = type;
    config.count = 64;
    config.speed = 12.f;
    config.color = {0.2f, 0.5f, 0.8f};

    const glm::vec3 center(4.f, 5.f, 6.f);
    const auto first = makePattern(config, center, 12345u);
    const auto repeated = makePattern(config, center, 12345u);
    if (first.size() != static_cast<std::size_t>(config.count) || repeated.size() != first.size())
        return false;

    for (std::size_t i = 0; i < first.size(); ++i) {
        const Particle& p = first[i];
        const float speed = glm::length(p.velocity);
        const bool speedValid = (type == FireworkType::Sphere || type == FireworkType::Ring)
            ? near(speed, config.speed, 1e-3f)
            : speed > 1e-4f;
        if (p.kind != ParticleKind::Spark || !nearVec(p.position, center) ||
            !nearVec(p.color, config.color) || !finiteVec(p.velocity) ||
            !speedValid ||
            !nearVec(p.velocity, repeated[i].velocity) ||
            !near(p.age, 0.f) || p.lifetime < 2.f || p.lifetime >= 3.f ||
            !near(p.alpha, 1.f) || !near(p.brightness, 4.f)) {
            return false;
        }
    }
    return true;
}
} // namespace

int main() {
    using Pattern = std::vector<Particle>(*)(const FireworkConfig&, glm::vec3, std::uint32_t);
    static_assert(std::is_same_v<decltype(&makePattern), Pattern>);

    const FireworkType types[] = {
        FireworkType::Sphere, FireworkType::Ring, FireworkType::Heart,
        FireworkType::Willow, FireworkType::Spiral
    };
    for (FireworkType type : types) {
        if (!checkPattern(type)) {
            std::cerr << "makePattern failed for a firework type\n";
            return 1;
        }
    }

    FireworkConfig emptyConfig;
    emptyConfig.count = 0;
    if (!makePattern(emptyConfig, glm::vec3(0.f), 1u).empty()) {
        std::cerr << "makePattern should return no particles for count=0\n";
        return 2;
    }

    Particle spark;
    spark.age = 0.5f;
    spark.lifetime = 2.f;
    spark.color = {0.2f, 0.4f, 0.7f};
    spark.brightness = 3.f;
    RenderSettings settings;
    settings.gradient = false;
    settings.twinkle = false;
    settings.trails = false;

    // updateColor(spark, settings);
    // if (!near(spark.alpha, 0.75f) || !nearVec(spark.color, {0.2f, 0.4f, 0.7f}) ||
    //     !near(spark.brightness, 3.f)) {
    //     std::cerr << "updateColor should apply alpha while disabled color effects stay unchanged\n";
    //     return 3;
    // }

    std::vector<Particle> trails;
    const float trailDt = 1.f / 60.f;
    spark.age += trailDt;
    applyEffects(spark, trailDt, settings, trails);
    if (!trails.empty()) {
        std::cerr << "applyEffects emitted trails while trails were disabled\n";
        return 4;
    }
    settings.trails = true;
    for (int frame = 0; frame < 8 && trails.empty(); ++frame) {
        spark.age += trailDt;
        applyEffects(spark, trailDt, settings, trails);
    }
    if (trails.empty()) {
        std::cerr << "applyEffects should emit trails when enabled\n";
        return 5;
    }
    for (const Particle& trail : trails) {
        if (trail.kind != ParticleKind::Trail || !finiteVec(trail.position) || trail.lifetime <= 0.f) {
            std::cerr << "emitTrail produced an invalid trail particle\n";
            return 6;
        }
    }

    Particle existingTrail;
    existingTrail.kind = ParticleKind::Trail;
    const std::size_t trailCount = trails.size();
    emitTrail(existingTrail, 1.f / 60.f, trails);
    if (trails.size() != trailCount) {
        std::cerr << "emitTrail should not create trails from a trail particle\n";
        return 7;
    }

    ExplosionEvent event;
    event.type = FireworkType::Ring;
    event.position = {1.f, 2.f, 3.f};
    event.color = {0.8f, 0.3f, 0.1f};
    event.intensity = 4.2f;
    event.radius = 15.f;
    const auto secondary = secondaryBurst(event, 9876u);
    if (secondary.empty()) {
        std::cerr << "secondaryBurst should return at least one child spark\n";
        return 8;
    }
    const float primarySpeed = FireworkConfig{}.speed;
    for (const Particle& p : secondary) {
        const float speed = glm::length(p.velocity);
        if (p.kind != ParticleKind::Spark || !nearVec(p.position, event.position) ||
            !nearVec(p.color, event.color) || p.secondary || !finiteVec(p.velocity) ||
            speed <= 1e-4f || speed >= primarySpeed) {
            std::cerr << "secondaryBurst produced an invalid secondary particle\n";
            return 9;
        }
    }

    // Re-enabling trails must ignore the disabled interval, then resume at the
    // next 0.1-second simulation-time boundary even when each dt is smaller.
    Particle resumedSpark;
    resumedSpark.age = 1.05f;
    resumedSpark.lastTrailTime = 0.2f;
    std::vector<Particle> resumedTrails;
    emitTrail(resumedSpark, trailDt, resumedTrails);
    if (!resumedTrails.empty()) {
        std::cerr << "emitTrail replayed trails from the disabled interval\n";
        return 10;
    }
    for (int frame = 0; frame < 3; ++frame) {
        resumedSpark.age += trailDt;
        emitTrail(resumedSpark, trailDt, resumedTrails);
    }
    if (resumedTrails.size() != 1) {
        std::cerr << "emitTrail should resume at the next simulation-time interval\n";
        return 11;
    }

    return 0;
}
