#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    Firework f{};
    LaunchEvent event{f.config.origin, f.config.color, f.config.type, 3, 4, 5};
    return event.position != f.config.origin || event.time != 5 || f.rocket.age != 0;
}
