#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class FireworkShow {
public:
    FireworkShow();
    ~FireworkShow();
    FireworkShow(const FireworkShow&) = delete;
    FireworkShow& operator=(const FireworkShow&) = delete;

    void load(const char* path);
    // 每步只返回本步到期的发射请求，允许同一时刻齐射。
    std::vector<FireworkConfig> update(float dt);
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
