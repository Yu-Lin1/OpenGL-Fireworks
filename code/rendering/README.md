# 渲染模块（成员五）

实现 [PostProcessing.h](PostProcessing.h) 约定的反射、HDR、Bloom、色调映射与 Gamma，并对外提供
[Bloom.h](Bloom.h) 与 [HDR.h](HDR.h) 两个独立入口。

## 文件

| 文件 | 内容 |
| --- | --- |
| `PostProcessing.cpp` | 反射 FBO、4 倍多重采样的 HDR FBO、解析纹理与 `present` 编排 |
| `Passes.cpp` / `Passes.hpp` | 模块内部的全屏通道资源（着色器、空 VAO、Bloom 乒乓 FBO），`.hpp` 不进公共头文件 |
| `Bloom.cpp` | `blurHighlights` 转发到内部实现 |
| `HDR.cpp` | `toneMap` 转发到内部实现 |
| `../shaders/rendering/` | `screen.vert` `bright.frag` `blur.frag` `tonemap.frag` 为管线着色器；`sky` `cube` `water` 为测试场景着色器 |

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
- HDR 通道使用 4 倍多重采样 renderbuffer，`present` 先用 `glBlitFramebuffer` 解析到单采样纹理再采样辉光。
- `beginReflection` 会在开启背面剔除时临时把绕序翻转为 `GL_CW`，`endReflection` 恢复。
- 反射通道默认启用 `GL_CLIP_DISTANCE0` 裁剪水面以下几何，场景与粒子的顶点着色器需写入
  `gl_ClipDistance[0] = 顶点世界坐标 y`。若某个模块暂未支持，可调用
  `PostProcessing::setReflectionClip(false)` 关闭。
- `toneMap` 绘制到调用方当前绑定的帧缓冲，`present` 负责绑定默认帧缓冲并设置视口。
- 构造函数不调用 GL；析构函数在上下文仍然有效时释放帧缓冲与内部通道资源。

## 测试

```powershell
.\build.ps1                       # ctest 跑 test_rendering 的 CPU 检查
cd build\local
.\test_rendering.exe --check      # 反射、裁剪、Bloom、曝光、反射增亮的 OpenGL 断言
.\test_rendering.exe --capture    # 导出 4 张 1280×720 位图到 build\local\capture
.\test_rendering.exe --preview    # 打开预览，1/2/3 切换 Bloom、反射、HDR
```

`--capture` 生成的位图可用 `demo/screenshots/rendering/` 中的 PNG 对照，截图在仓库内以 PNG 保存。
