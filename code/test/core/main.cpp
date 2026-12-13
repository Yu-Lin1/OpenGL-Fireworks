#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    Camera camera;
    camera.setMode(CameraMode::Fixed);
    auto start = camera.view(1).eye;
    camera.update(1);
    if (camera.view(1).eye != start) return 1;
    camera.setMode(CameraMode::Orbit);
    camera.update(1);
    if (camera.view(1).eye == start) return 2;
    camera.setMode(CameraMode::Free);
    auto before = camera.view(1).eye;
    camera.move({0,0,1});
    return before == camera.view(1).eye;
}
