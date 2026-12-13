#include "Camera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
namespace fw {
struct Camera::Impl {
    CameraMode mode = CameraMode::Free;
    glm::vec3 eye{0, 1, 5};
    float yaw = 0, pitch = -.18f, fov = 55, angle = 0;
    glm::vec3 forward() const {
        return {std::sin(yaw)*std::cos(pitch), std::sin(pitch), -std::cos(yaw)*std::cos(pitch)};
    }
};
Camera::Camera() : impl_(std::make_unique<Impl>()) {}
Camera::~Camera() = default;
void Camera::setMode(CameraMode mode) { impl_->mode = mode; }
void Camera::update(float dt) { if (impl_->mode == CameraMode::Orbit) impl_->angle += dt*.45f; }
void Camera::move(glm::vec3 d) {
    if (impl_->mode != CameraMode::Free) return;
    glm::vec3 up(0,1,0), f = impl_->forward();
    impl_->eye += glm::normalize(glm::cross(f,up))*d.x + up*d.y + f*d.z;
}
void Camera::rotate(float yaw, float pitch) {
    if (impl_->mode != CameraMode::Free) return;
    impl_->yaw += yaw;
    impl_->pitch = std::clamp(impl_->pitch + pitch,-1.55f,1.55f);
}
void Camera::zoom(float wheel) { impl_->fov = std::clamp(impl_->fov-wheel*2,20.f,90.f); }
View Camera::view(float aspect) const {
    float a = impl_->mode == CameraMode::Orbit ? impl_->angle : 0.f;
    bool free = impl_->mode == CameraMode::Free;
    glm::vec3 eye = free ? impl_->eye : glm::vec3(5*std::sin(a),2,5*std::cos(a));
    glm::vec3 target = free ? eye + impl_->forward() : glm::vec3(0);
    return {glm::lookAt(eye,target,{0,1,0}),
            glm::perspective(glm::radians(impl_->fov),aspect,.05f,1000.f),eye};
}
}
