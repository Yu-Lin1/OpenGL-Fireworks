#pragma once
#include "common/Types.h"
#include <cstddef>
#include <memory>

namespace fw {
class AudioManager {
public:
    AudioManager();
    ~AudioManager();
    AudioManager(const AudioManager&) = delete;
    AudioManager& operator=(const AudioManager&) = delete;

    void configure(bool sound, bool music, bool paused);
    void onLaunch(const FireworkConfig& config);
    void onExplosion(const ExplosionEvent& event);
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
