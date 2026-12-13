# 六人开发约定

命名空间为 fw，公共类型由成员一维护。旧版 include/common/Types.h 已迁移至 [core/CommonTypes.h](../code/core/CommonTypes.h)。请勿在多个模块重新定义 Particle 或事件结构。

| 成员 | 源码目录 | 负责的接口与协作边界 |
|---|---|---|
| 一 | [core](../code/core) | Application 管理窗口和上下文，Timer 计时，Camera 提供自由、固定和环绕视图，Shader 提供加载和 uniform 更新。 |
| 二 | [particle](../code/particle) | ParticleSystem 接受发射请求，负责积分、回收、批量渲染和事件分发。 |
| 三 | [effects](../code/effects) | makePattern 产生初始火花，applyEffects 管理颜色、闪烁与拖尾，secondaryBurst 生成后续火花。维护 assets/shows。 |
| 四 | [scene](../code/scene) | Scene 管理天空、地面、山体和动态光源，Water 负责水面材质、波纹和采样。 |
| 五 | [rendering](../code/rendering) | mirrorView 生成反射视图，PostProcessing 管理 FBO、HDR、Bloom、色调映射和反射纹理。 |
| 六 | [interaction](../code/interaction) | GUI、Input、Audio、FireworkShow 负责控件、音量、静音、表演选择和播放时钟。 |

## 框架接入

[SceneConfig.h](../code/core/SceneConfig.h) 集中定义 1280×720 窗口、55° 视野、湖面、重力大小和默认镜头。默认高度 40 m，线框球半径 15 m 仅供尺度参考。Camera::rotate 接收弧度，CameraSettings::rate 使用弧度每秒。

固定机位由 Camera::preset(Shot) 控制。Camera::play(false) 启动内置七机位闭合路线，始终朝向场景目标。recordKey() 记录当前位置、偏航角、俯仰角和视野。至少两帧后 play(true) 用 Catmull-Rom 样条循环插值，朝向跨越正负 π 时先展开相邻角度。每段占用相同时长，空间速度随关键帧间距而变。电影和环绕模式使用模拟时间，其余镜头用实际帧间隔。接入正式面板时由同一个 ImGui 上下文管理字体图集。

每帧调用 Timer::tick() 获取实际秒数，再调用一次 advance(dt) 得到本帧固定步数 n。用 Timer::step（1/120 秒）作为各子步 dt。advance 已计入 n 步，从 time() - n * step 开始，每步递增 step 并分发事件。单帧最多补算 0.25 秒的实际时间，暂停不积压时间。正式接入时仅保留一个时钟来源，避免再给表演系统乘一次倍速。DebugPanel::draw 的末参数 DebugStats 接收存活粒子数与活跃烟花数。

## 坐标与事件

采用右手坐标，Y 向上，初始朝 −Z，湖面 y=0。长度用米，时间用秒，角度用弧度。颜色用线性 RGB。矩阵顺序为 projection × view × model。

成员二在接受发射时返回 LaunchEvent，在每次物理步结束后返回该步产生的 ExplosionEvent。二者均含世界位置、颜色、类型、强度、影响半径和模拟时间。一次事件只处理一次，渲染通道不重复产生事件。成员四用 lightFrom 建立点光源并衰减，成员六使用事件触发声音。

成员二负责积分和寿命，成员三只更新外观并将拖尾写进独立列表，避免遍历中扩容。二次火花默认清除 secondary，层数策略由成员三与成员二协定。参考[一帧的接口调用](../code/test/frame.cpp)，此文件仅作编译验证。

## 表演文件

[经典](../code/assets/shows/classic.json)、[浪漫](../code/assets/shows/romantic.json)、[终章](../code/assets/shows/finale.json) 为联调样例。根对象 cues 为非空数组。每条包含以下字段。

| 字段 | 约定 |
|---|---|
| time | 从表演开始计时，非负且按时间升序排列，相同时间表示齐射 |
| type | sphere、ring、heart、willow、spiral |
| origin、color | 三维位置数组、线性 RGB 数组 |
| count、speed、height | 可选正数，依次表示主火花数量、扩散速度和相对爆炸高度，数量用整数 |
| secondary | 可选布尔值，默认 false |

选择表演后调用 load，切换时重新加载。update(dt) 只返回本次到期请求，跳帧也会补齐。暂停时停止调用 update，继续后传入当前帧增量。reset 将播放位置归零。自动模式关闭时保持当前位置。

## 渲染与资源

窗口尺寸变化后按帧缓冲像素尺寸调用 resize，最小化时跳过绘制。反射通道先绘制天空、地面与粒子，跳过水面，裁剪水下部分。镜像矩阵会翻转绕序，启用背面剔除时须相应调整并恢复。ReflectionMap 的矩阵将世界坐标变换至裁剪空间，透视除法后将 xy 从 [−1,1] 映射至 [0,1]。纹理由成员五持有，成员四仅在本帧借用，句柄 0 表示关闭。

主通道依次绘制天空地面、水面和粒子。present 读取 hdr、bloom、bloomStrength、exposure、gamma，最后再画 UI。GPU 对象须在窗口上下文销毁前释放。带 Impl 的类在 .cpp 定义内部结构后再定义析构函数。预览中的 ImGui 由 Application 初始化，接入 GUI 时将其生命周期统一交给一个模块管理。
