#include "Scene.h"
#include "Ground.h"
#include "Lighting.h"
#include "Skybox.h"
#include <algorithm>

namespace fw {
struct Scene::Impl {
    struct Graphics {
        scene::Skybox sky;
        scene::Ground ground;
    };
    std::unique_ptr<Graphics> graphics;
    Lights lights;
};

Scene::Scene() : impl_(std::make_unique<Impl>()) {}
Scene::~Scene() = default;

void Scene::update(float dt, const Explosions& events, bool enableLighting) {
    auto& lights = impl_->lights;
    if (!enableLighting) {
        lights.clear();
        return;
    }
    for (auto& light : lights) light.age += std::max(0.f, dt);
    lights.erase(std::remove_if(lights.begin(), lights.end(), [](const PointLight& light) {
        return light.age >= light.lifetime;
    }), lights.end());

    for (const auto& event : events) {
        if (event.intensity <= 0.f || event.radius <= 0.f) continue;
        auto light = lightFrom(event);
        light.lifetime = event.secondary ? .65f : 1.5f;
        if (lights.size() < maxSceneLights) {
            lights.push_back(light);
            continue;
        }

        // Compare the same faded power used by both shaders. Keep existing lights on ties.
        auto weakest = std::min_element(lights.begin(), lights.end(),
            [](const PointLight& a, const PointLight& b) {
                return currentLightPower(a) < currentLightPower(b);
            });
        if (currentLightPower(light) > currentLightPower(*weakest)) *weakest = light;
    }
}

const Lights& Scene::lights() const { return impl_->lights; }

void Scene::drawSkyAndGround(const View& view) const {
    if (!impl_->graphics) impl_->graphics = std::make_unique<Impl::Graphics>();
    impl_->graphics->sky.draw(view);
    impl_->graphics->ground.draw(view, impl_->lights);
}

void Scene::reset() { impl_->lights.clear(); }
} // namespace fw
