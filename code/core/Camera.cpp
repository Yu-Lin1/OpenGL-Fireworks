#include "Camera.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>
namespace fw {
namespace {
struct Key {
    glm::vec3 eye;
    float yaw, pitch, fov;
};
glm::vec3 viewpoint(Shot shot) {
    switch (shot) {
        case Shot::Side: return {90,12,0};
        case Shot::Overhead: return {0,110,32};
        case Shot::Low: return {0,1.2f,75};
        default: return scene::eye;
    }
}
Key look(glm::vec3 eye,float fov) {
    auto d=scene::target-eye;
    return {eye,std::atan2(d.x,-d.z),std::atan2(d.y,std::hypot(d.x,d.z)),fov};
}
template<class T> T spline(T a,T b,T c,T d,float t) {
    return .5f*(2.f*b+(c-a)*t+(2.f*a-5.f*b+4.f*c-d)*t*t+
                 (3.f*(b-c)+d-a)*t*t*t);
}
// Closed Catmull-Rom path. Unwrap adjacent headings before interpolation.
Key sample(const std::vector<Key>& keys,float phase) {
    auto n=keys.size();
    float u=phase*float(n);
    auto i=std::size_t(u)%n;
    float t=u-std::floor(u);
    auto a=keys[(i+n-1)%n], b=keys[i], c=keys[(i+1)%n], d=keys[(i+2)%n];
    auto nearAngle=[](float ref,float angle){return ref+std::remainder(angle-ref,6.2831853f);};
    a.yaw=nearAngle(b.yaw,a.yaw);
    c.yaw=nearAngle(b.yaw,c.yaw);
    d.yaw=nearAngle(c.yaw,d.yaw);
    auto eye=spline(a.eye,b.eye,c.eye,d.eye,t);
    eye.y=std::max(scene::lake+.5f,eye.y);
    return {eye,spline(a.yaw,b.yaw,c.yaw,d.yaw,t),
        std::clamp(spline(a.pitch,b.pitch,c.pitch,d.pitch,t),-1.55f,1.55f),
        std::clamp(spline(a.fov,b.fov,c.fov,d.fov,t),20.f,90.f)};
}
}
struct Camera::Impl {
    Shot shot=Shot::Front;
    std::vector<Key> keys, path;
    bool custom=false;
    float phase=0, startFov=scene::fov;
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
    auto keys=std::move(impl_->keys);
    *impl_=Impl{};
    impl_->keys=std::move(keys);
    settings={};
    setMode(CameraMode::Fixed);
}
Shot Camera::shot() const { return impl_->shot; }
void Camera::preset(Shot s) {
    if (mode()==CameraMode::Fixed && shot()==s) return;
    impl_->shot=s;
    if (mode()==CameraMode::Fixed) setMode(CameraMode::Free);
    setMode(CameraMode::Fixed);
}
void Camera::recordKey() {
    auto& c=*impl_;
    c.keys.push_back({c.eye,c.yaw,c.pitch,c.fov});
}
void Camera::undoKey() {
    if (impl_->keys.empty()) return;
    if (customPath()) setMode(CameraMode::Free);
    impl_->keys.pop_back();
}
void Camera::clearKeys() {
    if (customPath()) setMode(CameraMode::Free);
    impl_->keys.clear();
}
std::size_t Camera::keyCount() const { return impl_->keys.size(); }
float Camera::progress() const { return impl_->phase; }
bool Camera::customPath() const { return mode()==CameraMode::Cinematic && impl_->custom; }
bool Camera::play(bool custom) {
    auto& c=*impl_;
    if (custom && c.keys.size()<2) return false;
    setMode(CameraMode::Free);
    c.custom=custom;
    c.phase=0;
    c.path=custom ? c.keys : std::vector<Key>{
        look(scene::eye,55),look({63,16,62},50),look({92,42,-9},48),
        look({38,75,-81},46),look({-52,48,-78},49),
        look({-95,14,-10},47),look({-68,4,64},52)};
    c.mode=CameraMode::Cinematic;
    c.start=c.eye;
    c.startPitch=c.pitch;
    c.startYaw=c.yaw;
    c.startFov=c.fov;
    c.transition=0;
    return true;
}
void Camera::setMode(CameraMode next) {
    auto& c=*impl_;
    if (c.mode==next) return;
    if (next==CameraMode::Cinematic) { play(false); return; }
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
    if (mode()==CameraMode::Cinematic) {
        float blend=std::min(dt,(1.f-c.transition)*.7f);
        c.transition=std::min(1.f,c.transition+dt/.7f);
        c.phase=std::fmod(c.phase+(dt-blend)/std::max(1.f,settings.duration),1.f);
        auto k=sample(c.path,c.phase);
        if (!c.custom) k=look(k.eye,k.fov);
        float t=glm::smoothstep(0.f,1.f,c.transition);
        c.eye=glm::mix(c.start,k.eye,t);
        c.yaw=c.startYaw+t*std::remainder(k.yaw-c.startYaw,6.2831853f);
        c.pitch=glm::mix(c.startPitch,k.pitch,t);
        c.fov=glm::mix(c.startFov,k.fov,t);
        return;
    }
    c.destination=c.shot==Shot::Front ? settings.fixedEye : viewpoint(c.shot);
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
    auto d=(mode()==CameraMode::Fixed ? settings.fixedTarget : scene::target)-c.destination;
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
