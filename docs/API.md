# 六人接口约定

公共命名空间为 `fw`。统一入口为 [Fireworks.h](../code/include/Fireworks.h)，模块实现优先包含各自的头文件。接口变更请同步修改调用示例并运行 check_api。

| 成员 | 头文件目录 | 实现边界 |
|---|---|---|
| 一 | [core](../code/include/core) | Application 管理窗口、上下文、输入分发和时钟。Camera 提供普通和镜像视图。Shader 管理程序对象。 |
| 二 | [particle](../code/include/particle) | ParticleSystem 管理升空、积分、爆炸、回收和批量绘制。 |
| 三 | [effects](../code/include/effects) | makePattern 按种子生成五种形状。applyEffects 修改外观并生成拖尾。 |
| 四 | [scene](../code/include/scene) | Scene 管理天空、地面、Blinn-Phong 和点光源。Water 负责水面几何、波纹和采样。 |
| 五 | [rendering](../code/include/rendering) | PostProcessing 管理反射及 HDR 帧缓冲、高亮提取、高斯模糊、Bloom、色调映射和 Gamma。 |
| 六 | [interaction](../code/include/interaction) | UIManager 汇总面板和快捷键。ShowController 产生自动发射请求。AudioManager 控制发射、爆炸和音乐。 |

## 数据与时序

1. 使用右手系，Y 轴向上，初始相机朝 −Z，湖面 y=0。矩阵按 projection × view × model 相乘。角度用弧度。UI 将 sRGB 色值转换为线性 RGB。只有最终输出做 Gamma 校正。
2. 窗口使用 GLFW 和 OpenGL 3.3 Core。上下文就绪后创建渲染对象，初始化 UI，按帧缓冲像素尺寸调用 resize。窗口最小化时跳过零尺寸渲染。退出前先销毁所有 GPU 对象，再销毁上下文。
3. 每帧先轮询输入。UI 消费控件输入时屏蔽对应的相机操作和场景点击，避免点击按钮发射两次。暂停冻结模拟、音效和表演时钟，仍绘制面板。重置保留当前设置并清空模拟。
4. 发射参数按值保存，count、speed 和 height 均须为正。speed 表示爆炸扩散速度，升空初速度由成员二按高度决定。成员二在爆炸时调用 makePattern，按秒积分重力和阻力，更新 age，达到 lifetime 时回收。每步只对存活火花调用 applyEffects，遍历结束再合并拖尾。二次爆炸禁止递归。
5. 每次 update 返回本步新爆炸。成员一将同一批事件分给场景和音频。成员四在事件位置创建同色光源，随时间衰减并移除。若一帧有多个物理子步，每步都要分发事件。
6. 反射通道使用镜像相机，裁掉水下部分，跳过水面自身。主通道依次绘制天空和地面、水面、透明粒子。粒子开启深度测试，关闭深度写入并在绘制后恢复状态。draw 不推进时间。present 输出到默认帧缓冲，最后绘制 UI 并交换缓冲。

## 所有权与实现方式

各模块由 Application 持有。lights() 返回的引用只读，下一次 update 或 reset 前有效。反射纹理由 PostProcessing 持有，Water 仅在本帧使用，纹理为 0 时采用基础水色。Shader::id() 同样为借用句柄。初始化失败时抛出带资源路径和原因的 std::runtime_error，由 Application 统一处理。

类成员数据放在各自 .cpp 的 Impl 中，析构函数必须在 Impl 定义之后实现。以 Camera 为例：

```cpp
#include "core/Camera.h"
namespace fw {
struct Camera::Impl {
    glm::vec3 eye{0.f, 4.f, 60.f};
};
Camera::Camera() : impl_(std::make_unique<Impl>()) {}
Camera::~Camera() = default;
}
```

[帧调用示例](../code/tests/frame.cpp) 展示接口连接方式。实际主循环还需处理窗口事件、相机移动和交换缓冲。
