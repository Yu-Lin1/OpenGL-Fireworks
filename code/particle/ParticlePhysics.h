#pragma once
#include "particle/Firework.h"
#include "particle/Particle.h"
#include <cstddef>
#include <vector>

namespace fw::detail {

// 全局粒子池容量上限（含火箭、火花与拖尾），防止齐射时内存失控或掉帧
inline constexpr std::size_t kMaxParticles = 65536;
// 礼花弹升空阶段采用的线性空气阻力系数（1/s）
inline constexpr float kRocketDrag = 0.08f;
// 拖尾粒子的重力缩放因子：较轻的余烬下落更缓慢，视觉更柔和
inline constexpr float kTrailGravityScale = 0.28f;

// 校验发射配置（起点/颜色有限且数量、扩散速度、爆炸高度均为正）
void validateConfig(const FireworkConfig& config);
// 在考虑重力与线性阻力下，反算恰好抵达目标高度 height 所需的竖直初速度
float solveAscentVelocity(float height, float drag, float gravity);
// 估算火箭从发射到速度归零（到达最高点）所需的升空时长
float estimateAscentDuration(float initialSpeed, float drag, float gravity);

// 根据配置创建带初始升空速度的火箭礼花弹
Firework createFirework(const FireworkConfig& config, double launchTime);
// 构造发射事件（供音效模块播放升空呼啸声）
LaunchEvent makeLaunchEvent(const Firework& firework);
// 构造主爆炸事件（供场景模块生成动态点光源、音效模块播放爆炸声）
ExplosionEvent makeExplosionEvent(const Firework& firework, glm::vec3 position, double time);
// 构造二次爆炸事件（用于子母弹的次级绽放）
ExplosionEvent makeSecondaryExplosionEvent(const Particle& spark, double time);

// 单步物理积分：推进年龄、应用指数空气阻力与重力、更新速度与位置
void integrateParticle(Particle& particle, float dt);
// 根据粒子年龄/寿命比计算火花的基础淡出透明度
float computeBaseAlpha(const Particle& particle);
// 更新拖尾粒子的透明度、亮度与尺寸衰减
void updateTrailVisuals(Particle& trail, float dt);
// 判断粒子是否应被回收（超过寿命或落入湖面 y < scene::lake 以下）
bool isParticleExpired(const Particle& particle);

// GPU 实例化批量粒子渲染器：将全部粒子打包成一次 DrawCall 绘制
class ParticleBatchRenderer {
public:
    ParticleBatchRenderer() = default;
    ~ParticleBatchRenderer();
    ParticleBatchRenderer(const ParticleBatchRenderer&) = delete;
    ParticleBatchRenderer& operator=(const ParticleBatchRenderer&) = delete;

    // 批量上传活跃粒子并绘制为面向摄像机的 HDR 发光公告牌
    void draw(const View& view, const std::vector<Particle>& particles);
    // 在当前 OpenGL 上下文有效时释放 VAO/VBO 与着色器程序
    void release();

private:
    // 每个粒子实例上传到 GPU 的紧凑顶点属性（52 字节/粒子）
    struct InstanceData {
        glm::vec3 position;
        float size;
        glm::vec3 color;
        float alpha;
        float brightness;
        float kind;
        glm::vec3 velocity;     // 用于沿运动方向拉长公告牌
    };

    // 首次绘制（或上下文切换后）延迟创建 VAO/VBO 并加载粒子着色器
    void ensureInitialized();

    unsigned int vao_ = 0;
    unsigned int quadVbo_ = 0;
    unsigned int instanceVbo_ = 0;
    std::size_t instanceCapacity_ = 0;
    void* context_ = nullptr;      // 记录创建资源时绑定的 GLFW 上下文句柄
    void* shaderOwner_ = nullptr;  // 持有 fw::Shader 实例，避免头文件暴露 Shader 依赖
    std::vector<InstanceData> scratch_;
};

} // namespace fw::detail
