#include "particle/ParticleRenderer.h"
#include "particle/ParticlePhysics.h"
#include "core/Shader.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstddef>

namespace fw::detail {

namespace {

// 单个公告牌四边形的局部顶点坐标（以 GL_TRIANGLE_STRIP 顺序排列）
constexpr float kQuadCorners[8] = {
    -1.f, -1.f,
     1.f, -1.f,
    -1.f,  1.f,
     1.f,  1.f,
};

// RAII 方式保存并恢复渲染粒子前后的 OpenGL 状态，避免影响场景、水面或 UI 绘制
struct SavedGLState {
    GLboolean depthTest = GL_FALSE;
    GLboolean depthMask = GL_TRUE;
    GLboolean blend = GL_FALSE;
    GLboolean cullFace = GL_FALSE;
    GLint blendSrcRGB = GL_ONE;
    GLint blendDstRGB = GL_ZERO;
    GLint blendSrcAlpha = GL_ONE;
    GLint blendDstAlpha = GL_ZERO;

    SavedGLState() {
        depthTest = glIsEnabled(GL_DEPTH_TEST);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
        blend = glIsEnabled(GL_BLEND);
        cullFace = glIsEnabled(GL_CULL_FACE);
        glGetIntegerv(GL_BLEND_SRC_RGB, &blendSrcRGB);
        glGetIntegerv(GL_BLEND_DST_RGB, &blendDstRGB);
        glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSrcAlpha);
        glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDstAlpha);
    }

    ~SavedGLState() {
        if (depthTest) glEnable(GL_DEPTH_TEST);
        else glDisable(GL_DEPTH_TEST);
        glDepthMask(depthMask);
        if (blend) glEnable(GL_BLEND);
        else glDisable(GL_BLEND);
        glBlendFuncSeparate(blendSrcRGB, blendDstRGB, blendSrcAlpha, blendDstAlpha);
        if (cullFace) glEnable(GL_CULL_FACE);
        else glDisable(GL_CULL_FACE);
    }
};

Shader* asShader(void* ptr) {
    return static_cast<Shader*>(ptr);
}

} // namespace

ParticleBatchRenderer::~ParticleBatchRenderer() {
    release();
}

void ParticleBatchRenderer::release() {
    // 仅在原创建上下文仍然有效时删除 GL 对象，避免退出阶段上下文销毁后误调驱动崩掉
    GLFWwindow* current = glfwGetCurrentContext();
    if (context_ != nullptr && current == context_) {
        if (instanceVbo_) glDeleteBuffers(1, &instanceVbo_);
        if (quadVbo_) glDeleteBuffers(1, &quadVbo_);
        if (vao_) glDeleteVertexArrays(1, &vao_);
        delete asShader(shaderOwner_);
    }
    vao_ = 0;
    quadVbo_ = 0;
    instanceVbo_ = 0;
    instanceCapacity_ = 0;
    context_ = nullptr;
    shaderOwner_ = nullptr;
}

void ParticleBatchRenderer::ensureInitialized() {
    GLFWwindow* current = glfwGetCurrentContext();
    if (vao_ != 0 && shaderOwner_ != nullptr && context_ == current) return;
    if (context_ != nullptr && context_ != current) {
        // 检测到 GLFW 上下文切换时重置旧句柄并重新初始化
        release();
    }
    context_ = current;

    auto* shader = new Shader();
    try {
        shader->load("shaders/particle/particle.vert", "shaders/particle/particle.frag");
    } catch (...) {
        delete shader;
        throw;
    }
    shaderOwner_ = shader;

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &quadVbo_);
    glGenBuffers(1, &instanceVbo_);

    glBindVertexArray(vao_);

    // 绑定静态四边形角点缓冲（location 0，每顶点更新一次）
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadCorners), kQuadCorners, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glVertexAttribDivisor(0, 0);

    // 绑定动态实例化缓冲（location 1~7，每粒子实例更新一次）
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    instanceCapacity_ = 4096;
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(instanceCapacity_ * sizeof(InstanceData)),
                 nullptr, GL_STREAM_DRAW);

    const auto stride = static_cast<GLsizei>(sizeof(InstanceData));
    glEnableVertexAttribArray(1); // 世界位置
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, position)));
    glVertexAttribDivisor(1, 1);

    glEnableVertexAttribArray(2); // 粒子核心尺寸
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, size)));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3); // 线性 RGB 颜色
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, color)));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4); // 透明度
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, alpha)));
    glVertexAttribDivisor(4, 1);

    glEnableVertexAttribArray(5); // HDR 亮度倍率
    glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, brightness)));
    glVertexAttribDivisor(5, 1);

    glEnableVertexAttribArray(6); // 粒子类型（0=火箭, 1=火花, 2=拖尾）
    glVertexAttribPointer(6, 1, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, kind)));
    glVertexAttribDivisor(6, 1);

    glEnableVertexAttribArray(7); // 世界空间速度，用于运动拉丝
    glVertexAttribPointer(7, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<void*>(offsetof(InstanceData, velocity)));
    glVertexAttribDivisor(7, 1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

void ParticleBatchRenderer::draw(const View& view, const std::vector<Particle>& particles) {
    if (particles.empty()) return;

    ensureInitialized();

    // 过滤不可见粒子并将有效数据打包到连续的实例数组
    scratch_.clear();
    scratch_.reserve(particles.size());
    for (const auto& p : particles) {
        const float alpha = std::clamp(p.alpha, 0.f, 1.f);
        if (alpha <= 1e-4f || p.size <= 0.f || p.brightness <= 0.f) continue;

        InstanceData inst{};
        inst.position = p.position;
        inst.size = p.size;
        inst.color = glm::max(p.color, glm::vec3(0.f));
        inst.alpha = alpha;
        inst.brightness = p.brightness;
        inst.kind = static_cast<float>(static_cast<int>(p.kind));
        inst.velocity = p.velocity;
        scratch_.push_back(inst);
    }

    if (scratch_.empty()) return;

    // 流式上传实例数据：通过传入 nullptr 触发缓冲区孤立化（Orphaning），减少 CPU-GPU 同步等待
    glBindBuffer(GL_ARRAY_BUFFER, instanceVbo_);
    if (scratch_.size() > instanceCapacity_) {
        while (instanceCapacity_ < scratch_.size()) {
            instanceCapacity_ *= 2;
        }
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(instanceCapacity_ * sizeof(InstanceData)),
                     nullptr, GL_STREAM_DRAW);
    } else {
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(instanceCapacity_ * sizeof(InstanceData)),
                     nullptr, GL_STREAM_DRAW);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0,
                    static_cast<GLsizeiptr>(scratch_.size() * sizeof(InstanceData)),
                    scratch_.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // 粒子绘制状态：开启深度测试、关闭深度写入（避免透明粒子互相遮挡）、开启加法混合、关闭面剔除（兼容镜像反射通道）
    SavedGLState saved;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDisable(GL_CULL_FACE);

    GLint viewport[4]{0, 0, scene::width, scene::height};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const float viewportHeight = static_cast<float>(std::max(1, viewport[3]));

    Shader* shader = asShader(shaderOwner_);
    shader->bind();
    shader->set("uView", view.view);
    shader->set("uProjection", view.projection);
    shader->set("uViewportHeight", viewportHeight);

    // 单次实例化调用绘制全部粒子
    glBindVertexArray(vao_);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, static_cast<GLsizei>(scratch_.size()));
    glBindVertexArray(0);
    glUseProgram(0);
}

} // namespace fw::detail

namespace fw {

// 独立的批量绘制便捷接口，供测试或外部直接渲染自定义粒子列表
void drawParticles(const View& view, const std::vector<Particle>& particles) {
    if (particles.empty()) return;
    static detail::ParticleBatchRenderer renderer;
    renderer.draw(view, particles);
}

} // namespace fw
