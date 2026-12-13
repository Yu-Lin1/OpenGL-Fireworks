#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    ExplosionEvent event;
    event.intensity = 8;
    event.position = {1,2,3};
    auto light = lightFrom(event);
    return light.position!=event.position || light.color!=event.color || light.intensity!=8;
}
