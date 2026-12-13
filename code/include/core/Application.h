#pragma once
#include "common/Types.h"
#include <cstddef>
#include <memory>

namespace fw {
class Application {
public:
    Application();
    ~Application();
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    int run();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
