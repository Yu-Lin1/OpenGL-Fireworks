#include "Passes.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include "core/Shader.h"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace fw::detail {
namespace {
constexpr float kThreshold = 1.15f;  // 只让白热核心进入辉光，彩色外圈靠自身亮度呈现
constexpr float kKnee = .6f;         // 阈值软过渡，避免硬边闪烁
constexpr int kBloomLevels = 6;      // 1/2 到 1/64 分辨率
// 小尺度级别权重高、大尺度级别权重低：贴近火花处紧而亮，远处是宽而淡的散射。
constexpr std::array<float,kBloomLevels> kLevelWeights{1.f, .78f, .55f, .38f, .26f, .18f};

struct Resources {
    Shader bright, blur, tonemap;
    unsigned int vao = 0;
    // 每级两张纹理来回做双向高斯：第 0 级为半分辨率，之后逐级减半。
    std::array<std::array<unsigned int,2>,kBloomLevels> fbo{}, texture{};
    std::array<int,kBloomLevels> levelWidth{}, levelHeight{};
    int width = 0, height = 0, levels = 0;
    GLint sceneLocation = -1, thresholdLocation = -1, kneeLocation = -1;
    GLint imageLocation = -1, dxLocation = -1, dyLocation = -1;
    GLint tonemapScene = -1, tonemapGlow = -1, hasGlowLocation = -1, hdrLocation = -1;
    GLint exposureLocation = -1, gammaLocation = -1, strengthLocation = -1;

    Resources() {
        bright.load("shaders/rendering/screen.vert", "shaders/rendering/bright.frag");
        blur.load("shaders/rendering/screen.vert", "shaders/rendering/blur.frag");
        tonemap.load("shaders/rendering/screen.vert", "shaders/rendering/tonemap.frag");
        glGenVertexArrays(1, &vao);
        auto location = [](const Shader& shader, const char* name) {
            return glGetUniformLocation(shader.id(), name);
        };
        sceneLocation = location(bright, "scene");
        thresholdLocation = location(bright, "threshold");
        kneeLocation = location(bright, "knee");
        imageLocation = location(blur, "image");
        dxLocation = location(blur, "dx");
        dyLocation = location(blur, "dy");
        tonemapScene = location(tonemap, "scene");
        tonemapGlow = location(tonemap, "glow");
        hasGlowLocation = location(tonemap, "hasGlow");
        hdrLocation = location(tonemap, "hdr");
        exposureLocation = location(tonemap, "exposure");
        gammaLocation = location(tonemap, "gamma");
        strengthLocation = location(tonemap, "bloomStrength");
    }

    ~Resources() {
        destroyBloom();
        if (vao) glDeleteVertexArrays(1, &vao);
    }

    void destroyBloom() {
        for (auto& level : fbo) glDeleteFramebuffers(2, level.data());
        for (auto& level : texture) glDeleteTextures(2, level.data());
        fbo = {};
        texture = {};
        width = height = levels = 0;
    }

    void ensureBloom(int w, int h) {
        if (w == width && h == height && fbo[0][0]) return;
        destroyBloom();
        width = w;
        height = h;
        for (int level = 0; level < kBloomLevels; ++level) {
            const int lw = std::max(1, w >> level), lh = std::max(1, h >> level);
            if (level > 0 && (lw < 4 || lh < 4)) break;   // 过小的级别只会产生方块
            levelWidth[level] = lw;
            levelHeight[level] = lh;
            for (int i = 0; i < 2; ++i) {
                auto& tex = texture[level][i];
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, lw, lh, 0, GL_RGBA, GL_FLOAT, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glGenFramebuffers(1, &fbo[level][i]);
                glBindFramebuffer(GL_FRAMEBUFFER, fbo[level][i]);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
                const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glBindTexture(GL_TEXTURE_2D, 0);
                if (status != GL_FRAMEBUFFER_COMPLETE)
                    throw std::runtime_error("Bloom framebuffer incomplete: shaders/rendering");
            }
            levels = level + 1;
        }
    }

    // 在一级内做一次水平加垂直高斯，结果留在 texture[level][0]。
    void blurLevel(int level, float step) const {
        const int lw = levelWidth[level], lh = levelHeight[level];
        glViewport(0, 0, lw, lh);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[level][1]);
        glBindTexture(GL_TEXTURE_2D, texture[level][0]);
        glUniform1f(dxLocation, step / float(lw));
        glUniform1f(dyLocation, 0.f);
        draw();
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[level][0]);
        glBindTexture(GL_TEXTURE_2D, texture[level][1]);
        glUniform1f(dxLocation, 0.f);
        glUniform1f(dyLocation, step / float(lh));
        draw();
    }

    void draw() const {
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }
};

// 用裸指针保存，避免静态析构在上下文销毁后调用 GL。
Resources* resources = nullptr;
int users = 0;

Resources& acquire() {
    if (!resources) {
        if (!glfwGetCurrentContext())
            throw std::runtime_error("Rendering passes require an OpenGL context");
        resources = new Resources();
    }
    return *resources;
}

void releaseResources() {
    if (!resources) return;
    if (!glfwGetCurrentContext()) {
        resources = nullptr;   // 上下文已销毁，宁可泄漏也不再调用 GL
        return;
    }
    delete resources;
    resources = nullptr;
}

void prepareScreenState() {
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);
}
} // namespace

unsigned int blurHighlights(unsigned int hdrTexture, int passes) {
    if (!hdrTexture) return 0;
    auto& r = acquire();
    GLint width = 0, height = 0;
    glBindTexture(GL_TEXTURE_2D, hdrTexture);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (width <= 0 || height <= 0) return 0;
    r.ensureBloom(std::max(1, width / 2), std::max(1, height / 2));
    const int levels = std::min(r.levels, std::clamp(passes, 1, kBloomLevels));
    prepareScreenState();

    glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[0][0]);
    glViewport(0, 0, r.levelWidth[0], r.levelHeight[0]);
    r.bright.bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, hdrTexture);
    glUniform1i(r.sceneLocation, 0);
    glUniform1f(r.thresholdLocation, kThreshold);
    glUniform1f(r.kneeLocation, kKnee);
    r.draw();

    // 下采样链：每级先从上一级的模糊结果双线性缩小，再在本级模糊一次。
    r.blur.bind();
    glUniform1i(r.imageLocation, 0);
    r.blurLevel(0, 1.f);
    for (int level = 1; level < levels; ++level) {
        glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[level][0]);
        glViewport(0, 0, r.levelWidth[level], r.levelHeight[level]);
        glBindTexture(GL_TEXTURE_2D, r.texture[level - 1][0]);
        glUniform1f(r.dxLocation, 0.f);   // 零步长时九个抽样重合，权重和为 1，相当于拷贝
        glUniform1f(r.dyLocation, 0.f);
        r.draw();
        r.blurLevel(level, 1.f);
    }

    // 上采样链：由小到大把每级按权重叠加回上一级，最终全部汇入第 0 级。
    GLint srcRgb, dstRgb, srcAlpha, dstAlpha, equationRgb, equationAlpha;
    GLfloat blendColor[4];
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &equationRgb);
    glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &equationAlpha);
    glGetFloatv(GL_BLEND_COLOR, blendColor);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_CONSTANT_COLOR, GL_ONE);
    glUniform1f(r.dxLocation, 0.f);
    glUniform1f(r.dyLocation, 0.f);
    for (int level = levels - 1; level > 0; --level) {
        const float weight = kLevelWeights[level] / kLevelWeights[level - 1];
        glBlendColor(weight, weight, weight, 1.f);
        glBindFramebuffer(GL_FRAMEBUFFER, r.fbo[level - 1][0]);
        glViewport(0, 0, r.levelWidth[level - 1], r.levelHeight[level - 1]);
        glBindTexture(GL_TEXTURE_2D, r.texture[level][0]);
        r.draw();
    }
    glDisable(GL_BLEND);
    glBlendFuncSeparate(srcRgb, dstRgb, srcAlpha, dstAlpha);
    glBlendEquationSeparate(equationRgb, equationAlpha);
    glBlendColor(blendColor[0], blendColor[1], blendColor[2], blendColor[3]);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);      // 把活动纹理单元交还给调用方
    return r.texture[0][0];
}

void toneMap(unsigned int scene, unsigned int glow, const RenderSettings& settings) {
    if (!scene) return;
    auto& r = acquire();
    prepareScreenState();
    r.tonemap.bind();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene);
    glUniform1i(r.tonemapScene, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, glow);
    glUniform1i(r.tonemapGlow, 1);
    glUniform1i(r.hasGlowLocation, glow ? 1 : 0);
    glUniform1i(r.hdrLocation, settings.hdr ? 1 : 0);
    glUniform1f(r.exposureLocation, std::clamp(settings.exposure, .01f, 100.f));
    // gamma 大于 1 变暗、小于 1 变亮，两端都留出面板可调范围；辉光强度设上界防过曝。
    glUniform1f(r.gammaLocation, std::clamp(settings.gamma, .5f, 4.f));
    glUniform1f(r.strengthLocation, std::clamp(settings.bloomStrength, 0.f, 8.f));
    r.draw();
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
}

void retainPasses() {
    ++users;
}

void releasePasses() {
    if (users > 0) --users;
    if (users > 0) return;      // 还有存活的 PostProcessing，保留共享资源
    releaseResources();
}
} // namespace fw::detail
