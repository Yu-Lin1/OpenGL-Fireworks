#include "Timer.h"
#include <algorithm>
#include <cmath>
namespace fw {
float Timer::tick() {
    auto now=Clock::now();
    double dt=std::chrono::duration<double>(now-last_).count();
    last_=now;
    total_+=dt;
    sample_+=dt;
    ms_=float(dt*1000);
    ++frames_;
    ++recent_;
    if (sample_>=.5) {
        fps_=float(recent_/sample_);
        recent_=0;
        sample_=0;
    }
    return float(dt);
}
void Timer::setScale(float scale) { scale_=std::clamp(scale,.25f,2.f); }
void Timer::reset() { steps_=0; remainder_=0; }
int Timer::advance(double seconds) {
    if (paused_ || seconds<=0 || !std::isfinite(seconds)) return 0;
    // Cap catch-up after a debugger break or window drag.
    remainder_+=std::min(seconds,.25)*scale_;
    int n=int(std::floor(remainder_/step+1e-9));
    remainder_-=n*step;
    steps_+=n;
    return n;
}
}
