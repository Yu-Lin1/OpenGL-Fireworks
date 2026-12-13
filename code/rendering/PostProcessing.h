#pragma once
#include "core/CommonTypes.h"
#include <cstddef>
#include <memory>

namespace fw {
class PostProcessing {
public:
    PostProcessing();
    ~PostProcessing();
    PostProcessing(const PostProcessing&) = delete;
    PostProcessing& operator=(const PostProcessing&) = delete;

    void resize(int width, int height);
    void beginReflection();
    ReflectionMap endReflection(const View& mirrored);
    void beginHDR();
    void present(const RenderSettings& settings);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
