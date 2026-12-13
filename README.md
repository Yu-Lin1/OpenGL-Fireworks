# 三维烟花粒子系统 · 共享开发工程

本阶段提供 C++17、OpenGL 3.3 Core 工程、六人接口和测试入口。启动后可用三维彩色四面体验证摄像机、着色器和窗口。粒子、场景、后处理与完整交互仍由各模块开发。

## Windows 快速开始

安装 CMake 3.18+、Ninja 和 MSYS2 MinGW64 的 GCC/G++，确保命令在 PATH 中可用。显卡驱动需支持 OpenGL 3.3。工程已包含[依赖源码](code/dependencies/README.md)，可离线构建。

在仓库根目录打开 PowerShell：

```powershell
.\build.ps1 -Run
```

省略 -Run 只编译和测试。-Headless 跳过需要桌面的图形测试。存在多个 GCC 时可加 -Toolchain 指向 mingw64/bin 目录。脚本只临时调整当前进程 PATH。

预览面板可切换环绕、固定和自由视角。自由模式下 WASD 移动，Q/E 升降，按住右键转向。滚轮缩放，F11 切换全屏，Esc 退出。

## 手动构建

```sh
cmake -S code -B build/local -G Ninja -DCMAKE_BUILD_TYPE=Release -DFW_GL_TEST=ON
cmake --build build/local --parallel 6
cd build/local
ctest --output-on-failure
```

运行 build/local 下的 Fireworks。着色器和资源在构建时复制。无桌面的机器可设 FW_GL_TEST=OFF。check_api 对每个公共头文件和[联调示例](code/test/frame.cpp)单独编译。六个模块测试只覆盖已实现的基础功能与数据约定，尚未实现的接口不会参与链接。gl_smoke 创建隐藏窗口、读取绘制结果并检查 GL 错误。

## 开发约定

- 阅读[接口说明](docs/API.md)和[公共类型](code/core/CommonTypes.h)。统一入口为 [Fireworks.h](code/Fireworks.h)。
- 在 code 下对应模块添加 .h 和 .cpp，CMake 自动发现直接子文件。新公共头文件同时加入 Fireworks.h。测试入口在 code/test/模块名/main.cpp。
- 各成员从已同步公共工程的 develop 创建分支，向 develop 提交 PR。避免同时改动公共数据结构。
- 模块截图放在 demo/screenshots/模块名。release 和 demo 预留给最终交付，构建输出留在 build 内。
