#include "Camera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
namespace fw {
struct Camera::Impl {
    CameraMode mode=CameraMode::Free;
    glm::vec3 eye=scene::eye, start=eye, destination=eye;
    float pitch=std::atan2(scene::target.y-eye.y,eye.z), yaw=0;
    float desiredPitch=pitch, desiredYaw=0, startPitch=pitch, startYaw=0;
    float angle=0, transition=1, fov=scene::fov;
    glm::vec3 forward() const {
        return {std::sin(yaw)*std::cos(pitch),std::sin(pitch),-std::cos(yaw)*std::cos(pitch)};
    }
};
Camera::Camera() : impl_(std::make_unique<Impl>()) {}
Camera::~Camera() = default;
CameraMode Camera::mode() const { return impl_->mode; }
float Camera::fov() const { return impl_->fov; }
void Camera::reset() {
    *impl_=Impl{};
    settings={};
    setMode(CameraMode::Fixed);
}
void Camera::setMode(CameraMode next) {
    auto& c=*impl_;
    if (c.mode==next) return;
    c.mode=next;
    c.start=c.destination=c.eye;
    c.startPitch=c.desiredPitch=c.pitch;
    c.startYaw=c.desiredYaw=c.yaw;
    c.transition=0;
    c.angle=std::atan2(c.eye.x,c.eye.z);
}
void Camera::move(glm::vec3 d) {
    if (mode()!=CameraMode::Free) return;
    auto& c=*impl_;
    glm::vec3 up(0,1,0), f=c.forward();
    c.eye+=glm::normalize(glm::cross(f,up))*d.x+up*d.y+f*d.z;
    c.eye.y=std::max(c.eye.y,scene::lake+.5f);
}
void Camera::rotate(float yaw,float pitch) {
    if (mode()!=CameraMode::Free) return;
    impl_->desiredYaw+=yaw;
    impl_->desiredPitch=std::clamp(impl_->desiredPitch+pitch,-1.55f,1.55f);
}
void Camera::zoom(float delta) {
    impl_->fov=std::clamp(impl_->fov-2*delta,20.f,90.f);
}
void Camera::update(float dt) {
    auto& c=*impl_;
    dt=std::max(0.f,dt);
    if (mode()==CameraMode::Free) {
        float k=1-std::exp(-18*dt);
        c.yaw+=k*(c.desiredYaw-c.yaw);
        c.pitch+=k*(c.desiredPitch-c.pitch);
        return;
    }
    c.destination=scene::eye;
    if (mode()==CameraMode::Orbit) {
        c.angle+=settings.rate*dt;
        c.destination={settings.radius*std::sin(c.angle),std::max(.5f,settings.height),
                       settings.radius*std::cos(c.angle)};
    }
    c.transition=std::min(1.f,c.transition+dt/.7f);
    float t=glm::smoothstep(0.f,1.f,c.transition);
    // Interpolate around the viewing target to avoid crossing through the burst.
    float r0=std::hypot(c.start.x,c.start.z);
    float r1=std::hypot(c.destination.x,c.destination.z);
    float azimuth=std::atan2(c.start.x,c.start.z);
    float delta=std::atan2(c.destination.x,c.destination.z)-azimuth;
    float a=azimuth+std::remainder(delta,6.2831853f)*t;
    float r=glm::mix(r0,r1,t);
    c.eye=t>=1 ? c.destination : glm::vec3(r*std::sin(a),glm::mix(c.start.y,c.destination.y,t),r*std::cos(a));
    auto d=scene::target-c.destination;
    float yaw=std::atan2(d.x,-d.z);
    c.yaw=c.startYaw+t*std::remainder(yaw-c.startYaw,6.2831853f);
    c.pitch=glm::mix(c.startPitch,std::atan2(d.y,std::hypot(d.x,d.z)),t);
}
View Camera::view(float aspect) const {
    auto& c=*impl_;
    return {glm::lookAt(c.eye,c.eye+c.forward(),{0,1,0}),
            glm::perspective(glm::radians(c.fov),std::max(.001f,aspect),scene::nearPlane,scene::farPlane),c.eye};
}
}
