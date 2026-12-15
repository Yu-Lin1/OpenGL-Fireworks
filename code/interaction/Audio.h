#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class Audio {
public:
    Audio();
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    void configure(AudioSettings settings, bool paused);
    void onLaunch(const LaunchEvent& event);
    void onExplosion(const ExplosionEvent& event);
    void reset();
    std::size_t acceptedCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
