#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>
struct GLFWwindow;

namespace fw {
class GUI {
public:
    GUI();
    ~GUI();
    GUI(const GUI&) = delete;
    GUI& operator=(const GUI&) = delete;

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
