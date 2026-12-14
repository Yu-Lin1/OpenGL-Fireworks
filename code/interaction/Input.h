#pragma once
#include "core/CommonTypes.h"
struct GLFWwindow;
namespace fw {
Commands pollInput(GLFWwindow* window, bool captureMouse, bool captureKeyboard);
}
