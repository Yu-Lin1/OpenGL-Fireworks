#include "HDR.h"
#include "Passes.hpp"

namespace fw {
void toneMap(unsigned int scene, unsigned int glow, const RenderSettings& settings) {
    detail::toneMap(scene, glow, settings);
}
} // namespace fw
