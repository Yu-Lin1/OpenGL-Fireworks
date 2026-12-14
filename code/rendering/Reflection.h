#pragma once
#include "core/CommonTypes.h"
namespace fw {
inline View mirrorView(const View& camera, float waterY) {
    glm::mat4 reflection(1.f);
    reflection[1][1] = -1.f;
    reflection[3][1] = 2.f * waterY;
    View result = camera;
    result.view = camera.view * reflection;
    result.eye.y = 2.f * waterY - camera.eye.y;
    return result;
}
}
