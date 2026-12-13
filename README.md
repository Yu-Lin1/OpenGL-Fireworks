# 三维烟花粒子系统 · 共享开发工程

本阶段提供 C++17、OpenGL 3.3 Core 工程、六人接口和测试入口。启动后显示星空、地面网格、坐标轴和爆炸范围线框，可直接检查场景尺度。粒子、场景、后处理与完整交互仍由各模块开发。

## Windows 快速开始

安装 CMake 3.18+、Ninja 和 MSYS2 MinGW64 的 GCC/G++，确保命令在 PATH 中可用。显卡驱动需支持 OpenGL 3.3。工程已包含[依赖源码](code/dependencies/README.md)，可离线构建。

在仓库根目录打开 PowerShell：

```powershell
.\build.ps1 -Run
```

省略 -Run 只编译和测试。-Headless 跳过需要桌面的图形测试。存在多个 GCC 时可加 -Toolchain 指向 mingw64/bin 目录。脚本只临时调整当前进程 PATH。

## 调试场景与快捷键

![框架运行截图](demo/screenshots/core/inspector.png)

| 操作 | 功能 |
| --- | --- |
| 1 / 2 / 3 / 4 | 自由、固定、环绕、电影运镜。固定模式可选正面、侧面、俯视、仰视 |
| WASD、Q/E、Shift | 自由模式平移、升降、三倍加速 |
| 右键拖动、滚轮、R | 转向、缩放、重置为默认固定视角 |
| F1 / F2 | 分别显示或隐藏调试面板、场景辅助元素 |
| F5 | 重新加载运行目录 shaders/core 下的四个 GLSL 文件。失败时保留旧画面并报告错误 |
| F11 / Esc | 切换全屏、退出 |

### 录制自己的运镜路径

按 2 选择正面，等镜头到位后按 K。再选择侧面或俯视，等镜头到位后再按 K。点击「播放」循环查看，可修改每圈时长或暂停。按 1 切回自由模式后也可从任意位置记录角度和焦距。记录保存在本次运行中，R 会保留记录，退出程序会清空。按 4 播放内置路线，默认每圈 24 秒。运动的是摄像机，场景辅助线保持静态。

中文面板随窗口尺寸调整。Windows 默认读取系统微软雅黑或黑体。缺少中文字体时可将有权使用的中文 TrueType 字体放在 code/assets/fonts/chinese.ttf 后重新构建。

开发时修改源码目录中的着色器后，先运行 `cmake --build build/local --target fw_assets` 复制资源，再按 F5。直接修改构建目录的着色器会在下一次构建时被覆盖。

面板支持调节环绕参数、爆炸范围和高度、模拟速度及垂直同步。暂停会冻结模拟和自动环绕，自由镜头仍可操作。归零 只清零模拟时间。粒子和烟花计数在成员二模块接入前为零。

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
