# 成员四的场景与动态光照

从仓库根目录运行以下命令。

```powershell
./build.ps1
Push-Location code
../build/local/test_scene.exe --preview
Pop-Location
```

预览窗口按住 2 切换到湖岸视角，按住 3 查看关闭动态光照、反射和波纹的画面，按 Esc 退出。自动截图可将 `--preview` 换成 `--capture ../build/local/scene-captures`。预览使用固定烟花光迹和独立的测试反射缓冲。

- `Scene::update` 接收当前物理步新产生的爆炸事件。每次事件创建一个有限寿命的点光源，地面和水面共享同一批光源。普通和二次爆炸采用不同寿命，光强按剩余寿命比例的平方衰减。
- `Scene::drawSkyAndGround` 使用传入的观察与投影矩阵绘制程序化天空、山体、湖岸和针叶林。地形着色器通过多尺度噪声区分砾石、草地和裸岩，并加入 Blinn–Phong 彩色光照。
- `Water::draw` 根据世界坐标投影采样借用的反射纹理，按时间扰动反射坐标和水面法线。反射关闭或纹理句柄为零时，水面使用基础天空色。渲染模块负责生产反射纹理，场景仅在绘制当前帧时借用。
- 场景资源在首次绘制时创建。场景和水面对象需要在 OpenGL 上下文销毁前释放。程序化天空与地表材质无需外部贴图。

## 粒子、场景和后处理联调

完成构建后，在 code 目录执行 `../build/local/test_scene.exe --integrated`。按住 2 切换侧视角，按住 3 同时关闭反射和 Bloom，Esc 退出。
使用 `../build/local/test_scene.exe --capture-integrated ../build/local/scene-integrated` 导出升空、爆炸、同帧关闭反射和 Bloom、侧视角四张图，并检查光源生成和回收。
反射通道绘制地形时启用水面裁剪。当前粒子着色器未输出裁剪距离，联调入口在绘制镜像粒子时临时关闭裁剪。
