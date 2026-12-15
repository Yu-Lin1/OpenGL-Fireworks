#include <glad/gl.h>
#include "Water.h"
#include "LakeGeometry.h"
#include "Lighting.h"
#include "SceneMesh.h"
#include "core/Shader.h"
#include <algorithm>

namespace fw {
struct Water::Impl {
    struct Graphics {
        Shader shader;
        scene::Mesh surface;
        Graphics() {
            shader.load("shaders/scene/water.vert", "shaders/scene/water.frag");
            std::vector<scene::Vertex> vertices;
            constexpr int steps = scene::shoreSegments;
            auto point = [](int step, float side) {
                const float z = scene::farShore + (scene::nearShore - scene::farShore) * step / steps;
                constexpr float bankOverlap = 7.f;
                const float left = scene::bankX(z, -1.f) - bankOverlap;
                const float right = scene::bankX(z, 1.f) + bankOverlap;
                const float x = side < 0.f ? left : right;
                // Water uses the mesh's secondary attribute for distances to the three banks.
                return scene::Vertex{{x, scene::lake, z},
                    {x - left - bankOverlap, right - x - bankOverlap,
                     std::min(z - scene::farShore, scene::nearShore - z)}, 0.f};
            };
            for (int i = 0; i < steps; ++i) {
                const auto a = point(i,-1.f), b = point(i+1,-1.f);
                const auto c = point(i+1,1.f), d = point(i,1.f);
                vertices.insert(vertices.end(), {a,b,c,a,c,d});
            }
            surface.upload(vertices);
        }
    };
    std::unique_ptr<Graphics> graphics;
};

Water::Water() : impl_(std::make_unique<Impl>()) {}
Water::~Water() = default;

void Water::draw(const View& view, const Lights& lights, ReflectionMap reflection,
                 float simulationTime, const RenderSettings& settings) const {
    if (!impl_->graphics) impl_->graphics = std::make_unique<Impl::Graphics>();
    const auto& graphics = *impl_->graphics;
    const auto& shader = graphics.shader;
    shader.bind();
    shader.set("viewProjection", view.projection * view.view);
    shader.set("reflectionProjection", reflection.viewProjection);
    shader.set("eye", view.eye);
    shader.set("time", simulationTime);
    shader.set("rippleEnabled", settings.ripples ? 1.f : 0.f);
    shader.set("reflectionEnabled", settings.reflection && reflection.texture ? 1.f : 0.f);
    static const Lights noLights;
    bindSceneLights(shader, settings.dynamicLighting ? lights : noLights);
    GLint activeTexture, previousTexture;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glBindTexture(GL_TEXTURE_2D, settings.reflection ? reflection.texture : 0);
    glUniform1i(glGetUniformLocation(shader.id(), "reflectionTexture"), 0);
    graphics.surface.draw();
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(activeTexture);
}
} // namespace fw
