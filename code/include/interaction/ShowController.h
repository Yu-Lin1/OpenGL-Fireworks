#pragma once
#include "common/Types.h"
#include <cstddef>
#include <memory>

namespace fw {
class ShowController {
public:
    ShowController();
    ~ShowController();
    ShowController(const ShowController&) = delete;
    ShowController& operator=(const ShowController&) = delete;

    // 每步只返回本步到期的发射请求，允许同一时刻齐射。
    std::vector<FireworkConfig> update(float dt, const FireworkConfig& base);
    void reset();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
