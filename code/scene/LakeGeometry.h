#pragma once
#include <cmath>

namespace fw::scene {
inline constexpr float farShore = -125.f;
inline constexpr float nearShore = 176.f;
inline constexpr int shoreSegments = 180;

inline float bankX(float z, float side) {
    const auto cove = [z](float center, float width) {
        const float offset = (z - center) / width;
        return std::exp(-offset * offset);
    };
    const float detail = 1.35f * std::sin(z * .184f + side) +
                         .65f * std::cos(z * .317f - side);
    const float bend = side < 0.f
        ? 12.f * cove(29.f,31.f) - 11.f * cove(-39.f,19.f)
        : 13.f * cove(-27.f,30.f) - 12.f * cove(32.f,15.f);
    return side * (58.f + 5.f * std::sin(z * .037f + side) + bend + detail);
}
} // namespace fw::scene
