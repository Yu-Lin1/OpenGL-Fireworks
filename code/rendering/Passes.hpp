#pragma once
// 模块内部的全屏通道资源。扩展名使用 .hpp，不进入公共头文件与 check_api 检查。
#include "core/CommonTypes.h"

namespace fw::detail {
// 亮部提取并双向模糊，返回半分辨率辉光纹理；0 表示输入无效。
unsigned int blurHighlights(unsigned int hdrTexture, int passes);
// 合成辉光、曝光、色调映射与 Gamma，绘制到当前绑定的帧缓冲。
void toneMap(unsigned int scene, unsigned int glow, const RenderSettings& settings);
// 计数由 PostProcessing 实例维护，最后一个实例销毁时才释放通道资源。
void retainPasses();
// 在上下文销毁前释放内部着色器与帧缓冲。没有当前上下文时直接返回。
void releasePasses();
} // namespace fw::detail
