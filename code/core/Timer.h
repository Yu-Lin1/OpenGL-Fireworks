#pragma once
#include <chrono>
#include <cstdint>
namespace fw {
class Timer {
    using Clock = std::chrono::steady_clock;
    Clock::time_point last_ = Clock::now();
    double total_=0, sample_=0, remainder_=0;
    std::uint64_t frames_=0, steps_=0;
    int recent_=0;
    float fps_=0, scale_=1, ms_=0;
    bool paused_=false;
public:
    static constexpr double step=1.0/120;
    float tick();
    // Feed real elapsed seconds once per frame. Run this many fixed updates.
    int advance(double seconds);
    void reset();
    void setPaused(bool value) { paused_=value; }
    void setScale(float scale);
    bool paused() const { return paused_; }
    float scale() const { return scale_; }
    double time() const { return steps_*step; }
    float fps() const { return fps_; }
    float average() const { return total_>0 ? float(frames_/total_) : 0; }
    float frameMs() const { return ms_; }
};
}
