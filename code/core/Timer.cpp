#include "Timer.h"
namespace fw {
float Timer::tick() {
    auto now = Clock::now();
    float dt = std::chrono::duration<float>(now - last_).count();
    last_ = now;
    elapsed_ += dt;
    ++frames_;
    if (elapsed_ >= .5f) {
        fps_ = frames_ / elapsed_;
        elapsed_ = 0.f;
        frames_ = 0;
    }
    return dt;
}
}
