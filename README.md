# 三维烟花粒子系统 · 共享开发工程

启动后进入湖畔夜景。右侧中文控制台提供手动发射、三套自动表演、音效以及 HDR、Bloom、湖面倒影和动态灯光的开关。可通过 `--framework` 进入原有的框架调试场景。

## Windows 快速开始

安装 CMake 3.18+、Ninja 和 MSYS2 MinGW64 的 GCC/G++，确保命令在 PATH 中可用。显卡驱动需支持 OpenGL 3.3。工程已包含[依赖源码](code/dependencies/README.md)，可离线构建。

在仓库根目录打开 PowerShell：

```powershell
.\build.ps1 -Run
```

省略 -Run 只编译和测试。-Headless 跳过需要桌面的图形测试。存在多个 GCC 时可加 -Toolchain 指向 mingw64/bin 目录。脚本只临时调整当前进程 PATH。

## 烟花表演

| 操作 | 功能 |
| --- | --- |
| 空格或点击场景 | 手动发射。也可以点击面板上的「发射烟花」。按钮下方的 X 改左右位置，Z 改前后位置，预设表演沿用各自的发射点。 |
| 自动烟花表演 | 选择经典、浪漫或终章后勾选。切换曲目或重新勾选会从第一组烟花开始播放。 |
| 暂停、Delete | 暂停和继续使用面板按钮。Delete 清空现有烟花和光源并重置模拟。自动模式将在下一帧重新开始。 |
| 1 / 2 / 3 / 4 | 自由、固定、环绕、电影视角。自由模式下用 WASD、Q/E 和右键拖动。滚轮缩放。 |
| F1 | 显示或隐藏控制台。隐藏后仍可按空格发射。 |
| R、F11、Esc | 重置相机、切换全屏、退出。 |

## 调试场景与快捷键

在 `build/local` 下运行 `Fireworks.exe --framework` 打开原有的开发面板。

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

运行 build/local 下的 Fireworks。着色器和资源在构建时复制。无桌面的机器可设 FW_GL_TEST=OFF。check_api 对每个公共头文件和[联调示例](code/test/frame.cpp)单独编译。六个模块测试只覆盖已实现的基础功能与数据约定，尚未实现的接口不会参与链接。gl_smoke 创建隐藏窗口，验证正式主循环中的手动发射、暂停、重置、曲目切换、爆炸和渲染。framework_smoke 检查原有的调试窗口。

## 开发约定

- 阅读[接口说明](docs/API.md)和[公共类型](code/core/CommonTypes.h)。统一入口为 [Fireworks.h](code/Fireworks.h)。
- 在 code 下对应模块添加 .h 和 .cpp，CMake 自动发现直接子文件。新公共头文件同时加入 Fireworks.h。测试入口在 code/test/模块名/main.cpp。
- 各成员从已同步公共工程的 develop 创建分支，向 develop 提交 PR。避免同时改动公共数据结构。
- 模块截图放在 demo/screenshots/模块名。release 和 demo 预留给最终交付，构建输出留在 build 内。
