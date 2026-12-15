#include "Bloom.h"
#include "Passes.hpp"

namespace fw {
unsigned int blurHighlights(unsigned int hdrTexture, int passes) {
    return detail::blurHighlights(hdrTexture, passes);
}
} // namespace fw
