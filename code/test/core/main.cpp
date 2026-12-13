#include "Fireworks.h"
#include <cmath>
#include <iostream>

#define CHECK(expr) do { if (!(expr)) { std::cerr << #expr << '\n'; return 1; } } while (0)
int main() {
    using namespace fw;
    Timer t;
    CHECK(t.advance(1./240)==0);
    CHECK(t.advance(1./240)==1);
    t.reset();
    for (int i=0;i<144;++i) t.advance(1./144);
    CHECK(std::abs(t.time()-1)<1e-8);
    t.setPaused(true);
    CHECK(t.advance(.2)==0 && t.time()==1);
    t.reset();
    CHECK(t.time()==0 && t.paused());
    t.setPaused(false);
    t.setScale(3);
    CHECK(t.advance(1)==60);
    t.setScale(0);
    CHECK(t.advance(.2)==6);
    Camera camera;
    camera.reset();
    CHECK(camera.view(1).eye==scene::eye);
    camera.setMode(CameraMode::Orbit);
    CHECK(camera.view(1).eye==scene::eye);
    camera.update(.35f);
    CHECK(camera.view(1).eye.y>scene::eye.y && camera.view(1).eye.y<scene::orbitHeight);
    camera.update(.35f);
    auto pos=camera.view(1).eye;
    CHECK(std::abs(std::hypot(pos.x,pos.z)-scene::orbitRadius)<.001f);
    camera.setMode(CameraMode::Free);
    CHECK(camera.view(1).eye==pos);
    camera.move({0,-100,0});
    CHECK(camera.view(1).eye.y>scene::lake);
    camera.rotate(0,100);
    camera.update(1);
    CHECK(std::isfinite(camera.view(1).view[0][0]));
    camera.zoom(500);
    CHECK(camera.fov()==20);
    camera.setMode(CameraMode::Fixed);
    camera.update(1);
    CHECK(camera.view(1).eye==scene::eye);
    camera.reset();
    CHECK(camera.fov()==scene::fov);
    CHECK(!camera.play(true));
    camera.recordKey();
    camera.preset(Shot::Side);
    camera.update(1);
    CHECK(camera.view(1).eye.x==90);
    camera.recordKey();
    camera.preset(Shot::Overhead);
    camera.update(1);
    CHECK(camera.view(1).eye.y>100);
    camera.preset(Shot::Low);
    camera.update(1);
    CHECK(camera.view(1).eye.y<2);
    CHECK(camera.play(true));
    camera.update(.7f);
    CHECK(glm::length(camera.view(1).eye-scene::eye)<.001f);
    camera.update(camera.settings.duration/2);
    CHECK(camera.view(1).eye.x==90);
    camera.update(camera.settings.duration/2);
    CHECK(glm::length(camera.view(1).eye-scene::eye)<.001f);
    camera.undoKey();
    CHECK(camera.keyCount()==1 && !camera.play(true));
    camera.clearKeys();
    CHECK(camera.keyCount()==0 && camera.play(false));
    for (int i=0;i<300;++i) {
        camera.update(.1f);
        auto v=camera.view(1);
        CHECK(v.eye.y>=.5f && std::isfinite(v.view[0][0]));
    }
}
