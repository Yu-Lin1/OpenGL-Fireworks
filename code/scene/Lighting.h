#pragma once
#include "core/CommonTypes.h"
namespace fw {
inline PointLight lightFrom(const ExplosionEvent& event) {
    return {event.position, event.color, event.intensity, 0.f, 1.f, event.radius};
}
}
