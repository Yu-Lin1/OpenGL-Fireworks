#pragma once
#include "CommonTypes.h"
#include "SceneConfig.h"
#include <memory>
namespace fw {
struct CameraSettings {
    float speed=12, radius=scene::orbitRadius, height=scene::orbitHeight, rate=.2f;
};
class Camera {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    Camera();
    ~Camera();
    CameraSettings settings;
    void move(glm::vec3 localMeters);
    void rotate(float yawRadians, float pitchRadians);
    void zoom(float wheelDelta);
    View view(float aspect) const;
    void setMode(CameraMode mode);
    CameraMode mode() const;
    float fov() const;
    void update(float dt);
    void reset();
};
}
