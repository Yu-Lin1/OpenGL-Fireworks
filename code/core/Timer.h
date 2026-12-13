#pragma once
#include <chrono>
namespace fw {
class Timer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last_ = Clock::now();
    float elapsed_ = 0.f, fps_ = 0.f;
    int frames_ = 0;
public:
    float tick();
    float fps() const { return fps_; }
};
}
