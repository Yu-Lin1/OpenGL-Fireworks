#include <glad/gl.h>
#include "Skybox.h"

namespace fw::scene {
Skybox::Skybox() {
    shader_.load("shaders/scene/skybox.vert", "shaders/scene/skybox.frag");
}

void Skybox::draw(const View& view) const {
    GLint previousDepth;
    GLboolean previousWrite;
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepth);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousWrite);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    shader_.bind();
    shader_.set("inverseViewProjection", glm::inverse(view.projection * glm::mat4(glm::mat3(view.view))));
    triangle_.draw(3);
    glDepthMask(previousWrite);
    glDepthFunc(previousDepth);
}
} // namespace fw::scene
