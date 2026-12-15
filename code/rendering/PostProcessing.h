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

    // 反射通道用 gl_ClipDistance[0] 裁掉水面以下几何，默认开启。
    // 场景与粒子的顶点着色器需写入 gl_ClipDistance[0] = 顶点世界坐标 y。
    void setReflectionClip(bool enabled);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace fw
