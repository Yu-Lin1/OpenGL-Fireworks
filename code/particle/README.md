# 成员二：核心粒子系统与物理模拟 (`code/particle/`)

## 模块结构

- `Particle.h` / `Particle.cpp`：粒子物理积分（重力、指数空气阻力）、基础透明度与拖尾视觉衰减、寿命与湖面碰撞判定。
- `Firework.h` / `Firework.cpp`：发射参数校验、含阻力的解析/牛顿迭代升空初速度求解、火箭弹构建与 `LaunchEvent` / `ExplosionEvent` 构造。
- `ParticleSystem.h` / `ParticleSystem.cpp`：PIMPL 封装的核心管理器，包含火箭升空队列、预分配紧凑粒子池（`swap-and-pop` $O(1)$ 回收，上限 `65536`）、事件分发、与成员三 `makePattern / applyEffects / secondaryBurst` 对接以及防无限递归的二次爆炸控制。
- `ParticleRenderer.h` / `ParticleRenderer.cpp` + `shaders/particle/particle.{vert,frag}`：基于 OpenGL 3.3 Core 的 GPU 实例化公告牌（Instanced Billboard）批量渲染器，输出未截断的线性 HDR 辐射度供成员五 Bloom 使用，写入 `gl_ClipDistance[0]` 配合反射通道水下裁剪，并在绘制前后完整保存与恢复 OpenGL 状态。

## 物理与协作约定

- **升空高度精确求解**：对带线性阻力的竖直上抛 $\frac{dv}{dt} = -g - kv$，利用解析顶点高度公式 $H(v_0)=\frac{v_0}{k}-\frac{g}{k^2}\ln(1+\frac{kv_0}{g})$ 经牛顿迭代反算 $v_0$，保证在 `origin.y + config.height` 处炸开。
- **空气阻力与稳定性**：速度衰减采用 $v \leftarrow v \cdot e^{-k\Delta t}$，在任意步长与高阻力下均无条件稳定、不会翻转速度方向。
- **事件强度标定**：主爆炸点光源强度（约 `6~12`）与影响半径（约 `18~40 m`）已与成员四 `Lighting` 的 Blinn-Phong 衰减公式对齐。
- **二次爆炸防递归**：主火花死亡触发 `secondaryBurst` 后，强制将所有子火花的 `secondary` 置为 `false`。
- **拖尾安全合并**：`applyEffects` 产生的拖尾先写入独立预留缓冲区，待本步粒子遍历结束后统一按容量预算并入主粒子池。
- **全局预算与满额策略**：`launch()` 与 `update()` 共享全局 `65536` 粒子容量上限。若发射时总数已达上限，`launch()` 会优先回收 1 颗旧拖尾粒子腾出名额；若已无拖尾可回收（全被火箭或主火花占满），则拒绝本次入队并返回 `intensity = 0.f, radius = 0.f` 的 `LaunchEvent`，保证 `particleCount() <= 65536` 且主循环不中断。
- **水下反射裁剪**：`particle.vert` 写入 `gl_ClipDistance[0]`（中心在水下整片裁掉，水上火花精确按 `y = 0` 裁去底缘），无需在反射通道单独关闭 `GL_CLIP_DISTANCE0`。

## 编译与测试

```powershell
# 完整编译并运行全部单元测试（含 test_particle 与成员三真实 effects 联调验证）
.\build.ps1 -Toolchain "E:\msys64\mingw64\bin"

# 运行五模块联调交互预览窗口（core + particle + effects + scene + rendering）
# 快捷键：Space 发射 / 1-5 切换形状 / B 五连齐射 / G 自动发射 / T 拖尾 / H HDR+Bloom / M 倒影 / L 光照 / C 渐变色 / WASD+右键镜头
.\build\local\test_particle.exe --preview

# 离屏校验反射裁剪并生成联调验收截图
.\build\local\test_particle.exe --capture demo\screenshots\particle
```
