#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class Camera {
public:
    Camera();
    ~Camera();
    Camera(const Camera&) = delete;
    Camera& operator=(const Camera&) = delete;

    void move(glm::vec3 localMeters); // x 右、y 上、z 前
    void rotate(float yawRadians, float pitchRadians);
    void zoom(float wheelDelta);
    View view(float aspect) const;
    void setMode(CameraMode mode);
    void update(float dt);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
