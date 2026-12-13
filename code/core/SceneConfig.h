#pragma once
#include <glm/glm.hpp>
namespace fw::scene {
inline constexpr int width=1280, height=720;
inline constexpr float lake=0, gravity=9.81f, fov=55, nearPlane=.1f, farPlane=1000;
inline constexpr float burstHeight=40, burstRadius=15, orbitRadius=90, orbitHeight=15;
inline constexpr glm::vec3 origin{0,lake,0}, eye{0,8,90}, target{0,25,0};
}
