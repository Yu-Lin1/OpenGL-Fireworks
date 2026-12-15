# 渲染模块（成员五）

实现 [PostProcessing.h](PostProcessing.h) 约定的反射、HDR、Bloom、色调映射与 Gamma，并对外提供
[Bloom.h](Bloom.h)、[HDR.h](HDR.h) 两个独立入口，以及 [Reflection.h](Reflection.h) 的镜像视图矩阵。
[Framebuffer.h](Framebuffer.h) 的 `FramebufferView` 为预留的帧缓冲视图结构，当前流程不读取。

## 文件

| 文件 | 内容 |
| --- | --- |
| `PostProcessing.cpp` | 反射 FBO、最高 4 倍多重采样的 HDR FBO（按 `GL_MAX_SAMPLES` 回落单采样）、解析纹理与 `present` 编排 |
| `Passes.cpp` / `Passes.hpp` | 模块内部的全屏通道资源（着色器、空 VAO、Bloom 乒乓 FBO），`.hpp` 不进公共头文件 |
| `Bloom.cpp` | `blurHighlights` 转发到内部实现 |
| `HDR.cpp` | `toneMap` 转发到内部实现 |
| `Reflection.h` | `mirrorView`：按水面高度翻转视图矩阵与相机位置，纯 CPU 计算 |
| `../shaders/rendering/` | `screen.vert` `bright.frag` `blur.frag` `tonemap.frag` 为管线着色器；`sky` `cube` `water` `spark` 为测试场景着色器 |

## 每帧调用顺序

```cpp
post.resize(framebufferWidth, framebufferHeight);   // 帧缓冲像素尺寸，最小化时跳过
if (settings.reflection) {
    const View mirror = mirrorView(camera.view(aspect), scene::lake);
    post.beginReflection();
    drawWorld(mirror);                               // 天空、地面、粒子；不画水面
    map = post.endReflection(mirror);                // texture 与 projection × view
}
post.beginHDR();
drawWorld(view);
water.draw(view, scene.lights(), map, time, settings);
post.present(settings);                              // 解析、Bloom、色调映射、Gamma
ui.draw();
```

## 约定

- 渲染目标全部为 `GL_RGBA16F`，中间通道保持线性；Gamma 只在 `present` 内做一次。
- 反射纹理为半分辨率的普通 `GL_TEXTURE_2D`，采样坐标 `uv = clip.xy / clip.w * .5 + .5`，不做垂直翻转。
- HDR 通道优先使用 4 倍多重采样 renderbuffer；`GL_MAX_SAMPLES` 不足 2 时回落到单采样纹理，
  两种情况都由 `glBlitFramebuffer` 解析到单采样纹理后再采样辉光。颜色附件按类型分别释放。
- `beginReflection` 在开启背面剔除时临时把绕序翻转为 `GL_CW`，`endReflection` 按入口记录的绕序恢复，
  不会把调用方的 `GL_CW` 改成 `GL_CCW`。
- 反射通道默认启用 `GL_CLIP_DISTANCE0` 裁剪水面以下几何，仅在该通道生效。场景与粒子的顶点着色器需写入
  `gl_ClipDistance[0] = 顶点世界坐标 y`；天空这类必须保留的全屏几何写一个大正值。若某个模块暂未支持，
  可调用 `PostProcessing::setReflectionClip(false)` 关闭。
- 通道入口保存、出口回滚调用方的绘制状态：视口、绕序、深度测试与掩码、混合、剔除、裁剪距离、
  当前程序、活动纹理单元与清除色。`present` 之后可以直接画 UI。
- `toneMap` 绘制到调用方当前绑定的帧缓冲，`present` 负责绑定默认帧缓冲并设置视口。
- 构造函数不调用 GL；析构函数在上下文仍然有效时释放帧缓冲与内部通道资源，上下文已销毁时只清句柄。
- 内部通道资源由所有 `PostProcessing` 实例共享，引用计数归零时才释放；允许多实例共存。

## 接入约定

- 粒子：主通道绘制前 `beginHDR` 已关闭 `GL_BLEND`，需要混合的粒子自行开启 `glBlendFunc` 并在结束时还原。
- 粒子：辉光从亮度阈值 0.85 起算（`Passes.cpp` 的 `kThreshold`），颜色乘以大于 1 的强度才会出现光晕；
  测试场景用 1.4–3.2 的火花强度配合 7.0 的核心强度。
- 水面：反射纹理由本模块持有，只在本帧内借用，不要缓存句柄或跨帧复用；`texture == 0` 表示反射关闭，
  水面应退回深水色。测试着色器使用的 uniform 为 `reflectionTexture`、`reflectionProjection`、
  `reflectionEnabled`、`rippleEnabled`、`time`、`eye`，接入时保持同名便于联调。

## 测试

```powershell
.\build.ps1                          # ctest 跑 test_rendering 的 CPU 检查
cd build\local
.\test_rendering.exe --check         # 反射、裁剪、Bloom、曝光、Gamma、绘制状态的 OpenGL 断言
.\test_rendering.exe --capture       # 导出 5 张 1280×720 位图到运行目录下 capture\
.\test_rendering.exe --capture 目录   # 指定输出目录
.\test_rendering.exe --preview       # 预览：1/2/3 切换 Bloom、反射、HDR，4 加入跨水面柱体与水下方块
```

`--check` 覆盖：反射纹理半分辨率与矩阵、反射纹理朝向不翻转、水下裁剪开关两种状态的像素差、
跨水面柱体的倒影长度、核心高亮、Bloom 光晕、曝光与 Gamma 单调性、关闭 HDR 的削顶、
绘制状态回滚、反复 resize 与多实例共存。

`--capture` 的位图与 `demo/screenshots/rendering/` 中的 PNG 一一对应：`01-reflection-bloom`、
`02-bloom-off`、`03-reflection-off`、`04-underwater-clip`（裁剪开）、`05-underwater-clip-off`
（裁剪关，水下几何会污染倒影）。截图在仓库内以 PNG 保存。
