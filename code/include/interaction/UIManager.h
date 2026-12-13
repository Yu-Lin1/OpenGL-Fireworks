#pragma once
#include "common/Types.h"
#include <cstddef>
#include <memory>
struct GLFWwindow;

namespace fw {
class UIManager {
public:
    UIManager();
    ~UIManager();
    UIManager(const UIManager&) = delete;
    UIManager& operator=(const UIManager&) = delete;

    void initialize(GLFWwindow* window);
    Commands beginFrame(Controls& controls, std::size_t particleCount);
    bool capturesMouse() const;
    bool capturesKeyboard() const;
    void draw();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
