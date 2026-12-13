# 三维烟花粒子系统 · 公共接口

本仓库当前提供 C++17 接口、协作约定和编译检查。各成员在 code/src 对应目录添加实现。尚无可执行程序。

- [公共类型及默认值](code/include/common/Types.h)
- [模块分工及调用约定](docs/API.md)
- [一帧的完整调用示例](code/tests/frame.cpp)

## 验证接口

在仓库根目录使用 CMake 3.18+ 和 C++17 编译器执行

```sh
cmake -S code -B build
cmake --build build --target check_api
```

检查覆盖每个头文件的独立引用和示例的类型匹配，不链接各模块。首次配置若找不到 GLM，会下载并校验 GLM 1.0.1。离线时给第一条命令追加 `-DGLM_INCLUDE_DIR=C:/libs/glm-1.0.1`，目录内应有 glm/glm.hpp。

Windows 使用 MSYS2 MinGW64 时，请将 mingw64/bin 放在 usr/bin 及其他工具链之前，再用 Ninja 配置。若 CMake 已缓存失败的检测结果，可用 -B out 指定新的构建目录，构建时也使用 out。
