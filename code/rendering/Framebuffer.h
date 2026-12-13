#pragma once
#include "core/CommonTypes.h"
namespace fw {
struct FramebufferView { unsigned int fbo = 0, color = 0, depth = 0; int width = 0, height = 0; };
}
