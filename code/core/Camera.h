#pragma once
#include "CommonTypes.h"
#include "SceneConfig.h"
#include <memory>
namespace fw {
enum class Shot { Front, Side, Overhead, Low };
struct CameraSettings {
    glm::vec3 fixedEye = scene::eye, fixedTarget = scene::target;
    float duration=24;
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
    void preset(Shot shot);
    Shot shot() const;
    void recordKey();
    void undoKey();
    void clearKeys();
    std::size_t keyCount() const;
    bool play(bool custom);
    float progress() const;
    bool customPath() const;
};
}
