#include "Fireworks.h"
#include <type_traits>
using namespace fw;
int main() {
    using Pattern = std::vector<Particle>(*)(const FireworkConfig&,glm::vec3,std::uint32_t);
    static_assert(std::is_same_v<decltype(&makePattern), Pattern>);
    Particle p{};
    return p.secondary || p.lifetime <= 0 || p.alpha != 1;
}
