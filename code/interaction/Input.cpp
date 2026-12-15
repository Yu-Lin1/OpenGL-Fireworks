#include "Input.h"
#include <GLFW/glfw3.h>
#include <unordered_map>

namespace fw {
namespace {
struct InputState {
    bool space = false;
    bool del = false;
    bool backspace = false;
    bool f11 = false;
    bool esc = false;
    bool leftMouse = false;
};
} // namespace

Commands pollInput(GLFWwindow* window, bool captureMouse, bool captureKeyboard) {
    Commands cmd{};
    if (!window) return cmd;

    static std::unordered_map<GLFWwindow*, InputState> states;
    auto& prev = states[window];

    auto risingKey = [&](int key, bool& wasPressed) {
        const bool down = glfwGetKey(window, key) == GLFW_PRESS;
        const bool triggered = !captureKeyboard && down && !wasPressed;
        wasPressed = down;
        return triggered;
    };

    const bool leftDown = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
    const bool mouseLaunch = !captureMouse && leftDown && !prev.leftMouse;
    prev.leftMouse = leftDown;

    const bool keyLaunch = risingKey(GLFW_KEY_SPACE, prev.space);
    cmd.launch = mouseLaunch || keyLaunch;

    const bool delReset = risingKey(GLFW_KEY_DELETE, prev.del);
    const bool bsReset = risingKey(GLFW_KEY_BACKSPACE, prev.backspace);
    cmd.reset = delReset || bsReset;

    cmd.toggleFullscreen = risingKey(GLFW_KEY_F11, prev.f11);
    cmd.quit = risingKey(GLFW_KEY_ESCAPE, prev.esc);

    return cmd;
}
} // namespace fw
